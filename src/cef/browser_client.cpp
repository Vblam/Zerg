#include "cef/browser_client.h"

#include <windows.h>

#include <filesystem>

#include "core/downloads.h"
#include "core/paths.h"
#include "include/wrapper/cef_helpers.h"

namespace zerg {

BrowserClient::BrowserClient(int tab_id, BrowserClientDelegate* delegate)
    : tab_id_(tab_id), delegate_(delegate) {}

bool BrowserClient::OnBeforePopup(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    int popup_id,
    const CefString& target_url,
    const CefString& target_frame_name,
    CefLifeSpanHandler::WindowOpenDisposition target_disposition,
    bool user_gesture,
    const CefPopupFeatures& popupFeatures,
    CefWindowInfo& windowInfo,
    CefRefPtr<CefClient>& client,
    CefBrowserSettings& settings,
    CefRefPtr<CefDictionaryValue>& extra_info,
    bool* no_javascript_access) {
  CEF_REQUIRE_UI_THREAD();

  if (delegate_ && !target_url.empty()) {
    const bool foreground =
        (target_disposition != CEF_WOD_NEW_BACKGROUND_TAB);
    delegate_->OnOpenUrlInNewTab(target_url.ToWString(), foreground);
    return true;
  }
  return false;
}

void BrowserClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_) {
    delegate_->OnBrowserCreated(tab_id_, browser);
  }
}

bool BrowserClient::DoClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  return false;
}

void BrowserClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_) {
    delegate_->OnBrowserClosed(tab_id_, browser);
  }
}

void BrowserClient::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                    CefRefPtr<CefFrame> frame,
                                    const CefString& url) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_ && frame && frame->IsMain()) {
    delegate_->OnAddressChanged(tab_id_, url.ToWString());
  }
}

void BrowserClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                  const CefString& title) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_) {
    delegate_->OnTitleChanged(tab_id_, title.ToWString());
  }
}

void BrowserClient::OnFullscreenModeChange(CefRefPtr<CefBrowser> browser,
                                           bool fullscreen) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_) {
    delegate_->OnHtmlFullscreenChanged(tab_id_, fullscreen);
  }
}

void BrowserClient::OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                                         bool isLoading,
                                         bool canGoBack,
                                         bool canGoForward) {
  CEF_REQUIRE_UI_THREAD();
  if (delegate_) {
    delegate_->OnLoadingStateChanged(tab_id_, isLoading, canGoBack,
                                     canGoForward);
  }
}

bool BrowserClient::OnPreKeyEvent(CefRefPtr<CefBrowser> browser,
                                  const CefKeyEvent& event,
                                  CefEventHandle os_event,
                                  bool* is_keyboard_shortcut) {
  CEF_REQUIRE_UI_THREAD();

  if (!delegate_ || event.type != KEYEVENT_RAWKEYDOWN) {
    return false;
  }

  const bool ctrl = (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0;
  const bool shift = (event.modifiers & EVENTFLAG_SHIFT_DOWN) != 0;
  const bool alt = (event.modifiers & EVENTFLAG_ALT_DOWN) != 0;
  const int vk = event.windows_key_code;

  auto trigger = [&](ShortcutCommand cmd) -> bool {
    if (delegate_->OnShortcutTriggered(cmd)) {
      if (is_keyboard_shortcut) {
        *is_keyboard_shortcut = true;
      }
      return true;
    }
    return false;
  };

  if (vk == VK_F11 && !ctrl && !alt) {
    return trigger(ShortcutCommand::ToggleFullscreen);
  }
  if (vk == VK_F12 && !ctrl && !alt) {
    return trigger(ShortcutCommand::OpenDevTools);
  }
  if (vk == VK_ESCAPE && !ctrl && !alt && !shift) {
    return trigger(ShortcutCommand::ExitFullscreen);
  }
  if (vk == VK_F5 && !alt) {
    return trigger(ctrl ? ShortcutCommand::HardReload : ShortcutCommand::Reload);
  }

  if (alt && !ctrl && !shift) {
    if (vk == VK_LEFT) return trigger(ShortcutCommand::Back);
    if (vk == VK_RIGHT) return trigger(ShortcutCommand::Forward);
    if (vk == 'D') return trigger(ShortcutCommand::FocusAddressBar);
  }

  if (ctrl && !alt) {
    if (vk == 'T') {
      return trigger(shift ? ShortcutCommand::ReopenClosedTab
                           : ShortcutCommand::NewTab);
    }
    if ((vk == 'W' || vk == VK_F4) && !shift) return trigger(ShortcutCommand::CloseTab);
    if ((vk == 'L' || vk == 'K') && !shift) return trigger(ShortcutCommand::FocusAddressBar);
    if (vk == 'R') {
      return trigger(shift ? ShortcutCommand::HardReload
                           : ShortcutCommand::Reload);
    }
    if (vk == 'H' && !shift) return trigger(ShortcutCommand::OpenHistory);
    if (vk == 'J' && !shift) return trigger(ShortcutCommand::OpenDownloads);
    if (vk == 'D' && !shift) return trigger(ShortcutCommand::ToggleBookmark);
    if (vk == 'F' && !shift) return trigger(ShortcutCommand::ToggleFindBar);
    if (vk == 'B' && shift) return trigger(ShortcutCommand::ToggleBookmarksBar);
    if (vk == 'O' && shift) return trigger(ShortcutCommand::OpenBookmarks);
    if (vk == 'I' && shift) return trigger(ShortcutCommand::OpenDevTools);
    if (vk == VK_OEM_COMMA && !shift) return trigger(ShortcutCommand::OpenSettings);
    if (vk == VK_OEM_PLUS || vk == VK_ADD) return trigger(ShortcutCommand::ZoomIn);
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) return trigger(ShortcutCommand::ZoomOut);
    if ((vk == '0' || vk == VK_NUMPAD0) && !shift) return trigger(ShortcutCommand::ZoomReset);
    if (vk == VK_TAB) {
      return trigger(shift ? ShortcutCommand::PrevTab
                           : ShortcutCommand::NextTab);
    }
    if (vk == VK_NEXT && !shift) return trigger(ShortcutCommand::NextTab);
    if (vk == VK_PRIOR && !shift) return trigger(ShortcutCommand::PrevTab);
    if (!shift && vk >= '1' && vk <= '9') {
      const auto idx = static_cast<int>(ShortcutCommand::SelectTab1) + (vk - '1');
      return trigger(static_cast<ShortcutCommand>(idx));
    }
  }

  return false;
}

bool BrowserClient::OnBeforeDownload(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefDownloadItem> download_item,
    const CefString& suggested_name,
    CefRefPtr<CefBeforeDownloadCallback> callback) {
  CEF_REQUIRE_UI_THREAD();
  const auto target = util::GetDownloadsDir() / suggested_name.ToWString();
  callback->Continue(target.wstring(), false);
  DownloadManager::Instance().Update(download_item, nullptr);
  if (delegate_) delegate_->OnDownloadActivity();
  return true;
}

void BrowserClient::OnDownloadUpdated(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefDownloadItem> download_item,
    CefRefPtr<CefDownloadItemCallback> callback) {
  CEF_REQUIRE_UI_THREAD();
  DownloadManager::Instance().Update(download_item, callback);
  if (delegate_) delegate_->OnDownloadActivity();
}

CefRefPtr<CefResourceRequestHandler> BrowserClient::GetResourceRequestHandler(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    bool is_navigation,
    bool is_download,
    const CefString& request_initiator,
    bool& disable_default_handling) {
  return nullptr;
}

}  // namespace zerg
