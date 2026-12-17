#include "network/gateway_config_director.h"
#include "network/matching_engine_application.h"

#include <charconv>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>
#include <utility>

int main() {
  const char *account_text = std::getenv("MATCHING_ENGINE_ACCOUNT_ID");

  const char *account_secret = std::getenv("MATCHING_ENGINE_ACCOUNT_TOKEN");

  if (account_text == nullptr || account_secret == nullptr ||
      *account_secret == '\0') {

    std::cerr << "Missing account credentials. Set "
              << "MATCHING_ENGINE_ACCOUNT_ID and "
              << "MATCHING_ENGINE_ACCOUNT_TOKEN.\n";

    return 1;
  }

  AccountId account_id{};

  const std::string_view text{account_text};

  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), account_id);

  if (error != std::errc{} || end != text.data() + text.size() ||
      account_id == 0) {

    std::cerr << "Invalid account ID.\n";
    return 1;
  }

  const GatewayConfigSettings settings{
      // CONNECTION STRATEGY: keep exactly one option active.
      // .connection_strategy = RateLimiterStrategy::TokenBucket,
      .connection_strategy = RateLimiterStrategy::FixedWindow,

      // ACCOUNT STRATEGY: selected independently of the connection strategy.
      // .account_strategy = RateLimiterStrategy::TokenBucket,
      .account_strategy = RateLimiterStrategy::FixedWindow,

      .connection_limit = {10, 5.0, std::chrono::milliseconds(1000)},
      .account_limit = {50, 20.0, std::chrono::milliseconds(1000)},
      .credentials = {{account_id, account_secret}},
      .max_connections = 256,
      .request_queue_capacity = 1024,
  };

  // ==================================================
  // MATCHING ENGINE APPLICATION
  // ==================================================

  try {
    // Choose exactly one Concrete Builder. Both use the same Director.
    // PlainGatewayConfigBuilder builder;
    MetricsGatewayConfigBuilder builder;
    GatewayConfigDirector director;
    director.construct(builder, settings);
    GatewayConfig config = builder.get_result();

    MatchingEngineApplication engine(9000, std::move(config));

    std::cout << "Matching Engine starting...\n";
    std::cout << "Listening on 127.0.0.1:9000\n";

    engine.run();

  } catch (const std::exception &exception) {
    std::cerr << "Matching Engine error: " << exception.what() << '\n';

    return 1;
  }

  std::cout << "Matching Engine stopped.\n";

  return 0;
}
