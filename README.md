# Zerg Browser

Ultra-lightweight, GPU-first Windows x64 browser built from scratch in **C++20** with a **100% native Win32 + Direct2D/DirectWrite UI** (zero second Chromium process for the tab bar) and **Chromium Embedded Framework (CEF 150 LTS, Alloy runtime)** with proprietary codecs (H.264, AAC, HEVC).

## Features
- **Native Win32 + Direct2D Chrome**: Zero-overhead tab strip, address bar, bookmarks bar, live RAM pill, green Adblock Shield counter, and theme presets (`Juicer`, `Indigo`, `Crimson`, `Emerald`, `Amber`, `OLED`).
- **Native Fullscreen**: Instant, Esc-able `F11` and HTML5 video fullscreen with zero double-resize.
- **Built-in Adblocker & Privacy (`zerg://shields`)**: Native C++ network adblocker (100+ ad/tracker/popup domains + custom `filters.txt` + per-site whitelist), Twitch VAFT-style HLS Worker adblock, YouTube adblock + SponsorBlock, Cookie Banner Dismisser, tracking-parameter stripping, and per-site Force Dark Mode (`Ctrl+Shift+D`).
- **Built-in 7TV & Streamer Tools**: Zero-extension 7TV emotes on Twitch & Kick (including embedded Multistream chat), Twitch Channel Points auto-claim, built-in **Twitch Multistream** (`zerg://multi`, up to 4 streams + tabbed 7TV chat), Picture-in-Picture (`Alt+P`), Shift+Scroll volume HUD, Quick Mute (`Alt+M`), Playback Speed cycle (`Alt+S`), Mini Calculator (`Alt+C`), and Per-Site Notes (`Alt+N`).
- **Optional Sound Effects**: OFF by default; customizable volume & packs (`juicer`, `soft`, `mechanical`, `glass`, `cyber`) in `zerg://settings`.
- **Fast Silent Auto-Updater**: In-place `Zerg.exe` swapper from GitHub Releases (`Vblam/Zerg`) at `zerg://updates`.
