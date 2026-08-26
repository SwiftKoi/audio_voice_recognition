#include "VoiceCore.h"

#include "core/VoiceCoreImpl.h"

extern "C" VOICECORE_API VoiceCoreHandle* Initialize(const VoiceConfig* config, const VoiceCallbacks* callbacks)
{
    return voicecore::core::Initialize(config, callbacks);
}

extern "C" VOICECORE_API VoiceStatus StartCapture(
    VoiceCoreHandle* handle,
    const VoiceContext* context,
    const VoiceVocabulary* vocabulary)
{
    return voicecore::core::StartCapture(handle, context, vocabulary);
}

extern "C" VOICECORE_API VoiceStatus StopCapture(VoiceCoreHandle* handle)
{
    return voicecore::core::StopCapture(handle);
}

extern "C" VOICECORE_API VoiceStatus PauseCapture(VoiceCoreHandle* handle)
{
    return voicecore::core::PauseCapture(handle);
}

extern "C" VOICECORE_API VoiceStatus ResumeCapture(VoiceCoreHandle* handle)
{
    return voicecore::core::ResumeCapture(handle);
}

extern "C" VOICECORE_API VoiceStatus ResetCaptureCommandBoundary(VoiceCoreHandle* handle)
{
    return voicecore::core::ResetCaptureCommandBoundary(handle);
}

extern "C" VOICECORE_API VoiceStatus SetAsrProfile(VoiceCoreHandle* handle, VoiceAsrProfileScope scope, const VoiceAsrProfile* profile)
{
    return voicecore::core::SetAsrProfile(handle, scope, profile);
}

extern "C" VOICECORE_API VoiceStatus GetAsrProfile(VoiceCoreHandle* handle, VoiceAsrProfileScope scope, VoiceAsrProfile* out_profile)
{
    return voicecore::core::GetAsrProfile(handle, scope, out_profile);
}

extern "C" VOICECORE_API VoiceStatus SetCaptureLaggedDecoding(VoiceCoreHandle* handle, uint8_t enabled)
{
    return voicecore::core::SetCaptureLaggedDecoding(handle, enabled);
}

extern "C" VOICECORE_API VoiceStatus ResetCaptureLaggedDecodingToModelDefault(VoiceCoreHandle* handle)
{
    return voicecore::core::ResetCaptureLaggedDecodingToModelDefault(handle);
}

extern "C" VOICECORE_API VoiceStatus GetCaptureLaggedDecoding(
    VoiceCoreHandle* handle,
    uint8_t* out_enabled,
    uint8_t* out_is_override)
{
    return voicecore::core::GetCaptureLaggedDecoding(handle, out_enabled, out_is_override);
}

extern "C" VOICECORE_API VoiceStatus StartAsrRuntime(VoiceCoreHandle* handle)
{
    return voicecore::core::StartAsrRuntime(handle);
}

extern "C" VOICECORE_API VoiceStatus StopAsrRuntime(VoiceCoreHandle* handle)
{
    return voicecore::core::StopAsrRuntime(handle);
}

extern "C" VOICECORE_API VoiceStatus IsAsrRuntimeRunning(VoiceCoreHandle* handle, uint8_t* out_running)
{
    return voicecore::core::IsAsrRuntimeRunning(handle, out_running);
}

extern "C" VOICECORE_API void Shutdown(VoiceCoreHandle* handle)
{
    voicecore::core::Shutdown(handle);
}
