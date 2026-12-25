#include "ui/chrome_renderer.h"

#include <algorithm>
#include <cmath>

#include "ui/theme.h"

namespace zerg {

namespace {

bool Contains(const D2D1_RECT_F& r, float x, float y) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

}  // namespace

ChromeRenderer::~ChromeRenderer() { DiscardDeviceResources(); }

bool ChromeRenderer::Initialize(HWND hwnd) {
  hwnd_ = hwnd;
  if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                               d2d_factory_.GetAddressOf()))) {
    return false;
  }
  if (FAILED(DWriteCreateFactory(
          DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
          reinterpret_cast<IUnknown**>(dwrite_factory_.GetAddressOf())))) {
    return false;
  }

  auto make_fmt = [&](float size, DWRITE_FONT_WEIGHT weight,
                      DWRITE_TEXT_ALIGNMENT align,
                      Microsoft::WRL::ComPtr<IDWriteTextFormat>& out) {
    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, weight,
                                      DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, size, L"",
                                      out.GetAddressOf());
    if (out) {
      out->SetTextAlignment(align);
      out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
      out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
      DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
      Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
      dwrite_factory_->CreateEllipsisTrimmingSign(out.Get(),
                                                  ellipsis.GetAddressOf());
      out->SetTrimming(&trim, ellipsis.Get());
    }
  };

  make_fmt(12.0f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_LEADING,
           text_format_tab_);
  make_fmt(11.5f, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_TEXT_ALIGNMENT_LEADING,
           text_format_bm_);
  make_fmt(13.0f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER,
           text_format_icon_);
  make_fmt(11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER,
           text_format_pill_);
  return true;
}

bool ChromeRenderer::EnsureDeviceResources(const std::string& theme_name) {
  if (rt_) {
    if (theme_name != active_theme_) ApplyThemeColors(theme_name);
    return true;
  }
  if (!hwnd_ || !d2d_factory_) return false;

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  D2D1_SIZE_U sz = D2D1::SizeU(
      std::max<UINT>(1, static_cast<UINT>(rc.right - rc.left)),
      std::max<UINT>(1, static_cast<UINT>(rc.bottom - rc.top)));

  D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
  props.dpiX = dpi_;
  props.dpiY = dpi_;
  D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props =
      D2D1::HwndRenderTargetProperties(hwnd_, sz, D2D1_PRESENT_OPTIONS_NONE);

  if (FAILED(d2d_factory_->CreateHwndRenderTarget(props, hwnd_props,
                                                  rt_.GetAddressOf()))) {
    return false;
  }

  auto pal = theme::GetPalette(theme_name);
  active_theme_ = theme_name;
  auto mk = [&](D2D1_COLOR_F c, Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>& b) {
    rt_->CreateSolidColorBrush(c, b.GetAddressOf());
  };
  mk(pal.titlebar_bg, brush_titlebar_);
  mk(pal.toolbar_bg, brush_toolbar_);
  mk(pal.bm_bar_bg, brush_bm_bar_);
  mk(pal.tab_inactive, brush_tab_inactive_);
  mk(pal.tab_hover, brush_tab_hover_);
  mk(pal.address_pill, brush_address_pill_);
  mk(pal.btn_hover, brush_btn_hover_);
  mk(pal.close_hover, brush_close_hover_);
  mk(pal.border, brush_border_);
  mk(pal.accent, brush_accent_);
  mk(pal.accent2, brush_accent2_);
  mk(D2D1_COLOR_F{0.08f, 0.24f, 0.14f, 1.0f}, brush_shield_bg_);
  mk(pal.text_primary, brush_text_primary_);
  mk(pal.text_secondary, brush_text_secondary_);
  mk(pal.text_muted, brush_text_muted_);
  return true;
}

void ChromeRenderer::ApplyThemeColors(const std::string& theme_name) {
  active_theme_ = theme_name;
  auto pal = theme::GetPalette(theme_name);
  if (brush_titlebar_) brush_titlebar_->SetColor(pal.titlebar_bg);
  if (brush_toolbar_) brush_toolbar_->SetColor(pal.toolbar_bg);
  if (brush_bm_bar_) brush_bm_bar_->SetColor(pal.bm_bar_bg);
  if (brush_tab_inactive_) brush_tab_inactive_->SetColor(pal.tab_inactive);
  if (brush_tab_hover_) brush_tab_hover_->SetColor(pal.tab_hover);
  if (brush_address_pill_) brush_address_pill_->SetColor(pal.address_pill);
  if (brush_btn_hover_) brush_btn_hover_->SetColor(pal.btn_hover);
  if (brush_close_hover_) brush_close_hover_->SetColor(pal.close_hover);
  if (brush_border_) brush_border_->SetColor(pal.border);
  if (brush_accent_) brush_accent_->SetColor(pal.accent);
  if (brush_accent2_) brush_accent2_->SetColor(pal.accent2);
  if (brush_text_primary_) brush_text_primary_->SetColor(pal.text_primary);
  if (brush_text_secondary_) brush_text_secondary_->SetColor(pal.text_secondary);
  if (brush_text_muted_) brush_text_muted_->SetColor(pal.text_muted);
}

void ChromeRenderer::DiscardDeviceResources() {
  brush_titlebar_.Reset();
  brush_toolbar_.Reset();
  brush_bm_bar_.Reset();
  brush_tab_inactive_.Reset();
  brush_tab_hover_.Reset();
  brush_address_pill_.Reset();
  brush_btn_hover_.Reset();
  brush_close_hover_.Reset();
  brush_border_.Reset();
  brush_accent_.Reset();
  brush_accent2_.Reset();
  brush_shield_bg_.Reset();
  brush_text_primary_.Reset();
  brush_text_secondary_.Reset();
  brush_text_muted_.Reset();
  rt_.Reset();
}

void ChromeRenderer::Resize(UINT pixel_width, UINT pixel_height, float dpi) {
  dpi_ = dpi > 0.0f ? dpi : 96.0f;
  const float scale = dpi_ / 96.0f;
  width_dip_ = pixel_width / scale;
  height_dip_ = pixel_height / scale;
  if (rt_) {
    rt_->SetDpi(dpi_, dpi_);
    rt_->Resize(D2D1::SizeU(std::max<UINT>(1, pixel_width),
                            std::max<UINT>(1, pixel_height)));
  }
}

float ChromeRenderer::GetChromeHeightDip(bool fullscreen,
                                         bool show_bookmarks_bar) const {
  if (fullscreen) return 0.0f;
  return theme::kTabStripHeightDip + theme::kToolbarHeightDip +
         (show_bookmarks_bar ? theme::kBookmarksBarHeightDip : 0.0f);
}

void ChromeRenderer::ComputeLayout(const ChromeState& state) const {
  const float w = width_dip_;
  const float tab_h = theme::kTabStripHeightDip;
  const float tb_top = tab_h;
  const float tb_h = theme::kToolbarHeightDip;
  const float btn_sz = theme::kToolbarBtnSizeDip;
  const float tb_cy = tb_top + (tb_h - btn_sz) * 0.5f;

  btn_close_rect_ = {w - theme::kWindowBtnWidthDip, 0.0f, w, tab_h};
  btn_max_rect_ = {btn_close_rect_.left - theme::kWindowBtnWidthDip, 0.0f,
                   btn_close_rect_.left, tab_h};
  btn_min_rect_ = {btn_max_rect_.left - theme::kWindowBtnWidthDip, 0.0f,
                   btn_max_rect_.left, tab_h};

  const float tabs_left = 8.0f;
  const float new_tab_w = 28.0f;
  const float tabs_max_right = btn_min_rect_.left - 44.0f - new_tab_w;
  const size_t n = state.tabs.size();

  tab_rects_.clear();
  tab_close_rects_.clear();
  tab_rects_.reserve(n);
  tab_close_rects_.reserve(n);

  float tab_w = theme::kTabMaxWidthDip;
  if (n > 0) {
    const float avail = std::max(40.0f, tabs_max_right - tabs_left);
    const float total_gaps = theme::kTabGapDip * static_cast<float>(n - 1);
    tab_w = std::clamp((avail - total_gaps) / static_cast<float>(n),
                       theme::kTabMinWidthDip, theme::kTabMaxWidthDip);
  }

  float x = tabs_left;
  for (size_t i = 0; i < n; ++i) {
    D2D1_RECT_F tr{x, 5.0f, x + tab_w, tab_h};
    tab_rects_.push_back(tr);
    tab_close_rects_.push_back({tr.right - 22.0f, tr.top + 6.0f,
                                tr.right - 6.0f, tr.bottom - 6.0f});
    x += tab_w + theme::kTabGapDip;
  }
  new_tab_rect_ = {x + 4.0f, 6.0f, x + 4.0f + new_tab_w, tab_h - 4.0f};

  // Left nav buttons
  btn_back_rect_ = {8.0f, tb_cy, 8.0f + btn_sz, tb_cy + btn_sz};
  btn_fwd_rect_ = {btn_back_rect_.right + 2.0f, tb_cy,
                   btn_back_rect_.right + 2.0f + btn_sz, tb_cy + btn_sz};
  btn_reload_rect_ = {btn_fwd_rect_.right + 2.0f, tb_cy,
                      btn_fwd_rect_.right + 2.0f + btn_sz, tb_cy + btn_sz};

  // Right toolbar buttons (right-to-left)
  float rx = w - 8.0f;
  auto place_right = [&](D2D1_RECT_F& r, float bw = theme::kToolbarBtnSizeDip) {
    r = {rx - bw, tb_cy, rx, tb_cy + btn_sz};
    rx = r.left - 3.0f;
  };
  place_right(btn_fullscreen_rect_);
  place_right(btn_settings_rect_);
  place_right(btn_updates_rect_);
  place_right(btn_history_rect_);
  place_right(btn_downloads_rect_);
  place_right(btn_shields_rect_, 56.0f);
  place_right(btn_ram_rect_, 62.0f);
  place_right(btn_multi_rect_);
  place_right(btn_dark_rect_);
  place_right(btn_pip_rect_);
  place_right(btn_bookmark_rect_);
  place_right(btn_copy_url_rect_);

  const float pill_left = btn_reload_rect_.right + 8.0f;
  const float pill_right = std::max(pill_left + 80.0f, rx - 4.0f);
  address_pill_rect_ = {pill_left, tb_top + 6.0f, pill_right,
                        tb_top + tb_h - 6.0f};

  // Bookmarks bar
  bm_rects_.clear();
  if (state.show_bookmarks_bar) {
    const float bm_top = tb_top + tb_h;
    float bx = 10.0f;
    for (const auto& bm : state.bookmarks) {
      const float est_w =
          std::clamp(static_cast<float>(bm.title.size()) * 7.0f + 18.0f,
                     48.0f, 148.0f);
      if (bx + est_w > w - 10.0f) break;
      bm_rects_.push_back({bx, bm_top + 3.0f, bx + est_w,
                           bm_top + theme::kBookmarksBarHeightDip - 3.0f});
      bx += est_w + 4.0f;
    }
  }
}

D2D1_RECT_F ChromeRenderer::GetAddressEditDipRect() const {
  return {address_pill_rect_.left + 12.0f, address_pill_rect_.top + 5.0f,
          address_pill_rect_.right - 10.0f, address_pill_rect_.bottom - 5.0f};
}

ChromeHitResult ChromeRenderer::HitTest(float x,
                                        float y,
                                        const ChromeState& state) const {
  if (state.is_fullscreen) return {};
  ComputeLayout(state);

  if (y < theme::kTabStripHeightDip) {
    if (Contains(btn_close_rect_, x, y)) return {ChromeHitZone::BtnClose, -1};
    if (Contains(btn_max_rect_, x, y)) return {ChromeHitZone::BtnMaximize, -1};
    if (Contains(btn_min_rect_, x, y)) return {ChromeHitZone::BtnMinimize, -1};
    if (Contains(new_tab_rect_, x, y)) return {ChromeHitZone::NewTab, -1};
    for (size_t i = 0; i < tab_rects_.size(); ++i) {
      if (Contains(tab_close_rects_[i], x, y))
        return {ChromeHitZone::TabClose, static_cast<int>(i)};
      if (Contains(tab_rects_[i], x, y))
        return {ChromeHitZone::Tab, static_cast<int>(i)};
    }
    return {ChromeHitZone::Caption, -1};
  }

  const float tb_bottom = theme::kTabStripHeightDip + theme::kToolbarHeightDip;
  if (y < tb_bottom) {
    if (Contains(btn_back_rect_, x, y)) return {ChromeHitZone::BtnBack, -1};
    if (Contains(btn_fwd_rect_, x, y)) return {ChromeHitZone::BtnForward, -1};
    if (Contains(btn_reload_rect_, x, y)) return {ChromeHitZone::BtnReload, -1};
    if (Contains(btn_copy_url_rect_, x, y)) return {ChromeHitZone::BtnCopyUrl, -1};
    if (Contains(btn_bookmark_rect_, x, y)) return {ChromeHitZone::BtnBookmark, -1};
    if (Contains(btn_pip_rect_, x, y)) return {ChromeHitZone::BtnPip, -1};
    if (Contains(btn_dark_rect_, x, y)) return {ChromeHitZone::BtnForceDark, -1};
    if (Contains(btn_multi_rect_, x, y)) return {ChromeHitZone::BtnMultistream, -1};
    if (Contains(btn_ram_rect_, x, y)) return {ChromeHitZone::BtnRamPill, -1};
    if (Contains(btn_shields_rect_, x, y)) return {ChromeHitZone::BtnShields, -1};
    if (Contains(btn_downloads_rect_, x, y)) return {ChromeHitZone::BtnDownloads, -1};
    if (Contains(btn_history_rect_, x, y)) return {ChromeHitZone::BtnHistory, -1};
    if (Contains(btn_updates_rect_, x, y)) return {ChromeHitZone::BtnUpdates, -1};
    if (Contains(btn_settings_rect_, x, y)) return {ChromeHitZone::BtnSettings, -1};
    if (Contains(btn_fullscreen_rect_, x, y)) return {ChromeHitZone::BtnFullscreen, -1};
    if (Contains(address_pill_rect_, x, y)) return {ChromeHitZone::AddressBar, -1};
    return {};
  }

  if (state.show_bookmarks_bar &&
      y < tb_bottom + theme::kBookmarksBarHeightDip) {
    for (size_t i = 0; i < bm_rects_.size(); ++i) {
      if (Contains(bm_rects_[i], x, y))
        return {ChromeHitZone::BookmarkItem, static_cast<int>(i)};
    }
  }
  return {};
}

void ChromeRenderer::DrawGlyph(const wchar_t* glyph,
                               const D2D1_RECT_F& rect,
                               ID2D1SolidColorBrush* brush) {
  if (!text_format_icon_ || !brush) return;
  rt_->DrawText(glyph, static_cast<UINT32>(wcslen(glyph)),
                text_format_icon_.Get(), rect, brush);
}

void ChromeRenderer::Render(const ChromeState& state) {
  if (state.is_fullscreen || !EnsureDeviceResources(state.theme_name)) return;
  ComputeLayout(state);

  rt_->BeginDraw();
  rt_->Clear(theme::GetPalette(state.theme_name).titlebar_bg);

  DrawTabStrip(state);
  DrawWindowButtons(state);
  DrawToolbar(state);
  if (state.show_bookmarks_bar) DrawBookmarksBar(state);

  const float bottom = GetChromeHeightDip(false, state.show_bookmarks_bar);
  rt_->DrawLine({0.0f, bottom - 0.5f}, {width_dip_, bottom - 0.5f},
                brush_border_.Get(), 1.0f);

  if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
    DiscardDeviceResources();
  }
}

void ChromeRenderer::DrawTabStrip(const ChromeState& state) {
  for (size_t i = 0; i < state.tabs.size() && i < tab_rects_.size(); ++i) {
    const auto& tab = state.tabs[i];
    const auto& r = tab_rects_[i];
    const bool hovered =
        (state.hover.zone == ChromeHitZone::Tab ||
         state.hover.zone == ChromeHitZone::TabClose) &&
        state.hover.index == static_cast<int>(i);

    ID2D1SolidColorBrush* fill =
        tab.is_active ? brush_toolbar_.Get()
                      : (hovered ? brush_tab_hover_.Get()
                                 : brush_tab_inactive_.Get());
    D2D1_ROUNDED_RECT rr =
        D2D1::RoundedRect(r, theme::kTabCornerRadiusDip, theme::kTabCornerRadiusDip);
    rt_->FillRoundedRectangle(rr, fill);
    if (tab.is_active) {
      rt_->FillRectangle({r.left, r.bottom - 8.0f, r.right, r.bottom}, fill);
      rt_->FillRectangle({r.left + 10.0f, r.top, r.right - 10.0f, r.top + 2.0f},
                         brush_accent_.Get());
    }

    D2D1_RECT_F title_rc{r.left + 10.0f, r.top, r.right - 24.0f, r.bottom};
    std::wstring label;
    if (tab.is_muted) label += L"[M] ";
    else if (tab.is_playing_audio) label += L"\x266A ";
    if (tab.is_sleeping) label += L"[Z] ";
    label += tab.title.empty() ? L"New Tab" : tab.title;

    ID2D1SolidColorBrush* tb =
        tab.is_active ? brush_text_primary_.Get()
                      : (tab.is_sleeping ? brush_text_muted_.Get()
                                         : brush_text_secondary_.Get());
    rt_->DrawText(label.c_str(), static_cast<UINT32>(label.size()),
                  text_format_tab_.Get(), title_rc, tb);

    const bool chov = (state.hover.zone == ChromeHitZone::TabClose &&
                       state.hover.index == static_cast<int>(i));
    if (chov) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(tab_close_rects_[i], 4.0f, 4.0f),
                                brush_btn_hover_.Get());
    }
    DrawGlyph(L"\x00D7", tab_close_rects_[i],
              chov ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  }

  if (state.hover.zone == ChromeHitZone::NewTab) {
    rt_->FillRoundedRectangle(D2D1::RoundedRect(new_tab_rect_, 6.0f, 6.0f),
                              brush_btn_hover_.Get());
  }
  DrawGlyph(L"+", new_tab_rect_, brush_text_secondary_.Get());
}

void ChromeRenderer::DrawWindowButtons(const ChromeState& state) {
  auto draw_btn = [&](const D2D1_RECT_F& r, const wchar_t* g, ChromeHitZone z,
                      bool is_close) {
    const bool hov = (state.hover.zone == z);
    if (hov) {
      rt_->FillRectangle(r, is_close ? brush_close_hover_.Get()
                                     : brush_btn_hover_.Get());
    }
    DrawGlyph(g, r,
              hov ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  };
  draw_btn(btn_min_rect_, L"\x2013", ChromeHitZone::BtnMinimize, false);
  draw_btn(btn_max_rect_, state.is_maximized ? L"\x2752" : L"\x25A1",
           ChromeHitZone::BtnMaximize, false);
  draw_btn(btn_close_rect_, L"\x00D7", ChromeHitZone::BtnClose, true);
}

void ChromeRenderer::DrawToolbar(const ChromeState& state) {
  const float top = theme::kTabStripHeightDip;
  rt_->FillRectangle({0.0f, top, width_dip_, top + theme::kToolbarHeightDip},
                     brush_toolbar_.Get());

  auto draw_tb = [&](const D2D1_RECT_F& r, const wchar_t* g, ChromeHitZone z,
                     bool enabled, bool highlight = false, bool dot = false) {
    const bool hov = enabled && (state.hover.zone == z);
    if (hov) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f),
                                brush_btn_hover_.Get());
    }
    ID2D1SolidColorBrush* br =
        !enabled ? brush_text_muted_.Get()
                 : (highlight ? brush_accent_.Get()
                              : (hov ? brush_text_primary_.Get()
                                     : brush_text_secondary_.Get()));
    DrawGlyph(g, r, br);
    if (dot) {
      rt_->FillEllipse(D2D1::Ellipse({r.right - 6.0f, r.top + 6.0f}, 3.0f, 3.0f),
                       brush_accent2_.Get());
    }
  };

  draw_tb(btn_back_rect_, L"\x2190", ChromeHitZone::BtnBack, state.can_go_back);
  draw_tb(btn_fwd_rect_, L"\x2192", ChromeHitZone::BtnForward, state.can_go_forward);
  draw_tb(btn_reload_rect_, state.active_is_loading ? L"\x00D7" : L"\x21BB",
          ChromeHitZone::BtnReload, true);

  D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(address_pill_rect_, 14.0f, 14.0f);
  rt_->FillRoundedRectangle(pill, brush_address_pill_.Get());
  rt_->DrawRoundedRectangle(
      pill, state.address_focused ? brush_accent_.Get() : brush_border_.Get(),
      state.address_focused ? 1.5f : 1.0f);

  draw_tb(btn_copy_url_rect_, L"\x2398", ChromeHitZone::BtnCopyUrl, true);
  draw_tb(btn_bookmark_rect_, state.active_is_bookmarked ? L"\x2605" : L"\x2606",
          ChromeHitZone::BtnBookmark, true, state.active_is_bookmarked);
  draw_tb(btn_pip_rect_, L"\x29C9", ChromeHitZone::BtnPip, true);
  draw_tb(btn_dark_rect_, L"\x263E", ChromeHitZone::BtnForceDark, true,
          state.active_force_dark);
  draw_tb(btn_multi_rect_, L"\x229E", ChromeHitZone::BtnMultistream, true);

  // Live RAM pill
  {
    const bool hov = (state.hover.zone == ChromeHitZone::BtnRamPill);
    D2D1_ROUNDED_RECT pr = D2D1::RoundedRect(btn_ram_rect_, 8.0f, 8.0f);
    rt_->FillRoundedRectangle(pr, hov ? brush_btn_hover_.Get() : brush_address_pill_.Get());
    rt_->DrawRoundedRectangle(pr, brush_border_.Get(), 1.0f);
    std::wstring txt = state.ram_mb > 0 ? (std::to_wstring(state.ram_mb) + L" MB") : L"-- MB";
    rt_->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()),
                  text_format_pill_.Get(), btn_ram_rect_,
                  brush_text_secondary_.Get());
  }

  // Green Adblock Shield counter pill
  {
    const bool hov = (state.hover.zone == ChromeHitZone::BtnShields);
    D2D1_ROUNDED_RECT sr = D2D1::RoundedRect(btn_shields_rect_, 8.0f, 8.0f);
    rt_->FillRoundedRectangle(
        sr, state.adblock_enabled ? (hov ? brush_btn_hover_.Get() : brush_shield_bg_.Get())
                                  : brush_address_pill_.Get());
    rt_->DrawRoundedRectangle(
        sr, state.adblock_enabled ? brush_accent2_.Get() : brush_border_.Get(), 1.0f);
    std::wstring txt = L"S " + std::to_wstring(state.ads_blocked);
    rt_->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()),
                  text_format_pill_.Get(), btn_shields_rect_,
                  state.adblock_enabled ? brush_accent2_.Get() : brush_text_muted_.Get());
  }

  draw_tb(btn_downloads_rect_, L"\x2193", ChromeHitZone::BtnDownloads, true,
          false, state.has_active_downloads);
  draw_tb(btn_history_rect_, L"\x25F7", ChromeHitZone::BtnHistory, true);
  draw_tb(btn_updates_rect_, L"\x2191", ChromeHitZone::BtnUpdates, true,
          state.has_update_available, state.has_update_available);
  draw_tb(btn_settings_rect_, L"\x2699", ChromeHitZone::BtnSettings, true);
  draw_tb(btn_fullscreen_rect_, L"\x26F6", ChromeHitZone::BtnFullscreen, true);
}

void ChromeRenderer::DrawBookmarksBar(const ChromeState& state) {
  const float top = theme::kTabStripHeightDip + theme::kToolbarHeightDip;
  rt_->FillRectangle(
      {0.0f, top, width_dip_, top + theme::kBookmarksBarHeightDip},
      brush_bm_bar_.Get());

  for (size_t i = 0; i < state.bookmarks.size() && i < bm_rects_.size(); ++i) {
    const auto& r = bm_rects_[i];
    const bool hov = (state.hover.zone == ChromeHitZone::BookmarkItem &&
                      state.hover.index == static_cast<int>(i));
    if (hov) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 5.0f, 5.0f),
                                brush_btn_hover_.Get());
    }
    D2D1_RECT_F tr{r.left + 8.0f, r.top, r.right - 8.0f, r.bottom};
    rt_->DrawText(state.bookmarks[i].title.c_str(),
                  static_cast<UINT32>(state.bookmarks[i].title.size()),
                  text_format_bm_.Get(), tr,
                  hov ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  }
}

}  // namespace zerg
