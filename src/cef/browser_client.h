#pragma once

#include <string>

#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_keyboard_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_request_handler.h"
#include "include/cef_resource_request_handler.h"

namespace zerg {

enum class ShortcutCommand : int {
  NewTab = 1,
  CloseTab,
  ReopenClosedTab,
  FocusAddressBar,
  Reload,
  HardReload,
  ToggleFullscreen,
  ExitFullscreen,
  Back,
  Forward,
  NextTab,
  PrevTab,
  OpenHistory,
  OpenDownloads,
  OpenSettings,
  OpenBookmarks,
  OpenUpdates,
  OpenShields,
  OpenMultistream,
  ToggleBookmark,
  ToggleBookmarksBar,
  ToggleFindBar,
  ToggleForceDark,
  ToggleMuteTab,
  TogglePip,
  ToggleMiniCalc,
  ToggleScratchpad,
  ToggleMuteMedia,
  CyclePlaybackSpeed,
  ZoomIn,
  ZoomOut,
  ZoomReset,
  OpenDevTools,
  SelectTab1,
  SelectTab2,
  SelectTab3,
  SelectTab4,
  SelectTab5,
  SelectTab6,
  SelectTab7,
  SelectTab8,
  SelectTab9,
};

class BrowserClientDelegate {
 public:
  virtual ~BrowserClientDelegate() = default;

  virtual void OnBrowserCreated(int tab_id, CefRefPtr<CefBrowser> browser) = 0;
  virtual void OnBrowserClosed(int tab_id, CefRefPtr<CefBrowser> browser) = 0;
  virtual void OnTitleChanged(int tab_id, const std::wstring& title) = 0;
  virtual void OnAddressChanged(int tab_id, const std::wstring& url) = 0;
  virtual void OnLoadingStateChanged(int tab_id,
                                     bool is_loading,
                                     bool can_go_back,
                                     bool can_go_forward) = 0;
  virtual void OnHtmlFullscreenChanged(int tab_id, bool fullscreen) = 0;
  virtual void OnOpenUrlInNewTab(const std::wstring& url, bool foreground) = 0;
  virtual void OnDownloadActivity() = 0;
  virtual bool OnShortcutTriggered(ShortcutCommand cmd) = 0;
};

class BrowserClient final : public CefClient,
                            public CefLifeSpanHandler,
                            public CefDisplayHandler,
                            public CefLoadHandler,
                            public CefKeyboardHandler,
                            public CefDownloadHandler,
                            public CefRequestHandler,
                            public CefResourceRequestHandler {
 public:
  BrowserClient(int tab_id, BrowserClientDelegate* delegate);

  void DetachDelegate() { delegate_ = nullptr; }
  int tab_id() const { return tab_id_; }

  // CefClient
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }

  // CefLifeSpanHandler
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser,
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
                     bool* no_javascript_access) override;
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefDisplayHandler
  void OnAddressChange(CefRefPtr<CefBrowser> browser,
                       CefRefPtr<CefFrame> frame,
                       const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser,
                     const CefString& title) override;
  void OnFullscreenModeChange(CefRefPtr<CefBrowser> browser,
                              bool fullscreen) override;

  // CefLoadHandler
  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                            bool isLoading,
                            bool canGoBack,
                            bool canGoForward) override;
  void OnLoadStart(CefRefPtr<CefBrowser> browser,
                   CefRefPtr<CefFrame> frame,
                   TransitionType transition_type) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser,
                 CefRefPtr<CefFrame> frame,
                 int httpStatusCode) override;

  // CefKeyboardHandler
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser,
                     const CefKeyEvent& event,
                     CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;

  // CefDownloadHandler
  bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                        CefRefPtr<CefDownloadItem> download_item,
                        const CefString& suggested_name,
                        CefRefPtr<CefBeforeDownloadCallback> callback) override;
  void OnDownloadUpdated(CefRefPtr<CefBrowser> browser,
                         CefRefPtr<CefDownloadItem> download_item,
                         CefRefPtr<CefDownloadItemCallback> callback) override;

  // CefRequestHandler
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request,
      bool is_navigation,
      bool is_download,
      const CefString& request_initiator,
      bool& disable_default_handling) override;

  // CefResourceRequestHandler
  CefResourceRequestHandler::ReturnValue OnBeforeResourceLoad(
      CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request,
      CefRefPtr<CefCallback> callback) override;

 private:
  int tab_id_;
  BrowserClientDelegate* delegate_;

  IMPLEMENT_REFCOUNTING(BrowserClient);
};

}  // namespace zerg
