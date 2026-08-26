#ifndef VOICECORE_AUDIO_AUDIOFILESOURCE_H
#define VOICECORE_AUDIO_AUDIOFILESOURCE_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace voicecore::audio
{

struct AudioFileInfo
{
    std::uint32_t sample_rate_hz = 0U;
    std::uint16_t channel_count = 0U;
    std::uint16_t bits_per_sample = 0U;
    std::size_t sample_count = 0U;
};

class AudioFileSource
{
public:
    AudioFileSource(std::filesystem::path file_path, std::size_t chunk_samples);

    bool Open();
    void Reset();

    [[nodiscard]] bool IsOpen() const;
    [[nodiscard]] bool IsFinished() const;
    [[nodiscard]] const AudioFileInfo& GetInfo() const;

    std::vector<std::int16_t> ReadNextChunk();

private:
    bool ParseWavFile(const std::vector<std::uint8_t>& file_bytes);

    std::filesystem::path file_path_;
    std::size_t chunk_samples_;
    AudioFileInfo info_;
    std::vector<std::int16_t> samples_;
    std::size_t read_offset_;
    bool is_open_;
};

} // namespace voicecore::audio

#endif
