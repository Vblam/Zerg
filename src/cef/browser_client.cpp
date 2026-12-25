#include "cef/browser_client.h"

#include <windows.h>

#include <filesystem>

#include "core/adblock.h"
#include "core/content_scripts.h"
#include "core/downloads.h"
#include "core/paths.h"
#include "core/settings.h"
#include "core/stats.h"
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
  // Destroy ONLY this tab's child browser HWND and return true so CEF Alloy
  // never posts WM_CLOSE to the parent MainWindow when closing/sleeping 1 tab.
  if (browser && browser->GetHost()) {
    HWND bh = browser->GetHost()->GetWindowHandle();
    if (bh && IsWindow(bh)) {
      DestroyWindow(bh);
    }
  }
  return true;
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

void BrowserClient::OnLoadStart(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                TransitionType /*transition_type*/) {
  CEF_REQUIRE_UI_THREAD();
  if (!frame) return;
  const std::string url = frame->GetURL().ToString();
  if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return;

  const std::string host = util::ExtractHost(url);
  const auto s = SettingsStore::Instance().Get();

  // Early hooks needed before player scripts initialize
  if (host.find("twitch.tv") != std::string::npos && s.enable_twitch_adblock &&
      !SettingsStore::Instance().IsWhitelistedHost(host)) {
    frame->ExecuteJavaScript(scripts::GetTwitchAdblockScript(), url, 0);
  }
  if (host.find("youtube.com") != std::string::npos && s.enable_adblock &&
      !SettingsStore::Instance().IsWhitelistedHost(host)) {
    frame->ExecuteJavaScript(scripts::GetYouTubeAdblockScript(), url, 0);
  }
  if (frame->IsMain() && SettingsStore::Instance().IsForceDarkHost(host)) {
    frame->ExecuteJavaScript(scripts::GetForceDarkApplyScript(), url, 0);
  }
}

void BrowserClient::OnLoadEnd(CefRefPtr<CefBrowser> browser,
                              CefRefPtr<CefFrame> frame,
                              int /*httpStatusCode*/) {
  CEF_REQUIRE_UI_THREAD();
  if (!frame) return;
  const std::string url = frame->GetURL().ToString();
  const bool is_zerg = (url.rfind("zerg://", 0) == 0);
  if (is_zerg) {
    if (frame->IsMain()) {
      const auto s = SettingsStore::Instance().Get();
      if (s.sfx_enabled) {
        frame->ExecuteJavaScript(
            scripts::BuildTypingSfxScript(s.sfx_pack, s.sfx_volume), url, 0);
      }
    }
    return;
  }
  if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return;

  const std::string host = util::ExtractHost(url);
  const auto s = SettingsStore::Instance().Get();
  const bool whitelisted = SettingsStore::Instance().IsWhitelistedHost(host);

  // Inject into main frames AND Twitch/Kick embed subframes (for Multistream chat & players!)
  if (host.find("twitch.tv") != std::string::npos ||
      host.find("kick.com") != std::string::npos) {
    if (s.enable_seventv) {
      frame->ExecuteJavaScript(scripts::GetSevenTvScript(), url, 0);
    }
    if (host.find("twitch.tv") != std::string::npos) {
      if (s.enable_twitch_adblock && !whitelisted) {
        frame->ExecuteJavaScript(scripts::GetTwitchAdblockScript(), url, 0);
      }
      if (s.enable_twitch_autoclaim) {
        frame->ExecuteJavaScript(scripts::GetTwitchAutoClaimScript(), url, 0);
      }
    }
  }

  if (!frame->IsMain()) return;

  if (host.find("youtube.com") != std::string::npos) {
    if (s.enable_adblock && !whitelisted) {
      frame->ExecuteJavaScript(scripts::GetYouTubeAdblockScript(), url, 0);
    }
    if (s.enable_sponsorblock) {
      frame->ExecuteJavaScript(scripts::GetSponsorBlockScript(), url, 0);
    }
    if (s.youtube_auto_max_quality) {
      frame->ExecuteJavaScript(scripts::GetYouTubeAutoQualityScript(), url, 0);
    }
    frame->ExecuteJavaScript(scripts::GetYouTubeShortcutsFixScript(), url, 0);
  }

  if (s.enable_cookie_dismisser) {
    frame->ExecuteJavaScript(scripts::GetCookieDismisserScript(), url, 0);
  }
  if (SettingsStore::Instance().IsForceDarkHost(host)) {
    frame->ExecuteJavaScript(scripts::GetForceDarkApplyScript(), url, 0);
  }

  frame->ExecuteJavaScript(scripts::GetVideoKeysScript(), url, 0);
  frame->ExecuteJavaScript(scripts::GetShiftScrollVolumeScript(), url, 0);
  frame->ExecuteJavaScript(scripts::GetAudioDetectScript(), url, 0);
  frame->ExecuteJavaScript(scripts::BuildContextMenuScript(s.search_engine), url, 0);

  if (s.sfx_enabled) {
    frame->ExecuteJavaScript(
        scripts::BuildTypingSfxScript(s.sfx_pack, s.sfx_volume), url, 0);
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
      if (is_keyboard_shortcut) *is_keyboard_shortcut = true;
      return true;
    }
    return false;
  };

  if (vk == VK_F11 && !ctrl && !alt) return trigger(ShortcutCommand::ToggleFullscreen);
  if (vk == VK_F12 && !ctrl && !alt) return trigger(ShortcutCommand::OpenDevTools);
  if (vk == VK_ESCAPE && !ctrl && !alt && !shift) return trigger(ShortcutCommand::ExitFullscreen);
  if (vk == VK_F5 && !alt) return trigger(ctrl ? ShortcutCommand::HardReload : ShortcutCommand::Reload);

  if (alt && !ctrl && !shift) {
    if (vk == VK_LEFT) return trigger(ShortcutCommand::Back);
    if (vk == VK_RIGHT) return trigger(ShortcutCommand::Forward);
    if (vk == 'D') return trigger(ShortcutCommand::FocusAddressBar);
    if (vk == 'P') return trigger(ShortcutCommand::TogglePip);
    if (vk == 'C') return trigger(ShortcutCommand::ToggleMiniCalc);
    if (vk == 'N') return trigger(ShortcutCommand::ToggleScratchpad);
    if (vk == 'M') return trigger(ShortcutCommand::ToggleMuteMedia);
    if (vk == 'S') return trigger(ShortcutCommand::CyclePlaybackSpeed);
  }

  if (ctrl && !alt) {
    if (vk == 'T') return trigger(shift ? ShortcutCommand::ReopenClosedTab : ShortcutCommand::NewTab);
    if ((vk == 'W' || vk == VK_F4) && !shift) return trigger(ShortcutCommand::CloseTab);
    if ((vk == 'L' || vk == 'K') && !shift) return trigger(ShortcutCommand::FocusAddressBar);
    if (vk == 'R') return trigger(shift ? ShortcutCommand::HardReload : ShortcutCommand::Reload);
    if (vk == 'H' && !shift) return trigger(ShortcutCommand::OpenHistory);
    if (vk == 'J' && !shift) return trigger(ShortcutCommand::OpenDownloads);
    if (vk == 'D') return trigger(shift ? ShortcutCommand::ToggleForceDark : ShortcutCommand::ToggleBookmark);
    if (vk == 'M' && shift) return trigger(ShortcutCommand::ToggleMuteTab);
    if (vk == 'F' && !shift) return trigger(ShortcutCommand::ToggleFindBar);
    if (vk == 'B' && shift) return trigger(ShortcutCommand::ToggleBookmarksBar);
    if (vk == 'O' && shift) return trigger(ShortcutCommand::OpenBookmarks);
    if (vk == 'I' && shift) return trigger(ShortcutCommand::OpenDevTools);
    if (vk == VK_OEM_COMMA && !shift) return trigger(ShortcutCommand::OpenSettings);
    if (vk == VK_OEM_PLUS || vk == VK_ADD) return trigger(ShortcutCommand::ZoomIn);
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) return trigger(ShortcutCommand::ZoomOut);
    if ((vk == '0' || vk == VK_NUMPAD0) && !shift) return trigger(ShortcutCommand::ZoomReset);
    if (vk == VK_TAB) return trigger(shift ? ShortcutCommand::PrevTab : ShortcutCommand::NextTab);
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
  return this;
}

CefResourceRequestHandler::ReturnValue BrowserClient::OnBeforeResourceLoad(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    CefRefPtr<CefCallback> callback) {
  if (!request) return RV_CONTINUE;
  const std::string url = request->GetURL().ToString();
  const std::string source_url =
      (frame && frame->IsValid()) ? frame->GetURL().ToString() : "";

  if (AdblockEngine::Instance().ShouldBlock(url, source_url)) {
    Stats::Instance().IncAdsBlocked();
    return RV_CANCEL;
  }

  if (request->GetResourceType() == RT_MAIN_FRAME &&
      SettingsStore::Instance().Get().strip_tracking_params) {
    const std::string clean = AdblockEngine::StripTrackingParams(url);
    if (clean != url) {
      request->SetURL(clean);
    }
  }

  return RV_CONTINUE;
}

}  // namespace zerg
