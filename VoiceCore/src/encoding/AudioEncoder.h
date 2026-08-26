#ifndef VOICECORE_ENCODING_AUDIOENCODER_H
#define VOICECORE_ENCODING_AUDIOENCODER_H

#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::encoding
{

struct AudioFormat
{
    std::uint32_t sample_rate_hz;
    std::uint16_t channel_count;
    std::uint16_t bits_per_sample;
};

std::vector<std::uint8_t> EncodePcmToWav(
    const std::vector<std::uint8_t>& pcm_data,
    const AudioFormat& format);

std::string EncodePcmToBase64Wav(
    const std::vector<std::uint8_t>& pcm_data,
    const AudioFormat& format);

} // namespace voicecore::encoding

#endif
