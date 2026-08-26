#include "audio/AudioFileSource.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

namespace voicecore::audio
{

namespace
{

constexpr std::size_t kRiffHeaderSize = 12U;
constexpr std::size_t kChunkHeaderSize = 8U;

std::filesystem::path ResolveReadablePath(const std::filesystem::path& file_path)
{
    if (file_path.empty())
    {
        return {};
    }

    if (std::filesystem::exists(file_path))
    {
        return file_path;
    }

    if (file_path.is_absolute())
    {
        return {};
    }

    std::filesystem::path base_path = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < 6U; ++depth)
    {
        const std::filesystem::path candidate = base_path / file_path;
        if (std::filesystem::exists(candidate))
        {
            return candidate;
        }

        if (!base_path.has_parent_path())
        {
            break;
        }
        base_path = base_path.parent_path();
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

} // namespace

AudioFileSource::AudioFileSource(std::filesystem::path file_path, const std::size_t chunk_samples)
    : file_path_(std::move(file_path)),
      chunk_samples_(chunk_samples == 0U ? 1U : chunk_samples),
      read_offset_(0U),
      is_open_(false)
{
}

bool AudioFileSource::Open()
{
    Reset();

    const std::filesystem::path resolved_path = ResolveReadablePath(file_path_);
    if (resolved_path.empty())
    {
        return false;
    }

    std::ifstream input(resolved_path, std::ios::binary);
    if (!input)
    {
        return false;
    }

    const std::vector<std::uint8_t> file_bytes{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()};

    if (file_bytes.empty())
    {
        return false;
    }

    is_open_ = ParseWavFile(file_bytes);
    if (!is_open_)
    {
        Reset();
    }

    return is_open_;
}

void AudioFileSource::Reset()
{
    info_ = {};
    samples_.clear();
    read_offset_ = 0U;
    is_open_ = false;
}

bool AudioFileSource::IsOpen() const
{
    return is_open_;
}

bool AudioFileSource::IsFinished() const
{
    return !is_open_ || read_offset_ >= samples_.size();
}

const AudioFileInfo& AudioFileSource::GetInfo() const
{
    return info_;
}

std::vector<std::int16_t> AudioFileSource::ReadNextChunk()
{
    if (!is_open_ || read_offset_ >= samples_.size())
    {
        return {};
    }

    const std::size_t remaining = samples_.size() - read_offset_;
    const std::size_t chunk_size = std::min(chunk_samples_, remaining);

    std::vector<std::int16_t> chunk(
        samples_.begin() + static_cast<std::ptrdiff_t>(read_offset_),
        samples_.begin() + static_cast<std::ptrdiff_t>(read_offset_ + chunk_size));
    read_offset_ += chunk_size;
    return chunk;
}

bool AudioFileSource::ParseWavFile(const std::vector<std::uint8_t>& file_bytes)
{
    if (file_bytes.size() < kRiffHeaderSize ||
        !HasTag(file_bytes, 0U, "RIFF") ||
        !HasTag(file_bytes, 8U, "WAVE"))
    {
        return false;
    }

    bool has_format_chunk = false;
    bool has_data_chunk = false;

    std::uint16_t audio_format = 0U;
    std::uint32_t data_size = 0U;
    std::size_t data_offset = 0U;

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
            info_.channel_count = ReadUInt16LE(file_bytes, chunk_data_offset + 2U);
            info_.sample_rate_hz = ReadUInt32LE(file_bytes, chunk_data_offset + 4U);
            info_.bits_per_sample = ReadUInt16LE(file_bytes, chunk_data_offset + 14U);
            has_format_chunk = true;
        }
        else if (HasTag(file_bytes, offset, "data"))
        {
            data_offset = chunk_data_offset;
            data_size = chunk_size;
            has_data_chunk = true;
        }

        offset = chunk_data_offset + padded_chunk_size;
    }

    if (!has_format_chunk || !has_data_chunk || audio_format != 1U)
    {
        return false;
    }

    if (info_.channel_count != 1U || info_.bits_per_sample != 16U || info_.sample_rate_hz == 0U)
    {
        return false;
    }

    if ((data_size % sizeof(std::int16_t)) != 0U)
    {
        return false;
    }

    const std::size_t sample_count = data_size / sizeof(std::int16_t);
    samples_.reserve(sample_count);

    for (std::size_t index = 0U; index < sample_count; ++index)
    {
        const std::size_t sample_offset = data_offset + (index * sizeof(std::int16_t));
        samples_.push_back(static_cast<std::int16_t>(ReadUInt16LE(file_bytes, sample_offset)));
    }

    info_.sample_count = samples_.size();
    return true;
}

} // namespace voicecore::audio
