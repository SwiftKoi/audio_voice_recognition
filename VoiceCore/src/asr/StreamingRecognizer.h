#ifndef VOICECORE_ASR_STREAMINGRECOGNIZER_H
#define VOICECORE_ASR_STREAMINGRECOGNIZER_H

#include "asr/ModelRegistry.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct SherpaOnnxOnlineRecognizer;
struct SherpaOnnxOnlineStream;

namespace voicecore::asr
{

struct OnlineRecognizerDeleter
{
    void operator()(const SherpaOnnxOnlineRecognizer* value) const;
};

struct OnlineStreamDeleter
{
    void operator()(const SherpaOnnxOnlineStream* value) const;
};

class StreamingRecognizer
{
public:
    bool Start(
        const ResolvedAsrProfile& profile,
        std::string& out_error);
    void Stop();
    [[nodiscard]] bool IsRunning() const;
    [[nodiscard]] std::string ActiveModelId() const;
    [[nodiscard]] std::uint32_t ThreadCount() const;
    [[nodiscard]] std::uint32_t ExpectedSampleRateHz() const;

    bool AcceptSamples(
        const std::int16_t* samples,
        std::size_t sample_count,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error);
    bool AcceptSamples(
        const std::vector<std::int16_t>& samples,
        std::uint32_t sample_rate_hz,
        std::string& out_partial_text,
        std::string& out_error);

    bool FinalizeSegment(std::string& out_final_text, std::string& out_error);
    bool ResetSegment(std::string& out_error);

private:
    void ResetLocked();
    [[nodiscard]] bool IsRunningLocked() const;
    void ConvertPcm16ToFloatBufferLocked(const std::int16_t* samples, std::size_t sample_count);

    mutable std::mutex mutex_;
    std::unique_ptr<const SherpaOnnxOnlineRecognizer, OnlineRecognizerDeleter> recognizer_;
    std::unique_ptr<const SherpaOnnxOnlineStream, OnlineStreamDeleter> stream_;
    std::vector<float> float_samples_buffer_;
    AsrModelDescriptor active_model_;
    std::uint32_t thread_count_ = 1U;
    std::uint32_t max_active_paths_ = 8U;
    std::string provider_ = "cpu";
    std::uint32_t expected_sample_rate_hz_ = 0U;
    bool is_running_ = false;
};

} // namespace voicecore::asr

#endif
