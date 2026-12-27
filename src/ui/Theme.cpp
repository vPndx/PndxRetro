#include "ui/Theme.hpp"

#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

namespace pndx::ui {

namespace {
ImFont* g_titleFont = nullptr;
}

void Theme::apply() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(16.0f, 16.0f);
    style.FramePadding = ImVec2(12.0f, 7.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ScrollbarSize = 11.0f;
    style.WindowRounding = 0.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 8.0f;
    style.PopupRounding = 8.0f;
    style.GrabRounding = 8.0f;
    style.TabRounding = 8.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]            = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // Wave background drawn behind
    colors[ImGuiCol_ChildBg]             = PndxPalette::BgPanel;
    colors[ImGuiCol_PopupBg]             = ImVec4(0.035f, 0.095f, 0.210f, 0.96f);
    colors[ImGuiCol_Border]              = ImVec4(0.28f, 0.56f, 0.92f, 0.35f);
    colors[ImGuiCol_Text]                = PndxPalette::TextPrimary;
    colors[ImGuiCol_TextDisabled]        = PndxPalette::TextMuted;

    colors[ImGuiCol_FrameBg]             = PndxPalette::BgCard;
    colors[ImGuiCol_FrameBgHovered]      = ImVec4(0.11f, 0.25f, 0.50f, 0.95f);
    colors[ImGuiCol_FrameBgActive]       = ImVec4(0.15f, 0.33f, 0.64f, 1.00f);

    colors[ImGuiCol_Button]              = ImVec4(0.08f, 0.22f, 0.45f, 0.85f);
    colors[ImGuiCol_ButtonHovered]       = ImVec4(0.04f, 0.46f, 0.85f, 0.95f);
    colors[ImGuiCol_ButtonActive]        = PndxPalette::AccentCyan;

    colors[ImGuiCol_Header]              = ImVec4(0.05f, 0.40f, 0.78f, 0.60f);
    colors[ImGuiCol_HeaderHovered]       = ImVec4(0.06f, 0.52f, 0.92f, 0.78f);
    colors[ImGuiCol_HeaderActive]        = PndxPalette::AccentCyan;

    colors[ImGuiCol_Tab]                 = PndxPalette::BgCard;
    colors[ImGuiCol_TabHovered]          = ImVec4(0.05f, 0.46f, 0.85f, 0.85f);
    colors[ImGuiCol_TabSelected]         = ImVec4(0.04f, 0.55f, 0.96f, 0.95f);

    colors[ImGuiCol_CheckMark]           = PndxPalette::AccentGlow;
    colors[ImGuiCol_SliderGrab]          = PndxPalette::AccentCyan;
    colors[ImGuiCol_SliderGrabActive]    = PndxPalette::AccentGlow;
    colors[ImGuiCol_Separator]           = ImVec4(0.32f, 0.60f, 0.96f, 0.28f);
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
                g_titleFont = io.Fonts->AddFontFromFileTTF(fontPath, 23.0f, nullptr, io.Fonts->GetGlyphRangesDefault());
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
    g_titleFont = nullptr;
}

ImFont* Theme::titleFont() {
    return g_titleFont;
}

void Theme::renderPs4WaveBackground(float timeSec, bool ecoMode) {
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 p0 = vp->Pos;
    const ImVec2 p1(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y);

    // PS4 deep sapphire gradient
    bg->AddRectFilledMultiColor(
        p0, p1,
        IM_COL32(7, 25, 62, 255),
        IM_COL32(14, 52, 122, 255),
        IM_COL32(4, 15, 38, 255),
        IM_COL32(3, 10, 24, 255)
    );

    const int waveCount = ecoMode ? 2 : 4;
    const int steps = ecoMode ? 24 : 40;
    const float w = vp->Size.x;
    const float h = vp->Size.y;

    for (int wave = 0; wave < waveCount; ++wave) {
        const float baseY = p0.y + h * (0.42f + 0.13f * static_cast<float>(wave));
        const float amp = 26.0f + 10.0f * static_cast<float>(wave);
        const float speed = 0.45f + 0.18f * static_cast<float>(wave);
        const float freq = 0.0032f + 0.0008f * static_cast<float>(wave);
        const ImU32 col = (wave % 2 == 0)
            ? IM_COL32(32, 138, 255, 26)
            : IM_COL32(95, 210, 255, 18);

        ImVec2 prev(p0.x, baseY);
        for (int s = 0; s <= steps; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(steps);
            const float x = p0.x + t * w;
            const float y = baseY + std::sin(x * freq + timeSec * speed + static_cast<float>(wave) * 1.4f) * amp;
            if (s > 0) {
                bg->AddQuadFilled(
                    prev,
                    ImVec2(x, y),
                    ImVec2(x, y + 68.0f),
                    ImVec2(prev.x, prev.y + 68.0f),
                    col
                );
                bg->AddLine(prev, ImVec2(x, y), IM_COL32(130, 225, 255, 42), 1.5f);
            }
            prev = ImVec2(x, y);
        }
    }
}

ImU32 Theme::systemTileColor(const std::string& systemId) {
    if (systemId == "nes" || systemId == "snes")        return IM_COL32(165, 38, 56, 255);
    if (systemId == "gb" || systemId == "gbc" || systemId == "gba") return IM_COL32(92, 56, 178, 255);
    if (systemId == "sms" || systemId == "megadrive" || systemId == "dreamcast") return IM_COL32(20, 95, 195, 255);
    if (systemId == "n64" || systemId == "gamecube" || systemId == "wii") return IM_COL32(24, 138, 118, 255);
    if (systemId == "ps1" || systemId == "ps2")         return IM_COL32(14, 72, 168, 255);
    if (systemId == "mame" || systemId == "fbneo")      return IM_COL32(198, 108, 24, 255);
    if (systemId == "dos" || systemId == "scummvm")     return IM_COL32(72, 104, 136, 255);
    return IM_COL32(52, 82, 148, 255);
}

} // namespace pndx::ui
