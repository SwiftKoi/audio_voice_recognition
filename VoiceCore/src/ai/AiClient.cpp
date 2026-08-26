#include "ai/AiClient.h"
#include "logging/Logger.h"

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <sstream>
#include <atomic>
#include <iostream>

namespace voicecore::ai
{
namespace
{
size_t WriteCallback(void* contents, size_t size, size_t count, void* user_data)
{
    const size_t bytes = size * count;
    static_cast<std::string*>(user_data)->append(static_cast<const char*>(contents), bytes);
    return bytes;
}

bool Post(
    const std::string& url,
    const std::string& api_key,
    bool bearer,
    const nlohmann::json& payload,
    const std::atomic<bool>* cancel_requested,
    nlohmann::json& response,
    std::string& error)
{
    CURL* curl = curl_easy_init();
    if (curl == nullptr)
    {
        error = "curl_easy_init failed.";
        return false;
    }
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    std::string auth;
    if (bearer)
    {
        auth = "Authorization: Bearer " + api_key;
        headers = curl_slist_append(headers, auth.c_str());
        headers = curl_slist_append(headers, "HTTP-Referer: https://voice1c.local/");
        headers = curl_slist_append(headers, "X-Title: VoiceCore");
    }
    else
    {
        auth = "x-goog-api-key: " + api_key;
        headers = curl_slist_append(headers, auth.c_str());
    }
    const std::string body = payload.dump();
    std::string response_body;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "VoiceCore/0.1");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    if (cancel_requested != nullptr)
    {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION,
            +[](void* data, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
                return static_cast<const std::atomic<bool>*>(data)->load() ? 1 : 0;
            });
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel_requested);
    }
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    double dns_seconds = 0.0;
    double connect_seconds = 0.0;
    double tls_seconds = 0.0;
    double first_byte_seconds = 0.0;
    double total_seconds = 0.0;
    curl_easy_getinfo(curl, CURLINFO_NAMELOOKUP_TIME, &dns_seconds);
    curl_easy_getinfo(curl, CURLINFO_CONNECT_TIME, &connect_seconds);
    curl_easy_getinfo(curl, CURLINFO_APPCONNECT_TIME, &tls_seconds);
    curl_easy_getinfo(curl, CURLINFO_STARTTRANSFER_TIME, &first_byte_seconds);
    curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &total_seconds);
    if (result == CURLE_OK)
    {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    }
    std::ostringstream timing_log;
    timing_log
        << "http completed curl_code=" << static_cast<int>(result)
        << ", status=" << status
        << ", request_bytes=" << body.size()
        << ", response_bytes=" << response_body.size()
        << ", dns_ms=" << (dns_seconds * 1000.0)
        << ", connect_ms=" << (connect_seconds * 1000.0)
        << ", tls_ms=" << (tls_seconds * 1000.0)
        << ", first_byte_ms=" << (first_byte_seconds * 1000.0)
        << ", total_ms=" << (total_seconds * 1000.0);
    voicecore::logging::Info("runtime.ai.http", timing_log.str());
    std::cerr << voicecore::logging::CurrentTimestampLocal()
              << " [voicecore][ai][http] " << timing_log.str() << '\n';
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK)
    {
        error = std::string("AI request failed: ") + curl_easy_strerror(result);
        return false;
    }
    response = nlohmann::json::parse(response_body, nullptr, false);
    if (response.is_discarded())
    {
        error = "AI provider returned invalid JSON.";
        return false;
    }
    if (status < 200 || status >= 300)
    {
        std::ostringstream stream;
        stream << "AI provider returned HTTP " << status;
        if (response.contains("error"))
        {
            stream << ": " << response["error"].dump();
        }
        error = stream.str();
        return false;
    }
    return true;
}
}

bool Process(
    VoiceAiProvider provider,
    const std::string& api_key,
    const std::string& model_id,
    const std::string& prompt,
    const std::vector<Message>& messages,
    const std::atomic<bool>* cancel_requested,
    std::string& out_text,
    std::string& out_error)
{
    if (provider != VOICE_AI_PROVIDER_OPENROUTER && provider != VOICE_AI_PROVIDER_GOOGLE_GEMINI)
    {
        out_error = "Unsupported AI provider.";
        return false;
    }
    nlohmann::json response;
    if (provider == VOICE_AI_PROVIDER_OPENROUTER)
    {
        nlohmann::json request_messages = nlohmann::json::array();
        request_messages.push_back({{"role", "system"}, {"content", prompt}});
        for (const Message& message : messages)
        {
            request_messages.push_back({
                {"role", message.role == VOICE_AI_MESSAGE_ASSISTANT ? "assistant" : "user"},
                {"content", message.content}});
        }
        if (!Post(
                "https://openrouter.ai/api/v1/chat/completions",
                api_key,
                true,
                {{"model", model_id}, {"messages", request_messages}},
                cancel_requested,
                response,
                out_error))
        {
            return false;
        }
        try
        {
            out_text = response.at("choices").at(0).at("message").at("content").get<std::string>();
            return true;
        }
        catch (...)
        {
            out_error = "OpenRouter response does not contain answer text.";
            return false;
        }
    }

    nlohmann::json contents = nlohmann::json::array();
    for (const Message& message : messages)
    {
        contents.push_back({
            {"role", message.role == VOICE_AI_MESSAGE_ASSISTANT ? "model" : "user"},
            {"parts", nlohmann::json::array({{{"text", message.content}}})}});
    }
    const std::string url = "https://generativelanguage.googleapis.com/v1beta/models/" +
        model_id + ":generateContent";
    const nlohmann::json payload = {
        {"systemInstruction", {{"parts", nlohmann::json::array({{{"text", prompt}}})}}},
        {"contents", contents}};
    if (!Post(url, api_key, false, payload, cancel_requested, response, out_error))
    {
        return false;
    }
    try
    {
        const auto& parts = response.at("candidates").at(0).at("content").at("parts");
        for (const auto& part : parts)
        {
            if (part.contains("text") && part["text"].is_string())
            {
                out_text.append(part["text"].get<std::string>());
            }
        }
        if (!out_text.empty())
        {
            return true;
        }
        out_error = "Gemini response does not contain answer text.";
        return false;
    }
    catch (...)
    {
        out_error = "Gemini response does not contain answer text.";
        return false;
    }
}
}
