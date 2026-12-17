#ifndef CPPFIRST_ORDER_BOOK_PUBLISHER_H
#define CPPFIRST_ORDER_BOOK_PUBLISHER_H

#include "order_book.h"
#include "order_book_observer.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

struct SequencedSnapshot {
    Sequence sequence;
    OrderBookSnapshot snapshot;
};

class OrderBookPublisher {
public:
    explicit OrderBookPublisher(OrderBook& book) : book_(book) {}

    [[nodiscard]]
    std::optional<OrderBookDelta> submit_order(Order order) {
        if (sequence_ == std::numeric_limits<Sequence>::max()) {
            return std::nullopt;
        }

        const OrderBookSnapshot before = book_.snapshot();

        (void)book_.process_order(std::move(order));

        return publish_changes(before);
    }

    [[nodiscard]]
    std::optional<OrderBookDelta> cancel_order(OrderId id) {
        if (sequence_ == std::numeric_limits<Sequence>::max()) {
            return std::nullopt;
        }

        const OrderBookSnapshot before = book_.snapshot();

        if (!book_.cancel_order(id)) {
            return std::nullopt;
        }

        return publish_changes(before);
    }

    // Publish changes made by the owner of the same book, including replacements.
    [[nodiscard]]
    std::optional<OrderBookDelta> publish_changes(
        const OrderBookSnapshot& before
    ) {
        if (sequence_ == std::numeric_limits<Sequence>::max()) {
            return std::nullopt;
        }

        const OrderBookSnapshot after = book_.snapshot();
        auto operations = make_operations(before, after);

        if (operations.empty()) {
            return std::nullopt;
        }

        ++sequence_;

        OrderBookDelta delta{
            sequence_,
            std::move(operations)
        };

        notify_observers(delta);

        return std::optional<OrderBookDelta>{std::move(delta)};
    }

    [[nodiscard]]
    SequencedSnapshot snapshot() const {
        return SequencedSnapshot{
            sequence_,
            book_.snapshot()
        };
    }

    [[nodiscard]]
    Sequence last_sequence() const noexcept {
        return sequence_;
    }

    [[nodiscard]]
    const OrderBook& book() const noexcept {
        return book_;
    }

    void subscribe(IOrderBookObserver& observer) {
        const auto it = std::find(
            observers_.begin(),
            observers_.end(),
            &observer
        );

        if (it == observers_.end()) {
            observers_.push_back(&observer);
        }
    }

    void unsubscribe(IOrderBookObserver& observer) {
        std::erase(observers_, &observer);
    }

private:
    // The owner must outlive the publisher; there is no second authoritative book.
    OrderBook& book_;
    Sequence sequence_{0};

    // Non-owning pointers: observers manage their own lifetime.
    std::vector<IOrderBookObserver*> observers_;

    void notify_observers(const OrderBookDelta& delta) {
        for (IOrderBookObserver* observer : observers_) {
            observer->on_delta(delta);
        }
    }

    [[nodiscard]]
    static std::vector<OrderBookOperation>
    make_operations(
        const OrderBookSnapshot& before,
        const OrderBookSnapshot& after
    ) {
        std::unordered_map<OrderId, OrderSnapshot> old_orders;
        std::unordered_map<OrderId, OrderSnapshot> new_orders;

        const auto collect = [](
            const OrderBookSnapshot& snapshot,
            auto& destination
        ) {
            for (const auto& level : snapshot.bids) {
                for (const auto& order : level.orders) {
                    destination.emplace(order.id, order);
                }
            }

            for (const auto& level : snapshot.asks) {
                for (const auto& order : level.orders) {
                    destination.emplace(order.id, order);
                }
            }
        };

        collect(before, old_orders);
        collect(after, new_orders);

        std::vector<OrderBookOperation> operations;

        const auto inspect_old_side = [&new_orders, &operations](
            const auto& levels
        ) {
            for (const auto& level : levels) {
                for (const auto& old_order : level.orders) {
                    const auto new_it = new_orders.find(old_order.id);

                    if (new_it == new_orders.end()) {
                        operations.emplace_back(
                            RemoveOrder{old_order.id}
                        );
                    } else if (!(old_order == new_it->second)) {
                        operations.emplace_back(
                            UpdateOrder{new_it->second}
                        );
                    }
                }
            }
        };

        inspect_old_side(before.bids);
        inspect_old_side(before.asks);

        const auto inspect_new_side = [&old_orders, &operations](
            const auto& levels
        ) {
            for (const auto& level : levels) {
                for (const auto& new_order : level.orders) {
                    if (!old_orders.contains(new_order.id)) {
                        operations.emplace_back(
                            AddOrder{new_order}
                        );
                    }
                }
            }
        };

        inspect_new_side(after.bids);
        inspect_new_side(after.asks);

        return operations;
    }
};

#endif
