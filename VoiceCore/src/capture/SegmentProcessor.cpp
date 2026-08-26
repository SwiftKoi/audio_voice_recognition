#include "capture/CaptureRuntime.h"

#include "core/VoiceCoreState.h"
#include "encoding/AudioEncoder.h"
#include "logging/Logger.h"
#include "request/RequestBuilder.h"
#include "response/ResponseParser.h"
#include "ai/AiSession.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>

namespace voicecore::capture::detail
{

constexpr std::uint32_t kLagMinBatchMs = 20U;
constexpr std::uint32_t kLagInitialBatchMs = 60U;
constexpr std::uint32_t kLagMaxBatchMs = 250U;
constexpr std::uint32_t kLagSoftBacklogTargetMs = 100U;
constexpr std::uint32_t kLagHardBacklogCapMs = 600U;
constexpr std::uint64_t kLagPartialEmitIntervalMs = 80U;
constexpr double kLagEwmaAlpha = 0.2;
constexpr std::uint32_t kLiveDecodePeakSpeechThreshold = 220U;
constexpr std::uint32_t kLiveDecodeMeanSpeechThreshold = 35U;

void RememberPendingResult(VoiceCoreHandle* handle, const char* result_id)
{
    if (handle == nullptr || result_id == nullptr || result_id[0] == '\0')
    {
        return;
    }

    std::lock_guard<std::mutex> lock(handle->result_mutex);
    handle->pending_result_ids.emplace_back(result_id);
}

void EmitParsedResult(VoiceCoreHandle* handle, const voicecore::response::ParsedVoiceResult& parsed)
{
    if (handle == nullptr || handle->callbacks.OnResult == nullptr)
    {
        return;
    }

    std::vector<VoiceParameter> parameter_view;
    std::vector<VoiceVariant> variant_view;
    const VoiceResult public_result = parsed.ToPublicResult(parameter_view, variant_view);

    if (public_result.mode == VOICE_RESULT_MODE_CONFIRM ||
        public_result.mode == VOICE_RESULT_MODE_DISAMBIGUATE)
    {
        RememberPendingResult(handle, public_result.result_id);
    }

    voicecore::logging::Info(
        "runtime.result",
        std::string("emit mode=") + std::to_string(static_cast<int>(public_result.mode)) +
            ", result_id=" +
            (public_result.result_id == nullptr ? std::string() : std::string(public_result.result_id)));

    handle->callbacks.OnResult(&public_result, handle->callbacks.user_data);
}

void EmitErrorResult(VoiceCoreHandle* handle, std::string error_message)
{
    const std::string log_message = error_message;
    if (handle != nullptr && !error_message.empty())
    {
        voicecore::core::SetLastError(handle, error_message);
    }

    voicecore::response::ParsedVoiceResult parsed;
    parsed.mode = VOICE_RESULT_MODE_ERROR;
    parsed.error_message = std::move(error_message);
    voicecore::logging::Error(
        "runtime.error",
        "emit: " + voicecore::logging::TruncateForLog(log_message));
    EmitParsedResult(handle, parsed);
}

void EmitTranscriptEvent(
    VoiceCoreHandle* handle,
    const std::string& text,
    const bool is_final,
    const std::uint64_t segment_index)
{
    if (handle == nullptr || text.empty())
    {
        return;
    }

    if (is_final)
    {
        std::lock_guard<std::mutex> ai_lock(handle->ai_mutex);
        if (handle->ai_session != nullptr && handle->ai_session->IsRunning())
        {
            const VoiceStatus enqueue_status = handle->ai_session->Enqueue(text);
            if (enqueue_status != VOICE_STATUS_OK)
            {
                const std::string error =
                    "Failed to enqueue final transcript for AI processing (status=" +
                    std::to_string(static_cast<int>(enqueue_status)) + ").";
                voicecore::core::SetLastError(handle, error);
                voicecore::logging::Error("runtime.ai", error);
                if (handle->callbacks.OnAiError != nullptr)
                {
                    const VoiceAiErrorEvent event{text.c_str(), error.c_str(), 0U};
                    handle->callbacks.OnAiError(&event, handle->callbacks.user_data);
                }
            }
        }
    }

    if (handle->callbacks.OnTranscript == nullptr)
    {
        return;
    }

    const VoiceTranscriptEvent event{
        text.c_str(),
        static_cast<uint8_t>(is_final ? 1U : 0U),
        segment_index};
    voicecore::logging::Debug(
        "runtime.transcript",
        std::string("emit ") + (is_final ? "final" : "partial") +
            ", segment=" + std::to_string(segment_index) +
            ", len=" + std::to_string(text.size()) +
            ", text=\"" + voicecore::logging::TruncateForLog(text) + "\"");
    handle->callbacks.OnTranscript(&event, handle->callbacks.user_data);
}

std::size_t EnsureAtLeastOneSample(const std::size_t value)
{
    return value == 0U ? 1U : value;
}

bool ChunkLooksLikeSpeech(const std::vector<std::int16_t>& samples)
{
    if (samples.empty())
    {
        return false;
    }

    std::uint64_t sum_abs = 0U;
    std::uint32_t peak_abs = 0U;
    for (const std::int16_t sample : samples)
    {
        const int value = static_cast<int>(sample);
        const std::uint32_t magnitude = static_cast<std::uint32_t>(value < 0 ? -value : value);
        sum_abs += magnitude;
        if (magnitude > peak_abs)
        {
            peak_abs = magnitude;
        }
    }

    const std::uint32_t mean_abs = static_cast<std::uint32_t>(sum_abs / samples.size());
    return peak_abs >= kLiveDecodePeakSpeechThreshold || mean_abs >= kLiveDecodeMeanSpeechThreshold;
}

void EnsureLaggedDecodeControllerInitializedLocked(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    auto& controller = handle->lagged_decode_controller;
    if (controller.initialized)
    {
        return;
    }

    controller.min_batch_samples = EnsureAtLeastOneSample(
        voicecore::core::MillisecondsToSamples(kLagMinBatchMs, handle->config.sample_rate_hz));
    controller.max_batch_samples = EnsureAtLeastOneSample(
        voicecore::core::MillisecondsToSamples(kLagMaxBatchMs, handle->config.sample_rate_hz));
    if (controller.max_batch_samples < controller.min_batch_samples)
    {
        controller.max_batch_samples = controller.min_batch_samples;
    }

    controller.soft_backlog_target_samples = EnsureAtLeastOneSample(
        voicecore::core::MillisecondsToSamples(kLagSoftBacklogTargetMs, handle->config.sample_rate_hz));
    controller.hard_backlog_cap_samples = EnsureAtLeastOneSample(
        voicecore::core::MillisecondsToSamples(kLagHardBacklogCapMs, handle->config.sample_rate_hz));
    if (controller.hard_backlog_cap_samples < controller.soft_backlog_target_samples)
    {
        controller.hard_backlog_cap_samples = controller.soft_backlog_target_samples;
    }

    const std::size_t initial_batch = EnsureAtLeastOneSample(
        voicecore::core::MillisecondsToSamples(kLagInitialBatchMs, handle->config.sample_rate_hz));
    controller.adaptive_batch_samples = std::clamp(
        initial_batch,
        controller.min_batch_samples,
        controller.max_batch_samples);
    controller.partial_emit_interval_ms = kLagPartialEmitIntervalMs;
    controller.initialized = true;
}

void ResetLaggedPartialEmitWindowLocked(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    auto& controller = handle->lagged_decode_controller;
    controller.last_partial_emit_time = {};
    controller.has_last_partial_emit_time = false;
}

std::size_t ResolveLaggedDecodeSamplesToProcessLocked(
    VoiceCoreHandle* handle,
    const std::size_t pending_samples,
    const bool flush_all)
{
    if (handle == nullptr || pending_samples == 0U)
    {
        return 0U;
    }

    if (flush_all)
    {
        return pending_samples;
    }

    EnsureLaggedDecodeControllerInitializedLocked(handle);
    const auto& controller = handle->lagged_decode_controller;

    if (pending_samples > controller.hard_backlog_cap_samples)
    {
        const std::size_t overflow = pending_samples - controller.soft_backlog_target_samples;
        const std::size_t aggressive = std::max(controller.adaptive_batch_samples, overflow);
        return std::clamp(
            aggressive,
            controller.min_batch_samples,
            controller.max_batch_samples);
    }

    if (pending_samples > controller.soft_backlog_target_samples)
    {
        const std::size_t above_target = pending_samples - controller.soft_backlog_target_samples;
        const std::size_t planned = std::min(controller.adaptive_batch_samples, above_target);
        return std::clamp(
            planned,
            controller.min_batch_samples,
            controller.max_batch_samples);
    }

    if (pending_samples >= controller.min_batch_samples)
    {
        return std::min(controller.adaptive_batch_samples, pending_samples);
    }

    return 0U;
}

void UpdateLaggedDecodeControllerAfterChunkLocked(
    VoiceCoreHandle* handle,
    const std::size_t decoded_samples,
    const double decode_ms,
    const std::size_t pending_samples_after_decode)
{
    if (handle == nullptr || decoded_samples == 0U)
    {
        return;
    }

    EnsureLaggedDecodeControllerInitializedLocked(handle);
    auto& controller = handle->lagged_decode_controller;
    ++controller.decode_calls;

    const double audio_ms = std::max(
        1.0,
        static_cast<double>(decoded_samples) * 1000.0 /
            static_cast<double>(handle->config.sample_rate_hz));
    const double chunk_rtf = decode_ms / audio_ms;
    if (controller.decode_calls == 1U)
    {
        controller.decode_ema_ms = decode_ms;
        controller.rtf_ema = chunk_rtf;
    }
    else
    {
        controller.decode_ema_ms =
            (1.0 - kLagEwmaAlpha) * controller.decode_ema_ms + kLagEwmaAlpha * decode_ms;
        controller.rtf_ema =
            (1.0 - kLagEwmaAlpha) * controller.rtf_ema + kLagEwmaAlpha * chunk_rtf;
    }

    const std::size_t step_samples = std::max<std::size_t>(1U, controller.min_batch_samples / 2U);
    if (pending_samples_after_decode > controller.hard_backlog_cap_samples)
    {
        const std::size_t overflow = pending_samples_after_decode - controller.soft_backlog_target_samples;
        const std::size_t aggressive_batch =
            std::max(controller.adaptive_batch_samples + step_samples, overflow);
        controller.adaptive_batch_samples = std::clamp(
            aggressive_batch,
            controller.min_batch_samples,
            controller.max_batch_samples);
    }
    else if (controller.rtf_ema > 1.05)
    {
        controller.adaptive_batch_samples = std::min(
            controller.max_batch_samples,
            controller.adaptive_batch_samples + step_samples);
    }
    else if (controller.rtf_ema < 0.45 &&
             pending_samples_after_decode < controller.soft_backlog_target_samples / 2U)
    {
        if (controller.adaptive_batch_samples > controller.min_batch_samples)
        {
            controller.adaptive_batch_samples = std::max(
                controller.min_batch_samples,
                controller.adaptive_batch_samples - step_samples);
        }
    }
}

bool ShouldEmitLaggedPartialLocked(
    VoiceCoreHandle* handle,
    const std::string& current_partial_text,
    const std::string& previous_partial_text)
{
    if (handle == nullptr || current_partial_text.empty() || current_partial_text == previous_partial_text)
    {
        return false;
    }

    EnsureLaggedDecodeControllerInitializedLocked(handle);
    auto& controller = handle->lagged_decode_controller;
    const auto now = std::chrono::steady_clock::now();

    if (!controller.has_last_partial_emit_time)
    {
        controller.last_partial_emit_time = now;
        controller.has_last_partial_emit_time = true;
        return true;
    }

    const auto elapsed_ms = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            now - controller.last_partial_emit_time)
            .count());
    const bool backlog_is_critical =
        handle->lagged_decode_pending_samples.size() > controller.hard_backlog_cap_samples;
    const bool text_grew_substantially =
        current_partial_text.size() >= previous_partial_text.size() + 12U;
    if (elapsed_ms >= controller.partial_emit_interval_ms ||
        backlog_is_critical ||
        text_grew_substantially)
    {
        controller.last_partial_emit_time = now;
        return true;
    }

    return false;
}

bool DrainLaggedStreamingAsr(
    VoiceCoreHandle* handle,
    const bool flush_all,
    const bool emit_partials,
    std::string& out_error)
{
    out_error.clear();
    if (handle == nullptr)
    {
        return true;
    }

    while (true)
    {
        std::vector<std::int16_t> decode_chunk;
        std::string partial_text;
        std::string previous_partial_text;
        std::uint64_t segment_index = 0U;
        bool should_emit_partial = false;
        std::size_t pending_samples_after_decode = 0U;
        double decode_ms = 0.0;

        {
            std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
            if (!handle->streaming_asr_running || handle->streaming_recognizer == nullptr)
            {
                return true;
            }

            const std::size_t pending_samples = handle->lagged_decode_pending_samples.size();
            if (pending_samples == 0U)
            {
                return true;
            }

            const std::size_t samples_to_decode = ResolveLaggedDecodeSamplesToProcessLocked(
                handle,
                pending_samples,
                flush_all);

            if (samples_to_decode == 0U)
            {
                return true;
            }

            decode_chunk.reserve(samples_to_decode);
            for (std::size_t index = 0U; index < samples_to_decode; ++index)
            {
                decode_chunk.push_back(handle->lagged_decode_pending_samples.front());
                handle->lagged_decode_pending_samples.pop_front();
            }
            segment_index = handle->next_transcript_segment_index;
            previous_partial_text = handle->active_streaming_partial_text;
        }

        const auto decode_started_at = std::chrono::steady_clock::now();
        if (!handle->streaming_recognizer->AcceptSamples(
                decode_chunk,
                handle->config.sample_rate_hz,
                partial_text,
                out_error))
        {
            return false;
        }
        const auto decode_finished_at = std::chrono::steady_clock::now();
        decode_ms = std::chrono::duration<double, std::milli>(
            decode_finished_at - decode_started_at)
            .count();

        {
            std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
            if (!handle->streaming_asr_running || handle->streaming_recognizer == nullptr)
            {
                return true;
            }

            pending_samples_after_decode = handle->lagged_decode_pending_samples.size();
            UpdateLaggedDecodeControllerAfterChunkLocked(
                handle,
                decode_chunk.size(),
                decode_ms,
                pending_samples_after_decode);

            const bool partial_changed =
                !partial_text.empty() && partial_text != previous_partial_text;
            if (partial_changed)
            {
                handle->active_streaming_partial_text = partial_text;
                handle->active_streaming_partial_updated_at = std::chrono::steady_clock::now();
                handle->has_active_streaming_partial_updated_at = true;
                should_emit_partial =
                    emit_partials &&
                    ShouldEmitLaggedPartialLocked(handle, partial_text, previous_partial_text);
            }
        }

        if (should_emit_partial)
        {
            EmitTranscriptEvent(handle, partial_text, false, segment_index);
        }

        if (!flush_all && pending_samples_after_decode == 0U)
        {
            return true;
        }
    }
}

void ProcessSegment(VoiceCoreHandle* handle, const std::vector<std::int16_t>& segment)
{
    if (handle == nullptr || segment.empty() || handle->transport == nullptr)
    {
        return;
    }

    const auto* byte_begin = reinterpret_cast<const std::uint8_t*>(segment.data());
    const std::vector<std::uint8_t> pcm_bytes(
        byte_begin,
        byte_begin + (segment.size() * sizeof(std::int16_t)));

    const std::string audio_base64 = voicecore::encoding::EncodePcmToBase64Wav(
        pcm_bytes,
        voicecore::core::MakeAudioFormat(handle->config));

    const std::string request_json = voicecore::request::BuildRequestJson(
        audio_base64,
        handle->active_context.ToPublic(),
        handle->active_vocabulary.ToPublic());

    if (request_json.empty())
    {
        EmitErrorResult(handle, "Failed to build request JSON.");
        return;
    }

    const auto transport_result = handle->transport->Post(
        handle->config.server_url,
        request_json,
        handle->config.request_timeout_ms);

    if (!transport_result.success)
    {
        EmitErrorResult(handle, transport_result.error_message);
        return;
    }

    EmitParsedResult(
        handle,
        voicecore::response::ParseResponseJson(transport_result.response_body));
}

void ProcessSegmentWithStreamingAsr(
    VoiceCoreHandle* handle,
    const voicecore::vad::SpeechSegment& segment)
{
    if (handle == nullptr || segment.pcm16.empty())
    {
        return;
    }

    std::string final_text;
    std::string error_message;
    std::uint64_t segment_index = 0U;
    bool ok = false;

    bool lagged_decode_active = false;
    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        lagged_decode_active = handle->active_capture_lagged_decoding;
    }

    if (lagged_decode_active)
    {
        if (!DrainLaggedStreamingAsr(handle, true, false, error_message))
        {
            voicecore::logging::Error(
                "runtime.segment",
                "lagged flush failed: " + voicecore::logging::TruncateForLog(error_message));
            std::cerr << "[voicecore][asr] lagged flush failed: " << error_message << '\n';
            EmitErrorResult(handle, std::move(error_message));
            return;
        }
    }

    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        if (!handle->streaming_asr_running || handle->streaming_recognizer == nullptr)
        {
            error_message = "Streaming ASR runtime is not running.";
        }
    }

    if (error_message.empty() && !handle->streaming_recognizer->FinalizeSegment(final_text, error_message))
    {
        // error_message is set by runtime
    }
    else if (error_message.empty())
    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        segment_index = handle->next_transcript_segment_index++;
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
        ResetLaggedPartialEmitWindowLocked(handle);
        ok = true;
    }

    if (!ok)
    {
        voicecore::logging::Error(
            "runtime.segment",
            "finalize failed: " + voicecore::logging::TruncateForLog(error_message));
        std::cerr << "[voicecore][asr] segment decode failed: " << error_message << '\n';
        EmitErrorResult(handle, std::move(error_message));
        return;
    }

    std::cerr
        << "[voicecore][vad] segment ready: samples=" << segment.pcm16.size()
        << ", start=" << segment.start_sample
        << ", end=" << segment.end_sample
        << ", final=" << (segment.is_final ? 1 : 0)
        << '\n';
    std::cerr
        << "[voicecore][asr] finalize result: final_len=" << final_text.size()
        << ", segment_index=" << segment_index
        << '\n';
    voicecore::logging::Info(
        "runtime.segment",
        "finalized segment=" + std::to_string(segment_index) +
            ", vad_samples=" + std::to_string(segment.pcm16.size()) +
            ", final_len=" + std::to_string(final_text.size()));

    if (!final_text.empty())
    {
        EmitTranscriptEvent(handle, final_text, true, segment_index);
    }
    else
    {
        const std::string empty_result_error =
            "ASR produced no final text for the completed speech segment; nothing was sent to AI.";
        voicecore::core::SetLastError(handle, empty_result_error);
        voicecore::logging::Warn("runtime.asr", empty_result_error);
        std::cerr << "[voicecore][asr] " << empty_result_error << '\n';

        std::lock_guard<std::mutex> ai_lock(handle->ai_mutex);
        if (handle->ai_session != nullptr && handle->ai_session->IsRunning() &&
            handle->callbacks.OnAiError != nullptr)
        {
            const VoiceAiErrorEvent event{
                "",
                empty_result_error.c_str(),
                0U};
            handle->callbacks.OnAiError(&event, handle->callbacks.user_data);
        }
    }
}

void ProcessLiveChunkWithStreamingAsr(
    VoiceCoreHandle* handle,
    const std::vector<std::int16_t>& samples)
{
    if (handle == nullptr || samples.empty())
    {
        return;
    }

    std::vector<std::int16_t> decode_samples = samples;
    bool lagged_decode_active = false;
    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        if (!handle->streaming_asr_running || handle->streaming_recognizer == nullptr)
        {
            return;
        }

        lagged_decode_active = handle->active_capture_lagged_decoding;
        if (lagged_decode_active)
        {
            EnsureLaggedDecodeControllerInitializedLocked(handle);
            handle->lagged_decode_pending_samples.insert(
                handle->lagged_decode_pending_samples.end(),
                samples.begin(),
                samples.end());
        }
        else if (!handle->lagged_decode_pending_samples.empty())
        {
            decode_samples.reserve(handle->lagged_decode_pending_samples.size() + samples.size());
            decode_samples.assign(
                handle->lagged_decode_pending_samples.begin(),
                handle->lagged_decode_pending_samples.end());
            decode_samples.insert(decode_samples.end(), samples.begin(), samples.end());
            handle->lagged_decode_pending_samples.clear();
        }
    }

    std::string partial_text;
    std::string error_message;
    std::uint64_t segment_index = 0U;
    bool should_emit_partial = false;

    if (lagged_decode_active)
    {
        if (!DrainLaggedStreamingAsr(handle, false, true, error_message))
        {
            voicecore::logging::Error(
                "runtime.live_chunk",
                "lagged decode failed: " + voicecore::logging::TruncateForLog(error_message));
            std::cerr << "[voicecore][asr] lagged decode failed: " << error_message << '\n';
            EmitErrorResult(handle, std::move(error_message));
        }
        return;
    }

    if (!handle->streaming_recognizer->AcceptSamples(
            decode_samples,
            handle->config.sample_rate_hz,
            partial_text,
            error_message))
    {
        voicecore::logging::Error(
            "runtime.live_chunk",
            "decode failed: " + voicecore::logging::TruncateForLog(error_message));
        std::cerr << "[voicecore][asr] live chunk decode failed: " << error_message << '\n';
        EmitErrorResult(handle, std::move(error_message));
        return;
    }

    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        if (!handle->streaming_asr_running || handle->streaming_recognizer == nullptr)
        {
            return;
        }

        should_emit_partial =
            !partial_text.empty() && partial_text != handle->active_streaming_partial_text;
        if (should_emit_partial)
        {
            handle->active_streaming_partial_text = partial_text;
            handle->active_streaming_partial_updated_at = std::chrono::steady_clock::now();
            handle->has_active_streaming_partial_updated_at = true;
        }
        segment_index = handle->next_transcript_segment_index;
    }

    if (should_emit_partial)
    {
        EmitTranscriptEvent(handle, partial_text, false, segment_index);
    }
}

void OnSpeechSegmentReady(
    VoiceCoreHandle* handle,
    const voicecore::vad::SpeechSegment& segment)
{
    if (handle == nullptr || segment.pcm16.empty())
    {
        return;
    }

    voicecore::logging::Info(
        "runtime.vad",
        std::string("segment_ready samples=") + std::to_string(segment.pcm16.size()) +
            ", is_final=" + (segment.is_final ? "1" : "0") +
            ", start=" + std::to_string(segment.start_sample) +
            ", end=" + std::to_string(segment.end_sample));

    if (handle->config.use_mock_transport != 0U)
    {
        ProcessSegment(handle, segment.pcm16);
        return;
    }

    ProcessSegmentWithStreamingAsr(handle, segment);
}

} // namespace voicecore::capture::detail

namespace voicecore::capture
{

void EmitRuntimeErrorResult(::VoiceCoreHandle* handle, std::string message)
{
    detail::EmitErrorResult(handle, std::move(message));
}

} // namespace voicecore::capture

