#ifndef CPPFIRST_REQUEST_SUBMISSION_SERVICE_H
#define CPPFIRST_REQUEST_SUBMISSION_SERVICE_H

#include "matching_worker.h"

#include <cstdint>
#include <limits>

struct RequestSubmission {
  std::uint64_t client_id;
  std::uint64_t client_sequence;
  ClientRequest request;
};

enum class SubmissionStatus {
  Queued,
  AccountIdMismatch,
  ServerUnavailable,
  RequestIdExhausted,
  ServerBusy
};

class IRequestSubmissionService {
public:
  virtual ~IRequestSubmissionService() = default;

  [[nodiscard]] virtual SubmissionStatus
  submit(const RequestSubmission &request) = 0;
};

// Real Service. Called only by the gateway event-loop thread. References track
// the gateway's current worker and preserve request IDs across run() calls.
class WorkerRequestSubmissionService final : public IRequestSubmissionService {
public:
  WorkerRequestSubmissionService(MatchingWorker *&worker,
                                 RequestId &next_request_id)
      : worker_(worker), next_request_id_(next_request_id) {}

  [[nodiscard]] SubmissionStatus
  submit(const RequestSubmission &request) override {
    if (worker_ == nullptr) {
      return SubmissionStatus::ServerUnavailable;
    }
    if (next_request_id_ == 0 ||
        next_request_id_ == std::numeric_limits<RequestId>::max()) {
      return SubmissionStatus::RequestIdExhausted;
    }

    const QueuedRequest queued{request.client_id, next_request_id_,
                               request.client_sequence, request.request};
    if (!worker_->try_submit(queued)) {
      return SubmissionStatus::ServerBusy;
    }

    ++next_request_id_;
    return SubmissionStatus::Queued;
  }

private:
  MatchingWorker *&worker_;
  RequestId &next_request_id_;
};

#endif // CPPFIRST_REQUEST_SUBMISSION_SERVICE_H
