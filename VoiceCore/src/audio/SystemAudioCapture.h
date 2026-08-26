#ifndef VOICECORE_AUDIO_SYSTEMAUDIOCAPTURE_H
#define VOICECORE_AUDIO_SYSTEMAUDIOCAPTURE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::audio
{

struct SystemAudioCaptureConfig
{
    std::uint32_t sample_rate_hz = 16000U;
    std::size_t chunk_samples = 160U;
};

class SystemAudioCapture
{
public:
    explicit SystemAudioCapture(SystemAudioCaptureConfig config);
    ~SystemAudioCapture();

    SystemAudioCapture(const SystemAudioCapture&) = delete;
    SystemAudioCapture& operator=(const SystemAudioCapture&) = delete;

    bool Open();
    void Stop();

    [[nodiscard]] bool IsOpen() const;
    [[nodiscard]] std::string GetLastError() const;
    std::vector<std::int16_t> ReadNextChunk();

private:
    struct Impl;

    SystemAudioCaptureConfig config_;
    Impl* impl_;
};

} // namespace voicecore::audio

#endif
