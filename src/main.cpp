#include <windows.h>

#include <string>

#include "app/browser_app.h"
#include "core/paths.h"
#include "include/cef_app.h"
#include "ui/main_window.h"
#include "version.h"

int APIENTRY wWinMain(HINSTANCE hInstance,
                      HINSTANCE /*hPrevInstance*/,
                      LPWSTR /*lpCmdLine*/,
                      int nCmdShow) {
  CefMainArgs main_args(hInstance);
  CefRefPtr<zerg::BrowserApp> app = new zerg::BrowserApp();

  const int exit_code = CefExecuteProcess(main_args, app, nullptr);
  if (exit_code >= 0) {
    return exit_code;
  }

  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

  CefSettings settings;
  settings.no_sandbox = true;
  settings.multi_threaded_message_loop = false;
  settings.background_color = CefColorSetARGB(255, 9, 9, 11);
  settings.log_severity = LOGSEVERITY_WARNING;

  const std::wstring user_data = zerg::util::GetUserDataDir().wstring();
  CefString(&settings.root_cache_path).FromWString(user_data);
  CefString(&settings.cache_path).FromWString(user_data);

  if (!CefInitialize(main_args, settings, app, nullptr)) {
    return 1;
  }

  zerg::MainWindow main_window;
  if (!main_window.Create(hInstance, nCmdShow)) {
    CefShutdown();
    return 1;
  }

  CefRunMessageLoop();
  CefShutdown();
  return 0;
}
