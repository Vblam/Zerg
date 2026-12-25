#pragma once

#include <windows.h>
#include <d2d1.h>

#include <cstdint>
#include <string>

namespace zerg::theme {

inline constexpr float kTabStripHeightDip = 40.0f;
inline constexpr float kToolbarHeightDip = 46.0f;
inline constexpr float kBookmarksBarHeightDip = 30.0f;
inline constexpr float kWindowBtnWidthDip = 46.0f;
inline constexpr float kTabMinWidthDip = 84.0f;
inline constexpr float kTabMaxWidthDip = 232.0f;
inline constexpr float kTabGapDip = 4.0f;
inline constexpr float kTabCornerRadiusDip = 10.0f;
inline constexpr float kToolbarBtnSizeDip = 30.0f;

constexpr D2D1_COLOR_F Hex(uint32_t rgb, float a = 1.0f) {
  return D2D1_COLOR_F{
      static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
      static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
      static_cast<float>(rgb & 0xFF) / 255.0f,
      a,
  };
}

struct Palette {
  D2D1_COLOR_F titlebar_bg;
  D2D1_COLOR_F toolbar_bg;
  D2D1_COLOR_F bm_bar_bg;
  D2D1_COLOR_F tab_inactive;
  D2D1_COLOR_F tab_hover;
  D2D1_COLOR_F address_pill;
  D2D1_COLOR_F btn_hover;
  D2D1_COLOR_F close_hover;
  D2D1_COLOR_F border;
  D2D1_COLOR_F accent;
  D2D1_COLOR_F accent2;
  D2D1_COLOR_F text_primary;
  D2D1_COLOR_F text_secondary;
  D2D1_COLOR_F text_muted;
  COLORREF edit_bg_ref;
  COLORREF edit_text_ref;
  COLORREF window_bg_ref;
};

inline Palette GetPalette(const std::string& name) {
  if (name == "indigo") {
    return {Hex(0x060A16), Hex(0x0C1326), Hex(0x090F1F), Hex(0x0E162B),
            Hex(0x162242), Hex(0x070D1D), Hex(0x1C2B52), Hex(0xE11D48),
            Hex(0x233258), Hex(0x818CF8), Hex(0x38BDF8), Hex(0xF8FAFC),
            Hex(0xCBD5E1), Hex(0x64748B), RGB(7, 13, 29), RGB(248, 250, 252), RGB(6, 10, 22)};
  }
  if (name == "crimson") {
    return {Hex(0x100509), Hex(0x1A0910), Hex(0x14070D), Hex(0x1E0B13),
            Hex(0x2E121E), Hex(0x10060B), Hex(0x3A1726), Hex(0xE11D48),
            Hex(0x451B2C), Hex(0xF43F5E), Hex(0xFB923C), Hex(0xFFF1F2),
            Hex(0xFECDD3), Hex(0x9F6A78), RGB(16, 6, 11), RGB(255, 241, 242), RGB(16, 5, 9)};
  }
  if (name == "emerald") {
    return {Hex(0x05100C), Hex(0x0A1C15), Hex(0x071610), Hex(0x0D241C),
            Hex(0x14362A), Hex(0x06130E), Hex(0x1A4535), Hex(0xE11D48),
            Hex(0x1D4C3A), Hex(0x10B981), Hex(0x34D399), Hex(0xECFDF5),
            Hex(0xA7F3D0), Hex(0x528A74), RGB(6, 19, 14), RGB(236, 253, 245), RGB(5, 16, 12)};
  }
  if (name == "amber") {
    return {Hex(0x110B04), Hex(0x1B1207), Hex(0x150E06), Hex(0x22170A),
            Hex(0x33220F), Hex(0x120C05), Hex(0x402B13), Hex(0xE11D48),
            Hex(0x4A3318), Hex(0xF59E0B), Hex(0xFDE047), Hex(0xFFFBEB),
            Hex(0xFDE68A), Hex(0x9E7F40), RGB(18, 12, 5), RGB(255, 251, 235), RGB(17, 11, 4)};
  }
  if (name == "oled") {
    return {Hex(0x000000), Hex(0x09090D), Hex(0x050508), Hex(0x0C0C12),
            Hex(0x171721), Hex(0x040406), Hex(0x20202E), Hex(0xE11D48),
            Hex(0x262633), Hex(0xC084FC), Hex(0xF472B6), Hex(0xFAFAFA),
            Hex(0xD4D4D8), Hex(0x71717A), RGB(4, 4, 6), RGB(250, 250, 250), RGB(0, 0, 0)};
  }
  // Default: Juicer (Velvet Obsidian + Electric Violet + Neon Lime)
  return {Hex(0x07060E), Hex(0x100D1F), Hex(0x0B0917), Hex(0x131024),
          Hex(0x1E1838), Hex(0x090714), Hex(0x271F4A), Hex(0xE11D48),
          Hex(0x2B2250), Hex(0x9D5CFF), Hex(0x53FC18), Hex(0xF5F3FF),
          Hex(0xC4B5FD), Hex(0x7C7394), RGB(9, 7, 20), RGB(245, 243, 255), RGB(7, 6, 14)};
}

}  // namespace zerg::theme
