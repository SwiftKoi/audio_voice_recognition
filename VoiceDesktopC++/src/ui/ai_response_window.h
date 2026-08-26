#pragma once

#include "pipeline/pipeline_service.h"

#include <vector>

struct GLFWwindow;
struct ImGuiContext;

class AiResponseWindow
{
public:
    ~AiResponseWindow();
    bool Open(GLFWwindow* shared_window, const char* glsl_version);
    void Close();
    bool Render(const std::vector<AiAnswer>& answers, const std::string& error);
    bool IsOpen() const;

private:
    GLFWwindow* window_ = nullptr;
    ImGuiContext* context_ = nullptr;
    const char* glsl_version_ = nullptr;
    std::size_t last_answer_count_ = 0U;
};
