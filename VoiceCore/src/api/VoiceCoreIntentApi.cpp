#include "VoiceCore.h"

#include "intent/IntentRuntime.h"

extern "C" VOICECORE_API VoiceStatus SetIntentClassifierConfig(
    VoiceCoreHandle* handle,
    const VoiceIntentClassifierConfig* config)
{
    return voicecore::intent::SetConfig(handle, config);
}

extern "C" VOICECORE_API VoiceStatus GetIntentClassifierConfig(
    VoiceCoreHandle* handle,
    VoiceIntentClassifierConfig* out_config)
{
    return voicecore::intent::GetConfig(handle, out_config);
}

extern "C" VOICECORE_API VoiceStatus ProcessTextWithIntentClassifier(
    VoiceCoreHandle* handle,
    const char* input_text,
    const char** out_text)
{
    return voicecore::intent::ProcessText(handle, input_text, out_text);
}

extern "C" VOICECORE_API VoiceStatus GetLastIntentClassifierProcessingSeconds(
    VoiceCoreHandle* handle,
    double* out_seconds)
{
    return voicecore::intent::GetLastProcessingSeconds(handle, out_seconds);
}
