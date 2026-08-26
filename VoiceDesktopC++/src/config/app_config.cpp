#include "config/app_config.h"
#include "localization/language_strings.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace
{
std::filesystem::path ResolveConfigPath()
{
    std::error_code ec;
    const std::filesystem::path exe_symlink = "/proc/self/exe";
    if (std::filesystem::exists(exe_symlink, ec))
    {
        const std::filesystem::path exe_path = std::filesystem::read_symlink(exe_symlink, ec);
        if (!ec && !exe_path.empty())
        {
            return exe_path.parent_path() / Lang::Text(Lang::kConfigFileName);
        }
    }
    return std::filesystem::current_path() / Lang::Text(Lang::kConfigFileName);
}

std::string Trim(const std::string& value)
{
    const auto begin = std::find_if_not(
        value.begin(),
        value.end(),
        [](const unsigned char ch) { return std::isspace(ch) != 0; });
    if (begin == value.end())
    {
        return {};
    }
    const auto end = std::find_if_not(
        value.rbegin(),
        value.rend(),
        [](const unsigned char ch) { return std::isspace(ch) != 0; })
                         .base();
    return std::string(begin, end);
}

std::string ToLower(std::string value)
{
    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](const unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool ParseBool(const std::string& raw, bool& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "1" || value == "true" || value == "on" || value == "yes")
    {
        out_value = true;
        return true;
    }
    if (value == "0" || value == "false" || value == "off" || value == "no")
    {
        out_value = false;
        return true;
    }
    return false;
}

bool ParseU32(const std::string& raw, std::uint32_t& out_value)
{
    try
    {
        std::size_t consumed = 0U;
        const std::string trimmed = Trim(raw);
        const unsigned long parsed = std::stoul(trimmed, &consumed, 10);
        if (consumed != trimmed.size() || parsed > static_cast<unsigned long>(UINT32_MAX))
        {
            return false;
        }
        out_value = static_cast<std::uint32_t>(parsed);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool ParseF64(const std::string& raw, double& out_value)
{
    try
    {
        std::size_t consumed = 0U;
        const std::string trimmed = Trim(raw);
        out_value = std::stod(trimmed, &consumed);
        if (consumed != trimmed.size())
        {
            return false;
        }
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool ParseEncoder(const std::string& raw, VoiceAsrEncoder& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "auto")
    {
        out_value = VOICE_ASR_ENCODER_AUTO;
        return true;
    }
    if (value == "int8")
    {
        out_value = VOICE_ASR_ENCODER_INT8;
        return true;
    }
    if (value == "fp32")
    {
        out_value = VOICE_ASR_ENCODER_FP32;
        return true;
    }
    return false;
}

const char* EncoderLabel(const VoiceAsrEncoder value)
{
    switch (value)
    {
    case VOICE_ASR_ENCODER_AUTO:
        return "auto";
    case VOICE_ASR_ENCODER_INT8:
        return "int8";
    case VOICE_ASR_ENCODER_FP32:
        return "fp32";
    default:
        return "auto";
    }
}

bool ParseDecoding(const std::string& raw, VoiceAsrDecodingMethod& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "greedy" || value == "greedy_search")
    {
        out_value = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
        return true;
    }
    if (value == "beam" || value == "modified_beam_search")
    {
        out_value = VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH;
        return true;
    }
    return false;
}

const char* DecodingLabel(const VoiceAsrDecodingMethod value)
{
    return value == VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH ? "greedy" : "beam";
}

bool ParseClassifierVariant(const std::string& raw, VoiceIntentClassifierModelVariant& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "auto")
    {
        out_value = VOICE_INTENT_CLASSIFIER_MODEL_AUTO;
        return true;
    }
    if (value == "int8")
    {
        out_value = VOICE_INTENT_CLASSIFIER_MODEL_INT8;
        return true;
    }
    if (value == "fp32")
    {
        out_value = VOICE_INTENT_CLASSIFIER_MODEL_FP32;
        return true;
    }
    return false;
}

const char* ClassifierVariantLabel(const VoiceIntentClassifierModelVariant value)
{
    switch (value)
    {
    case VOICE_INTENT_CLASSIFIER_MODEL_INT8:
        return "int8";
    case VOICE_INTENT_CLASSIFIER_MODEL_FP32:
        return "fp32";
    default:
        return "auto";
    }
}

bool ParseClassifierExecution(const std::string& raw, VoiceIntentClassifierExecutionMode& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "sequential")
    {
        out_value = VOICE_INTENT_CLASSIFIER_EXECUTION_SEQUENTIAL;
        return true;
    }
    if (value == "parallel")
    {
        out_value = VOICE_INTENT_CLASSIFIER_EXECUTION_PARALLEL;
        return true;
    }
    return false;
}

const char* ClassifierExecutionLabel(const VoiceIntentClassifierExecutionMode value)
{
    return value == VOICE_INTENT_CLASSIFIER_EXECUTION_PARALLEL ? "parallel" : "sequential";
}

bool ParseClassifierOpt(const std::string& raw, VoiceIntentClassifierGraphOptimizationLevel& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "disable")
    {
        out_value = VOICE_INTENT_CLASSIFIER_OPT_DISABLE;
        return true;
    }
    if (value == "basic")
    {
        out_value = VOICE_INTENT_CLASSIFIER_OPT_BASIC;
        return true;
    }
    if (value == "extended")
    {
        out_value = VOICE_INTENT_CLASSIFIER_OPT_EXTENDED;
        return true;
    }
    if (value == "all")
    {
        out_value = VOICE_INTENT_CLASSIFIER_OPT_ALL;
        return true;
    }
    return false;
}

const char* ClassifierOptLabel(const VoiceIntentClassifierGraphOptimizationLevel value)
{
    switch (value)
    {
    case VOICE_INTENT_CLASSIFIER_OPT_DISABLE:
        return "disable";
    case VOICE_INTENT_CLASSIFIER_OPT_BASIC:
        return "basic";
    case VOICE_INTENT_CLASSIFIER_OPT_EXTENDED:
        return "extended";
    default:
        return "all";
    }
}

bool ParseCaptureLag(const std::string& raw, std::optional<bool>& out_value)
{
    const std::string value = ToLower(Trim(raw));
    if (value == "default")
    {
        out_value.reset();
        return true;
    }
    if (value == "on")
    {
        out_value = true;
        return true;
    }
    if (value == "off")
    {
        out_value = false;
        return true;
    }
    return false;
}

const char* CaptureLagLabel(const std::optional<bool>& value)
{
    if (!value.has_value())
    {
        return "default";
    }
    return *value ? "on" : "off";
}

std::string EscapeConfigValue(const std::string& value)
{
    std::string escaped;
    for (const char ch : value)
    {
        if (ch == '\\') escaped.append("\\\\");
        else if (ch == '\n') escaped.append("\\n");
        else if (ch == '\r') escaped.append("\\r");
        else escaped.push_back(ch);
    }
    return escaped;
}

std::string UnescapeConfigValue(const std::string& value)
{
    std::string unescaped;
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (value[index] == '\\' && index + 1U < value.size())
        {
            const char next = value[++index];
            if (next == 'n') unescaped.push_back('\n');
            else if (next == 'r') unescaped.push_back('\r');
            else unescaped.push_back(next);
        }
        else
        {
            unescaped.push_back(value[index]);
        }
    }
    return unescaped;
}

std::string SerializeConfig(const AppConfig& config)
{
    std::ostringstream out;
    out << "# VoiceCLI configuration\n";
    out << "version=1\n";
    out << "asr.capture_device_selector=" << config.capture_device_selector << '\n';
    out << "asr.selected_model_id=" << config.selected_model_id << '\n';
    out << "asr.selected_decoding_method=" << DecodingLabel(config.selected_decoding_method) << '\n';
    out << "asr.selected_encoder=" << EncoderLabel(config.selected_encoder) << '\n';
    out << "asr.capture_max_active_paths=" << config.capture_max_active_paths << '\n';
    out << "asr.asr_thread_count=" << config.asr_thread_count << '\n';
    out << std::fixed << std::setprecision(6);
    out << "asr.vad_start_threshold=" << config.vad_start_threshold << '\n';
    out << std::defaultfloat;
    out << "asr.vad_preroll_ms=" << config.vad_preroll_ms << '\n';
    out << "asr.vad_silence_ms=" << config.vad_silence_ms << '\n';
    out << "asr.asr_provider=" << config.asr_provider << '\n';
    out << "asr.capture_lagged_decoding_override=" << CaptureLagLabel(config.capture_lagged_decoding_override) << '\n';

    std::vector<std::pair<std::string, VoiceAsrEncoder>> overrides(
        config.model_encoder_overrides.begin(),
        config.model_encoder_overrides.end());
    std::sort(
        overrides.begin(),
        overrides.end(),
        [](const auto& left, const auto& right) { return left.first < right.first; });
    for (const auto& [model_id, encoder] : overrides)
    {
        out << "asr.model_encoder_override." << model_id << '=' << EncoderLabel(encoder) << '\n';
    }

    out << "classifier.thread_count=" << config.classifier_thread_count << '\n';
    out << "classifier.inter_op_thread_count=" << config.classifier_inter_op_thread_count << '\n';
    out << "classifier.max_length=" << config.classifier_max_length << '\n';
    out << "classifier.model_variant=" << ClassifierVariantLabel(config.classifier_model_variant) << '\n';
    out << "classifier.execution_mode=" << ClassifierExecutionLabel(config.classifier_execution_mode) << '\n';
    out << "classifier.enable_cpu_mem_arena=" << (config.classifier_enable_cpu_mem_arena ? "true" : "false") << '\n';
    out << "classifier.enable_mem_pattern=" << (config.classifier_enable_mem_pattern ? "true" : "false") << '\n';
    out << "classifier.enable_spinning=" << (config.classifier_enable_spinning ? "true" : "false") << '\n';
    out << "classifier.graph_optimization_level=" << ClassifierOptLabel(config.classifier_graph_optimization_level) << '\n';
    out << "classifier.provider=" << config.classifier_provider << '\n';
    out << "ui.language_code=" << config.ui_language_code << '\n';
    out << "ui.pause_hotkey_vk=" << config.pause_hotkey_vk << '\n';
    out << "ui.send_to_1c_hotkey_vk=" << config.send_to_1c_hotkey_vk << '\n';
    out << "ai.provider=" << config.ai_provider << '\n';
    out << "ai.model=" << config.ai_model << '\n';
    out << "ai.api_key=" << config.ai_api_key << '\n';
    out << "ai.prompt=" << EscapeConfigValue(config.ai_prompt) << '\n';
    return out.str();
}

bool ParseLine(const std::string& line, std::string& out_key, std::string& out_value)
{
    const std::size_t separator = line.find('=');
    if (separator == std::string::npos)
    {
        return false;
    }
    out_key = Trim(line.substr(0U, separator));
    out_value = Trim(line.substr(separator + 1U));
    return !out_key.empty();
}

} // namespace

LoadConfigResult LoadOrCreateConfigFile()
{
    LoadConfigResult result{};
    result.config = AppConfig{};
    result.config_path = ResolveConfigPath();

    if (!std::filesystem::exists(result.config_path))
    {
        std::ofstream output(result.config_path, std::ios::binary | std::ios::trunc);
        output << SerializeConfig(result.config);
        output.close();
        result.message = Lang::Text(Lang::kConfigCreatedPrefix) + result.config_path.string();
        return result;
    }

    std::ifstream input(result.config_path, std::ios::binary);
    std::string line;
    while (std::getline(input, line))
    {
        const std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
        {
            continue;
        }

        std::string key;
        std::string value;
        if (!ParseLine(trimmed, key, value) || key == "version")
        {
            continue;
        }

        if (key == "asr.capture_device_selector")
        {
            result.config.capture_device_selector = value;
        }
        else if (key == "asr.selected_model_id")
        {
            result.config.selected_model_id = value;
        }
        else if (key == "asr.selected_decoding_method")
        {
            VoiceAsrDecodingMethod parsed{};
            if (ParseDecoding(value, parsed))
            {
                result.config.selected_decoding_method = parsed;
            }
        }
        else if (key == "asr.selected_encoder")
        {
            VoiceAsrEncoder parsed{};
            if (ParseEncoder(value, parsed))
            {
                result.config.selected_encoder = parsed;
            }
        }
        else if (key == "asr.capture_max_active_paths")
        {
            ParseU32(value, result.config.capture_max_active_paths);
        }
        else if (key == "asr.asr_thread_count")
        {
            ParseU32(value, result.config.asr_thread_count);
        }
        else if (key == "asr.vad_start_threshold")
        {
            ParseF64(value, result.config.vad_start_threshold);
        }
        else if (key == "asr.vad_preroll_ms")
        {
            ParseU32(value, result.config.vad_preroll_ms);
        }
        else if (key == "asr.vad_silence_ms")
        {
            ParseU32(value, result.config.vad_silence_ms);
        }
        else if (key == "asr.asr_provider")
        {
            result.config.asr_provider = value;
        }
        else if (key == "asr.capture_lagged_decoding_override")
        {
            ParseCaptureLag(value, result.config.capture_lagged_decoding_override);
        }
        else if (key.rfind("asr.model_encoder_override.", 0U) == 0U)
        {
            const std::string model_id = key.substr(std::string("asr.model_encoder_override.").size());
            if (!model_id.empty())
            {
                VoiceAsrEncoder parsed{};
                if (ParseEncoder(value, parsed))
                {
                    result.config.model_encoder_overrides[model_id] = parsed;
                }
            }
        }
        else if (key == "classifier.thread_count")
        {
            ParseU32(value, result.config.classifier_thread_count);
        }
        else if (key == "classifier.inter_op_thread_count")
        {
            ParseU32(value, result.config.classifier_inter_op_thread_count);
        }
        else if (key == "classifier.max_length")
        {
            ParseU32(value, result.config.classifier_max_length);
        }
        else if (key == "classifier.model_variant")
        {
            VoiceIntentClassifierModelVariant parsed{};
            if (ParseClassifierVariant(value, parsed))
            {
                result.config.classifier_model_variant = parsed;
            }
        }
        else if (key == "classifier.execution_mode")
        {
            VoiceIntentClassifierExecutionMode parsed{};
            if (ParseClassifierExecution(value, parsed))
            {
                result.config.classifier_execution_mode = parsed;
            }
        }
        else if (key == "classifier.enable_cpu_mem_arena")
        {
            ParseBool(value, result.config.classifier_enable_cpu_mem_arena);
        }
        else if (key == "classifier.enable_mem_pattern")
        {
            ParseBool(value, result.config.classifier_enable_mem_pattern);
        }
        else if (key == "classifier.enable_spinning")
        {
            ParseBool(value, result.config.classifier_enable_spinning);
        }
        else if (key == "classifier.graph_optimization_level")
        {
            VoiceIntentClassifierGraphOptimizationLevel parsed{};
            if (ParseClassifierOpt(value, parsed))
            {
                result.config.classifier_graph_optimization_level = parsed;
            }
        }
        else if (key == "classifier.provider")
        {
            result.config.classifier_provider = value;
        }
        else if (key == "ui.language_code")
        {
            result.config.ui_language_code = value;
        }
        else if (key == "ui.pause_hotkey_vk")
        {
            ParseU32(value, result.config.pause_hotkey_vk);
        }
        else if (key == "ui.send_to_1c_hotkey_vk")
        {
            ParseU32(value, result.config.send_to_1c_hotkey_vk);
        }
        else if (key == "ai.provider")
        {
            result.config.ai_provider = value;
        }
        else if (key == "ai.model")
        {
            result.config.ai_model = value;
        }
        else if (key == "ai.api_key")
        {
            result.config.ai_api_key = value;
        }
        else if (key == "ai.prompt")
        {
            result.config.ai_prompt = UnescapeConfigValue(value);
        }
    }

    result.message = Lang::Text(Lang::kConfigLoadedPrefix) + result.config_path.string();
    return result;
}

bool SaveConfigFile(const AppConfig& config, std::string& out_error)
{
    const std::filesystem::path config_path = ResolveConfigPath();
    std::ofstream output(config_path, std::ios::binary | std::ios::trunc);
    if (!output.is_open())
    {
        out_error = "failed to open config for writing: " + config_path.string();
        return false;
    }
    output << SerializeConfig(config);
    output.close();
    if (!output.good())
    {
        out_error = "failed to write config file: " + config_path.string();
        return false;
    }
    out_error.clear();
    return true;
}

