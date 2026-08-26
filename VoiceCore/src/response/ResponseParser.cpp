#include "response/ResponseParser.h"

#include <nlohmann/json.hpp>

#include <utility>

namespace voicecore::response
{
namespace
{

std::string ReadStringOrEmpty(const nlohmann::json& object, const char* key)
{
    const auto it = object.find(key);
    if (it == object.end() || it->is_null())
    {
        return {};
    }

    return it->is_string() ? it->get<std::string>() : it->dump();
}

ParsedVoiceResult MakeError(std::string message)
{
    ParsedVoiceResult result;
    result.mode = VOICE_RESULT_MODE_ERROR;
    result.error_message = std::move(message);
    return result;
}

} // namespace

VoiceResult ParsedVoiceResult::ToPublicResult(
    std::vector<VoiceParameter>& parameter_view,
    std::vector<VoiceVariant>& variant_view) const
{
    parameter_view.clear();
    parameter_view.reserve(params.size());
    for (const OwnedParameter& parameter : params)
    {
        parameter_view.push_back(VoiceParameter{
            parameter.key.c_str(),
            parameter.value.c_str()});
    }

    variant_view.clear();
    variant_view.reserve(variants.size());
    for (const OwnedVariant& variant : variants)
    {
        variant_view.push_back(VoiceVariant{
            variant.action.c_str(),
            variant.display.c_str()});
    }

    return VoiceResult{
        result_id.empty() ? nullptr : result_id.c_str(),
        mode,
        action.empty() ? nullptr : action.c_str(),
        display.empty() ? nullptr : display.c_str(),
        original.empty() ? nullptr : original.c_str(),
        parameter_view.empty() ? nullptr : parameter_view.data(),
        parameter_view.size(),
        variant_view.empty() ? nullptr : variant_view.data(),
        variant_view.size(),
        error_message.empty() ? nullptr : error_message.c_str()};
}

ParsedVoiceResult ParseResponseJson(const std::string& response_json)
{
    if (response_json.empty())
    {
        return MakeError("Response JSON is empty.");
    }

    nlohmann::json document;
    try
    {
        document = nlohmann::json::parse(response_json);
    }
    catch (const nlohmann::json::exception& exception)
    {
        return MakeError(exception.what());
    }

    if (!document.is_object())
    {
        return MakeError("Response root must be a JSON object.");
    }

    ParsedVoiceResult result;
    result.result_id = ReadStringOrEmpty(document, "resultId");

    const auto mode_it = document.find("mode");
    if (mode_it == document.end() || !mode_it->is_string())
    {
        return MakeError("Response mode must be a string.");
    }

    const std::string mode = mode_it->get<std::string>();
    if (mode == "confirm")
    {
        result.mode = VOICE_RESULT_MODE_CONFIRM;
        result.action = ReadStringOrEmpty(document, "action");
        result.display = ReadStringOrEmpty(document, "display");

        const auto params_it = document.find("params");
        if (params_it != document.end() && !params_it->is_null())
        {
            if (!params_it->is_object())
            {
                return MakeError("Confirm response params must be an object.");
            }

            for (auto it = params_it->begin(); it != params_it->end(); ++it)
            {
                result.params.push_back(OwnedParameter{
                    it.key(),
                    it.value().is_string() ? it.value().get<std::string>() : it.value().dump()});
            }
        }

        return result;
    }

    if (mode == "disambiguate")
    {
        result.mode = VOICE_RESULT_MODE_DISAMBIGUATE;
        result.original = ReadStringOrEmpty(document, "original");

        const auto variants_it = document.find("variants");
        if (variants_it == document.end() || !variants_it->is_array())
        {
            return MakeError("Disambiguate response variants must be an array.");
        }

        for (const auto& item : *variants_it)
        {
            if (!item.is_object())
            {
                return MakeError("Each disambiguation variant must be an object.");
            }

            result.variants.push_back(OwnedVariant{
                ReadStringOrEmpty(item, "action"),
                ReadStringOrEmpty(item, "display")});
        }

        return result;
    }

    return MakeError("Unsupported response mode.");
}

} // namespace voicecore::response
