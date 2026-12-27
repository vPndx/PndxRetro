#pragma once

#include <imgui.h>
#include <string>

namespace pndx::ui {

struct PndxPalette {
    static constexpr ImVec4 BgDeep       = ImVec4(0.020f, 0.067f, 0.149f, 1.00f); // #051126 PS4 Sapphire Night
    static constexpr ImVec4 BgPanel      = ImVec4(0.043f, 0.114f, 0.239f, 0.88f); // #0B1D3D Translucent Glass
    static constexpr ImVec4 BgCard       = ImVec4(0.067f, 0.165f, 0.341f, 0.90f); // #112A57 Sapphire Card
    static constexpr ImVec4 AccentCyan   = ImVec4(0.000f, 0.720f, 1.000f, 1.00f); // #00B8FF PS4 Electric Blue
    static constexpr ImVec4 AccentGlow   = ImVec4(0.550f, 0.890f, 1.000f, 1.00f); // #8CE3FF Halo
    static constexpr ImVec4 AccentAmber  = ImVec4(1.000f, 0.650f, 0.150f, 1.00f); // #FFA626
    static constexpr ImVec4 StatusGreen  = ImVec4(0.180f, 0.850f, 0.500f, 1.00f); // #2ED980
    static constexpr ImVec4 StatusYellow = ImVec4(0.960f, 0.780f, 0.140f, 1.00f); // #F5C724
    static constexpr ImVec4 StatusRed    = ImVec4(0.930f, 0.320f, 0.280f, 1.00f); // #ED5247
    static constexpr ImVec4 TextPrimary  = ImVec4(0.960f, 0.975f, 1.000f, 1.00f);
    static constexpr ImVec4 TextMuted    = ImVec4(0.660f, 0.760f, 0.900f, 1.00f);
};

class Theme {
public:
    static void apply();
    static void loadFonts();
    static ImFont* titleFont();
    static void renderPs4WaveBackground(float timeSec, bool ecoMode);
    static ImU32 systemTileColor(const std::string& systemId);
};

} // namespace pndx::ui
