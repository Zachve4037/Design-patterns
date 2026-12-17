#ifndef CPPFIRST_TOKEN_BUCKET_FACTORY_H
#define CPPFIRST_TOKEN_BUCKET_FACTORY_H

#include "rate_limiter_factory.h"
#include "token_bucket.h"

#include <memory>

class TokenBucketFactory final : public IRateLimiterFactory {
public:
    [[nodiscard]]
    std::unique_ptr<IRateLimiter> create(
        const RateLimitConfig& config
    ) const override {
        return std::make_unique<TokenBucket>(
            static_cast<double>(config.capacity),
            config.refill_rate
        );
    }
};

#endif
