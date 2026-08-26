#include "capture/CaptureRuntime.h"

#include "core/VoiceCoreState.h"
#include "logging/Logger.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace
{

constexpr std::uint32_t kLiveDecodeSilenceTailExtraMs = 220U;
constexpr std::uint32_t kLiveDecodeSilenceTailMinMs = 420U;
constexpr std::uint32_t kLiveDecodeInactivityResetMs = 2500U;

} // namespace

namespace voicecore::capture
{

void ProcessingLoop(::VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    voicecore::logging::Info("runtime.processing_loop", "processing thread started.");
    const std::size_t processing_chunk_min_samples = std::max<std::size_t>(
        1U,
        voicecore::core::DetermineChunkSamples(handle->config.sample_rate_hz));
    const std::size_t processing_chunk_pre_partial_samples = std::max<std::size_t>(
        processing_chunk_min_samples,
        processing_chunk_min_samples * 3U);
    const std::size_t processing_chunk_nominal_samples = processing_chunk_min_samples * 4U;
    const std::size_t processing_chunk_backlog_threshold_samples =
        processing_chunk_nominal_samples * 2U;
    const std::size_t processing_chunk_max_samples = std::max<std::size_t>(
        processing_chunk_nominal_samples,
        static_cast<std::size_t>(handle->config.sample_rate_hz / 2U));
    const std::uint32_t live_decode_silence_tail_ms = std::max<std::uint32_t>(
        kLiveDecodeSilenceTailMinMs,
        handle->config.vad_silence_ms + kLiveDecodeSilenceTailExtraMs);
    const std::size_t live_decode_silence_tail_samples = std::max<std::size_t>(
        1U,
        voicecore::core::MillisecondsToSamples(
            live_decode_silence_tail_ms,
            handle->config.sample_rate_hz));
    const std::size_t live_decode_inactivity_reset_samples = std::max<std::size_t>(
        1U,
        voicecore::core::MillisecondsToSamples(
            kLiveDecodeInactivityResetMs,
            handle->config.sample_rate_hz));
    bool live_decode_gate_open = false;
    std::size_t live_decode_tail_remaining_samples = 0U;
    std::size_t live_decode_inactivity_samples = 0U;

    while (true)
    {
        std::vector<std::int16_t> samples;

        {
            std::unique_lock<std::mutex> lock(handle->state_mutex);
            handle->buffer_cv.wait(
                lock,
                [handle]
                {
                    return handle->stop_requested ||
                           handle->capture_finished ||
                           (handle->audio_buffer != nullptr && handle->audio_buffer->Size() > 0U);
                });
        }

        std::size_t read_samples = processing_chunk_nominal_samples;
        const std::size_t pending_samples = handle->audio_buffer->Size();
        bool has_active_partial = false;
        {
            std::lock_guard<std::mutex> asr_lock(handle->asr_runtime_mutex);
            has_active_partial = !handle->active_streaming_partial_text.empty();
        }
        if (pending_samples == 0U)
        {
            read_samples = processing_chunk_min_samples;
        }
        else if (!has_active_partial)
        {
            read_samples = std::min(processing_chunk_pre_partial_samples, pending_samples);
        }
        else if (pending_samples < processing_chunk_nominal_samples)
        {
            read_samples = pending_samples;
        }
        if (pending_samples >= processing_chunk_backlog_threshold_samples)
        {
            read_samples = std::min(processing_chunk_max_samples, pending_samples);
        }

        samples = handle->audio_buffer->Read(read_samples);
        if (!samples.empty())
        {
            if (handle->config.use_mock_transport == 0U)
            {
                const bool speech_like_chunk = detail::ChunkLooksLikeSpeech(samples);
                if (speech_like_chunk)
                {
                    live_decode_gate_open = true;
                    live_decode_tail_remaining_samples = live_decode_silence_tail_samples;
                    live_decode_inactivity_samples = 0U;
                }
                else if (live_decode_gate_open)
                {
                    if (live_decode_tail_remaining_samples > samples.size())
                    {
                        live_decode_tail_remaining_samples -= samples.size();
                    }
                    else
                    {
                        live_decode_tail_remaining_samples = 0U;
                        live_decode_gate_open = false;
                    }
                }

                if (has_active_partial)
                {
                    live_decode_gate_open = true;
                    live_decode_tail_remaining_samples = live_decode_silence_tail_samples;
                }

                if (speech_like_chunk || live_decode_gate_open || has_active_partial)
                {
                    live_decode_inactivity_samples = 0U;
                    detail::ProcessLiveChunkWithStreamingAsr(handle, samples);
                }
                else
                {
                    live_decode_inactivity_samples += samples.size();
                    if (live_decode_inactivity_samples >= live_decode_inactivity_reset_samples)
                    {
                        std::string reset_error;
                        bool has_partial = false;
                        {
                            std::lock_guard<std::mutex> asr_lock(handle->asr_runtime_mutex);
                            has_partial = !handle->active_streaming_partial_text.empty();
                        }

                        if (!has_partial)
                        {
                            if (handle->streaming_recognizer != nullptr &&
                                handle->streaming_recognizer->ResetSegment(reset_error))
                            {
                                std::lock_guard<std::mutex> asr_lock(handle->asr_runtime_mutex);
                                handle->lagged_decode_pending_samples.clear();
                                handle->lagged_decode_controller = {};
                                handle->active_streaming_partial_text.clear();
                                handle->has_active_streaming_partial_updated_at = false;
                                handle->pending_vosk_finalize_audio_samples = 0U;
                                live_decode_inactivity_samples = 0U;
                            }
                            else if (!reset_error.empty())
                            {
                                voicecore::logging::Debug(
                                    "runtime.live_chunk",
                                    "idle reset skipped: " +
                                        voicecore::logging::TruncateForLog(reset_error));
                            }
                        }
                    }
                }
            }

            if (handle->vad_processor != nullptr)
            {
                std::vector<voicecore::vad::SpeechSegment> segments;
                {
                    std::lock_guard<std::mutex> vad_lock(handle->vad_mutex);
                    segments = handle->vad_processor->ProcessSamplesDetailed(samples);
                }
                handle->debug_total_processed_samples += samples.size();
                if (segments.empty() && handle->config.use_mock_transport == 0U)
                {
                    ++handle->debug_no_segment_chunk_streak;
                }
                else if (!segments.empty())
                {
                    handle->debug_no_segment_chunk_streak = 0U;
                    std::cerr
                        << "[voicecore][vad] emitted segments=" << segments.size()
                        << ", processed_samples=" << handle->debug_total_processed_samples
                        << '\n';
                    voicecore::logging::Debug(
                        "runtime.vad",
                        std::string("emitted segments=") + std::to_string(segments.size()) +
                            ", processed_samples=" +
                            std::to_string(handle->debug_total_processed_samples));
                }

                for (const auto& segment : segments)
                {
                    detail::OnSpeechSegmentReady(handle, segment);
                }
            }
        }

        bool should_flush_and_exit = false;
        {
            std::lock_guard<std::mutex> lock(handle->state_mutex);
            should_flush_and_exit =
                (handle->capture_finished || handle->stop_requested) &&
                handle->audio_buffer->Size() == 0U;
        }

        if (should_flush_and_exit)
        {
            if (handle->vad_processor != nullptr)
            {
                std::vector<voicecore::vad::SpeechSegment> trailing_segments;
                {
                    std::lock_guard<std::mutex> vad_lock(handle->vad_mutex);
                    trailing_segments = handle->vad_processor->FlushPendingSegmentsDetailed();
                }
                if (!trailing_segments.empty())
                {
                    std::cerr
                        << "[voicecore][vad] trailing segments on flush="
                        << trailing_segments.size()
                        << '\n';
                    voicecore::logging::Info(
                        "runtime.vad",
                        "trailing_segments=" + std::to_string(trailing_segments.size()));
                }
                for (const auto& segment : trailing_segments)
                {
                    detail::OnSpeechSegmentReady(handle, segment);
                }
            }
            break;
        }
    }

    voicecore::logging::Info("runtime.processing_loop", "processing thread finished.");
}

} // namespace voicecore::capture
