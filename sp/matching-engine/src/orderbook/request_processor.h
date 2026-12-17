#ifndef CPPFIRST_REQUEST_PROCESSOR_H
#define CPPFIRST_REQUEST_PROCESSOR_H

#include "order_book.h"
#include "order_book_publisher.h"
#include "request_validation.h"

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct RequestResult {
  bool accepted{false};
  std::vector<ExecutionEvent> executions;
  RequestError error{RequestError::None};
};

class RequestProcessor;

class ICommand {
public:
  virtual ~ICommand() = default;

  [[nodiscard]]
  virtual RequestResult execute(RequestProcessor &receiver) const = 0;
};

class NewOrderCommand final : public ICommand {
public:
  explicit NewOrderCommand(NewOrder request) : request_(std::move(request)) {}

  [[nodiscard]]
  RequestResult execute(RequestProcessor &receiver) const override;

private:
  NewOrder request_;
};

class CancelOrderCommand final : public ICommand {
public:
  explicit CancelOrderCommand(CancelOrder request)
      : request_(std::move(request)) {}

  [[nodiscard]]
  RequestResult execute(RequestProcessor &receiver) const override;

private:
  CancelOrder request_;
};

class ReplaceOrderCommand final : public ICommand {
public:
  explicit ReplaceOrderCommand(ReplaceOrder request)
      : request_(std::move(request)) {}

  [[nodiscard]]
  RequestResult execute(RequestProcessor &receiver) const override;

private:
  ReplaceOrder request_;
};

// One entry in the deterministic command history.
struct CommandRecord {
  RequestId request_id;
  Sequence command_sequence;
  ClientRequest request;
};

// Append-only, deterministic audit record. It intentionally contains no wall-
// clock timestamp: command_sequence defines the authoritative event order.
struct AuditEvent {
  RequestId request_id;
  Sequence command_sequence;
  AccountId account_id;
  ClientRequest request;
  RequestResult result;
};

class RequestProcessor {
public:
  explicit RequestProcessor(RiskConfig risk = {})
      : publisher_(order_book_), risk_(risk) {
    if (risk_.max_order_size == 0 || risk_.max_position == 0 ||
        risk_.max_order_size > risk_.max_position ||
        risk_.max_position >
            static_cast<Quantity>(std::numeric_limits<std::int64_t>::max() /
                                  2)) {
      throw std::invalid_argument("Invalid risk configuration");
    }

    auto basic = std::make_unique<BasicValidationHandler>();

    auto *tail =
        &basic->set_next(std::make_unique<OrderStateValidationHandler>());

    tail = &tail->set_next(std::make_unique<MaxOrderSizeValidationHandler>());

    tail =
        &tail->set_next(std::make_unique<OrderUniquenessValidationHandler>());

    tail->set_next(std::make_unique<PositionLimitValidationHandler>());

    validation_chain_ = std::move(basic);
  }

  [[nodiscard]] RequestResult process(RequestId request_id,
                                      const ClientRequest &request) {

    const auto existing = processed_requests_.find(request_id);

    // A retry must return the original result, not consume a new sequence.
    if (existing != processed_requests_.end()) {
      if (existing->second.request == request) {
        return existing->second.result;
      }

      return rejected(RequestError::DuplicateRequestIdWithDifferentPayload);
    }

    return process(request_id, next_command_sequence_, request);
  }

  // Explicit sequence interface: used by replay and out-of-order checks.
  [[nodiscard]] RequestResult process(RequestId request_id,
                                      Sequence command_sequence,
                                      const ClientRequest &request) {

    if (request_id == 0) {
      return rejected(RequestError::InvalidRequestId);
    }

    const auto existing = processed_requests_.find(request_id);

    if (existing != processed_requests_.end()) {
      if (existing->second.request == request &&
          existing->second.command_sequence == command_sequence) {
        return existing->second.result;
      }

      return rejected(RequestError::DuplicateRequestIdWithDifferentPayload);
    }

    // Only the next expected command may modify the book.
    // Out-of-order commands are not cached, so the caller can retry them
    // when their turn arrives.
    if (command_sequence != next_command_sequence_) {
      return rejected(RequestError::OutOfOrderCommand);
    }

    const OrderBookSnapshot before = order_book_.snapshot();
    RequestResult result = execute(request);

    // Record both accepted and rejected in-order commands. Risk rejections
    // are ordinary deterministic command outcomes, not transport errors.

    processed_requests_.emplace(
        request_id, CachedRequest{command_sequence, request, result});

    history_.push_back(CommandRecord{request_id, command_sequence, request});
    audit_log_.push_back(AuditEvent{request_id, command_sequence,
                                    account_id_of(request), request, result});

    // Every in-order command consumes a command sequence, even if its
    // business operation was rejected.
    ++next_command_sequence_;

    if (result.accepted) {
      (void)publisher_.publish_changes(before);
    }

    return result;
  }

  // Reapply a command history to this processor.
  // Call this on a fresh RequestProcessor to reconstruct its state.
  [[nodiscard]] std::vector<RequestResult>
  replay(const std::vector<CommandRecord> &records) {

    std::vector<RequestResult> results;
    results.reserve(records.size());

    for (const auto &record : records) {
      results.push_back(
          process(record.request_id, record.command_sequence, record.request));
    }

    return results;
  }

  [[nodiscard]] const OrderBook &order_book() const noexcept {
    return order_book_;
  }

  // Subscribe and inspect snapshots before the worker starts or after it joins.
  void subscribe(IOrderBookObserver &observer) { publisher_.subscribe(observer); }

  void unsubscribe(IOrderBookObserver &observer) {
    publisher_.unsubscribe(observer);
  }

  [[nodiscard]] SequencedSnapshot snapshot() const {
    return publisher_.snapshot();
  }

  [[nodiscard]] const std::vector<CommandRecord> &history() const noexcept {
    return history_;
  }

  [[nodiscard]] const std::vector<AuditEvent> &audit_log() const noexcept {
    return audit_log_;
  }

  [[nodiscard]] std::int64_t position(AccountId account_id) const noexcept {
    const auto it = positions_.find(account_id);
    return it == positions_.end() ? 0 : it->second;
  }

  [[nodiscard]] RiskConfig risk_config() const noexcept { return risk_; }

  [[nodiscard]] Sequence next_command_sequence() const noexcept {
    return next_command_sequence_;
  }

  [[nodiscard]] Sequence next_order_sequence() const noexcept {
    return next_order_sequence_;
  }

private:
  struct CachedRequest {
    Sequence command_sequence;
    ClientRequest request;
    RequestResult result;
  };

  OrderBook order_book_;
  OrderBookPublisher publisher_;
  RiskConfig risk_;
  std::unique_ptr<IRequestValidationHandler> validation_chain_;

  friend class NewOrderCommand;
  friend class CancelOrderCommand;
  friend class ReplaceOrderCommand;

  std::unordered_map<RequestId, CachedRequest> processed_requests_;
  std::vector<CommandRecord> history_;
  std::vector<AuditEvent> audit_log_;
  std::unordered_map<AccountId, std::int64_t> positions_;
  std::unordered_map<AccountId, Quantity> open_buy_quantity_;
  std::unordered_map<AccountId, Quantity> open_sell_quantity_;

  // These sequences have different responsibilities.
  Sequence next_command_sequence_{1};
  Sequence next_order_sequence_{1};

  [[nodiscard]] static RequestResult rejected(RequestError error) {
    return RequestResult{false, {}, error};
  }

  [[nodiscard]] RequestResult execute(const ClientRequest &request) {
    if (const auto *new_order = std::get_if<NewOrder>(&request)) {
      const NewOrderCommand command{*new_order};
      return command.execute(*this);
    }

    if (const auto *cancel_order = std::get_if<CancelOrder>(&request)) {
      const CancelOrderCommand command{*cancel_order};
      return command.execute(*this);
    }

    if (const auto *replace_order = std::get_if<ReplaceOrder>(&request)) {
      const ReplaceOrderCommand command{*replace_order};
      return command.execute(*this);
    }

    throw std::logic_error("Unsupported client request");
  }
  [[nodiscard]] static AccountId
  account_id_of(const ClientRequest &request) noexcept {
    return std::visit(
        [](const auto &command) -> AccountId {
          using T = std::decay_t<decltype(command)>;
          if constexpr (std::is_same_v<T, ReplaceOrder>) {
            return command.replacement.account_id;
          } else {
            return command.account_id;
          }
        },
        request);
  }

  [[nodiscard]] static std::int64_t saturating_add(std::int64_t base,
                                                   Quantity amount) noexcept {
    const auto max = std::numeric_limits<std::int64_t>::max();
    if (amount > static_cast<Quantity>(max) ||
        base > max - static_cast<std::int64_t>(amount)) {
      return max;
    }
    return base + static_cast<std::int64_t>(amount);
  }

  [[nodiscard]] static std::int64_t
  saturating_subtract(std::int64_t base, Quantity amount) noexcept {
    const auto min = std::numeric_limits<std::int64_t>::min();
    if (amount >
            static_cast<Quantity>(std::numeric_limits<std::int64_t>::max()) ||
        base < min + static_cast<std::int64_t>(amount)) {
      return min;
    }
    return base - static_cast<std::int64_t>(amount);
  }

  [[nodiscard]] bool within_position_limit(
      AccountId account, Side side, Quantity quantity,
      std::optional<OrderId> excluded_order = std::nullopt) const {
    const auto position_it = positions_.find(account);
    const std::int64_t current_position =
        position_it == positions_.end() ? 0 : position_it->second;

    const auto &open_map =
        side == Side::Buy ? open_buy_quantity_ : open_sell_quantity_;
    const auto open_it = open_map.find(account);
    Quantity open_quantity = open_it == open_map.end() ? 0 : open_it->second;

    if (excluded_order) {
      const Order *old_order = order_book_.find_order(*excluded_order);
      if (old_order != nullptr && old_order->side == side) {
        const Quantity old_remaining = old_order->remaining_quantity();
        open_quantity =
            open_quantity >= old_remaining ? open_quantity - old_remaining : 0;
      }
    }

    // Do not assume opposite-side resting orders will execute to offset
    // exposure. Buy orders contribute to worst-case long exposure; sell
    // orders contribute to worst-case short exposure.
    const std::int64_t projected =
        side == Side::Buy
            ? saturating_add(saturating_add(current_position, open_quantity),
                             quantity)
            : saturating_subtract(
                  saturating_subtract(current_position, open_quantity),
                  quantity);
    const std::int64_t limit = static_cast<std::int64_t>(risk_.max_position);
    return side == Side::Buy ? projected <= limit : projected >= -limit;
  }

  void add_open_quantity(AccountId account, Side side, Quantity quantity) {
    if (quantity == 0)
      return;
    auto &value = side == Side::Buy ? open_buy_quantity_[account]
                                    : open_sell_quantity_[account];
    if (quantity > std::numeric_limits<Quantity>::max() - value) {
      throw std::overflow_error("Open-order risk quantity overflow");
    }
    value += quantity;
  }

  void subtract_open_quantity(AccountId account, Side side, Quantity quantity) {
    if (quantity == 0)
      return;
    auto &map = side == Side::Buy ? open_buy_quantity_ : open_sell_quantity_;
    const auto it = map.find(account);
    if (it == map.end() || it->second < quantity) {
      throw std::logic_error("Open-order risk ledger is inconsistent");
    }
    it->second -= quantity;
    if (it->second == 0)
      map.erase(it);
  }

  void apply_position_delta(AccountId account, std::int64_t delta) {
    auto &position = positions_[account];
    if ((delta > 0 &&
         position > std::numeric_limits<std::int64_t>::max() - delta) ||
        (delta < 0 &&
         position < std::numeric_limits<std::int64_t>::min() - delta)) {
      throw std::overflow_error("Account position overflow");
    }
    position += delta;
  }

  // Executions transfer filled position from seller to buyer. The resting
  // side's open quantity decreases by the fill; any unfilled incoming amount
  // becomes a new resting order and is added to the appropriate ledger.
  void update_risk_state(const NewOrder &incoming,
                         const std::vector<ExecutionEvent> &executions) {
    Quantity executed_for_incoming = 0;
    for (const auto &execution : executions) {
      if (execution.executed_quantity_ >
          static_cast<Quantity>(std::numeric_limits<std::int64_t>::max())) {
        throw std::overflow_error("Execution quantity exceeds position range");
      }
      const auto quantity =
          static_cast<std::int64_t>(execution.executed_quantity_);
      if (execution.buy_account_id_ != execution.sell_account_id_) {
        apply_position_delta(execution.buy_account_id_, quantity);
        apply_position_delta(execution.sell_account_id_, -quantity);
      }

      if (incoming.side == Side::Buy) {
        subtract_open_quantity(execution.sell_account_id_, Side::Sell,
                               execution.executed_quantity_);
      } else {
        subtract_open_quantity(execution.buy_account_id_, Side::Buy,
                               execution.executed_quantity_);
      }
      if (execution.buy_order_id_ == incoming.id ||
          execution.sell_order_id_ == incoming.id) {
        if (execution.executed_quantity_ >
            std::numeric_limits<Quantity>::max() - executed_for_incoming) {
          throw std::overflow_error("Incoming execution quantity overflow");
        }
        executed_for_incoming += execution.executed_quantity_;
      }
    }

    if (executed_for_incoming > incoming.quantity) {
      throw std::logic_error(
          "Execution quantity exceeds incoming order quantity");
    }
    add_open_quantity(incoming.account_id, incoming.side,
                      incoming.quantity - executed_for_incoming);
  }

  [[nodiscard]] RequestResult execute_new(const NewOrder &command) {
    if (const auto error = validate_request(ClientRequest{command})) {
      return rejected(*error);
    }

    Order order(command.id, command.side, command.price, command.quantity,
                next_order_sequence_, command.account_id);
    auto executions = order_book_.process_order(order);
    update_risk_state(command, executions);
    ++next_order_sequence_;

    return RequestResult{true, std::move(executions), RequestError::None};
  }

  [[nodiscard]] RequestResult execute_cancel(const CancelOrder &command) {
    if (const auto error = validate_request(ClientRequest{command})) {
      return rejected(*error);
    }

    const Order *existing = order_book_.find_order(command.id);
    const Side side = existing->side;
    const Quantity remaining = existing->remaining_quantity();
    if (!order_book_.cancel_order(command.id)) {
      return rejected(RequestError::UnknownOrder);
    }
    subtract_open_quantity(command.account_id, side, remaining);

    return RequestResult{true, {}, RequestError::None};
  }

  [[nodiscard]] RequestResult execute_replace(const ReplaceOrder &command) {
    if (const auto error = validate_request(ClientRequest{command})) {
      return rejected(*error);
    }

    const Order *existing = order_book_.find_order(command.old_id);
    const Side old_side = existing->side;
    const Quantity old_remaining = existing->remaining_quantity();

    Order replacement(command.replacement.id, command.replacement.side,
                      command.replacement.price, command.replacement.quantity,
                      next_order_sequence_, command.replacement.account_id);
    auto executions = order_book_.replace_order(command.old_id, replacement);
    if (!executions.has_value()) {
      return rejected(RequestError::ReplacementFailed);
    }

    subtract_open_quantity(command.replacement.account_id, old_side,
                           old_remaining);
    update_risk_state(command.replacement, *executions);
    ++next_order_sequence_;

    return RequestResult{true, std::move(*executions), RequestError::None};
  }

  [[nodiscard]] std::optional<RequestError>
  validate_request(const ClientRequest &request) const {
    RequestValidationContext context{
        order_book_, risk_,
        [this](AccountId account, Side side, Quantity quantity,
               std::optional<OrderId> excluded_order) {
          return within_position_limit(account, side, quantity, excluded_order);
        }};

    return validation_chain_->handle(request, context);
  }
};

inline RequestResult
NewOrderCommand::execute(RequestProcessor &receiver) const {
  return receiver.execute_new(request_);
}

inline RequestResult
CancelOrderCommand::execute(RequestProcessor &receiver) const {
  return receiver.execute_cancel(request_);
}

inline RequestResult
ReplaceOrderCommand::execute(RequestProcessor &receiver) const {
  return receiver.execute_replace(request_);
}

#endif // CPPFIRST_REQUEST_PROCESSOR_H
