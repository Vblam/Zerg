#include "ui/chrome_renderer.h"

#include <algorithm>
#include <cmath>

#include "ui/theme.h"

namespace zerg {

namespace {

bool Contains(const D2D1_RECT_F& r, float x, float y) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

D2D1_COLOR_F HashSiteColor(const std::wstring& s) {
  // Recognizable colors for popular sites, deterministic vibrant fallback for others
  std::wstring lower = s;
  for (auto& ch : lower) ch = static_cast<wchar_t>(towlower(ch));
  if (lower.find(L"twitch") != std::wstring::npos) return theme::Hex(0x9146FF);
  if (lower.find(L"youtube") != std::wstring::npos) return theme::Hex(0xFF3333);
  if (lower.find(L"kick") != std::wstring::npos) return theme::Hex(0x53FC18);
  if (lower.find(L"github") != std::wstring::npos) return theme::Hex(0xCBD5E1);
  if (lower.find(L"reddit") != std::wstring::npos) return theme::Hex(0xFF5700);
  if (lower.find(L"discord") != std::wstring::npos) return theme::Hex(0x5865F2);
  if (lower.find(L"x.com") != std::wstring::npos || lower.find(L"twitter") != std::wstring::npos)
    return theme::Hex(0x38BDF8);
  static const uint32_t kPalette[] = {
      0xA855F7, 0x38BDF8, 0x10B981, 0xF59E0B, 0xF43F5E, 0x818CF8, 0x2DD4BF
  };
  size_t h = 2166136261u;
  for (wchar_t c : lower) {
    h ^= static_cast<size_t>(c);
    h *= 16777619u;
  }
  return theme::Hex(kPalette[h % 7]);
}

D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float a) {
  c.a = a;
  return c;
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

  make_fmt(12.2f, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_TEXT_ALIGNMENT_LEADING,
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
  rt_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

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
  mk(WithAlpha(pal.accent2, 0.14f), brush_shield_bg_);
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
  if (brush_shield_bg_) brush_shield_bg_->SetColor(WithAlpha(pal.accent2, 0.14f));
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

  const float tabs_left = 40.0f;  // space for Zerg brand crest on left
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
    D2D1_RECT_F tr{x, 6.0f, x + tab_w, tab_h};
    tab_rects_.push_back(tr);
    tab_close_rects_.push_back({tr.right - 24.0f, tr.top + 7.0f,
                                tr.right - 6.0f, tr.bottom - 7.0f});
    x += tab_w + theme::kTabGapDip;
  }
  new_tab_rect_ = {x + 4.0f, 8.0f, x + 4.0f + new_tab_w, tab_h - 6.0f};

  // Left nav buttons
  btn_back_rect_ = {10.0f, tb_cy, 10.0f + btn_sz, tb_cy + btn_sz};
  btn_fwd_rect_ = {btn_back_rect_.right + 2.0f, tb_cy,
                   btn_back_rect_.right + 2.0f + btn_sz, tb_cy + btn_sz};
  btn_reload_rect_ = {btn_fwd_rect_.right + 2.0f, tb_cy,
                      btn_fwd_rect_.right + 2.0f + btn_sz, tb_cy + btn_sz};

  // Right toolbar buttons (right-to-left)
  float rx = w - 10.0f;
  auto place_right = [&](D2D1_RECT_F& r, float bw = theme::kToolbarBtnSizeDip) {
    r = {rx - bw, tb_cy, rx, tb_cy + btn_sz};
    rx = r.left - 3.0f;
  };
  place_right(btn_fullscreen_rect_);
  place_right(btn_settings_rect_);
  place_right(btn_updates_rect_);
  place_right(btn_history_rect_);
  place_right(btn_downloads_rect_);
  rx -= 3.0f;  // subtle group gap
  place_right(btn_shields_rect_, 58.0f);
  place_right(btn_ram_rect_, 72.0f);
  rx -= 3.0f;
  place_right(btn_multi_rect_);
  place_right(btn_dark_rect_);
  place_right(btn_pip_rect_);
  place_right(btn_bookmark_rect_);
  place_right(btn_copy_url_rect_);

  const float pill_left = btn_reload_rect_.right + 10.0f;
  const float pill_right = std::max(pill_left + 100.0f, rx - 6.0f);
  address_pill_rect_ = {pill_left, tb_top + 7.0f, pill_right,
                        tb_top + tb_h - 7.0f};

  // Bookmarks bar
  bm_rects_.clear();
  if (state.show_bookmarks_bar) {
    const float bm_top = tb_top + tb_h;
    float bx = 10.0f;
    for (const auto& bm : state.bookmarks) {
      const float est_w =
          std::clamp(static_cast<float>(bm.title.size()) * 7.0f + 30.0f,
                     58.0f, 164.0f);
      if (bx + est_w > w - 10.0f) break;
      bm_rects_.push_back({bx, bm_top + 4.0f, bx + est_w,
                           bm_top + theme::kBookmarksBarHeightDip - 4.0f});
      bx += est_w + 5.0f;
    }
  }
}

D2D1_RECT_F ChromeRenderer::GetAddressEditDipRect() const {
  return {address_pill_rect_.left + 30.0f, address_pill_rect_.top + 5.0f,
          address_pill_rect_.right - 12.0f, address_pill_rect_.bottom - 5.0f};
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

  const auto pal = theme::GetPalette(state.theme_name);
  rt_->BeginDraw();
  rt_->Clear(pal.titlebar_bg);

  // Subtle ambient top edge accent sheen
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> sheen;
  rt_->CreateSolidColorBrush(WithAlpha(pal.accent, 0.08f), sheen.GetAddressOf());
  if (sheen) {
    rt_->FillRectangle({0.0f, 0.0f, width_dip_, 1.0f}, sheen.Get());
  }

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
  const auto pal = theme::GetPalette(state.theme_name);

  // Zerg angular crest badge on the far left
  {
    D2D1_RECT_F badge{10.0f, 10.0f, 32.0f, 32.0f};
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> bg;
    rt_->CreateSolidColorBrush(WithAlpha(pal.accent, 0.22f), bg.GetAddressOf());
    rt_->FillRoundedRectangle(D2D1::RoundedRect(badge, 6.0f, 6.0f), bg.Get());
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(badge, 6.0f, 6.0f), brush_accent_.Get(), 1.2f);
    // Crisp "Z" vector bolt inside crest
    rt_->DrawLine({16.0f, 16.5f}, {26.0f, 16.5f}, brush_text_primary_.Get(), 1.9f);
    rt_->DrawLine({26.0f, 16.5f}, {16.0f, 25.5f}, brush_accent2_.Get(), 1.9f);
    rt_->DrawLine({16.0f, 25.5f}, {26.0f, 25.5f}, brush_text_primary_.Get(), 1.9f);
  }

  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> active_glow;
  rt_->CreateSolidColorBrush(WithAlpha(pal.accent, 0.22f), active_glow.GetAddressOf());
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> sep_brush;
  rt_->CreateSolidColorBrush(WithAlpha(pal.border, 0.65f), sep_brush.GetAddressOf());

  for (size_t i = 0; i < state.tabs.size() && i < tab_rects_.size(); ++i) {
    const auto& tab = state.tabs[i];
    const auto& r = tab_rects_[i];
    const bool hovered =
        (state.hover.zone == ChromeHitZone::Tab ||
         state.hover.zone == ChromeHitZone::TabClose) &&
        state.hover.index == static_cast<int>(i);

    // Subtle divider between inactive tabs
    if (!tab.is_active && !hovered && i > 0 && !state.tabs[i - 1].is_active && sep_brush) {
      rt_->DrawLine({r.left - 2.0f, r.top + 8.0f}, {r.left - 2.0f, r.bottom - 8.0f},
                    sep_brush.Get(), 1.0f);
    }

    D2D1_ROUNDED_RECT rr =
        D2D1::RoundedRect(r, theme::kTabCornerRadiusDip, theme::kTabCornerRadiusDip);
    if (tab.is_active) {
      // Elevated active tab seamlessly merged into toolbar
      rt_->FillRoundedRectangle(rr, brush_toolbar_.Get());
      rt_->FillRectangle({r.left, r.bottom - 10.0f, r.right, r.bottom},
                         brush_toolbar_.Get());
      // Subtle hairline around top/sides of active tab
      rt_->DrawRoundedRectangle(rr, brush_border_.Get(), 1.0f);
      rt_->FillRectangle({r.left + 1.0f, r.bottom - 2.0f, r.right - 1.0f, r.bottom + 1.0f},
                         brush_toolbar_.Get());
      // Soft top accent glow bar
      if (active_glow) {
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect({r.left + 10.0f, r.top + 1.0f, r.right - 10.0f, r.top + 7.0f}, 3.0f, 3.0f),
            active_glow.Get());
      }
      rt_->FillRoundedRectangle(
          D2D1::RoundedRect({r.left + 14.0f, r.top, r.right - 14.0f, r.top + 2.5f}, 1.5f, 1.5f),
          brush_accent_.Get());
    } else if (hovered) {
      rt_->FillRoundedRectangle(rr, brush_tab_hover_.Get());
    }

    // Small status dot on left of tab title (accent when active, green if playing audio, dim if sleeping)
    const float dot_x = r.left + 13.0f;
    const float dot_y = (r.top + r.bottom) * 0.5f;
    if (tab.is_playing_audio && !tab.is_muted) {
      rt_->FillEllipse(D2D1::Ellipse({dot_x, dot_y}, 3.2f, 3.2f), brush_accent2_.Get());
    } else if (tab.is_muted) {
      rt_->DrawEllipse(D2D1::Ellipse({dot_x, dot_y}, 3.0f, 3.0f), brush_text_muted_.Get(), 1.2f);
    } else if (tab.is_loading) {
      rt_->FillEllipse(D2D1::Ellipse({dot_x, dot_y}, 3.0f, 3.0f), brush_accent_.Get());
    } else if (tab.is_active) {
      rt_->FillEllipse(D2D1::Ellipse({dot_x, dot_y}, 2.6f, 2.6f), brush_accent_.Get());
    } else {
      Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> sc;
      rt_->CreateSolidColorBrush(WithAlpha(HashSiteColor(tab.title), tab.is_sleeping ? 0.35f : 0.72f), sc.GetAddressOf());
      if (sc) rt_->FillEllipse(D2D1::Ellipse({dot_x, dot_y}, 2.4f, 2.4f), sc.Get());
    }

    D2D1_RECT_F title_rc{r.left + 23.0f, r.top, r.right - 26.0f, r.bottom};
    std::wstring label = tab.title.empty() ? L"New Tab" : tab.title;
    ID2D1SolidColorBrush* tb =
        tab.is_active ? brush_text_primary_.Get()
                      : (tab.is_sleeping ? brush_text_muted_.Get()
                                         : (hovered ? brush_text_primary_.Get()
                                                    : brush_text_secondary_.Get()));
    rt_->DrawText(label.c_str(), static_cast<UINT32>(label.size()),
                  text_format_tab_.Get(), title_rc, tb);

    // Tab close button
    const bool chov = (state.hover.zone == ChromeHitZone::TabClose &&
                       state.hover.index == static_cast<int>(i));
    if (tab.is_active || hovered || chov) {
      if (chov) {
        rt_->FillRoundedRectangle(D2D1::RoundedRect(tab_close_rects_[i], 4.5f, 4.5f),
                                  brush_close_hover_.Get());
      }
      const float cx = (tab_close_rects_[i].left + tab_close_rects_[i].right) * 0.5f;
      const float cy = (tab_close_rects_[i].top + tab_close_rects_[i].bottom) * 0.5f;
      ID2D1SolidColorBrush* xb = chov ? brush_text_primary_.Get() : brush_text_muted_.Get();
      rt_->DrawLine({cx - 3.2f, cy - 3.2f}, {cx + 3.2f, cy + 3.2f}, xb, 1.35f);
      rt_->DrawLine({cx + 3.2f, cy - 3.2f}, {cx - 3.2f, cy + 3.2f}, xb, 1.35f);
    }
  }

  // New tab "+" button
  {
    const bool nhov = (state.hover.zone == ChromeHitZone::NewTab);
    if (nhov) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(new_tab_rect_, 7.0f, 7.0f),
                                brush_btn_hover_.Get());
    }
    const float cx = (new_tab_rect_.left + new_tab_rect_.right) * 0.5f;
    const float cy = (new_tab_rect_.top + new_tab_rect_.bottom) * 0.5f;
    ID2D1SolidColorBrush* pb = nhov ? brush_text_primary_.Get() : brush_text_secondary_.Get();
    rt_->DrawLine({cx - 5.0f, cy}, {cx + 5.0f, cy}, pb, 1.5f);
    rt_->DrawLine({cx, cy - 5.0f}, {cx, cy + 5.0f}, pb, 1.5f);
  }
}

void ChromeRenderer::DrawWindowButtons(const ChromeState& state) {
  auto draw_btn = [&](const D2D1_RECT_F& r, ChromeHitZone z, bool is_close) {
    const bool hov = (state.hover.zone == z);
    if (hov) {
      rt_->FillRectangle(r, is_close ? brush_close_hover_.Get()
                                     : brush_btn_hover_.Get());
    }
    const float cx = (r.left + r.right) * 0.5f;
    const float cy = (r.top + r.bottom) * 0.5f;
    ID2D1SolidColorBrush* b = hov ? brush_text_primary_.Get() : brush_text_secondary_.Get();
    if (z == ChromeHitZone::BtnMinimize) {
      rt_->DrawLine({cx - 5.0f, cy + 0.5f}, {cx + 5.0f, cy + 0.5f}, b, 1.25f);
    } else if (z == ChromeHitZone::BtnMaximize) {
      if (state.is_maximized) {
        rt_->DrawRectangle({cx - 3.0f, cy - 5.0f, cx + 5.0f, cy + 3.0f}, b, 1.15f);
        rt_->FillRectangle({cx - 5.0f, cy - 2.5f, cx + 3.0f, cy + 5.0f},
                           hov ? brush_btn_hover_.Get() : brush_titlebar_.Get());
        rt_->DrawRectangle({cx - 5.0f, cy - 2.5f, cx + 3.0f, cy + 5.0f}, b, 1.15f);
      } else {
        rt_->DrawRectangle({cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f}, b, 1.2f);
      }
    } else {
      rt_->DrawLine({cx - 4.5f, cy - 4.5f}, {cx + 4.5f, cy + 4.5f}, b, 1.35f);
      rt_->DrawLine({cx + 4.5f, cy - 4.5f}, {cx - 4.5f, cy + 4.5f}, b, 1.35f);
    }
  };
  draw_btn(btn_min_rect_, ChromeHitZone::BtnMinimize, false);
  draw_btn(btn_max_rect_, ChromeHitZone::BtnMaximize, false);
  draw_btn(btn_close_rect_, ChromeHitZone::BtnClose, true);
}

void ChromeRenderer::DrawToolbar(const ChromeState& state) {
  const auto pal = theme::GetPalette(state.theme_name);
  const float top = theme::kTabStripHeightDip;
  const float tb_bot = top + theme::kToolbarHeightDip;
  rt_->FillRectangle({0.0f, top, width_dip_, tb_bot}, brush_toolbar_.Get());

  // Subtle top border of toolbar (active tab merges cleanly over it)
  rt_->DrawLine({0.0f, top + 0.5f}, {width_dip_, top + 0.5f}, brush_border_.Get(), 1.0f);
  for (size_t i = 0; i < state.tabs.size() && i < tab_rects_.size(); ++i) {
    if (state.tabs[i].is_active) {
      rt_->FillRectangle({tab_rects_[i].left + 1.0f, top - 1.0f, tab_rects_[i].right - 1.0f, top + 2.0f},
                         brush_toolbar_.Get());
    }
  }

  auto prep_btn = [&](const D2D1_RECT_F& r, ChromeHitZone z, bool enabled,
                      bool highlight, bool dot) -> ID2D1SolidColorBrush* {
    const bool hov = enabled && (state.hover.zone == z);
    if (hov) {
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 8.0f, 8.0f), brush_btn_hover_.Get());
    } else if (highlight) {
      Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> hb;
      rt_->CreateSolidColorBrush(WithAlpha(pal.accent, 0.16f), hb.GetAddressOf());
      if (hb) rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 8.0f, 8.0f), hb.Get());
    }
    if (dot) {
      rt_->FillEllipse(D2D1::Ellipse({r.right - 6.0f, r.top + 6.0f}, 3.0f, 3.0f),
                       brush_accent2_.Get());
    }
    if (!enabled) return brush_text_muted_.Get();
    if (highlight) return brush_accent_.Get();
    return hov ? brush_text_primary_.Get() : brush_text_secondary_.Get();
  };

  // Back chevron
  {
    auto* b = prep_btn(btn_back_rect_, ChromeHitZone::BtnBack, state.can_go_back, false, false);
    const float cx = (btn_back_rect_.left + btn_back_rect_.right) * 0.5f;
    const float cy = (btn_back_rect_.top + btn_back_rect_.bottom) * 0.5f;
    rt_->DrawLine({cx + 2.5f, cy - 5.0f}, {cx - 2.5f, cy}, b, 1.7f);
    rt_->DrawLine({cx - 2.5f, cy}, {cx + 2.5f, cy + 5.0f}, b, 1.7f);
  }
  // Forward chevron
  {
    auto* b = prep_btn(btn_fwd_rect_, ChromeHitZone::BtnForward, state.can_go_forward, false, false);
    const float cx = (btn_fwd_rect_.left + btn_fwd_rect_.right) * 0.5f;
    const float cy = (btn_fwd_rect_.top + btn_fwd_rect_.bottom) * 0.5f;
    rt_->DrawLine({cx - 2.5f, cy - 5.0f}, {cx + 2.5f, cy}, b, 1.7f);
    rt_->DrawLine({cx + 2.5f, cy}, {cx - 2.5f, cy + 5.0f}, b, 1.7f);
  }
  // Reload / Stop
  {
    auto* b = prep_btn(btn_reload_rect_, ChromeHitZone::BtnReload, true, false, false);
    const float cx = (btn_reload_rect_.left + btn_reload_rect_.right) * 0.5f;
    const float cy = (btn_reload_rect_.top + btn_reload_rect_.bottom) * 0.5f;
    if (state.active_is_loading) {
      rt_->DrawLine({cx - 4.0f, cy - 4.0f}, {cx + 4.0f, cy + 4.0f}, b, 1.7f);
      rt_->DrawLine({cx + 4.0f, cy - 4.0f}, {cx - 4.0f, cy + 4.0f}, b, 1.7f);
    } else {
      rt_->DrawEllipse(D2D1::Ellipse({cx, cy}, 5.5f, 5.5f), b, 1.5f);
      rt_->FillRectangle({cx + 1.5f, cy - 6.5f, cx + 7.0f, cy - 0.5f},
                         state.hover.zone == ChromeHitZone::BtnReload ? brush_btn_hover_.Get() : brush_toolbar_.Get());
      rt_->DrawLine({cx + 4.8f, cy - 4.8f}, {cx + 4.8f, cy - 1.0f}, b, 1.5f);
      rt_->DrawLine({cx + 4.8f, cy - 1.0f}, {cx + 1.0f, cy - 1.0f}, b, 1.5f);
    }
  }

  // Elevated Address Pill (Omnibox) with focus glow ring
  {
    D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(address_pill_rect_, 10.0f, 10.0f);
    if (state.address_focused) {
      Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> ring;
      rt_->CreateSolidColorBrush(WithAlpha(pal.accent, 0.25f), ring.GetAddressOf());
      if (ring) {
        D2D1_RECT_F outer{address_pill_rect_.left - 2.0f, address_pill_rect_.top - 2.0f,
                          address_pill_rect_.right + 2.0f, address_pill_rect_.bottom + 2.0f};
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(outer, 12.0f, 12.0f), ring.Get(), 3.0f);
      }
    }
    rt_->FillRoundedRectangle(pill, brush_address_pill_.Get());
    rt_->DrawRoundedRectangle(pill,
                              state.address_focused ? brush_accent_.Get() : brush_border_.Get(),
                              state.address_focused ? 1.4f : 1.0f);

    // Subtle search/lock icon inside left edge of omnibox
    const float ix = address_pill_rect_.left + 15.0f;
    const float iy = (address_pill_rect_.top + address_pill_rect_.bottom) * 0.5f;
    rt_->DrawEllipse(D2D1::Ellipse({ix - 1.0f, iy - 1.0f}, 4.2f, 4.2f),
                     state.address_focused ? brush_accent_.Get() : brush_text_muted_.Get(), 1.4f);
    rt_->DrawLine({ix + 2.1f, iy + 2.1f}, {ix + 5.0f, iy + 5.0f},
                  state.address_focused ? brush_accent_.Get() : brush_text_muted_.Get(), 1.5f);
  }

  // Copy URL (overlapping pages)
  {
    auto* b = prep_btn(btn_copy_url_rect_, ChromeHitZone::BtnCopyUrl, true, false, false);
    const float cx = (btn_copy_url_rect_.left + btn_copy_url_rect_.right) * 0.5f;
    const float cy = (btn_copy_url_rect_.top + btn_copy_url_rect_.bottom) * 0.5f;
    rt_->DrawRoundedRectangle(D2D1::RoundedRect({cx - 5.0f, cy - 5.5f, cx + 2.0f, cy + 2.5f}, 1.5f, 1.5f), b, 1.3f);
    rt_->DrawRoundedRectangle(D2D1::RoundedRect({cx - 2.0f, cy - 2.5f, cx + 5.0f, cy + 5.5f}, 1.5f, 1.5f), b, 1.3f);
  }

  // Bookmark star (drawn cleanly)
  {
    auto* b = prep_btn(btn_bookmark_rect_, ChromeHitZone::BtnBookmark, true, state.active_is_bookmarked, false);
    DrawGlyph(state.active_is_bookmarked ? L"\x2605" : L"\x2606", btn_bookmark_rect_, b);
  }

  // Picture-in-Picture (outer frame + small corner box)
  {
    auto* b = prep_btn(btn_pip_rect_, ChromeHitZone::BtnPip, true, false, false);
    const float cx = (btn_pip_rect_.left + btn_pip_rect_.right) * 0.5f;
    const float cy = (btn_pip_rect_.top + btn_pip_rect_.bottom) * 0.5f;
    rt_->DrawRoundedRectangle(D2D1::RoundedRect({cx - 6.5f, cy - 5.0f, cx + 6.5f, cy + 5.0f}, 2.0f, 2.0f), b, 1.35f);
    rt_->FillRectangle({cx + 0.5f, cy + 0.2f, cx + 4.8f, cy + 3.4f}, b);
  }

  // Force Dark Mode (moon glyph)
  {
    auto* b = prep_btn(btn_dark_rect_, ChromeHitZone::BtnForceDark, true, state.active_force_dark, false);
    DrawGlyph(L"\x263E", btn_dark_rect_, b);
  }

  // Multistream (2x2 crisp squares)
  {
    auto* b = prep_btn(btn_multi_rect_, ChromeHitZone::BtnMultistream, true, false, false);
    const float cx = (btn_multi_rect_.left + btn_multi_rect_.right) * 0.5f;
    const float cy = (btn_multi_rect_.top + btn_multi_rect_.bottom) * 0.5f;
    rt_->DrawRectangle({cx - 5.5f, cy - 5.5f, cx - 1.0f, cy - 1.0f}, b, 1.3f);
    rt_->DrawRectangle({cx + 1.0f, cy - 5.5f, cx + 5.5f, cy - 1.0f}, b, 1.3f);
    rt_->DrawRectangle({cx - 5.5f, cy + 1.0f, cx - 1.0f, cy + 5.5f}, b, 1.3f);
    rt_->DrawRectangle({cx + 1.0f, cy + 1.0f, cx + 5.5f, cy + 5.5f}, b, 1.3f);
  }

  // Live RAM pill with health dot
  {
    const bool hov = (state.hover.zone == ChromeHitZone::BtnRamPill);
    D2D1_ROUNDED_RECT pr = D2D1::RoundedRect(btn_ram_rect_, 9.0f, 9.0f);
    rt_->FillRoundedRectangle(pr, hov ? brush_btn_hover_.Get() : brush_address_pill_.Get());
    rt_->DrawRoundedRectangle(pr, brush_border_.Get(), 1.0f);

    D2D1_COLOR_F dot_c = theme::Hex(0x4ADE80);  // lean
    if (state.ram_mb >= 1200) dot_c = theme::Hex(0xFB7185);
    else if (state.ram_mb >= 700) dot_c = theme::Hex(0xFBBF24);
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> db;
    rt_->CreateSolidColorBrush(dot_c, db.GetAddressOf());
    const float cy = (btn_ram_rect_.top + btn_ram_rect_.bottom) * 0.5f;
    if (db) rt_->FillEllipse(D2D1::Ellipse({btn_ram_rect_.left + 10.0f, cy}, 3.0f, 3.0f), db.Get());

    D2D1_RECT_F tr{btn_ram_rect_.left + 14.0f, btn_ram_rect_.top, btn_ram_rect_.right - 4.0f, btn_ram_rect_.bottom};
    std::wstring txt = state.ram_mb > 0 ? (std::to_wstring(state.ram_mb) + L" MB") : L"-- MB";
    rt_->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()),
                  text_format_pill_.Get(), tr, brush_text_primary_.Get());
  }

  // Green Adblock Shield pill with drawn shield silhouette
  {
    const bool hov = (state.hover.zone == ChromeHitZone::BtnShields);
    D2D1_ROUNDED_RECT sr = D2D1::RoundedRect(btn_shields_rect_, 9.0f, 9.0f);
    rt_->FillRoundedRectangle(
        sr, state.adblock_enabled ? (hov ? brush_btn_hover_.Get() : brush_shield_bg_.Get())
                                  : brush_address_pill_.Get());
    rt_->DrawRoundedRectangle(
        sr, state.adblock_enabled ? brush_accent2_.Get() : brush_border_.Get(), 1.0f);

    ID2D1SolidColorBrush* sb = state.adblock_enabled ? brush_accent2_.Get() : brush_text_muted_.Get();
    const float sx = btn_shields_rect_.left + 12.0f;
    const float sy = (btn_shields_rect_.top + btn_shields_rect_.bottom) * 0.5f;
    // Crisp mini shield outline
    rt_->DrawLine({sx - 4.0f, sy - 4.0f}, {sx, sy - 5.5f}, sb, 1.3f);
    rt_->DrawLine({sx, sy - 5.5f}, {sx + 4.0f, sy - 4.0f}, sb, 1.3f);
    rt_->DrawLine({sx - 4.0f, sy - 4.0f}, {sx - 3.6f, sy + 1.0f}, sb, 1.3f);
    rt_->DrawLine({sx + 4.0f, sy - 4.0f}, {sx + 3.6f, sy + 1.0f}, sb, 1.3f);
    rt_->DrawLine({sx - 3.6f, sy + 1.0f}, {sx, sy + 5.2f}, sb, 1.3f);
    rt_->DrawLine({sx + 3.6f, sy + 1.0f}, {sx, sy + 5.2f}, sb, 1.3f);

    D2D1_RECT_F tr{btn_shields_rect_.left + 18.0f, btn_shields_rect_.top,
                   btn_shields_rect_.right - 4.0f, btn_shields_rect_.bottom};
    std::wstring txt = std::to_wstring(state.ads_blocked);
    rt_->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()),
                  text_format_pill_.Get(), tr, sb);
  }

  // Downloads (arrow into tray)
  {
    auto* b = prep_btn(btn_downloads_rect_, ChromeHitZone::BtnDownloads, true, false, state.has_active_downloads);
    const float cx = (btn_downloads_rect_.left + btn_downloads_rect_.right) * 0.5f;
    const float cy = (btn_downloads_rect_.top + btn_downloads_rect_.bottom) * 0.5f;
    rt_->DrawLine({cx, cy - 5.5f}, {cx, cy + 2.0f}, b, 1.5f);
    rt_->DrawLine({cx - 3.2f, cy - 1.0f}, {cx, cy + 2.2f}, b, 1.5f);
    rt_->DrawLine({cx + 3.2f, cy - 1.0f}, {cx, cy + 2.2f}, b, 1.5f);
    rt_->DrawLine({cx - 5.5f, cy + 5.0f}, {cx + 5.5f, cy + 5.0f}, b, 1.5f);
  }

  // History (crisp clock)
  {
    auto* b = prep_btn(btn_history_rect_, ChromeHitZone::BtnHistory, true, false, false);
    const float cx = (btn_history_rect_.left + btn_history_rect_.right) * 0.5f;
    const float cy = (btn_history_rect_.top + btn_history_rect_.bottom) * 0.5f;
    rt_->DrawEllipse(D2D1::Ellipse({cx, cy}, 5.8f, 5.8f), b, 1.35f);
    rt_->DrawLine({cx, cy}, {cx, cy - 3.4f}, b, 1.35f);
    rt_->DrawLine({cx, cy}, {cx + 2.8f, cy + 1.5f}, b, 1.35f);
  }

  // Updates (up arrow)
  {
    auto* b = prep_btn(btn_updates_rect_, ChromeHitZone::BtnUpdates, true,
                       state.has_update_available, state.has_update_available);
    const float cx = (btn_updates_rect_.left + btn_updates_rect_.right) * 0.5f;
    const float cy = (btn_updates_rect_.top + btn_updates_rect_.bottom) * 0.5f;
    rt_->DrawLine({cx, cy + 5.2f}, {cx, cy - 4.5f}, b, 1.5f);
    rt_->DrawLine({cx - 3.5f, cy - 1.0f}, {cx, cy - 4.8f}, b, 1.5f);
    rt_->DrawLine({cx + 3.5f, cy - 1.0f}, {cx, cy - 4.8f}, b, 1.5f);
  }

  // Settings gear
  {
    auto* b = prep_btn(btn_settings_rect_, ChromeHitZone::BtnSettings, true, false, false);
    const float cx = (btn_settings_rect_.left + btn_settings_rect_.right) * 0.5f;
    const float cy = (btn_settings_rect_.top + btn_settings_rect_.bottom) * 0.5f;
    rt_->DrawEllipse(D2D1::Ellipse({cx, cy}, 3.0f, 3.0f), b, 1.4f);
    for (int k = 0; k < 6; ++k) {
      const float ang = static_cast<float>(k) * 3.14159265f / 3.0f;
      rt_->DrawLine({cx + std::cos(ang) * 4.5f, cy + std::sin(ang) * 4.5f},
                    {cx + std::cos(ang) * 6.4f, cy + std::sin(ang) * 6.4f}, b, 1.5f);
    }
  }

  // Fullscreen corners
  {
    auto* b = prep_btn(btn_fullscreen_rect_, ChromeHitZone::BtnFullscreen, true, false, false);
    const float cx = (btn_fullscreen_rect_.left + btn_fullscreen_rect_.right) * 0.5f;
    const float cy = (btn_fullscreen_rect_.top + btn_fullscreen_rect_.bottom) * 0.5f;
    const float d = 5.5f, l = 3.0f;
    rt_->DrawLine({cx - d, cy - d}, {cx - d + l, cy - d}, b, 1.4f);
    rt_->DrawLine({cx - d, cy - d}, {cx - d, cy - d + l}, b, 1.4f);
    rt_->DrawLine({cx + d, cy - d}, {cx + d - l, cy - d}, b, 1.4f);
    rt_->DrawLine({cx + d, cy - d}, {cx + d, cy - d + l}, b, 1.4f);
    rt_->DrawLine({cx - d, cy + d}, {cx - d + l, cy + d}, b, 1.4f);
    rt_->DrawLine({cx - d, cy + d}, {cx - d, cy + d - l}, b, 1.4f);
    rt_->DrawLine({cx + d, cy + d}, {cx + d - l, cy + d}, b, 1.4f);
    rt_->DrawLine({cx + d, cy + d}, {cx + d, cy + d - l}, b, 1.4f);
  }

  // Subtle glowing loading strip along bottom edge of toolbar
  if (state.active_is_loading) {
    rt_->FillRectangle({0.0f, tb_bot - 2.0f, width_dip_ * 0.65f, tb_bot}, brush_accent_.Get());
    rt_->FillRectangle({width_dip_ * 0.65f, tb_bot - 2.0f, width_dip_ * 0.85f, tb_bot}, brush_accent2_.Get());
  }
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
      rt_->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f),
                                brush_btn_hover_.Get());
    }
    // Colored mini site dot for visual rhythm & soul
    const float cy = (r.top + r.bottom) * 0.5f;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> db;
    rt_->CreateSolidColorBrush(
        HashSiteColor(state.bookmarks[i].url + L" " + state.bookmarks[i].title),
        db.GetAddressOf());
    if (db) rt_->FillEllipse(D2D1::Ellipse({r.left + 10.0f, cy}, 3.0f, 3.0f), db.Get());

    D2D1_RECT_F tr{r.left + 19.0f, r.top, r.right - 8.0f, r.bottom};
    rt_->DrawText(state.bookmarks[i].title.c_str(),
                  static_cast<UINT32>(state.bookmarks[i].title.size()),
                  text_format_bm_.Get(), tr,
                  hov ? brush_text_primary_.Get() : brush_text_secondary_.Get());
  }
}

}  // namespace zerg
