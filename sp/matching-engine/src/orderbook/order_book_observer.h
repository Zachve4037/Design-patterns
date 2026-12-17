#ifndef CPPFIRST_ORDER_BOOK_OBSERVER_H
#define CPPFIRST_ORDER_BOOK_OBSERVER_H

#include "order_book.h"

class IOrderBookObserver {
public:
    virtual ~IOrderBookObserver() = default;

    virtual void on_delta(const OrderBookDelta& delta) = 0;
};

#endif
