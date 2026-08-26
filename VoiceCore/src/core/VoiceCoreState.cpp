#include "core/VoiceCoreState.h"
#include "encoding/AudioEncoder.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

namespace
{

std::string SafeString(const char* value)
{
    return value == nullptr ? std::string() : std::string(value);
}

} // namespace

namespace voicecore::core
{

VoiceContext OwnedContext::ToPublic() const
{
    return VoiceContext{
        current_form.empty() ? nullptr : current_form.c_str(),
        user.empty() ? nullptr : user.c_str(),
        config_json.empty() ? nullptr : config_json.c_str()};
}

VoiceVocabulary OwnedVocabulary::ToPublic() const
{
    public_items.clear();
    public_items.reserve(items.size());
    for (const OwnedVocabularyItem& item : items)
    {
        public_items.push_back(VoiceVocabularyItem{
            item.phrase.empty() ? nullptr : item.phrase.c_str(),
            item.action.empty() ? nullptr : item.action.c_str(),
            item.display.empty() ? nullptr : item.display.c_str()});
    }

    return VoiceVocabulary{
        public_items.empty() ? nullptr : public_items.data(),
        public_items.size()};
}

std::size_t MillisecondsToSamples(const std::uint32_t milliseconds, const std::uint32_t sample_rate_hz)
{
    return static_cast<std::size_t>(
        (static_cast<std::uint64_t>(milliseconds) * sample_rate_hz) / 1000U);
}

std::size_t DetermineChunkSamples(const std::uint32_t sample_rate_hz)
{
    const std::size_t chunk_samples = MillisecondsToSamples(10U, sample_rate_hz);
    return chunk_samples == 0U ? 1U : chunk_samples;
}

voicecore::transport::MockScenario ToMockScenario(const std::uint32_t value)
{
    switch (value)
    {
    case 0U:
        return voicecore::transport::MockScenario::Confirm;
    case 1U:
        return voicecore::transport::MockScenario::Disambiguate;
    case 2U:
        return voicecore::transport::MockScenario::InvalidJson;
    case 3U:
        return voicecore::transport::MockScenario::Timeout;
    default:
        return voicecore::transport::MockScenario::Confirm;
    }
}

OwnedConfig MakeOwnedConfig(const VoiceConfig& config)
{
    OwnedConfig owned;
    owned.server_url = SafeString(config.server_url);
    owned.log_path = SafeString(config.log_path);
    owned.capture_device_id = SafeString(config.capture_device_id);
    owned.test_audio_path = SafeString(config.test_audio_path);
    owned.vad_start_threshold = config.vad_start_threshold > 0.0 ? config.vad_start_threshold : 0.5;
    owned.vad_preroll_ms = config.vad_preroll_ms == 0U ? 300U : config.vad_preroll_ms;
    owned.vad_silence_ms = config.vad_silence_ms == 0U ? 700U : config.vad_silence_ms;
    owned.request_timeout_ms = config.request_timeout_ms == 0U ? 5000U : config.request_timeout_ms;
    owned.audio_buffer_ms = config.audio_buffer_ms == 0U ? 5000U : config.audio_buffer_ms;
    owned.sample_rate_hz = config.sample_rate_hz == 0U ? 16000U : config.sample_rate_hz;
    owned.channel_count = config.channel_count == 0U ? 1U : config.channel_count;
    owned.bits_per_sample = config.bits_per_sample == 0U ? 16U : config.bits_per_sample;
    owned.use_mock_transport = config.use_mock_transport;
    owned.mock_scenario = config.mock_scenario;
    owned.capture_source = config.capture_source == VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO
                               ? VOICE_CAPTURE_SOURCE_SYSTEM_AUDIO
                               : VOICE_CAPTURE_SOURCE_MICROPHONE;
    return owned;
}

OwnedContext MakeOwnedContext(const VoiceContext& context)
{
    OwnedContext owned;
    owned.current_form = SafeString(context.current_form);
    owned.user = SafeString(context.user);
    owned.config_json = SafeString(context.config_json);
    return owned;
}

OwnedVocabulary MakeOwnedVocabulary(const VoiceVocabulary& vocabulary)
{
    OwnedVocabulary owned;
    if (vocabulary.items == nullptr || vocabulary.item_count == 0U)
    {
        return owned;
    }

    owned.items.reserve(vocabulary.item_count);
    for (std::size_t index = 0U; index < vocabulary.item_count; ++index)
    {
        const VoiceVocabularyItem& item = vocabulary.items[index];
        owned.items.push_back(OwnedVocabularyItem{
            SafeString(item.phrase),
            SafeString(item.action),
            SafeString(item.display)});
    }

    return owned;
}

voicecore::vad::VadConfig MakeVadConfig(const OwnedConfig& config)
{
    voicecore::vad::VadConfig vad_config;
    vad_config.sample_rate_hz = config.sample_rate_hz;
    vad_config.frame_samples = DetermineChunkSamples(config.sample_rate_hz);
    vad_config.start_threshold = config.vad_start_threshold;
    vad_config.preroll_ms = config.vad_preroll_ms;
    vad_config.silence_ms = config.vad_silence_ms;
    vad_config.min_speech_ms = 150U;
    return vad_config;
}

voicecore::encoding::AudioFormat MakeAudioFormat(const OwnedConfig& config)
{
    return voicecore::encoding::AudioFormat{
        config.sample_rate_hz,
        config.channel_count,
        config.bits_per_sample};
}

void JoinThread(std::thread& thread)
{
    if (thread.joinable())
    {
        thread.join();
    }
}

VoiceStatus ResolveResult(
    ::VoiceCoreHandle* handle,
    const char* result_id)
{
    if (handle == nullptr || result_id == nullptr || result_id[0] == '\0')
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(handle->result_mutex);
    const auto it = std::find(
        handle->pending_result_ids.begin(),
        handle->pending_result_ids.end(),
        result_id);
    if (it == handle->pending_result_ids.end())
    {
        return VOICE_STATUS_INVALID_STATE;
    }

    handle->pending_result_ids.erase(it);
    return VOICE_STATUS_OK;
}

VoiceStatus CopyResultText(const std::string& text, const char** out_text)
{
    if (out_text == nullptr)
    {
        return VOICE_STATUS_INVALID_ARGUMENT;
    }

    *out_text = nullptr;

    char* buffer = new (std::nothrow) char[text.size() + 1U];
    if (buffer == nullptr)
    {
        return VOICE_STATUS_RUNTIME_ERROR;
    }

    if (!text.empty())
    {
        std::memcpy(buffer, text.data(), text.size());
    }
    buffer[text.size()] = '\0';
    *out_text = buffer;
    return VOICE_STATUS_OK;
}

void SetLastError(::VoiceCoreHandle* handle, std::string message)
{
    if (handle == nullptr)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(handle->state_mutex);
    handle->last_error_message = std::move(message);
}

void ClearLastError(::VoiceCoreHandle* handle)
{
    SetLastError(handle, std::string());
}

} // namespace voicecore::core
