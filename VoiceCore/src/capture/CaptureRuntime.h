#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct VoiceCoreHandle;

namespace voicecore::vad
{
struct SpeechSegment;
}

namespace voicecore::capture
{

void CaptureLoop(::VoiceCoreHandle* handle);
void ProcessingLoop(::VoiceCoreHandle* handle);
void EmitRuntimeErrorResult(::VoiceCoreHandle* handle, std::string message);

namespace detail
{

[[nodiscard]] bool ChunkLooksLikeSpeech(const std::vector<std::int16_t>& samples);
void ProcessLiveChunkWithStreamingAsr(
    ::VoiceCoreHandle* handle,
    const std::vector<std::int16_t>& samples);
void OnSpeechSegmentReady(
    ::VoiceCoreHandle* handle,
    const voicecore::vad::SpeechSegment& segment);

} // namespace detail

} // namespace voicecore::capture
