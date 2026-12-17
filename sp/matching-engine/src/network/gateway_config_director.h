#ifndef CPPFIRST_GATEWAY_CONFIG_DIRECTOR_H
#define CPPFIRST_GATEWAY_CONFIG_DIRECTOR_H

#include "gateway_config_builder.h"

// Explicit construction inputs supplied by the client. The Concrete Builder
// creates factories; the Director only controls the construction sequence.
struct GatewayConfigSettings {
  RateLimiterStrategy connection_strategy;
  RateLimiterStrategy account_strategy;
  RateLimitConfig connection_limit;
  RateLimitConfig account_limit;
  AccountCredentials credentials;
  std::size_t max_connections;
  std::size_t request_queue_capacity;
};

// Director: the construction sequence is independent of the chosen Builder.
// The client obtains the finished product from the Builder, not the Director.
class GatewayConfigDirector {
public:
  void construct(IGatewayConfigBuilder &builder,
                 const GatewayConfigSettings &settings) const {
    builder.reset();
    builder.build_connection_policy(settings.connection_strategy,
                                     settings.connection_limit);
    builder.build_account_policy(settings.account_strategy,
                                  settings.account_limit);
    builder.build_accounts(settings.credentials);
    builder.build_capacity(settings.max_connections,
                            settings.request_queue_capacity);
  }
};

#endif // CPPFIRST_GATEWAY_CONFIG_DIRECTOR_H
