#pragma once

#include "config/app_config.h"
#include "integration/one_c_bridge.h"
#include "integration/voicecore_api.h"
#include "localization/language_strings.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct AppInfo
{
    std::string config_path;
    std::string config_message;
    std::optional<std::string> dll_path;
};

struct AiAnswer
{
    std::string timestamp;
    std::string text;
};

struct PipelineSnapshot
{
    struct ClassifierResultView
    {
        std::string intent;
        std::string action;
        std::string model_variant;
        std::vector<std::pair<std::string, std::string>> slots;
        std::optional<double> confidence;
        std::optional<std::uint64_t> token_count;
        std::optional<double> classifier_seconds;
        double processing_seconds = 0.0;
        bool parsed = false;
        std::string parse_error;
        std::string raw_json;
    };

    std::string status = Lang::kStatusIdle;
    std::string collected_text;
    std::string live_preview_text;
    std::optional<ClassifierResultView> classifier_result;
    std::optional<std::string> last_error;
    std::vector<AiAnswer> ai_answers;
    bool ai_active = false;
    std::string ai_error;
};

struct AiSessionSettings
{
    VoiceAiProvider provider = VOICE_AI_PROVIDER_OPENROUTER;
    std::string model;
    std::string api_key;
    std::string prompt;
};

struct AvailableAsrModel
{
    std::string model_id;
    std::string display_name;
    bool is_default = false;
    VoiceAsrDecodingMethod default_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
    std::uint32_t default_max_active_paths = 8U;
    bool default_lagged_streaming = false;
};

class PipelineService
{
public:
    enum class RunMode
    {
        FullPipeline,
        RecognitionOnly
    };

    explicit PipelineService(const LoadConfigResult& loaded_config);
    ~PipelineService();

    AppInfo GetAppInfo() const;
    PipelineSnapshot Snapshot();
    const std::vector<AvailableAsrModel>& AvailableCaptureModels() const;
    const std::string& SelectedModelId() const;

    PipelineSnapshot StartPipeline();
    PipelineSnapshot StartRecognitionOnly();
    PipelineSnapshot StartAudioRecognition();
    PipelineSnapshot SwitchCaptureModel(const std::string& model_id);
    PipelineSnapshot Confirm();
    PipelineSnapshot SendTo1C();
    PipelineSnapshot Discard();
    PipelineSnapshot TogglePause();
    PipelineSnapshot Stop();
    bool StartAi(const AiSessionSettings& settings);
    void StopAi();

private:
    struct RuntimeState
    {
        bool collect_transcripts = false;
        std::uint64_t last_partial_segment_index = UINT64_MAX;
        std::string last_partial_transcript;
        std::vector<std::pair<std::uint64_t, std::string>> final_transcripts;
        std::vector<AiAnswer> ai_answers;
        std::string ai_error;
    };

    struct SessionStrings
    {
        std::string server_url;
        std::string log_path;
        std::string capture_device_id;
        std::string asr_model_id;
        std::string asr_provider;
        std::string classifier_provider;
        std::string context_form;
        std::string context_user;
        std::string context_json;
        std::vector<std::string> vocab_storage;
        std::vector<VoiceVocabularyItem> vocab_items;
    };

    AppConfig config_;
    AppInfo app_info_;
    VoiceCoreApi api_{};
    bool api_loaded_ = false;
    VoiceCoreHandle* handle_ = nullptr;
    mutable std::mutex runtime_mutex_;
    RuntimeState runtime_;
    std::optional<SessionStrings> session_strings_;
    PipelineSnapshot snapshot_{};
    RunMode run_mode_ = RunMode::FullPipeline;
    VoiceCaptureSource capture_source_ = VOICE_CAPTURE_SOURCE_MICROPHONE;
    std::vector<AvailableAsrModel> available_capture_models_;
    std::optional<AiSessionSettings> ai_session_settings_;

    static void OnVoiceResult(const VoiceResult* result, void* user_data);
    static void OnVoiceTranscript(const VoiceTranscriptEvent* event, void* user_data);
    static void OnAiResponse(const VoiceAiResponseEvent* event, void* user_data);
    static void OnAiError(const VoiceAiErrorEvent* event, void* user_data);

    bool EnsureApiLoaded();
    VoiceCoreHandle* CreateUtilityHandle() const;
    void LoadAvailableCaptureModels();
    bool ValidateModel(VoiceCoreHandle* validation_handle, const std::string& model_id, std::string& error) const;
    bool EnsureActiveHandle();
    void ClearError();
    std::string StatusError(const char* operation, VoiceStatus status) const;
    void SetCollectTranscripts(bool enabled);
    void ClearTranscriptQueue();
    void DrainTranscripts();
    void UpdateLivePreviewText();
    bool ResetCommandBoundary();
    void StopCaptureAndShutdown();
    void ShutdownHandle();
    bool ApplyCaptureProfile();
    bool ApplyClassifierConfig();
    void RunClassifierWarmup();
    VoiceAsrEncoder ResolveEncoderForModel() const;
    bool BuildSessionStrings();
    bool StartCaptureWithCurrentSession();
    bool StartAiSession(const AiSessionSettings& settings, bool clear_answers);
    PipelineSnapshot StartPipelineInternal(RunMode mode, VoiceCaptureSource capture_source);
    const char* ListeningStatus() const;
    bool ClassifyCollectedText();
    std::string BuildOneCPayloadJson(const char* mode, const char* kind) const;
    static std::string EscapeJson(const std::string& value);

    OneCBridge one_c_bridge_{};
};
