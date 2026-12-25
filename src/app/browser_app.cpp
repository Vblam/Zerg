#include "app/browser_app.h"

#include "include/cef_scheme.h"

namespace zerg {

void BrowserApp::OnRegisterCustomSchemes(
    CefRawPtr<CefSchemeRegistrar> registrar) {
  registrar->AddCustomScheme(
      "zerg", CEF_SCHEME_OPTION_STANDARD | CEF_SCHEME_OPTION_LOCAL |
                  CEF_SCHEME_OPTION_CORS_ENABLED |
                  CEF_SCHEME_OPTION_FETCH_ENABLED);
}

void BrowserApp::OnBeforeCommandLineProcessing(
    const CefString& process_type,
    CefRefPtr<CefCommandLine> command_line) {
  if (!process_type.empty()) {
    return;
  }

  // --- Lean RAM architecture (zero working-set trimming hacks) ---
  command_line->AppendSwitchWithValue("renderer-process-limit", "4");
  command_line->AppendSwitchWithValue("js-flags", "--max-old-space-size=384");

  command_line->AppendSwitchWithValue(
      "disable-features",
      "SpareRendererForSitePerProcess,"
      "BackForwardCache,"
      "CalculateNativeWinOcclusion,"
      "MediaRouter,"
      "DialMediaRouteProvider,"
      "InterestFeedContentSuggestions,"
      "OptimizationHints");

  // --- Smooth 144Hz D3D11 hardware video decode + DirectComposition overlays ---
  command_line->AppendSwitchWithValue(
      "enable-features",
      "InProcessAudioService,"
      "DirectCompositionVideoOverlays,"
      "MediaFoundationD3D11VideoCapture");
  command_line->AppendSwitch("enable-gpu-rasterization");
  command_line->AppendSwitch("enable-zero-copy");
  command_line->AppendSwitch("ignore-gpu-blocklist");
  command_line->AppendSwitch("enable-accelerated-video-decode");

  // --- Strip background telemetry / first-run noise ---
  command_line->AppendSwitch("disable-background-networking");
  command_line->AppendSwitch("disable-component-update");
  command_line->AppendSwitch("disable-domain-reliability");
  command_line->AppendSwitch("disable-sync");
  command_line->AppendSwitch("no-first-run");
  command_line->AppendSwitch("no-default-browser-check");
}

}  // namespace zerg
