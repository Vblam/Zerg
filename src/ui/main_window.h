#pragma once

#include <windows.h>
#include <deque>
#include <string>
#include <vector>

#include "cef/browser_client.h"
#include "ui/chrome_renderer.h"

namespace zerg {

struct TabEntry {
  int id = 0;
  std::wstring url;
  std::wstring title = L"New Tab";
  bool is_loading = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  bool is_sleeping = false;
  ULONGLONG last_active_tick = 0;
  CefRefPtr<BrowserClient> client;
  CefRefPtr<CefBrowser> browser;
};

class MainWindow final : public BrowserClientDelegate {
 public:
  MainWindow() = default;
  ~MainWindow() override;

  bool Create(HINSTANCE instance, int cmd_show);
  HWND hwnd() const { return hwnd_; }

  void CreateTab(const std::wstring& url, bool foreground = true);
  void CloseTab(int index);
  void SelectTab(int index);
  void ReopenLastClosedTab();

  void ToggleBrowserFullscreen();
  void SetHtmlFullscreen(bool enable);

  // BrowserClientDelegate
  void OnBrowserCreated(int tab_id, CefRefPtr<CefBrowser> browser) override;
  void OnBrowserClosed(int tab_id, CefRefPtr<CefBrowser> browser) override;
  void OnTitleChanged(int tab_id, const std::wstring& title) override;
  void OnAddressChanged(int tab_id, const std::wstring& url) override;
  void OnLoadingStateChanged(int tab_id,
                             bool is_loading,
                             bool can_go_back,
                             bool can_go_forward) override;
  void OnHtmlFullscreenChanged(int tab_id, bool fullscreen) override;
  void OnOpenUrlInNewTab(const std::wstring& url, bool foreground) override;
  bool OnShortcutTriggered(ShortcutCommand cmd) override;

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  static LRESULT CALLBACK AddressEditProc(HWND hwnd,
                                          UINT msg,
                                          WPARAM wp,
                                          LPARAM lp,
                                          UINT_PTR subclass_id,
                                          DWORD_PTR ref_data);

  LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
  void CreateAddressBar();
  void UpdateAddressFont();
  void LayoutChildren();
  void SyncAddressBarText();
  void NavigateFromAddressBar();
  void ApplyFullscreenTransition(bool enter);
  bool IsFullscreen() const { return browser_fullscreen_ || html_fullscreen_; }

  ChromeState BuildChromeState() const;
  void InvalidateChrome();
  TabEntry* ActiveTab();
  const TabEntry* ActiveTab() const;
  int FindTabIndexById(int tab_id) const;
  RECT GetBrowserViewportRect() const;
  float DpiScale() const { return dpi_ / 96.0f; }

  HINSTANCE instance_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND address_edit_ = nullptr;
  HFONT address_font_ = nullptr;
  HBRUSH address_bg_brush_ = nullptr;
  float dpi_ = 96.0f;

  ChromeRenderer renderer_;
  ChromeHitResult hover_{};
  bool tracking_mouse_ = false;
  bool address_focused_ = false;

  bool browser_fullscreen_ = false;
  bool html_fullscreen_ = false;
  bool fs_window_applied_ = false;
  DWORD saved_style_ = 0;
  DWORD saved_ex_style_ = 0;
  WINDOWPLACEMENT saved_placement_{sizeof(WINDOWPLACEMENT)};

  int next_tab_id_ = 1;
  int active_tab_index_ = -1;
  bool is_closing_ = false;
  std::vector<TabEntry> tabs_;
  std::deque<std::wstring> closed_urls_;
};

}  // namespace zerg
