#ifndef VOICECORE_TRANSPORT_MOCKTRANSPORT_H
#define VOICECORE_TRANSPORT_MOCKTRANSPORT_H

#include "transport/ITransport.h"

#include <vector>

namespace voicecore::transport
{

enum class MockScenario
{
    Confirm,
    Disambiguate,
    InvalidJson,
    Timeout
};

class MockTransport final : public ITransport
{
public:
    explicit MockTransport(MockScenario scenario);

    TransportResult Post(
        const std::string& url,
        const std::string& request_body,
        std::uint32_t timeout_ms) override;

    [[nodiscard]] MockScenario GetScenario() const noexcept;
    [[nodiscard]] const std::vector<std::string>& GetRequestLog() const noexcept;

private:
    MockScenario scenario_;
    std::vector<std::string> request_log_;
};

} // namespace voicecore::transport

#endif
