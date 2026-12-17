#ifndef CPPFIRST_RATE_LIMIT_CONFIG_H
#define CPPFIRST_RATE_LIMIT_CONFIG_H

#include <chrono>
#include <cstddef>

struct RateLimitConfig {
    std::size_t capacity{10};
    double refill_rate{5.0};
    std::chrono::milliseconds window_duration{1000};
};

#endif
