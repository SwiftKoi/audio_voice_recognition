#ifndef VOICECORE_AUDIO_AUDIOBUFFER_H
#define VOICECORE_AUDIO_AUDIOBUFFER_H

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace voicecore::audio
{

class AudioBuffer
{
public:
    explicit AudioBuffer(std::size_t capacity_samples);

    std::size_t Write(const std::int16_t* samples, std::size_t sample_count);
    std::size_t Write(const std::vector<std::int16_t>& samples);

    std::vector<std::int16_t> Read(std::size_t max_samples);

    void Clear();

    std::size_t Size() const;
    std::size_t Capacity() const;

private:
    std::vector<std::int16_t> storage_;
    std::size_t capacity_samples_;
    std::size_t head_;
    std::size_t size_;
    mutable std::mutex mutex_;
};

} // namespace voicecore::audio

#endif
