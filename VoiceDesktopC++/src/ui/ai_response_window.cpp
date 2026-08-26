#include "ui/ai_response_window.h"
#include "ui/app_theme.h"

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

AiResponseWindow::~AiResponseWindow()
{
    Close();
}

bool AiResponseWindow::Open(GLFWwindow* shared_window, const char* glsl_version)
{
    if (window_ != nullptr)
    {
        glfwShowWindow(window_);
        return true;
    }
    ImGuiContext* main_context = ImGui::GetCurrentContext();
    GLFWwindow* main_gl_context = glfwGetCurrentContext();
    window_ = glfwCreateWindow(360, 1080, "AI responses", nullptr, shared_window);
    if (window_ == nullptr)
    {
        return false;
    }
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);
    context_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(context_);
    SetupImGuiFonts();
    ImGui::StyleColorsDark();
    ApplyAppTheme();
    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init(glsl_version);
    glsl_version_ = glsl_version;
    ImGui::SetCurrentContext(main_context);
    glfwMakeContextCurrent(main_gl_context);
    return true;
}

void AiResponseWindow::Close()
{
    if (window_ == nullptr)
    {
        return;
    }
    ImGuiContext* previous_context = ImGui::GetCurrentContext();
    GLFWwindow* previous_gl_context = glfwGetCurrentContext();
    glfwMakeContextCurrent(window_);
    ImGui::SetCurrentContext(context_);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext(context_);
    context_ = nullptr;
    glfwDestroyWindow(window_);
    window_ = nullptr;
    ImGui::SetCurrentContext(previous_context);
    glfwMakeContextCurrent(previous_gl_context);
    last_answer_count_ = 0U;
}

bool AiResponseWindow::Render(const std::vector<AiAnswer>& answers, const std::string& error)
{
    if (window_ == nullptr || glfwWindowShouldClose(window_))
    {
        Close();
        return false;
    }
    ImGuiContext* previous_context = ImGui::GetCurrentContext();
    GLFWwindow* previous_gl_context = glfwGetCurrentContext();
    glfwMakeContextCurrent(window_);
    ImGui::SetCurrentContext(context_);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(viewport->WorkSize, ImGuiCond_Always);
    ImGui::Begin("AI responses", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);
    if (ImGui::BeginChild("##answers", ImVec2(0, 0), false))
    {
        if (!error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.38f, 0.38f, 1.00f));
            ImGui::TextWrapped("AI error: %s", error.c_str());
            ImGui::PopStyleColor();
            ImGui::Separator();
        }
        for (const AiAnswer& answer : answers)
        {
            ImGui::TextDisabled("%s", answer.timestamp.c_str());
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(answer.text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Separator();
        }
        if (answers.size() != last_answer_count_)
        {
            ImGui::SetScrollHereY(1.0f);
            last_answer_count_ = answers.size();
        }
    }
    ImGui::EndChild();
    ImGui::End();
    ImGui::Render();
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0.10f, 0.11f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window_);
    ImGui::SetCurrentContext(previous_context);
    glfwMakeContextCurrent(previous_gl_context);
    return true;
}

bool AiResponseWindow::IsOpen() const
{
    return window_ != nullptr;
}
