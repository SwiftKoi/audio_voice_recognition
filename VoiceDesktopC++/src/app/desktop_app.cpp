#include "app/desktop_app.h"

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "config/app_config.h"
#include "localization/language_strings.h"
#include "pipeline/pipeline_service.h"
#include "ui/app_theme.h"
#include "ui/ai_response_window.h"
#include "ui/main_window_view.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <future>
#include <iostream>
#include <string>
#include <thread>
#include <algorithm>
#include <cstring>

namespace
{
template <std::size_t N>
void CopyToBuffer(std::array<char, N>& destination, const std::string& source)
{
    const std::size_t count = std::min(source.size(), N - 1U);
    std::memcpy(destination.data(), source.data(), count);
    destination[count] = '\0';
}
}

int RunDesktopApp()
{
    std::error_code ec;
    std::filesystem::path app_directory = std::filesystem::current_path(ec);
    const std::filesystem::path exe_symlink = "/proc/self/exe";
    if (std::filesystem::exists(exe_symlink, ec))
    {
        const std::filesystem::path exe_path = std::filesystem::read_symlink(exe_symlink, ec);
        if (!ec && !exe_path.empty())
        {
            app_directory = exe_path.parent_path();
        }
    }

    std::string language_init_error;
    Lang::Initialize(app_directory, language_init_error);
    const LoadConfigResult loaded_config = LoadOrCreateConfigFile();
    AppConfig mutable_config = loaded_config.config;
    if (!mutable_config.ui_language_code.empty())
    {
        std::string switch_error;
        if (!Lang::SetLanguage(mutable_config.ui_language_code, switch_error))
        {
            if (language_init_error.empty())
            {
                language_init_error = switch_error;
            }
            else
            {
                language_init_error.append(" | ").append(switch_error);
            }
        }
    }

    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return 1;
    }

    // GL 3.3 + GLSL 130
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    const std::string window_title = Lang::Text(Lang::kWindowTitle);
    GLFWwindow* window = glfwCreateWindow(1024, 720, window_title.c_str(), nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable vsync

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    SetupImGuiFonts();
    ImGui::StyleColorsDark();
    ApplyAppTheme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    PipelineService service(loaded_config);
    MainWindowState window_state{};
    window_state.snapshot = service.Snapshot();
    window_state.language_error = language_init_error;
    window_state.page = MainWindowState::Page::Home;
    window_state.pending_start_action = MainWindowState::PendingStartAction::None;
    window_state.startup_in_progress = false;
    window_state.model_switch_in_progress = false;
    window_state.selected_model_id = service.SelectedModelId();
    window_state.force_render = true;
    window_state.pause_hotkey_vk = mutable_config.pause_hotkey_vk;
    window_state.send_to_1c_hotkey_vk = mutable_config.send_to_1c_hotkey_vk;
    window_state.vad_start_threshold = mutable_config.vad_start_threshold;
    window_state.vad_preroll_ms = mutable_config.vad_preroll_ms;
    window_state.vad_silence_ms = mutable_config.vad_silence_ms;
    window_state.reset_settings_requested = false;
    window_state.ai_provider_index = mutable_config.ai_provider == "google_gemini" ? 1 :
        mutable_config.ai_provider == "openrouter" ? 0 : -1;
    CopyToBuffer(window_state.ai_model, mutable_config.ai_model);
    CopyToBuffer(window_state.ai_api_key, mutable_config.ai_api_key);
    CopyToBuffer(window_state.ai_prompt, mutable_config.ai_prompt);
    std::future<PipelineSnapshot> operation_future;
    MainWindowView view;
    AiResponseWindow ai_window;

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        if (!window_state.startup_in_progress && !window_state.pending_model_switch_id.empty())
        {
            const std::string model_id = window_state.pending_model_switch_id;
            window_state.pending_model_switch_id.clear();
            window_state.startup_in_progress = true;
            window_state.model_switch_in_progress = true;
            window_state.force_render = true;
            operation_future = std::async(std::launch::async, [&service, model_id]() {
                return service.SwitchCaptureModel(model_id);
            });
        }
        else if (!window_state.startup_in_progress &&
            window_state.pending_start_action != MainWindowState::PendingStartAction::None)
        {
            const MainWindowState::PendingStartAction action = window_state.pending_start_action;
            window_state.pending_start_action = MainWindowState::PendingStartAction::None;
            window_state.startup_in_progress = true;
            window_state.force_render = true;
            operation_future = std::async(std::launch::async, [&service, action]() {
                switch (action)
                {
                case MainWindowState::PendingStartAction::Pipeline:
                    return service.StartPipeline();
                case MainWindowState::PendingStartAction::AudioRecognition:
                    return service.StartAudioRecognition();
                case MainWindowState::PendingStartAction::RecognitionOnly:
                    return service.StartRecognitionOnly();
                case MainWindowState::PendingStartAction::None:
                    break;
                }
                return service.Snapshot();
            });
        }
        if (window_state.startup_in_progress && operation_future.valid() &&
            operation_future.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
        {
            window_state.snapshot = operation_future.get();
            window_state.startup_in_progress = false;
            window_state.model_switch_in_progress = false;
            window_state.selected_model_id = service.SelectedModelId();
            window_state.force_render = true;
        }

        if (!window_state.startup_in_progress &&
            (
            window_state.snapshot.status == Lang::kStatusListening ||
            window_state.snapshot.status == Lang::kStatusListeningAsrOnly ||
            window_state.snapshot.status == Lang::kStatusListeningSystemAudio))
        {
            window_state.snapshot = service.Snapshot();
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        view.Render(window_state, service);

        if (window_state.snapshot.ai_active && !ai_window.IsOpen())
        {
            ai_window.Open(window, glsl_version);
        }
        else if (!window_state.snapshot.ai_active && ai_window.IsOpen())
        {
            ai_window.Close();
        }

        if (window_state.reset_settings_requested)
        {
            const AppConfig defaults{};
            mutable_config.ui_language_code = defaults.ui_language_code;
            mutable_config.pause_hotkey_vk = defaults.pause_hotkey_vk;
            mutable_config.send_to_1c_hotkey_vk = defaults.send_to_1c_hotkey_vk;
            mutable_config.vad_start_threshold = defaults.vad_start_threshold;
            mutable_config.vad_preroll_ms = defaults.vad_preroll_ms;
            mutable_config.vad_silence_ms = defaults.vad_silence_ms;
            window_state.pending_model_switch_id = defaults.selected_model_id;
            std::string switch_error;
            if (!Lang::SetLanguage(mutable_config.ui_language_code, switch_error))
            {
                window_state.language_error = switch_error;
            }
            else
            {
                window_state.language_error.clear();
            }
            window_state.pause_hotkey_vk = mutable_config.pause_hotkey_vk;
            window_state.send_to_1c_hotkey_vk = mutable_config.send_to_1c_hotkey_vk;
            window_state.vad_start_threshold = mutable_config.vad_start_threshold;
            window_state.vad_preroll_ms = mutable_config.vad_preroll_ms;
            window_state.vad_silence_ms = mutable_config.vad_silence_ms;
            mutable_config.ai_provider.clear();
            mutable_config.ai_model.clear();
            mutable_config.ai_api_key.clear();
            mutable_config.ai_prompt.clear();
            window_state.ai_provider_index = -1;
            window_state.ai_model.fill('\0');
            window_state.ai_api_key.fill('\0');
            window_state.ai_prompt.fill('\0');
            window_state.reset_settings_requested = false;

            std::string save_error;
            if (!SaveConfigFile(mutable_config, save_error))
            {
                window_state.language_error = save_error;
            }
        }

        const bool settings_changed =
            mutable_config.ui_language_code != Lang::CurrentLanguageCode() ||
            mutable_config.pause_hotkey_vk != window_state.pause_hotkey_vk ||
            mutable_config.send_to_1c_hotkey_vk != window_state.send_to_1c_hotkey_vk ||
            mutable_config.vad_start_threshold != window_state.vad_start_threshold ||
            mutable_config.vad_preroll_ms != window_state.vad_preroll_ms ||
            mutable_config.vad_silence_ms != window_state.vad_silence_ms;
        const bool model_setting_changed = mutable_config.selected_model_id != window_state.selected_model_id;
        if (window_state.save_ai_defaults_requested)
        {
            mutable_config.ai_provider = window_state.ai_provider_index == 0 ? "openrouter" : "google_gemini";
            mutable_config.ai_model = window_state.ai_model.data();
            mutable_config.ai_api_key = window_state.ai_api_key.data();
            mutable_config.ai_prompt = window_state.ai_prompt.data();
            window_state.save_ai_defaults_requested = false;
            std::string save_error;
            if (!SaveConfigFile(mutable_config, save_error))
            {
                window_state.language_error = save_error;
            }
        }
        if (settings_changed || model_setting_changed)
        {
            mutable_config.ui_language_code = Lang::CurrentLanguageCode();
            mutable_config.pause_hotkey_vk = window_state.pause_hotkey_vk;
            mutable_config.send_to_1c_hotkey_vk = window_state.send_to_1c_hotkey_vk;
            mutable_config.vad_start_threshold = window_state.vad_start_threshold;
            mutable_config.vad_preroll_ms = window_state.vad_preroll_ms;
            mutable_config.vad_silence_ms = window_state.vad_silence_ms;
            mutable_config.selected_model_id = window_state.selected_model_id;
            std::string save_error;
            if (!SaveConfigFile(mutable_config, save_error))
            {
                window_state.language_error = save_error;
            }
        }

        ImGui::Render();
        int display_w = 0;
        int display_h = 0;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.10f, 0.11f, 0.13f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

        if (ai_window.IsOpen() &&
            !ai_window.Render(window_state.snapshot.ai_answers, window_state.snapshot.ai_error))
        {
            service.StopAi();
            window_state.snapshot = service.Snapshot();
        }
    }

    ai_window.Close();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
