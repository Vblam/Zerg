#include "ui/chrome_renderer.h"

#include <algorithm>
#include "ui/theme.h"

namespace zerg {

namespace {

bool PtInDipRect(float x, float y, const D2D1_RECT_F& r) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

}  // namespace

ChromeRenderer::~ChromeRenderer() {
  DiscardDeviceResources();
}

bool ChromeRenderer::Initialize(HWND hwnd) {
  hwnd_ = hwnd;

  HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                 d2d_factory_.GetAddressOf());
  if (FAILED(hr)) return false;

  hr = DWriteCreateFactory(
      DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
      reinterpret_cast<IUnknown**>(dwrite_factory_.GetAddressOf()));
  if (FAILED(hr)) return false;

  auto make_fmt = [&](float size, DWRITE_FONT_WEIGHT weight,
                      Microsoft::WRL::ComPtr<IDWriteTextFormat>& out) {
    HRESULT r = dwrite_factory_->CreateTextFormat(
        L"Segoe UI Variable Text", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", out.GetAddressOf());
    if (FAILED(r)) {
      r = dwrite_factory_->CreateTextFormat(
          L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
          DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", out.GetAddressOf());
    }
    return SUCCEEDED(r);
  };

  if (!make_fmt(12.5f, DWRITE_FONT_WEIGHT_NORMAL, text_format_tab_)) return false;
  text_format_tab_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  text_format_tab_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  DWRITE_TRIMMING trimming{};
  trimming.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
  Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
  if (SUCCEEDED(dwrite_factory_->CreateEllipsisTrimmingSign(
          text_format_tab_.Get(), ellipsis.GetAddressOf()))) {
    text_format_tab_->SetTrimming(&trimming, ellipsis.Get());
  }

  if (!make_fmt(11.5f, DWRITE_FONT_WEIGHT_NORMAL, text_format_bm_)) return false;
  text_format_bm_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  text_format_bm_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
  text_format_bm_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

  if (!make_fmt(13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_format_icon_)) return false;
  text_format_icon_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
  text_format_icon_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

  return true;
}

bool ChromeRenderer::EnsureDeviceResources() {
  if (rt_) return true;
  if (!hwnd_ || !d2d_factory_) return false;

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  const UINT w = std::max<UINT>(1, static_cast<UINT>(rc.right - rc.left));
  const UINT h = std::max<UINT>(1, static_cast<UINT>(rc.bottom - rc.top));

  D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_DEFAULT,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
      dpi_, dpi_);

  D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props =
      D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(w, h),
                                       D2D1_PRESENT_OPTIONS_NONE);

  HRESULT hr = d2d_factory_->CreateHwndRenderTarget(props, hwnd_props,
                                                    rt_.GetAddressOf());
  if (FAILED(hr)) return false;

  rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);

  auto make_brush = [&](D2D1_COLOR_F c,
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>& out) {
    return SUCCEEDED(rt_->CreateSolidColorBrush(c, out.GetAddressOf()));
  };

  return make_brush(theme::kBgTitlebar, brush_titlebar_) &&
         make_brush(theme::kBgToolbar, brush_toolbar_) &&
         make_brush(theme::kBgBookmarksBar, brush_bm_bar_) &&
         make_brush(theme::kBgTabInactive, brush_tab_inactive_) &&
         make_brush(theme::kBgTabHover, brush_tab_hover_) &&
         make_brush(theme::kBgAddressPill, brush_address_pill_) &&
         make_brush(theme::kBgButtonHover, brush_btn_hover_) &&
         make_brush(theme::kBgCloseHover, brush_close_hover_) &&
         make_brush(theme::kBorderSubtle, brush_border_) &&
         make_brush(theme::kAccent, brush_accent_) &&
         make_brush(theme::kTextPrimary, brush_text_primary_) &&
         make_brush(theme::kTextSecondary, brush_text_secondary_) &&
         make_brush(theme::kTextMuted, brush_text_muted_);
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
  brush_text_primary_.Reset();
  brush_text_secondary_.Reset();
  brush_text_muted_.Reset();
  rt_.Reset();
}

void ChromeRenderer::Resize(UINT pixel_width, UINT pixel_height, float dpi) {
  dpi_ = dpi > 0.0f ? dpi : 96.0f;
  const float scale = dpi_ / 96.0f;
  width_dip_ = static_cast<float>(pixel_width) / scale;
  height_dip_ = static_cast<float>(pixel_height) / scale;

  if (rt_) {
    rt_->SetDpi(dpi_, dpi_);
    const UINT w = std::max<UINT>(1, pixel_width);
    const UINT h = std::max<UINT>(1, pixel_height);
    if (FAILED(rt_->Resize(D2D1::SizeU(w, h)))) {
      DiscardDeviceResources();
    }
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
  const float ts_h = theme::kTabStripHeightDip;
  const float tb_y = ts_h;
  const float tb_h = theme::kToolbarHeightDip;

  const float bw = theme::kWinBtnWidthDip;
  btn_close_rect_ = D2D1::RectF(w - bw, 0.0f, w, ts_h);
  btn_max_rect_   = D2D1::RectF(w - bw * 2.0f, 0.0f, w - bw, ts_h);
  btn_min_rect_   = D2D1::RectF(w - bw * 3.0f, 0.0f, w - bw * 2.0f, ts_h);

  tab_rects_.clear();
  tab_close_rects_.clear();
  const size_t n = state.tabs.size();
  const float right_reserve = bw * 3.0f + theme::kNewTabBtnSizeDip + 48.0f;
  const float avail_w = std::max(0.0f, w - theme::kTabPadLeftDip - right_reserve);
  float tab_w = theme::kTabMaxWidthDip;
  if (n > 0) {
    const float per = (avail_w - theme::kTabGapDip * static_cast<float>(n - 1)) /
                      static_cast<float>(n);
    tab_w = std::clamp(per, theme::kTabMinWidthDip, theme::kTabMaxWidthDip);
  }

  float x = theme::kTabPadLeftDip;
  for (size_t i = 0; i < n; ++i) {
    D2D1_RECT_F tr = D2D1::RectF(x, theme::kTabTopMarginDip, x + tab_w, ts_h);
    tab_rects_.push_back(tr);
    const float csize = 18.0f;
    const float cy = (tr.top + tr.bottom - csize) * 0.5f;
    tab_close_rects_.push_back(
        D2D1::RectF(tr.right - csize - 7.0f, cy, tr.right - 7.0f, cy + csize));
    x += tab_w + theme::kTabGapDip;
  }

  const float nt_y = (ts_h - theme::kNewTabBtnSizeDip) * 0.5f + 1.0f;
  new_tab_rect_ = D2D1::RectF(x + 2.0f, nt_y,
                              x + 2.0f + theme::kNewTabBtnSizeDip,
                              nt_y + theme::kNewTabBtnSizeDip);

  // Left navigation buttons
  const float btn_y = tb_y + (tb_h - theme::kNavBtnSizeDip) * 0.5f;
  const float bsz = theme::kNavBtnSizeDip;
  const float bgap = theme::kNavBtnGapDip;
  float tx = theme::kToolbarPadXDip;
  btn_back_rect_ = D2D1::RectF(tx, btn_y, tx + bsz, btn_y + bsz);
  tx += bsz + bgap;
  btn_fwd_rect_ = D2D1::RectF(tx, btn_y, tx + bsz, btn_y + bsz);
  tx += bsz + bgap;
  btn_reload_rect_ = D2D1::RectF(tx, btn_y, tx + bsz, btn_y + bsz);
  tx += bsz + 10.0f;

  // Right utility buttons (right-to-left: Fullscreen, Settings, Updates, History, Downloads, Bookmark)
  float rx = w - theme::kToolbarPadXDip;
  auto take_right = [&]() {
    D2D1_RECT_F r = D2D1::RectF(rx - bsz, btn_y, rx, btn_y + bsz);
    rx -= (bsz + bgap);
    return r;
  };
  btn_fullscreen_rect_ = take_right();
  btn_settings_rect_   = take_right();
  btn_updates_rect_    = take_right();
  btn_history_rect_    = take_right();
  btn_downloads_rect_  = take_right();
  btn_bookmark_rect_   = take_right();

  const float pill_y = tb_y + (tb_h - theme::kAddressHeightDip) * 0.5f;
  const float pill_right = std::max(tx + 80.0f, rx - 6.0f);
  address_pill_rect_ = D2D1::RectF(tx, pill_y, pill_right,
                                   pill_y + theme::kAddressHeightDip);

  // Bookmarks bar layout
  bm_rects_.clear();
  if (state.show_bookmarks_bar) {
    const float bm_y = ts_h + tb_h + 3.0f;
    const float bm_h = theme::kBookmarksBarHeightDip - 6.0f;
    float bx = theme::kToolbarPadXDip;
    for (const auto& bm : state.bookmarks) {
      const float est_w = std::clamp(
          static_cast<float>(bm.title.size()) * 7.2f + 22.0f, 54.0f, 150.0f);
      if (bx + est_w > w - 12.0f) break;
      bm_rects_.push_back(D2D1::RectF(bx, bm_y, bx + est_w, bm_y + bm_h));
      bx += est_w + 6.0f;
    }
  }
}

D2D1_RECT_F ChromeRenderer::GetAddressEditDipRect() const {
  return D2D1::RectF(address_pill_rect_.left + 12.0f,
                     address_pill_rect_.top + 5.0f,
                     address_pill_rect_.right - 12.0f,
                     address_pill_rect_.bottom - 4.0f);
}

ChromeHitResult ChromeRenderer::HitTest(float dip_x,
                                        float dip_y,
                                        const ChromeState& state) const {
  const float total_h =
      GetChromeHeightDip(state.is_fullscreen, state.show_bookmarks_bar);
  if (state.is_fullscreen || dip_y >= total_h) {
    return {};
  }
  ComputeLayout(state);

  if (PtInDipRect(dip_x, dip_y, btn_close_rect_)) return {ChromeHitZone::BtnClose, -1};
  if (PtInDipRect(dip_x, dip_y, btn_max_rect_))   return {ChromeHitZone::BtnMaximize, -1};
  if (PtInDipRect(dip_x, dip_y, btn_min_rect_))   return {ChromeHitZone::BtnMinimize, -1};

  for (size_t i = 0; i < tab_rects_.size(); ++i) {
    if (PtInDipRect(dip_x, dip_y, tab_close_rects_[i])) {
      return {ChromeHitZone::TabClose, static_cast<int>(i)};
    }
    if (PtInDipRect(dip_x, dip_y, tab_rects_[i])) {
      return {ChromeHitZone::Tab, static_cast<int>(i)};
    }
  }
  if (PtInDipRect(dip_x, dip_y, new_tab_rect_)) return {ChromeHitZone::NewTab, -1};
  if (dip_y < theme::kTabStripHeightDip) return {ChromeHitZone::Caption, -1};

  if (PtInDipRect(dip_x, dip_y, btn_back_rect_))       return {ChromeHitZone::BtnBack, -1};
  if (PtInDipRect(dip_x, dip_y, btn_fwd_rect_))        return {ChromeHitZone::BtnForward, -1};
  if (PtInDipRect(dip_x, dip_y, btn_reload_rect_))     return {ChromeHitZone::BtnReload, -1};
  if (PtInDipRect(dip_x, dip_y, btn_bookmark_rect_))   return {ChromeHitZone::BtnBookmark, -1};
  if (PtInDipRect(dip_x, dip_y, btn_downloads_rect_))  return {ChromeHitZone::BtnDownloads, -1};
  if (PtInDipRect(dip_x, dip_y, btn_history_rect_))    return {ChromeHitZone::BtnHistory, -1};
  if (PtInDipRect(dip_x, dip_y, btn_updates_rect_))    return {ChromeHitZone::BtnUpdates, -1};
  if (PtInDipRect(dip_x, dip_y, btn_settings_rect_))   return {ChromeHitZone::BtnSettings, -1};
  if (PtInDipRect(dip_x, dip_y, btn_fullscreen_rect_)) return {ChromeHitZone::BtnFullscreen, -1};
  if (PtInDipRect(dip_x, dip_y, address_pill_rect_))   return {ChromeHitZone::AddressBar, -1};

  for (size_t i = 0; i < bm_rects_.size(); ++i) {
    if (PtInDipRect(dip_x, dip_y, bm_rects_[i])) {
      return {ChromeHitZone::BookmarkItem, static_cast<int>(i)};
    }
  }
  return {ChromeHitZone::None, -1};
}

void ChromeRenderer::Render(const ChromeState& state) {
  if (state.is_fullscreen) return;
  if (!EnsureDeviceResources()) return;

  ComputeLayout(state);

  rt_->BeginDraw();
  rt_->Clear(theme::kBgTitlebar);

  DrawTabStrip(state);
  DrawWindowButtons(state);
  DrawToolbar(state);
  if (state.show_bookmarks_bar) {
    DrawBookmarksBar(state);
  }

  const HRESULT hr = rt_->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    DiscardDeviceResources();
  }
}

void ChromeRenderer::DrawTabStrip(const ChromeState& state) {
  for (size_t i = 0; i < state.tabs.size() && i < tab_rects_.size(); ++i) {
    const auto& tab = state.tabs[i];
    const auto& tr = tab_rects_[i];
    const bool hovered =
        (state.hover.zone == ChromeHitZone::Tab ||
         state.hover.zone == ChromeHitZone::TabClose) &&
        state.hover.index == static_cast<int>(i);

    ID2D1SolidColorBrush* bg = brush_tab_inactive_.Get();
    if (tab.is_active) bg = brush_toolbar_.Get();
    else if (hovered) bg = brush_tab_hover_.Get();

    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
        D2D1::RectF(tr.left, tr.top, tr.right, tr.bottom + 6.0f), 7.0f, 7.0f);
    rt_->PushAxisAlignedClip(tr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt_->FillRoundedRectangle(rr, bg);

    if (tab.is_active) {
      D2D1_RECT_F bar = D2D1::RectF(tr.left + 10.0f, tr.top,
                                    tr.right - 10.0f, tr.top + 2.0f);
      rt_->FillRectangle(bar, brush_accent_.Get());
    }
    rt_->PopAxisAlignedClip();

    std::wstring title = tab.title.empty() ? L"New Tab" : tab.title;
    if (tab.is_sleeping) title = L"[zZ] " + title;
    D2D1_RECT_F text_rc =
        D2D1::RectF(tr.left + 12.0f, tr.top, tab_close_rects_[i].left - 4.0f,
                    tr.bottom);
    ID2D1SolidColorBrush* fg = tab.is_active ? brush_text_primary_.Get()
                                             : (tab.is_sleeping ? brush_text_muted_.Get()
                                                                : brush_text_secondary_.Get());
    rt_->DrawText(title.c_str(), static_cast<UINT32>(title.size()),
                  text_format_tab_.Get(), text_rc, fg);

    const bool close_hover = state.hover.zone == ChromeHitZone::TabClose &&
                             state.hover.index == static_cast<int>(i);
    if (close_hover) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(tab_close_rects_[i], 4.0f, 4.0f),
                                brush_btn_hover_.Get());
    }
    DrawGlyph(L"\u00D7", tab_close_rects_[i],
              close_hover ? brush_text_primary_.Get() : brush_text_muted_.Get());
  }

  if (state.hover.zone == ChromeHitZone::NewTab) {
    rt_->FillRoundedRectangle(D2D1::RoundedRect(new_tab_rect_, 6.0f, 6.0f),
                              brush_btn_hover_.Get());
  }
  DrawGlyph(L"+", new_tab_rect_, brush_text_secondary_.Get());
}

void ChromeRenderer::DrawWindowButtons(const ChromeState& state) {
  auto draw_btn = [&](const D2D1_RECT_F& r, ChromeHitZone z,
                      const wchar_t* glyph, bool is_close) {
    const bool hovered = state.hover.zone == z;
    if (hovered) {
      rt_->FillRectangle(r, is_close ? brush_close_hover_.Get()
                                     : brush_btn_hover_.Get());
    }
    DrawGlyph(glyph, r,
              hovered ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  };

  draw_btn(btn_min_rect_, ChromeHitZone::BtnMinimize, L"\u2014", false);
  draw_btn(btn_max_rect_, ChromeHitZone::BtnMaximize,
           state.is_maximized ? L"\u2750" : L"\u25A1", false);
  draw_btn(btn_close_rect_, ChromeHitZone::BtnClose, L"\u2715", true);
}

void ChromeRenderer::DrawToolbar(const ChromeState& state) {
  const float tb_top = theme::kTabStripHeightDip;
  const float tb_bot = tb_top + theme::kToolbarHeightDip;
  rt_->FillRectangle(D2D1::RectF(0.0f, tb_top, width_dip_, tb_bot),
                     brush_toolbar_.Get());

  if (!state.show_bookmarks_bar) {
    rt_->DrawLine(D2D1::Point2F(0.0f, tb_bot - 0.5f),
                  D2D1::Point2F(width_dip_, tb_bot - 0.5f),
                  brush_border_.Get(), 1.0f);
  }

  auto draw_nav = [&](const D2D1_RECT_F& r, ChromeHitZone z,
                      const wchar_t* glyph, bool enabled,
                      bool accent_fg = false, bool badge = false) {
    if (enabled && state.hover.zone == z) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f),
                                brush_btn_hover_.Get());
    }
    ID2D1SolidColorBrush* fg = brush_text_muted_.Get();
    if (accent_fg) fg = brush_accent_.Get();
    else if (enabled) fg = brush_text_primary_.Get();
    DrawGlyph(glyph, r, fg);
    if (badge) {
      rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.right - 6.0f, r.top + 6.0f),
                                     3.0f, 3.0f),
                       brush_accent_.Get());
    }
  };

  draw_nav(btn_back_rect_, ChromeHitZone::BtnBack, L"\u2190", state.can_go_back);
  draw_nav(btn_fwd_rect_, ChromeHitZone::BtnForward, L"\u2192", state.can_go_forward);
  draw_nav(btn_reload_rect_, ChromeHitZone::BtnReload,
           state.active_is_loading ? L"\u2715" : L"\u21BB", true);

  draw_nav(btn_bookmark_rect_, ChromeHitZone::BtnBookmark,
           state.active_is_bookmarked ? L"\u2605" : L"\u2606", true,
           state.active_is_bookmarked);
  draw_nav(btn_downloads_rect_, ChromeHitZone::BtnDownloads, L"\u2193", true,
           false, state.has_active_downloads);
  draw_nav(btn_history_rect_, ChromeHitZone::BtnHistory, L"\u25F7", true);
  draw_nav(btn_updates_rect_, ChromeHitZone::BtnUpdates, L"\u2191", true,
           state.has_update_available, state.has_update_available);
  draw_nav(btn_settings_rect_, ChromeHitZone::BtnSettings, L"\u2699", true);
  draw_nav(btn_fullscreen_rect_, ChromeHitZone::BtnFullscreen, L"\u26F6", true);

  D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(address_pill_rect_, 14.0f, 14.0f);
  rt_->FillRoundedRectangle(pill, brush_address_pill_.Get());
  rt_->DrawRoundedRectangle(
      pill, state.address_focused ? brush_accent_.Get() : brush_border_.Get(),
      state.address_focused ? 1.5f : 1.0f);
}

void ChromeRenderer::DrawBookmarksBar(const ChromeState& state) {
  const float top = theme::kTabStripHeightDip + theme::kToolbarHeightDip;
  const float bot = top + theme::kBookmarksBarHeightDip;
  rt_->FillRectangle(D2D1::RectF(0.0f, top, width_dip_, bot), brush_bm_bar_.Get());
  rt_->DrawLine(D2D1::Point2F(0.0f, bot - 0.5f),
                D2D1::Point2F(width_dip_, bot - 0.5f),
                brush_border_.Get(), 1.0f);

  for (size_t i = 0; i < bm_rects_.size() && i < state.bookmarks.size(); ++i) {
    const bool hovered = state.hover.zone == ChromeHitZone::BookmarkItem &&
                         state.hover.index == static_cast<int>(i);
    if (hovered) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(bm_rects_[i], 6.0f, 6.0f),
                                brush_btn_hover_.Get());
    }
    const auto& title = state.bookmarks[i].title;
    rt_->DrawText(title.c_str(), static_cast<UINT32>(title.size()),
                  text_format_bm_.Get(), bm_rects_[i],
                  hovered ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  }
}

void ChromeRenderer::DrawGlyph(const wchar_t* glyph,
                               const D2D1_RECT_F& rect,
                               ID2D1SolidColorBrush* brush) {
  rt_->DrawText(glyph, static_cast<UINT32>(wcslen(glyph)),
                text_format_icon_.Get(), rect, brush);
}

}  // namespace zerg
