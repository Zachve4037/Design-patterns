#ifndef CPPFIRST_REQUEST_VALIDATION_H
#define CPPFIRST_REQUEST_VALIDATION_H

#include "order_book.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

struct ReplaceOrder {
    OrderId old_id;
    NewOrder replacement;

    bool operator==(const ReplaceOrder&) const = default;
};

using RequestId = std::uint64_t;
using ClientRequest = std::variant<NewOrder, CancelOrder, ReplaceOrder>;

enum class RequestError {
    None = 0,
    InvalidRequestId = 1,
    DuplicateRequestIdWithDifferentPayload = 2,
    OutOfOrderCommand = 3,
    InvalidOrderId = 4,
    InvalidSide = 5,
    InvalidPrice = 6,
    InvalidQuantity = 7,
    DuplicateOrderId = 8,
    UnknownOrder = 9,
    ReplacementFailed = 10,
    InvalidAccountId = 11,
    AccountOwnershipViolation = 12,
    MaxOrderSizeExceeded = 13,
    PositionLimitExceeded = 14
};

struct RiskConfig {
    Quantity max_order_size{1'000'000};
    Quantity max_position{10'000'000};
};

struct RequestValidationContext {
    const OrderBook& order_book;
    const RiskConfig& risk;

    std::function<bool(
        AccountId,
        Side,
        Quantity,
        std::optional<OrderId>
    )> within_position_limit;
};

[[nodiscard]] inline RequestError map_request_validation_error(
    ValidationError error
) {
    switch (error) {
    case ValidationError::InvalidOrderId:
        return RequestError::InvalidOrderId;
    case ValidationError::InvalidSide:
        return RequestError::InvalidSide;
    case ValidationError::InvalidPrice:
        return RequestError::InvalidPrice;
    case ValidationError::InvalidQuantity:
        return RequestError::InvalidQuantity;
    case ValidationError::InvalidAccountId:
        return RequestError::InvalidAccountId;
    }

    return RequestError::InvalidQuantity;
}

class IRequestValidationHandler {
public:
    virtual ~IRequestValidationHandler() = default;

    IRequestValidationHandler& set_next(
        std::unique_ptr<IRequestValidationHandler> next
    ) {
        next_ = std::move(next);
        return *next_;
    }

    [[nodiscard]] std::optional<RequestError> handle(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const {
        if (const auto error = validate_current(request, context)) {
            return error;
        }

        if (next_) {
            return next_->handle(request, context);
        }

        return std::nullopt;
    }

protected:
    [[nodiscard]] virtual std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const = 0;

private:
    std::unique_ptr<IRequestValidationHandler> next_;
};

class BasicValidationHandler final : public IRequestValidationHandler {
protected:
    [[nodiscard]] std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext&
    ) const override {
        return std::visit(
            [](const auto& command) -> std::optional<RequestError> {
                using T = std::decay_t<decltype(command)>;

                if constexpr (std::is_same_v<T, ReplaceOrder>) {
                    if (const auto error = validate(command.replacement)) {
                        return map_request_validation_error(*error);
                    }
                } else {
                    if (const auto error = validate(command)) {
                        return map_request_validation_error(*error);
                    }
                }

                return std::nullopt;
            },
            request
        );
    }
};

class OrderStateValidationHandler final
    : public IRequestValidationHandler {
protected:
    [[nodiscard]] std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const override {
        if (const auto* cancel = std::get_if<CancelOrder>(&request)) {
            const Order* existing =
                context.order_book.find_order(cancel->id);

            if (existing == nullptr) {
                return RequestError::UnknownOrder;
            }

            if (existing->account_id != cancel->account_id) {
                return RequestError::AccountOwnershipViolation;
            }
        }

        if (const auto* replace = std::get_if<ReplaceOrder>(&request)) {
            const Order* existing =
                context.order_book.find_order(replace->old_id);

            if (existing == nullptr) {
                return RequestError::UnknownOrder;
            }

            if (existing->account_id !=
                replace->replacement.account_id) {
                return RequestError::AccountOwnershipViolation;
            }
        }

        return std::nullopt;
    }
};

class MaxOrderSizeValidationHandler final
    : public IRequestValidationHandler {
protected:
    [[nodiscard]] std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const override {
        if (const auto* order = std::get_if<NewOrder>(&request)) {
            if (order->quantity > context.risk.max_order_size) {
                return RequestError::MaxOrderSizeExceeded;
            }
        }

        if (const auto* replace = std::get_if<ReplaceOrder>(&request)) {
            if (replace->replacement.quantity >
                context.risk.max_order_size) {
                return RequestError::MaxOrderSizeExceeded;
            }
        }

        return std::nullopt;
    }
};

class OrderUniquenessValidationHandler final
    : public IRequestValidationHandler {
protected:
    [[nodiscard]] std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const override {
        if (const auto* order = std::get_if<NewOrder>(&request)) {
            if (context.order_book.contains_order(order->id)) {
                return RequestError::DuplicateOrderId;
            }
        }

        if (const auto* replace = std::get_if<ReplaceOrder>(&request)) {
            if (context.order_book.contains_order(
                    replace->replacement.id)) {
                return RequestError::DuplicateOrderId;
            }
        }

        return std::nullopt;
    }
};

class PositionLimitValidationHandler final
    : public IRequestValidationHandler {
protected:
    [[nodiscard]] std::optional<RequestError> validate_current(
        const ClientRequest& request,
        const RequestValidationContext& context
    ) const override {
        if (const auto* order = std::get_if<NewOrder>(&request)) {
            if (!context.within_position_limit(
                    order->account_id,
                    order->side,
                    order->quantity,
                    std::nullopt)) {
                return RequestError::PositionLimitExceeded;
            }
        }

        if (const auto* replace = std::get_if<ReplaceOrder>(&request)) {
            const NewOrder& replacement = replace->replacement;

            if (!context.within_position_limit(
                    replacement.account_id,
                    replacement.side,
                    replacement.quantity,
                    replace->old_id)) {
                return RequestError::PositionLimitExceeded;
            }
        }

        return std::nullopt;
    }
};

#endif // CPPFIRST_REQUEST_VALIDATION_H
