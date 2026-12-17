#ifndef CPPFIRST_TCP_GATEWAY_H
#define CPPFIRST_TCP_GATEWAY_H

#include "../orderbook/request_processor.h"
#include "rate_limit_config.h"
#include "rate_limiter.h"
#include "rate_limiter_factory.h"
#include "request_submission_service.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

struct GatewayConfig {
  RateLimitConfig per_connection_rate_limit{10, 5.0};
  RateLimitConfig per_account_rate_limit{50, 20.0};

  std::shared_ptr<const IRateLimiterFactory> connection_rate_limiter_factory;
  std::shared_ptr<const IRateLimiterFactory> account_rate_limiter_factory;

  // Prototype credential store.
  // Supply secrets out-of-band; never commit them.
  std::unordered_map<AccountId, std::string> account_credentials;

  std::size_t max_connections{256};
  std::size_t request_queue_capacity{1024};
};

class TcpGateway {
public:
  explicit TcpGateway(RequestProcessor &processor, std::uint16_t port = 9000,
                      GatewayConfig config = {});

  void run();

  void stop() noexcept;

private:
  RequestProcessor &processor_;
  std::uint16_t port_;
  GatewayConfig config_;

  std::atomic<bool> stop_requested_{false};

  RequestId next_request_id_{1};
  std::uint64_t next_client_id_{1};

  MatchingWorker *worker_{nullptr};
  WorkerRequestSubmissionService submission_service_;

  std::unordered_map<AccountId, std::unique_ptr<IRateLimiter>>
      account_limiters_;

  static constexpr std::size_t max_message_size = 4096;
  static constexpr std::size_t max_output_size = 64 * 1024;

  [[nodiscard]]
  bool process_line(struct ClientSession &client, const std::string &line,
                    std::uint64_t client_sequence);

  [[nodiscard]]
  static bool queue_ordered_response(ClientSession &client,
                                     std::uint64_t client_sequence,
                                     std::string response);

  [[nodiscard]]
  static bool flush_output(ClientSession &client);
};

#endif // CPPFIRST_TCP_GATEWAY_H
