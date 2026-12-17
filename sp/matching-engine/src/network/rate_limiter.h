#ifndef CPPFIRST_RATE_LIMITER_H
#define CPPFIRST_RATE_LIMITER_H

#include <chrono>

class IRateLimiter {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    virtual ~IRateLimiter() = default;

    [[nodiscard]]
    virtual bool try_consume(TimePoint now = Clock::now()) = 0;
};

#endif // CPPFIRST_RATE_LIMITER_H
