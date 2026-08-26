#include "encoding/AudioEncoder.h"

#include "utils/Base64.h"

#include <cstddef>
#include <limits>

namespace voicecore::encoding
{
namespace
{

constexpr std::size_t kWavHeaderSize = 44U;

void AppendUInt16LE(std::vector<std::uint8_t>& buffer, std::uint16_t value)
{
    buffer.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    buffer.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void AppendUInt32LE(std::vector<std::uint8_t>& buffer, std::uint32_t value)
{
    buffer.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    buffer.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    buffer.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    buffer.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

bool IsValidFormat(const AudioFormat& format)
{
    if (format.sample_rate_hz == 0U || format.channel_count == 0U || format.bits_per_sample == 0U)
    {
        return false;
    }

    if ((format.bits_per_sample % 8U) != 0U)
    {
        return false;
    }

    return true;
}

} // namespace

std::vector<std::uint8_t> EncodePcmToWav(
    const std::vector<std::uint8_t>& pcm_data,
    const AudioFormat& format)
{
    if (!IsValidFormat(format))
    {
        return {};
    }

    const std::uint16_t bytes_per_sample =
        static_cast<std::uint16_t>(format.bits_per_sample / 8U);
    const std::uint32_t block_align =
        static_cast<std::uint32_t>(format.channel_count) * bytes_per_sample;

    if (block_align == 0U || (pcm_data.size() % block_align) != 0U)
    {
        return {};
    }

    const auto byte_rate_64 =
        static_cast<std::uint64_t>(format.sample_rate_hz) * block_align;
    const auto chunk_size_64 =
        static_cast<std::uint64_t>(kWavHeaderSize - 8U) + pcm_data.size();

    if (byte_rate_64 > std::numeric_limits<std::uint32_t>::max() ||
        chunk_size_64 > std::numeric_limits<std::uint32_t>::max() ||
        pcm_data.size() > std::numeric_limits<std::uint32_t>::max())
    {
        return {};
    }

    std::vector<std::uint8_t> wav_data;
    wav_data.reserve(kWavHeaderSize + pcm_data.size());

    wav_data.insert(wav_data.end(), {'R', 'I', 'F', 'F'});
    AppendUInt32LE(wav_data, static_cast<std::uint32_t>(chunk_size_64));
    wav_data.insert(wav_data.end(), {'W', 'A', 'V', 'E'});
    wav_data.insert(wav_data.end(), {'f', 'm', 't', ' '});
    AppendUInt32LE(wav_data, 16U);
    AppendUInt16LE(wav_data, 1U);
    AppendUInt16LE(wav_data, format.channel_count);
    AppendUInt32LE(wav_data, format.sample_rate_hz);
    AppendUInt32LE(wav_data, static_cast<std::uint32_t>(byte_rate_64));
    AppendUInt16LE(wav_data, static_cast<std::uint16_t>(block_align));
    AppendUInt16LE(wav_data, format.bits_per_sample);
    wav_data.insert(wav_data.end(), {'d', 'a', 't', 'a'});
    AppendUInt32LE(wav_data, static_cast<std::uint32_t>(pcm_data.size()));
    wav_data.insert(wav_data.end(), pcm_data.begin(), pcm_data.end());

    return wav_data;
}

std::string EncodePcmToBase64Wav(
    const std::vector<std::uint8_t>& pcm_data,
    const AudioFormat& format)
{
    const std::vector<std::uint8_t> wav_data = EncodePcmToWav(pcm_data, format);
    if (wav_data.empty())
    {
        return {};
    }

    return utils::Base64Encode(wav_data);
}

} // namespace voicecore::encoding
