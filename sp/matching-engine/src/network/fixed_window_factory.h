#ifndef CPPFIRST_FIXED_WINDOW_FACTORY_H
#define CPPFIRST_FIXED_WINDOW_FACTORY_H

#include "rate_limiter_factory.h"
#include "fixed_window.h"

#include <chrono>
#include <memory>

class FixedWindowFactory final : public IRateLimiterFactory {
public:
    [[nodiscard]]
    std::unique_ptr<IRateLimiter> create(
        const RateLimitConfig& config
    ) const override {
        const auto duration =
            std::chrono::duration_cast<IRateLimiter::Clock::duration>(
                config.window_duration
            );

        return std::make_unique<FixedWindow>(
            config.capacity,
            duration
        );
    }
};

#endif
