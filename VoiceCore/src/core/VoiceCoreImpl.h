#pragma once

#include "VoiceCore.h"

namespace voicecore::core
{

VoiceCoreHandle* Initialize(const VoiceConfig* config, const VoiceCallbacks* callbacks);
VoiceStatus StartCapture(VoiceCoreHandle* handle, const VoiceContext* context, const VoiceVocabulary* vocabulary);
VoiceStatus StopCapture(VoiceCoreHandle* handle);
VoiceStatus PauseCapture(VoiceCoreHandle* handle);
VoiceStatus ResumeCapture(VoiceCoreHandle* handle);
VoiceStatus ResetCaptureCommandBoundary(VoiceCoreHandle* handle);
VoiceStatus SetAsrProfile(VoiceCoreHandle* handle, VoiceAsrProfileScope scope, const VoiceAsrProfile* profile);
VoiceStatus GetAsrProfile(VoiceCoreHandle* handle, VoiceAsrProfileScope scope, VoiceAsrProfile* out_profile);
VoiceStatus SetCaptureLaggedDecoding(VoiceCoreHandle* handle, uint8_t enabled);
VoiceStatus ResetCaptureLaggedDecodingToModelDefault(VoiceCoreHandle* handle);
VoiceStatus GetCaptureLaggedDecoding(VoiceCoreHandle* handle, uint8_t* out_enabled, uint8_t* out_is_override);
VoiceStatus StartAsrRuntime(VoiceCoreHandle* handle);
VoiceStatus StopAsrRuntime(VoiceCoreHandle* handle);
VoiceStatus IsAsrRuntimeRunning(VoiceCoreHandle* handle, uint8_t* out_running);
void Shutdown(VoiceCoreHandle* handle);

} // namespace voicecore::core
