#include "asr/SherpaStreamingAsrBackend.h"

namespace voicecore::asr
{

bool SherpaStreamingAsrBackend::Start(
    const ResolvedAsrProfile& profile,
    std::string& out_error)
{
    return recognizer_.Start(profile, out_error);
}

void SherpaStreamingAsrBackend::Stop()
{
    recognizer_.Stop();
}

bool SherpaStreamingAsrBackend::IsRunning() const
{
    return recognizer_.IsRunning();
}

std::string SherpaStreamingAsrBackend::ActiveModelId() const
{
    return recognizer_.ActiveModelId();
}

std::uint32_t SherpaStreamingAsrBackend::ThreadCount() const
{
    return recognizer_.ThreadCount();
}

std::uint32_t SherpaStreamingAsrBackend::ExpectedSampleRateHz() const
{
    return recognizer_.ExpectedSampleRateHz();
}

bool SherpaStreamingAsrBackend::AcceptSamples(
    const std::int16_t* samples,
    const std::size_t sample_count,
    const std::uint32_t sample_rate_hz,
    std::string& out_partial_text,
    std::string& out_error)
{
    return recognizer_.AcceptSamples(
        samples,
        sample_count,
        sample_rate_hz,
        out_partial_text,
        out_error);
}

bool SherpaStreamingAsrBackend::AcceptSamples(
    const std::vector<std::int16_t>& samples,
    const std::uint32_t sample_rate_hz,
    std::string& out_partial_text,
    std::string& out_error)
{
    return recognizer_.AcceptSamples(samples, sample_rate_hz, out_partial_text, out_error);
}

bool SherpaStreamingAsrBackend::FinalizeSegment(
    std::string& out_final_text,
    std::string& out_error)
{
    return recognizer_.FinalizeSegment(out_final_text, out_error);
}

bool SherpaStreamingAsrBackend::ResetSegment(std::string& out_error)
{
    return recognizer_.ResetSegment(out_error);
}

} // namespace voicecore::asr
