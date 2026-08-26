#include "pipeline_service.h"
#include "localization/language_strings.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace
{
std::string NormalizeIncomingText(const char* value)
{
    if (value == nullptr)
    {
        return {};
    }
    return value;
}

std::string PtrToString(const char* value)
{
    return NormalizeIncomingText(value);
}

void SkipJsonWs(const std::string& text, std::size_t& pos)
{
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])) != 0)
    {
        ++pos;
    }
}

bool ParseJsonString(const std::string& text, std::size_t& pos, std::string& out_value)
{
    if (pos >= text.size() || text[pos] != '"')
    {
        return false;
    }
    ++pos;

    std::string value;
    while (pos < text.size())
    {
        const char ch = text[pos++];
        if (ch == '"')
        {
            out_value = std::move(value);
            return true;
        }
        if (ch == '\\')
        {
            if (pos >= text.size())
            {
                return false;
            }
            const char escaped = text[pos++];
            switch (escaped)
            {
            case '"':
            case '\\':
            case '/':
                value.push_back(escaped);
                break;
            case 'b':
                value.push_back('\b');
                break;
            case 'f':
                value.push_back('\f');
                break;
            case 'n':
                value.push_back('\n');
                break;
            case 'r':
                value.push_back('\r');
                break;
            case 't':
                value.push_back('\t');
                break;
            case 'u':
            {
                // Preserve unicode escapes verbatim if present.
                if (pos + 4U > text.size())
                {
                    return false;
                }
                value.append("\\u");
                value.append(text.substr(pos, 4U));
                pos += 4U;
                break;
            }
            default:
                return false;
            }
            continue;
        }
        value.push_back(ch);
    }
    return false;
}

bool SkipJsonValue(const std::string& text, std::size_t& pos)
{
    SkipJsonWs(text, pos);
    if (pos >= text.size())
    {
        return false;
    }

    if (text[pos] == '"')
    {
        std::string ignored;
        return ParseJsonString(text, pos, ignored);
    }
    if (text[pos] == '{')
    {
        int depth = 0;
        do
        {
            const char ch = text[pos++];
            if (ch == '"')
            {
                std::string ignored;
                --pos;
                if (!ParseJsonString(text, pos, ignored))
                {
                    return false;
                }
                continue;
            }
            if (ch == '{')
            {
                ++depth;
            }
            else if (ch == '}')
            {
                --depth;
            }
        } while (pos < text.size() && depth > 0);
        return depth == 0;
    }
    if (text[pos] == '[')
    {
        int depth = 0;
        do
        {
            const char ch = text[pos++];
            if (ch == '"')
            {
                std::string ignored;
                --pos;
                if (!ParseJsonString(text, pos, ignored))
                {
                    return false;
                }
                continue;
            }
            if (ch == '[')
            {
                ++depth;
            }
            else if (ch == ']')
            {
                --depth;
            }
        } while (pos < text.size() && depth > 0);
        return depth == 0;
    }

    const std::size_t start = pos;
    while (pos < text.size())
    {
        const char ch = text[pos];
        if (ch == ',' || ch == '}' || ch == ']' || std::isspace(static_cast<unsigned char>(ch)) != 0)
        {
            break;
        }
        ++pos;
    }
    return pos > start;
}

bool ParseJsonDouble(const std::string& text, std::size_t& pos, double& out_value)
{
    SkipJsonWs(text, pos);
    if (pos >= text.size())
    {
        return false;
    }
    char* end = nullptr;
    const double parsed = std::strtod(text.c_str() + pos, &end);
    if (end == text.c_str() + pos)
    {
        return false;
    }
    pos = static_cast<std::size_t>(end - text.c_str());
    out_value = parsed;
    return true;
}

bool ParseJsonU64(const std::string& text, std::size_t& pos, std::uint64_t& out_value)
{
    SkipJsonWs(text, pos);
    if (pos >= text.size())
    {
        return false;
    }
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(text.c_str() + pos, &end, 10);
    if (end == text.c_str() + pos)
    {
        return false;
    }
    pos = static_cast<std::size_t>(end - text.c_str());
    out_value = static_cast<std::uint64_t>(parsed);
    return true;
}

bool ParseSlotsObject(
    const std::string& text,
    std::size_t& pos,
    std::vector<std::pair<std::string, std::string>>& out_slots)
{
    SkipJsonWs(text, pos);
    if (pos >= text.size() || text[pos] != '{')
    {
        return false;
    }
    ++pos;

    SkipJsonWs(text, pos);
    if (pos < text.size() && text[pos] == '}')
    {
        ++pos;
        return true;
    }

    while (pos < text.size())
    {
        std::string key;
        std::string value;
        if (!ParseJsonString(text, pos, key))
        {
            return false;
        }
        SkipJsonWs(text, pos);
        if (pos >= text.size() || text[pos] != ':')
        {
            return false;
        }
        ++pos;
        SkipJsonWs(text, pos);
        if (!ParseJsonString(text, pos, value))
        {
            return false;
        }
        out_slots.emplace_back(std::move(key), std::move(value));

        SkipJsonWs(text, pos);
        if (pos < text.size() && text[pos] == ',')
        {
            ++pos;
            SkipJsonWs(text, pos);
            continue;
        }
        if (pos < text.size() && text[pos] == '}')
        {
            ++pos;
            return true;
        }
        return false;
    }
    return false;
}

bool ParseClassifierPayloadJson(const std::string& json, PipelineSnapshot::ClassifierResultView& out_view)
{
    out_view = {};
    std::size_t pos = 0U;
    SkipJsonWs(json, pos);
    if (pos >= json.size() || json[pos] != '{')
    {
        out_view.parse_error = Lang::Text(Lang::kParserErrorPayloadNotObject);
        return false;
    }
    ++pos;

    while (pos < json.size())
    {
        SkipJsonWs(json, pos);
        if (pos < json.size() && json[pos] == '}')
        {
            ++pos;
            out_view.parsed = true;
            return true;
        }

        std::string key;
        if (!ParseJsonString(json, pos, key))
        {
            out_view.parse_error = Lang::Text(Lang::kParserErrorKeyParseFailed);
            return false;
        }
        SkipJsonWs(json, pos);
        if (pos >= json.size() || json[pos] != ':')
        {
            out_view.parse_error = Lang::Text(Lang::kParserErrorExpectedColon);
            return false;
        }
        ++pos;
        SkipJsonWs(json, pos);

        if (key == "intent")
        {
            if (!ParseJsonString(json, pos, out_view.intent))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorIntentNotString);
                return false;
            }
        }
        else if (key == "action")
        {
            if (!ParseJsonString(json, pos, out_view.action))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorActionNotString);
                return false;
            }
        }
        else if (key == "model_variant")
        {
            if (!ParseJsonString(json, pos, out_view.model_variant))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorModelVariantNotString);
                return false;
            }
        }
        else if (key == "confidence")
        {
            double confidence = 0.0;
            if (!ParseJsonDouble(json, pos, confidence))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorConfidenceNotNumeric);
                return false;
            }
            out_view.confidence = confidence;
        }
        else if (key == "token_count")
        {
            std::uint64_t token_count = 0U;
            if (!ParseJsonU64(json, pos, token_count))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorTokenCountNotUnsignedInteger);
                return false;
            }
            out_view.token_count = token_count;
        }
        else if (key == "slots")
        {
            if (!ParseSlotsObject(json, pos, out_view.slots))
            {
                out_view.parse_error = Lang::Text(Lang::kParserErrorSlotsInvalid);
                return false;
            }
        }
        else if (!SkipJsonValue(json, pos))
        {
            out_view.parse_error = Lang::Text(Lang::kParserErrorSkipUnsupportedFieldFailed);
            return false;
        }

        SkipJsonWs(json, pos);
        if (pos < json.size() && json[pos] == ',')
        {
            ++pos;
            continue;
        }
        if (pos < json.size() && json[pos] == '}')
        {
            ++pos;
            out_view.parsed = true;
            return true;
        }
        out_view.parse_error = Lang::Text(Lang::kParserErrorExpectedDelimiter);
        return false;
    }

    out_view.parse_error = Lang::Text(Lang::kParserErrorUnexpectedEnd);
    return false;
}

std::string UtcTimestampIso8601()
{
    const std::time_t now = std::time(nullptr);
    struct tm tm_utc{};
    gmtime_r(&now, &tm_utc);
    std::ostringstream timestamp;
    timestamp << std::put_time(&tm_utc, "%Y-%m-%dT%H:%M:%SZ");
    return timestamp.str();
}

std::string LocalTimestamp()
{
    const std::time_t now = std::time(nullptr);
    struct tm local{};
    localtime_r(&now, &local);
    std::ostringstream timestamp;
    timestamp << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return timestamp.str();
}
} // namespace

PipelineService::PipelineService(const LoadConfigResult& loaded_config)
    : config_(loaded_config.config)
{
    app_info_.config_path = loaded_config.config_path.string();
    app_info_.config_message = loaded_config.message;

    const LoadVoiceCoreApiResult loaded_api = LoadVoiceCoreApi();
    api_loaded_ = loaded_api.ok;
    if (api_loaded_)
    {
        api_ = loaded_api.api;
        app_info_.dll_path = loaded_api.dll_path;
        LoadAvailableCaptureModels();
    }
    else
    {
        snapshot_.last_error = loaded_api.error;
        snapshot_.status = Lang::kStatusError;
    }
}

PipelineService::~PipelineService()
{
    StopCaptureAndShutdown();
    if (api_loaded_)
    {
        UnloadVoiceCoreApi(api_);
        api_loaded_ = false;
    }
}

AppInfo PipelineService::GetAppInfo() const
{
    return app_info_;
}

PipelineSnapshot PipelineService::Snapshot()
{
    DrainTranscripts();
    UpdateLivePreviewText();
    {
        std::lock_guard<std::mutex> lock(runtime_mutex_);
        snapshot_.ai_answers = runtime_.ai_answers;
        snapshot_.ai_error = runtime_.ai_error;
    }
    uint8_t ai_running = 0U;
    snapshot_.ai_active = handle_ != nullptr && api_.is_ai_session_running != nullptr &&
        api_.is_ai_session_running(handle_, &ai_running) == VOICE_STATUS_OK && ai_running != 0U;
    return snapshot_;
}

const std::vector<AvailableAsrModel>& PipelineService::AvailableCaptureModels() const
{
    return available_capture_models_;
}

const std::string& PipelineService::SelectedModelId() const
{
    return config_.selected_model_id;
}

bool PipelineService::EnsureApiLoaded()
{
    if (api_loaded_)
    {
        return true;
    }
    snapshot_.last_error = snapshot_.last_error.value_or(Lang::Text(Lang::kErrorVoiceCoreNotLoaded));
    return false;
}

VoiceCoreHandle* PipelineService::CreateUtilityHandle() const
{
    VoiceConfig config{};
    config.server_url = config_.server_url.c_str();
    config.log_path = config_.log_path.c_str();
    config.capture_device_id = config_.capture_device_selector.empty() ? nullptr : config_.capture_device_selector.c_str();
    config.vad_start_threshold = config_.vad_start_threshold;
    config.vad_preroll_ms = config_.vad_preroll_ms;
    config.vad_silence_ms = config_.vad_silence_ms;
    config.request_timeout_ms = 5000U;
    config.audio_buffer_ms = 5000U;
    config.sample_rate_hz = 16000U;
    config.channel_count = 1U;
    config.bits_per_sample = 16U;
    config.capture_source = VOICE_CAPTURE_SOURCE_MICROPHONE;
    VoiceCallbacks callbacks{};
    return api_.initialize(&config, &callbacks);
}

void PipelineService::LoadAvailableCaptureModels()
{
    available_capture_models_.clear();
    VoiceCoreHandle* discovery_handle = CreateUtilityHandle();
    if (discovery_handle == nullptr)
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorAsrModelDiscoveryFailed);
        return;
    }

    const VoiceAsrModelInfo* models = nullptr;
    size_t model_count = 0U;
    const VoiceStatus status = api_.list_asr_models(discovery_handle, &models, &model_count);
    if (status == VOICE_STATUS_OK)
    {
        for (size_t index = 0U; index < model_count; ++index)
        {
            if (models[index].supports_capture_streaming == 0U)
            {
                continue;
            }
            available_capture_models_.push_back(AvailableAsrModel{
                PtrToString(models[index].model_id),
                PtrToString(models[index].display_name),
                models[index].is_default != 0U,
                models[index].default_decoding_method,
                models[index].default_max_active_paths,
                models[index].default_lagged_streaming != 0U});
        }
    }
    else
    {
        std::string message = Lang::Text(Lang::kErrorAsrModelDiscoveryFailed);
        const std::string core_error = PtrToString(api_.get_last_error_message(discovery_handle));
        if (!core_error.empty())
        {
            message.append(Lang::Text(Lang::kStatusErrorCorePrefix)).append(core_error);
        }
        snapshot_.last_error = std::move(message);
    }

    api_.free_asr_model_list(models, model_count);
    api_.shutdown(discovery_handle);
}

bool PipelineService::ValidateModel(
    VoiceCoreHandle* validation_handle,
    const std::string& model_id,
    std::string& error) const
{
    bool owns_handle = false;
    if (validation_handle == nullptr)
    {
        validation_handle = CreateUtilityHandle();
        owns_handle = true;
    }
    if (validation_handle == nullptr)
    {
        error = Lang::Text(Lang::kErrorAsrModelValidationFailed);
        return false;
    }

    const VoiceStatus status = api_.validate_asr_model(validation_handle, model_id.c_str());
    if (status != VOICE_STATUS_OK)
    {
        error = Lang::Text(Lang::kErrorAsrModelValidationFailed);
        const std::string core_error = PtrToString(api_.get_last_error_message(validation_handle));
        if (!core_error.empty())
        {
            error.append(Lang::Text(Lang::kStatusErrorCorePrefix)).append(core_error);
        }
    }
    if (owns_handle)
    {
        api_.shutdown(validation_handle);
    }
    return status == VOICE_STATUS_OK;
}

bool PipelineService::EnsureActiveHandle()
{
    if (!EnsureApiLoaded())
    {
        return false;
    }
    if (handle_ != nullptr)
    {
        return true;
    }
    snapshot_.last_error = Lang::Text(Lang::kErrorPipelineNotActive);
    return false;
}

void PipelineService::ClearError()
{
    snapshot_.last_error.reset();
}

std::string PipelineService::StatusError(const char* operation, const VoiceStatus status) const
{
    std::string message = std::string(operation) + " -> " + VoiceStatusLabel(status);
    if (handle_ != nullptr && api_.get_last_error_message != nullptr)
    {
        const std::string core_error = PtrToString(api_.get_last_error_message(handle_));
        if (!core_error.empty())
        {
            message.append(Lang::Text(Lang::kStatusErrorCorePrefix)).append(core_error);
        }
    }
    return message;
}

void PipelineService::SetCollectTranscripts(const bool enabled)
{
    std::lock_guard<std::mutex> lock(runtime_mutex_);
    runtime_.collect_transcripts = enabled;
    if (!enabled)
    {
        runtime_.final_transcripts.clear();
    }
}

void PipelineService::ClearTranscriptQueue()
{
    std::lock_guard<std::mutex> lock(runtime_mutex_);
    runtime_.final_transcripts.clear();
    runtime_.last_partial_segment_index = UINT64_MAX;
    runtime_.last_partial_transcript.clear();
}

void PipelineService::DrainTranscripts()
{
    std::vector<std::pair<std::uint64_t, std::string>> pending;
    {
        std::lock_guard<std::mutex> lock(runtime_mutex_);
        if (runtime_.final_transcripts.empty())
        {
            return;
        }
        pending.swap(runtime_.final_transcripts);
    }

    for (const auto& item : pending)
    {
        if (item.second.empty())
        {
            continue;
        }
        if (!snapshot_.collected_text.empty())
        {
            snapshot_.collected_text.push_back(' ');
        }
        snapshot_.collected_text.append(item.second);
    }
}

void PipelineService::UpdateLivePreviewText()
{
    std::string partial;
    {
        std::lock_guard<std::mutex> lock(runtime_mutex_);
        partial = runtime_.last_partial_transcript;
    }

    snapshot_.live_preview_text = snapshot_.collected_text;
    if (!partial.empty())
    {
        if (!snapshot_.live_preview_text.empty())
        {
            snapshot_.live_preview_text.push_back(' ');
        }
        snapshot_.live_preview_text.append(partial);
    }
}

bool PipelineService::ResetCommandBoundary()
{
    const VoiceStatus status = api_.reset_capture_command_boundary(handle_);
    if (status == VOICE_STATUS_OK)
    {
        return true;
    }
    snapshot_.last_error =
        StatusError(Lang::Text(Lang::kOperationResetCaptureCommandBoundary).c_str(), status);
    return false;
}

void PipelineService::StopCaptureAndShutdown()
{
    if (!api_loaded_ || handle_ == nullptr)
    {
        return;
    }
    api_.stop_capture(handle_);
    api_.shutdown(handle_);
    handle_ = nullptr;
    session_strings_.reset();
}

void PipelineService::ShutdownHandle()
{
    if (!api_loaded_ || handle_ == nullptr)
    {
        return;
    }
    api_.shutdown(handle_);
    handle_ = nullptr;
    session_strings_.reset();
}

VoiceAsrEncoder PipelineService::ResolveEncoderForModel() const
{
    if (!config_.selected_model_id.empty())
    {
        const auto found = config_.model_encoder_overrides.find(config_.selected_model_id);
        if (found != config_.model_encoder_overrides.end())
        {
            return found->second;
        }
    }
    return config_.selected_encoder;
}

bool PipelineService::ApplyCaptureProfile()
{
    if (!session_strings_.has_value())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorInternalSessionStringsMissing);
        return false;
    }
    const SessionStrings& strings = *session_strings_;

    VoiceAsrProfile profile{};
    profile.model_id = strings.asr_model_id.empty() ? nullptr : strings.asr_model_id.c_str();
    profile.encoder = ResolveEncoderForModel();
    profile.thread_count = config_.asr_thread_count;
    profile.decoding_method = config_.selected_decoding_method;
    profile.max_active_paths = config_.capture_max_active_paths;
    profile.provider = strings.asr_provider.empty() ? nullptr : strings.asr_provider.c_str();

    VoiceStatus status = api_.set_asr_profile(handle_, VOICE_ASR_PROFILE_SCOPE_CAPTURE, &profile);
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError(Lang::Text(Lang::kOperationSetAsrProfileCapture).c_str(), status);
        return false;
    }

    if (config_.capture_lagged_decoding_override.has_value())
    {
        status = api_.set_capture_lagged_decoding(handle_, *config_.capture_lagged_decoding_override ? 1U : 0U);
    }
    else
    {
        status = api_.reset_capture_lagged_decoding_to_model_default(handle_);
    }
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError(Lang::Text(Lang::kOperationCaptureLagModeApply).c_str(), status);
        return false;
    }

    uint8_t effective_enabled = 0U;
    uint8_t is_override = 0U;
    api_.get_capture_lagged_decoding(handle_, &effective_enabled, &is_override);
    (void)effective_enabled;
    (void)is_override;
    return true;
}

bool PipelineService::ApplyClassifierConfig()
{
    if (!session_strings_.has_value())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorInternalSessionStringsMissing);
        return false;
    }
    const SessionStrings& strings = *session_strings_;

    VoiceIntentClassifierConfig config{};
    config.thread_count = config_.classifier_thread_count;
    config.inter_op_thread_count = config_.classifier_inter_op_thread_count;
    config.max_length = config_.classifier_max_length;
    config.model_variant = config_.classifier_model_variant;
    config.execution_mode = config_.classifier_execution_mode;
    config.enable_cpu_mem_arena = config_.classifier_enable_cpu_mem_arena ? 1U : 0U;
    config.enable_mem_pattern = config_.classifier_enable_mem_pattern ? 1U : 0U;
    config.enable_spinning = config_.classifier_enable_spinning ? 1U : 0U;
    config.graph_optimization_level = config_.classifier_graph_optimization_level;
    config.provider = strings.classifier_provider.empty() ? nullptr : strings.classifier_provider.c_str();

    const VoiceStatus status = api_.set_intent_classifier_config(handle_, &config);
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error =
            StatusError(Lang::Text(Lang::kOperationSetIntentClassifierConfig).c_str(), status);
        return false;
    }

    return true;
}

void PipelineService::RunClassifierWarmup()
{
    const char* warmup_result = nullptr;
    const std::string warmup_text = Lang::Text(Lang::kClassifierWarmupText);
    const VoiceStatus status =
        api_.process_text_with_intent_classifier(handle_, warmup_text.c_str(), &warmup_result);
    if (warmup_result != nullptr)
    {
        api_.free_recognized_text(warmup_result);
    }
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError(Lang::Text(Lang::kOperationClassifierWarmup).c_str(), status);
    }
}

bool PipelineService::BuildSessionStrings()
{
    SessionStrings strings{};
    strings.server_url = config_.server_url;
    strings.log_path = config_.log_path;
    strings.capture_device_id = config_.capture_device_selector;
    strings.asr_model_id = config_.selected_model_id;
    strings.asr_provider = config_.asr_provider;
    strings.classifier_provider = config_.classifier_provider;
    strings.context_form = config_.current_form;
    strings.context_user = config_.current_user;
    strings.context_json = config_.config_json;

    for (const Lang::VocabularyEntry& item : Lang::DefaultVocabulary())
    {
        strings.vocab_storage.push_back(item.phrase);
        strings.vocab_storage.push_back(item.action);
        strings.vocab_storage.push_back(item.display);
    }

    for (std::size_t i = 0; i + 2 < strings.vocab_storage.size(); i += 3)
    {
        VoiceVocabularyItem item{};
        item.phrase = strings.vocab_storage[i].c_str();
        item.action = strings.vocab_storage[i + 1].c_str();
        item.display = strings.vocab_storage[i + 2].c_str();
        strings.vocab_items.push_back(item);
    }

    session_strings_ = std::move(strings);
    return true;
}

bool PipelineService::StartCaptureWithCurrentSession()
{
    if (!session_strings_.has_value())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorInternalSessionStringsMissing);
        return false;
    }
    const SessionStrings& strings = *session_strings_;

    VoiceContext context{};
    context.current_form = strings.context_form.c_str();
    context.user = strings.context_user.c_str();
    context.config_json = strings.context_json.c_str();

    VoiceVocabulary vocabulary{};
    vocabulary.items = strings.vocab_items.data();
    vocabulary.item_count = strings.vocab_items.size();

    const VoiceStatus status = api_.start_capture(handle_, &context, &vocabulary);
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError(Lang::Text(Lang::kOperationStartCapture).c_str(), status);
        return false;
    }
    return true;
}

PipelineSnapshot PipelineService::StartPipeline()
{
    return StartPipelineInternal(RunMode::FullPipeline, VOICE_CAPTURE_SOURCE_MICROPHONE);
}

PipelineSnapshot PipelineService::StartRecognitionOnly()
{
    return StartPipelineInternal(RunMode::RecognitionOnly, VOICE_CAPTURE_SOURCE_MICROPHONE);
}

PipelineSnapshot PipelineService::StartAudioRecognition()
{
    return StartPipelineInternal(RunMode::RecognitionOnly, VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO);
}

PipelineSnapshot PipelineService::SwitchCaptureModel(const std::string& model_id)
{
    if (!EnsureApiLoaded())
    {
        return Snapshot();
    }

    const auto selected = std::find_if(
        available_capture_models_.begin(),
        available_capture_models_.end(),
        [&model_id](const AvailableAsrModel& model) { return model.model_id == model_id; });
    if (selected == available_capture_models_.end())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorAsrModelNotAvailable);
        return Snapshot();
    }
    if (model_id == config_.selected_model_id)
    {
        ClearError();
        return Snapshot();
    }

    std::string validation_error;
    if (!ValidateModel(handle_, model_id, validation_error))
    {
        snapshot_.last_error = std::move(validation_error);
        return Snapshot();
    }

    const std::string old_model_id = config_.selected_model_id;
    const auto apply_selected_config = [&](const AvailableAsrModel& model) {
        config_.selected_model_id = model.model_id;
        if (session_strings_.has_value())
        {
            session_strings_->asr_model_id = model.model_id;
        }
    };

    const bool was_active = handle_ != nullptr &&
                            (snapshot_.status == Lang::kStatusListening ||
                             snapshot_.status == Lang::kStatusListeningAsrOnly ||
                             snapshot_.status == Lang::kStatusListeningSystemAudio ||
                             snapshot_.status == Lang::kStatusPaused);
    const bool was_paused = snapshot_.status == Lang::kStatusPaused;
    if (!was_active)
    {
        apply_selected_config(*selected);
        ClearError();
        return Snapshot();
    }

    ClearError();
    const VoiceStatus stop_status = api_.stop_capture(handle_);
    DrainTranscripts();
    UpdateLivePreviewText();
    if (stop_status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError("StopCapture", stop_status);
        snapshot_.status = Lang::kStatusError;
        return Snapshot();
    }

    apply_selected_config(*selected);
    const bool profile_applied = ApplyCaptureProfile();
    const bool capture_started = profile_applied && StartCaptureWithCurrentSession();
    bool switched = capture_started;
    if (capture_started && was_paused)
    {
        const VoiceStatus pause_status = api_.pause_capture(handle_);
        switched = pause_status == VOICE_STATUS_OK;
        if (!switched)
        {
            snapshot_.last_error = StatusError("PauseCapture", pause_status);
            api_.stop_capture(handle_);
        }
    }
    if (switched)
    {
        snapshot_.status = was_paused ? Lang::kStatusPaused : ListeningStatus();
        ClearError();
        if (capture_source_ == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO && ai_session_settings_.has_value())
        {
            StartAiSession(*ai_session_settings_, false);
        }
        return Snapshot();
    }

    const std::string switch_error = snapshot_.last_error.value_or(Lang::Text(Lang::kErrorAsrModelSwitchFailed));
    config_.selected_model_id = old_model_id;
    if (session_strings_.has_value())
    {
        session_strings_->asr_model_id = old_model_id;
    }

    const bool rolled_back = ApplyCaptureProfile() && StartCaptureWithCurrentSession();
    if (rolled_back)
    {
        if (was_paused)
        {
            const VoiceStatus pause_status = api_.pause_capture(handle_);
            if (pause_status != VOICE_STATUS_OK)
            {
                snapshot_.status = ListeningStatus();
                snapshot_.last_error = switch_error + " | " + StatusError("PauseCapture", pause_status);
                return Snapshot();
            }
        }
        snapshot_.status = was_paused ? Lang::kStatusPaused : ListeningStatus();
        snapshot_.last_error = switch_error;
        if (capture_source_ == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO && ai_session_settings_.has_value())
        {
            if (!StartAiSession(*ai_session_settings_, false))
            {
                snapshot_.last_error = switch_error + " | " +
                    snapshot_.last_error.value_or("Failed to restart AI session.");
            }
        }
        return Snapshot();
    }

    snapshot_.status = Lang::kStatusError;
    snapshot_.last_error = switch_error + " | " + Lang::Text(Lang::kErrorAsrModelRollbackFailed);
    return Snapshot();
}

PipelineSnapshot PipelineService::StartPipelineInternal(
    const RunMode mode,
    const VoiceCaptureSource capture_source)
{
    if (!EnsureApiLoaded())
    {
        snapshot_.status = Lang::kStatusError;
        return Snapshot();
    }

    ClearError();
    snapshot_.collected_text.clear();
    snapshot_.live_preview_text.clear();
    snapshot_.classifier_result.reset();
    SetCollectTranscripts(true);
    ClearTranscriptQueue();

    if (handle_ != nullptr)
    {
        ShutdownHandle();
    }
    run_mode_ = mode;
    capture_source_ = capture_source;

    BuildSessionStrings();
    const SessionStrings& strings = *session_strings_;

    VoiceCallbacks callbacks{};
    callbacks.OnResult = &PipelineService::OnVoiceResult;
    callbacks.OnTranscript = &PipelineService::OnVoiceTranscript;
    callbacks.OnAiResponse = &PipelineService::OnAiResponse;
    callbacks.OnAiError = &PipelineService::OnAiError;
    callbacks.user_data = this;

    VoiceConfig config{};
    config.server_url = strings.server_url.c_str();
    config.log_path = strings.log_path.c_str();
    config.capture_device_id = strings.capture_device_id.empty() ? nullptr : strings.capture_device_id.c_str();
    config.vad_start_threshold = config_.vad_start_threshold;
    config.vad_preroll_ms = config_.vad_preroll_ms;
    config.vad_silence_ms = config_.vad_silence_ms;
    config.request_timeout_ms = 5000U;
    config.audio_buffer_ms = 5000U;
    config.sample_rate_hz = 16000U;
    config.channel_count = 1U;
    config.bits_per_sample = 16U;
    config.use_mock_transport = 0U;
    config.test_audio_path = nullptr;
    config.mock_scenario = 0U;
    config.capture_source = capture_source_;

    handle_ = api_.initialize(&config, &callbacks);
    if (handle_ == nullptr)
    {
        snapshot_.status = Lang::kStatusError;
        snapshot_.last_error = Lang::Text(Lang::kErrorInitializeReturnedNull);
        SetCollectTranscripts(false);
        return Snapshot();
    }

    if (!ApplyCaptureProfile())
    {
        snapshot_.status = Lang::kStatusError;
        SetCollectTranscripts(false);
        StopCaptureAndShutdown();
        return Snapshot();
    }

    if (run_mode_ == RunMode::FullPipeline && !ApplyClassifierConfig())
    {
        snapshot_.status = Lang::kStatusError;
        SetCollectTranscripts(false);
        StopCaptureAndShutdown();
        return Snapshot();
    }

    if (!StartCaptureWithCurrentSession())
    {
        snapshot_.status = Lang::kStatusError;
        SetCollectTranscripts(false);
        StopCaptureAndShutdown();
        return Snapshot();
    }

    if (run_mode_ == RunMode::FullPipeline)
    {
        RunClassifierWarmup();
        snapshot_.status = Lang::kStatusListening;
    }
    else
    {
        snapshot_.status = ListeningStatus();
    }
    return Snapshot();
}

const char* PipelineService::ListeningStatus() const
{
    if (run_mode_ == RunMode::FullPipeline)
    {
        return Lang::kStatusListening;
    }
    return capture_source_ == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO
               ? Lang::kStatusListeningSystemAudio
               : Lang::kStatusListeningAsrOnly;
}

PipelineSnapshot PipelineService::Confirm()
{
    if (!EnsureActiveHandle())
    {
        return Snapshot();
    }
    if (run_mode_ == RunMode::RecognitionOnly)
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorConfirmUnavailableWithoutClassifier);
        return Snapshot();
    }

    ClearError();
    if (!ClassifyCollectedText())
    {
        return Snapshot();
    }

    snapshot_.collected_text.clear();
    snapshot_.live_preview_text.clear();
    ClearTranscriptQueue();
    if (!ResetCommandBoundary())
    {
        snapshot_.status = Lang::kStatusError;
        return Snapshot();
    }
    snapshot_.status = ListeningStatus();
    return Snapshot();
}

PipelineSnapshot PipelineService::SendTo1C()
{
    if (!EnsureActiveHandle())
    {
        return Snapshot();
    }

    ClearError();
    DrainTranscripts();

    if (run_mode_ == RunMode::RecognitionOnly)
    {
        if (snapshot_.collected_text.empty())
        {
            snapshot_.last_error = Lang::Text(Lang::kErrorNoDecodedTextAvailable);
            return Snapshot();
        }
        one_c_bridge_.PublishLatest(BuildOneCPayloadJson(
            capture_source_ == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO ? "audio_recognition" : "recognition_only",
            "recognized_text"));
        snapshot_.collected_text.clear();
        snapshot_.live_preview_text.clear();
        ClearTranscriptQueue();
        if (!ResetCommandBoundary())
        {
            snapshot_.status = Lang::kStatusError;
            return Snapshot();
        }
        snapshot_.status = ListeningStatus();
        return Snapshot();
    }

    if (!snapshot_.classifier_result.has_value() && !ClassifyCollectedText())
    {
        return Snapshot();
    }
    if (!snapshot_.classifier_result.has_value())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorNoDecodedTextAvailable);
        return Snapshot();
    }

    one_c_bridge_.PublishLatest(BuildOneCPayloadJson("pipeline", "classifier_result"));
    snapshot_.collected_text.clear();
    snapshot_.live_preview_text.clear();
    ClearTranscriptQueue();
    if (!ResetCommandBoundary())
    {
        snapshot_.status = Lang::kStatusError;
        return Snapshot();
    }
    snapshot_.status = Lang::kStatusListening;
    return Snapshot();
}

PipelineSnapshot PipelineService::TogglePause()
{
    if (!EnsureActiveHandle())
    {
        return Snapshot();
    }

    if (capture_source_ == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO && ai_session_settings_.has_value())
    {
        StartAiSession(*ai_session_settings_, false);
    }

    ClearError();
    if (snapshot_.status == Lang::kStatusPaused)
    {
        const VoiceStatus status = api_.resume_capture(handle_);
        if (status != VOICE_STATUS_OK)
        {
            snapshot_.last_error = StatusError("ResumeCapture", status);
            snapshot_.status = Lang::kStatusError;
            return Snapshot();
        }
        snapshot_.status = ListeningStatus();
        return Snapshot();
    }

    if (snapshot_.status != Lang::kStatusListening && snapshot_.status != Lang::kStatusListeningAsrOnly &&
        snapshot_.status != Lang::kStatusListeningSystemAudio)
    {
        return Snapshot();
    }

    const VoiceStatus status = api_.pause_capture(handle_);
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.status = Lang::kStatusError;
        snapshot_.last_error = StatusError("PauseCapture", status);
        return Snapshot();
    }
    snapshot_.status = Lang::kStatusPaused;
    return Snapshot();
}

PipelineSnapshot PipelineService::Discard()
{
    if (!EnsureActiveHandle())
    {
        return Snapshot();
    }

    ClearError();
    snapshot_.collected_text.clear();
    snapshot_.live_preview_text.clear();
    snapshot_.classifier_result.reset();
    ClearTranscriptQueue();
    if (!ResetCommandBoundary())
    {
        snapshot_.status = Lang::kStatusError;
        return Snapshot();
    }
    snapshot_.status = ListeningStatus();
    return Snapshot();
}

PipelineSnapshot PipelineService::Stop()
{
    SetCollectTranscripts(false);
    ClearTranscriptQueue();
    snapshot_.collected_text.clear();
    snapshot_.live_preview_text.clear();
    snapshot_.classifier_result.reset();
    StopCaptureAndShutdown();
    snapshot_.ai_active = false;
    run_mode_ = RunMode::FullPipeline;
    snapshot_.status = Lang::kStatusStopped;
    return Snapshot();
}

bool PipelineService::StartAi(const AiSessionSettings& settings)
{
    return StartAiSession(settings, true);
}

bool PipelineService::StartAiSession(const AiSessionSettings& settings, const bool clear_answers)
{
    if (!api_loaded_ || handle_ == nullptr || capture_source_ != VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO)
    {
        snapshot_.last_error = "AI can only be started during system audio recognition.";
        return false;
    }
    VoiceAiConfig config{};
    config.provider = settings.provider;
    config.api_key = settings.api_key.c_str();
    config.model_id = settings.model.c_str();
    config.prompt = settings.prompt.c_str();
    config.retry_count = 1U;
    config.maximum_context_messages = 40U;
    const VoiceStatus status = api_.start_ai_session(handle_, &config);
    if (status != VOICE_STATUS_OK)
    {
        snapshot_.last_error = StatusError("StartAiSession", status);
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(runtime_mutex_);
        if (clear_answers)
        {
            runtime_.ai_answers.clear();
        }
        runtime_.ai_error.clear();
    }
    ai_session_settings_ = settings;
    snapshot_.ai_active = true;
    return true;
}

void PipelineService::StopAi()
{
    if (handle_ != nullptr && api_.stop_ai_session != nullptr)
    {
        api_.stop_ai_session(handle_);
    }
    ai_session_settings_.reset();
    snapshot_.ai_active = false;
}

void PipelineService::OnVoiceResult(const VoiceResult* /*result*/, void* /*user_data*/)
{
}

bool PipelineService::ClassifyCollectedText()
{
    DrainTranscripts();

    if (snapshot_.collected_text.empty())
    {
        snapshot_.last_error = Lang::Text(Lang::kErrorNoDecodedTextAvailable);
        return false;
    }

    const auto started = std::chrono::steady_clock::now();
    const char* result_ptr = nullptr;
    const VoiceStatus status =
        api_.process_text_with_intent_classifier(handle_, snapshot_.collected_text.c_str(), &result_ptr);
    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    double classifier_seconds = 0.0;
    const VoiceStatus seconds_status =
        api_.get_last_intent_classifier_processing_seconds(handle_, &classifier_seconds);

    std::string result_text = PtrToString(result_ptr);
    if (result_ptr != nullptr)
    {
        api_.free_recognized_text(result_ptr);
    }

    if (status == VOICE_STATUS_OK)
    {
        PipelineSnapshot::ClassifierResultView parsed_result{};
        ParseClassifierPayloadJson(result_text, parsed_result);
        parsed_result.raw_json = result_text;
        parsed_result.processing_seconds = elapsed;
        if (seconds_status == VOICE_STATUS_OK)
        {
            parsed_result.classifier_seconds = classifier_seconds;
        }
        snapshot_.classifier_result = std::move(parsed_result);
        return true;
    }

    snapshot_.classifier_result.reset();
    snapshot_.last_error =
        StatusError(Lang::Text(Lang::kOperationProcessTextWithIntentClassifier).c_str(), status);
    return false;
}

std::string PipelineService::EscapeJson(const std::string& value)
{
    std::string result;
    result.reserve(value.size() + 8U);
    for (char ch : value)
    {
        switch (ch)
        {
        case '\\':
            result.append("\\\\");
            break;
        case '"':
            result.append("\\\"");
            break;
        case '\n':
            result.append("\\n");
            break;
        case '\r':
            result.append("\\r");
            break;
        case '\t':
            result.append("\\t");
            break;
        default:
            result.push_back(ch);
            break;
        }
    }
    return result;
}

std::string PipelineService::BuildOneCPayloadJson(const char* mode, const char* kind) const
{
    std::string json = "{";
    json.append("\"version\":1,");
    json.append("\"source\":\"VoiceDesktopC++\",");
    json.append("\"mode\":\"").append(mode).append("\",");
    json.append("\"kind\":\"").append(kind).append("\",");
    json.append("\"timestamp_utc\":\"").append(UtcTimestampIso8601()).append("\",");
    json.append("\"text\":\"").append(EscapeJson(snapshot_.collected_text)).append("\",");
    if (snapshot_.classifier_result.has_value())
    {
        const auto& classifier = *snapshot_.classifier_result;
        json.append("\"classifier\":{");
        json.append("\"intent\":\"").append(EscapeJson(classifier.intent)).append("\",");
        json.append("\"action\":\"").append(EscapeJson(classifier.action)).append("\",");
        if (classifier.confidence.has_value())
        {
            json.append("\"confidence\":").append(std::to_string(*classifier.confidence)).append(",");
        }
        if (classifier.token_count.has_value())
        {
            json.append("\"token_count\":").append(std::to_string(*classifier.token_count)).append(",");
        }
        json.append("\"model_variant\":\"").append(EscapeJson(classifier.model_variant)).append("\",");
        json.append("\"processing_seconds\":").append(std::to_string(classifier.processing_seconds)).append(",");
        if (classifier.classifier_seconds.has_value())
        {
            json.append("\"classifier_seconds\":").append(std::to_string(*classifier.classifier_seconds)).append(",");
        }
        json.append("\"slots\":{");
        for (std::size_t i = 0; i < classifier.slots.size(); ++i)
        {
            if (i > 0U)
            {
                json.push_back(',');
            }
            json.append("\"")
                .append(EscapeJson(classifier.slots[i].first))
                .append("\":\"")
                .append(EscapeJson(classifier.slots[i].second))
                .append("\"");
        }
        json.append("},");
        json.append("\"raw_json\":\"").append(EscapeJson(classifier.raw_json)).append("\"");
        json.append("},");
    }
    else
    {
        json.append("\"classifier\":null,");
    }
    json.append("\"status\":\"ok\",");
    json.append("\"error\":\"\"");
    json.push_back('}');
    return json;
}

void PipelineService::OnVoiceTranscript(const VoiceTranscriptEvent* event, void* user_data)
{
    if (event == nullptr || user_data == nullptr || event->text == nullptr)
    {
        return;
    }

    auto* self = static_cast<PipelineService*>(user_data);
    std::lock_guard<std::mutex> lock(self->runtime_mutex_);

    const std::string text = NormalizeIncomingText(event->text);
    if (event->is_final == 0U)
    {
        if (self->runtime_.last_partial_segment_index == event->segment_index &&
            self->runtime_.last_partial_transcript == text)
        {
            return;
        }
        self->runtime_.last_partial_segment_index = event->segment_index;
        self->runtime_.last_partial_transcript = text;
        return;
    }

    self->runtime_.last_partial_segment_index = UINT64_MAX;
    self->runtime_.last_partial_transcript.clear();
    if (self->runtime_.collect_transcripts)
    {
        self->runtime_.final_transcripts.emplace_back(event->segment_index, text);
    }
}

void PipelineService::OnAiResponse(const VoiceAiResponseEvent* event, void* user_data)
{
    if (event == nullptr || user_data == nullptr || event->response_text == nullptr)
    {
        return;
    }
    auto* self = static_cast<PipelineService*>(user_data);
    std::lock_guard<std::mutex> lock(self->runtime_mutex_);
    self->runtime_.ai_error.clear();
    self->runtime_.ai_answers.push_back({LocalTimestamp(), event->response_text});
}

void PipelineService::OnAiError(const VoiceAiErrorEvent* event, void* user_data)
{
    if (event == nullptr || user_data == nullptr)
    {
        return;
    }
    auto* self = static_cast<PipelineService*>(user_data);
    std::lock_guard<std::mutex> lock(self->runtime_mutex_);
    self->runtime_.ai_error = event->error_message == nullptr ? "AI request failed." : event->error_message;
}
