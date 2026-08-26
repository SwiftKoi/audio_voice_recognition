#include "core/VoiceCoreState.h"

extern "C" VOICECORE_API VoiceStatus ConfirmResult(
    VoiceCoreHandle* handle,
    const char* result_id)
{
    voicecore::core::ClearLastError(handle);
    return voicecore::core::ResolveResult(handle, result_id);
}

extern "C" VOICECORE_API VoiceStatus RejectResult(
    VoiceCoreHandle* handle,
    const char* result_id)
{
    voicecore::core::ClearLastError(handle);
    return voicecore::core::ResolveResult(handle, result_id);
}

extern "C" VOICECORE_API const char* GetLastErrorMessage(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(handle->state_mutex);
    return handle->last_error_message.empty() ? nullptr : handle->last_error_message.c_str();
}

extern "C" VOICECORE_API void FreeRecognizedText(const char* text)
{
    delete[] text;
}
