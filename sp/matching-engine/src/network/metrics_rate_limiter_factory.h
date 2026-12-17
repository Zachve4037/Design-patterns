#ifndef CPPFIRST_METRICS_RATE_LIMITER_FACTORY_H
#define CPPFIRST_METRICS_RATE_LIMITER_FACTORY_H

#include "metrics_rate_limiter.h"
#include "rate_limiter_factory.h"

#include <memory>
#include <stdexcept>
#include <utility>

class MetricsRateLimiterFactory final : public IRateLimiterFactory {
public:
    explicit MetricsRateLimiterFactory(
        std::shared_ptr<const IRateLimiterFactory> factory
    )
        : factory_(std::move(factory)) {

        if (!factory_) {
            throw std::invalid_argument(
                "MetricsRateLimiterFactory requires a valid factory"
            );
        }
    }

    [[nodiscard]]
    std::unique_ptr<IRateLimiter> create(
        const RateLimitConfig& config
    ) const override {

        auto limiter = factory_->create(config);

        if (!limiter) {
            throw std::runtime_error(
                "Underlying factory returned a null limiter"
            );
        }

        return std::make_unique<MetricsRateLimiter>(
            std::move(limiter)
        );
    }

private:
    std::shared_ptr<const IRateLimiterFactory> factory_;
};

#endif