#pragma once

#include <windows.h>
#include <d2d1.h>
#include <cstdint>

namespace zerg::theme {

constexpr D2D1_COLOR_F FromRgb(uint32_t hex, float a = 1.0f) {
  return D2D1_COLOR_F{
      static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
      static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
      static_cast<float>(hex & 0xFF) / 255.0f,
      a,
  };
}

// Zerg / OLED Dark Palette (Juicer violet accent)
inline constexpr D2D1_COLOR_F kBgTitlebar      = FromRgb(0x09090B);
inline constexpr D2D1_COLOR_F kBgToolbar       = FromRgb(0x111115);
inline constexpr D2D1_COLOR_F kBgBookmarksBar  = FromRgb(0x0E0E12);
inline constexpr D2D1_COLOR_F kBgTabInactive   = FromRgb(0x0D0D11);
inline constexpr D2D1_COLOR_F kBgTabHover      = FromRgb(0x18181F);
inline constexpr D2D1_COLOR_F kBgAddressPill   = FromRgb(0x18181F);
inline constexpr D2D1_COLOR_F kBgButtonHover   = FromRgb(0x23232D);
inline constexpr D2D1_COLOR_F kBgCloseHover    = FromRgb(0xE11D48);

inline constexpr D2D1_COLOR_F kBorderSubtle    = FromRgb(0x22222B);
inline constexpr D2D1_COLOR_F kAccent          = FromRgb(0x8B5CF6);
inline constexpr D2D1_COLOR_F kAccentGlow      = FromRgb(0xA855F7);

inline constexpr D2D1_COLOR_F kTextPrimary     = FromRgb(0xF4F4F5);
inline constexpr D2D1_COLOR_F kTextSecondary   = FromRgb(0xA1A1AA);
inline constexpr D2D1_COLOR_F kTextMuted       = FromRgb(0x71717A);

inline constexpr COLORREF kEditBgRef           = RGB(0x18, 0x18, 0x1F);
inline constexpr COLORREF kEditTextRef         = RGB(0xF4, 0xF4, 0xF5);
inline constexpr COLORREF kWindowBgRef         = RGB(0x09, 0x09, 0x0B);

// Chrome Layout Metrics (in DIPs, scaled by monitor DPI)
inline constexpr float kTabStripHeightDip      = 38.0f;
inline constexpr float kToolbarHeightDip       = 40.0f;
inline constexpr float kBookmarksBarHeightDip  = 28.0f;

inline constexpr float kTabMinWidthDip         = 72.0f;
inline constexpr float kTabMaxWidthDip         = 220.0f;
inline constexpr float kTabGapDip              = 4.0f;
inline constexpr float kTabPadLeftDip          = 8.0f;
inline constexpr float kTabTopMarginDip        = 5.0f;
inline constexpr float kNewTabBtnSizeDip       = 28.0f;

inline constexpr float kWinBtnWidthDip         = 46.0f;
inline constexpr float kNavBtnSizeDip          = 30.0f;
inline constexpr float kNavBtnGapDip           = 4.0f;
inline constexpr float kToolbarPadXDip         = 8.0f;
inline constexpr float kAddressHeightDip       = 28.0f;

}  // namespace zerg::theme
