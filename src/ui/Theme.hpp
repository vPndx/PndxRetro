#pragma once

#include <imgui.h>

namespace pndx::ui {

struct PndxPalette {
    static constexpr ImVec4 BgDeep       = ImVec4(0.043f, 0.059f, 0.090f, 1.00f); // #0B0F17
    static constexpr ImVec4 BgPanel      = ImVec4(0.078f, 0.106f, 0.161f, 1.00f); // #141B29
    static constexpr ImVec4 BgCard       = ImVec4(0.102f, 0.137f, 0.208f, 1.00f); // #1A2335
    static constexpr ImVec4 AccentCyan   = ImVec4(0.000f, 0.820f, 1.000f, 1.00f); // #00D1FF
    static constexpr ImVec4 AccentAmber  = ImVec4(1.000f, 0.624f, 0.110f, 1.00f); // #FF9F1C
    static constexpr ImVec4 StatusGreen  = ImVec4(0.180f, 0.800f, 0.443f, 1.00f); // #2ECC71
    static constexpr ImVec4 StatusYellow = ImVec4(0.945f, 0.769f, 0.059f, 1.00f); // #F1C40F
    static constexpr ImVec4 StatusRed    = ImVec4(0.906f, 0.298f, 0.235f, 1.00f); // #E74C3C
    static constexpr ImVec4 TextPrimary  = ImVec4(0.933f, 0.949f, 0.976f, 1.00f);
    static constexpr ImVec4 TextMuted    = ImVec4(0.580f, 0.639f, 0.722f, 1.00f);
};

class Theme {
public:
    static void apply();
    static void loadFonts();
};

} // namespace pndx::ui
