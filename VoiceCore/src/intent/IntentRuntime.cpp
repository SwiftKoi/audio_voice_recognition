#include "core/VoiceCoreState.h"
#include "intent/IntentRuntime.h"

#include "logging/Logger.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace
{

bool IsValidIntentModelVariant(const VoiceIntentClassifierModelVariant variant)
{
    return variant == VOICE_INTENT_CLASSIFIER_MODEL_AUTO ||
           variant == VOICE_INTENT_CLASSIFIER_MODEL_INT8 ||
           variant == VOICE_INTENT_CLASSIFIER_MODEL_FP32;
}

bool IsValidIntentExecutionMode(const VoiceIntentClassifierExecutionMode mode)
{
    return mode == VOICE_INTENT_CLASSIFIER_EXECUTION_SEQUENTIAL ||
           mode == VOICE_INTENT_CLASSIFIER_EXECUTION_PARALLEL;
}

bool IsValidIntentGraphOptimizationLevel(const VoiceIntentClassifierGraphOptimizationLevel level)
{
    return level == VOICE_INTENT_CLASSIFIER_OPT_DISABLE ||
           level == VOICE_INTENT_CLASSIFIER_OPT_BASIC ||
           level == VOICE_INTENT_CLASSIFIER_OPT_EXTENDED ||
           level == VOICE_INTENT_CLASSIFIER_OPT_ALL;
}

bool ValidateIntentClassifierConfig(
    const VoiceIntentClassifierConfig& config,
    std::string& out_error)
{
    out_error.clear();
    if (config.thread_count == 0U ||
        config.thread_count > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Intent classifier thread_count must be in [1..INT32_MAX].";
        return false;
    }
    if (config.inter_op_thread_count == 0U ||
        config.inter_op_thread_count > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Intent classifier inter_op_thread_count must be in [1..INT32_MAX].";
        return false;
    }
    if (config.max_length == 0U ||
        config.max_length > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Intent classifier max_length must be in [1..INT32_MAX].";
        return false;
    }
    if (!IsValidIntentModelVariant(config.model_variant))
    {
        out_error = "Intent classifier model_variant is invalid.";
        return false;
    }
    if (!IsValidIntentExecutionMode(config.execution_mode))
    {
        out_error = "Intent classifier execution_mode is invalid.";
        return false;
    }
    if (!IsValidIntentGraphOptimizationLevel(config.graph_optimization_level))
    {
        out_error = "Intent classifier graph_optimization_level is invalid.";
        return false;
    }

    const std::string provider =
        (config.provider == nullptr || config.provider[0] == '\0')
            ? std::string("cpu")
            : std::string(config.provider);
    if (provider != "cpu")
    {
        out_error = "Intent classifier currently supports only provider='cpu'.";
        return false;
    }

    return true;
}

voicecore::intent::ClassifierConfig BuildIntentClassifierConfig(const VoiceCoreHandle* handle)
{
    voicecore::intent::ClassifierConfig config;
    if (handle == nullptr)
    {
        return config;
    }

    config.thread_count = handle->intent_classifier_thread_count;
    config.inter_op_thread_count = handle->intent_classifier_inter_op_thread_count;
    config.max_length = handle->intent_classifier_max_length;
    switch (handle->intent_classifier_model_variant)
    {
    case VOICE_INTENT_CLASSIFIER_MODEL_INT8:
        config.model_variant = voicecore::intent::ModelVariant::Int8;
        break;
    case VOICE_INTENT_CLASSIFIER_MODEL_FP32:
        config.model_variant = voicecore::intent::ModelVariant::Fp32;
        break;
    case VOICE_INTENT_CLASSIFIER_MODEL_AUTO:
    default:
        config.model_variant = voicecore::intent::ModelVariant::Auto;
        break;
    }

    config.execution_mode =
        handle->intent_classifier_execution_mode == VOICE_INTENT_CLASSIFIER_EXECUTION_PARALLEL
            ? voicecore::intent::ExecutionMode::Parallel
            : voicecore::intent::ExecutionMode::Sequential;
    config.enable_cpu_mem_arena = handle->intent_classifier_enable_cpu_mem_arena;
    config.enable_mem_pattern = handle->intent_classifier_enable_mem_pattern;
    config.enable_spinning = handle->intent_classifier_enable_spinning;

    switch (handle->intent_classifier_graph_optimization_level)
    {
    case VOICE_INTENT_CLASSIFIER_OPT_DISABLE:
        config.graph_optimization_level = voicecore::intent::GraphOptimization::Disable;
        break;
    case VOICE_INTENT_CLASSIFIER_OPT_BASIC:
        config.graph_optimization_level = voicecore::intent::GraphOptimization::Basic;
        break;
    case VOICE_INTENT_CLASSIFIER_OPT_EXTENDED:
        config.graph_optimization_level = voicecore::intent::GraphOptimization::Extended;
        break;
    case VOICE_INTENT_CLASSIFIER_OPT_ALL:
    default:
        config.graph_optimization_level = voicecore::intent::GraphOptimization::All;
        break;
    }

    config.provider = handle->intent_classifier_provider;
    return config;
}

const char* IntentModelVariantToLabel(const voicecore::intent::ModelVariant variant)
{
    switch (variant)
    {
    case voicecore::intent::ModelVariant::Int8:
        return "int8";
    case voicecore::intent::ModelVariant::Fp32:
        return "fp32";
    case voicecore::intent::ModelVariant::Auto:
    default:
        return "auto";
    }
}

} // namespace

namespace voicecore::intent
{

VoiceStatus SetConfig(
    VoiceCoreHandle* handle,
    const VoiceIntentClassifierConfig* config)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    if (config == nullptr)
    {
        voicecore::core::SetLastError(handle, "SetIntentClassifierConfig: config is null.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::string validation_error;
    if (!ValidateIntentClassifierConfig(*config, validation_error))
    {
        voicecore::core::SetLastError(handle, std::move(validation_error));
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(handle->intent_mutex);
    handle->intent_classifier_thread_count = config->thread_count;
    handle->intent_classifier_inter_op_thread_count = config->inter_op_thread_count;
    handle->intent_classifier_max_length = config->max_length;
    handle->intent_classifier_model_variant = config->model_variant;
    handle->intent_classifier_execution_mode = config->execution_mode;
    handle->intent_classifier_enable_cpu_mem_arena = config->enable_cpu_mem_arena != 0U;
    handle->intent_classifier_enable_mem_pattern = config->enable_mem_pattern != 0U;
    handle->intent_classifier_enable_spinning = config->enable_spinning != 0U;
    handle->intent_classifier_graph_optimization_level = config->graph_optimization_level;
    handle->intent_classifier_provider =
        (config->provider == nullptr || config->provider[0] == '\0')
            ? std::string("cpu")
            : std::string(config->provider);

    if (handle->intent_classifier != nullptr)
    {
        handle->intent_classifier->SetConfig(BuildIntentClassifierConfig(handle));
    }

    voicecore::core::ClearLastError(handle);
    return VOICE_STATUS_OK;
}

VoiceStatus GetConfig(
    VoiceCoreHandle* handle,
    VoiceIntentClassifierConfig* out_config)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    if (out_config == nullptr)
    {
        voicecore::core::SetLastError(handle, "GetIntentClassifierConfig: out_config is null.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(handle->intent_mutex);
    out_config->thread_count = handle->intent_classifier_thread_count;
    out_config->inter_op_thread_count = handle->intent_classifier_inter_op_thread_count;
    out_config->max_length = handle->intent_classifier_max_length;
    out_config->model_variant = handle->intent_classifier_model_variant;
    out_config->execution_mode = handle->intent_classifier_execution_mode;
    out_config->enable_cpu_mem_arena = handle->intent_classifier_enable_cpu_mem_arena ? 1U : 0U;
    out_config->enable_mem_pattern = handle->intent_classifier_enable_mem_pattern ? 1U : 0U;
    out_config->enable_spinning = handle->intent_classifier_enable_spinning ? 1U : 0U;
    out_config->graph_optimization_level = handle->intent_classifier_graph_optimization_level;
    out_config->provider =
        handle->intent_classifier_provider.empty()
            ? nullptr
            : handle->intent_classifier_provider.c_str();
    return VOICE_STATUS_OK;
}

VoiceStatus ProcessText(
    VoiceCoreHandle* handle,
    const char* input_text,
    const char** out_text)
{
    voicecore::logging::Info(
        "core.intent",
        std::string("process input_len=") +
            std::to_string(input_text == nullptr ? 0U : std::strlen(input_text)) +
            ", text=\"" +
            voicecore::logging::TruncateForLog(input_text == nullptr ? std::string_view() : std::string_view(input_text)) +
            "\"");
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    if (input_text == nullptr)
    {
        voicecore::core::SetLastError(handle, "ProcessTextWithIntentClassifier: input_text is null.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    if (out_text == nullptr)
    {
        voicecore::core::SetLastError(handle, "ProcessTextWithIntentClassifier: out_text is null.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    *out_text = nullptr;
    if (input_text[0] == '\0')
    {
        voicecore::core::SetLastError(handle, "ProcessTextWithIntentClassifier: input_text is empty.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::intent::ClassifierResult result;
    std::string error_message;
    const auto started_at = std::chrono::steady_clock::now();

    {
        std::lock_guard<std::mutex> lock(handle->intent_mutex);
        if (handle->intent_classifier == nullptr)
        {
            handle->intent_classifier = std::make_unique<voicecore::intent::IntentClassifier>();
        }

        handle->intent_classifier->SetConfig(BuildIntentClassifierConfig(handle));
        if (!handle->intent_classifier->Process(input_text, result, error_message))
        {
            handle->last_intent_classifier_processing_seconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - started_at).count();
            voicecore::logging::Error(
                "core.intent",
                "process failed: " + voicecore::logging::TruncateForLog(error_message));
            voicecore::core::SetLastError(handle, std::move(error_message));
            return VOICE_STATUS_RUNTIME_ERROR;
        }

        handle->last_intent_classifier_processing_seconds =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - started_at).count();
    }

    nlohmann::json slots_json = nlohmann::json::object();
    for (const auto& slot : result.slots)
    {
        slots_json[slot.first] = slot.second;
    }

    const nlohmann::json payload = {
        {"intent", result.intent},
        {"action", result.intent},
        {"confidence", result.confidence},
        {"slots", slots_json},
        {"token_count", result.token_count},
        {"model_variant", IntentModelVariantToLabel(result.model_variant)}};
    voicecore::logging::Info(
        "core.intent",
        "process ok intent=" + result.intent +
            ", confidence=" + std::to_string(result.confidence) +
            ", token_count=" + std::to_string(result.token_count) +
            ", slots=" + std::to_string(result.slots.size()));

    return voicecore::core::CopyResultText(payload.dump(), out_text);
}

VoiceStatus GetLastProcessingSeconds(
    VoiceCoreHandle* handle,
    double* out_seconds)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    if (out_seconds == nullptr)
    {
        voicecore::core::SetLastError(handle, "GetLastIntentClassifierProcessingSeconds: out_seconds is null.");
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(handle->intent_mutex);
    *out_seconds = handle->last_intent_classifier_processing_seconds;
    return VOICE_STATUS_OK;
}

} // namespace voicecore::intent
