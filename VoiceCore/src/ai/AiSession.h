#pragma once

#include "VoiceCore.h"
#include "ai/AiClient.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace voicecore::ai
{
class AiSession
{
public:
    ~AiSession();
    VoiceStatus Start(const VoiceAiConfig& config, const VoiceCallbacks& callbacks, std::string& error);
    void Stop();
    VoiceStatus Enqueue(std::string text);
    bool IsRunning() const;

private:
    struct PendingRequest
    {
        std::uint64_t id = 0U;
        std::string text;
        std::chrono::steady_clock::time_point enqueued_at;
    };

    void WorkerLoop();
    void EmitResponse(const std::string& source, const std::string& response) const;
    void EmitError(const std::string& source, const std::string& error, std::uint32_t attempts) const;

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<PendingRequest> queue_;
    std::vector<Message> history_;
    VoiceCallbacks callbacks_{};
    VoiceAiProvider provider_ = VOICE_AI_PROVIDER_OPENROUTER;
    std::string api_key_;
    std::string model_id_;
    std::string prompt_;
    std::uint32_t retry_count_ = 1U;
    std::uint32_t maximum_context_messages_ = 40U;
    bool running_ = false;
    std::atomic<bool> stop_requested_{false};
    std::thread worker_;
    std::uint64_t next_request_id_ = 1U;
};
}
