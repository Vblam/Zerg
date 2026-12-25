# Zerg

Ultra-lightweight Windows desktop browser built in C++20 with a native Win32 + Direct2D/DirectWrite UI and Chromium Embedded Framework (CEF 150 with proprietary H.264/AAC/HEVC codecs, Chrome bootstrap + Alloy style).

## Features (v0.2.0)
- **Proprietary Codecs (H.264 / AAC / HEVC)**: Ships with BoCEFwPC CEF 150 so Twitch 1080p60 and MP4/HLS streams play natively with D3D11 hardware video decode + DirectComposition overlays.
- **Native Win32 + Direct2D Chrome**: OLED dark UI with Juicer violet accent, tab strip, address bar, native Bookmarks Bar, toolbar buttons (Bookmark, Downloads, History, Updates, Settings, Fullscreen), and inline Find-in-Page (`Ctrl+F`).
- **Functional Internal Pages**: `zerg://settings`, `zerg://history`, `zerg://downloads`, `zerg://bookmarks`, `zerg://updates`.
- **Silent In-Place GitHub Auto-Updater**: Checks `Vblam/Zerg` releases via native WinHTTP, streams `Zerg.exe` with live progress (%, MB/MB, MB/s), swaps silently in-place without an installer UI, and relaunches.
- **Session Restore & Idle Tab Sleeping**: Restores open tabs on launch and sleeps idle background tabs cleanly without working-set trimming hacks.
- **Modern Hotkeys & Esc-able Fullscreen**: `Esc` exits both F11 and HTML5 fullscreen immediately.
