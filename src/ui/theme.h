#pragma once

#include <windows.h>
#include <d2d1.h>

#include <string>

namespace zerg::theme {

inline constexpr float kTabStripHeightDip = 38.0f;
inline constexpr float kToolbarHeightDip = 42.0f;
inline constexpr float kBookmarksBarHeightDip = 28.0f;
inline constexpr float kWindowBtnWidthDip = 46.0f;
inline constexpr float kTabMinWidthDip = 72.0f;
inline constexpr float kTabMaxWidthDip = 220.0f;
inline constexpr float kTabGapDip = 4.0f;
inline constexpr float kTabCornerRadiusDip = 8.0f;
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
    return {Hex(0x070B18), Hex(0x0B1124), Hex(0x090F1E), Hex(0x0E1630),
            Hex(0x162144), Hex(0x0E1630), Hex(0x1B2852), Hex(0xDC2626),
            Hex(0x243154), Hex(0x6366F1), Hex(0x38BDF8), Hex(0xF1F5F9),
            Hex(0x94A3B8), Hex(0x64748B), RGB(14, 22, 48), RGB(241, 245, 249), RGB(7, 11, 24)};
  }
  if (name == "crimson") {
    return {Hex(0x12060A), Hex(0x18090F), Hex(0x14070C), Hex(0x210D15),
            Hex(0x2E131E), Hex(0x210D15), Hex(0x3B1826), Hex(0xDC2626),
            Hex(0x3E1B29), Hex(0xEF4444), Hex(0xFB7185), Hex(0xFFF1F2),
            Hex(0xFDA4AF), Hex(0x9F6A73), RGB(33, 13, 21), RGB(255, 241, 242), RGB(18, 6, 10)};
  }
  if (name == "emerald") {
    return {Hex(0x06120E), Hex(0x091913), Hex(0x071510), Hex(0x0E241C),
            Hex(0x153429), Hex(0x0E241C), Hex(0x1B4234), Hex(0xDC2626),
            Hex(0x1D4234), Hex(0x10B981), Hex(0x34D399), Hex(0xECFDF5),
            Hex(0x6EE7B7), Hex(0x4D8A73), RGB(14, 36, 28), RGB(236, 253, 245), RGB(6, 18, 14)};
  }
  if (name == "amber") {
    return {Hex(0x120C05), Hex(0x191107), Hex(0x150E06), Hex(0x24190B),
            Hex(0x332310), Hex(0x24190B), Hex(0x402C14), Hex(0xDC2626),
            Hex(0x423018), Hex(0xF59E0B), Hex(0xFBBF24), Hex(0xFFFBEB),
            Hex(0xFCD34D), Hex(0x9C7E3D), RGB(36, 25, 11), RGB(255, 251, 235), RGB(18, 12, 5)};
  }
  if (name == "oled") {
    return {Hex(0x000000), Hex(0x070709), Hex(0x050507), Hex(0x0E0E12),
            Hex(0x18181F), Hex(0x0E0E12), Hex(0x20202A), Hex(0xDC2626),
            Hex(0x23232B), Hex(0xA855F7), Hex(0xE879F9), Hex(0xFAFAFA),
            Hex(0xA1A1AA), Hex(0x52525B), RGB(14, 14, 18), RGB(250, 250, 250), RGB(0, 0, 0)};
  }
  // Default: Juicer
  return {Hex(0x07060D), Hex(0x100D1D), Hex(0x0C0A17), Hex(0x161229),
          Hex(0x211B3D), Hex(0x161229), Hex(0x28214A), Hex(0xDC2626),
          Hex(0x2C244D), Hex(0x9146FF), Hex(0x53FC18), Hex(0xF5F3FF),
          Hex(0xA1A1AA), Hex(0x71717A), RGB(22, 18, 41), RGB(245, 243, 255), RGB(7, 6, 13)};
}

}  // namespace zerg::theme
