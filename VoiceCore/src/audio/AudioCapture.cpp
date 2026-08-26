#include "audio/AudioCapture.h"

#include <alsa/asoundlib.h>
#include <sherpa-onnx/c-api/c-api.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace voicecore::audio
{

namespace
{

float ClampUnitSample(const float value)
{
    return std::max(-1.0F, std::min(1.0F, value));
}

std::int16_t ToInt16Sample(const float value)
{
    const float clamped = ClampUnitSample(value);
    const float scaled =
        clamped * static_cast<float>(std::numeric_limits<std::int16_t>::max());
    return static_cast<std::int16_t>(std::lrint(scaled));
}

std::vector<std::int16_t> ConvertFloatToInt16(
    const float* data,
    const std::size_t sample_count)
{
    std::vector<std::int16_t> converted(sample_count);
    for (std::size_t i = 0; i < sample_count; ++i)
    {
        converted[i] = ToInt16Sample(data[i]);
    }
    return converted;
}

std::string ResolveAlsaDeviceName(const std::string& selector)
{
    if (selector.empty() || selector == "default" || selector == "0")
    {
        return "default";
    }

    if (selector.rfind("hw:", 0) == 0 || selector.rfind("plughw:", 0) == 0 ||
        selector.rfind("pulse", 0) == 0 || selector.rfind("pipewire", 0) == 0 ||
        selector.rfind("sysdefault", 0) == 0)
    {
        return selector;
    }

    return "plughw:" + selector;
}

} // namespace

struct AudioCapture::Impl
{
    snd_pcm_t* pcm_handle = nullptr;
    unsigned int actual_rate = 16000;
    unsigned int channels = 1;
    bool is_open = false;
    std::string last_error;
    const SherpaOnnxLinearResampler* resampler = nullptr;
    std::vector<std::int16_t> sample_queue;
};

AudioCapture::AudioCapture(AudioCaptureConfig config)
    : config_(std::move(config)),
      impl_(new Impl())
{
}

AudioCapture::~AudioCapture()
{
    Stop();
    delete impl_;
}

bool AudioCapture::Open()
{
    Stop();
    impl_->last_error.clear();

    const std::string device = ResolveAlsaDeviceName(config_.device_selector);
    int err = snd_pcm_open(&impl_->pcm_handle, device.c_str(), SND_PCM_STREAM_CAPTURE, 0);
    if (err < 0)
    {
        // Try fallback to "default" if explicit selector failed
        if (device != "default")
        {
            err = snd_pcm_open(&impl_->pcm_handle, "default", SND_PCM_STREAM_CAPTURE, 0);
        }
        if (err < 0)
        {
            impl_->last_error = std::string("Cannot open ALSA audio device: ") + snd_strerror(err);
            return false;
        }
    }

    snd_pcm_hw_params_t* hw_params = nullptr;
    snd_pcm_hw_params_alloca(&hw_params);

    err = snd_pcm_hw_params_any(impl_->pcm_handle, hw_params);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot initialize ALSA hardware parameter structure: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    err = snd_pcm_hw_params_set_access(impl_->pcm_handle, hw_params, SND_PCM_ACCESS_RW_INTERLEAVED);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot set ALSA access type: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    err = snd_pcm_hw_params_set_format(impl_->pcm_handle, hw_params, SND_PCM_FORMAT_S16_LE);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot set ALSA sample format: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    impl_->channels = config_.target_channel_count > 0 ? config_.target_channel_count : 1;
    err = snd_pcm_hw_params_set_channels(impl_->pcm_handle, hw_params, impl_->channels);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot set ALSA channel count: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    impl_->actual_rate = config_.target_sample_rate_hz > 0 ? config_.target_sample_rate_hz : 16000;
    err = snd_pcm_hw_params_set_rate_near(impl_->pcm_handle, hw_params, &impl_->actual_rate, nullptr);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot set ALSA sample rate: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    err = snd_pcm_hw_params(impl_->pcm_handle, hw_params);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot set ALSA parameters: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    if (impl_->actual_rate != config_.target_sample_rate_hz)
    {
        impl_->resampler = SherpaOnnxCreateLinearResampler(
            static_cast<int32_t>(impl_->actual_rate),
            static_cast<int32_t>(config_.target_sample_rate_hz),
            0.0F,
            6);
    }

    err = snd_pcm_prepare(impl_->pcm_handle);
    if (err < 0)
    {
        impl_->last_error = std::string("Cannot prepare ALSA interface: ") + snd_strerror(err);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
        return false;
    }

    err = snd_pcm_start(impl_->pcm_handle);
    if (err < 0 && err != -EBUSY)
    {
        // Ignore EBUSY if already started
    }

    impl_->is_open = true;
    return true;
}

void AudioCapture::Stop()
{
    if (impl_->resampler != nullptr)
    {
        SherpaOnnxDestroyLinearResampler(impl_->resampler);
        impl_->resampler = nullptr;
    }

    if (impl_->pcm_handle != nullptr)
    {
        snd_pcm_drop(impl_->pcm_handle);
        snd_pcm_close(impl_->pcm_handle);
        impl_->pcm_handle = nullptr;
    }

    impl_->sample_queue.clear();
    impl_->is_open = false;
}

bool AudioCapture::IsOpen() const
{
    return impl_->is_open && impl_->pcm_handle != nullptr;
}

std::string AudioCapture::GetLastError() const
{
    return impl_->last_error;
}

std::vector<std::int16_t> AudioCapture::ReadNextChunk()
{
    if (!IsOpen())
    {
        return {};
    }

    const std::size_t chunk_samples = config_.chunk_samples > 0 ? config_.chunk_samples : 160U;

    while (impl_->sample_queue.size() < chunk_samples)
    {
        std::vector<std::int16_t> buffer(chunk_samples * impl_->channels);
        const snd_pcm_sframes_t frames = snd_pcm_readi(
            impl_->pcm_handle,
            buffer.data(),
            static_cast<snd_pcm_uframes_t>(chunk_samples));

        if (frames < 0)
        {
            const int recover_err = snd_pcm_recover(impl_->pcm_handle, static_cast<int>(frames), 0);
            if (recover_err < 0)
            {
                impl_->last_error = std::string("ALSA read error: ") + snd_strerror(recover_err);
                Stop();
                break;
            }
            continue;
        }

        if (frames == 0)
        {
            break;
        }

        // Convert multichannel to mono if needed
        std::vector<std::int16_t> mono_samples(static_cast<std::size_t>(frames));
        if (impl_->channels == 1)
        {
            std::memcpy(mono_samples.data(), buffer.data(), static_cast<std::size_t>(frames) * sizeof(std::int16_t));
        }
        else
        {
            for (std::size_t i = 0; i < static_cast<std::size_t>(frames); ++i)
            {
                std::int32_t sum = 0;
                for (std::size_t ch = 0; ch < impl_->channels; ++ch)
                {
                    sum += buffer[i * impl_->channels + ch];
                }
                mono_samples[i] = static_cast<std::int16_t>(sum / static_cast<std::int32_t>(impl_->channels));
            }
        }

        // Resample if actual sample rate differs from target rate
        if (impl_->resampler != nullptr)
        {
            std::vector<float> float_samples(mono_samples.size());
            for (std::size_t i = 0; i < mono_samples.size(); ++i)
            {
                float_samples[i] = static_cast<float>(mono_samples[i]) / 32768.0F;
            }

            const auto* resampled = SherpaOnnxLinearResamplerResample(
                impl_->resampler,
                float_samples.data(),
                static_cast<int32_t>(float_samples.size()),
                0);

            if (resampled != nullptr)
            {
                const auto converted = ConvertFloatToInt16(
                    resampled->samples,
                    static_cast<std::size_t>(resampled->n));
                impl_->sample_queue.insert(
                    impl_->sample_queue.end(),
                    converted.begin(),
                    converted.end());
                SherpaOnnxLinearResamplerResampleFree(resampled);
            }
        }
        else
        {
            impl_->sample_queue.insert(
                impl_->sample_queue.end(),
                mono_samples.begin(),
                mono_samples.end());
        }
    }

    if (impl_->sample_queue.empty())
    {
        return {};
    }

    const std::size_t size = std::min(chunk_samples, impl_->sample_queue.size());
    std::vector<std::int16_t> result(impl_->sample_queue.begin(), impl_->sample_queue.begin() + size);
    impl_->sample_queue.erase(impl_->sample_queue.begin(), impl_->sample_queue.begin() + size);
    return result;
}

} // namespace voicecore::audio
