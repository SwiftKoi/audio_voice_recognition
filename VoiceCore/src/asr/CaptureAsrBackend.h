#ifndef VOICECORE_ASR_CAPTUREASRBACKEND_H
#define VOICECORE_ASR_CAPTUREASRBACKEND_H

#include "asr/ModelRegistry.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::asr
{

class CaptureAsrBackend
{
public:
    virtual ~CaptureAsrBackend() = default;

    virtual bool Start(const ResolvedAsrProfile& profile, std::string& out_error) = 0;
    virtual void Stop() = 0;
    [[nodiscard]] virtual bool IsRunning() const = 0;
    [[nodiscard]] virtual std::string ActiveModelId() const = 0;
    [[nodiscard]] virtual std::uint32_t ThreadCount() const = 0;
    [[nodiscard]] virtual std::uint32_t ExpectedSampleRateHz() const = 0;

    virtual bool AcceptSamples(
        const std::int16_t* samples,
        std::size_t sample_count,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error) = 0;
    virtual bool AcceptSamples(
        const std::vector<std::int16_t>& samples,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error) = 0;

    virtual bool FinalizeSegment(std::string& out_final_text, std::string& out_error) = 0;
    virtual bool ResetSegment(std::string& out_error) = 0;
};

} // namespace voicecore::asr

#endif
