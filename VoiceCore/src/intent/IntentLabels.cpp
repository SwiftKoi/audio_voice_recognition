#include "intent/IntentLabels.h"

#include <nlohmann/json.hpp>

#include <fstream>

namespace voicecore::intent
{

namespace
{

bool ReadStringArray(
    const nlohmann::json& document,
    const char* key,
    std::vector<std::string>& out_values,
    std::string& out_error)
{
    out_values.clear();
    if (!document.contains(key) || !document.at(key).is_array())
    {
        out_error = std::string("labels.json is missing array field '") + key + "'.";
        return false;
    }

    for (const auto& item : document.at(key))
    {
        if (!item.is_string())
        {
            out_error = std::string("labels.json field '") + key + "' must contain only strings.";
            return false;
        }
        out_values.push_back(item.get<std::string>());
    }

    if (out_values.empty())
    {
        out_error = std::string("labels.json field '") + key + "' cannot be empty.";
        return false;
    }

    return true;
}

} // namespace

bool IntentLabels::LoadFromFile(const std::filesystem::path& path, std::string& out_error)
{
    intents_.clear();
    slot_names_.clear();
    slot_bio_labels_.clear();
    out_error.clear();

    std::ifstream stream(path);
    if (!stream.is_open())
    {
        out_error = "Failed to open labels file: " + path.string();
        return false;
    }

    nlohmann::json document;
    try
    {
        stream >> document;
    }
    catch (const nlohmann::json::exception& exception)
    {
        out_error = "Failed to parse labels JSON: " + std::string(exception.what());
        return false;
    }

    if (!ReadStringArray(document, "intents", intents_, out_error))
    {
        return false;
    }
    if (!ReadStringArray(document, "slot_names", slot_names_, out_error))
    {
        return false;
    }
    if (!ReadStringArray(document, "slot_bio_labels", slot_bio_labels_, out_error))
    {
        return false;
    }

    return true;
}

const std::vector<std::string>& IntentLabels::Intents() const
{
    return intents_;
}

const std::vector<std::string>& IntentLabels::SlotNames() const
{
    return slot_names_;
}

const std::vector<std::string>& IntentLabels::SlotBioLabels() const
{
    return slot_bio_labels_;
}

} // namespace voicecore::intent
