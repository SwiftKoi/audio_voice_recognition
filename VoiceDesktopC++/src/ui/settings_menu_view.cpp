#include "ui/settings_menu_view.h"

#include "imgui.h"

#include "localization/language_strings.h"
#include "ui/main_window_view.h"

#include <cstdint>
#include <string>

namespace
{
struct HotkeyOption
{
    std::uint32_t vk;
    const char* label;
};

const HotkeyOption kHotkeyOptions[] = {
    {0x74U, "F5"},
    {0x75U, "F6"},
    {0x76U, "F7"},
    {0x77U, "F8"},
    {0x78U, "F9"},
    {0x79U, "F10"},
    {0x7AU, "F11"},
    {0x7BU, "F12"}};

const char* FindHotkeyLabel(const std::uint32_t vk)
{
    for (const HotkeyOption& option : kHotkeyOptions)
    {
        if (option.vk == vk)
        {
            return option.label;
        }
    }
    return "F8";
}

void DrawWrappedText(const std::string& text)
{
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
}
} // namespace

void RenderSettingsMenuWindow(MainWindowState& state, PipelineService& service)
{
    if (!state.show_settings_window)
    {
        return;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float viewport_width = viewport->WorkSize.x;
    const float viewport_height = viewport->WorkSize.y;
    const ImVec2 min_size(320.0f, 240.0f);
    const ImVec2 max_size(
        viewport_width > 24.0f ? viewport_width - 24.0f : viewport_width,
        viewport_height > 24.0f ? viewport_height - 24.0f : viewport_height);

    ImGui::SetNextWindowSizeConstraints(min_size, max_size);
    ImGui::SetNextWindowSize(
        ImVec2(viewport_width * 0.42f, viewport_height * 0.55f),
        ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(
        ImVec2(
            viewport->WorkPos.x + viewport_width * 0.5f,
            viewport->WorkPos.y + viewport_height * 0.5f),
        ImGuiCond_Appearing,
        ImVec2(0.5f, 0.5f));

    const std::string ui_settings_window_title = Lang::Text(Lang::kUiSettingsWindowTitle);
    const std::string ui_language_label = Lang::Text(Lang::kUiLanguageLabel);
    const std::string ui_language_name_prefix = Lang::Text(Lang::kUiLanguageNamePrefix);
    const std::string ui_pause_hotkey_label = Lang::Text(Lang::kUiPauseHotkeyLabel);
    const std::string ui_pause_hotkey_hint = Lang::Text(Lang::kUiPauseHotkeyHint);
    const std::string ui_send_to_1c_hotkey_label = Lang::Text(Lang::kUiSendTo1CHotkeyLabel);
    const std::string ui_send_to_1c_hotkey_hint = Lang::Text(Lang::kUiSendTo1CHotkeyHint);
    const std::string ui_hotkeys_must_differ_hint = Lang::Text(Lang::kUiHotkeysMustDifferHint);
    const std::string ui_asr_model_label = Lang::Text(Lang::kUiAsrModelLabel);
    const std::string ui_asr_model_hint = Lang::Text(Lang::kUiAsrModelHint);
    const std::string ui_asr_model_default_suffix = Lang::Text(Lang::kUiAsrModelDefaultSuffix);
    const std::string ui_switching_asr_model = Lang::Text(Lang::kUiSwitchingAsrModel);
    const std::string ui_vad_section_label = Lang::Text(Lang::kUiVadSectionLabel);
    const std::string ui_vad_start_threshold_label = Lang::Text(Lang::kUiVadStartThresholdLabel);
    const std::string ui_vad_start_threshold_hint = Lang::Text(Lang::kUiVadStartThresholdHint);
    const std::string ui_vad_preroll_ms_label = Lang::Text(Lang::kUiVadPrerollMsLabel);
    const std::string ui_vad_preroll_ms_hint = Lang::Text(Lang::kUiVadPrerollMsHint);
    const std::string ui_vad_silence_ms_label = Lang::Text(Lang::kUiVadSilenceMsLabel);
    const std::string ui_vad_silence_ms_hint = Lang::Text(Lang::kUiVadSilenceMsHint);
    const std::string ui_reset_defaults_button = Lang::Text(Lang::kUiResetDefaultsButton);

    const std::string current_lang_code = Lang::CurrentLanguageCode();
    const std::string current_lang_display = Lang::Text((ui_language_name_prefix + current_lang_code).c_str());

    bool open = state.show_settings_window;
    if (ImGui::Begin(ui_settings_window_title.c_str(), &open))
    {
        DrawWrappedText(ui_language_label);
        ImGui::BeginDisabled(state.startup_in_progress);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##language_settings", current_lang_display.c_str()))
        {
            for (const std::string& lang_code : Lang::AvailableLanguageCodes())
            {
                const bool is_selected = lang_code == current_lang_code;
                const std::string lang_display = Lang::Text((ui_language_name_prefix + lang_code).c_str());
                if (ImGui::Selectable(lang_display.c_str(), is_selected))
                {
                    std::string switch_error;
                    if (!Lang::SetLanguage(lang_code, switch_error))
                    {
                        state.language_error = switch_error;
                    }
                    else
                    {
                        state.language_error.clear();
                        state.snapshot = service.Snapshot();
                    }
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        ImGui::Separator();

        DrawWrappedText(ui_asr_model_label);
        const std::vector<AvailableAsrModel>& models = service.AvailableCaptureModels();
        std::string selected_model_display = Lang::Text(Lang::kUiNotAvailable);
        for (const AvailableAsrModel& model : models)
        {
            if (model.model_id == state.selected_model_id)
            {
                selected_model_display = model.display_name;
                if (model.is_default)
                {
                    selected_model_display.append(ui_asr_model_default_suffix);
                }
                break;
            }
        }
        ImGui::BeginDisabled(state.startup_in_progress || models.empty());
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##asr_model", selected_model_display.c_str()))
        {
            for (const AvailableAsrModel& model : models)
            {
                const bool selected = model.model_id == state.selected_model_id;
                std::string display_name = model.display_name;
                if (model.is_default)
                {
                    display_name.append(ui_asr_model_default_suffix);
                }
                if (ImGui::Selectable(display_name.c_str(), selected))
                {
                    state.pending_model_switch_id = model.model_id;
                    state.force_render = true;
                }
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        DrawWrappedText(ui_asr_model_hint);
        if (state.model_switch_in_progress)
        {
            ImGui::TextUnformatted(ui_switching_asr_model.c_str());
        }

        ImGui::Separator();
        DrawWrappedText(ui_pause_hotkey_label);
        const char* selected_hotkey_label = FindHotkeyLabel(state.pause_hotkey_vk);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##pause_hotkey", selected_hotkey_label))
        {
            for (const HotkeyOption& option : kHotkeyOptions)
            {
                const bool selected = option.vk == state.pause_hotkey_vk;
                const bool disabled = option.vk == state.send_to_1c_hotkey_vk && !selected;
                ImGui::BeginDisabled(disabled);
                if (ImGui::Selectable(option.label, selected))
                {
                    state.pause_hotkey_vk = option.vk;
                    state.force_render = true;
                }
                ImGui::EndDisabled();
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        DrawWrappedText(ui_pause_hotkey_hint);
        ImGui::Separator();

        DrawWrappedText(ui_send_to_1c_hotkey_label);
        const char* selected_send_hotkey_label = FindHotkeyLabel(state.send_to_1c_hotkey_vk);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##send_to_1c_hotkey", selected_send_hotkey_label))
        {
            for (const HotkeyOption& option : kHotkeyOptions)
            {
                const bool selected = option.vk == state.send_to_1c_hotkey_vk;
                const bool disabled = option.vk == state.pause_hotkey_vk && !selected;
                ImGui::BeginDisabled(disabled);
                if (ImGui::Selectable(option.label, selected))
                {
                    state.send_to_1c_hotkey_vk = option.vk;
                    state.force_render = true;
                }
                ImGui::EndDisabled();
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        DrawWrappedText(ui_send_to_1c_hotkey_hint);
        if (state.pause_hotkey_vk == state.send_to_1c_hotkey_vk)
        {
            ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.38f, 1.00f), "%s", ui_hotkeys_must_differ_hint.c_str());
        }

        ImGui::Separator();
        DrawWrappedText(ui_vad_section_label);

        DrawWrappedText(ui_vad_start_threshold_label);
        float vad_threshold = static_cast<float>(state.vad_start_threshold);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##vad_start_threshold", &vad_threshold, 0.05f, 1.0f, "%.3f"))
        {
            state.vad_start_threshold = static_cast<double>(vad_threshold);
            state.force_render = true;
        }
        DrawWrappedText(ui_vad_start_threshold_hint);

        DrawWrappedText(ui_vad_preroll_ms_label);
        int vad_preroll_ms = static_cast<int>(state.vad_preroll_ms);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputInt("##vad_preroll_ms", &vad_preroll_ms))
        {
            if (vad_preroll_ms < 0)
            {
                vad_preroll_ms = 0;
            }
            state.vad_preroll_ms = static_cast<std::uint32_t>(vad_preroll_ms);
            state.force_render = true;
        }
        DrawWrappedText(ui_vad_preroll_ms_hint);

        DrawWrappedText(ui_vad_silence_ms_label);
        int vad_silence_ms = static_cast<int>(state.vad_silence_ms);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputInt("##vad_silence_ms", &vad_silence_ms))
        {
            if (vad_silence_ms < 0)
            {
                vad_silence_ms = 0;
            }
            state.vad_silence_ms = static_cast<std::uint32_t>(vad_silence_ms);
            state.force_render = true;
        }
        DrawWrappedText(ui_vad_silence_ms_hint);

        ImGui::Spacing();
        if (ImGui::Button(ui_reset_defaults_button.c_str(), ImVec2(-1.0f, 0.0f)))
        {
            state.reset_settings_requested = true;
            state.force_render = true;
        }
    }
    ImGui::End();
    state.show_settings_window = open;
}
