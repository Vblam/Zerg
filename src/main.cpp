#include <windows.h>

#include "app/browser_app.h"
#include "core/paths.h"
#include "include/cef_app.h"
#include "ui/main_window.h"

int APIENTRY wWinMain(HINSTANCE hInstance,
                      HINSTANCE /*hPrevInstance*/,
                      LPWSTR /*lpCmdLine*/,
                      int nCmdShow) {
  CefMainArgs main_args(hInstance);
  CefRefPtr<zerg::BrowserApp> app(new zerg::BrowserApp());

  const int exit_code = CefExecuteProcess(main_args, app, nullptr);
  if (exit_code >= 0) {
    return exit_code;
  }

  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  CefSettings settings;
  settings.no_sandbox = true;
  settings.multi_threaded_message_loop = false;
  settings.background_color = CefColorSetARGB(255, 7, 6, 13);
  settings.log_severity = LOGSEVERITY_ERROR;

  const auto cache_dir = zerg::util::GetUserDataDir() / L"cef_cache";
  std::error_code ec;
  std::filesystem::create_directories(cache_dir, ec);
  CefString(&settings.root_cache_path).FromWString(cache_dir.wstring());

  if (!CefInitialize(main_args, settings, app, nullptr)) {
    CoUninitialize();
    return 1;
  }

  {
    zerg::MainWindow main_window;
    if (main_window.Create(hInstance, nCmdShow)) {
      CefRunMessageLoop();
    }
  }

  CefShutdown();
  CoUninitialize();
  return 0;
}
