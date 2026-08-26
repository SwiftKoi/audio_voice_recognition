#ifndef VOICECORE_AUDIO_PREPAREDAUDIO_H
#define VOICECORE_AUDIO_PREPAREDAUDIO_H

#include "asr/ModelRegistry.h"

#include <filesystem>
#include <string>

namespace voicecore::audio
{

struct PreparedAudioInfo
{
    std::filesystem::path source_path;
    std::filesystem::path resolved_source_path;
    std::filesystem::path prepared_path;
    bool used_prepared_audio = false;
    bool reused_prepared_audio = false;
};

bool PrepareAudioForModel(
    const std::filesystem::path& source_path,
    const voicecore::asr::AsrModelDescriptor& model,
    PreparedAudioInfo& out_info,
    std::string& out_error);

} // namespace voicecore::audio

#endif
