#include "ui/Theme.hpp"

#include <filesystem>

namespace fs = std::filesystem;

namespace pndx::ui {

void Theme::apply() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14.0f, 14.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ScrollbarSize = 12.0f;
    style.WindowRounding = 0.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.TabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]            = PndxPalette::BgDeep;
    colors[ImGuiCol_ChildBg]             = PndxPalette::BgPanel;
    colors[ImGuiCol_PopupBg]             = PndxPalette::BgCard;
    colors[ImGuiCol_Border]              = ImVec4(0.18f, 0.24f, 0.35f, 0.75f);
    colors[ImGuiCol_Text]                = PndxPalette::TextPrimary;
    colors[ImGuiCol_TextDisabled]        = PndxPalette::TextMuted;

    colors[ImGuiCol_FrameBg]             = PndxPalette::BgCard;
    colors[ImGuiCol_FrameBgHovered]      = ImVec4(0.15f, 0.21f, 0.31f, 1.00f);
    colors[ImGuiCol_FrameBgActive]       = ImVec4(0.18f, 0.26f, 0.39f, 1.00f);

    colors[ImGuiCol_Button]              = ImVec4(0.14f, 0.20f, 0.31f, 1.00f);
    colors[ImGuiCol_ButtonHovered]       = ImVec4(0.00f, 0.58f, 0.75f, 1.00f);
    colors[ImGuiCol_ButtonActive]        = PndxPalette::AccentCyan;

    colors[ImGuiCol_Header]              = ImVec4(0.00f, 0.52f, 0.68f, 0.45f);
    colors[ImGuiCol_HeaderHovered]       = ImVec4(0.00f, 0.65f, 0.82f, 0.65f);
    colors[ImGuiCol_HeaderActive]        = PndxPalette::AccentCyan;

    colors[ImGuiCol_Tab]                 = PndxPalette::BgCard;
    colors[ImGuiCol_TabHovered]          = ImVec4(0.00f, 0.58f, 0.75f, 0.80f);
    colors[ImGuiCol_TabSelected]         = ImVec4(0.00f, 0.68f, 0.85f, 0.90f);

    colors[ImGuiCol_CheckMark]           = PndxPalette::AccentCyan;
    colors[ImGuiCol_SliderGrab]          = PndxPalette::AccentCyan;
    colors[ImGuiCol_SliderGrabActive]    = PndxPalette::AccentAmber;
    colors[ImGuiCol_Separator]           = ImVec4(0.20f, 0.27f, 0.38f, 0.65f);
    colors[ImGuiCol_PlotLines]           = PndxPalette::AccentCyan;
    colors[ImGuiCol_PlotHistogram]       = PndxPalette::AccentAmber;
}

void Theme::loadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    const char* candidates[] = {
#if defined(__APPLE__)
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
#elif defined(_WIN32)
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf"
#else
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
#endif
    };

    std::error_code ec;
    for (const char* fontPath : candidates) {
        if (fs::exists(fontPath, ec) && fs::is_regular_file(fontPath, ec)) {
            if (io.Fonts->AddFontFromFileTTF(fontPath, 16.0f, nullptr, io.Fonts->GetGlyphRangesDefault())) {
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
}

} // namespace pndx::ui
