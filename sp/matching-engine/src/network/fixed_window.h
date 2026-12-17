#ifndef CPPFIRST_FIXED_WINDOW_H
#define CPPFIRST_FIXED_WINDOW_H

#include "rate_limiter.h"

#include <chrono>
#include <cstddef>
#include <stdexcept>

class FixedWindow : public IRateLimiter {
public:
    using Clock = IRateLimiter::Clock;
    using TimePoint = IRateLimiter::TimePoint;
    using Duration = Clock::duration;

    FixedWindow(std::size_t capacity,
                Duration window_duration,
                TimePoint now = Clock::now())
        : capacity_(capacity),
          window_duration_(window_duration),
          window_start_(now),
          request_count_(0) {
        if (capacity_ == 0 ||
            window_duration_ <= Duration::zero()) {
            throw std::invalid_argument(
                "Invalid fixed window configuration");
        }
    }

    [[nodiscard]]
    bool try_consume(TimePoint now = Clock::now()) override {
        // Protect against time moving backwards.
        if (now < window_start_) {
            return false;
        }

        const auto elapsed = now - window_start_;

        if (elapsed >= window_duration_) {
            const auto elapsed_windows =
                elapsed / window_duration_;

            window_start_ +=
                window_duration_ * elapsed_windows;

            request_count_ = 0;
        }

        if (request_count_ >= capacity_) {
            return false;
        }

        ++request_count_;
        return true;
    }

private:
    std::size_t capacity_;
    Duration window_duration_;
    TimePoint window_start_;
    std::size_t request_count_;
};

#endif // CPPFIRST_FIXED_WINDOW_H
