#pragma once

#include "VoiceCore.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

struct AppConfig
{
    std::string capture_device_selector;
    std::string selected_model_id = "vosk-model-small-ru-0.22";
    VoiceAsrDecodingMethod selected_decoding_method = VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH;
    VoiceAsrEncoder selected_encoder = VOICE_ASR_ENCODER_AUTO;
    std::unordered_map<std::string, VoiceAsrEncoder> model_encoder_overrides;
    std::uint32_t capture_max_active_paths = 4U;
    std::uint32_t asr_thread_count = 2U;
    double vad_start_threshold = 0.38;
    std::uint32_t vad_preroll_ms = 300U;
    std::uint32_t vad_silence_ms = 450U;
    std::string asr_provider = "cpu";
    std::optional<bool> capture_lagged_decoding_override = false;
    std::uint32_t classifier_thread_count = 1U;
    std::uint32_t classifier_inter_op_thread_count = 1U;
    std::uint32_t classifier_max_length = 256U;
    VoiceIntentClassifierModelVariant classifier_model_variant = VOICE_INTENT_CLASSIFIER_MODEL_AUTO;
    VoiceIntentClassifierExecutionMode classifier_execution_mode = VOICE_INTENT_CLASSIFIER_EXECUTION_SEQUENTIAL;
    bool classifier_enable_cpu_mem_arena = true;
    bool classifier_enable_mem_pattern = true;
    bool classifier_enable_spinning = false;
    VoiceIntentClassifierGraphOptimizationLevel classifier_graph_optimization_level = VOICE_INTENT_CLASSIFIER_OPT_ALL;
    std::string classifier_provider = "cpu";
    std::string server_url = "mock://voicecore";
    std::string log_path = "VoiceCLI.log";
    std::string current_form = "VoiceDesktopC++";
    std::string current_user = "developer";
    std::string config_json = "{}";
    std::string ui_language_code = "ru";
    std::uint32_t pause_hotkey_vk = 0x77U; // F8
    std::uint32_t send_to_1c_hotkey_vk = 0x78U; // F9
    std::string ai_provider;
    std::string ai_model;
    std::string ai_api_key;
    std::string ai_prompt;
};

struct LoadConfigResult
{
    AppConfig config;
    std::filesystem::path config_path;
    std::string message;
};

LoadConfigResult LoadOrCreateConfigFile();
bool SaveConfigFile(const AppConfig& config, std::string& out_error);


