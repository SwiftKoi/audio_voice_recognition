#pragma once

#include "VoiceCore.h"

#include "asr/CaptureAsrBackend.h"
#include "asr/ModelRegistry.h"
#include "asr/PersistentRecognizer.h"
#include "audio/AudioBuffer.h"
#include "capture/LaggedDecodeController.h"
#include "intent/IntentClassifier.h"
#include "transport/ITransport.h"
#include "transport/MockTransport.h"
#include "vad/VadProcessor.h"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace voicecore::encoding
{
struct AudioFormat;
}
namespace voicecore::ai
{
class AiSession;
}

struct VoiceCoreHandle;

namespace voicecore::core
{

struct OwnedContext
{
    std::string current_form;
    std::string user;
    std::string config_json;

    [[nodiscard]] VoiceContext ToPublic() const;
};

struct OwnedVocabularyItem
{
    std::string phrase;
    std::string action;
    std::string display;
};

struct OwnedVocabulary
{
    std::vector<OwnedVocabularyItem> items;
    mutable std::vector<VoiceVocabularyItem> public_items;

    [[nodiscard]] VoiceVocabulary ToPublic() const;
};

struct OwnedConfig
{
    std::string server_url;
    std::string log_path;
    std::string capture_device_id;
    std::string test_audio_path;
    double vad_start_threshold = 0.5;
    std::uint32_t vad_preroll_ms = 300U;
    std::uint32_t vad_silence_ms = 700U;
    std::uint32_t request_timeout_ms = 5000U;
    std::uint32_t audio_buffer_ms = 5000U;
    std::uint32_t sample_rate_hz = 16000U;
    std::uint16_t channel_count = 1U;
    std::uint16_t bits_per_sample = 16U;
    std::uint8_t use_mock_transport = 0U;
    std::uint32_t mock_scenario = 0U;
    VoiceCaptureSource capture_source = VOICE_CAPTURE_SOURCE_MICROPHONE;
};

[[nodiscard]] std::size_t MillisecondsToSamples(
    std::uint32_t milliseconds,
    std::uint32_t sample_rate_hz);
[[nodiscard]] std::size_t DetermineChunkSamples(std::uint32_t sample_rate_hz);
[[nodiscard]] voicecore::transport::MockScenario ToMockScenario(std::uint32_t value);

[[nodiscard]] OwnedConfig MakeOwnedConfig(const VoiceConfig& config);
[[nodiscard]] OwnedContext MakeOwnedContext(const VoiceContext& context);
[[nodiscard]] OwnedVocabulary MakeOwnedVocabulary(const VoiceVocabulary& vocabulary);
[[nodiscard]] voicecore::vad::VadConfig MakeVadConfig(const OwnedConfig& config);
[[nodiscard]] voicecore::encoding::AudioFormat MakeAudioFormat(const OwnedConfig& config);

void JoinThread(std::thread& thread);

[[nodiscard]] VoiceStatus ResolveResult(::VoiceCoreHandle* handle, const char* result_id);
[[nodiscard]] VoiceStatus CopyResultText(const std::string& text, const char** out_text);

void SetLastError(::VoiceCoreHandle* handle, std::string message);
void ClearLastError(::VoiceCoreHandle* handle);

} // namespace voicecore::core

struct VoiceCoreHandle
{
    std::mutex state_mutex;
    std::mutex result_mutex;
    std::mutex asr_runtime_mutex;
    std::mutex vad_mutex;
    std::mutex intent_mutex;
    std::mutex ai_mutex;
    std::condition_variable buffer_cv;
    VoiceCallbacks callbacks{};
    voicecore::core::OwnedConfig config;
    voicecore::core::OwnedContext active_context;
    voicecore::core::OwnedVocabulary active_vocabulary;
    voicecore::asr::ModelRegistry model_registry;
    std::unique_ptr<voicecore::asr::PersistentRecognizer> persistent_recognizer;
    std::unique_ptr<voicecore::asr::CaptureAsrBackend> streaming_recognizer;
    std::unique_ptr<voicecore::audio::AudioBuffer> audio_buffer;
    std::unique_ptr<voicecore::vad::VadProcessor> vad_processor;
    std::unique_ptr<voicecore::transport::ITransport> transport;
    std::thread capture_thread;
    std::thread processing_thread;
    std::vector<std::string> pending_result_ids;
    voicecore::asr::AsrProfileOverrides capture_profile_overrides;
    voicecore::asr::AsrProfileOverrides runtime_profile_overrides;
    std::string active_asr_runtime_model_id;
    VoiceAsrEncoder active_asr_runtime_encoder = VOICE_ASR_ENCODER_AUTO;
    std::uint32_t active_asr_runtime_thread_count = 1U;
    VoiceAsrDecodingMethod active_asr_runtime_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
    std::uint32_t active_asr_runtime_max_active_paths = 8U;
    std::string active_asr_runtime_provider = "cpu";
    std::string active_streaming_asr_model_id;
    std::uint32_t active_streaming_asr_thread_count = 1U;
    std::uint32_t active_streaming_asr_max_active_paths = 8U;
    bool active_capture_lagged_decoding = false;
    std::optional<bool> capture_lagged_decoding_override;
    std::deque<std::int16_t> lagged_decode_pending_samples;
    voicecore::capture::LaggedDecodeControllerState lagged_decode_controller;
    bool streaming_asr_running = false;
    std::uint64_t next_transcript_segment_index = 0U;
    std::string active_streaming_partial_text;
    std::chrono::steady_clock::time_point active_streaming_partial_updated_at{};
    bool has_active_streaming_partial_updated_at = false;
    std::uint64_t pending_vosk_finalize_audio_samples = 0U;
    std::uint64_t debug_total_processed_samples = 0U;
    std::uint64_t debug_no_segment_chunk_streak = 0U;
    std::unique_ptr<voicecore::ai::AiSession> ai_session;
    std::unique_ptr<voicecore::intent::IntentClassifier> intent_classifier;
    std::uint32_t intent_classifier_thread_count = 1U;
    std::uint32_t intent_classifier_inter_op_thread_count = 1U;
    std::uint32_t intent_classifier_max_length = 256U;
    VoiceIntentClassifierModelVariant intent_classifier_model_variant =
        VOICE_INTENT_CLASSIFIER_MODEL_AUTO;
    VoiceIntentClassifierExecutionMode intent_classifier_execution_mode =
        VOICE_INTENT_CLASSIFIER_EXECUTION_SEQUENTIAL;
    bool intent_classifier_enable_cpu_mem_arena = true;
    bool intent_classifier_enable_mem_pattern = true;
    bool intent_classifier_enable_spinning = false;
    VoiceIntentClassifierGraphOptimizationLevel intent_classifier_graph_optimization_level =
        VOICE_INTENT_CLASSIFIER_OPT_ALL;
    std::string intent_classifier_provider = "cpu";
    double last_intent_classifier_processing_seconds = 0.0;
    std::string last_error_message;
    bool is_capturing = false;
    bool capture_paused = false;
    bool stop_requested = false;
    bool capture_finished = false;
};
