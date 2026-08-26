#include "audio/AudioBuffer.h"

#include <algorithm>
#include <limits>
namespace voicecore::audio
{

AudioBuffer::AudioBuffer(const std::size_t capacity_samples)
    : storage_(std::max<std::size_t>(capacity_samples, 1U), 0),
      capacity_samples_(std::max<std::size_t>(capacity_samples, 1U)),
      head_(0U),
      size_(0U)
{
}

std::size_t AudioBuffer::Write(const std::int16_t* samples, const std::size_t sample_count)
{
    if (samples == nullptr || sample_count == 0U)
    {
        return 0U;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    const auto ensure_capacity_for = [this](const std::size_t required_samples)
    {
        if (required_samples <= capacity_samples_)
        {
            return;
        }

        std::size_t new_capacity = capacity_samples_ == 0U ? 1U : capacity_samples_;
        while (new_capacity < required_samples)
        {
            if (new_capacity > (std::numeric_limits<std::size_t>::max() / 2U))
            {
                new_capacity = required_samples;
                break;
            }
            new_capacity *= 2U;
        }

        std::vector<std::int16_t> new_storage(new_capacity, 0);
        if (capacity_samples_ > 0U && size_ > 0U)
        {
            for (std::size_t index = 0U; index < size_; ++index)
            {
                new_storage[index] = storage_[(head_ + index) % capacity_samples_];
            }
        }

        storage_.swap(new_storage);
        capacity_samples_ = new_capacity;
        head_ = 0U;
    };

    ensure_capacity_for(size_ + sample_count);

    for (std::size_t index = 0U; index < sample_count; ++index)
    {
        const std::size_t write_position = (head_ + size_) % capacity_samples_;
        storage_[write_position] = samples[index];
        if (size_ < capacity_samples_)
        {
            ++size_;
        }
    }

    return sample_count;
}

std::size_t AudioBuffer::Write(const std::vector<std::int16_t>& samples)
{
    return Write(samples.data(), samples.size());
}

std::vector<std::int16_t> AudioBuffer::Read(const std::size_t max_samples)
{
    if (max_samples == 0U || capacity_samples_ == 0U)
    {
        return {};
    }

    std::lock_guard<std::mutex> lock(mutex_);

    const std::size_t samples_to_read = std::min(max_samples, size_);
    std::vector<std::int16_t> result(samples_to_read);

    for (std::size_t index = 0U; index < samples_to_read; ++index)
    {
        result[index] = storage_[(head_ + index) % capacity_samples_];
    }

    head_ = (head_ + samples_to_read) % capacity_samples_;
    size_ -= samples_to_read;
    return result;
}

void AudioBuffer::Clear()
{
    std::lock_guard<std::mutex> lock(mutex_);
    head_ = 0U;
    size_ = 0U;
}

std::size_t AudioBuffer::Size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
}

std::size_t AudioBuffer::Capacity() const
{
    return capacity_samples_;
}

} // namespace voicecore::audio
