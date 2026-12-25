# Zerg

Ultra-lightweight Windows desktop browser built in C++20 with a native Win32 + Direct2D/DirectWrite UI and Chromium Embedded Framework (CEF, Chrome bootstrap + Alloy style).

## Architecture (v0.1.0)
- **Zero-HTML UI**: Tab strip, navigation toolbar, and window controls render natively via Direct2D/DirectWrite inside the single browser process.
- **CEF Chrome Bootstrap + Alloy Style**: Native child HWND embedding (`CEF_RUNTIME_STYLE_ALLOY`) with D3D11 hardware video decode and DirectComposition video overlays.
- **Native Fullscreen**: Single-pass Win32 `WS_POPUP` transition preserving exact `WINDOWPLACEMENT` (normal and maximized restore) for both HTML5 fullscreen and `F11`.
- **Lean RAM**: Capped renderer processes (`--renderer-process-limit=4`), lean V8 heap (`384 MB`), no spare renderer, no BackForwardCache, in-process audio service, and zero working-set trimming hacks.

## Building on GitHub Actions
Push to `main` or push a tag `v0.1.0` to trigger `.github/workflows/build.yml`.
- Cached CEF binaries + prebuilt `libcef_dll_wrapper` + `sccache` keep incremental CI builds under 1 minute.
- **Proprietary Codecs (Twitch H.264/AAC)**: Official Spotify CEF builds omit H.264/AAC. To swap in a proprietary-codecs CEF build without changing code, set the repository variable `CEF_DOWNLOAD_URL` to your `cef_binary_*_windows64_minimal.tar.bz2` URL.

## Keyboard Shortcuts (v0.1.0)
- `Ctrl+T` — New tab
- `Ctrl+W` — Close current tab
- `Ctrl+Shift+T` — Reopen last closed tab
- `Ctrl+L` / `Alt+D` — Focus address bar
- `Ctrl+R` / `F5` — Reload (`Ctrl+Shift+R` hard reload)
- `Ctrl+Tab` / `Ctrl+Shift+Tab` — Next / previous tab
- `Ctrl+1..9` — Switch to tab 1–9
- `Alt+Left` / `Alt+Right` — Back / Forward
- `F11` — Toggle browser fullscreen (`Esc` exits F11 fullscreen)
