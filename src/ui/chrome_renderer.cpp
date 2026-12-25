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

  hr = dwrite_factory_->CreateTextFormat(
      L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
      DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-us",
      text_format_tab_.GetAddressOf());
  if (FAILED(hr)) {
    hr = dwrite_factory_->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-us",
        text_format_tab_.GetAddressOf());
    if (FAILED(hr)) return false;
  }
  text_format_tab_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  text_format_tab_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

  DWRITE_TRIMMING trimming{};
  trimming.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
  Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
  if (SUCCEEDED(dwrite_factory_->CreateEllipsisTrimmingSign(
          text_format_tab_.Get(), ellipsis.GetAddressOf()))) {
    text_format_tab_->SetTrimming(&trimming, ellipsis.Get());
  }

  hr = dwrite_factory_->CreateTextFormat(
      L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
      DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f, L"en-us",
      text_format_icon_.GetAddressOf());
  if (FAILED(hr)) return false;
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

float ChromeRenderer::GetChromeHeightDip(bool fullscreen) const {
  return fullscreen ? 0.0f : theme::kTotalChromeHeightDip;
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

  const float btn_y = tb_y + (tb_h - theme::kNavBtnSizeDip) * 0.5f;
  float tx = theme::kToolbarPadXDip;
  btn_back_rect_ = D2D1::RectF(tx, btn_y, tx + theme::kNavBtnSizeDip,
                               btn_y + theme::kNavBtnSizeDip);
  tx += theme::kNavBtnSizeDip + theme::kNavBtnGapDip;
  btn_fwd_rect_ = D2D1::RectF(tx, btn_y, tx + theme::kNavBtnSizeDip,
                              btn_y + theme::kNavBtnSizeDip);
  tx += theme::kNavBtnSizeDip + theme::kNavBtnGapDip;
  btn_reload_rect_ = D2D1::RectF(tx, btn_y, tx + theme::kNavBtnSizeDip,
                                 btn_y + theme::kNavBtnSizeDip);
  tx += theme::kNavBtnSizeDip + 10.0f;

  btn_fullscreen_rect_ = D2D1::RectF(
      w - theme::kToolbarPadXDip - theme::kNavBtnSizeDip, btn_y,
      w - theme::kToolbarPadXDip, btn_y + theme::kNavBtnSizeDip);

  const float pill_y = tb_y + (tb_h - theme::kAddressHeightDip) * 0.5f;
  const float pill_right = std::max(tx + 80.0f, btn_fullscreen_rect_.left - 10.0f);
  address_pill_rect_ = D2D1::RectF(tx, pill_y, pill_right,
                                   pill_y + theme::kAddressHeightDip);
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
  if (state.is_fullscreen || dip_y >= theme::kTotalChromeHeightDip) {
    return {};
  }
  ComputeLayout(state);

  if (PtInDipRect(dip_x, dip_y, btn_close_rect_)) {
    return {ChromeHitZone::BtnClose, -1};
  }
  if (PtInDipRect(dip_x, dip_y, btn_max_rect_)) {
    return {ChromeHitZone::BtnMaximize, -1};
  }
  if (PtInDipRect(dip_x, dip_y, btn_min_rect_)) {
    return {ChromeHitZone::BtnMinimize, -1};
  }

  for (size_t i = 0; i < tab_rects_.size(); ++i) {
    if (PtInDipRect(dip_x, dip_y, tab_close_rects_[i])) {
      return {ChromeHitZone::TabClose, static_cast<int>(i)};
    }
    if (PtInDipRect(dip_x, dip_y, tab_rects_[i])) {
      return {ChromeHitZone::Tab, static_cast<int>(i)};
    }
  }

  if (PtInDipRect(dip_x, dip_y, new_tab_rect_)) {
    return {ChromeHitZone::NewTab, -1};
  }

  if (dip_y < theme::kTabStripHeightDip) {
    return {ChromeHitZone::Caption, -1};
  }

  if (PtInDipRect(dip_x, dip_y, btn_back_rect_)) {
    return {ChromeHitZone::BtnBack, -1};
  }
  if (PtInDipRect(dip_x, dip_y, btn_fwd_rect_)) {
    return {ChromeHitZone::BtnForward, -1};
  }
  if (PtInDipRect(dip_x, dip_y, btn_reload_rect_)) {
    return {ChromeHitZone::BtnReload, -1};
  }
  if (PtInDipRect(dip_x, dip_y, btn_fullscreen_rect_)) {
    return {ChromeHitZone::BtnFullscreen, -1};
  }
  if (PtInDipRect(dip_x, dip_y, address_pill_rect_)) {
    return {ChromeHitZone::AddressBar, -1};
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
        state.hover.tab_index == static_cast<int>(i);

    ID2D1SolidColorBrush* bg = brush_tab_inactive_.Get();
    if (tab.is_active) {
      bg = brush_toolbar_.Get();
    } else if (hovered) {
      bg = brush_tab_hover_.Get();
    }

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

    const std::wstring& title = tab.title.empty() ? L"New Tab" : tab.title;
    D2D1_RECT_F text_rc =
        D2D1::RectF(tr.left + 12.0f, tr.top, tab_close_rects_[i].left - 4.0f,
                    tr.bottom);
    rt_->DrawText(title.c_str(), static_cast<UINT32>(title.size()),
                  text_format_tab_.Get(), text_rc,
                  tab.is_active ? brush_text_primary_.Get()
                                : brush_text_secondary_.Get());

    const bool close_hover = state.hover.zone == ChromeHitZone::TabClose &&
                             state.hover.tab_index == static_cast<int>(i);
    if (close_hover) {
      D2D1_ROUNDED_RECT cr = D2D1::RoundedRect(tab_close_rects_[i], 4.0f, 4.0f);
      rt_->FillRoundedRectangle(cr, brush_btn_hover_.Get());
    }
    DrawGlyph(L"\u00D7", tab_close_rects_[i],
              close_hover ? brush_text_primary_.Get()
                          : brush_text_muted_.Get());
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
              hovered ? brush_text_primary_.Get()
                      : brush_text_secondary_.Get());
  };

  draw_btn(btn_min_rect_, ChromeHitZone::BtnMinimize, L"\u2014", false);
  draw_btn(btn_max_rect_, ChromeHitZone::BtnMaximize,
           state.is_maximized ? L"\u2750" : L"\u25A1", false);
  draw_btn(btn_close_rect_, ChromeHitZone::BtnClose, L"\u2715", true);
}

void ChromeRenderer::DrawToolbar(const ChromeState& state) {
  const D2D1_RECT_F tb = D2D1::RectF(0.0f, theme::kTabStripHeightDip,
                                     width_dip_, theme::kTotalChromeHeightDip);
  rt_->FillRectangle(tb, brush_toolbar_.Get());

  rt_->DrawLine(D2D1::Point2F(0.0f, theme::kTotalChromeHeightDip - 0.5f),
                D2D1::Point2F(width_dip_, theme::kTotalChromeHeightDip - 0.5f),
                brush_border_.Get(), 1.0f);

  auto draw_nav = [&](const D2D1_RECT_F& r, ChromeHitZone z,
                      const wchar_t* glyph, bool enabled) {
    if (enabled && state.hover.zone == z) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f),
                                brush_btn_hover_.Get());
    }
    DrawGlyph(glyph, r,
              enabled ? brush_text_primary_.Get() : brush_text_muted_.Get());
  };

  draw_nav(btn_back_rect_, ChromeHitZone::BtnBack, L"\u2190", state.can_go_back);
  draw_nav(btn_fwd_rect_, ChromeHitZone::BtnForward, L"\u2192",
           state.can_go_forward);
  draw_nav(btn_reload_rect_, ChromeHitZone::BtnReload,
           state.active_is_loading ? L"\u2715" : L"\u21BB", true);
  draw_nav(btn_fullscreen_rect_, ChromeHitZone::BtnFullscreen, L"\u26F6", true);

  D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(address_pill_rect_, 14.0f, 14.0f);
  rt_->FillRoundedRectangle(pill, brush_address_pill_.Get());
  rt_->DrawRoundedRectangle(
      pill,
      state.address_focused ? brush_accent_.Get() : brush_border_.Get(),
      state.address_focused ? 1.5f : 1.0f);
}

void ChromeRenderer::DrawGlyph(const wchar_t* glyph,
                               const D2D1_RECT_F& rect,
                               ID2D1SolidColorBrush* brush) {
  rt_->DrawText(glyph, static_cast<UINT32>(wcslen(glyph)),
                text_format_icon_.Get(), rect, brush);
}

}  // namespace zerg
