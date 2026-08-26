#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace voicecore::intent
{

class IntentLabels
{
public:
    bool LoadFromFile(const std::filesystem::path& path, std::string& out_error);

    [[nodiscard]] const std::vector<std::string>& Intents() const;
    [[nodiscard]] const std::vector<std::string>& SlotNames() const;
    [[nodiscard]] const std::vector<std::string>& SlotBioLabels() const;

private:
    std::vector<std::string> intents_;
    std::vector<std::string> slot_names_;
    std::vector<std::string> slot_bio_labels_;
};

} // namespace voicecore::intent
