#ifndef CPPFIRST_RATE_LIMITER_FACTORY_H
#define CPPFIRST_RATE_LIMITER_FACTORY_H

#include "rate_limit_config.h"
#include "rate_limiter.h"

#include <memory>

class IRateLimiterFactory {
public:
    virtual ~IRateLimiterFactory() = default;

    [[nodiscard]]
    virtual std::unique_ptr<IRateLimiter> create(
        const RateLimitConfig& config
    ) const = 0;
};

#endif
