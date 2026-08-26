#include "audio/PreparedAudio.h"

#include <sherpa-onnx/c-api/c-api.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace voicecore::audio
{

namespace
{

constexpr std::size_t kResolveDepth = 6U;
constexpr std::size_t kRiffHeaderSize = 12U;
constexpr std::size_t kChunkHeaderSize = 8U;

struct WavMetadata
{
    std::uint32_t sample_rate_hz = 0U;
    std::uint16_t channel_count = 0U;
    std::uint16_t bits_per_sample = 0U;
};

std::filesystem::path ResolveReadablePath(const std::filesystem::path& path)
{
    if (path.empty())
    {
        return {};
    }

    if (std::filesystem::exists(path))
    {
        return path;
    }

    if (path.is_absolute())
    {
        return {};
    }

    std::filesystem::path base = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < kResolveDepth; ++depth)
    {
        const std::filesystem::path candidate = base / path;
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

std::uint16_t ReadUInt16LE(const std::vector<std::uint8_t>& data, const std::size_t offset)
{
    return static_cast<std::uint16_t>(data[offset]) |
           (static_cast<std::uint16_t>(data[offset + 1U]) << 8U);
}

std::uint32_t ReadUInt32LE(const std::vector<std::uint8_t>& data, const std::size_t offset)
{
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(data[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(data[offset + 3U]) << 24U);
}

bool HasTag(
    const std::vector<std::uint8_t>& data,
    const std::size_t offset,
    const std::string_view expected)
{
    if (offset + expected.size() > data.size())
    {
        return false;
    }

    for (std::size_t index = 0U; index < expected.size(); ++index)
    {
        if (static_cast<char>(data[offset + index]) != expected[index])
        {
            return false;
        }
    }

    return true;
}

bool TryReadWavMetadata(const std::filesystem::path& path, WavMetadata& out_metadata)
{
    out_metadata = {};
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        return false;
    }

    const std::vector<std::uint8_t> file_bytes{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()};

    if (file_bytes.size() < kRiffHeaderSize ||
        !HasTag(file_bytes, 0U, "RIFF") ||
        !HasTag(file_bytes, 8U, "WAVE"))
    {
        return false;
    }

    bool has_format_chunk = false;
    bool has_data_chunk = false;
    std::uint16_t audio_format = 0U;

    std::size_t offset = kRiffHeaderSize;
    while (offset + kChunkHeaderSize <= file_bytes.size())
    {
        const std::uint32_t chunk_size = ReadUInt32LE(file_bytes, offset + 4U);
        const std::size_t chunk_data_offset = offset + kChunkHeaderSize;
        const std::size_t padded_chunk_size = chunk_size + (chunk_size % 2U);
        if (chunk_data_offset + padded_chunk_size > file_bytes.size())
        {
            return false;
        }

        if (HasTag(file_bytes, offset, "fmt "))
        {
            if (chunk_size < 16U)
            {
                return false;
            }

            audio_format = ReadUInt16LE(file_bytes, chunk_data_offset);
            out_metadata.channel_count = ReadUInt16LE(file_bytes, chunk_data_offset + 2U);
            out_metadata.sample_rate_hz = ReadUInt32LE(file_bytes, chunk_data_offset + 4U);
            out_metadata.bits_per_sample = ReadUInt16LE(file_bytes, chunk_data_offset + 14U);
            has_format_chunk = true;
        }
        else if (HasTag(file_bytes, offset, "data"))
        {
            has_data_chunk = true;
        }

        offset = chunk_data_offset + padded_chunk_size;
    }

    return has_format_chunk &&
           has_data_chunk &&
           audio_format == 1U &&
           out_metadata.sample_rate_hz > 0U &&
           out_metadata.channel_count > 0U &&
           out_metadata.bits_per_sample > 0U;
}

std::string SanitizeModelId(std::string value)
{
    for (char& ch : value)
    {
        const bool is_valid =
            (ch >= '0' && ch <= '9') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            ch == '-' ||
            ch == '_';
        if (!is_valid)
        {
            ch = '_';
        }
    }
    return value;
}

std::string BuildSourceFingerprint(const std::filesystem::path& source_path)
{
    std::error_code ec;
    const std::uintmax_t size_bytes = std::filesystem::file_size(source_path, ec);
    if (ec)
    {
        return "size0_time0";
    }

    const auto write_time = std::filesystem::last_write_time(source_path, ec);
    if (ec)
    {
        return "size" + std::to_string(size_bytes) + "_time0";
    }

    const auto ticks = write_time.time_since_epoch().count();
    return "size" + std::to_string(size_bytes) + "_time" + std::to_string(ticks);
}

std::string PathToApiString(const std::filesystem::path& path)
{
    return path.string();
}

std::filesystem::path BuildPreparedPath(
    const std::filesystem::path& resolved_source_path,
    const voicecore::asr::AsrModelDescriptor& model)
{
    const std::string fingerprint = BuildSourceFingerprint(resolved_source_path);
    const std::string sanitized_model = SanitizeModelId(model.id);
    const std::uint32_t rate = model.required_sample_rate_hz == 0U ? 16000U : model.required_sample_rate_hz;

    const std::string stem = resolved_source_path.stem().string();
    const std::string extension = model.preferred_extension.empty() ? "wav" : model.preferred_extension;
    const std::string filename =
        stem + ".__voicecore." + sanitized_model + ".sr" + std::to_string(rate) +
        ".mono16." + fingerprint + "." + extension;
    return resolved_source_path.parent_path() / filename;
}

struct MultiChannelWaveDeleter
{
    void operator()(const SherpaOnnxMultiChannelWave* wave) const
    {
        if (wave != nullptr)
        {
            SherpaOnnxFreeMultiChannelWave(wave);
        }
    }
};

struct LinearResamplerDeleter
{
    void operator()(const SherpaOnnxLinearResampler* resampler) const
    {
        if (resampler != nullptr)
        {
            SherpaOnnxDestroyLinearResampler(resampler);
        }
    }
};

struct ResampleOutDeleter
{
    void operator()(const SherpaOnnxResampleOut* output) const
    {
        if (output != nullptr)
        {
            SherpaOnnxLinearResamplerResampleFree(output);
        }
    }
};

bool ConvertToMono(
    const SherpaOnnxMultiChannelWave& wave,
    std::vector<float>& out_samples,
    std::string& out_error)
{
    out_samples.clear();

    if (wave.num_channels <= 0 || wave.num_samples <= 0 || wave.samples == nullptr)
    {
        out_error = "Input WAV has invalid shape.";
        return false;
    }

    const auto channel_count = static_cast<std::size_t>(wave.num_channels);
    const auto sample_count = static_cast<std::size_t>(wave.num_samples);
    out_samples.reserve(sample_count);

    for (std::size_t sample_index = 0U; sample_index < sample_count; ++sample_index)
    {
        double sum = 0.0;
        for (std::size_t channel_index = 0U; channel_index < channel_count; ++channel_index)
        {
            const float* channel_samples = wave.samples[channel_index];
            if (channel_samples == nullptr)
            {
                out_error = "Input WAV channel data is missing.";
                return false;
            }
            sum += static_cast<double>(channel_samples[sample_index]);
        }
        out_samples.push_back(static_cast<float>(sum / static_cast<double>(channel_count)));
    }

    return true;
}

bool ResampleIfNeeded(
    const std::vector<float>& input,
    const std::uint32_t input_sample_rate_hz,
    const std::uint32_t output_sample_rate_hz,
    std::vector<float>& out_samples,
    std::string& out_error)
{
    out_samples.clear();

    if (input_sample_rate_hz == output_sample_rate_hz)
    {
        out_samples = input;
        return true;
    }

    const std::uint32_t min_rate_hz = std::min(input_sample_rate_hz, output_sample_rate_hz);
    const float min_freq = static_cast<float>(min_rate_hz);
    const float filter_cutoff_hz = 0.99F * 0.5F * min_freq;
    constexpr int32_t kNumZeros = 8;

    std::unique_ptr<const SherpaOnnxLinearResampler, LinearResamplerDeleter> resampler(
        SherpaOnnxCreateLinearResampler(
            static_cast<int32_t>(input_sample_rate_hz),
            static_cast<int32_t>(output_sample_rate_hz),
            filter_cutoff_hz,
            kNumZeros));
    if (!resampler)
    {
        out_error = "Failed to create sherpa-onnx audio resampler.";
        return false;
    }

    if (input.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Input WAV is too large for resampling.";
        return false;
    }

    std::unique_ptr<const SherpaOnnxResampleOut, ResampleOutDeleter> resampled(
        SherpaOnnxLinearResamplerResample(
            resampler.get(),
            input.data(),
            static_cast<int32_t>(input.size()),
            1));
    if (!resampled)
    {
        out_error = "Failed to resample prepared audio.";
        return false;
    }

    out_samples.assign(
        resampled->samples,
        resampled->samples + static_cast<std::size_t>(resampled->n));
    return true;
}

bool ConvertAudioWithSherpa(
    const std::filesystem::path& input_path,
    const std::filesystem::path& output_path,
    const std::uint32_t target_sample_rate_hz,
    std::string& out_error)
{
    const std::string input_string = PathToApiString(input_path);
    std::unique_ptr<const SherpaOnnxMultiChannelWave, MultiChannelWaveDeleter> wave(
        SherpaOnnxReadWaveMultiChannel(input_string.c_str()));
    if (!wave)
    {
        out_error = "Failed to read input audio as WAV. Expected PCM16 WAV source.";
        return false;
    }

    if (wave->sample_rate <= 0)
    {
        out_error = "Input WAV reports an invalid sample rate.";
        return false;
    }

    std::vector<float> mono_samples;
    if (!ConvertToMono(*wave, mono_samples, out_error))
    {
        return false;
    }

    std::vector<float> prepared_samples;
    if (!ResampleIfNeeded(
            mono_samples,
            static_cast<std::uint32_t>(wave->sample_rate),
            target_sample_rate_hz,
            prepared_samples,
            out_error))
    {
        return false;
    }

    if (prepared_samples.empty())
    {
        out_error = "Prepared audio is empty after conversion.";
        return false;
    }

    if (prepared_samples.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Prepared audio is too large to write.";
        return false;
    }

    const std::string output_string = PathToApiString(output_path);
    const int32_t written = SherpaOnnxWriteWave(
        prepared_samples.data(),
        static_cast<int32_t>(prepared_samples.size()),
        static_cast<int32_t>(target_sample_rate_hz),
        output_string.c_str());
    if (written == 0)
    {
        out_error = "Failed to write prepared WAV file.";
        return false;
    }

    return true;
}

bool IsSourceSuitableForModel(
    const std::filesystem::path& resolved_source_path,
    const voicecore::asr::AsrModelDescriptor& model)
{
    if (model.required_sample_rate_hz == 0U)
    {
        return true;
    }

    WavMetadata wav_metadata;
    if (!TryReadWavMetadata(resolved_source_path, wav_metadata))
    {
        return false;
    }

    return wav_metadata.sample_rate_hz == model.required_sample_rate_hz &&
           wav_metadata.channel_count == model.required_channels &&
           wav_metadata.bits_per_sample == model.required_bits_per_sample;
}

bool IsPreparedFileSuitable(
    const std::filesystem::path& prepared_path,
    const voicecore::asr::AsrModelDescriptor& model)
{
    if (!std::filesystem::exists(prepared_path))
    {
        return false;
    }

    WavMetadata wav_metadata;
    if (!TryReadWavMetadata(prepared_path, wav_metadata))
    {
        return false;
    }

    return wav_metadata.sample_rate_hz == model.required_sample_rate_hz &&
           wav_metadata.channel_count == model.required_channels &&
           wav_metadata.bits_per_sample == model.required_bits_per_sample;
}

} // namespace

bool PrepareAudioForModel(
    const std::filesystem::path& source_path,
    const voicecore::asr::AsrModelDescriptor& model,
    PreparedAudioInfo& out_info,
    std::string& out_error)
{
    out_info = {};
    out_error.clear();
    out_info.source_path = source_path;

    const std::filesystem::path resolved_source_path = ResolveReadablePath(source_path);
    if (resolved_source_path.empty() || !std::filesystem::is_regular_file(resolved_source_path))
    {
        out_error = "Input audio file was not found.";
        return false;
    }
    out_info.resolved_source_path = resolved_source_path;

    if (model.required_sample_rate_hz == 0U)
    {
        out_info.prepared_path = resolved_source_path;
        return true;
    }

    if (model.required_channels != 1U || model.required_bits_per_sample != 16U)
    {
        out_error = "Only PCM16 mono model requirements are supported for prepared audio conversion.";
        return false;
    }

    if (IsSourceSuitableForModel(resolved_source_path, model))
    {
        out_info.prepared_path = resolved_source_path;
        return true;
    }

    const std::filesystem::path prepared_path = BuildPreparedPath(resolved_source_path, model);
    out_info.prepared_path = prepared_path;
    out_info.used_prepared_audio = true;

    if (IsPreparedFileSuitable(prepared_path, model))
    {
        out_info.reused_prepared_audio = true;
        return true;
    }

    std::error_code ec;
    std::filesystem::create_directories(prepared_path.parent_path(), ec);
    if (ec)
    {
        out_error = "Failed to create prepared audio directory.";
        return false;
    }

    if (!ConvertAudioWithSherpa(
            resolved_source_path,
            prepared_path,
            model.required_sample_rate_hz,
            out_error))
    {
        return false;
    }

    if (!IsPreparedFileSuitable(prepared_path, model))
    {
        out_error = "Prepared audio file has unexpected format after in-process conversion.";
        return false;
    }

    return true;
}

} // namespace voicecore::audio
