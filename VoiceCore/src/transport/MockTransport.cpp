#include "transport/MockTransport.h"

#include <nlohmann/json.hpp>

#include <utility>

namespace voicecore::transport
{
namespace
{

TransportResult MakeSuccess(std::string response_body)
{
    TransportResult result;
    result.success = true;
    result.response_body = std::move(response_body);
    return result;
}

TransportResult MakeFailure(std::string error_message)
{
    TransportResult result;
    result.success = false;
    result.error_message = std::move(error_message);
    return result;
}

bool IsValidRequestPayload(const std::string& request_body)
{
    try
    {
        const nlohmann::json document = nlohmann::json::parse(request_body);
        return document.is_object() &&
               document.contains("audio") &&
               document.contains("context") &&
               document.contains("vocabulary");
    }
    catch (const nlohmann::json::exception&)
    {
        return false;
    }
}

} // namespace

MockTransport::MockTransport(MockScenario scenario)
    : scenario_(scenario)
{
}

TransportResult MockTransport::Post(
    const std::string& url,
    const std::string& request_body,
    std::uint32_t timeout_ms)
{
    request_log_.push_back(request_body);

    if (url.empty())
    {
        return MakeFailure("MockTransport requires a non-empty URL.");
    }

    if (timeout_ms == 0U)
    {
        return MakeFailure("MockTransport requires a non-zero timeout.");
    }

    if (!IsValidRequestPayload(request_body))
    {
        return MakeFailure("MockTransport received an invalid request payload.");
    }

    switch (scenario_)
    {
    case MockScenario::Confirm:
        return MakeSuccess(
            R"({"resultId":"mock-confirm-1","mode":"confirm","action":"createReceipt","params":{"supplier":"Romashka LLC","date":"today"},"display":"Create receipt - Romashka LLC, today"})");
    case MockScenario::Disambiguate:
        return MakeSuccess(
            R"({"resultId":"mock-disambiguate-1","mode":"disambiguate","original":"do something with Romashka","variants":[{"action":"createReceipt","display":"Create receipt - Romashka LLC"},{"action":"showDebt","display":"Show debt for Romashka LLC"},{"action":"openCard","display":"Open Romashka LLC card"}]})");
    case MockScenario::InvalidJson:
        return MakeSuccess("{invalid json");
    case MockScenario::Timeout:
        return MakeFailure("MockTransport simulated timeout.");
    }

    return MakeFailure("MockTransport scenario is not supported.");
}

MockScenario MockTransport::GetScenario() const noexcept
{
    return scenario_;
}

const std::vector<std::string>& MockTransport::GetRequestLog() const noexcept
{
    return request_log_;
}

} // namespace voicecore::transport
