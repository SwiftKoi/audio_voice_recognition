#include "core/VoiceCoreState.h"
#include "core/VoiceCoreImpl.h"

#include "asr/CaptureAsrBackendFactory.h"
#include "logging/Logger.h"
#include "capture/CaptureRuntime.h"
#include "ai/AiSession.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>

namespace
{

constexpr std::uint32_t kDefaultAsrThreadCount = 1U;
constexpr std::uint32_t kDefaultStreamingMaxActivePaths = 8U;

bool IsValidEncoder(const VoiceAsrEncoder encoder)
{
    return encoder == VOICE_ASR_ENCODER_AUTO ||
           encoder == VOICE_ASR_ENCODER_INT8 ||
           encoder == VOICE_ASR_ENCODER_FP32;
}

bool IsValidDecodingMethod(const VoiceAsrDecodingMethod method)
{
    return method == VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH ||
           method == VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH;
}


std::optional<voicecore::asr::AsrUseCase> ToUseCase(const VoiceAsrProfileScope scope)
{
    switch (scope)
    {
    case VOICE_ASR_PROFILE_SCOPE_CAPTURE:
        return voicecore::asr::AsrUseCase::CaptureStreaming;
    case VOICE_ASR_PROFILE_SCOPE_RUNTIME:
        return voicecore::asr::AsrUseCase::PersistentRuntime;
    default:
        return std::nullopt;
    }
}

voicecore::asr::AsrProfileOverrides* SelectOverrides(
    VoiceCoreHandle* handle,
    const VoiceAsrProfileScope scope)
{
    if (handle == nullptr)
    {
        return nullptr;
    }

    switch (scope)
    {
    case VOICE_ASR_PROFILE_SCOPE_CAPTURE:
        return &handle->capture_profile_overrides;
    case VOICE_ASR_PROFILE_SCOPE_RUNTIME:
        return &handle->runtime_profile_overrides;
    default:
        return nullptr;
    }
}

bool ResolveProfileForScope(
    VoiceCoreHandle* handle,
    const VoiceAsrProfileScope scope,
    voicecore::asr::ResolvedAsrProfile& out_profile)
{
    if (handle == nullptr)
    {
        return false;
    }

    const auto use_case = ToUseCase(scope);
    if (!use_case.has_value())
    {
        voicecore::core::SetLastError(handle, "Invalid ASR profile scope.");
        return false;
    }

    const auto* overrides = SelectOverrides(handle, scope);
    if (overrides == nullptr)
    {
        voicecore::core::SetLastError(handle, "Invalid ASR profile scope.");
        return false;
    }

    std::string error_message;
    if (!handle->model_registry.ResolveProfile(*use_case, *overrides, out_profile, error_message))
    {
        voicecore::core::SetLastError(handle, std::move(error_message));
        return false;
    }

    return true;
}

bool SupportsLaggedCaptureDecoding(const voicecore::asr::AsrModelDescriptor* model)
{
    if (model == nullptr)
    {
        return false;
    }

    switch (model->capture_backend)
    {
    case voicecore::asr::CaptureAsrBackendKind::SherpaOnlineTransducer:
        return true;
    case voicecore::asr::CaptureAsrBackendKind::VoskKaldi:
    default:
        return false;
    }
}


void ApplyCaptureLaggedDecodingPreference(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    const voicecore::asr::AsrModelDescriptor* model = nullptr;
    voicecore::asr::ResolvedAsrProfile capture_profile;
    std::string ignored_error;
    if (handle->model_registry.ResolveProfile(
            voicecore::asr::AsrUseCase::CaptureStreaming,
            handle->capture_profile_overrides,
            capture_profile,
            ignored_error) &&
        capture_profile.model != nullptr)
    {
        model = capture_profile.model;
    }
    else if (!handle->active_streaming_asr_model_id.empty())
    {
        model = handle->model_registry.FindById(handle->active_streaming_asr_model_id);
    }
    if (model == nullptr)
    {
        model = handle->model_registry.DefaultForUseCase(voicecore::asr::AsrUseCase::CaptureStreaming);
    }

    const bool model_default = model != nullptr && model->defaults.enable_lagged_streaming;
    const bool requested =
        handle->capture_lagged_decoding_override.value_or(model_default);
    if (requested && !SupportsLaggedCaptureDecoding(model))
    {
        handle->active_capture_lagged_decoding = false;
        if (model != nullptr)
        {
            voicecore::logging::Warn(
                "core.capture",
                "lagged decoding is not supported for selected capture backend/model; forcing off. model=" +
                    model->id);
        }
    }
    else
    {
        handle->active_capture_lagged_decoding = requested;
    }
}

voicecore::asr::PersistentRecognizer* EnsurePersistentRecognizer(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return nullptr;
    }

    if (handle->persistent_recognizer == nullptr)
    {
        handle->persistent_recognizer = std::make_unique<voicecore::asr::PersistentRecognizer>();
    }

    return handle->persistent_recognizer.get();
}

} // namespace

namespace voicecore::core
{

VoiceCoreHandle* Initialize(
    const VoiceConfig* config,
    const VoiceCallbacks* callbacks)
{
    if (config == nullptr || callbacks == nullptr)
    {
        return nullptr;
    }

    auto* handle = new VoiceCoreHandle();
    handle->callbacks = *callbacks;
    handle->ai_session = std::make_unique<voicecore::ai::AiSession>();
    handle->config = voicecore::core::MakeOwnedConfig(*config);
    voicecore::logging::Configure(handle->config.log_path);
    voicecore::logging::Info(
        "core.init",
        std::string("initialize sample_rate=") + std::to_string(handle->config.sample_rate_hz) +
            ", channels=" + std::to_string(handle->config.channel_count) +
            ", bits=" + std::to_string(handle->config.bits_per_sample) +
            ", log_path=" + handle->config.log_path);
    return handle;
}

VoiceStatus StartCapture(
    VoiceCoreHandle* handle,
    const VoiceContext* context,
    const VoiceVocabulary* vocabulary)
{
    if (handle == nullptr || context == nullptr || vocabulary == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    voicecore::logging::Info("core.capture", "StartCapture called.");

    std::string init_error_message;
    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        if (handle->is_capturing)
        {
            return VOICE_STATUS_INVALID_STATE;
        }

        if (handle->config.use_mock_transport != 0U && handle->config.server_url.empty())
        {
            return VOICE_STATUS_INVALID_ARGUMENT;
        }

        handle->active_context = voicecore::core::MakeOwnedContext(*context);
        handle->active_vocabulary = voicecore::core::MakeOwnedVocabulary(*vocabulary);
        handle->audio_buffer = std::make_unique<voicecore::audio::AudioBuffer>(
            std::max<std::size_t>(
                voicecore::core::MillisecondsToSamples(
                    handle->config.audio_buffer_ms,
                    handle->config.sample_rate_hz),
                voicecore::core::DetermineChunkSamples(handle->config.sample_rate_hz)));
        handle->vad_processor = std::make_unique<voicecore::vad::VadProcessor>(
            voicecore::core::MakeVadConfig(handle->config));
        if (handle->vad_processor == nullptr || !handle->vad_processor->IsReady())
        {
            init_error_message =
                handle->vad_processor == nullptr
                    ? "Failed to initialize VAD processor."
                    : handle->vad_processor->GetInitError();
            handle->audio_buffer.reset();
            handle->vad_processor.reset();
        }
    }

    if (!init_error_message.empty())
    {
        voicecore::logging::Error(
            "core.capture",
            "VAD init failed: " + voicecore::logging::TruncateForLog(init_error_message));
        voicecore::core::SetLastError(handle, std::move(init_error_message));
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    {
        std::lock_guard<std::mutex> asr_lock(handle->asr_runtime_mutex);
        if (handle->streaming_recognizer != nullptr)
        {
            handle->streaming_recognizer->Stop();
        }
        handle->active_streaming_asr_model_id.clear();
        handle->active_streaming_asr_thread_count = kDefaultAsrThreadCount;
        handle->active_streaming_asr_max_active_paths = kDefaultStreamingMaxActivePaths;
        handle->active_capture_lagged_decoding = false;
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
        handle->streaming_asr_running = false;
        handle->next_transcript_segment_index = 0U;
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
        handle->debug_total_processed_samples = 0U;
        handle->debug_no_segment_chunk_streak = 0U;
    }

    if (handle->config.use_mock_transport != 0U)
    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        handle->transport = std::make_unique<voicecore::transport::MockTransport>(
            voicecore::core::ToMockScenario(handle->config.mock_scenario));
    }
    else
    {
        std::string error_message;
        {
            std::lock_guard<std::mutex> asr_lock(handle->asr_runtime_mutex);
            voicecore::asr::ResolvedAsrProfile capture_profile;
            if (!ResolveProfileForScope(handle, VOICE_ASR_PROFILE_SCOPE_CAPTURE, capture_profile))
            {
                error_message = handle->last_error_message;
            }
            else
            {
                if (handle->streaming_recognizer != nullptr)
                {
                    // Recreate backend for each capture start so model/backend switches are safe.
                    handle->streaming_recognizer->Stop();
                    handle->streaming_recognizer.reset();
                }

                if (handle->streaming_recognizer == nullptr)
                {
                    handle->streaming_recognizer = voicecore::asr::CreateCaptureAsrBackend(capture_profile);
                    if (handle->streaming_recognizer == nullptr)
                    {
                        error_message = "Failed to create capture ASR backend for selected model.";
                    }
                }

                if (error_message.empty() &&
                    !handle->streaming_recognizer->Start(capture_profile, error_message))
                {
                    if (error_message.empty())
                    {
                        error_message = "Failed to start streaming ASR runtime.";
                    }
                }
                else
                {
                    handle->active_streaming_asr_model_id = handle->streaming_recognizer->ActiveModelId();
                    if (handle->active_streaming_asr_model_id.empty())
                    {
                        handle->active_streaming_asr_model_id = capture_profile.model->id;
                    }
                    handle->active_streaming_asr_thread_count = handle->streaming_recognizer->ThreadCount();
                    if (handle->active_streaming_asr_thread_count == 0U)
                    {
                        handle->active_streaming_asr_thread_count = capture_profile.thread_count;
                    }
                    handle->active_streaming_asr_max_active_paths = capture_profile.max_active_paths;
                    ApplyCaptureLaggedDecodingPreference(handle);
                    handle->streaming_asr_running = true;
                }
            }
        }

        if (!error_message.empty())
        {
            voicecore::logging::Error(
                "core.capture",
                "streaming runtime start failed: " + voicecore::logging::TruncateForLog(error_message));
            {
                std::lock_guard<std::mutex> lock(handle->state_mutex);
                handle->audio_buffer.reset();
                handle->vad_processor.reset();
                handle->transport.reset();
            }
            voicecore::core::SetLastError(handle, std::move(error_message));
            return VOICE_STATUS_RUNTIME_ERROR;
        }

        {
            std::lock_guard<std::mutex> lock(handle->state_mutex);
            handle->transport.reset();
        }
    }

    std::cerr
        << "[voicecore][capture] start: mode="
        << (handle->config.use_mock_transport != 0U ? "mock" : "local")
        << ", sample_rate=" << handle->config.sample_rate_hz
        << ", vad_threshold=" << handle->config.vad_start_threshold
        << ", vad_silence_ms=" << handle->config.vad_silence_ms
        << ", capture_model="
        << (handle->active_streaming_asr_model_id.empty()
                ? std::string("<n/a>")
                : handle->active_streaming_asr_model_id)
        << ", lagged_decode=" << (handle->active_capture_lagged_decoding ? "on" : "off")
        << '\n';
    voicecore::logging::Info(
        "core.capture",
        std::string("start ok mode=") + (handle->config.use_mock_transport != 0U ? "mock" : "local") +
            ", sample_rate=" + std::to_string(handle->config.sample_rate_hz) +
            ", vad_threshold=" + std::to_string(handle->config.vad_start_threshold) +
            ", vad_silence_ms=" + std::to_string(handle->config.vad_silence_ms) +
            ", model=" +
            (handle->active_streaming_asr_model_id.empty()
                 ? std::string("<n/a>")
                 : handle->active_streaming_asr_model_id) +
            ", lagged=" + (handle->active_capture_lagged_decoding ? "on" : "off"));

    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        handle->stop_requested = false;
        handle->capture_finished = false;
        handle->is_capturing = true;
        handle->capture_paused = false;
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
        handle->debug_total_processed_samples = 0U;
        handle->debug_no_segment_chunk_streak = 0U;
    }

    {
        std::lock_guard<std::mutex> result_lock(handle->result_mutex);
        handle->pending_result_ids.clear();
    }

    handle->capture_thread = std::thread(voicecore::capture::CaptureLoop, handle);
    handle->processing_thread = std::thread(voicecore::capture::ProcessingLoop, handle);
    return VOICE_STATUS_OK;
}

VoiceStatus StopCapture(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    voicecore::logging::Info("core.capture", "StopCapture called.");

    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        if (!handle->is_capturing)
        {
            voicecore::logging::Warn("core.capture", "StopCapture ignored: already stopped.");
            return VOICE_STATUS_INVALID_STATE;
        }

        handle->stop_requested = true;
        handle->is_capturing = false;
        handle->capture_paused = false;
    }

    handle->buffer_cv.notify_all();
    voicecore::core::JoinThread(handle->capture_thread);
    voicecore::core::JoinThread(handle->processing_thread);

    {
        std::lock_guard<std::mutex> ai_lock(handle->ai_mutex);
        if (handle->ai_session != nullptr)
        {
            handle->ai_session->Stop();
        }
    }

    if (handle->audio_buffer != nullptr)
    {
        handle->audio_buffer->Clear();
    }
    if (handle->vad_processor != nullptr)
    {
        std::lock_guard<std::mutex> vad_lock(handle->vad_mutex);
        handle->vad_processor->Reset();
    }
    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        if (handle->streaming_recognizer != nullptr)
        {
            handle->streaming_recognizer->Stop();
        }
        handle->active_streaming_asr_model_id.clear();
        handle->active_streaming_asr_thread_count = kDefaultAsrThreadCount;
        handle->active_streaming_asr_max_active_paths = kDefaultStreamingMaxActivePaths;
        handle->active_capture_lagged_decoding = false;
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
        handle->streaming_asr_running = false;
        handle->next_transcript_segment_index = 0U;
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
        handle->debug_total_processed_samples = 0U;
        handle->debug_no_segment_chunk_streak = 0U;
    }

    voicecore::logging::Info("core.capture", "StopCapture completed.");

    return VOICE_STATUS_OK;
}

VoiceStatus PauseCapture(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        if (!handle->is_capturing)
        {
            return VOICE_STATUS_INVALID_STATE;
        }
        if (handle->capture_paused)
        {
            return VOICE_STATUS_OK;
        }
        handle->capture_paused = true;
        if (handle->audio_buffer != nullptr)
        {
            handle->audio_buffer->Clear();
        }
    }

    if (handle->vad_processor != nullptr)
    {
        std::lock_guard<std::mutex> vad_lock(handle->vad_mutex);
        handle->vad_processor->Reset();
    }
    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
        if (handle->streaming_recognizer != nullptr)
        {
            std::string ignored_error;
            handle->streaming_recognizer->ResetSegment(ignored_error);
        }
    }

    handle->buffer_cv.notify_all();
    voicecore::logging::Info("core.capture", "PauseCapture completed.");
    return VOICE_STATUS_OK;
}

VoiceStatus ResumeCapture(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        if (!handle->is_capturing)
        {
            return VOICE_STATUS_INVALID_STATE;
        }
        if (!handle->capture_paused)
        {
            return VOICE_STATUS_OK;
        }
        handle->capture_paused = false;
    }

    handle->buffer_cv.notify_all();
    voicecore::logging::Info("core.capture", "ResumeCapture completed.");
    return VOICE_STATUS_OK;
}

VoiceStatus ResetCaptureCommandBoundary(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);

    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        if (!handle->is_capturing)
        {
            voicecore::logging::Warn(
                "core.capture",
                "ResetCaptureCommandBoundary ignored: capture is not running.");
            return VOICE_STATUS_INVALID_STATE;
        }
    }

    if (handle->audio_buffer != nullptr)
    {
        handle->audio_buffer->Clear();
    }
    if (handle->vad_processor != nullptr)
    {
        std::lock_guard<std::mutex> vad_lock(handle->vad_mutex);
        handle->vad_processor->Reset();
    }

    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;

        if (handle->streaming_asr_running && handle->streaming_recognizer != nullptr)
        {
            std::string error_message;
            if (!handle->streaming_recognizer->ResetSegment(error_message))
            {
                voicecore::core::SetLastError(
                    handle,
                    error_message.empty()
                        ? std::string("Failed to reset streaming ASR segment at command boundary.")
                        : error_message);
                voicecore::logging::Error(
                    "core.capture",
                    "ResetCaptureCommandBoundary failed: " +
                        voicecore::logging::TruncateForLog(error_message));
                return VOICE_STATUS_RUNTIME_ERROR;
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(handle->result_mutex);
        handle->pending_result_ids.clear();
    }

    voicecore::logging::Info("core.capture", "ResetCaptureCommandBoundary -> OK");
    return VOICE_STATUS_OK;
}

VoiceStatus SetAsrProfile(
    VoiceCoreHandle* handle,
    const VoiceAsrProfileScope scope,
    const VoiceAsrProfile* profile)
{
    if (handle == nullptr || profile == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    if (!IsValidEncoder(profile->encoder) || !IsValidDecodingMethod(profile->decoding_method))
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    voicecore::core::ClearLastError(handle);
    auto* overrides = SelectOverrides(handle, scope);
    if (overrides == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    overrides->model_id.reset();
    if (profile->model_id != nullptr && profile->model_id[0] != '\0')
    {
        overrides->model_id = std::string(profile->model_id);
    }

    overrides->encoder = profile->encoder;
    overrides->thread_count.reset();
    if (profile->thread_count > 0U)
    {
        overrides->thread_count = profile->thread_count;
    }
    overrides->decoding_method = profile->decoding_method;
    overrides->max_active_paths.reset();
    if (profile->max_active_paths > 0U)
    {
        overrides->max_active_paths = profile->max_active_paths;
    }

    if (profile->provider != nullptr && profile->provider[0] != '\0')
    {
        overrides->provider = std::string(profile->provider);
    }
    else
    {
        overrides->provider = std::string("cpu");
    }

    voicecore::asr::ResolvedAsrProfile resolved;
    if (!ResolveProfileForScope(handle, scope, resolved))
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    return VOICE_STATUS_OK;
}

VoiceStatus GetAsrProfile(
    VoiceCoreHandle* handle,
    const VoiceAsrProfileScope scope,
    VoiceAsrProfile* out_profile)
{
    if (handle == nullptr || out_profile == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    voicecore::asr::ResolvedAsrProfile resolved;
    if (!ResolveProfileForScope(handle, scope, resolved))
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    const auto* overrides = SelectOverrides(handle, scope);
    if (overrides == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    out_profile->model_id = resolved.model->id.c_str();
    out_profile->encoder = resolved.encoder;
    out_profile->thread_count = resolved.thread_count;
    out_profile->decoding_method = resolved.decoding_method;
    out_profile->max_active_paths = resolved.max_active_paths;
    out_profile->provider =
        overrides->provider.has_value()
        ? overrides->provider->c_str()
        : resolved.model->defaults.provider.c_str();
    return VOICE_STATUS_OK;
}

VoiceStatus SetCaptureLaggedDecoding(
    VoiceCoreHandle* handle,
    const uint8_t enabled)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
    handle->capture_lagged_decoding_override = enabled != 0U;
    ApplyCaptureLaggedDecodingPreference(handle);
    if (!handle->active_capture_lagged_decoding)
    {
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
    }
    voicecore::logging::Info(
        "core.capture",
        std::string("lagged_decoding override=") + (enabled != 0U ? "on" : "off") +
            ", effective=" + (handle->active_capture_lagged_decoding ? "on" : "off"));
    return VOICE_STATUS_OK;
}

VoiceStatus ResetCaptureLaggedDecodingToModelDefault(
    VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
    handle->capture_lagged_decoding_override.reset();
    ApplyCaptureLaggedDecodingPreference(handle);
    if (!handle->active_capture_lagged_decoding)
    {
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
    }
    voicecore::logging::Info(
        "core.capture",
        std::string("lagged_decoding reset to model default, effective=") +
            (handle->active_capture_lagged_decoding ? "on" : "off"));
    return VOICE_STATUS_OK;
}

VoiceStatus GetCaptureLaggedDecoding(
    VoiceCoreHandle* handle,
    uint8_t* out_enabled,
    uint8_t* out_is_override)
{
    if (handle == nullptr || out_enabled == nullptr || out_is_override == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
    *out_enabled = handle->active_capture_lagged_decoding ? 1U : 0U;
    *out_is_override = handle->capture_lagged_decoding_override.has_value() ? 1U : 0U;
    return VOICE_STATUS_OK;
}

VoiceStatus StartAsrRuntime(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);

    voicecore::asr::ResolvedAsrProfile runtime_profile;
    if (!ResolveProfileForScope(handle, VOICE_ASR_PROFILE_SCOPE_RUNTIME, runtime_profile))
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::asr::PersistentRecognizer* runtime = EnsurePersistentRecognizer(handle);
    if (runtime == nullptr)
    {
        voicecore::core::SetLastError(handle, "Failed to initialize persistent ASR runtime.");
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    if (runtime->IsRunning() &&
        handle->active_asr_runtime_model_id == runtime_profile.model->id &&
        handle->active_asr_runtime_encoder == runtime_profile.encoder &&
        handle->active_asr_runtime_thread_count == runtime_profile.thread_count &&
        handle->active_asr_runtime_decoding_method == runtime_profile.decoding_method &&
        handle->active_asr_runtime_max_active_paths == runtime_profile.max_active_paths &&
        handle->active_asr_runtime_provider == runtime_profile.provider)
    {
        return VOICE_STATUS_OK;
    }

    std::string error_message;
    if (!runtime->Start(runtime_profile, error_message))
    {
        handle->active_asr_runtime_model_id.clear();
        handle->active_asr_runtime_encoder = VOICE_ASR_ENCODER_AUTO;
        handle->active_asr_runtime_thread_count = kDefaultAsrThreadCount;
        handle->active_asr_runtime_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
        handle->active_asr_runtime_max_active_paths = kDefaultStreamingMaxActivePaths;
        handle->active_asr_runtime_provider = "cpu";
        voicecore::core::SetLastError(handle, std::move(error_message));
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    handle->active_asr_runtime_model_id = runtime_profile.model->id;
    handle->active_asr_runtime_encoder = runtime_profile.encoder;
    handle->active_asr_runtime_thread_count = runtime_profile.thread_count;
    handle->active_asr_runtime_decoding_method = runtime_profile.decoding_method;
    handle->active_asr_runtime_max_active_paths = runtime_profile.max_active_paths;
    handle->active_asr_runtime_provider = runtime_profile.provider;
    return VOICE_STATUS_OK;
}

VoiceStatus StopAsrRuntime(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
    if (handle->persistent_recognizer != nullptr)
    {
        handle->persistent_recognizer->Stop();
    }
    handle->active_asr_runtime_model_id.clear();
    handle->active_asr_runtime_encoder = VOICE_ASR_ENCODER_AUTO;
    handle->active_asr_runtime_thread_count = kDefaultAsrThreadCount;
    handle->active_asr_runtime_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
    handle->active_asr_runtime_max_active_paths = kDefaultStreamingMaxActivePaths;
    handle->active_asr_runtime_provider = "cpu";
    return VOICE_STATUS_OK;
}

VoiceStatus IsAsrRuntimeRunning(
    VoiceCoreHandle* handle,
    uint8_t* out_running)
{
    if (handle == nullptr || out_running == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
    const bool is_running =
        handle->persistent_recognizer != nullptr && handle->persistent_recognizer->IsRunning();
    *out_running = is_running ? 1U : 0U;
    return VOICE_STATUS_OK;
}


void Shutdown(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return;
    }

    voicecore::logging::Info("core.shutdown", "Shutdown called.");

    {
        std::lock_guard<std::mutex> lock(handle->state_mutex);
        handle->stop_requested = true;
    }

    handle->buffer_cv.notify_all();
    voicecore::core::JoinThread(handle->capture_thread);
    voicecore::core::JoinThread(handle->processing_thread);
    {
        std::lock_guard<std::mutex> lock(handle->ai_mutex);
        if (handle->ai_session != nullptr)
        {
            handle->ai_session->Stop();
        }
    }

    {
        std::lock_guard<std::mutex> lock(handle->asr_runtime_mutex);
        if (handle->persistent_recognizer != nullptr)
        {
            handle->persistent_recognizer->Stop();
        }
        handle->active_asr_runtime_model_id.clear();
        handle->active_asr_runtime_encoder = VOICE_ASR_ENCODER_AUTO;
        handle->active_asr_runtime_thread_count = kDefaultAsrThreadCount;
        handle->active_asr_runtime_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
        handle->active_asr_runtime_max_active_paths = kDefaultStreamingMaxActivePaths;
        handle->active_asr_runtime_provider = "cpu";
        if (handle->streaming_recognizer != nullptr)
        {
            handle->streaming_recognizer->Stop();
        }
        handle->active_streaming_asr_model_id.clear();
        handle->active_streaming_asr_thread_count = kDefaultAsrThreadCount;
        handle->active_streaming_asr_max_active_paths = kDefaultStreamingMaxActivePaths;
        handle->active_capture_lagged_decoding = false;
        handle->lagged_decode_pending_samples.clear();
        handle->lagged_decode_controller = {};
        handle->streaming_asr_running = false;
        handle->next_transcript_segment_index = 0U;
        handle->active_streaming_partial_text.clear();
        handle->has_active_streaming_partial_updated_at = false;
        handle->pending_vosk_finalize_audio_samples = 0U;
    }
    {
        std::lock_guard<std::mutex> lock(handle->intent_mutex);
        handle->intent_classifier.reset();
        handle->last_intent_classifier_processing_seconds = 0.0;
    }

    voicecore::logging::Info("core.shutdown", "Shutdown completed.");
    voicecore::logging::Shutdown();
    delete handle;
}

} // namespace voicecore::core
