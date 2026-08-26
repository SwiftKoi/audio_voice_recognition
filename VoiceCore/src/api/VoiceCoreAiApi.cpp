#include "VoiceCore.h"

#include "ai/AiClient.h"
#include "ai/AiSession.h"
#include "core/VoiceCoreState.h"

#include <string>
#include <utility>
#include <vector>

extern "C" VOICECORE_API VoiceStatus ProcessAiConversation(
    VoiceCoreHandle* handle,
    VoiceAiProvider provider,
    const char* api_key,
    const char* model_id,
    const char* prompt,
    const VoiceAiMessage* messages,
    size_t message_count,
    const char** out_text)
{
    if (handle == nullptr ||
        (provider != VOICE_AI_PROVIDER_OPENROUTER && provider != VOICE_AI_PROVIDER_GOOGLE_GEMINI) ||
        api_key == nullptr || model_id == nullptr || prompt == nullptr ||
        messages == nullptr || message_count == 0U || out_text == nullptr || api_key[0] == '\0' ||
        model_id[0] == '\0' || prompt[0] == '\0')
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    *out_text = nullptr;
    voicecore::core::ClearLastError(handle);
    std::vector<voicecore::ai::Message> copied;
    copied.reserve(message_count);
    for (size_t index = 0; index < message_count; ++index)
    {
        if (messages[index].content == nullptr)
        {
            return VOICE_STATUS_INVALID_ARGUMENT;
        }
        copied.push_back({messages[index].role, messages[index].content});
    }
    std::string answer;
    std::string error;
    if (!voicecore::ai::Process(provider, api_key, model_id, prompt, copied, nullptr, answer, error))
    {
        voicecore::core::SetLastError(handle, std::move(error));
        return VOICE_STATUS_RUNTIME_ERROR;
    }
    return voicecore::core::CopyResultText(answer, out_text);
}

extern "C" VOICECORE_API VoiceStatus StartAiSession(
    VoiceCoreHandle* handle,
    const VoiceAiConfig* config)
{
    if (handle == nullptr || config == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    std::lock_guard<std::mutex> lock(handle->ai_mutex);
    if (handle->ai_session == nullptr)
    {
        handle->ai_session = std::make_unique<voicecore::ai::AiSession>();
    }
    std::string error;
    const VoiceStatus status = handle->ai_session->Start(*config, handle->callbacks, error);
    if (status != VOICE_STATUS_OK)
    {
        voicecore::core::SetLastError(handle, std::move(error));
    }
    return status;
}

extern "C" VOICECORE_API VoiceStatus StopAiSession(VoiceCoreHandle* handle)
{
    if (handle == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    std::lock_guard<std::mutex> lock(handle->ai_mutex);
    if (handle->ai_session != nullptr)
    {
        handle->ai_session->Stop();
    }
    return VOICE_STATUS_OK;
}

extern "C" VOICECORE_API VoiceStatus IsAiSessionRunning(
    VoiceCoreHandle* handle,
    uint8_t* out_running)
{
    if (handle == nullptr || out_running == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    std::lock_guard<std::mutex> lock(handle->ai_mutex);
    *out_running = handle->ai_session != nullptr && handle->ai_session->IsRunning() ? 1U : 0U;
    return VOICE_STATUS_OK;
}

extern "C" VOICECORE_API VoiceStatus EnqueueAiText(
    VoiceCoreHandle* handle,
    const char* text)
{
    if (handle == nullptr || text == nullptr || text[0] == '\0')
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    std::lock_guard<std::mutex> lock(handle->ai_mutex);
    return handle->ai_session == nullptr ? VOICE_STATUS_INVALID_STATE : handle->ai_session->Enqueue(text);
}
