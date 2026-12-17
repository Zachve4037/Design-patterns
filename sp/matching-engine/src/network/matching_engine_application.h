#ifndef CPPFIRST_MATCHING_ENGINE_APPLICATION_H
#define CPPFIRST_MATCHING_ENGINE_APPLICATION_H

#include "tcp_gateway.h"
#include "../orderbook/message_channel_simulator.h"

#include <cstdint>

// Owns and wires the application components; not a separate design pattern.
class MatchingEngineApplication {
public:
    explicit MatchingEngineApplication(
        std::uint16_t port = 9000,
        GatewayConfig config = {}
    );
    ~MatchingEngineApplication();

    MatchingEngineApplication(const MatchingEngineApplication&) = delete;
    MatchingEngineApplication& operator=(const MatchingEngineApplication&) = delete;

    void run();

    void stop() noexcept;

private:
    // The processor must outlive the gateway because
    // TcpGateway stores a reference to it.
    RequestProcessor processor_;
    OrderBookSubscriber subscriber_;
    MessageChannelSimulator channel_;
    TcpGateway gateway_;
};

#endif // CPPFIRST_MATCHING_ENGINE_APPLICATION_H
