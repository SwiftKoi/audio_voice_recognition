#include "core/VoiceCoreState.h"

#include "asr/ModelValidator.h"

#include <cstring>
#include <new>
#include <string>

namespace
{

char* CopyCString(const std::string& value)
{
    char* copy = new (std::nothrow) char[value.size() + 1U];
    if (copy == nullptr)
    {
        return nullptr;
    }

    if (!value.empty())
    {
        std::memcpy(copy, value.data(), value.size());
    }
    copy[value.size()] = '\0';
    return copy;
}

void FreeModelArray(const VoiceAsrModelInfo* models, const size_t count)
{
    if (models == nullptr)
    {
        return;
    }

    auto* mutable_models = const_cast<VoiceAsrModelInfo*>(models);
    for (size_t index = 0U; index < count; ++index)
    {
        delete[] mutable_models[index].model_id;
        delete[] mutable_models[index].display_name;
    }

    delete[] mutable_models;
}

} // namespace

extern "C" VOICECORE_API VoiceStatus ListAsrModels(
    VoiceCoreHandle* handle,
    const VoiceAsrModelInfo** out_models,
    size_t* out_count)
{
    if (handle == nullptr || out_models == nullptr || out_count == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    *out_models = nullptr;
    *out_count = 0U;

    const auto& models = handle->model_registry.List();
    const size_t model_count = models.size();
    if (model_count == 0U)
    {
        return VOICE_STATUS_OK;
    }

    VoiceAsrModelInfo* model_views = new (std::nothrow) VoiceAsrModelInfo[model_count];
    if (model_views == nullptr)
    {
        voicecore::core::SetLastError(handle, "Failed to allocate ASR model list.");
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    for (size_t index = 0U; index < model_count; ++index)
    {
        model_views[index].model_id = nullptr;
        model_views[index].display_name = nullptr;
        model_views[index].is_default = 0U;
        model_views[index].supports_capture_streaming = 0U;
        model_views[index].supports_persistent_runtime = 0U;
        model_views[index].default_decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
        model_views[index].default_max_active_paths = 8U;
        model_views[index].default_lagged_streaming = 0U;

        model_views[index].model_id = CopyCString(models[index].id);
        model_views[index].display_name = CopyCString(models[index].display_name);
        model_views[index].is_default = models[index].is_default ? 1U : 0U;
        model_views[index].supports_capture_streaming =
            models[index].capabilities.supports_capture_streaming ? 1U : 0U;
        model_views[index].supports_persistent_runtime =
            models[index].capabilities.supports_persistent_runtime ? 1U : 0U;
        model_views[index].default_decoding_method = models[index].defaults.decoding_method;
        model_views[index].default_max_active_paths = models[index].defaults.max_active_paths;
        model_views[index].default_lagged_streaming =
            models[index].defaults.enable_lagged_streaming ? 1U : 0U;

        if (model_views[index].model_id == nullptr || model_views[index].display_name == nullptr)
        {
            FreeModelArray(model_views, index + 1U);
            voicecore::core::SetLastError(handle, "Failed to allocate ASR model list.");
            return VOICE_STATUS_RUNTIME_ERROR;
        }
    }

    *out_models = model_views;
    *out_count = model_count;
    return VOICE_STATUS_OK;
}

extern "C" VOICECORE_API void FreeAsrModelList(
    const VoiceAsrModelInfo* models,
    size_t count)
{
    FreeModelArray(models, count);
}

extern "C" VOICECORE_API VoiceStatus ValidateAsrModel(
    VoiceCoreHandle* handle,
    const char* model_id)
{
    if (handle == nullptr || model_id == nullptr || model_id[0] == '\0')
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    voicecore::core::ClearLastError(handle);
    const auto* model = handle->model_registry.FindById(model_id);
    if (model == nullptr)
    {
        voicecore::core::SetLastError(handle, "Unknown ASR model id: " + std::string(model_id));
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::string validation_error;
    if (!voicecore::asr::ValidateModelFiles(*model, validation_error))
    {
        voicecore::core::SetLastError(
            handle,
            "ASR model validation failed for " + std::string(model_id) + ": " + validation_error);
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    return VOICE_STATUS_OK;
}
