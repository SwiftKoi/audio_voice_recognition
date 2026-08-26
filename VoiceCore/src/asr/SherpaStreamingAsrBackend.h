#ifndef VOICECORE_ASR_SHERPASTREAMINGASRBACKEND_H
#define VOICECORE_ASR_SHERPASTREAMINGASRBACKEND_H

#include "asr/CaptureAsrBackend.h"
#include "asr/StreamingRecognizer.h"

namespace voicecore::asr
{

class SherpaStreamingAsrBackend final : public CaptureAsrBackend
{
public:
    bool Start(const ResolvedAsrProfile& profile, std::string& out_error) override;
    void Stop() override;
    [[nodiscard]] bool IsRunning() const override;
    [[nodiscard]] std::string ActiveModelId() const override;
    [[nodiscard]] std::uint32_t ThreadCount() const override;
    [[nodiscard]] std::uint32_t ExpectedSampleRateHz() const override;

    bool AcceptSamples(
        const std::int16_t* samples,
        std::size_t sample_count,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error) override;
    bool AcceptSamples(
        const std::vector<std::int16_t>& samples,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error) override;

    bool FinalizeSegment(std::string& out_final_text, std::string& out_error) override;
    bool ResetSegment(std::string& out_error) override;

private:
    StreamingRecognizer recognizer_;
};

} // namespace voicecore::asr

#endif
