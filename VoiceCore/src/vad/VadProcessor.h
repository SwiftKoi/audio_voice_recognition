#ifndef VOICECORE_VAD_VADPROCESSOR_H
#define VOICECORE_VAD_VADPROCESSOR_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct SherpaOnnxVoiceActivityDetector;

namespace voicecore::vad
{

struct VadConfig
{
    std::uint32_t sample_rate_hz = 16000U;
    std::size_t frame_samples = 160U;
    double start_threshold = 0.08;
    std::uint32_t preroll_ms = 300U;
    std::uint32_t silence_ms = 700U;
    std::uint32_t min_speech_ms = 150U;
};

struct SpeechSegment
{
    std::vector<std::int16_t> pcm16;
    std::uint64_t start_sample = 0U;
    std::uint64_t end_sample = 0U;
    bool is_final = false;
};

class VadProcessor
{
public:
    explicit VadProcessor(const VadConfig& config);
    ~VadProcessor();

    VadProcessor(const VadProcessor&) = delete;
    VadProcessor& operator=(const VadProcessor&) = delete;
    VadProcessor(VadProcessor&&) = delete;
    VadProcessor& operator=(VadProcessor&&) = delete;

    std::vector<std::vector<std::int16_t>> ProcessSamples(
        const std::int16_t* samples,
        std::size_t sample_count);

    std::vector<SpeechSegment> ProcessSamplesDetailed(
        const std::int16_t* samples,
        std::size_t sample_count);

    std::vector<std::vector<std::int16_t>> ProcessSamples(
        const std::vector<std::int16_t>& samples);

    std::vector<SpeechSegment> ProcessSamplesDetailed(
        const std::vector<std::int16_t>& samples);

    std::vector<std::vector<std::int16_t>> FlushPendingSegments();
    std::vector<SpeechSegment> FlushPendingSegmentsDetailed();

    void Reset();
    [[nodiscard]] bool IsReady() const;
    [[nodiscard]] const std::string& GetInitError() const;

private:
    VadConfig config_;
    std::string init_error_;
    const SherpaOnnxVoiceActivityDetector* detector_ = nullptr;
};

} // namespace voicecore::vad

#endif
