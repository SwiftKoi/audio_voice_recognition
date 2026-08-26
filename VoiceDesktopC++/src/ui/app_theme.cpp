#include "ui/app_theme.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{
bool FileExists(const std::string& path)
{
    std::error_code ec;
    return std::filesystem::exists(path, ec) && std::filesystem::is_regular_file(path, ec);
}
} // namespace

void SetupImGuiFonts()
{
    ImGuiIO& io = ImGui::GetIO();
    const ImWchar* glyph_ranges = io.Fonts->GetGlyphRangesCyrillic();
    constexpr float kBaseFontSize = 21.0f;

    const std::vector<std::string> candidates = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf"};

    for (const std::string& candidate : candidates)
    {
        if (FileExists(candidate))
        {
            if (io.Fonts->AddFontFromFileTTF(candidate.c_str(), kBaseFontSize, nullptr, glyph_ranges) != nullptr)
            {
                return;
            }
        }
    }

    ImFontConfig config;
    config.SizePixels = kBaseFontSize;
    io.Fonts->AddFontDefault(&config);
}

void ApplyAppTheme()
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.ScrollbarRounding = 8.0f;
    style.WindowPadding = ImVec2(12.0f, 12.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.11f, 0.13f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.14f, 0.16f, 0.19f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.18f, 0.22f, 0.26f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.17f, 0.31f, 0.28f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.24f, 0.43f, 0.39f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.14f, 0.26f, 0.24f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.17f, 0.31f, 0.28f, 0.80f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.24f, 0.43f, 0.39f, 0.90f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.14f, 0.26f, 0.24f, 1.00f);
}
