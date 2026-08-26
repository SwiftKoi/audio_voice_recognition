#ifndef VOICECORE_REQUEST_REQUESTBUILDER_H
#define VOICECORE_REQUEST_REQUESTBUILDER_H

#include "VoiceCore.h"

#include <string>

namespace voicecore::request
{

std::string BuildRequestJson(
    const std::string& audio_base64,
    const VoiceContext& context,
    const VoiceVocabulary& vocabulary);

} // namespace voicecore::request

#endif
