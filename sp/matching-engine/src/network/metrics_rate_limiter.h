#ifndef CPPFIRST_METRICS_RATE_LIMITER_H
#define CPPFIRST_METRICS_RATE_LIMITER_H

#include "rate_limiter.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>

class MetricsRateLimiter final : public IRateLimiter {
public:
    explicit MetricsRateLimiter(std::unique_ptr<IRateLimiter> limiter)
        : limiter_(std::move(limiter)) {

        if (!limiter_) {
            throw std::invalid_argument(
                "MetricsRateLimiter requires a valid limiter"
            );
        }
    }

    [[nodiscard]]
    bool try_consume(TimePoint now = Clock::now()) override {
        const bool accepted = limiter_->try_consume(now);

        if (accepted) {
            accepted_count_.fetch_add(1, std::memory_order_relaxed);
        } else {
            rejected_count_.fetch_add(1, std::memory_order_relaxed);
        }

        return accepted;
    }

    [[nodiscard]]
    std::uint64_t accepted_count() const noexcept {
        return accepted_count_.load(std::memory_order_relaxed);
    }

    [[nodiscard]]
    std::uint64_t rejected_count() const noexcept {
        return rejected_count_.load(std::memory_order_relaxed);
    }

private:
    std::unique_ptr<IRateLimiter> limiter_;

    std::atomic<std::uint64_t> accepted_count_{0};
    std::atomic<std::uint64_t> rejected_count_{0};
};

#endif