#include "ai/AiSession.h"
#include "logging/Logger.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <utility>

namespace voicecore::ai
{
namespace
{
void LogTimeline(const std::string& message)
{
    voicecore::logging::Info("runtime.ai", message);
    std::cerr << voicecore::logging::CurrentTimestampLocal()
              << " [voicecore][ai] " << message << '\n';
}

long long ElapsedMilliseconds(const std::chrono::steady_clock::time_point started_at)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started_at).count();
}
} // namespace

AiSession::~AiSession()
{
    Stop();
}

VoiceStatus AiSession::Start(
    const VoiceAiConfig& config,
    const VoiceCallbacks& callbacks,
    std::string& error)
{
    Stop();
    if ((config.provider != VOICE_AI_PROVIDER_OPENROUTER &&
         config.provider != VOICE_AI_PROVIDER_GOOGLE_GEMINI) ||
        config.api_key == nullptr || config.api_key[0] == '\0' ||
        config.model_id == nullptr || config.model_id[0] == '\0' ||
        config.prompt == nullptr || config.prompt[0] == '\0')
    {
        error = "AI provider, API key, model, and prompt are required.";
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callbacks_ = callbacks;
        provider_ = config.provider;
        api_key_ = config.api_key;
        model_id_ = config.model_id;
        prompt_ = config.prompt;
        retry_count_ = std::min<std::uint32_t>(config.retry_count, 10U);
        maximum_context_messages_ = config.maximum_context_messages == 0U ? 40U :
            std::min<std::uint32_t>(config.maximum_context_messages, 200U);
        if ((maximum_context_messages_ & 1U) != 0U)
        {
            --maximum_context_messages_;
        }
        maximum_context_messages_ = std::max<std::uint32_t>(2U, maximum_context_messages_);
        queue_.clear();
        history_.clear();
        stop_requested_.store(false);
        running_ = true;
    }
    worker_ = std::thread(&AiSession::WorkerLoop, this);
    LogTimeline(
        "session started provider=" + std::to_string(static_cast<int>(provider_)) +
        ", model=" + model_id_ +
        ", retries=" + std::to_string(retry_count_) +
        ", max_context_messages=" + std::to_string(maximum_context_messages_));
    error.clear();
    return VOICE_STATUS_OK;
}

void AiSession::Stop()
{
    stop_requested_.store(true);
    std::size_t discarded_count = 0U;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        discarded_count = queue_.size();
        queue_.clear();
    }
    wake_.notify_all();
    if (worker_.joinable())
    {
        worker_.join();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    history_.clear();
    LogTimeline("session stopped discarded_queue_items=" + std::to_string(discarded_count));
}

VoiceStatus AiSession::Enqueue(std::string text)
{
    if (text.empty())
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }
    std::uint64_t request_id = 0U;
    std::size_t queue_depth = 0U;
    const std::size_t text_length = text.size();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_)
        {
            return VOICE_STATUS_INVALID_STATE;
        }
        request_id = next_request_id_++;
        queue_.push_back(PendingRequest{
            request_id,
            std::move(text),
            std::chrono::steady_clock::now()});
        queue_depth = queue_.size();
    }
    LogTimeline(
        "request=" + std::to_string(request_id) +
        " enqueued text_len=" + std::to_string(text_length) +
        ", queue_depth=" + std::to_string(queue_depth));
    wake_.notify_one();
    return VOICE_STATUS_OK;
}

bool AiSession::IsRunning() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
}

void AiSession::WorkerLoop()
{
    for (;;)
    {
        PendingRequest pending;
        std::string source;
        std::vector<Message> request_messages;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this]() { return stop_requested_.load() || !queue_.empty(); });
            if (stop_requested_.load())
            {
                return;
            }
            pending = std::move(queue_.front());
            queue_.pop_front();
            source = std::move(pending.text);
            request_messages = history_;
        }
        const auto request_started_at = std::chrono::steady_clock::now();
        LogTimeline(
            "request=" + std::to_string(pending.id) +
            " dequeued queue_wait_ms=" + std::to_string(ElapsedMilliseconds(pending.enqueued_at)) +
            ", context_messages=" + std::to_string(request_messages.size()) +
            ", text_len=" + std::to_string(source.size()));
        request_messages.push_back({VOICE_AI_MESSAGE_USER, source});
        std::string response;
        std::string error;
        std::uint32_t attempts = 0U;
        for (; attempts <= retry_count_ && !stop_requested_.load(); ++attempts)
        {
            const auto attempt_started_at = std::chrono::steady_clock::now();
            LogTimeline(
                "request=" + std::to_string(pending.id) +
                " attempt=" + std::to_string(attempts + 1U) + " started");
            if (Process(provider_, api_key_, model_id_, prompt_, request_messages,
                    &stop_requested_, response, error))
            {
                LogTimeline(
                    "request=" + std::to_string(pending.id) +
                    " attempt=" + std::to_string(attempts + 1U) +
                    " succeeded duration_ms=" + std::to_string(ElapsedMilliseconds(attempt_started_at)) +
                    ", response_len=" + std::to_string(response.size()));
                ++attempts;
                break;
            }
            LogTimeline(
                "request=" + std::to_string(pending.id) +
                " attempt=" + std::to_string(attempts + 1U) +
                " failed duration_ms=" + std::to_string(ElapsedMilliseconds(attempt_started_at)) +
                ", error=" + voicecore::logging::TruncateForLog(error));
        }
        if (stop_requested_.load())
        {
            LogTimeline(
                "request=" + std::to_string(pending.id) +
                " cancelled total_ms=" + std::to_string(ElapsedMilliseconds(request_started_at)));
            return;
        }
        if (response.empty())
        {
            LogTimeline(
                "request=" + std::to_string(pending.id) +
                " exhausted attempts=" + std::to_string(attempts) +
                ", total_ms=" + std::to_string(ElapsedMilliseconds(request_started_at)));
            EmitError(source, error, attempts);
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            history_.push_back({VOICE_AI_MESSAGE_USER, source});
            history_.push_back({VOICE_AI_MESSAGE_ASSISTANT, response});
            while (history_.size() > maximum_context_messages_)
            {
                history_.erase(history_.begin(), history_.begin() + 2);
            }
        }
        LogTimeline(
            "request=" + std::to_string(pending.id) +
            " completed total_ms=" + std::to_string(ElapsedMilliseconds(request_started_at)) +
            ", response_len=" + std::to_string(response.size()));
        EmitResponse(source, response);
    }
}

void AiSession::EmitResponse(const std::string& source, const std::string& response) const
{
    if (callbacks_.OnAiResponse == nullptr)
    {
        return;
    }
    const VoiceAiResponseEvent event{source.c_str(), response.c_str()};
    callbacks_.OnAiResponse(&event, callbacks_.user_data);
}

void AiSession::EmitError(
    const std::string& source,
    const std::string& error,
    const std::uint32_t attempts) const
{
    if (callbacks_.OnAiError == nullptr)
    {
        return;
    }
    const VoiceAiErrorEvent event{source.c_str(), error.c_str(), attempts};
    callbacks_.OnAiError(&event, callbacks_.user_data);
}
}
