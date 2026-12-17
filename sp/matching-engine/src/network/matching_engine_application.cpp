#include "matching_engine_application.h"

#include <utility>
#include <stdexcept>

MatchingEngineApplication::MatchingEngineApplication(
    std::uint16_t port,
    GatewayConfig config
)
    : processor_(),
      subscriber_(),
      channel_(subscriber_, MessageChannelSimulator::DeliveryMode::Immediate),
      gateway_(processor_, port, std::move(config)) {
    if (subscriber_.on_snapshot(processor_.snapshot()) !=
        SubscriberResult::SnapshotApplied) {
        throw std::logic_error("Failed to initialize the order-book subscriber");
    }

    processor_.subscribe(channel_);
}

MatchingEngineApplication::~MatchingEngineApplication() {
    processor_.unsubscribe(channel_);
}

void MatchingEngineApplication::run() {
    gateway_.run();
}

void MatchingEngineApplication::stop() noexcept {
    gateway_.stop();
}
