#include "ui/main_window.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <fstream>

#include "cef/zerg_scheme.h"
#include "core/adblock.h"
#include "core/bookmarks.h"
#include "core/content_scripts.h"
#include "core/downloads.h"
#include "core/history.h"
#include "core/multistream_server.h"
#include "core/paths.h"
#include "core/settings.h"
#include "core/stats.h"
#include "core/tiles.h"
#include "core/updater.h"
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "resource.h"
#include "ui/theme.h"
#include "version.h"

namespace zerg {

namespace {

constexpr wchar_t kWindowClassName[] = L"ZergBrowserMainWindow";
constexpr UINT_PTR kAddressEditSubclassId = 1;
constexpr UINT_PTR kFindEditSubclassId = 2;
constexpr UINT_PTR kSleepTimerId = 1001;
constexpr UINT_PTR kStatsTimerId = 1002;
constexpr UINT kWmAppRefreshUi = WM_APP + 10;
constexpr UINT kWmAppQuitForUpdate = WM_APP + 11;

enum TabMenuId : UINT {
  kTabCmdReload = 4001,
  kTabCmdDuplicate,
  kTabCmdCopyCleanUrl,
  kTabCmdMute,
  kTabCmdSleep,
  kTabCmdClose,
  kTabCmdCloseOthers,
  kTabCmdReopenClosed,
};

void CopyTextToClipboard(HWND hwnd, const std::wstring& text) {
  if (!OpenClipboard(hwnd)) return;
  EmptyClipboard();
  const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
  HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (hmem) {
    void* ptr = GlobalLock(hmem);
    if (ptr) {
      std::memcpy(ptr, text.c_str(), bytes);
      GlobalUnlock(hmem);
      SetClipboardData(CF_UNICODETEXT, hmem);
    } else {
      GlobalFree(hmem);
    }
  }
  CloseClipboard();
}

std::wstring NormalizeInputToUrl(const std::wstring& raw) {
  std::wstring s = raw;
  while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
  while (!s.empty() && iswspace(s.back())) s.pop_back();
  if (s.empty()) {
    return util::Utf8ToWide(SettingsStore::Instance().Get().homepage);
  }
  if (s == L"zerg://multi" || s == L"zerg://multistream") {
    return MultistreamServer::Instance().BuildUrl();
  }
  if (s.find(L"://") != std::wstring::npos ||
      s.rfind(L"about:", 0) == 0 ||
      s.rfind(L"chrome:", 0) == 0) {
    return s;
  }
  const bool has_space = (s.find(L' ') != std::wstring::npos);
  const bool has_dot = (s.find(L'.') != std::wstring::npos);
  const bool is_localhost = (s.rfind(L"localhost", 0) == 0 || s.rfind(L"127.0.0.1", 0) == 0);
  if (!has_space && (has_dot || is_localhost)) {
    return (is_localhost ? L"http://" : L"https://") + s;
  }
  return SettingsStore::Instance().BuildSearchUrl(s);
}

}  // namespace

MainWindow::~MainWindow() {
  Stats::Instance().StopRamMonitor();
  MultistreamServer::Instance().Stop();
  if (ui_font_) DeleteObject(ui_font_);
  if (edit_bg_brush_) DeleteObject(edit_bg_brush_);
}

void MainWindow::RefreshThemeBrushes() {
  const auto pal = theme::GetPalette(SettingsStore::Instance().Get().theme);
  edit_bg_ref_ = pal.edit_bg_ref;
  edit_text_ref_ = pal.edit_text_ref;
  if (edit_bg_brush_) DeleteObject(edit_bg_brush_);
  edit_bg_brush_ = CreateSolidBrush(edit_bg_ref_);
  if (address_edit_) InvalidateRect(address_edit_, nullptr, TRUE);
}

bool MainWindow::Create(HINSTANCE instance, int cmd_show) {
  instance_ = instance;

  SettingsStore::Instance().Load();
  HistoryStore::Instance().Load();
  BookmarkStore::Instance().Load();
  TileStore::Instance().Load();
  AdblockEngine::Instance().Load();
  Stats::Instance().StartRamMonitor();
  MultistreamServer::Instance().Start();
  RefreshThemeBrushes();

  const auto pal = theme::GetPalette(SettingsStore::Instance().Get().theme);
  HICON app_icon = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_APP_ICON));

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_DBLCLKS;
  wc.lpfnWndProc = &MainWindow::WndProc;
  wc.hInstance = instance_;
  wc.hIcon = app_icon;
  wc.hIconSm = app_icon;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(pal.window_bg_ref);
  wc.lpszClassName = kWindowClassName;
  RegisterClassExW(&wc);

  hwnd_ = CreateWindowExW(
      WS_EX_APPWINDOW, kWindowClassName, ZERG_APP_NAME,
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1360,
      860, nullptr, nullptr, instance_, this);
  if (!hwnd_) return false;

  RegisterZergSchemeHandler(hwnd_);
  AutoUpdater::Instance().SetMainWindow(hwnd_);
  AutoUpdater::Instance().CheckForUpdatesAsync();

  const BOOL dark = TRUE;
  DwmSetWindowAttribute(hwnd_, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark,
                        sizeof(dark));
  const MARGINS margins = {0, 0, 1, 0};
  DwmExtendFrameIntoClientArea(hwnd_, &margins);

  dpi_ = static_cast<float>(GetDpiForWindow(hwnd_));
  if (!renderer_.Initialize(hwnd_)) return false;

  CreateEditControls();

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  renderer_.Resize(static_cast<UINT>(rc.right - rc.left),
                   static_cast<UINT>(rc.bottom - rc.top), dpi_);
  LayoutChildren();

  ShowWindow(hwnd_, cmd_show);
  UpdateWindow(hwnd_);

  SetTimer(hwnd_, kSleepTimerId, 60000, nullptr);
  SetTimer(hwnd_, kStatsTimerId, 5000, nullptr);

  if (!SettingsStore::Instance().Get().session_restore || !RestoreSession()) {
    CreateTab(util::Utf8ToWide(SettingsStore::Instance().Get().homepage), true);
  }
  return true;
}

void MainWindow::CreateEditControls() {
  address_edit_ = CreateWindowExW(
      0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
      0, 0, 200, 22, hwnd_, nullptr, instance_, nullptr);
  SetWindowSubclass(address_edit_, &MainWindow::AddressEditProc,
                    kAddressEditSubclassId, reinterpret_cast<DWORD_PTR>(this));

  find_edit_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | ES_LEFT,
      0, 0, 220, 26, hwnd_, nullptr, instance_, nullptr);
  SetWindowSubclass(find_edit_, &MainWindow::FindEditProc,
                    kFindEditSubclassId, reinterpret_cast<DWORD_PTR>(this));

  UpdateEditFonts();
}

void MainWindow::UpdateEditFonts() {
  if (ui_font_) {
    DeleteObject(ui_font_);
    ui_font_ = nullptr;
  }
  const int px = -static_cast<int>(std::round(13.0f * DpiScale()));
  ui_font_ = CreateFontW(px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
  if (address_edit_ && ui_font_) {
    SendMessageW(address_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
  }
  if (find_edit_ && ui_font_) {
    SendMessageW(find_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
  }
}

void MainWindow::SpawnBrowserForTab(int index) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;
  auto& tab = tabs_[index];
  tab.is_sleeping = false;
  tab.last_active_tick = GetTickCount64();
  tab.client = new BrowserClient(tab.id, this);

  const RECT vp = GetBrowserViewportRect();
  CefWindowInfo window_info;
  window_info.SetAsChild(
      hwnd_, CefRect(vp.left, vp.top, std::max<LONG>(1, vp.right - vp.left),
                     std::max<LONG>(1, vp.bottom - vp.top)));
  window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

  CefBrowserSettings browser_settings;
  browser_settings.background_color = CefColorSetARGB(255, 7, 6, 13);

  CefBrowserHost::CreateBrowser(window_info, tab.client, tab.url,
                                browser_settings, nullptr, nullptr);
}

void MainWindow::CreateTab(const std::wstring& url, bool foreground) {
  TabEntry entry;
  entry.id = next_tab_id_++;
  entry.url = url.empty()
                  ? util::Utf8ToWide(SettingsStore::Instance().Get().homepage)
                  : url;
  entry.title = L"Loading...";
  entry.last_active_tick = GetTickCount64();

  tabs_.push_back(std::move(entry));
  const int new_index = static_cast<int>(tabs_.size()) - 1;

  if (foreground || active_tab_index_ < 0) {
    SelectTab(new_index);
  } else {
    InvalidateChrome();
  }

  SpawnBrowserForTab(new_index);
}

void MainWindow::OpenOrFocusInternalTab(const std::wstring& zerg_url) {
  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    if (tabs_[i].url.rfind(zerg_url, 0) == 0) {
      SelectTab(i);
      return;
    }
  }
  CreateTab(zerg_url, true);
}

void MainWindow::SelectTab(int index) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;
  active_tab_index_ = index;
  tabs_[index].last_active_tick = GetTickCount64();

  if (tabs_[index].is_sleeping && !tabs_[index].browser) {
    SpawnBrowserForTab(index);
  }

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

  if (!tabs_[index].url.empty() && tabs_[index].url.rfind(L"zerg://", 0) != 0) {
    closed_urls_.push_back(tabs_[index].url);
    if (closed_urls_.size() > 25) closed_urls_.pop_front();
  }

  if (tabs_.size() == 1) {
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    return;
  }

  auto browser = tabs_[index].browser;
  if (browser) {
    tabs_[index].is_sleeping = false;
    browser->GetHost()->CloseBrowser(true);
  } else {
    tabs_.erase(tabs_.begin() + index);
    if (active_tab_index_ >= static_cast<int>(tabs_.size())) {
      active_tab_index_ = static_cast<int>(tabs_.size()) - 1;
    }
    SelectTab(active_tab_index_);
  }
}

void MainWindow::SleepTab(int index) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;
  if (index == active_tab_index_) return;
  auto& t = tabs_[index];
  if (t.is_sleeping || !t.browser) return;
  if (t.url.rfind(L"zerg://", 0) == 0) return;
  t.is_sleeping = true;
  t.browser->GetHost()->CloseBrowser(true);
}

void MainWindow::SleepAllBackgroundTabs() {
  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    if (i != active_tab_index_) SleepTab(i);
  }
  InvalidateChrome();
}

void MainWindow::ReopenLastClosedTab() {
  if (closed_urls_.empty()) return;
  std::wstring url = closed_urls_.back();
  closed_urls_.pop_back();
  CreateTab(url, true);
}

void MainWindow::CopyCleanActiveUrl() {
  if (const auto* t = ActiveTab(); t && !t->url.empty()) {
    const std::string clean =
        AdblockEngine::StripTrackingParams(util::WideToUtf8(t->url));
    CopyTextToClipboard(hwnd_, util::Utf8ToWide(clean));
  }
}

void MainWindow::ShowTabContextMenu(int index, POINT screen_pt) {
  if (index < 0 || index >= static_cast<int>(tabs_.size())) return;
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  AppendMenuW(menu, MF_STRING, kTabCmdReload, L"Reload Tab");
  AppendMenuW(menu, MF_STRING, kTabCmdDuplicate, L"Duplicate Tab");
  AppendMenuW(menu, MF_STRING, kTabCmdCopyCleanUrl, L"Copy Clean URL");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kTabCmdMute,
              tabs_[index].is_muted ? L"Unmute Tab" : L"Mute Tab");
  if (index != active_tab_index_ && !tabs_[index].is_sleeping) {
    AppendMenuW(menu, MF_STRING, kTabCmdSleep, L"Sleep Tab (Free RAM)");
  }
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kTabCmdClose, L"Close Tab");
  if (tabs_.size() > 1) {
    AppendMenuW(menu, MF_STRING, kTabCmdCloseOthers, L"Close Other Tabs");
  }
  if (!closed_urls_.empty()) {
    AppendMenuW(menu, MF_STRING, kTabCmdReopenClosed, L"Reopen Closed Tab");
  }

  const UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                  screen_pt.x, screen_pt.y, 0, hwnd_, nullptr);
  DestroyMenu(menu);

  if (index >= static_cast<int>(tabs_.size())) return;
  switch (cmd) {
    case kTabCmdReload:
      if (tabs_[index].browser) tabs_[index].browser->Reload();
      break;
    case kTabCmdDuplicate:
      CreateTab(tabs_[index].url, true);
      break;
    case kTabCmdCopyCleanUrl: {
      const std::string clean =
          AdblockEngine::StripTrackingParams(util::WideToUtf8(tabs_[index].url));
      CopyTextToClipboard(hwnd_, util::Utf8ToWide(clean));
      break;
    }
    case kTabCmdMute:
      tabs_[index].is_muted = !tabs_[index].is_muted;
      if (tabs_[index].browser) {
        tabs_[index].browser->GetHost()->SetAudioMuted(tabs_[index].is_muted);
      }
      InvalidateChrome();
      break;
    case kTabCmdSleep:
      SleepTab(index);
      break;
    case kTabCmdClose:
      CloseTab(index);
      break;
    case kTabCmdCloseOthers: {
      const int keep_id = tabs_[index].id;
      for (int i = static_cast<int>(tabs_.size()) - 1; i >= 0; --i) {
        if (tabs_[i].id != keep_id) CloseTab(i);
      }
      break;
    }
    case kTabCmdReopenClosed:
      ReopenLastClosedTab();
      break;
    default:
      break;
  }
}

void MainWindow::SaveSession() const {
  const auto path = util::GetUserDataDir() / L"session.tsv";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  out << active_tab_index_ << "\n";
  for (const auto& t : tabs_) {
    if (!t.url.empty()) {
      out << util::SanitizeTsvField(util::WideToUtf8(t.url)) << "\n";
    }
  }
}

bool MainWindow::RestoreSession() {
  const auto path = util::GetUserDataDir() / L"session.tsv";
  std::ifstream in(path);
  if (!in) return false;
  std::string line;
  if (!std::getline(in, line)) return false;
  const int saved_active = atoi(line.c_str());

  std::vector<std::wstring> urls;
  while (std::getline(in, line)) {
    if (!line.empty()) urls.push_back(util::Utf8ToWide(line));
  }
  if (urls.empty()) return false;

  for (size_t i = 0; i < urls.size(); ++i) {
    CreateTab(urls[i], static_cast<int>(i) == saved_active);
  }
  if (saved_active >= 0 && saved_active < static_cast<int>(tabs_.size())) {
    SelectTab(saved_active);
  }
  return true;
}

void MainWindow::CheckIdleTabsForSleep() {
  const int mins = SettingsStore::Instance().Get().sleep_minutes;
  if (mins <= 0) return;
  const ULONGLONG threshold = static_cast<ULONGLONG>(mins) * 60000ULL;
  const ULONGLONG now = GetTickCount64();

  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    if (i == active_tab_index_) continue;
    auto& t = tabs_[i];
    if (t.is_sleeping || !t.browser || t.is_playing_audio) continue;
    if (t.url.rfind(L"zerg://", 0) == 0) continue;
    if (now - t.last_active_tick >= threshold) {
      SleepTab(i);
    }
  }
}

void MainWindow::ToggleBrowserFullscreen() {
  if (IsFullscreen()) {
    ExitAllFullscreen();
  } else {
    browser_fullscreen_ = true;
    ApplyFullscreenTransition(true);
  }
}

void MainWindow::ExitAllFullscreen() {
  const bool was_html = html_fullscreen_;
  html_fullscreen_ = false;
  browser_fullscreen_ = false;
  // Snap native window back FIRST so Esc feels instant with zero JS round-trip wait.
  ApplyFullscreenTransition(false);
  if (was_html) {
    if (auto* tab = ActiveTab(); tab && tab->browser) {
      tab->browser->GetMainFrame()->ExecuteJavaScript(
          "if (document.fullscreenElement) document.exitFullscreen();", "", 0);
    }
  }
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

  // Kill DWM's ~250ms window morph animation and suppress intermediate repaints
  // so enter/exit snaps in a single frame with zero black flash or skew.
  BOOL disable_anim = TRUE;
  DwmSetWindowAttribute(hwnd_, DWMWA_TRANSITIONS_FORCEDISABLED, &disable_anim,
                        sizeof(disable_anim));
  SendMessageW(hwnd_, WM_SETREDRAW, FALSE, 0);

  if (enter) {
    saved_style_ = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
    saved_ex_style_ = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
    saved_placement_.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd_, &saved_placement_);

    HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(MONITORINFO)};
    GetMonitorInfoW(mon, &mi);

    if (address_edit_) ShowWindow(address_edit_, SW_HIDE);
    if (find_edit_) ShowWindow(find_edit_, SW_HIDE);

    SetWindowLongPtrW(hwnd_, GWL_STYLE,
                      (saved_style_ & ~(WS_CAPTION | WS_THICKFRAME)) | WS_POPUP);
    SetWindowPos(hwnd_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS |
                     SWP_FRAMECHANGED);
  } else {
    SetWindowLongPtrW(hwnd_, GWL_STYLE, saved_style_);
    const DWORD cur_ex = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
    if (cur_ex != saved_ex_style_) {
      SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, saved_ex_style_);
    }
    SetWindowPlacement(hwnd_, &saved_placement_);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                     SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_FRAMECHANGED);
    if (address_edit_) ShowWindow(address_edit_, SW_SHOWNOACTIVATE);
  }

  LayoutChildren();
  SendMessageW(hwnd_, WM_SETREDRAW, TRUE, 0);
  RedrawWindow(hwnd_, nullptr, nullptr,
               RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);

  disable_anim = FALSE;
  DwmSetWindowAttribute(hwnd_, DWMWA_TRANSITIONS_FORCEDISABLED, &disable_anim,
                        sizeof(disable_anim));
}

void MainWindow::ToggleFindBar(bool show) {
  find_visible_ = show;
  if (!find_edit_) return;
  if (show) {
    LayoutChildren();
    ShowWindow(find_edit_, SW_SHOW);
    SetWindowPos(find_edit_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetFocus(find_edit_);
    SendMessageW(find_edit_, EM_SETSEL, 0, -1);
  } else {
    ShowWindow(find_edit_, SW_HIDE);
    if (auto* t = ActiveTab(); t && t->browser) {
      t->browser->GetHost()->StopFinding(true);
      SetFocus(t->browser->GetHost()->GetWindowHandle());
    }
  }
}

void MainWindow::RunFind(bool forward, bool find_next) {
  if (!find_edit_) return;
  const int len = GetWindowTextLengthW(find_edit_);
  std::wstring query(static_cast<size_t>(len), wchar_t{0});
  if (len > 0) GetWindowTextW(find_edit_, query.data(), len + 1);
  if (auto* t = ActiveTab(); t && t->browser) {
    if (query.empty()) {
      t->browser->GetHost()->StopFinding(true);
    } else {
      t->browser->GetHost()->Find(query, forward, false, find_next);
    }
  }
}

RECT MainWindow::GetBrowserViewportRect() const {
  RECT rc{};
  GetClientRect(hwnd_, &rc);
  const bool show_bm = SettingsStore::Instance().Get().show_bookmarks_bar;
  const int chrome_px = static_cast<int>(std::round(
      renderer_.GetChromeHeightDip(IsFullscreen(), show_bm) * DpiScale()));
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

  const RECT vp = GetBrowserViewportRect();
  if (auto* tab = ActiveTab(); tab && tab->browser) {
    HWND bh = tab->browser->GetHost()->GetWindowHandle();
    if (bh) {
      SetWindowPos(bh, nullptr, vp.left, vp.top,
                   std::max<LONG>(1, vp.right - vp.left),
                   std::max<LONG>(1, vp.bottom - vp.top),
                   SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }

  if (find_edit_ && find_visible_ && !fs) {
    const int fw = static_cast<int>(std::round(240.0f * DpiScale()));
    const int fh = static_cast<int>(std::round(28.0f * DpiScale()));
    const int pad = static_cast<int>(std::round(16.0f * DpiScale()));
    SetWindowPos(find_edit_, HWND_TOP, vp.right - fw - pad, vp.top + pad, fw,
                 fh, SWP_SHOWWINDOW | SWP_NOACTIVATE);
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
  if (len > 0) GetWindowTextW(address_edit_, text.data(), len + 1);

  // Command palette shortcuts via ">cmd" in address bar
  if (text == L">multi") { OnShortcutTriggered(ShortcutCommand::OpenMultistream); return; }
  if (text == L">shields") { OnShortcutTriggered(ShortcutCommand::OpenShields); return; }
  if (text == L">settings") { OnShortcutTriggered(ShortcutCommand::OpenSettings); return; }
  if (text == L">history") { OnShortcutTriggered(ShortcutCommand::OpenHistory); return; }
  if (text == L">downloads") { OnShortcutTriggered(ShortcutCommand::OpenDownloads); return; }
  if (text == L">updates") { OnShortcutTriggered(ShortcutCommand::OpenUpdates); return; }
  if (text == L">dark") { OnShortcutTriggered(ShortcutCommand::ToggleForceDark); return; }
  if (text == L">pip") { OnShortcutTriggered(ShortcutCommand::TogglePip); return; }
  if (text == L">calc") { OnShortcutTriggered(ShortcutCommand::ToggleMiniCalc); return; }
  if (text == L">notes") { OnShortcutTriggered(ShortcutCommand::ToggleScratchpad); return; }
  if (text == L">sleep") { SleepAllBackgroundTabs(); return; }

  const std::wstring url = NormalizeInputToUrl(text);
  if (auto* tab = ActiveTab(); tab && tab->browser) {
    tab->url = url;
    tab->browser->GetMainFrame()->LoadURL(url);
    SetFocus(tab->browser->GetHost()->GetWindowHandle());
  }
}

ChromeState MainWindow::BuildChromeState() const {
  const auto s = SettingsStore::Instance().Get();
  ChromeState st;
  st.theme_name = s.theme;
  st.is_maximized = IsZoomed(hwnd_) != FALSE;
  st.is_fullscreen = IsFullscreen();
  st.show_bookmarks_bar = s.show_bookmarks_bar;
  st.adblock_enabled = s.enable_adblock;
  st.address_focused = address_focused_;
  st.has_active_downloads = DownloadManager::Instance().HasActiveDownloads();
  st.has_update_available = AutoUpdater::Instance().HasUpdateAvailable();
  st.ram_mb = Stats::Instance().RamMb();
  st.ads_blocked = Stats::Instance().AdsBlocked();
  st.hover = hover_;

  st.tabs.reserve(tabs_.size());
  for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
    st.tabs.push_back(TabVisual{tabs_[i].id, tabs_[i].title,
                                tabs_[i].is_loading, i == active_tab_index_,
                                tabs_[i].is_sleeping,
                                tabs_[i].is_playing_audio,
                                tabs_[i].is_muted});
  }

  const auto bms = BookmarkStore::Instance().List();
  st.bookmarks.reserve(bms.size());
  for (const auto& b : bms) {
    st.bookmarks.push_back(BookmarkVisual{b.id, util::Utf8ToWide(b.title),
                                          util::Utf8ToWide(b.url)});
  }

  if (const auto* active = ActiveTab()) {
    st.can_go_back = active->can_go_back;
    st.can_go_forward = active->can_go_forward;
    st.active_is_loading = active->is_loading;
    const std::string u8 = util::WideToUtf8(active->url);
    st.active_is_bookmarked = BookmarkStore::Instance().IsBookmarked(u8);
    st.active_force_dark =
        SettingsStore::Instance().IsForceDarkHost(util::ExtractHost(u8));
  }
  return st;
}

void MainWindow::InvalidateChrome() {
  if (!hwnd_ || IsFullscreen()) return;
  RECT rc{};
  GetClientRect(hwnd_, &rc);
  const bool show_bm = SettingsStore::Instance().Get().show_bookmarks_bar;
  rc.bottom = static_cast<LONG>(std::ceil(
      renderer_.GetChromeHeightDip(false, show_bm) * DpiScale()));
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
    if (tabs_[idx].is_sleeping && !is_closing_) {
      if (tabs_[idx].client) tabs_[idx].client->DetachDelegate();
      tabs_[idx].client = nullptr;
      tabs_[idx].browser = nullptr;
      InvalidateChrome();
      return;
    }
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

  std::wstring clean = title;
  bool playing = false;
  if (clean.size() >= 2 && clean[0] == L'\x200B' && clean[1] == L'\x200C') {
    playing = true;
    clean = clean.substr(2);
  }
  tabs_[idx].is_playing_audio = playing;
  tabs_[idx].title = clean;

  HistoryStore::Instance().Record(util::WideToUtf8(tabs_[idx].url),
                                  util::WideToUtf8(clean));
  if (idx == active_tab_index_) {
    SetWindowTextW(hwnd_, (clean + L" - " + ZERG_APP_NAME).c_str());
  }
  InvalidateChrome();
}

void MainWindow::OnAddressChanged(int tab_id, const std::wstring& url) {
  const int idx = FindTabIndexById(tab_id);
  if (idx < 0) return;
  tabs_[idx].url = url;
  HistoryStore::Instance().Record(util::WideToUtf8(url),
                                  util::WideToUtf8(tabs_[idx].title));
  if (idx == active_tab_index_) {
    SyncAddressBarText();
    InvalidateChrome();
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

void MainWindow::OnDownloadActivity() {
  InvalidateChrome();
}

bool MainWindow::OnShortcutTriggered(ShortcutCommand cmd) {
  switch (cmd) {
    case ShortcutCommand::NewTab:
      CreateTab(util::Utf8ToWide(SettingsStore::Instance().Get().homepage), true);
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
      if (auto* t = ActiveTab(); t && t->browser) t->browser->ReloadIgnoreCache();
      return true;
    case ShortcutCommand::ToggleFullscreen:
      ToggleBrowserFullscreen();
      return true;
    case ShortcutCommand::ExitFullscreen:
      if (find_visible_) {
        ToggleFindBar(false);
        return true;
      }
      if (IsFullscreen()) {
        ExitAllFullscreen();
        return true;
      }
      return false;
    case ShortcutCommand::Back:
      if (auto* t = ActiveTab(); t && t->browser && t->can_go_back) t->browser->GoBack();
      return true;
    case ShortcutCommand::Forward:
      if (auto* t = ActiveTab(); t && t->browser && t->can_go_forward) t->browser->GoForward();
      return true;
    case ShortcutCommand::NextTab:
      if (!tabs_.empty()) SelectTab((active_tab_index_ + 1) % static_cast<int>(tabs_.size()));
      return true;
    case ShortcutCommand::PrevTab:
      if (!tabs_.empty())
        SelectTab((active_tab_index_ - 1 + static_cast<int>(tabs_.size())) %
                  static_cast<int>(tabs_.size()));
      return true;
    case ShortcutCommand::OpenHistory:
      OpenOrFocusInternalTab(L"zerg://history");
      return true;
    case ShortcutCommand::OpenDownloads:
      OpenOrFocusInternalTab(L"zerg://downloads");
      return true;
    case ShortcutCommand::OpenSettings:
      OpenOrFocusInternalTab(L"zerg://settings");
      return true;
    case ShortcutCommand::OpenBookmarks:
      OpenOrFocusInternalTab(L"zerg://bookmarks");
      return true;
    case ShortcutCommand::OpenUpdates:
      OpenOrFocusInternalTab(L"zerg://updates");
      return true;
    case ShortcutCommand::OpenShields:
      OpenOrFocusInternalTab(L"zerg://shields");
      return true;
    case ShortcutCommand::OpenMultistream:
      CreateTab(MultistreamServer::Instance().BuildUrl(), true);
      return true;
    case ShortcutCommand::ToggleBookmark:
      if (auto* t = ActiveTab()) {
        BookmarkStore::Instance().Toggle(util::WideToUtf8(t->url),
                                         util::WideToUtf8(t->title));
        InvalidateChrome();
      }
      return true;
    case ShortcutCommand::ToggleBookmarksBar: {
      auto s = SettingsStore::Instance().Get();
      s.show_bookmarks_bar = !s.show_bookmarks_bar;
      SettingsStore::Instance().Update(s);
      LayoutChildren();
      InvalidateChrome();
      return true;
    }
    case ShortcutCommand::ToggleFindBar:
      ToggleFindBar(!find_visible_);
      return true;
    case ShortcutCommand::ToggleForceDark:
      if (auto* t = ActiveTab(); t && t->browser) {
        const std::string host = util::ExtractHost(util::WideToUtf8(t->url));
        if (!host.empty()) {
          const bool enabled = SettingsStore::Instance().ToggleForceDarkHost(host);
          t->browser->GetMainFrame()->ExecuteJavaScript(
              enabled ? scripts::GetForceDarkApplyScript()
                      : scripts::GetForceDarkRemoveScript(),
              "", 0);
          InvalidateChrome();
        }
      }
      return true;
    case ShortcutCommand::ToggleMuteTab:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->is_muted = !t->is_muted;
        t->browser->GetHost()->SetAudioMuted(t->is_muted);
        InvalidateChrome();
      }
      return true;
    case ShortcutCommand::TogglePip:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetMainFrame()->ExecuteJavaScript(scripts::GetPipToggleScript(), "", 0);
      }
      return true;
    case ShortcutCommand::ToggleMiniCalc:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetMainFrame()->ExecuteJavaScript(scripts::GetMiniCalculatorScript(), "", 0);
      }
      return true;
    case ShortcutCommand::ToggleScratchpad:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetMainFrame()->ExecuteJavaScript(scripts::GetScratchpadScript(), "", 0);
      }
      return true;
    case ShortcutCommand::ToggleMuteMedia:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetMainFrame()->ExecuteJavaScript(scripts::GetToggleMuteMediaScript(), "", 0);
      }
      return true;
    case ShortcutCommand::CyclePlaybackSpeed:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetMainFrame()->ExecuteJavaScript(scripts::GetCycleSpeedScript(), "", 0);
      }
      return true;
    case ShortcutCommand::ZoomIn:
      if (auto* t = ActiveTab(); t && t->browser) {
        auto h = t->browser->GetHost();
        h->SetZoomLevel(std::min(5.0, h->GetZoomLevel() + 0.5));
      }
      return true;
    case ShortcutCommand::ZoomOut:
      if (auto* t = ActiveTab(); t && t->browser) {
        auto h = t->browser->GetHost();
        h->SetZoomLevel(std::max(-5.0, h->GetZoomLevel() - 0.5));
      }
      return true;
    case ShortcutCommand::ZoomReset:
      if (auto* t = ActiveTab(); t && t->browser) {
        t->browser->GetHost()->SetZoomLevel(0.0);
      }
      return true;
    case ShortcutCommand::OpenDevTools:
      if (auto* t = ActiveTab(); t && t->browser) {
        CefWindowInfo wi;
        wi.SetAsPopup(hwnd_, L"Zerg DevTools");
        CefBrowserSettings bs;
        t->browser->GetHost()->ShowDevTools(wi, nullptr, bs, CefPoint());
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

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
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
  if (msg == WM_KEYDOWN) {
    if (wp == VK_RETURN) {
      self->NavigateFromAddressBar();
      return 0;
    }
    if (wp == VK_ESCAPE) {
      if (auto* t = self->ActiveTab(); t && t->browser) {
        self->SyncAddressBarText();
        SetFocus(t->browser->GetHost()->GetWindowHandle());
      }
      return 0;
    }
    if (wp == VK_F11) {
      self->ToggleBrowserFullscreen();
      return 0;
    }
  }
  if (msg == WM_CHAR && wp == VK_RETURN) return 0;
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

LRESULT CALLBACK MainWindow::FindEditProc(HWND hwnd,
                                          UINT msg,
                                          WPARAM wp,
                                          LPARAM lp,
                                          UINT_PTR /*subclass_id*/,
                                          DWORD_PTR ref_data) {
  auto* self = reinterpret_cast<MainWindow*>(ref_data);
  if (msg == WM_KEYDOWN) {
    if (wp == VK_RETURN) {
      const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      self->RunFind(!shift, true);
      return 0;
    }
    if (wp == VK_ESCAPE) {
      self->ToggleFindBar(false);
      return 0;
    }
  }
  if (msg == WM_CHAR && wp == VK_RETURN) return 0;
  const LRESULT res = DefSubclassProc(hwnd, msg, wp, lp);
  if (msg == WM_CHAR || msg == WM_PASTE || (msg == WM_KEYDOWN && wp == VK_BACK)) {
    self->RunFind(true, false);
  }
  return res;
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case kWmAppRefreshUi: {
      RefreshThemeBrushes();
      LayoutChildren();
      InvalidateChrome();
      const auto s = SettingsStore::Instance().Get();
      const std::string sfx_js = scripts::BuildTypingSfxScript(
          s.sfx_pack, s.sfx_enabled ? s.sfx_volume : 0);
      for (const auto& t : tabs_) {
        if (!t.is_sleeping && t.browser) {
          if (auto f = t.browser->GetMainFrame()) {
            f->ExecuteJavaScript(sfx_js, "", 0);
          }
        }
      }
      return 0;
    }

    case kWmAppQuitForUpdate:
      PostMessageW(hwnd_, WM_CLOSE, 0, 0);
      return 0;

    case WM_TIMER:
      if (wp == kSleepTimerId) CheckIdleTabsForSleep();
      else if (wp == kStatsTimerId) InvalidateChrome();
      return 0;

    case WM_KEYDOWN:
      if (wp == VK_F11) { ToggleBrowserFullscreen(); return 0; }
      if (wp == VK_ESCAPE && IsFullscreen()) { ExitAllFullscreen(); return 0; }
      break;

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
        renderer_.Resize(LOWORD(lp), HIWORD(lp), dpi_);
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
      UpdateEditFonts();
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
      SetTextColor(hdc, edit_text_ref_);
      SetBkColor(hdc, edit_bg_ref_);
      return reinterpret_cast<LRESULT>(edit_bg_brush_);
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
      if (hit.zone != hover_.zone || hit.index != hover_.index) {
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
          SelectTab(hit.index);
          break;
        case ChromeHitZone::TabClose:
          CloseTab(hit.index);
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
            if (t->is_loading) t->browser->StopLoad();
            else t->browser->Reload();
          }
          break;
        case ChromeHitZone::BtnCopyUrl:
          CopyCleanActiveUrl();
          break;
        case ChromeHitZone::BtnBookmark:
          OnShortcutTriggered(ShortcutCommand::ToggleBookmark);
          break;
        case ChromeHitZone::BtnPip:
          OnShortcutTriggered(ShortcutCommand::TogglePip);
          break;
        case ChromeHitZone::BtnForceDark:
          OnShortcutTriggered(ShortcutCommand::ToggleForceDark);
          break;
        case ChromeHitZone::BtnMultistream:
          OnShortcutTriggered(ShortcutCommand::OpenMultistream);
          break;
        case ChromeHitZone::BtnRamPill:
          SleepAllBackgroundTabs();
          break;
        case ChromeHitZone::BtnShields:
          OpenOrFocusInternalTab(L"zerg://shields");
          break;
        case ChromeHitZone::BtnDownloads:
          OpenOrFocusInternalTab(L"zerg://downloads");
          break;
        case ChromeHitZone::BtnHistory:
          OpenOrFocusInternalTab(L"zerg://history");
          break;
        case ChromeHitZone::BtnUpdates:
          OpenOrFocusInternalTab(L"zerg://updates");
          break;
        case ChromeHitZone::BtnSettings:
          OpenOrFocusInternalTab(L"zerg://settings");
          break;
        case ChromeHitZone::BtnFullscreen:
          ToggleBrowserFullscreen();
          break;
        case ChromeHitZone::AddressBar:
          OnShortcutTriggered(ShortcutCommand::FocusAddressBar);
          break;
        case ChromeHitZone::BookmarkItem: {
          const auto bms = BookmarkStore::Instance().List();
          if (hit.index >= 0 && hit.index < static_cast<int>(bms.size())) {
            const std::wstring url = util::Utf8ToWide(bms[hit.index].url);
            if (auto* t = ActiveTab(); t && t->browser) {
              t->browser->GetMainFrame()->LoadURL(url);
            } else {
              CreateTab(url, true);
            }
          }
          break;
        }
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
        CloseTab(hit.index);
      } else if (hit.zone == ChromeHitZone::BookmarkItem) {
        const auto bms = BookmarkStore::Instance().List();
        if (hit.index >= 0 && hit.index < static_cast<int>(bms.size())) {
          CreateTab(util::Utf8ToWide(bms[hit.index].url), false);
        }
      }
      return 0;
    }

    case WM_RBUTTONUP: {
      const float x = GET_X_LPARAM(lp) / DpiScale();
      const float y = GET_Y_LPARAM(lp) / DpiScale();
      const auto hit = renderer_.HitTest(x, y, BuildChromeState());
      if (hit.zone == ChromeHitZone::Tab ||
          hit.zone == ChromeHitZone::TabClose) {
        POINT spt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ClientToScreen(hwnd_, &spt);
        ShowTabContextMenu(hit.index, spt);
      } else if (hit.zone == ChromeHitZone::BookmarkItem) {
        const auto bms = BookmarkStore::Instance().List();
        if (hit.index >= 0 && hit.index < static_cast<int>(bms.size())) {
          BookmarkStore::Instance().RemoveById(bms[hit.index].id);
          InvalidateChrome();
        }
      }
      return 0;
    }

    case WM_CLOSE: {
      if (!is_closing_) {
        SaveSession();
        is_closing_ = true;
        bool any_live = false;
        for (auto& tab : tabs_) {
          if (tab.browser) {
            any_live = true;
            tab.is_sleeping = false;
            tab.browser->GetHost()->CloseBrowser(true);
          }
        }
        if (any_live) return 0;
      }
      DestroyWindow(hwnd_);
      return 0;
    }

    case WM_DESTROY: {
      KillTimer(hwnd_, kSleepTimerId);
      KillTimer(hwnd_, kStatsTimerId);
      CefQuitMessageLoop();
      return 0;
    }

    default:
      break;
  }

  return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace zerg
