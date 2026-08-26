#include "intent/IntentClassifier.h"
#include "logging/Logger.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <unordered_set>

namespace voicecore::intent
{

namespace
{

constexpr std::size_t kResolveDepth = 6U;
constexpr const char* kModelRootRelativePathPrimary = "assets/models/intent-classifier-ru";
constexpr const char* kModelRootRelativePathFallback = "models/intent-classifier-ru";
constexpr const char* kModelFp32FileName = "model.onnx";
constexpr const char* kModelInt8FileName = "model_int8.onnx";
constexpr const char* kLabelsFileName = "labels.json";
constexpr const char* kTokenizerDirName = "tokenizer";

::GraphOptimizationLevel ToOrtGraphLevel(const GraphOptimization level)
{
    switch (level)
    {
    case GraphOptimization::Disable:
        return ORT_DISABLE_ALL;
    case GraphOptimization::Basic:
        return ORT_ENABLE_BASIC;
    case GraphOptimization::Extended:
        return ORT_ENABLE_EXTENDED;
    case GraphOptimization::All:
    default:
        return ORT_ENABLE_ALL;
    }
}

bool IsSameConfig(const ClassifierConfig& lhs, const ClassifierConfig& rhs)
{
    return lhs.thread_count == rhs.thread_count &&
           lhs.inter_op_thread_count == rhs.inter_op_thread_count &&
           lhs.max_length == rhs.max_length &&
           lhs.model_variant == rhs.model_variant &&
           lhs.execution_mode == rhs.execution_mode &&
           lhs.enable_cpu_mem_arena == rhs.enable_cpu_mem_arena &&
           lhs.enable_mem_pattern == rhs.enable_mem_pattern &&
           lhs.enable_spinning == rhs.enable_spinning &&
           lhs.graph_optimization_level == rhs.graph_optimization_level &&
           lhs.provider == rhs.provider;
}

double ComputeSoftmaxConfidence(const std::vector<float>& logits, const std::size_t winner)
{
    if (logits.empty() || winner >= logits.size())
    {
        return 0.0;
    }

    const float max_logit = *std::max_element(logits.begin(), logits.end());
    double denominator = 0.0;
    for (const float logit : logits)
    {
        denominator += std::exp(static_cast<double>(logit - max_logit));
    }
    if (denominator <= 0.0)
    {
        return 0.0;
    }
    const double numerator = std::exp(static_cast<double>(logits[winner] - max_logit));
    return numerator / denominator;
}

} // namespace

IntentClassifier::IntentClassifier()
    : ort_env_(ORT_LOGGING_LEVEL_WARNING, "voicecore_intent")
{
}

void IntentClassifier::SetConfig(const ClassifierConfig& config)
{
    if (IsSameConfig(config_, config))
    {
        return;
    }
    config_ = config;
    session_dirty_ = true;
}

const ClassifierConfig& IntentClassifier::GetConfig() const
{
    return config_;
}

bool IntentClassifier::Process(
    const std::string& text,
    ClassifierResult& out_result,
    std::string& out_error)
{
    out_result = {};
    out_error.clear();

    if (text.empty())
    {
        out_error = "Input text is empty.";
        return false;
    }

    if (!EnsureResources(out_error))
    {
        return false;
    }

    std::vector<std::int64_t> token_ids;
    if (!tokenizer_.Tokenize(text, token_ids, out_error))
    {
        return false;
    }
    if (token_ids.empty())
    {
        out_error = "Tokenizer returned no token IDs.";
        return false;
    }

    if (cls_token_id_ >= 0 &&
        (token_ids.empty() || token_ids.front() != cls_token_id_))
    {
        token_ids.insert(token_ids.begin(), cls_token_id_);
    }
    if (sep_token_id_ >= 0 &&
        (token_ids.empty() || token_ids.back() != sep_token_id_))
    {
        token_ids.push_back(sep_token_id_);
    }

    const std::size_t max_length = static_cast<std::size_t>(config_.max_length);
    if (max_length > 0U && token_ids.size() > max_length)
    {
        token_ids.resize(max_length);
        if (!token_ids.empty() && sep_token_id_ >= 0)
        {
            token_ids.back() = sep_token_id_;
        }
    }
    if (token_ids.empty())
    {
        out_error = "Token sequence is empty after truncation.";
        return false;
    }

    std::vector<std::int64_t> attention_mask(token_ids.size(), 1LL);
    const std::array<std::int64_t, 2U> input_shape = {
        1LL,
        static_cast<std::int64_t>(token_ids.size())};

    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    std::array<Ort::Value, 2U> inputs = {
        Ort::Value::CreateTensor<std::int64_t>(
            memory_info,
            token_ids.data(),
            token_ids.size(),
            input_shape.data(),
            input_shape.size()),
        Ort::Value::CreateTensor<std::int64_t>(
            memory_info,
            attention_mask.data(),
            attention_mask.size(),
            input_shape.data(),
            input_shape.size())};

    const std::array<const char*, 2U> input_names = {"input_ids", "attention_mask"};
    const std::array<const char*, 2U> output_names = {"intent_logits", "slot_logits"};

    std::vector<Ort::Value> outputs;
    try
    {
        outputs = session_->Run(
            Ort::RunOptions{nullptr},
            input_names.data(),
            inputs.data(),
            inputs.size(),
            output_names.data(),
            output_names.size());
    }
    catch (const Ort::Exception& exception)
    {
        out_error = "Intent classifier inference failed: " + std::string(exception.what());
        return false;
    }

    if (outputs.size() != output_names.size())
    {
        out_error = "Unexpected number of ONNX outputs.";
        return false;
    }
    if (!outputs[0].IsTensor() || !outputs[1].IsTensor())
    {
        out_error = "ONNX outputs are not tensors.";
        return false;
    }

    const Ort::TensorTypeAndShapeInfo intent_info = outputs[0].GetTensorTypeAndShapeInfo();
    const std::vector<std::int64_t> intent_shape = intent_info.GetShape();
    if (intent_shape.size() != 2U || intent_shape[0] != 1LL || intent_shape[1] <= 0LL)
    {
        out_error = "Unexpected intent_logits tensor shape.";
        return false;
    }

    const float* intent_logits = outputs[0].GetTensorData<float>();
    const std::size_t intent_count = static_cast<std::size_t>(intent_shape[1]);
    std::vector<float> intent_vector(intent_logits, intent_logits + intent_count);
    const auto best_intent_it = std::max_element(intent_vector.begin(), intent_vector.end());
    if (best_intent_it == intent_vector.end())
    {
        out_error = "intent_logits are empty.";
        return false;
    }
    const std::size_t intent_id = static_cast<std::size_t>(std::distance(intent_vector.begin(), best_intent_it));
    out_result.intent =
        intent_id < labels_.Intents().size() ? labels_.Intents()[intent_id] : std::string("unknown_intent");
    out_result.confidence = ComputeSoftmaxConfidence(intent_vector, intent_id);
    out_result.token_count = token_ids.size();
    out_result.model_variant = active_model_variant_;

    const Ort::TensorTypeAndShapeInfo slot_info = outputs[1].GetTensorTypeAndShapeInfo();
    const std::vector<std::int64_t> slot_shape = slot_info.GetShape();
    if (slot_shape.size() != 3U || slot_shape[0] != 1LL || slot_shape[1] <= 0LL || slot_shape[2] <= 0LL)
    {
        out_error = "Unexpected slot_logits tensor shape.";
        return false;
    }

    const float* slot_logits = outputs[1].GetTensorData<float>();
    const std::size_t sequence_count = static_cast<std::size_t>(slot_shape[1]);
    const std::size_t slot_label_count = static_cast<std::size_t>(slot_shape[2]);
    const std::size_t decode_count = std::min(sequence_count, token_ids.size());

    std::vector<std::size_t> slot_ids(decode_count, 0U);
    for (std::size_t token_index = 0U; token_index < decode_count; ++token_index)
    {
        const float* token_logits = slot_logits + (token_index * slot_label_count);
        std::size_t best_label = 0U;
        float best_value = token_logits[0];
        for (std::size_t label_index = 1U; label_index < slot_label_count; ++label_index)
        {
            if (token_logits[label_index] > best_value)
            {
                best_value = token_logits[label_index];
                best_label = label_index;
            }
        }
        slot_ids[token_index] = best_label;
    }

    const bool debug_slots = []()
    {
        const char* val = std::getenv("VOICE1C_DEBUG_SLOTS");
        return (val != nullptr && val[0] != '\0' && val[0] != '0');
    }();
    if (debug_slots)
    {
        std::size_t non_o_count = 0U;
        std::cerr
            << "[voicecore][intent] debug: token_count=" << token_ids.size()
            << ", decode_count=" << decode_count
            << ", slot_label_count_tensor=" << slot_label_count
            << ", slot_label_count_labels=" << labels_.SlotBioLabels().size()
            << '\n';
        voicecore::logging::Debug(
            "intent.debug_slots",
            std::string("token_count=") + std::to_string(token_ids.size()) +
                ", decode_count=" + std::to_string(decode_count) +
                ", slot_label_count_tensor=" + std::to_string(slot_label_count) +
                ", slot_label_count_labels=" + std::to_string(labels_.SlotBioLabels().size()));

        for (std::size_t index = 0U; index < decode_count; ++index)
        {
            const std::size_t predicted_slot_id = slot_ids[index];
            const std::string slot_label =
                predicted_slot_id < labels_.SlotBioLabels().size()
                    ? labels_.SlotBioLabels()[predicted_slot_id]
                    : std::string("<out-of-range>");
            if (slot_label != "O")
            {
                ++non_o_count;
            }

            std::string token_text;
            std::string token_error;
            std::vector<std::int64_t> single_token = {token_ids[index]};
            if (!tokenizer_.Detokenize(single_token, token_text, token_error))
            {
                token_text = "<detok-error>";
            }
            token_text = Trim(token_text);

            std::cerr
                << "[voicecore][intent] token[" << index << "] id=" << token_ids[index]
                << " slot_id=" << predicted_slot_id
                << " slot_label=" << slot_label
                << " detok=\"" << token_text << "\"\n";
            voicecore::logging::Debug(
                "intent.debug_slots",
                std::string("token[") + std::to_string(index) +
                    "] id=" + std::to_string(token_ids[index]) +
                    " slot_id=" + std::to_string(predicted_slot_id) +
                    " slot_label=" + slot_label +
                    " detok=\"" + voicecore::logging::TruncateForLog(token_text) + "\"");
        }

        std::cerr << "[voicecore][intent] debug: non_o_predictions=" << non_o_count << '\n';
        voicecore::logging::Debug(
            "intent.debug_slots",
            "non_o_predictions=" + std::to_string(non_o_count));
    }

    const std::unordered_set<std::int64_t> special_token_ids = {
        cls_token_id_,
        sep_token_id_,
        pad_token_id_};

    std::string active_slot_name;
    std::vector<std::int64_t> active_slot_tokens;

    const auto flush_slot = [&](std::string& io_error) -> bool
    {
        if (active_slot_name.empty() || active_slot_tokens.empty())
        {
            active_slot_name.clear();
            active_slot_tokens.clear();
            return true;
        }

        std::string value;
        if (!tokenizer_.Detokenize(active_slot_tokens, value, io_error))
        {
            return false;
        }

        value = Trim(value);
        if (!value.empty())
        {
            auto it = out_result.slots.find(active_slot_name);
            if (it == out_result.slots.end())
            {
                out_result.slots.emplace(active_slot_name, value);
            }
            else
            {
                if (!it->second.empty())
                {
                    it->second.push_back(' ');
                }
                it->second += value;
            }
        }

        active_slot_name.clear();
        active_slot_tokens.clear();
        return true;
    };

    for (std::size_t index = 0U; index < decode_count; ++index)
    {
        const std::int64_t token_id = token_ids[index];
        if (special_token_ids.find(token_id) != special_token_ids.end())
        {
            if (!flush_slot(out_error))
            {
                return false;
            }
            continue;
        }

        const std::size_t predicted_slot_id = slot_ids[index];
        const std::string slot_label =
            predicted_slot_id < labels_.SlotBioLabels().size()
                ? labels_.SlotBioLabels()[predicted_slot_id]
                : std::string("O");

        if (slot_label == "O")
        {
            if (!flush_slot(out_error))
            {
                return false;
            }
            continue;
        }

        const std::size_t separator = slot_label.find('-');
        if (separator == std::string::npos || separator == 0U || separator + 1U >= slot_label.size())
        {
            if (!flush_slot(out_error))
            {
                return false;
            }
            continue;
        }

        const char prefix = slot_label[0];
        const std::string slot_name = slot_label.substr(separator + 1U);
        if (prefix != 'B' && prefix != 'I')
        {
            if (!flush_slot(out_error))
            {
                return false;
            }
            continue;
        }

        if (prefix == 'B' || active_slot_name != slot_name)
        {
            if (!flush_slot(out_error))
            {
                return false;
            }
            active_slot_name = slot_name;
        }

        active_slot_tokens.push_back(token_id);
    }

    if (!flush_slot(out_error))
    {
        return false;
    }

    return true;
}

bool IntentClassifier::EnsureResources(std::string& out_error)
{
    const std::filesystem::path model_root = ResolveModelRoot();
    if (model_root.empty() || !std::filesystem::is_directory(model_root))
    {
        out_error =
            "Intent classifier model directory not found. "
            "Expected one of: assets/models/intent-classifier-ru or models/intent-classifier-ru";
        return false;
    }

    if (!labels_loaded_)
    {
        if (!labels_.LoadFromFile(model_root / kLabelsFileName, out_error))
        {
            return false;
        }
        labels_loaded_ = true;
    }

    if (!tokenizer_loaded_)
    {
        const std::filesystem::path tokenizer_dir = model_root / kTokenizerDirName;
        if (!tokenizer_.Load(tokenizer_dir, out_error))
        {
            return false;
        }
        tokenizer_loaded_ = true;
        special_token_ids_loaded_ = false;
    }

    if (!special_token_ids_loaded_ && !EnsureSpecialTokenIds())
    {
        return false;
    }

    if (!EnsureSession(out_error))
    {
        return false;
    }

    return true;
}

bool IntentClassifier::EnsureSession(std::string& out_error)
{
    if (!session_dirty_ && session_ != nullptr)
    {
        return true;
    }

    std::string normalized_provider = Trim(config_.provider);
    if (normalized_provider.empty())
    {
        normalized_provider = "cpu";
    }
    std::transform(
        normalized_provider.begin(),
        normalized_provider.end(),
        normalized_provider.begin(),
        [](const unsigned char symbol) { return static_cast<char>(std::tolower(symbol)); });
    if (normalized_provider != "cpu")
    {
        out_error = "Only CPU provider is currently supported for intent classifier.";
        return false;
    }

    ModelVariant active_variant = ModelVariant::Auto;
    std::filesystem::path model_path = ResolveModelPath(active_variant, out_error);
    if (model_path.empty())
    {
        return false;
    }

    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(static_cast<int>(config_.thread_count));
    options.SetInterOpNumThreads(static_cast<int>(config_.inter_op_thread_count));
    options.SetExecutionMode(
        config_.execution_mode == ExecutionMode::Parallel
            ? ::ExecutionMode::ORT_PARALLEL
            : ::ExecutionMode::ORT_SEQUENTIAL);
    options.SetGraphOptimizationLevel(ToOrtGraphLevel(config_.graph_optimization_level));
    if (config_.enable_cpu_mem_arena)
    {
        options.EnableCpuMemArena();
    }
    else
    {
        options.DisableCpuMemArena();
    }
    if (config_.enable_mem_pattern)
    {
        options.EnableMemPattern();
    }
    else
    {
        options.DisableMemPattern();
    }

    const char* spinning_value = config_.enable_spinning ? "1" : "0";
    options.AddConfigEntry("session.intra_op.allow_spinning", spinning_value);
    options.AddConfigEntry("session.inter_op.allow_spinning", spinning_value);

    try
    {
        session_ = std::make_unique<Ort::Session>(ort_env_, model_path.c_str(), options);
    }
    catch (const Ort::Exception& exception)
    {
        out_error = "Failed to initialize ONNX Runtime session: " + std::string(exception.what());
        return false;
    }

    active_model_variant_ = active_variant;
    session_dirty_ = false;
    return true;
}

bool IntentClassifier::EnsureSpecialTokenIds()
{
    cls_token_id_ = -1;
    sep_token_id_ = -1;
    pad_token_id_ = -1;

    std::string ignored_error;
    // Standard BERT tokens
    tokenizer_.ConvertTokenToId("[CLS]", cls_token_id_, ignored_error);
    tokenizer_.ConvertTokenToId("[SEP]", sep_token_id_, ignored_error);
    tokenizer_.ConvertTokenToId("[PAD]", pad_token_id_, ignored_error);

    // ModernBERT / GPT-style tokens (fallbacks)
    if (pad_token_id_ == -1) tokenizer_.ConvertTokenToId("<|padding|>", pad_token_id_, ignored_error);
    if (sep_token_id_ == -1) tokenizer_.ConvertTokenToId("<|endoftext|>", sep_token_id_, ignored_error);
    if (cls_token_id_ == -1) cls_token_id_ = pad_token_id_; // Use pad as cls if missing

    special_token_ids_loaded_ = true;
    return true;
}

std::filesystem::path IntentClassifier::ResolveModelRoot() const
{
    std::filesystem::path resolved = ResolveReadablePath(std::filesystem::path(kModelRootRelativePathPrimary));
    if (!resolved.empty())
    {
        return resolved;
    }

    resolved = ResolveReadablePath(std::filesystem::path(kModelRootRelativePathFallback));
    if (!resolved.empty())
    {
        return resolved;
    }

    return {};
}

std::filesystem::path IntentClassifier::ResolveReadablePath(const std::filesystem::path& path) const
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

std::filesystem::path IntentClassifier::ResolveModelPath(
    ModelVariant& out_variant,
    std::string& out_error) const
{
    out_variant = ModelVariant::Auto;
    out_error.clear();

    const std::filesystem::path model_root = ResolveModelRoot();
    if (model_root.empty() || !std::filesystem::is_directory(model_root))
    {
        out_error = "Intent classifier model directory is not available.";
        return {};
    }

    const std::filesystem::path int8_path = model_root / kModelInt8FileName;
    const std::filesystem::path fp32_path = model_root / kModelFp32FileName;

    switch (config_.model_variant)
    {
    case ModelVariant::Int8:
        if (std::filesystem::exists(int8_path))
        {
            out_variant = ModelVariant::Int8;
            return int8_path;
        }
        out_error = "INT8 classifier model file was requested but not found.";
        return {};
    case ModelVariant::Fp32:
        if (std::filesystem::exists(fp32_path))
        {
            out_variant = ModelVariant::Fp32;
            return fp32_path;
        }
        out_error = "FP32 classifier model file was requested but not found.";
        return {};
    case ModelVariant::Auto:
    default:
        if (std::filesystem::exists(int8_path))
        {
            out_variant = ModelVariant::Int8;
            return int8_path;
        }
        if (std::filesystem::exists(fp32_path))
        {
            out_variant = ModelVariant::Fp32;
            return fp32_path;
        }
        out_error = "No classifier ONNX model file was found.";
        return {};
    }
}

std::string IntentClassifier::Trim(const std::string& value)
{
    std::size_t begin = 0U;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])) != 0)
    {
        ++begin;
    }

    std::size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1U])) != 0)
    {
        --end;
    }

    return value.substr(begin, end - begin);
}

} // namespace voicecore::intent
