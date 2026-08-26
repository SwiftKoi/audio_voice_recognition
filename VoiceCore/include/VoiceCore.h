#ifndef VOICE1C_VOICECORE_PUBLIC_H
#define VOICE1C_VOICECORE_PUBLIC_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(VOICECORE_BUILD)
#define VOICECORE_API __declspec(dllexport)
#else
#define VOICECORE_API __declspec(dllimport)
#endif
#else
#define VOICECORE_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VoiceStatus
{
    VOICE_STATUS_OK = 0,
    VOICE_STATUS_INVALID_ARGUMENT = 1,
    VOICE_STATUS_INVALID_STATE = 2,
    VOICE_STATUS_NOT_IMPLEMENTED = 3,
    VOICE_STATUS_RUNTIME_ERROR = 4
} VoiceStatus;

typedef enum VoiceResultMode
{
    VOICE_RESULT_MODE_CONFIRM = 0,
    VOICE_RESULT_MODE_DISAMBIGUATE = 1,
    VOICE_RESULT_MODE_ERROR = 2
} VoiceResultMode;

typedef enum VoiceAsrEncoder
{
    VOICE_ASR_ENCODER_AUTO = 0,
    VOICE_ASR_ENCODER_INT8 = 1,
    VOICE_ASR_ENCODER_FP32 = 2
} VoiceAsrEncoder;

typedef enum VoiceAsrDecodingMethod
{
    VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH = 0,
    VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH = 1
} VoiceAsrDecodingMethod;

typedef enum VoiceIntentClassifierModelVariant
{
    VOICE_INTENT_CLASSIFIER_MODEL_AUTO = 0,
    VOICE_INTENT_CLASSIFIER_MODEL_INT8 = 1,
    VOICE_INTENT_CLASSIFIER_MODEL_FP32 = 2
} VoiceIntentClassifierModelVariant;

typedef enum VoiceIntentClassifierExecutionMode
{
    VOICE_INTENT_CLASSIFIER_EXECUTION_SEQUENTIAL = 0,
    VOICE_INTENT_CLASSIFIER_EXECUTION_PARALLEL = 1
} VoiceIntentClassifierExecutionMode;

typedef enum VoiceIntentClassifierGraphOptimizationLevel
{
    VOICE_INTENT_CLASSIFIER_OPT_DISABLE = 0,
    VOICE_INTENT_CLASSIFIER_OPT_BASIC = 1,
    VOICE_INTENT_CLASSIFIER_OPT_EXTENDED = 2,
    VOICE_INTENT_CLASSIFIER_OPT_ALL = 3
} VoiceIntentClassifierGraphOptimizationLevel;

typedef enum VoiceAsrProfileScope
{
    VOICE_ASR_PROFILE_SCOPE_CAPTURE = 0,
    VOICE_ASR_PROFILE_SCOPE_RUNTIME = 1
} VoiceAsrProfileScope;

typedef enum VoiceCaptureSource
{
    VOICE_CAPTURE_SOURCE_MICROPHONE = 0,
    VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO = 1
} VoiceCaptureSource;

typedef enum VoiceAiProvider
{
    VOICE_AI_PROVIDER_OPENROUTER = 0,
    VOICE_AI_PROVIDER_GOOGLE_GEMINI = 1
} VoiceAiProvider;

typedef enum VoiceAiMessageRole
{
    VOICE_AI_MESSAGE_USER = 0,
    VOICE_AI_MESSAGE_ASSISTANT = 1
} VoiceAiMessageRole;

typedef struct VoiceAiMessage
{
    VoiceAiMessageRole role;
    const char* content;
} VoiceAiMessage;

typedef struct VoiceAiConfig
{
    VoiceAiProvider provider;
    const char* api_key;
    const char* model_id;
    const char* prompt;
    uint32_t retry_count;
    uint32_t maximum_context_messages;
} VoiceAiConfig;

typedef struct VoiceAiResponseEvent
{
    const char* source_text;
    const char* response_text;
} VoiceAiResponseEvent;

typedef struct VoiceAiErrorEvent
{
    const char* source_text;
    const char* error_message;
    uint32_t attempts;
} VoiceAiErrorEvent;

typedef struct VoiceAsrProfile
{
    const char* model_id;
    VoiceAsrEncoder encoder;
    uint32_t thread_count;
    VoiceAsrDecodingMethod decoding_method;
    uint32_t max_active_paths;
    const char* provider;
} VoiceAsrProfile;

typedef struct VoiceIntentClassifierConfig
{
    uint32_t thread_count;
    uint32_t inter_op_thread_count;
    uint32_t max_length;
    VoiceIntentClassifierModelVariant model_variant;
    VoiceIntentClassifierExecutionMode execution_mode;
    uint8_t enable_cpu_mem_arena;
    uint8_t enable_mem_pattern;
    uint8_t enable_spinning;
    VoiceIntentClassifierGraphOptimizationLevel graph_optimization_level;
    const char* provider;
} VoiceIntentClassifierConfig;

typedef struct VoiceConfig
{
    const char* server_url;
    const char* log_path;
    const char* capture_device_id;
    double vad_start_threshold;
    uint32_t vad_preroll_ms;
    uint32_t vad_silence_ms;
    uint32_t request_timeout_ms;
    uint32_t audio_buffer_ms;
    uint32_t sample_rate_hz;
    uint16_t channel_count;
    uint16_t bits_per_sample;
    uint8_t use_mock_transport;
    const char* test_audio_path;
    uint32_t mock_scenario;
    VoiceCaptureSource capture_source;
} VoiceConfig;

typedef struct VoiceContext
{
    const char* current_form;
    const char* user;
    const char* config_json;
} VoiceContext;

typedef struct VoiceVocabularyItem
{
    const char* phrase;
    const char* action;
    const char* display;
} VoiceVocabularyItem;

typedef struct VoiceVocabulary
{
    const VoiceVocabularyItem* items;
    size_t item_count;
} VoiceVocabulary;

typedef struct VoiceParameter
{
    const char* key;
    const char* value;
} VoiceParameter;

typedef struct VoiceVariant
{
    const char* action;
    const char* display;
} VoiceVariant;

typedef struct VoiceAsrModelInfo
{
    const char* model_id;
    const char* display_name;
    uint8_t is_default;
    uint8_t supports_capture_streaming;
    uint8_t supports_persistent_runtime;
    VoiceAsrDecodingMethod default_decoding_method;
    uint32_t default_max_active_paths;
    uint8_t default_lagged_streaming;
} VoiceAsrModelInfo;

typedef struct VoiceResult
{
    const char* result_id;
    VoiceResultMode mode;
    const char* action;
    const char* display;
    const char* original;
    const VoiceParameter* params;
    size_t param_count;
    const VoiceVariant* variants;
    size_t variant_count;
    const char* error_message;
} VoiceResult;

typedef struct VoiceTranscriptEvent
{
    const char* text;
    uint8_t is_final;
    uint64_t segment_index;
} VoiceTranscriptEvent;

typedef struct VoiceCallbacks
{
    void (*OnResult)(const VoiceResult* result, void* user_data);
    void (*OnTranscript)(const VoiceTranscriptEvent* event, void* user_data);
    void (*OnAiResponse)(const VoiceAiResponseEvent* event, void* user_data);
    void (*OnAiError)(const VoiceAiErrorEvent* event, void* user_data);
    void* user_data;
} VoiceCallbacks;

typedef struct VoiceCoreHandle VoiceCoreHandle;

VOICECORE_API VoiceCoreHandle* Initialize(
    const VoiceConfig* config,
    const VoiceCallbacks* callbacks);

VOICECORE_API VoiceStatus StartCapture(
    VoiceCoreHandle* handle,
    const VoiceContext* context,
    const VoiceVocabulary* vocabulary);

VOICECORE_API VoiceStatus StopCapture(VoiceCoreHandle* handle);
VOICECORE_API VoiceStatus PauseCapture(VoiceCoreHandle* handle);
VOICECORE_API VoiceStatus ResumeCapture(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus ResetCaptureCommandBoundary(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus SetAsrProfile(
    VoiceCoreHandle* handle,
    VoiceAsrProfileScope scope,
    const VoiceAsrProfile* profile);

VOICECORE_API VoiceStatus GetAsrProfile(
    VoiceCoreHandle* handle,
    VoiceAsrProfileScope scope,
    VoiceAsrProfile* out_profile);

VOICECORE_API VoiceStatus SetCaptureLaggedDecoding(
    VoiceCoreHandle* handle,
    uint8_t enabled);

VOICECORE_API VoiceStatus ResetCaptureLaggedDecodingToModelDefault(
    VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus GetCaptureLaggedDecoding(
    VoiceCoreHandle* handle,
    uint8_t* out_enabled,
    uint8_t* out_is_override);

VOICECORE_API VoiceStatus ConfirmResult(
    VoiceCoreHandle* handle,
    const char* result_id);

VOICECORE_API VoiceStatus RejectResult(
    VoiceCoreHandle* handle,
    const char* result_id);

VOICECORE_API VoiceStatus ListAsrModels(
    VoiceCoreHandle* handle,
    const VoiceAsrModelInfo** out_models,
    size_t* out_count);

VOICECORE_API void FreeAsrModelList(
    const VoiceAsrModelInfo* models,
    size_t count);

VOICECORE_API VoiceStatus ValidateAsrModel(
    VoiceCoreHandle* handle,
    const char* model_id);

VOICECORE_API VoiceStatus StartAsrRuntime(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus StopAsrRuntime(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus IsAsrRuntimeRunning(
    VoiceCoreHandle* handle,
    uint8_t* out_running);

VOICECORE_API const char* GetLastErrorMessage(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus ProcessAiConversation(
    VoiceCoreHandle* handle,
    VoiceAiProvider provider,
    const char* api_key,
    const char* model_id,
    const char* prompt,
    const VoiceAiMessage* messages,
    size_t message_count,
    const char** out_text);

VOICECORE_API VoiceStatus StartAiSession(
    VoiceCoreHandle* handle,
    const VoiceAiConfig* config);

VOICECORE_API VoiceStatus StopAiSession(VoiceCoreHandle* handle);

VOICECORE_API VoiceStatus IsAiSessionRunning(
    VoiceCoreHandle* handle,
    uint8_t* out_running);

VOICECORE_API VoiceStatus EnqueueAiText(
    VoiceCoreHandle* handle,
    const char* text);

VOICECORE_API VoiceStatus SetIntentClassifierConfig(
    VoiceCoreHandle* handle,
    const VoiceIntentClassifierConfig* config);

VOICECORE_API VoiceStatus GetIntentClassifierConfig(
    VoiceCoreHandle* handle,
    VoiceIntentClassifierConfig* out_config);

VOICECORE_API VoiceStatus ProcessTextWithIntentClassifier(
    VoiceCoreHandle* handle,
    const char* input_text,
    const char** out_text);

VOICECORE_API VoiceStatus GetLastIntentClassifierProcessingSeconds(
    VoiceCoreHandle* handle,
    double* out_seconds);

VOICECORE_API void FreeRecognizedText(const char* text);

VOICECORE_API void Shutdown(VoiceCoreHandle* handle);

#ifdef __cplusplus
}
#endif

#endif
