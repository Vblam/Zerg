#pragma once

#include "include/cef_app.h"

namespace zerg {

class BrowserApp final : public CefApp {
 public:
  BrowserApp() = default;

  void OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) override;
  void OnBeforeCommandLineProcessing(
      const CefString& process_type,
      CefRefPtr<CefCommandLine> command_line) override;

 private:
  IMPLEMENT_REFCOUNTING(BrowserApp);
};

}  // namespace zerg
