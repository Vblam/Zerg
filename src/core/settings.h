#pragma once

#include <mutex>
#include <string>
#include <vector>

namespace zerg {

struct BrowserSettings {
  std::string homepage = "zerg://newtab";
  std::string search_engine = "google";  // google, duckduckgo, brave, startpage
  std::string theme = "juicer";          // juicer, indigo, crimson, emerald, amber, oled
  std::string gpu_backend = "d3d11";     // d3d11, d3d11on12, vulkan
  int renderer_process_limit = 3;        // 2..8
  int js_heap_limit_mb = 384;            // 256..2048
  bool hardware_video_decode = true;
  bool disable_background_throttling = false;
  bool show_bookmarks_bar = true;
  bool session_restore = true;
  int sleep_minutes = 10;                // 0 = disabled

  // Privacy & Adblock
  bool enable_adblock = true;
  bool enable_twitch_adblock = true;
  bool enable_sponsorblock = true;
  bool enable_cookie_dismisser = true;
  bool strip_tracking_params = true;
  std::vector<std::string> adblock_whitelist;
  std::vector<std::string> force_dark_sites;

  // Streamer tools
  bool enable_seventv = true;
  bool enable_twitch_autoclaim = true;
  bool youtube_auto_max_quality = false;

  // Optional Sound Effects (OFF by default)
  bool sfx_enabled = false;
  int sfx_volume = 35;
  std::string sfx_pack = "juicer";  // juicer, soft, mechanical, glass, cyber
};

class SettingsStore {
 public:
  static SettingsStore& Instance();

  void Load();
  void Save() const;

  BrowserSettings Get() const;
  void Update(const BrowserSettings& s);

  bool IsForceDarkHost(const std::string& host) const;
  bool ToggleForceDarkHost(const std::string& host);

  bool IsWhitelistedHost(const std::string& host) const;
  bool ToggleWhitelistHost(const std::string& host);

  std::string ToJson() const;
  std::wstring BuildSearchUrl(const std::wstring& query) const;

 private:
  SettingsStore() = default;
  mutable std::mutex mu_;
  bool loaded_ = false;
  BrowserSettings data_;
};

}  // namespace zerg
