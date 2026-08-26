#include "capture/CaptureRuntime.h"

#include "audio/AudioCapture.h"
#include "audio/AudioFileSource.h"
#include "audio/SystemAudioCapture.h"
#include "core/VoiceCoreState.h"
#include "logging/Logger.h"

#include <cstdint>
#include <vector>

namespace voicecore::capture
{
namespace
{

template <typename Source>
bool CaptureFromSource(
    ::VoiceCoreHandle* handle,
    Source& source,
    const char* start_error,
    const char* stopped_error)
{
    if (!source.Open())
    {
        EmitRuntimeErrorResult(handle, source.GetLastError().empty() ? start_error : source.GetLastError());
        return false;
    }

    while (true)
    {
        {
            std::lock_guard<std::mutex> lock(handle->state_mutex);
            if (handle->stop_requested)
            {
                break;
            }
        }

        const std::vector<std::int16_t> chunk = source.ReadNextChunk();
        if (chunk.empty())
        {
            if (!source.IsOpen() || !source.GetLastError().empty())
            {
                EmitRuntimeErrorResult(
                    handle,
                    source.GetLastError().empty() ? stopped_error : source.GetLastError());
            }
            break;
        }

        bool capture_paused = false;
        {
            std::lock_guard<std::mutex> lock(handle->state_mutex);
            capture_paused = handle->capture_paused;
        }
        if (!capture_paused)
        {
            handle->audio_buffer->Write(chunk);
            handle->buffer_cv.notify_one();
        }
    }

    source.Stop();
    return true;
}

} // namespace

void CaptureLoop(::VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    voicecore::logging::Info("runtime.capture_loop", "capture thread started.");

    if (!handle->config.test_audio_path.empty())
    {
        voicecore::audio::AudioFileSource source(
            handle->config.test_audio_path,
            voicecore::core::DetermineChunkSamples(handle->config.sample_rate_hz));

        if (!source.Open())
        {
            EmitRuntimeErrorResult(handle, "Failed to open test audio input.");

            {
                std::lock_guard<std::mutex> lock(handle->state_mutex);
                handle->capture_finished = true;
            }
            handle->buffer_cv.notify_all();
            return;
        }

        while (true)
        {
            {
                std::lock_guard<std::mutex> lock(handle->state_mutex);
                if (handle->stop_requested || source.IsFinished())
                {
                    break;
                }
            }

            const std::vector<std::int16_t> chunk = source.ReadNextChunk();
            if (chunk.empty())
            {
                break;
            }
            bool capture_paused = false;
            {
                std::lock_guard<std::mutex> lock(handle->state_mutex);
                capture_paused = handle->capture_paused;
            }
            if (capture_paused)
            {
                continue;
            }

            handle->audio_buffer->Write(chunk);
            handle->buffer_cv.notify_one();
        }
    }
    else
    {
        if (handle->config.capture_source == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO)
        {
            voicecore::audio::SystemAudioCapture source(voicecore::audio::SystemAudioCaptureConfig{
                handle->config.sample_rate_hz,
                voicecore::core::DetermineChunkSamples(handle->config.sample_rate_hz)});
            CaptureFromSource(
                handle,
                source,
                "Failed to start system audio capture.",
                "System audio capture stopped unexpectedly.");
        }
        else
        {
            voicecore::audio::AudioCapture source(voicecore::audio::AudioCaptureConfig{
                handle->config.capture_device_id,
                handle->config.sample_rate_hz,
                handle->config.channel_count,
                handle->config.bits_per_sample,
                voicecore::core::DetermineChunkSamples(handle->config.sample_rate_hz)});
            CaptureFromSource(
                handle,
                source,
                "Failed to start microphone capture.",
                "Microphone capture stopped unexpectedly.");
        }
    }

    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        handle->capture_finished = true;
    }
    handle->buffer_cv.notify_all();
    voicecore::logging::Info("runtime.capture_loop", "capture thread finished.");
}

} // namespace voicecore::capture
