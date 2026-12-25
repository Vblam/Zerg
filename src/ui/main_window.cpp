#include "ui/main_window.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>

#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "ui/theme.h"
#include "version.h"

namespace zerg {

namespace {

constexpr wchar_t kWindowClassName[] = L"ZergBrowserMainWindow";
constexpr wchar_t kDefaultHomeUrl[] = L"https://www.google.com";
constexpr UINT_PTR kAddressEditSubclassId = 1;

std::wstring NormalizeInputToUrl(const std::wstring& raw) {
  std::wstring s = raw;
  while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
  while (!s.empty() && iswspace(s.back())) s.pop_back();
  if (s.empty()) return kDefaultHomeUrl;

  if (s.find(L"://") != std::wstring::npos ||
      s.rfind(L"about:", 0) == 0 ||
      s.rfind(L"chrome:", 0) == 0) {
    return s;
  }

  const bool has_space = (s.find(L' ') != std::wstring::npos);
  const bool has_dot = (s.find(L'.') != std::wstring::npos);
  const bool is_localhost = (s.rfind(L"localhost", 0) == 0);

  if (!has_space && (has_dot || is_localhost)) {
    return (is_localhost ? L"http://" : L"https://") + s;
  }

  std::wstring encoded;
  encoded.reserve(s.size() + 16);
  for (wchar_t ch : s) {
    if (ch == L' ') {
      encoded += L'+';
    } else if (ch == L'&') {
      encoded += L"%26";
    } else if (ch == L'#') {
      encoded += L"%23";
    } else {
      encoded += ch;
    }
  }
  return L"https://www.google.com/search?q=" + encoded;
}

}  // namespace

MainWindow::~MainWindow() {
  if (address_font_) DeleteObject(address_font_);
  if (address_bg_brush_) DeleteObject(address_bg_brush_);
}

bool MainWindow::Create(HINSTANCE instance, int cmd_show) {
  instance_ = instance;
  address_bg_brush_ = CreateSolidBrush(theme::kEditBgRef);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_DBLCLKS;
  wc.lpfnWndProc = &MainWindow::WndProc;
  wc.hInstance = instance_;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(theme::kWindowBgRef);
  wc.lpszClassName = kWindowClassName;
  RegisterClassExW(&wc);

  hwnd_ = CreateWindowExW(
      WS_EX_APPWINDOW, kWindowClassName, ZERG_APP_NAME,
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1360,
      860, nullptr, nullptr, instance_, this);
  if (!hwnd_) return false;

  const BOOL dark = TRUE;
  DwmSetWindowAttribute(hwnd_, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark,
                        sizeof(dark));
  const MARGINS margins = {0, 0, 1, 0};
  DwmExtendFrameIntoClientArea(hwnd_, &margins);

  dpi_ = static_cast<float>(GetDpiForWindow(hwnd_));
  if (!renderer_.Initialize(hwnd_)) return false;

  CreateAddressBar();

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  renderer_.Resize(static_cast<UINT>(rc.right - rc.left),
                   static_cast<UINT>(rc.bottom - rc.top), dpi_);
  LayoutChildren();

  ShowWindow(hwnd_, cmd_show);
  UpdateWindow(hwnd_);

  CreateTab(kDefaultHomeUrl, true);
  return true;
}

void MainWindow::CreateAddressBar() {
  address_edit_ = CreateWindowExW(
      0, L"EDIT", L"",
      WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
      0, 0, 200, 22, hwnd_, nullptr, instance_, nullptr);
  SetWindowSubclass(address_edit_, &MainWindow::AddressEditProc,
                    kAddressEditSubclassId, reinterpret_cast<DWORD_PTR>(this));
  UpdateAddressFont();
}

void MainWindow::UpdateAddressFont() {
  if (address_font_) {
    DeleteObject(address_font_);
    address_font_ = nullptr;
  }
  const int px = -static_cast<int>(std::round(13.0f * DpiScale()));
  address_font_ = CreateFontW(px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
  if (address_edit_ && address_font_) {
    SendMessageW(address_edit_, WM_SETFONT,
                 reinterpret_cast<WPARAM>(address_font_), TRUE);
  }
}

void MainWindow::CreateTab(const std::wstring& url, bool foreground) {
  TabEntry entry;
  entry.id = next_tab_id_++;
  entry.url = url.empty() ? kDefaultHomeUrl : url;
  entry.title = L"Loading...";
  entry.last_active_tick = GetTickCount64();
  entry.client = new BrowserClient(entry.id, this);

  tabs_.push_back(std::move(entry));
  const int new_index = static_cast<int>(tabs_.size()) - 1;

  if (foreground || active_tab_index_ < 0) {
    SelectTab(new_index);
  } else {
    InvalidateChrome();
  }

  const RECT vp = GetBrowserViewportRect();
  CefWindowInfo window_info;
  window_info.SetAsChild(
      hwnd_, CefRect(vp.left, vp.top, std::max<LONG>(1, vp.right - vp.left),
                     std::max<LONG>(1, vp.bottom - vp.top)));
  window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

  CefBrowserSettings browser_settings;
  browser_settings.background_color = CefColorSetARGB(255, 9, 9, 11);

  CefBrowserHost::CreateBrowser(window_info, tabs_[new_index].client,
                                tabs_[new_index].url, browser_settings, nullptr,
                                nullptr);
}

void MainWindow::SelectTab(int index) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;
  active_tab_index_ = index;
  tabs_[index].last_active_tick = GetTickCount64();

  const RECT vp = GetBrowserViewportRect();
  const int w = std::max<int>(1, vp.right - vp.left);
  const int h = std::max<int>(1, vp.bottom - vp.top);

  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    if (!tabs_[i].browser) continue;
    HWND bh = tabs_[i].browser->GetHost()->GetWindowHandle();
    if (!bh) continue;
    if (i == active_tab_index_) {
      SetWindowPos(bh, nullptr, vp.left, vp.top, w, h,
                   SWP_NOZORDER | SWP_SHOWWINDOW);
      SetFocus(bh);
    } else {
      ShowWindow(bh, SW_HIDE);
    }
  }

  SyncAddressBarText();
  InvalidateChrome();
}

void MainWindow::CloseTab(int index) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;

  if (!tabs_[index].url.empty()) {
    closed_urls_.push_back(tabs_[index].url);
    if (closed_urls_.size() > 25) closed_urls_.pop_front();
  }

  if (tabs_.size() == 1) {
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    return;
  }

  auto browser = tabs_[index].browser;
  if (browser) {
    browser->GetHost()->CloseBrowser(true);
  } else {
    tabs_.erase(tabs_.begin() + index);
    if (active_tab_index_ >= static_cast<int>(tabs_.size())) {
      active_tab_index_ = static_cast<int>(tabs_.size()) - 1;
    }
    SelectTab(active_tab_index_);
  }
}

void MainWindow::ReopenLastClosedTab() {
  if (closed_urls_.empty()) return;
  std::wstring url = closed_urls_.back();
  closed_urls_.pop_back();
  CreateTab(url, true);
}

void MainWindow::ToggleBrowserFullscreen() {
  if (html_fullscreen_) {
    if (auto* tab = ActiveTab(); tab && tab->browser) {
      tab->browser->GetMainFrame()->ExecuteJavaScript(
          "if (document.fullscreenElement) document.exitFullscreen();", "", 0);
    }
    html_fullscreen_ = false;
    browser_fullscreen_ = false;
  } else {
    browser_fullscreen_ = !browser_fullscreen_;
  }
  ApplyFullscreenTransition(IsFullscreen());
}

void MainWindow::SetHtmlFullscreen(bool enable) {
  html_fullscreen_ = enable;
  ApplyFullscreenTransition(IsFullscreen());
}

void MainWindow::ApplyFullscreenTransition(bool enter) {
  if (enter == fs_window_applied_) {
    LayoutChildren();
    return;
  }
  fs_window_applied_ = enter;

  if (enter) {
    saved_style_ = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
    saved_ex_style_ = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
    saved_placement_.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd_, &saved_placement_);

    HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(MONITORINFO)};
    GetMonitorInfoW(mon, &mi);

    if (address_edit_) ShowWindow(address_edit_, SW_HIDE);

    SetWindowLongPtrW(hwnd_, GWL_STYLE,
                      (saved_style_ & ~(WS_CAPTION | WS_THICKFRAME)) | WS_POPUP);
    SetWindowPos(hwnd_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  } else {
    SetWindowLongPtrW(hwnd_, GWL_STYLE, saved_style_);
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, saved_ex_style_);
    SetWindowPlacement(hwnd_, &saved_placement_);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                     SWP_FRAMECHANGED);
    if (address_edit_) ShowWindow(address_edit_, SW_SHOW);
  }

  LayoutChildren();
  InvalidateChrome();
}

RECT MainWindow::GetBrowserViewportRect() const {
  RECT rc{};
  GetClientRect(hwnd_, &rc);
  const int chrome_px = static_cast<int>(
      std::round(renderer_.GetChromeHeightDip(IsFullscreen()) * DpiScale()));
  rc.top = std::min<LONG>(rc.bottom, chrome_px);
  return rc;
}

void MainWindow::LayoutChildren() {
  if (!hwnd_) return;

  const bool fs = IsFullscreen();
  if (address_edit_) {
    if (fs) {
      ShowWindow(address_edit_, SW_HIDE);
    } else {
      renderer_.HitTest(0.0f, 0.0f, BuildChromeState());
      const D2D1_RECT_F er = renderer_.GetAddressEditDipRect();
      const float s = DpiScale();
      SetWindowPos(
          address_edit_, nullptr, static_cast<int>(std::round(er.left * s)),
          static_cast<int>(std::round(er.top * s)),
          std::max(10, static_cast<int>(std::round((er.right - er.left) * s))),
          std::max(14, static_cast<int>(std::round((er.bottom - er.top) * s))),
          SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }
  }

  if (auto* tab = ActiveTab(); tab && tab->browser) {
    HWND bh = tab->browser->GetHost()->GetWindowHandle();
    if (bh) {
      const RECT vp = GetBrowserViewportRect();
      SetWindowPos(bh, nullptr, vp.left, vp.top,
                   std::max<LONG>(1, vp.right - vp.left),
                   std::max<LONG>(1, vp.bottom - vp.top),
                   SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }
}

void MainWindow::SyncAddressBarText() {
  if (!address_edit_ || address_focused_) return;
  const auto* tab = ActiveTab();
  SetWindowTextW(address_edit_, tab ? tab->url.c_str() : L"");
}

void MainWindow::NavigateFromAddressBar() {
  if (!address_edit_) return;
  const int len = GetWindowTextLengthW(address_edit_);
  std::wstring text(static_cast<size_t>(len), wchar_t{0});
  if (len > 0) {
    GetWindowTextW(address_edit_, text.data(), len + 1);
  }
  const std::wstring url = NormalizeInputToUrl(text);
  if (auto* tab = ActiveTab(); tab && tab->browser) {
    tab->url = url;
    tab->browser->GetMainFrame()->LoadURL(url);
    SetFocus(tab->browser->GetHost()->GetWindowHandle());
  }
}

ChromeState MainWindow::BuildChromeState() const {
  ChromeState st;
  st.is_maximized = IsZoomed(hwnd_) != FALSE;
  st.is_fullscreen = IsFullscreen();
  st.address_focused = address_focused_;
  st.hover = hover_;
  st.tabs.reserve(tabs_.size());
  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    st.tabs.push_back(TabVisual{tabs_[i].id, tabs_[i].title,
                                tabs_[i].is_loading, i == active_tab_index_});
  }
  if (const auto* active = ActiveTab()) {
    st.can_go_back = active->can_go_back;
    st.can_go_forward = active->can_go_forward;
    st.active_is_loading = active->is_loading;
  }
  return st;
}

void MainWindow::InvalidateChrome() {
  if (!hwnd_ || IsFullscreen()) return;
  RECT rc{};
  GetClientRect(hwnd_, &rc);
  rc.bottom = static_cast<LONG>(
      std::ceil(theme::kTotalChromeHeightDip * DpiScale()));
  InvalidateRect(hwnd_, &rc, FALSE);
}

TabEntry* MainWindow::ActiveTab() {
  if (active_tab_index_ < 0 ||
      active_tab_index_ >= static_cast<int>(tabs_.size())) {
    return nullptr;
  }
  return &tabs_[active_tab_index_];
}

const TabEntry* MainWindow::ActiveTab() const {
  if (active_tab_index_ < 0 ||
      active_tab_index_ >= static_cast<int>(tabs_.size())) {
    return nullptr;
  }
  return &tabs_[active_tab_index_];
}

int MainWindow::FindTabIndexById(int tab_id) const {
  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    if (tabs_[i].id == tab_id) return i;
  }
  return -1;
}

void MainWindow::OnBrowserCreated(int tab_id, CefRefPtr<CefBrowser> browser) {
  const int idx = FindTabIndexById(tab_id);
  if (idx < 0) return;
  tabs_[idx].browser = browser;
  if (idx == active_tab_index_) {
    LayoutChildren();
  } else {
    if (HWND bh = browser->GetHost()->GetWindowHandle()) {
      ShowWindow(bh, SW_HIDE);
    }
  }
}

void MainWindow::OnBrowserClosed(int tab_id, CefRefPtr<CefBrowser> browser) {
  const int idx = FindTabIndexById(tab_id);
  if (idx >= 0) {
    if (tabs_[idx].client) tabs_[idx].client->DetachDelegate();
    tabs_.erase(tabs_.begin() + idx);
    if (active_tab_index_ >= static_cast<int>(tabs_.size())) {
      active_tab_index_ = static_cast<int>(tabs_.size()) - 1;
    }
  }

  if (tabs_.empty()) {
    if (is_closing_) {
      DestroyWindow(hwnd_);
    } else {
      PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    }
    return;
  }

  if (!is_closing_) {
    SelectTab(active_tab_index_);
  }
}

void MainWindow::OnTitleChanged(int tab_id, const std::wstring& title) {
  const int idx = FindTabIndexById(tab_id);
  if (idx < 0) return;
  tabs_[idx].title = title;
  if (idx == active_tab_index_) {
    SetWindowTextW(hwnd_, (title + L" - " + ZERG_APP_NAME).c_str());
  }
  InvalidateChrome();
}

void MainWindow::OnAddressChanged(int tab_id, const std::wstring& url) {
  const int idx = FindTabIndexById(tab_id);
  if (idx < 0) return;
  tabs_[idx].url = url;
  if (idx == active_tab_index_) {
    SyncAddressBarText();
  }
}

void MainWindow::OnLoadingStateChanged(int tab_id,
                                       bool is_loading,
                                       bool can_go_back,
                                       bool can_go_forward) {
  const int idx = FindTabIndexById(tab_id);
  if (idx < 0) return;
  tabs_[idx].is_loading = is_loading;
  tabs_[idx].can_go_back = can_go_back;
  tabs_[idx].can_go_forward = can_go_forward;
  if (idx == active_tab_index_) {
    InvalidateChrome();
  }
}

void MainWindow::OnHtmlFullscreenChanged(int tab_id, bool fullscreen) {
  if (FindTabIndexById(tab_id) == active_tab_index_) {
    SetHtmlFullscreen(fullscreen);
  }
}

void MainWindow::OnOpenUrlInNewTab(const std::wstring& url, bool foreground) {
  CreateTab(url, foreground);
}

bool MainWindow::OnShortcutTriggered(ShortcutCommand cmd) {
  switch (cmd) {
    case ShortcutCommand::NewTab:
      CreateTab(kDefaultHomeUrl, true);
      if (address_edit_) {
        SetFocus(address_edit_);
        SendMessageW(address_edit_, EM_SETSEL, 0, -1);
      }
      return true;
    case ShortcutCommand::CloseTab:
      CloseTab(active_tab_index_);
      return true;
    case ShortcutCommand::ReopenClosedTab:
      ReopenLastClosedTab();
      return true;
    case ShortcutCommand::FocusAddressBar:
      if (!IsFullscreen() && address_edit_) {
        SetFocus(address_edit_);
        SendMessageW(address_edit_, EM_SETSEL, 0, -1);
      }
      return true;
    case ShortcutCommand::Reload:
      if (auto* t = ActiveTab(); t && t->browser) t->browser->Reload();
      return true;
    case ShortcutCommand::HardReload:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->ReloadIgnoreCache();
      }
      return true;
    case ShortcutCommand::ToggleFullscreen:
      ToggleBrowserFullscreen();
      return true;
    case ShortcutCommand::ExitFullscreen:
      if (browser_fullscreen_ && !html_fullscreen_) {
        ToggleBrowserFullscreen();
        return true;
      }
      return false;
    case ShortcutCommand::Back:
      if (auto* t = ActiveTab(); t && t->browser && t->can_go_back) {
        t->browser->GoBack();
      }
      return true;
    case ShortcutCommand::Forward:
      if (auto* t = ActiveTab(); t && t->browser && t->can_go_forward) {
        t->browser->GoForward();
      }
      return true;
    case ShortcutCommand::NextTab:
      if (!tabs_.empty()) {
        SelectTab((active_tab_index_ + 1) % static_cast<int>(tabs_.size()));
      }
      return true;
    case ShortcutCommand::PrevTab:
      if (!tabs_.empty()) {
        SelectTab((active_tab_index_ - 1 + static_cast<int>(tabs_.size())) %
                  static_cast<int>(tabs_.size()));
      }
      return true;
    default: {
      const int idx =
          static_cast<int>(cmd) - static_cast<int>(ShortcutCommand::SelectTab1);
      if (idx >= 0 && idx < 9 && !tabs_.empty()) {
        SelectTab(idx == 8 ? static_cast<int>(tabs_.size()) - 1
                           : std::min(idx, static_cast<int>(tabs_.size()) - 1));
        return true;
      }
      return false;
    }
  }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd,
                                     UINT msg,
                                     WPARAM wp,
                                     LPARAM lp) {
  MainWindow* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  } else {
    self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  return self ? self->HandleMessage(msg, wp, lp)
              : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK MainWindow::AddressEditProc(HWND hwnd,
                                             UINT msg,
                                             WPARAM wp,
                                             LPARAM lp,
                                             UINT_PTR /*subclass_id*/,
                                             DWORD_PTR ref_data) {
  auto* self = reinterpret_cast<MainWindow*>(ref_data);
  if (msg == WM_KEYDOWN && wp == VK_RETURN) {
    self->NavigateFromAddressBar();
    return 0;
  }
  if (msg == WM_CHAR && wp == VK_RETURN) {
    return 0;
  }
  if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
    if (auto* t = self->ActiveTab(); t && t->browser) {
      self->SyncAddressBarText();
      SetFocus(t->browser->GetHost()->GetWindowHandle());
    }
    return 0;
  }
  if (msg == WM_SETFOCUS) {
    self->address_focused_ = true;
    self->InvalidateChrome();
  } else if (msg == WM_KILLFOCUS) {
    self->address_focused_ = false;
    self->SyncAddressBarText();
    self->InvalidateChrome();
  }
  return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_NCCALCSIZE: {
      if (wp == TRUE && !IsFullscreen()) {
        auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
        if (IsZoomed(hwnd_)) {
          const int pad = GetSystemMetrics(SM_CXSIZEFRAME) +
                          GetSystemMetrics(SM_CXPADDEDBORDER);
          params->rgrc[0].left += pad;
          params->rgrc[0].top += pad;
          params->rgrc[0].right -= pad;
          params->rgrc[0].bottom -= pad;
        }
        return 0;
      }
      break;
    }

    case WM_NCHITTEST: {
      if (IsFullscreen()) return HTCLIENT;

      POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      RECT wr{};
      GetWindowRect(hwnd_, &wr);

      if (!IsZoomed(hwnd_)) {
        const int border = static_cast<int>(std::round(6.0f * DpiScale()));
        const bool left = pt.x < wr.left + border;
        const bool right = pt.x >= wr.right - border;
        const bool top = pt.y < wr.top + border;
        const bool bottom = pt.y >= wr.bottom - border;

        if (top && left) return HTTOPLEFT;
        if (top && right) return HTTOPRIGHT;
        if (bottom && left) return HTBOTTOMLEFT;
        if (bottom && right) return HTBOTTOMRIGHT;
        if (top) return HTTOP;
        if (bottom) return HTBOTTOM;
        if (left) return HTLEFT;
        if (right) return HTRIGHT;
      }

      ScreenToClient(hwnd_, &pt);
      const auto hit = renderer_.HitTest(pt.x / DpiScale(), pt.y / DpiScale(),
                                         BuildChromeState());
      if (hit.zone == ChromeHitZone::Caption) return HTCAPTION;
      return HTCLIENT;
    }

    case WM_SIZE: {
      if (wp != SIZE_MINIMIZED) {
        const UINT w = LOWORD(lp);
        const UINT h = HIWORD(lp);
        renderer_.Resize(w, h, dpi_);
        LayoutChildren();
        InvalidateChrome();
      }
      return 0;
    }

    case WM_DPICHANGED: {
      dpi_ = static_cast<float>(HIWORD(wp));
      const auto* suggested = reinterpret_cast<const RECT*>(lp);
      SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                   suggested->right - suggested->left,
                   suggested->bottom - suggested->top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      UpdateAddressFont();
      RECT rc{};
      GetClientRect(hwnd_, &rc);
      renderer_.Resize(static_cast<UINT>(rc.right - rc.left),
                       static_cast<UINT>(rc.bottom - rc.top), dpi_);
      LayoutChildren();
      InvalidateChrome();
      return 0;
    }

    case WM_ERASEBKGND:
      return 1;

    case WM_PAINT: {
      PAINTSTRUCT ps{};
      BeginPaint(hwnd_, &ps);
      renderer_.Render(BuildChromeState());
      EndPaint(hwnd_, &ps);
      return 0;
    }

    case WM_CTLCOLOREDIT: {
      auto hdc = reinterpret_cast<HDC>(wp);
      SetTextColor(hdc, theme::kEditTextRef);
      SetBkColor(hdc, theme::kEditBgRef);
      return reinterpret_cast<LRESULT>(address_bg_brush_);
    }

    case WM_MOUSEMOVE: {
      if (!tracking_mouse_) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&tme);
        tracking_mouse_ = true;
      }
      const float x = GET_X_LPARAM(lp) / DpiScale();
      const float y = GET_Y_LPARAM(lp) / DpiScale();
      const auto hit = renderer_.HitTest(x, y, BuildChromeState());
      if (hit.zone != hover_.zone || hit.tab_index != hover_.tab_index) {
        hover_ = hit;
        InvalidateChrome();
      }
      return 0;
    }

    case WM_MOUSELEAVE: {
      tracking_mouse_ = false;
      hover_ = {};
      InvalidateChrome();
      return 0;
    }

    case WM_LBUTTONUP: {
      const float x = GET_X_LPARAM(lp) / DpiScale();
      const float y = GET_Y_LPARAM(lp) / DpiScale();
      const auto hit = renderer_.HitTest(x, y, BuildChromeState());
      switch (hit.zone) {
        case ChromeHitZone::Tab:
          SelectTab(hit.tab_index);
          break;
        case ChromeHitZone::TabClose:
          CloseTab(hit.tab_index);
          break;
        case ChromeHitZone::NewTab:
          OnShortcutTriggered(ShortcutCommand::NewTab);
          break;
        case ChromeHitZone::BtnMinimize:
          ShowWindow(hwnd_, SW_MINIMIZE);
          break;
        case ChromeHitZone::BtnMaximize:
          ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
          break;
        case ChromeHitZone::BtnClose:
          PostMessageW(hwnd_, WM_CLOSE, 0, 0);
          break;
        case ChromeHitZone::BtnBack:
          OnShortcutTriggered(ShortcutCommand::Back);
          break;
        case ChromeHitZone::BtnForward:
          OnShortcutTriggered(ShortcutCommand::Forward);
          break;
        case ChromeHitZone::BtnReload:
          if (auto* t = ActiveTab(); t && t->browser) {
            if (t->is_loading) {
              t->browser->StopLoad();
            } else {
              t->browser->Reload();
            }
          }
          break;
        case ChromeHitZone::BtnFullscreen:
          ToggleBrowserFullscreen();
          break;
        case ChromeHitZone::AddressBar:
          OnShortcutTriggered(ShortcutCommand::FocusAddressBar);
          break;
        default:
          break;
      }
      return 0;
    }

    case WM_MBUTTONUP: {
      const float x = GET_X_LPARAM(lp) / DpiScale();
      const float y = GET_Y_LPARAM(lp) / DpiScale();
      const auto hit = renderer_.HitTest(x, y, BuildChromeState());
      if (hit.zone == ChromeHitZone::Tab ||
          hit.zone == ChromeHitZone::TabClose) {
        CloseTab(hit.tab_index);
      }
      return 0;
    }

    case WM_CLOSE: {
      if (!is_closing_ && !tabs_.empty()) {
        is_closing_ = true;
        bool any_live = false;
        for (auto& tab : tabs_) {
          if (tab.browser) {
            any_live = true;
            tab.browser->GetHost()->CloseBrowser(true);
          }
        }
        if (any_live) return 0;
      }
      DestroyWindow(hwnd_);
      return 0;
    }

    case WM_DESTROY: {
      CefQuitMessageLoop();
      return 0;
    }

    default:
      break;
  }

  return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace zerg
