#ifndef VOICECORE_RESPONSE_RESPONSEPARSER_H
#define VOICECORE_RESPONSE_RESPONSEPARSER_H

#include "VoiceCore.h"

#include <string>
#include <vector>

namespace voicecore::response
{

struct OwnedParameter
{
    std::string key;
    std::string value;
};

struct OwnedVariant
{
    std::string action;
    std::string display;
};

struct ParsedVoiceResult
{
    std::string result_id;
    VoiceResultMode mode = VOICE_RESULT_MODE_ERROR;
    std::string action;
    std::string display;
    std::string original;
    std::vector<OwnedParameter> params;
    std::vector<OwnedVariant> variants;
    std::string error_message;

    VoiceResult ToPublicResult(
        std::vector<VoiceParameter>& parameter_view,
        std::vector<VoiceVariant>& variant_view) const;
};

ParsedVoiceResult ParseResponseJson(const std::string& response_json);

} // namespace voicecore::response

#endif
