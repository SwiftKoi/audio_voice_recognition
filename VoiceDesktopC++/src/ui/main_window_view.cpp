#include "ui/main_window_view.h"

#include "imgui.h"

#include "localization/language_strings.h"
#include "ui/settings_menu_view.h"

#include <cfloat>
#include <string>
#include <vector>

namespace
{
void DrawReadonlyMultiline(const char* id, const std::string& text, const ImVec2& size)
{
    if (ImGui::BeginChild(id, size, true))
    {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();
}
}

void MainWindowView::Render(MainWindowState& state, PipelineService& service)
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(viewport->WorkSize, ImGuiCond_Always);
    const std::string imgui_window_title = Lang::Text(Lang::kImGuiWindowTitle);
    ImGui::Begin(
        imgui_window_title.c_str(),
        nullptr,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);

    const std::string ui_subtitle = Lang::Text(Lang::kUiSubtitle);
    const std::string ui_start = Lang::Text(Lang::kUiStartPipelineButton);
    const std::string ui_start_recognition_only = Lang::Text(Lang::kUiStartRecognitionOnlyButton);
    const std::string ui_start_audio_recognition = Lang::Text(Lang::kUiStartAudioRecognitionButton);
    const std::string ui_home_title = Lang::Text(Lang::kUiHomeTitle);
    const std::string ui_back = Lang::Text(Lang::kUiBackButton);
    const std::string ui_send_to_1c = Lang::Text(Lang::kUiSendTo1CButton);
    const std::string ui_confirm = Lang::Text(Lang::kUiConfirmButton);
    const std::string ui_discard = Lang::Text(Lang::kUiDiscardButton);
    const std::string ui_stop = Lang::Text(Lang::kUiStopButton);
    const std::string ui_pause = Lang::Text(Lang::kUiPauseButton);
    const std::string ui_resume = Lang::Text(Lang::kUiResumeButton);
    const std::string ui_settings = Lang::Text(Lang::kUiSettingsButton);
    const std::string ui_status_label = Lang::Text(Lang::kUiStatusLabel);
    const std::string ui_collected_label = Lang::Text(Lang::kUiCollectedTextLabel);
    const std::string ui_classifier_label = Lang::Text(Lang::kUiClassifierResultLabel);
    const std::string ui_last_error_label = Lang::Text(Lang::kUiLastErrorLabel);
    const std::string ui_language_error_fmt = Lang::Text(Lang::kUiLanguageLoadErrorLabel);
    const std::string ui_loading_please_wait = Lang::Text(Lang::kUiLoadingPleaseWait);
    const std::string status_display = Lang::Text(("status." + state.snapshot.status).c_str());

    const float available_width = ImGui::GetContentRegionAvail().x;
    float header_button_width = ImGui::CalcTextSize(ui_settings.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    if (header_button_width < 120.0f)
    {
        header_button_width = 120.0f;
    }
    const float max_header_button_width = available_width * 0.4f;
    if (header_button_width > max_header_button_width)
    {
        header_button_width = max_header_button_width;
    }

    if (ImGui::BeginTable("##header_row", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
    {
        ImGui::TableSetupColumn("subtitle", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("settings", ImGuiTableColumnFlags_WidthFixed, header_button_width);
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", ui_subtitle.c_str());
        ImGui::TableNextColumn();
        if (ImGui::Button(ui_settings.c_str(), ImVec2(-FLT_MIN, 0.0f)))
        {
            state.show_settings_window = true;
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", ui_settings.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::Separator();

    if (!state.language_error.empty())
    {
        ImGui::TextWrapped(ui_language_error_fmt.c_str(), state.language_error.c_str());
    }

    ImGui::Spacing();
    if (state.page == MainWindowState::Page::Home)
    {
        ImGui::TextUnformatted(ui_home_title.c_str());
        ImGui::Spacing();

        struct HomeCard
        {
            std::string label;
            MainWindowState::Page page;
            MainWindowState::PendingStartAction action;
        };
        const std::vector<HomeCard> cards{
            {ui_start_recognition_only + "##voice_card",
             MainWindowState::Page::VoiceRecognition,
             MainWindowState::PendingStartAction::RecognitionOnly},
            {ui_start_audio_recognition + "##audio_card",
             MainWindowState::Page::AudioRecognition,
             MainWindowState::PendingStartAction::AudioRecognition},
            {ui_start + "##pipeline_card",
             MainWindowState::Page::Pipeline,
             MainWindowState::PendingStartAction::Pipeline}};

        const float card_spacing = ImGui::GetStyle().ItemSpacing.x;
        const float card_area_width = ImGui::GetContentRegionAvail().x;
        int card_columns = static_cast<int>((card_area_width + card_spacing) / (260.0f + card_spacing));
        if (card_columns < 1)
        {
            card_columns = 1;
        }
        if (card_columns > static_cast<int>(cards.size()))
        {
            card_columns = static_cast<int>(cards.size());
        }

        if (ImGui::BeginTable(
                "##home_cards",
                card_columns,
                ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
        {
            for (const HomeCard& card : cards)
            {
                ImGui::TableNextColumn();
                if (ImGui::Button(card.label.c_str(), ImVec2(-FLT_MIN, 120.0f)))
                {
                    state.page = card.page;
                    state.pending_start_action = card.action;
                    state.force_render = true;
                }
            }
            ImGui::EndTable();
        }

        RenderSettingsMenuWindow(state, service);
        ImGui::End();
        return;
    }

    const char* page_title_key =
        state.page == MainWindowState::Page::Pipeline ? Lang::kUiPipelinePageTitle :
        state.page == MainWindowState::Page::AudioRecognition ? Lang::kUiAudioRecognitionPageTitle :
                                                               Lang::kUiVoiceRecognitionPageTitle;
    if (ImGui::BeginTable("##page_navigation", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
    {
        ImGui::TableSetupColumn("back", ImGuiTableColumnFlags_WidthFixed, 120.0f);
        ImGui::TableSetupColumn("page_title", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableNextColumn();
        ImGui::BeginDisabled(state.startup_in_progress);
        if (ImGui::Button(ui_back.c_str(), ImVec2(-FLT_MIN, 0.0f)))
        {
            state.snapshot = service.Stop();
            state.pending_start_action = MainWindowState::PendingStartAction::None;
            state.page = MainWindowState::Page::Home;
            state.force_render = true;
        }
        ImGui::EndDisabled();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(Lang::Text(page_title_key).c_str());
        ImGui::EndTable();
    }
    ImGui::Spacing();

    struct ActionButton
    {
        const char* label;
        enum class Command
        {
            None,
            SendTo1C,
            Confirm,
            Discard,
            Stop,
            Start,
            TogglePause,
            StartAi
        };

        bool disabled;
        Command command;
    };
    const bool is_capture_paused = state.snapshot.status == Lang::kStatusPaused;
    const bool is_capture_stopped = state.snapshot.status == Lang::kStatusStopped;
    const char* restart_label =
        state.page == MainWindowState::Page::Pipeline ? ui_start.c_str() :
        state.page == MainWindowState::Page::AudioRecognition ? ui_start_audio_recognition.c_str() :
                                                               ui_start_recognition_only.c_str();
    std::vector<ActionButton> action_buttons;
    if (state.page == MainWindowState::Page::Pipeline)
    {
        action_buttons.push_back(
            {is_capture_paused ? ui_resume.c_str() : ui_pause.c_str(),
             false,
             ActionButton::Command::TogglePause});
        action_buttons.push_back(
            {ui_send_to_1c.c_str(),
             false,
             ActionButton::Command::SendTo1C});
        action_buttons.push_back(
            {ui_confirm.c_str(),
             false,
             ActionButton::Command::Confirm});
        action_buttons.push_back(
            {ui_discard.c_str(),
             false,
             ActionButton::Command::Discard});
        action_buttons.push_back(
            {is_capture_stopped ? restart_label : ui_stop.c_str(),
             false,
             is_capture_stopped ? ActionButton::Command::Start : ActionButton::Command::Stop});
    }
    else
    {
        action_buttons.push_back(
            {is_capture_paused ? ui_resume.c_str() : ui_pause.c_str(),
             false,
             ActionButton::Command::TogglePause});
        action_buttons.push_back(
            {ui_send_to_1c.c_str(),
             false,
             ActionButton::Command::SendTo1C});
        action_buttons.push_back(
            {ui_discard.c_str(),
             false,
             ActionButton::Command::Discard});
        action_buttons.push_back(
            {is_capture_stopped ? restart_label : ui_stop.c_str(),
             false,
             is_capture_stopped ? ActionButton::Command::Start : ActionButton::Command::Stop});
        if (state.page == MainWindowState::Page::AudioRecognition)
        {
            action_buttons.push_back({"AI", false, ActionButton::Command::StartAi});
        }
    }

    const ImGuiStyle& style = ImGui::GetStyle();
    const float button_spacing = style.ItemSpacing.x;
    const float available_button_row_width = ImGui::GetContentRegionAvail().x;
    float widest_label_width = 0.0f;
    for (const ActionButton& action_button : action_buttons)
    {
        const float label_width = ImGui::CalcTextSize(action_button.label).x;
        if (label_width > widest_label_width)
        {
            widest_label_width = label_width;
        }
    }
    const float min_button_width = widest_label_width + style.FramePadding.x * 2.0f;
    int button_columns = static_cast<int>((available_button_row_width + button_spacing) / (min_button_width + button_spacing));
    if (button_columns < 1)
    {
        button_columns = 1;
    }
    if (ImGui::BeginTable(
            "##action_buttons",
            button_columns,
            ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
    {
        for (const ActionButton& action_button : action_buttons)
        {
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(action_button.disabled || state.startup_in_progress);
            if (ImGui::Button(action_button.label, ImVec2(-FLT_MIN, 0.0f)))
            {
                switch (action_button.command)
                {
                case ActionButton::Command::Confirm:
                    state.snapshot = service.Confirm();
                    state.force_render = true;
                    break;
                case ActionButton::Command::SendTo1C:
                    state.snapshot = service.SendTo1C();
                    state.force_render = true;
                    break;
                case ActionButton::Command::Discard:
                    state.snapshot = service.Discard();
                    state.force_render = true;
                    break;
                case ActionButton::Command::Stop:
                    state.snapshot = service.Stop();
                    state.force_render = true;
                    break;
                case ActionButton::Command::Start:
                    state.pending_start_action =
                        state.page == MainWindowState::Page::Pipeline ? MainWindowState::PendingStartAction::Pipeline :
                        state.page == MainWindowState::Page::AudioRecognition ? MainWindowState::PendingStartAction::AudioRecognition :
                                                                              MainWindowState::PendingStartAction::RecognitionOnly;
                    state.force_render = true;
                    break;
                case ActionButton::Command::TogglePause:
                    state.snapshot = service.TogglePause();
                    state.force_render = true;
                    break;
                case ActionButton::Command::StartAi:
                    state.show_ai_settings = true;
                    ImGui::OpenPopup("AI settings");
                    break;
                case ActionButton::Command::None:
                    break;
                }
            }
            ImGui::EndDisabled();
        }
        ImGui::EndTable();
    }
    if (state.startup_in_progress)
    {
        ImGui::Spacing();
        ImGui::TextUnformatted(ui_loading_please_wait.c_str());
    }

    ImGui::Spacing();
    const bool is_listening_status =
        state.snapshot.status == Lang::kStatusListening || state.snapshot.status == Lang::kStatusListeningAsrOnly ||
        state.snapshot.status == Lang::kStatusListeningSystemAudio || state.snapshot.status == Lang::kStatusPaused;
    const ImVec4 status_color =
        is_listening_status ? ImVec4(0.45f, 0.90f, 0.56f, 1.00f) :
        state.snapshot.status == Lang::kStatusError ? ImVec4(0.95f, 0.38f, 0.38f, 1.00f) :
                                                    ImVec4(0.82f, 0.84f, 0.86f, 1.00f);
    ImGui::TextColored(status_color, ui_status_label.c_str(), status_display.c_str());

    std::string collected = state.snapshot.live_preview_text;
    std::string error_text = state.snapshot.last_error.value_or("");
    if (error_text.empty())
    {
        error_text = state.snapshot.ai_error;
    }

    ImGui::Spacing();
    ImGui::TextUnformatted(ui_collected_label.c_str());
    DrawReadonlyMultiline("##collected", collected, ImVec2(-1, 150));

    if (state.page == MainWindowState::Page::Pipeline)
    {
        ImGui::Spacing();
        ImGui::TextUnformatted(ui_classifier_label.c_str());
        if (state.snapshot.classifier_result.has_value())
        {
            const PipelineSnapshot::ClassifierResultView& classifier = *state.snapshot.classifier_result;
        const std::string ui_not_available = Lang::Text(Lang::kUiNotAvailable);
        const std::string ui_intent_label = Lang::Text(Lang::kUiIntentLabel);
        const std::string ui_action_label = Lang::Text(Lang::kUiActionLabel);
        const std::string ui_confidence_label = Lang::Text(Lang::kUiConfidenceLabel);
        const std::string ui_token_count_label = Lang::Text(Lang::kUiTokenCountLabel);
        const std::string ui_model_variant_label = Lang::Text(Lang::kUiModelVariantLabel);
        const std::string ui_classifier_seconds_label = Lang::Text(Lang::kUiClassifierSecondsLabel);
        const std::string ui_processing_seconds_label = Lang::Text(Lang::kUiProcessingSecondsLabel);
        const std::string ui_json_parse_failed_fmt = Lang::Text(Lang::kUiJsonParseFailedFormat);
        const std::string ui_slots_label = Lang::Text(Lang::kUiSlotsLabel);
        const std::string ui_none = Lang::Text(Lang::kUiNone);
        const std::string confidence_text =
            classifier.confidence.has_value() ? std::to_string(*classifier.confidence) : ui_not_available;
        const std::string token_count_text =
            classifier.token_count.has_value() ? std::to_string(*classifier.token_count) : ui_not_available;
        const std::string classifier_seconds_text =
            classifier.classifier_seconds.has_value() ? std::to_string(*classifier.classifier_seconds) :
                                                        ui_not_available;

            ImGui::Text(
            ui_intent_label.c_str(),
            classifier.intent.empty() ? ui_not_available.c_str() : classifier.intent.c_str());
        ImGui::Text(
            ui_action_label.c_str(),
            classifier.action.empty() ? ui_not_available.c_str() : classifier.action.c_str());
        ImGui::Text(ui_confidence_label.c_str(), confidence_text.c_str());
        ImGui::Text(ui_token_count_label.c_str(), token_count_text.c_str());
        ImGui::Text(
            ui_model_variant_label.c_str(),
            classifier.model_variant.empty() ? ui_not_available.c_str() : classifier.model_variant.c_str());
        ImGui::Text(ui_classifier_seconds_label.c_str(), classifier_seconds_text.c_str());
        ImGui::Text(ui_processing_seconds_label.c_str(), classifier.processing_seconds);
            if (!classifier.parsed)
            {
                ImGui::TextWrapped(
                ui_json_parse_failed_fmt.c_str(),
                classifier.parse_error.empty() ? "" : " - ",
                classifier.parse_error.empty() ? "" : classifier.parse_error.c_str());
            }

            ImGui::Separator();
            ImGui::TextUnformatted(ui_slots_label.c_str());
            if (classifier.slots.empty())
            {
                ImGui::TextUnformatted(ui_none.c_str());
            }
            else
            {
                for (const auto& [slot_key, slot_value] : classifier.slots)
                {
                    ImGui::BulletText("%s: %s", slot_key.c_str(), slot_value.c_str());
                }
            }
        }
        else
        {
            const std::string ui_empty = Lang::Text(Lang::kUiEmpty);
            ImGui::TextUnformatted(ui_empty.c_str());
        }
    }

    ImGui::Spacing();
    ImGui::TextUnformatted(ui_last_error_label.c_str());
    DrawReadonlyMultiline("##error", error_text, ImVec2(-1, 120));

    RenderSettingsMenuWindow(state, service);

    if (state.show_ai_settings)
    {
        ImGui::OpenPopup("AI settings");
        state.show_ai_settings = false;
    }
    if (ImGui::BeginPopupModal("AI settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        const char* providers[] = {"OpenRouter", "Google Gemini"};
        ImGui::Combo("Provider", &state.ai_provider_index, providers, 2);
        ImGui::InputText("Model", state.ai_model.data(), state.ai_model.size());
        ImGui::InputText("API key", state.ai_api_key.data(), state.ai_api_key.size(), ImGuiInputTextFlags_Password);
        ImGui::InputTextMultiline("Prompt", state.ai_prompt.data(), state.ai_prompt.size(), ImVec2(480.0f, 140.0f));
        int silence = static_cast<int>(state.vad_silence_ms);
        if (ImGui::InputInt("Silence to end phrase (ms)", &silence))
        {
            state.vad_silence_ms = static_cast<std::uint32_t>(silence < 1 ? 1 : silence);
        }
        if (!state.ai_validation_error.empty())
        {
            ImGui::TextWrapped("%s", state.ai_validation_error.c_str());
        }
        if (ImGui::Button("Continue"))
        {
            if (state.ai_provider_index < 0 || state.ai_model[0] == '\0' || state.ai_api_key[0] == '\0' || state.ai_prompt[0] == '\0')
            {
                state.ai_validation_error = "Provider, model, API key, and prompt are required.";
            }
            else
            {
                state.ai_validation_error.clear();
                ImGui::CloseCurrentPopup();
                state.show_ai_save_confirmation = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            state.ai_validation_error.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (state.show_ai_save_confirmation)
    {
        ImGui::OpenPopup("Save AI defaults?");
        state.show_ai_save_confirmation = false;
    }
    if (ImGui::BeginPopupModal("Save AI defaults?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Save these AI settings as defaults?");
        const auto start_ai = [&]() {
            AiSessionSettings settings;
            settings.provider = state.ai_provider_index == 0 ? VOICE_AI_PROVIDER_OPENROUTER : VOICE_AI_PROVIDER_GOOGLE_GEMINI;
            settings.model = state.ai_model.data();
            settings.api_key = state.ai_api_key.data();
            settings.prompt = state.ai_prompt.data();
            service.StartAi(settings);
            state.snapshot = service.Snapshot();
            ImGui::CloseCurrentPopup();
        };
        if (ImGui::Button("Yes"))
        {
            state.save_ai_defaults_requested = true;
            start_ai();
        }
        ImGui::SameLine();
        if (ImGui::Button("No"))
        {
            start_ai();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}
