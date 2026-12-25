#include "app/browser_app.h"

#include <algorithm>
#include <string>

#include "core/settings.h"
#include "include/cef_scheme.h"

namespace zerg {

void BrowserApp::OnRegisterCustomSchemes(
    CefRawPtr<CefSchemeRegistrar> registrar) {
  registrar->AddCustomScheme(
      "zerg", CEF_SCHEME_OPTION_STANDARD | CEF_SCHEME_OPTION_SECURE |
                  CEF_SCHEME_OPTION_CORS_ENABLED |
                  CEF_SCHEME_OPTION_FETCH_ENABLED);
}

void BrowserApp::OnBeforeCommandLineProcessing(
    const CefString& process_type,
    CefRefPtr<CefCommandLine> command_line) {
  if (!process_type.empty()) {
    return;
  }

  SettingsStore::Instance().Load();
  const auto s = SettingsStore::Instance().Get();

  const int proc_limit = std::clamp(s.renderer_process_limit, 2, 8);
  const int js_heap = std::clamp(s.js_heap_limit_mb, 256, 2048);

  std::string angle = "d3d11";
  if (s.gpu_backend == "d3d11on12" || s.gpu_backend == "vulkan") {
    angle = s.gpu_backend;
  }

  // --- GPU-first rendering & D3D11 zero-copy video pipeline ---
  command_line->AppendSwitch("ignore-gpu-blocklist");
  command_line->AppendSwitch("enable-gpu-rasterization");
  command_line->AppendSwitch("enable-gpu-compositing");
  command_line->AppendSwitch("enable-oop-rasterization");
  command_line->AppendSwitch("enable-zero-copy");
  command_line->AppendSwitch("enable-accelerated-2d-canvas");
  command_line->AppendSwitch("enable-smooth-scrolling");
  command_line->AppendSwitchWithValue("use-angle", angle);

  if (s.hardware_video_decode) {
    command_line->AppendSwitch("enable-accelerated-video-decode");
    command_line->AppendSwitchWithValue(
        "enable-features",
        "D3D11VideoDecoder,PlatformHEVCDecoderSupport,"
        "DirectCompositionVideoOverlays,CanvasOopRasterization,"
        "ScrollPredictor,HighEfficiencyModeAvailable,"
        "CalculateNativeWinOcclusion,InProcessAudioService");
  } else {
    command_line->AppendSwitchWithValue(
        "enable-features",
        "ScrollPredictor,HighEfficiencyModeAvailable,"
        "CalculateNativeWinOcclusion,InProcessAudioService");
  }

  // --- Fast HTTP/3 QUIC networking ---
  command_line->AppendSwitch("enable-quic");

  // --- Lean RAM architecture (zero working-set trimming hacks) ---
  command_line->AppendSwitchWithValue("renderer-process-limit",
                                      std::to_string(proc_limit));
  command_line->AppendSwitchWithValue(
      "js-flags",
      "--max-old-space-size=" + std::to_string(js_heap) +
          " --max-semi-space-size=4 --optimize-for-size");

  // Tight SSD disk cache (64 MB) + media cache (16 MB)
  command_line->AppendSwitchWithValue("disk-cache-size", "67108864");
  command_line->AppendSwitchWithValue("media-cache-size", "16777216");

  // Kill noisy logs & stack traces
  command_line->AppendSwitchWithValue("log-severity", "error");
  command_line->AppendSwitch("disable-in-process-stack-traces");

  // Prevent X/Twitter & Cloudflare from flagging CEF as an automated bot
  command_line->AppendSwitchWithValue("disable-blink-features",
                                      "AutomationControlled");

  // Disable SpareRenderer, BackForwardCache & Chromium bloat subsystems
  command_line->AppendSwitchWithValue(
      "disable-features",
      "SpareRendererForSitePerProcess,BackForwardCache,"
      "AudioServiceOutOfProcess,Prerender2,PreloadingHeuristics,"
      "OptimizationGuideOnDeviceModel,OptimizationTargetPrediction,"
      "SegmentationPlatform,HistoryEmbeddings,Translate,"
      "OptimizationGuideModelDownloading,OptimizationHints,MediaRouter,"
      "DialMediaRouteProvider,AutofillServerCommunication,"
      "InterestFeedContentSuggestions,PrivacySandboxSettings4,Spellcheck,"
      "LiveCaption,GlobalMediaControls,LensOverlay,TabSearch,ReadingList,"
      "ChromeWhatsNewUI,FedCm,InterestFeedV2,AutofillPayments,CommerceHint");

  command_line->AppendSwitch("disable-background-networking");
  command_line->AppendSwitch("disable-component-update");
  command_line->AppendSwitch("disable-default-apps");
  command_line->AppendSwitch("disable-sync");
  command_line->AppendSwitch("disable-speech-api");
  command_line->AppendSwitch("disable-notifications");
  command_line->AppendSwitch("disable-breakpad");
  command_line->AppendSwitch("disable-crash-reporter");
  command_line->AppendSwitch("disable-domain-reliability");
  command_line->AppendSwitch("disable-metrics");
  command_line->AppendSwitch("disable-metrics-reporting");
  command_line->AppendSwitch("disable-client-side-phishing-detection");
  command_line->AppendSwitch("no-first-run");
  command_line->AppendSwitch("no-default-browser-check");
  command_line->AppendSwitch("disable-extensions");

  if (s.disable_background_throttling) {
    command_line->AppendSwitch("disable-background-timer-throttling");
    command_line->AppendSwitch("disable-backgrounding-occluded-windows");
    command_line->AppendSwitch("disable-renderer-backgrounding");
  }
}

}  // namespace zerg
