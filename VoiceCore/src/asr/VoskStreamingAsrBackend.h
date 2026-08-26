#ifndef VOICECORE_ASR_VOSKSTREAMINGASRBACKEND_H
#define VOICECORE_ASR_VOSKSTREAMINGASRBACKEND_H

#include "asr/CaptureAsrBackend.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

struct VoskModel;
struct VoskRecognizer;

namespace voicecore::asr
{

struct VoskModelDeleter
{
    void operator()(VoskModel* model) const;
};

struct VoskRecognizerDeleter
{
    void operator()(VoskRecognizer* recognizer) const;
};

class VoskStreamingAsrBackend final : public CaptureAsrBackend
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
    void ResetLocked();
    [[nodiscard]] bool IsRunningLocked() const;

    mutable std::mutex mutex_;
    std::unique_ptr<VoskModel, VoskModelDeleter> model_;
    std::unique_ptr<VoskRecognizer, VoskRecognizerDeleter> recognizer_;
    AsrModelDescriptor active_model_;
    std::uint32_t thread_count_ = 1U;
    std::uint32_t expected_sample_rate_hz_ = 0U;
    std::string last_partial_text_;
    bool saw_endpoint_ = false;
    bool is_running_ = false;
};

} // namespace voicecore::asr

#endif
