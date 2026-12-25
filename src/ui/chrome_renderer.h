#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

namespace zerg {

enum class ChromeHitZone {
  None,
  Caption,
  Tab,
  TabClose,
  NewTab,
  BtnMinimize,
  BtnMaximize,
  BtnClose,
  BtnBack,
  BtnForward,
  BtnReload,
  BtnCopyUrl,
  BtnBookmark,
  BtnPip,
  BtnForceDark,
  BtnMultistream,
  BtnRamPill,
  BtnShields,
  BtnDownloads,
  BtnHistory,
  BtnUpdates,
  BtnSettings,
  BtnFullscreen,
  AddressBar,
  BookmarkItem,
};

struct ChromeHitResult {
  ChromeHitZone zone = ChromeHitZone::None;
  int index = -1;
};

struct TabVisual {
  int id = 0;
  std::wstring title;
  bool is_loading = false;
  bool is_active = false;
  bool is_sleeping = false;
  bool is_playing_audio = false;
  bool is_muted = false;
};

struct BookmarkVisual {
  uint64_t id = 0;
  std::wstring title;
  std::wstring url;
};

struct ChromeState {
  std::string theme_name = "juicer";
  std::vector<TabVisual> tabs;
  std::vector<BookmarkVisual> bookmarks;
  bool show_bookmarks_bar = true;
  bool is_maximized = false;
  bool is_fullscreen = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  bool active_is_loading = false;
  bool active_is_bookmarked = false;
  bool active_force_dark = false;
  bool adblock_enabled = true;
  bool has_active_downloads = false;
  bool has_update_available = false;
  bool address_focused = false;
  uint64_t ram_mb = 0;
  uint64_t ads_blocked = 0;
  ChromeHitResult hover;
};

class ChromeRenderer {
 public:
  ChromeRenderer() = default;
  ~ChromeRenderer();

  bool Initialize(HWND hwnd);
  void Resize(UINT pixel_width, UINT pixel_height, float dpi);
  void DiscardDeviceResources();

  void Render(const ChromeState& state);
  ChromeHitResult HitTest(float dip_x, float dip_y, const ChromeState& state) const;
  D2D1_RECT_F GetAddressEditDipRect() const;
  float GetChromeHeightDip(bool fullscreen, bool show_bookmarks_bar) const;

 private:
  bool EnsureDeviceResources(const std::string& theme_name);
  void ApplyThemeColors(const std::string& theme_name);
  void ComputeLayout(const ChromeState& state) const;

  void DrawTabStrip(const ChromeState& state);
  void DrawToolbar(const ChromeState& state);
  void DrawBookmarksBar(const ChromeState& state);
  void DrawWindowButtons(const ChromeState& state);
  void DrawGlyph(const wchar_t* glyph,
                 const D2D1_RECT_F& rect,
                 ID2D1SolidColorBrush* brush);

  HWND hwnd_ = nullptr;
  float dpi_ = 96.0f;
  float width_dip_ = 0.0f;
  float height_dip_ = 0.0f;
  std::string active_theme_;

  Microsoft::WRL::ComPtr<ID2D1Factory> d2d_factory_;
  Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_factory_;
  Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format_tab_;
  Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format_bm_;
  Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format_icon_;
  Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format_pill_;

  Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> rt_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_titlebar_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_toolbar_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_bm_bar_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_tab_inactive_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_tab_hover_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_address_pill_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_btn_hover_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_close_hover_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_border_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_accent_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_accent2_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_shield_bg_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_text_primary_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_text_secondary_;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_text_muted_;

  mutable std::vector<D2D1_RECT_F> tab_rects_;
  mutable std::vector<D2D1_RECT_F> tab_close_rects_;
  mutable std::vector<D2D1_RECT_F> bm_rects_;
  mutable D2D1_RECT_F new_tab_rect_{};
  mutable D2D1_RECT_F btn_min_rect_{};
  mutable D2D1_RECT_F btn_max_rect_{};
  mutable D2D1_RECT_F btn_close_rect_{};
  mutable D2D1_RECT_F btn_back_rect_{};
  mutable D2D1_RECT_F btn_fwd_rect_{};
  mutable D2D1_RECT_F btn_reload_rect_{};
  mutable D2D1_RECT_F btn_copy_url_rect_{};
  mutable D2D1_RECT_F btn_bookmark_rect_{};
  mutable D2D1_RECT_F btn_pip_rect_{};
  mutable D2D1_RECT_F btn_dark_rect_{};
  mutable D2D1_RECT_F btn_multi_rect_{};
  mutable D2D1_RECT_F btn_ram_rect_{};
  mutable D2D1_RECT_F btn_shields_rect_{};
  mutable D2D1_RECT_F btn_downloads_rect_{};
  mutable D2D1_RECT_F btn_history_rect_{};
  mutable D2D1_RECT_F btn_updates_rect_{};
  mutable D2D1_RECT_F btn_settings_rect_{};
  mutable D2D1_RECT_F btn_fullscreen_rect_{};
  mutable D2D1_RECT_F address_pill_rect_{};
};

}  // namespace zerg
