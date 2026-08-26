#pragma once

#include "VoiceCore.h"

namespace voicecore::intent
{

VoiceStatus SetConfig(VoiceCoreHandle* handle, const VoiceIntentClassifierConfig* config);
VoiceStatus GetConfig(VoiceCoreHandle* handle, VoiceIntentClassifierConfig* out_config);
VoiceStatus ProcessText(VoiceCoreHandle* handle, const char* input_text, const char** out_text);
VoiceStatus GetLastProcessingSeconds(VoiceCoreHandle* handle, double* out_seconds);

} // namespace voicecore::intent
