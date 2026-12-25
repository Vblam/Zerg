#pragma once

#include <mutex>
#include <string>

namespace zerg {

struct BrowserSettings {
  std::string homepage = "https://www.google.com";
  std::string search_engine = "google";  // google, duckduckgo, brave, bing
  bool show_bookmarks_bar = true;
  bool session_restore = true;
  int sleep_minutes = 15;  // 0 = disabled
  bool sfx_enabled = false;
  int sfx_volume = 50;
  std::string sfx_pack = "juicer";
};

class SettingsStore {
 public:
  static SettingsStore& Instance();

  void Load();
  void Save() const;

  BrowserSettings Get() const;
  void Update(const BrowserSettings& s);
  std::string ToJson() const;
  std::wstring BuildSearchUrl(const std::wstring& query) const;

 private:
  SettingsStore() = default;
  mutable std::mutex mu_;
  BrowserSettings data_;
};

}  // namespace zerg
