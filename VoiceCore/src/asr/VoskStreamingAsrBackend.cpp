#include "asr/VoskStreamingAsrBackend.h"

#include <vosk_api.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <limits>

namespace voicecore::asr
{

namespace
{

std::filesystem::path ResolveReadablePath(const std::filesystem::path& path)
{
    if (path.empty())
    {
        return {};
    }

    if (std::filesystem::exists(path))
    {
        return path;
    }

    if (path.is_absolute())
    {
        return {};
    }

    std::filesystem::path base = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < 6U; ++depth)
    {
        const std::filesystem::path candidate = base / path;
        if (std::filesystem::exists(candidate))
        {
            return candidate;
        }
        if (!base.has_parent_path())
        {
            break;
        }
        base = base.parent_path();
    }

    return {};
}

bool IsExistingFile(
    const std::filesystem::path& root,
    const std::string& relative)
{
    if (relative.empty())
    {
        return false;
    }
    return std::filesystem::exists(root / relative);
}

bool ValidateVoskFiles(
    const AsrModelDescriptor& model,
    const std::filesystem::path& model_dir,
    std::string& out_error)
{
    if (!IsExistingFile(model_dir, model.files.vosk_am_final_mdl))
    {
        out_error = "Vosk model file missing: " + model.files.vosk_am_final_mdl;
        return false;
    }
    if (!IsExistingFile(model_dir, model.files.vosk_graph_hclr_fst))
    {
        out_error = "Vosk model file missing: " + model.files.vosk_graph_hclr_fst;
        return false;
    }
    if (!IsExistingFile(model_dir, model.files.vosk_graph_gr_fst))
    {
        out_error = "Vosk model file missing: " + model.files.vosk_graph_gr_fst;
        return false;
    }
    if (!IsExistingFile(model_dir, model.files.vosk_conf_model_conf))
    {
        out_error = "Vosk model file missing: " + model.files.vosk_conf_model_conf;
        return false;
    }
    return true;
}

std::string ExtractTextField(const char* json_text, const char* key)
{
    if (json_text == nullptr || key == nullptr)
    {
        return {};
    }

    try
    {
        const nlohmann::json parsed = nlohmann::json::parse(json_text);
        const auto it = parsed.find(key);
        if (it == parsed.end() || !it->is_string())
        {
            return {};
        }
        return it->get<std::string>();
    }
    catch (...)
    {
        return {};
    }
}

} // namespace

void VoskModelDeleter::operator()(VoskModel* model) const
{
    if (model != nullptr)
    {
        vosk_model_free(model);
    }
}

void VoskRecognizerDeleter::operator()(VoskRecognizer* recognizer) const
{
    if (recognizer != nullptr)
    {
        vosk_recognizer_free(recognizer);
    }
}

bool VoskStreamingAsrBackend::Start(
    const ResolvedAsrProfile& profile,
    std::string& out_error)
{
    out_error.clear();
    std::lock_guard<std::mutex> lock(mutex_);

    if (profile.model == nullptr)
    {
        out_error = "Resolved ASR profile has no model.";
        ResetLocked();
        return false;
    }

    const AsrModelDescriptor& model = *profile.model;
    const std::uint32_t thread_count = profile.thread_count;
    if (thread_count == 0U ||
        thread_count > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Invalid ASR thread count.";
        ResetLocked();
        return false;
    }

    const std::filesystem::path resolved_model_dir = ResolveReadablePath(model.model_dir);
    if (resolved_model_dir.empty() || !std::filesystem::is_directory(resolved_model_dir))
    {
        out_error = "Model directory was not found.";
        ResetLocked();
        return false;
    }

    if (!ValidateVoskFiles(model, resolved_model_dir, out_error))
    {
        ResetLocked();
        return false;
    }

    const std::uint32_t configured_sample_rate =
        model.required_sample_rate_hz > 0U ? model.required_sample_rate_hz : 16000U;
    const std::string model_dir_string = resolved_model_dir.string();

    std::unique_ptr<VoskModel, VoskModelDeleter> new_model(
        vosk_model_new(model_dir_string.c_str()));
    if (!new_model)
    {
        out_error = "Vosk model creation failed.";
        ResetLocked();
        return false;
    }

    std::unique_ptr<VoskRecognizer, VoskRecognizerDeleter> new_recognizer(
        vosk_recognizer_new(new_model.get(), static_cast<float>(configured_sample_rate)));
    if (!new_recognizer)
    {
        out_error = "Vosk recognizer creation failed.";
        ResetLocked();
        return false;
    }

    model_ = std::move(new_model);
    recognizer_ = std::move(new_recognizer);
    active_model_ = model;
    thread_count_ = thread_count;
    expected_sample_rate_hz_ = configured_sample_rate;
    is_running_ = true;
    return true;
}

void VoskStreamingAsrBackend::Stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    ResetLocked();
}

bool VoskStreamingAsrBackend::IsRunning() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return IsRunningLocked();
}

std::string VoskStreamingAsrBackend::ActiveModelId() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return IsRunningLocked() ? active_model_.id : std::string();
}

std::uint32_t VoskStreamingAsrBackend::ThreadCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return thread_count_;
}

std::uint32_t VoskStreamingAsrBackend::ExpectedSampleRateHz() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return expected_sample_rate_hz_;
}

bool VoskStreamingAsrBackend::AcceptSamples(
    const std::int16_t* samples,
    const std::size_t sample_count,
    const std::uint32_t sample_rate_hz,
    std::string& out_partial_text,
    std::string& out_error)
{
    out_partial_text.clear();
    out_error.clear();

    if (samples == nullptr || sample_count == 0U || sample_rate_hz == 0U)
    {
        out_error = "Invalid streaming samples.";
        return false;
    }

    if (sample_count > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Streaming sample count is too large.";
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    if (sample_rate_hz != expected_sample_rate_hz_)
    {
        out_error = "Unexpected streaming sample rate.";
        return false;
    }

    const int accept_status = vosk_recognizer_accept_waveform_s(
        recognizer_.get(),
        samples,
        static_cast<int>(sample_count));
    if (accept_status < 0)
    {
        out_error = "Vosk failed to process streaming samples.";
        return false;
    }

    saw_endpoint_ = saw_endpoint_ || (accept_status > 0);
    out_partial_text = ExtractTextField(
        vosk_recognizer_partial_result(recognizer_.get()),
        "partial");
    last_partial_text_ = out_partial_text;
    return true;
}

bool VoskStreamingAsrBackend::AcceptSamples(
    const std::vector<std::int16_t>& samples,
    const std::uint32_t sample_rate_hz,
    std::string& out_partial_text,
    std::string& out_error)
{
    return AcceptSamples(samples.data(), samples.size(), sample_rate_hz, out_partial_text, out_error);
}

bool VoskStreamingAsrBackend::FinalizeSegment(
    std::string& out_final_text,
    std::string& out_error)
{
    out_final_text.clear();
    out_error.clear();

    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    if (saw_endpoint_)
    {
        out_final_text = ExtractTextField(vosk_recognizer_result(recognizer_.get()), "text");
    }
    if (out_final_text.empty())
    {
        out_final_text = ExtractTextField(vosk_recognizer_final_result(recognizer_.get()), "text");
    }
    if (out_final_text.empty())
    {
        out_final_text = last_partial_text_;
    }

    vosk_recognizer_reset(recognizer_.get());
    last_partial_text_.clear();
    saw_endpoint_ = false;
    return true;
}

bool VoskStreamingAsrBackend::ResetSegment(std::string& out_error)
{
    out_error.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    vosk_recognizer_reset(recognizer_.get());
    last_partial_text_.clear();
    saw_endpoint_ = false;
    return true;
}

void VoskStreamingAsrBackend::ResetLocked()
{
    recognizer_.reset();
    model_.reset();
    active_model_ = {};
    thread_count_ = 1U;
    expected_sample_rate_hz_ = 0U;
    last_partial_text_.clear();
    saw_endpoint_ = false;
    is_running_ = false;
}

bool VoskStreamingAsrBackend::IsRunningLocked() const
{
    return is_running_ && model_ != nullptr && recognizer_ != nullptr;
}

} // namespace voicecore::asr
