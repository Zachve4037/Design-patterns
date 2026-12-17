#ifndef CPPFIRST_GATEWAY_CONFIG_BUILDER_H
#define CPPFIRST_GATEWAY_CONFIG_BUILDER_H

#include "fixed_window_factory.h"
#include "metrics_rate_limiter_factory.h"
#include "tcp_gateway.h"
#include "token_bucket_factory.h"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

enum class RateLimiterStrategy { TokenBucket, FixedWindow };

using AccountCredentials = std::unordered_map<AccountId, std::string>;

// Builder: the Director uses only these construction steps. The unfinished
// GatewayConfig is never exposed to the client.
class IGatewayConfigBuilder {
public:
  virtual ~IGatewayConfigBuilder() = default;

  virtual void reset() = 0;
  virtual void build_connection_policy(RateLimiterStrategy strategy,
                                       RateLimitConfig limits) = 0;
  virtual void build_account_policy(RateLimiterStrategy strategy,
                                    RateLimitConfig limits) = 0;
  virtual void build_accounts(const AccountCredentials &credentials) = 0;
  virtual void build_capacity(std::size_t max_connections,
                              std::size_t request_queue_capacity) = 0;
};

// Shared construction and product ownership. Concrete Builders below implement
// the policy steps differently: plain factories versus factories with metrics.
class GatewayConfigBuilder : public IGatewayConfigBuilder {
public:
  void reset() override {
    config_ = GatewayConfig{};
    completed_steps_ = 0;
  }

  void build_accounts(const AccountCredentials &credentials) override {
    for (const auto &[account_id, secret] : credentials) {
      if (account_id == 0 || secret.empty()) {
        throw std::invalid_argument(
            "Account IDs and credentials must be non-empty");
      }
    }

    config_.account_credentials = credentials;
    completed_steps_ |= Accounts;
  }

  void build_capacity(std::size_t max_connections,
                      std::size_t request_queue_capacity) override {
    if (max_connections == 0) {
      throw std::invalid_argument("max_connections must be greater than zero");
    }
    if (request_queue_capacity == 0) {
      throw std::invalid_argument(
          "request_queue_capacity must be greater than zero");
    }

    config_.max_connections = max_connections;
    config_.request_queue_capacity = request_queue_capacity;
    completed_steps_ |= Capacity;
  }

  [[nodiscard]] GatewayConfig get_result() {
    if (completed_steps_ != AllSteps) {
      throw std::logic_error("Gateway configuration construction is incomplete");
    }

    GatewayConfig result = std::move(config_);
    reset();
    return result;
  }

protected:
  [[nodiscard]] static std::shared_ptr<const IRateLimiterFactory>
  make_strategy_factory(RateLimiterStrategy strategy) {
    switch (strategy) {
    case RateLimiterStrategy::TokenBucket:
      return std::make_shared<TokenBucketFactory>();
    case RateLimiterStrategy::FixedWindow:
      return std::make_shared<FixedWindowFactory>();
    }
    throw std::invalid_argument("Unknown rate limiter strategy");
  }

  void set_connection_policy(
      RateLimitConfig limits,
      std::shared_ptr<const IRateLimiterFactory> factory) {
    validate_policy(limits, factory);
    config_.per_connection_rate_limit = limits;
    config_.connection_rate_limiter_factory = std::move(factory);
    completed_steps_ |= ConnectionPolicy;
  }

  void set_account_policy(
      RateLimitConfig limits,
      std::shared_ptr<const IRateLimiterFactory> factory) {
    validate_policy(limits, factory);
    config_.per_account_rate_limit = limits;
    config_.account_rate_limiter_factory = std::move(factory);
    completed_steps_ |= AccountPolicy;
  }

private:
  enum BuildStep : unsigned {
    ConnectionPolicy = 1,
    AccountPolicy = 2,
    Accounts = 4,
    Capacity = 8,
    AllSteps = ConnectionPolicy | AccountPolicy | Accounts | Capacity
  };

  GatewayConfig config_;
  unsigned completed_steps_{0};

  static void validate_policy(
      const RateLimitConfig &limits,
      const std::shared_ptr<const IRateLimiterFactory> &factory) {
    if (limits.capacity == 0 || !std::isfinite(limits.refill_rate) ||
        limits.refill_rate < 0.0 ||
        limits.window_duration <= std::chrono::milliseconds::zero()) {
      throw std::invalid_argument("Invalid rate limit configuration");
    }
    if (!factory) {
      throw std::invalid_argument("Rate limiter factory must not be null");
    }
  }
};

class PlainGatewayConfigBuilder final : public GatewayConfigBuilder {
public:
  void build_connection_policy(RateLimiterStrategy strategy,
                               RateLimitConfig limits) override {
    set_connection_policy(limits, make_strategy_factory(strategy));
  }

  void build_account_policy(RateLimiterStrategy strategy,
                            RateLimitConfig limits) override {
    set_account_policy(limits, make_strategy_factory(strategy));
  }
};

class MetricsGatewayConfigBuilder final : public GatewayConfigBuilder {
public:
  void build_connection_policy(RateLimiterStrategy strategy,
                               RateLimitConfig limits) override {
    set_connection_policy(limits, std::make_shared<MetricsRateLimiterFactory>(
                                      make_strategy_factory(strategy)));
  }

  void build_account_policy(RateLimiterStrategy strategy,
                            RateLimitConfig limits) override {
    set_account_policy(limits, std::make_shared<MetricsRateLimiterFactory>(
                                   make_strategy_factory(strategy)));
  }
};

#endif // CPPFIRST_GATEWAY_CONFIG_BUILDER_H
