#ifndef VOICECORE_AUDIO_AUDIOCAPTURE_H
#define VOICECORE_AUDIO_AUDIOCAPTURE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::audio
{

struct AudioCaptureConfig
{
    std::string device_selector;
    std::uint32_t target_sample_rate_hz = 16000U;
    std::uint16_t target_channel_count = 1U;
    std::uint16_t target_bits_per_sample = 16U;
    std::size_t chunk_samples = 160U;
};

class AudioCapture
{
public:
    explicit AudioCapture(AudioCaptureConfig config);
    ~AudioCapture();

    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;

    bool Open();
    void Stop();

    [[nodiscard]] bool IsOpen() const;
    [[nodiscard]] std::string GetLastError() const;

    std::vector<std::int16_t> ReadNextChunk();

private:
    struct Impl;

    AudioCaptureConfig config_;
    Impl* impl_;
};

} // namespace voicecore::audio

#endif
