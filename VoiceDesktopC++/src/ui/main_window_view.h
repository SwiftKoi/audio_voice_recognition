#pragma once

#include "pipeline/pipeline_service.h"

#include <cstdint>
#include <array>
#include <string>

struct MainWindowState
{
    enum class Page
    {
        Home,
        VoiceRecognition,
        AudioRecognition,
        Pipeline
    };
    enum class PendingStartAction
    {
        None,
        Pipeline,
        RecognitionOnly,
        AudioRecognition
    };

    PipelineSnapshot snapshot;
    std::string language_error;
    Page page = Page::Home;
    PendingStartAction pending_start_action = PendingStartAction::None;
    bool startup_in_progress = false;
    bool model_switch_in_progress = false;
    std::string selected_model_id;
    std::string pending_model_switch_id;
    bool force_render = true;
    bool show_settings_window = false;
    std::uint32_t pause_hotkey_vk = 0x77U; // F8
    std::uint32_t send_to_1c_hotkey_vk = 0x78U; // F9
    double vad_start_threshold = 0.38;
    std::uint32_t vad_preroll_ms = 300U;
    std::uint32_t vad_silence_ms = 450U;
    bool reset_settings_requested = false;
    bool show_ai_settings = false;
    bool show_ai_save_confirmation = false;
    bool save_ai_defaults_requested = false;
    int ai_provider_index = -1;
    std::array<char, 256> ai_model{};
    std::array<char, 512> ai_api_key{};
    std::array<char, 4096> ai_prompt{};
    std::string ai_validation_error;
};

class MainWindowView
{
public:
    void Render(MainWindowState& state, PipelineService& service);
};
