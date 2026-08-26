#include "asr/PersistentRecognizer.h"

#include <sherpa-onnx/c-api/c-api.h>

#include <dlfcn.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>

namespace voicecore::asr
{

namespace
{

constexpr std::size_t kResolveDepth = 6U;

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

    Dl_info info{};
    if (dladdr(reinterpret_cast<void*>(&ResolveReadablePath), &info) != 0 && info.dli_fname != nullptr)
    {
        std::filesystem::path module_dir = std::filesystem::path(info.dli_fname).parent_path();
        const std::filesystem::path module_candidate = module_dir / path;
        if (std::filesystem::exists(module_candidate))
        {
            return module_candidate;
        }

        if (module_dir.has_parent_path())
        {
            const std::filesystem::path parent_candidate = module_dir.parent_path() / path;
            if (std::filesystem::exists(parent_candidate))
            {
                return parent_candidate;
            }
        }
    }

    std::filesystem::path base = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < kResolveDepth; ++depth)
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

std::filesystem::path SelectExistingFile(
    const std::filesystem::path& dir,
    const std::array<const char*, 2U>& candidates)
{
    for (const char* candidate : candidates)
    {
        const std::filesystem::path path = dir / candidate;
        if (std::filesystem::exists(path))
        {
            return path;
        }
    }

    return {};
}

std::filesystem::path SelectEncoderPath(
    const std::filesystem::path& dir,
    const AsrModelDescriptor& model,
    const VoiceAsrEncoder encoder,
    std::string& out_error)
{
    const std::string& int8_name = model.files.rnnt_encoder_int8;
    const std::string& fp32_name = model.files.rnnt_encoder_fp32;
    if (int8_name.empty() || fp32_name.empty())
    {
        out_error = "RNNT encoder filenames are not configured in ModelRegistry.";
        return {};
    }

    const std::filesystem::path int8_path = dir / int8_name;
    const std::filesystem::path fp32_path = dir / fp32_name;

    switch (encoder)
    {
    case VOICE_ASR_ENCODER_INT8:
        if (std::filesystem::exists(int8_path))
        {
            return int8_path;
        }
        out_error = "INT8 encoder was requested but RNNT INT8 encoder file was not found.";
        return {};
    case VOICE_ASR_ENCODER_FP32:
        if (std::filesystem::exists(fp32_path))
        {
            return fp32_path;
        }
        out_error = "FP32 encoder was requested but RNNT FP32 encoder file was not found.";
        return {};
    case VOICE_ASR_ENCODER_AUTO:
    default:
        return SelectExistingFile(dir, {int8_name.c_str(), fp32_name.c_str()});
    }
}

} // namespace

void OfflineRecognizerDeleter::operator()(const SherpaOnnxOfflineRecognizer* value) const
{
    if (value != nullptr)
    {
        SherpaOnnxDestroyOfflineRecognizer(value);
    }
}

bool PersistentRecognizer::Start(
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
    const VoiceAsrEncoder encoder = profile.encoder;
    const std::uint32_t thread_count = profile.thread_count;

    if (model.family != AsrModelFamily::RnntOffline)
    {
        out_error = "Persistent ASR runtime currently supports only rnnt_offline models.";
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

    const std::filesystem::path encoder_path =
        SelectEncoderPath(resolved_model_dir, model, encoder, out_error);
    const std::string& decoder_name = model.files.rnnt_decoder;
    const std::string& joiner_name = model.files.rnnt_joiner;
    const std::string& tokens_name = model.files.rnnt_tokens;
    if (decoder_name.empty() || joiner_name.empty() || tokens_name.empty())
    {
        out_error = "RNNT decoder/joiner/tokens filenames are not configured in ModelRegistry.";
        ResetLocked();
        return false;
    }
    const std::filesystem::path decoder_path = resolved_model_dir / decoder_name;
    const std::filesystem::path joiner_path = resolved_model_dir / joiner_name;
    const std::filesystem::path tokens_path = resolved_model_dir / tokens_name;

    if (encoder_path.empty() ||
        !std::filesystem::exists(decoder_path) ||
        !std::filesystem::exists(joiner_path) ||
        !std::filesystem::exists(tokens_path))
    {
        if (out_error.empty())
        {
            out_error = "RNNT model files are missing in model_dir.";
        }
        ResetLocked();
        return false;
    }

    SherpaOnnxOfflineRecognizerConfig config;
    std::memset(&config, 0, sizeof(config));
    config.feat_config.sample_rate = 16000;
    config.feat_config.feature_dim = 80;
    const std::string encoder_string = encoder_path.string();
    const std::string decoder_string = decoder_path.string();
    const std::string joiner_string = joiner_path.string();
    const std::string tokens_string = tokens_path.string();
    config.model_config.transducer.encoder = encoder_string.c_str();
    config.model_config.transducer.decoder = decoder_string.c_str();
    config.model_config.transducer.joiner = joiner_string.c_str();
    config.model_config.tokens = tokens_string.c_str();
    config.model_config.num_threads = static_cast<int32_t>(thread_count);
    const std::string provider = profile.provider.empty() ? std::string("cpu") : profile.provider;
    config.model_config.provider = provider.c_str();
    config.model_config.debug = 0;
    config.decoding_method =
        profile.decoding_method == VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH
        ? "modified_beam_search"
        : "greedy_search";

    std::unique_ptr<const SherpaOnnxOfflineRecognizer, OfflineRecognizerDeleter> recognizer(
        SherpaOnnxCreateOfflineRecognizer(&config));
    if (!recognizer)
    {
        out_error = "Sherpa recognizer creation failed.";
        ResetLocked();
        return false;
    }

    recognizer_ = std::move(recognizer);
    resolved_model_dir_ = resolved_model_dir;
    active_model_ = model;
    encoder_ = encoder;
    thread_count_ = thread_count;
    is_running_ = true;
    return true;
}

void PersistentRecognizer::Stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    ResetLocked();
}

bool PersistentRecognizer::IsRunning() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return IsRunningLocked();
}

VoiceAsrEncoder PersistentRecognizer::Encoder() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return encoder_;
}

std::uint32_t PersistentRecognizer::ThreadCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return thread_count_;
}

void PersistentRecognizer::ResetLocked()
{
    recognizer_.reset();
    resolved_model_dir_.clear();
    active_model_ = {};
    is_running_ = false;
    encoder_ = VOICE_ASR_ENCODER_AUTO;
    thread_count_ = 1U;
}

bool PersistentRecognizer::IsRunningLocked() const
{
    return is_running_ && recognizer_ != nullptr;
}

} // namespace voicecore::asr
