#include "audio/SystemAudioCapture.h"

#include <pulse/error.h>
#include <pulse/pulseaudio.h>
#include <pulse/simple.h>

#include <string>
#include <utility>

namespace voicecore::audio
{
namespace
{

struct ServerInfoQuery
{
    std::string default_sink_name;
    bool finished = false;
};

void OnServerInfo(pa_context*, const pa_server_info* info, void* user_data)
{
    auto* query = static_cast<ServerInfoQuery*>(user_data);
    if (query == nullptr)
    {
        return;
    }
    if (info != nullptr && info->default_sink_name != nullptr)
    {
        query->default_sink_name = info->default_sink_name;
    }
    query->finished = true;
}

std::string FindDefaultMonitorSource(std::string& error)
{
    pa_mainloop* mainloop = pa_mainloop_new();
    if (mainloop == nullptr)
    {
        error = "Cannot create PulseAudio main loop.";
        return {};
    }

    pa_context* context = pa_context_new(pa_mainloop_get_api(mainloop), "VoiceCore system audio discovery");
    if (context == nullptr)
    {
        pa_mainloop_free(mainloop);
        error = "Cannot create PulseAudio context.";
        return {};
    }

    if (pa_context_connect(context, nullptr, PA_CONTEXT_NOFLAGS, nullptr) < 0)
    {
        error = std::string("Cannot connect to the audio server: ") + pa_strerror(pa_context_errno(context));
        pa_context_unref(context);
        pa_mainloop_free(mainloop);
        return {};
    }

    ServerInfoQuery query;
    bool request_started = false;
    while (!query.finished)
    {
        const pa_context_state_t state = pa_context_get_state(context);
        if (state == PA_CONTEXT_READY && !request_started)
        {
            pa_operation* operation = pa_context_get_server_info(context, OnServerInfo, &query);
            if (operation == nullptr)
            {
                error = "Cannot request audio server information.";
                break;
            }
            pa_operation_unref(operation);
            request_started = true;
        }
        else if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED)
        {
            error = std::string("Audio server connection failed: ") + pa_strerror(pa_context_errno(context));
            break;
        }

        int result = 0;
        if (pa_mainloop_iterate(mainloop, 1, &result) < 0)
        {
            error = "Audio server discovery loop failed.";
            break;
        }
    }

    pa_context_disconnect(context);
    pa_context_unref(context);
    pa_mainloop_free(mainloop);

    if (query.default_sink_name.empty())
    {
        if (error.empty())
        {
            error = "The audio server did not report a default output device.";
        }
        return {};
    }
    return query.default_sink_name + ".monitor";
}

} // namespace

struct SystemAudioCapture::Impl
{
    pa_simple* stream = nullptr;
    bool is_open = false;
    std::string last_error;
};

SystemAudioCapture::SystemAudioCapture(SystemAudioCaptureConfig config)
    : config_(std::move(config)), impl_(new Impl())
{
}

SystemAudioCapture::~SystemAudioCapture()
{
    Stop();
    delete impl_;
}

bool SystemAudioCapture::Open()
{
    Stop();
    impl_->last_error.clear();

    const std::string monitor_source = FindDefaultMonitorSource(impl_->last_error);
    if (monitor_source.empty())
    {
        return false;
    }

    const pa_sample_spec sample_spec{
        PA_SAMPLE_S16LE,
        config_.sample_rate_hz > 0U ? config_.sample_rate_hz : 16000U,
        1U};
    int pulse_error = 0;
    impl_->stream = pa_simple_new(
        nullptr,
        "VoiceCore",
        PA_STREAM_RECORD,
        monitor_source.c_str(),
        "System audio recognition",
        &sample_spec,
        nullptr,
        nullptr,
        &pulse_error);
    if (impl_->stream == nullptr)
    {
        impl_->last_error = std::string("Cannot open the system audio monitor '") + monitor_source +
                            "': " + pa_strerror(pulse_error);
        return false;
    }

    impl_->is_open = true;
    return true;
}

void SystemAudioCapture::Stop()
{
    if (impl_->stream != nullptr)
    {
        pa_simple_free(impl_->stream);
        impl_->stream = nullptr;
    }
    impl_->is_open = false;
}

bool SystemAudioCapture::IsOpen() const
{
    return impl_->is_open && impl_->stream != nullptr;
}

std::string SystemAudioCapture::GetLastError() const
{
    return impl_->last_error;
}

std::vector<std::int16_t> SystemAudioCapture::ReadNextChunk()
{
    if (!IsOpen())
    {
        return {};
    }

    std::vector<std::int16_t> samples(config_.chunk_samples > 0U ? config_.chunk_samples : 160U);
    int pulse_error = 0;
    if (pa_simple_read(impl_->stream, samples.data(), samples.size() * sizeof(std::int16_t), &pulse_error) < 0)
    {
        impl_->last_error = std::string("System audio read failed: ") + pa_strerror(pulse_error);
        Stop();
        return {};
    }
    return samples;
}

} // namespace voicecore::audio
