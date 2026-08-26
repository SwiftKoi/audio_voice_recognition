#include "vad/VadProcessor.h"

#include <sherpa-onnx/c-api/c-api.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <vector>

namespace voicecore::vad
{

namespace
{

constexpr std::size_t kResolveDepth = 8U;
constexpr int32_t kDefaultWindowSize = 512;
constexpr int32_t kDefaultNumThreads = 1;
constexpr float kDefaultBufferSizeSeconds = 30.0F;

float MillisecondsToSeconds(const std::uint32_t milliseconds)
{
    return static_cast<float>(milliseconds) / 1000.0F;
}

std::filesystem::path ResolveReadablePath(const std::filesystem::path& relative_or_absolute)
{
    if (relative_or_absolute.empty())
    {
        return {};
    }

    if (std::filesystem::exists(relative_or_absolute))
    {
        return relative_or_absolute;
    }

    if (relative_or_absolute.is_absolute())
    {
        return {};
    }

    std::filesystem::path base = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < kResolveDepth; ++depth)
    {
        const std::filesystem::path candidate = base / relative_or_absolute;
        if (std::filesystem::exists(candidate))
        {
            return candidate;
        }

        if (!base.has_parent_path())
        {
            break;
        }
        base = base.parent_path();
    }

    return {};
}

std::filesystem::path ResolveSileroModelPath()
{
    constexpr std::array<const char*, 4U> kCandidates = {
        "assets/models/silero_vad/silero_vad.onnx",
        "models/silero_vad/silero_vad.onnx",
        "VoiceCore/models/silero_vad/silero_vad.onnx",
        "./silero_vad.onnx"};

    for (const char* candidate : kCandidates)
    {
        const std::filesystem::path resolved = ResolveReadablePath(candidate);
        if (!resolved.empty() && std::filesystem::is_regular_file(resolved))
        {
            return resolved;
        }
    }

    return {};
}

std::vector<float> ConvertPcm16ToFloat(const std::int16_t* samples, const std::size_t sample_count)
{
    std::vector<float> result;
    result.reserve(sample_count);
    for (std::size_t index = 0U; index < sample_count; ++index)
    {
        result.push_back(static_cast<float>(samples[index]) / 32768.0F);
    }

    return result;
}

std::int16_t ConvertFloatToPcm16(const float sample)
{
    const float clamped = std::clamp(sample, -1.0F, 1.0F);
    const float scaled = clamped * 32767.0F;
    if (scaled >= static_cast<float>(std::numeric_limits<std::int16_t>::max()))
    {
        return std::numeric_limits<std::int16_t>::max();
    }

    if (scaled <= static_cast<float>(std::numeric_limits<std::int16_t>::min()))
    {
        return std::numeric_limits<std::int16_t>::min();
    }

    return static_cast<std::int16_t>(std::lrint(scaled));
}

std::vector<SpeechSegment> DrainSegments(
    const SherpaOnnxVoiceActivityDetector* detector,
    const bool is_final)
{
    std::vector<SpeechSegment> segments;
    if (detector == nullptr)
    {
        return segments;
    }

    while (SherpaOnnxVoiceActivityDetectorEmpty(detector) == 0)
    {
        const SherpaOnnxSpeechSegment* segment =
            SherpaOnnxVoiceActivityDetectorFront(detector);

        SpeechSegment out_segment;
        out_segment.is_final = is_final;
        if (segment != nullptr && segment->samples != nullptr && segment->n > 0)
        {
            out_segment.pcm16.reserve(static_cast<std::size_t>(segment->n));
            for (int32_t index = 0; index < segment->n; ++index)
            {
                out_segment.pcm16.push_back(ConvertFloatToPcm16(segment->samples[index]));
            }

            if (segment->start > 0)
            {
                out_segment.start_sample = static_cast<std::uint64_t>(segment->start);
            }
            out_segment.end_sample =
                out_segment.start_sample + static_cast<std::uint64_t>(out_segment.pcm16.size());
        }

        if (!out_segment.pcm16.empty())
        {
            segments.push_back(std::move(out_segment));
        }

        if (segment != nullptr)
        {
            SherpaOnnxDestroySpeechSegment(segment);
        }
        SherpaOnnxVoiceActivityDetectorPop(detector);
    }

    return segments;
}

int32_t ResolveWindowSize(const std::size_t frame_samples)
{
    switch (frame_samples)
    {
    case 256U:
    case 512U:
    case 1024U:
    case 1536U:
        return static_cast<int32_t>(frame_samples);
    default:
        return kDefaultWindowSize;
    }
}

} // namespace

VadProcessor::VadProcessor(const VadConfig& config)
    : config_(config)
{
    if (config_.sample_rate_hz == 0U)
    {
        config_.sample_rate_hz = 16000U;
    }

    if (config_.start_threshold <= 0.0)
    {
        config_.start_threshold = 0.5;
    }
    config_.start_threshold = std::clamp(config_.start_threshold, 0.01, 0.99);

    if (config_.silence_ms == 0U)
    {
        config_.silence_ms = 700U;
    }

    if (config_.min_speech_ms == 0U)
    {
        config_.min_speech_ms = 150U;
    }

    const std::filesystem::path model_path = ResolveSileroModelPath();
    if (model_path.empty())
    {
        init_error_ = "Failed to locate silero_vad.onnx model.";
        return;
    }

    SherpaOnnxVadModelConfig vad_config;
    std::memset(&vad_config, 0, sizeof(vad_config));

    const std::string model_path_string = model_path.string();
    vad_config.silero_vad.model = model_path_string.c_str();
    vad_config.silero_vad.threshold = static_cast<float>(config_.start_threshold);
    vad_config.silero_vad.min_silence_duration = MillisecondsToSeconds(config_.silence_ms);
    vad_config.silero_vad.min_speech_duration = MillisecondsToSeconds(config_.min_speech_ms);
    vad_config.silero_vad.window_size = ResolveWindowSize(config_.frame_samples);
    vad_config.silero_vad.max_speech_duration = 60.0F;

    vad_config.sample_rate = static_cast<int32_t>(config_.sample_rate_hz);
    vad_config.num_threads = kDefaultNumThreads;
    vad_config.provider = "cpu";
    vad_config.debug = 0;

    detector_ = SherpaOnnxCreateVoiceActivityDetector(&vad_config, kDefaultBufferSizeSeconds);
    if (detector_ == nullptr)
    {
        init_error_ = "Failed to create Sherpa VAD detector.";
    }
}

VadProcessor::~VadProcessor()
{
    if (detector_ != nullptr)
    {
        SherpaOnnxDestroyVoiceActivityDetector(detector_);
        detector_ = nullptr;
    }
}

std::vector<std::vector<std::int16_t>> VadProcessor::ProcessSamples(
    const std::int16_t* samples,
    const std::size_t sample_count)
{
    std::vector<std::vector<std::int16_t>> completed_segments;
    for (SpeechSegment& segment : ProcessSamplesDetailed(samples, sample_count))
    {
        completed_segments.push_back(std::move(segment.pcm16));
    }

    return completed_segments;
}

std::vector<SpeechSegment> VadProcessor::ProcessSamplesDetailed(
    const std::int16_t* samples,
    const std::size_t sample_count)
{
    if (detector_ == nullptr || samples == nullptr || sample_count == 0U)
    {
        return {};
    }

    const std::vector<float> float_samples = ConvertPcm16ToFloat(samples, sample_count);
    SherpaOnnxVoiceActivityDetectorAcceptWaveform(
        detector_,
        float_samples.data(),
        static_cast<int32_t>(float_samples.size()));

    return DrainSegments(detector_, false);
}

std::vector<std::vector<std::int16_t>> VadProcessor::ProcessSamples(
    const std::vector<std::int16_t>& samples)
{
    return ProcessSamples(samples.data(), samples.size());
}

std::vector<SpeechSegment> VadProcessor::ProcessSamplesDetailed(
    const std::vector<std::int16_t>& samples)
{
    return ProcessSamplesDetailed(samples.data(), samples.size());
}

std::vector<std::vector<std::int16_t>> VadProcessor::FlushPendingSegments()
{
    std::vector<std::vector<std::int16_t>> completed_segments;
    for (SpeechSegment& segment : FlushPendingSegmentsDetailed())
    {
        completed_segments.push_back(std::move(segment.pcm16));
    }
    return completed_segments;
}

std::vector<SpeechSegment> VadProcessor::FlushPendingSegmentsDetailed()
{
    if (detector_ == nullptr)
    {
        return {};
    }

    SherpaOnnxVoiceActivityDetectorFlush(detector_);
    return DrainSegments(detector_, true);
}

void VadProcessor::Reset()
{
    if (detector_ != nullptr)
    {
        SherpaOnnxVoiceActivityDetectorReset(detector_);
    }
}

bool VadProcessor::IsReady() const
{
    return detector_ != nullptr;
}

const std::string& VadProcessor::GetInitError() const
{
    return init_error_;
}

} // namespace voicecore::vad
