#pragma once

#include "VoiceCore.h"

#include <string>
#include <vector>
#include <atomic>

namespace voicecore::ai
{
struct Message
{
    VoiceAiMessageRole role;
    std::string content;
};

bool Process(
    VoiceAiProvider provider,
    const std::string& api_key,
    const std::string& model_id,
    const std::string& prompt,
    const std::vector<Message>& messages,
    const std::atomic<bool>* cancel_requested,
    std::string& out_text,
    std::string& out_error);
}
