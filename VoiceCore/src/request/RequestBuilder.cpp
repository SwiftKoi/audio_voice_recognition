#include "request/RequestBuilder.h"

#include <nlohmann/json.hpp>

#include <cstddef>

namespace voicecore::request
{
namespace
{

const char* SafeString(const char* value)
{
    return value == nullptr ? "" : value;
}

} // namespace

std::string BuildRequestJson(
    const std::string& audio_base64,
    const VoiceContext& context,
    const VoiceVocabulary& vocabulary)
{
    if (vocabulary.item_count > 0U && vocabulary.items == nullptr)
    {
        return {};
    }

    nlohmann::json request_json;
    request_json["audio"] = audio_base64;
    request_json["context"] = {
        {"currentForm", SafeString(context.current_form)},
        {"user", SafeString(context.user)},
        {"config", SafeString(context.config_json)}};

    nlohmann::json vocabulary_json = nlohmann::json::array();
    for (std::size_t index = 0; index < vocabulary.item_count; ++index)
    {
        const VoiceVocabularyItem& item = vocabulary.items[index];
        vocabulary_json.push_back({
            {"phrase", SafeString(item.phrase)},
            {"action", SafeString(item.action)},
            {"display", SafeString(item.display)}});
    }

    request_json["vocabulary"] = std::move(vocabulary_json);
    return request_json.dump();
}

} // namespace voicecore::request
