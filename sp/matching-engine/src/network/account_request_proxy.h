#ifndef CPPFIRST_ACCOUNT_REQUEST_PROXY_H
#define CPPFIRST_ACCOUNT_REQUEST_PROXY_H

#include "request_submission_service.h"

#include <stdexcept>
#include <type_traits>
#include <variant>

// Protection Proxy. The account comes from successful AUTH, never from the
// submitted command. Unauthorized requests never reach the Real Service.
class AccountRequestProxy final : public IRequestSubmissionService {
public:
  AccountRequestProxy(IRequestSubmissionService &service,
                      AccountId authenticated_account)
      : service_(service), authenticated_account_(authenticated_account) {
    if (authenticated_account_ == 0) {
      throw std::invalid_argument("Proxy requires an authenticated account");
    }
  }

  [[nodiscard]] SubmissionStatus
  submit(const RequestSubmission &request) override {
    const AccountId command_account = std::visit(
        [](const auto &command) -> AccountId {
          using T = std::decay_t<decltype(command)>;
          if constexpr (std::is_same_v<T, ReplaceOrder>) {
            return command.replacement.account_id;
          } else {
            return command.account_id;
          }
        },
        request.request);

    if (command_account != authenticated_account_) {
      return SubmissionStatus::AccountIdMismatch;
    }
    return service_.submit(request);
  }

private:
  IRequestSubmissionService &service_;
  const AccountId authenticated_account_;
};

#endif // CPPFIRST_ACCOUNT_REQUEST_PROXY_H
