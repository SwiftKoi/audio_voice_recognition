#include "asr/StreamingRecognizer.h"

#include <sherpa-onnx/c-api/c-api.h>

#include <dlfcn.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string_view>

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

bool DecodeReadyFrames(
    const SherpaOnnxOnlineRecognizer* recognizer,
    const SherpaOnnxOnlineStream* stream)
{
    if (recognizer == nullptr || stream == nullptr)
    {
        return false;
    }

    while (SherpaOnnxIsOnlineStreamReady(recognizer, stream) != 0)
    {
        SherpaOnnxDecodeOnlineStream(recognizer, stream);
    }

    return true;
}

struct OnlineResultDeleter
{
    void operator()(const SherpaOnnxOnlineRecognizerResult* value) const
    {
        if (value != nullptr)
        {
            SherpaOnnxDestroyOnlineRecognizerResult(value);
        }
    }
};

std::string ResolveProvider(const std::string& provider)
{
    if (provider.empty())
    {
        return "cpu";
    }

    std::string normalized = provider;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](const unsigned char ch)
                   { return static_cast<char>(std::tolower(ch)); });
    return normalized;
}

std::filesystem::path SelectExistingFile(
    const std::filesystem::path& dir,
    const std::array<const char*, 2U>& candidates)
{
    for (const char* candidate : candidates)
    {
        if (candidate == nullptr || candidate[0] == '\0')
        {
            continue;
        }

        const std::filesystem::path path = dir / candidate;
        if (std::filesystem::exists(path))
        {
            return path;
        }
    }

    return {};
}

std::filesystem::path SelectTransducerPath(
    const std::filesystem::path& dir,
    const std::string& int8_name,
    const std::string& fp32_name,
    const VoiceAsrEncoder encoder,
    const char* label,
    std::string& out_error)
{
    if (fp32_name.empty() && int8_name.empty())
    {
        out_error = std::string("Streaming transducer ") + label +
                    " filenames are not configured in ModelRegistry.";
        return {};
    }

    switch (encoder)
    {
    case VOICE_ASR_ENCODER_INT8:
        if (!int8_name.empty())
        {
            const std::filesystem::path int8_path = dir / int8_name;
            if (std::filesystem::exists(int8_path))
            {
                return int8_path;
            }
        }
        out_error = std::string("INT8 encoder was requested but transducer ") + label +
                    " INT8 model file was not found.";
        return {};
    case VOICE_ASR_ENCODER_FP32:
        if (!fp32_name.empty())
        {
            const std::filesystem::path fp32_path = dir / fp32_name;
            if (std::filesystem::exists(fp32_path))
            {
                return fp32_path;
            }
        }
        out_error = std::string("FP32 encoder was requested but transducer ") + label +
                    " FP32 model file was not found.";
        return {};
    case VOICE_ASR_ENCODER_AUTO:
    default:
        return SelectExistingFile(dir, {int8_name.c_str(), fp32_name.c_str()});
    }
}

void StripBlkTokensInPlace(std::string& text)
{
    constexpr std::string_view kBlk = "<blk>";

    std::size_t pos = 0U;
    while ((pos = text.find(kBlk.data(), pos, kBlk.size())) != std::string::npos)
    {
        text.erase(pos, kBlk.size());
    }

    std::string compact;
    compact.reserve(text.size());
    bool last_was_space = false;
    for (const char ch : text)
    {
        const bool is_space = std::isspace(static_cast<unsigned char>(ch)) != 0;
        if (is_space)
        {
            if (!compact.empty() && !last_was_space)
            {
                compact.push_back(' ');
            }
        }
        else
        {
            compact.push_back(ch);
        }
        last_was_space = is_space;
    }

    if (!compact.empty() && compact.back() == ' ')
    {
        compact.pop_back();
    }

    text.swap(compact);
}

} // namespace

void OnlineRecognizerDeleter::operator()(const SherpaOnnxOnlineRecognizer* value) const
{
    if (value != nullptr)
    {
        SherpaOnnxDestroyOnlineRecognizer(value);
    }
}

void OnlineStreamDeleter::operator()(const SherpaOnnxOnlineStream* value) const
{
    if (value != nullptr)
    {
        SherpaOnnxDestroyOnlineStream(value);
    }
}

bool StreamingRecognizer::Start(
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
    const std::uint32_t max_active_paths = profile.max_active_paths;

    if (thread_count == 0U ||
        thread_count > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Invalid ASR thread count.";
        ResetLocked();
        return false;
    }

    if (max_active_paths == 0U ||
        max_active_paths > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "Invalid ASR max active paths.";
        ResetLocked();
        return false;
    }

    if (model.family != AsrModelFamily::OnlineTransducer)
    {
        out_error = "Streaming ASR runtime supports only online transducer models.";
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

    std::filesystem::path tokens_path;
    std::filesystem::path transducer_encoder_path;
    std::filesystem::path transducer_decoder_path;
    std::filesystem::path transducer_joiner_path;
    std::filesystem::path transducer_bpe_vocab_path;
    if (model.family == AsrModelFamily::OnlineTransducer)
    {
        const std::string& tokens_name = model.files.tokens;
        if (tokens_name.empty())
        {
            out_error = "Streaming transducer encoder/decoder/joiner/tokens filenames are not configured in ModelRegistry.";
            ResetLocked();
            return false;
        }
        transducer_encoder_path = SelectTransducerPath(
            resolved_model_dir,
            model.files.transducer_encoder_int8,
            model.files.transducer_encoder,
            encoder,
            "encoder",
            out_error);
        transducer_decoder_path = SelectTransducerPath(
            resolved_model_dir,
            model.files.transducer_decoder_int8,
            model.files.transducer_decoder,
            encoder,
            "decoder",
            out_error);
        transducer_joiner_path = SelectTransducerPath(
            resolved_model_dir,
            model.files.transducer_joiner_int8,
            model.files.transducer_joiner,
            encoder,
            "joiner",
            out_error);
        if (!model.files.transducer_bpe_vocab.empty())
        {
            transducer_bpe_vocab_path = resolved_model_dir / model.files.transducer_bpe_vocab;
            if (!std::filesystem::exists(transducer_bpe_vocab_path))
            {
                out_error = "Streaming transducer BPE vocab file was not found.";
                ResetLocked();
                return false;
            }
        }
        tokens_path = resolved_model_dir / tokens_name;
        if (transducer_encoder_path.empty() ||
            transducer_decoder_path.empty() ||
            transducer_joiner_path.empty() ||
            !std::filesystem::exists(transducer_decoder_path) ||
            !std::filesystem::exists(transducer_joiner_path) ||
            !std::filesystem::exists(tokens_path))
        {
            if (out_error.empty())
            {
                out_error = "Streaming transducer model files are missing in model_dir.";
            }
            ResetLocked();
            return false;
        }
    }

    SherpaOnnxOnlineRecognizerConfig config;
    std::memset(&config, 0, sizeof(config));

    const std::uint32_t configured_sample_rate =
        model.required_sample_rate_hz > 0U ? model.required_sample_rate_hz : 8000U;
    config.feat_config.sample_rate = static_cast<int32_t>(configured_sample_rate);
    config.feat_config.feature_dim = 80;

    const std::string tokens_string = tokens_path.string();
    const std::string provider_string = ResolveProvider(profile.provider);
    std::string transducer_encoder_string;
    std::string transducer_decoder_string;
    std::string transducer_joiner_string;
    std::string modeling_unit_string;
    std::string transducer_bpe_vocab_string;
    transducer_encoder_string = transducer_encoder_path.string();
    transducer_decoder_string = transducer_decoder_path.string();
    transducer_joiner_string = transducer_joiner_path.string();
    if (!transducer_bpe_vocab_path.empty())
    {
        modeling_unit_string = "bpe";
        transducer_bpe_vocab_string = transducer_bpe_vocab_path.string();
        config.model_config.modeling_unit = modeling_unit_string.c_str();
        config.model_config.bpe_vocab = transducer_bpe_vocab_string.c_str();
    }
    config.model_config.transducer.encoder = transducer_encoder_string.c_str();
    config.model_config.transducer.decoder = transducer_decoder_string.c_str();
    config.model_config.transducer.joiner = transducer_joiner_string.c_str();
    config.model_config.tokens = tokens_string.c_str();
    config.model_config.num_threads = static_cast<int32_t>(thread_count);
    config.model_config.provider = provider_string.c_str();
    config.model_config.debug = 0;
    config.decoding_method =
        profile.decoding_method == VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH
        ? "modified_beam_search"
        : "greedy_search";
    config.max_active_paths = static_cast<int32_t>(max_active_paths);

    std::unique_ptr<const SherpaOnnxOnlineRecognizer, OnlineRecognizerDeleter> recognizer(
        SherpaOnnxCreateOnlineRecognizer(&config));
    if (!recognizer)
    {
        out_error = "Sherpa online recognizer creation failed.";
        ResetLocked();
        return false;
    }

    std::unique_ptr<const SherpaOnnxOnlineStream, OnlineStreamDeleter> stream(
        SherpaOnnxCreateOnlineStream(recognizer.get()));
    if (!stream)
    {
        out_error = "Sherpa online stream creation failed.";
        ResetLocked();
        return false;
    }

    recognizer_ = std::move(recognizer);
    stream_ = std::move(stream);
    active_model_ = model;
    thread_count_ = thread_count;
    max_active_paths_ = max_active_paths;
    provider_ = provider_string;
    expected_sample_rate_hz_ = configured_sample_rate;
    is_running_ = true;
    return true;
}

void StreamingRecognizer::Stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    ResetLocked();
}

bool StreamingRecognizer::IsRunning() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return IsRunningLocked();
}

std::string StreamingRecognizer::ActiveModelId() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return IsRunningLocked() ? active_model_.id : std::string();
}

std::uint32_t StreamingRecognizer::ThreadCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return thread_count_;
}

std::uint32_t StreamingRecognizer::ExpectedSampleRateHz() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return expected_sample_rate_hz_;
}

bool StreamingRecognizer::AcceptSamples(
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

    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    ConvertPcm16ToFloatBufferLocked(samples, sample_count);
    SherpaOnnxOnlineStreamAcceptWaveform(
        stream_.get(),
        static_cast<int32_t>(sample_rate_hz),
        float_samples_buffer_.data(),
        static_cast<int32_t>(float_samples_buffer_.size()));

    if (!DecodeReadyFrames(recognizer_.get(), stream_.get()))
    {
        out_error = "Failed to decode streaming frames.";
        return false;
    }

    const std::unique_ptr<const SherpaOnnxOnlineRecognizerResult, OnlineResultDeleter> result(
        SherpaOnnxGetOnlineStreamResult(recognizer_.get(), stream_.get()));
    if (!result || result->text == nullptr)
    {
        out_error = "Sherpa returned no streaming result.";
        return false;
    }

    out_partial_text = result->text;
    StripBlkTokensInPlace(out_partial_text);
    return true;
}

bool StreamingRecognizer::AcceptSamples(
    const std::vector<std::int16_t>& samples,
    const std::uint32_t sample_rate_hz,
    std::string& out_partial_text,
    std::string& out_error)
{
    return AcceptSamples(samples.data(), samples.size(), sample_rate_hz, out_partial_text, out_error);
}

bool StreamingRecognizer::FinalizeSegment(std::string& out_final_text, std::string& out_error)
{
    out_final_text.clear();
    out_error.clear();

    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    SherpaOnnxOnlineStreamInputFinished(stream_.get());
    if (!DecodeReadyFrames(recognizer_.get(), stream_.get()))
    {
        out_error = "Failed to decode finalized streaming segment.";
        return false;
    }

    const std::unique_ptr<const SherpaOnnxOnlineRecognizerResult, OnlineResultDeleter> result(
        SherpaOnnxGetOnlineStreamResult(recognizer_.get(), stream_.get()));
    if (!result || result->text == nullptr)
    {
        out_error = "Sherpa returned no finalized streaming result.";
        return false;
    }

    out_final_text = result->text;
    StripBlkTokensInPlace(out_final_text);
    SherpaOnnxOnlineStreamReset(recognizer_.get(), stream_.get());
    return true;
}

bool StreamingRecognizer::ResetSegment(std::string& out_error)
{
    out_error.clear();

    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsRunningLocked())
    {
        out_error = "Streaming ASR runtime is not running.";
        return false;
    }

    SherpaOnnxOnlineStreamReset(recognizer_.get(), stream_.get());
    return true;
}

void StreamingRecognizer::ResetLocked()
{
    stream_.reset();
    recognizer_.reset();
    float_samples_buffer_.clear();
    active_model_ = {};
    thread_count_ = 1U;
    max_active_paths_ = 8U;
    provider_ = "cpu";
    expected_sample_rate_hz_ = 0U;
    is_running_ = false;
}

bool StreamingRecognizer::IsRunningLocked() const
{
    return is_running_ && recognizer_ != nullptr && stream_ != nullptr;
}

void StreamingRecognizer::ConvertPcm16ToFloatBufferLocked(
    const std::int16_t* samples,
    const std::size_t sample_count)
{
    float_samples_buffer_.resize(sample_count);
    for (std::size_t index = 0U; index < sample_count; ++index)
    {
        float_samples_buffer_[index] = static_cast<float>(samples[index]) / 32768.0F;
    }
}

} // namespace voicecore::asr
