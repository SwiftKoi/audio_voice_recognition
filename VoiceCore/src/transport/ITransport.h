#ifndef VOICECORE_TRANSPORT_ITRANSPORT_H
#define VOICECORE_TRANSPORT_ITRANSPORT_H

#include <cstdint>
#include <string>

namespace voicecore::transport
{

struct TransportResult
{
    bool success = false;
    std::string response_body;
    std::string error_message;
};

class ITransport
{
public:
    virtual ~ITransport() = default;

    virtual TransportResult Post(
        const std::string& url,
        const std::string& request_body,
        std::uint32_t timeout_ms) = 0;
};

} // namespace voicecore::transport

#endif
