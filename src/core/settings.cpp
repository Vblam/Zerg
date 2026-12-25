#include "core/settings.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "core/paths.h"

namespace zerg {

namespace {

std::string JoinList(const std::vector<std::string>& list) {
  std::string out;
  for (size_t i = 0; i < list.size(); ++i) {
    if (i > 0) out += ',';
    out += list[i];
  }
  return out;
}

std::vector<std::string> SplitList(const std::string& raw) {
  std::vector<std::string> out;
  std::stringstream ss(raw);
  std::string item;
  while (std::getline(ss, item, ',')) {
    item = util::ToLowerAscii(item);
    while (!item.empty() && (item.front() == ' ' || item.front() == '\t'))
      item.erase(item.begin());
    while (!item.empty() && (item.back() == ' ' || item.back() == '\t'))
      item.pop_back();
    if (!item.empty() &&
        std::find(out.begin(), out.end(), item) == out.end()) {
      out.push_back(item);
    }
  }
  return out;
}

std::string JsonStringArray(const std::vector<std::string>& list) {
  std::string out = "[";
  for (size_t i = 0; i < list.size(); ++i) {
    if (i > 0) out += ',';
    out += "\"" + util::JsonEscape(list[i]) + "\"";
  }
  out += "]";
  return out;
}

}  // namespace

SettingsStore& SettingsStore::Instance() {
  static SettingsStore inst;
  return inst;
}

void SettingsStore::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  if (loaded_) return;
  loaded_ = true;

  const auto path = util::GetUserDataDir() / L"settings.ini";
  std::ifstream in(path);
  if (!in) return;

  std::string line;
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = line.substr(0, eq);
    const std::string v = line.substr(eq + 1);
    if (k == "homepage") data_.homepage = v;
    else if (k == "search_engine") data_.search_engine = v;
    else if (k == "theme") data_.theme = v;
    else if (k == "gpu_backend") data_.gpu_backend = v;
    else if (k == "renderer_process_limit") data_.renderer_process_limit = std::clamp(atoi(v.c_str()), 2, 8);
    else if (k == "js_heap_limit_mb") data_.js_heap_limit_mb = std::clamp(atoi(v.c_str()), 256, 2048);
    else if (k == "hardware_video_decode") data_.hardware_video_decode = (v == "1");
    else if (k == "disable_background_throttling") data_.disable_background_throttling = (v == "1");
    else if (k == "show_bookmarks_bar") data_.show_bookmarks_bar = (v == "1");
    else if (k == "session_restore") data_.session_restore = (v == "1");
    else if (k == "sleep_minutes") data_.sleep_minutes = std::clamp(atoi(v.c_str()), 0, 120);
    else if (k == "enable_adblock") data_.enable_adblock = (v == "1");
    else if (k == "enable_twitch_adblock") data_.enable_twitch_adblock = (v == "1");
    else if (k == "enable_sponsorblock") data_.enable_sponsorblock = (v == "1");
    else if (k == "enable_cookie_dismisser") data_.enable_cookie_dismisser = (v == "1");
    else if (k == "strip_tracking_params") data_.strip_tracking_params = (v == "1");
    else if (k == "adblock_whitelist") data_.adblock_whitelist = SplitList(v);
    else if (k == "force_dark_sites") data_.force_dark_sites = SplitList(v);
    else if (k == "enable_seventv") data_.enable_seventv = (v == "1");
    else if (k == "enable_twitch_autoclaim") data_.enable_twitch_autoclaim = (v == "1");
    else if (k == "youtube_auto_max_quality") data_.youtube_auto_max_quality = (v == "1");
    else if (k == "sfx_enabled") data_.sfx_enabled = (v == "1");
    else if (k == "sfx_volume") data_.sfx_volume = std::clamp(atoi(v.c_str()), 0, 100);
    else if (k == "sfx_pack") data_.sfx_pack = v;
  }
}

void SettingsStore::Save() const {
  std::lock_guard<std::mutex> lock(mu_);
  const auto path = util::GetUserDataDir() / L"settings.ini";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  out << "homepage=" << util::SanitizeTsvField(data_.homepage) << "\n"
      << "search_engine=" << util::SanitizeTsvField(data_.search_engine) << "\n"
      << "theme=" << util::SanitizeTsvField(data_.theme) << "\n"
      << "gpu_backend=" << util::SanitizeTsvField(data_.gpu_backend) << "\n"
      << "renderer_process_limit=" << data_.renderer_process_limit << "\n"
      << "js_heap_limit_mb=" << data_.js_heap_limit_mb << "\n"
      << "hardware_video_decode=" << (data_.hardware_video_decode ? "1" : "0") << "\n"
      << "disable_background_throttling=" << (data_.disable_background_throttling ? "1" : "0") << "\n"
      << "show_bookmarks_bar=" << (data_.show_bookmarks_bar ? "1" : "0") << "\n"
      << "session_restore=" << (data_.session_restore ? "1" : "0") << "\n"
      << "sleep_minutes=" << data_.sleep_minutes << "\n"
      << "enable_adblock=" << (data_.enable_adblock ? "1" : "0") << "\n"
      << "enable_twitch_adblock=" << (data_.enable_twitch_adblock ? "1" : "0") << "\n"
      << "enable_sponsorblock=" << (data_.enable_sponsorblock ? "1" : "0") << "\n"
      << "enable_cookie_dismisser=" << (data_.enable_cookie_dismisser ? "1" : "0") << "\n"
      << "strip_tracking_params=" << (data_.strip_tracking_params ? "1" : "0") << "\n"
      << "adblock_whitelist=" << JoinList(data_.adblock_whitelist) << "\n"
      << "force_dark_sites=" << JoinList(data_.force_dark_sites) << "\n"
      << "enable_seventv=" << (data_.enable_seventv ? "1" : "0") << "\n"
      << "enable_twitch_autoclaim=" << (data_.enable_twitch_autoclaim ? "1" : "0") << "\n"
      << "youtube_auto_max_quality=" << (data_.youtube_auto_max_quality ? "1" : "0") << "\n"
      << "sfx_enabled=" << (data_.sfx_enabled ? "1" : "0") << "\n"
      << "sfx_volume=" << data_.sfx_volume << "\n"
      << "sfx_pack=" << util::SanitizeTsvField(data_.sfx_pack) << "\n";
}

BrowserSettings SettingsStore::Get() const {
  std::lock_guard<std::mutex> lock(mu_);
  return data_;
}

void SettingsStore::Update(const BrowserSettings& s) {
  {
    std::lock_guard<std::mutex> lock(mu_);
    data_ = s;
  }
  Save();
}

bool SettingsStore::IsForceDarkHost(const std::string& host) const {
  const std::string h = util::ToLowerAscii(host);
  if (h.empty()) return false;
  std::lock_guard<std::mutex> lock(mu_);
  return std::find(data_.force_dark_sites.begin(), data_.force_dark_sites.end(), h) !=
         data_.force_dark_sites.end();
}

bool SettingsStore::ToggleForceDarkHost(const std::string& host) {
  const std::string h = util::ToLowerAscii(host);
  if (h.empty()) return false;
  bool enabled = false;
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = std::find(data_.force_dark_sites.begin(), data_.force_dark_sites.end(), h);
    if (it != data_.force_dark_sites.end()) {
      data_.force_dark_sites.erase(it);
      enabled = false;
    } else {
      data_.force_dark_sites.push_back(h);
      enabled = true;
    }
  }
  Save();
  return enabled;
}

bool SettingsStore::IsWhitelistedHost(const std::string& host) const {
  const std::string h = util::ToLowerAscii(host);
  if (h.empty()) return false;
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& d : data_.adblock_whitelist) {
    if (h == d || (h.size() > d.size() && h.ends_with(d) && h[h.size() - d.size() - 1] == '.')) {
      return true;
    }
  }
  return false;
}

bool SettingsStore::ToggleWhitelistHost(const std::string& host) {
  const std::string h = util::ToLowerAscii(host);
  if (h.empty()) return false;
  bool added = false;
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = std::find(data_.adblock_whitelist.begin(), data_.adblock_whitelist.end(), h);
    if (it != data_.adblock_whitelist.end()) {
      data_.adblock_whitelist.erase(it);
      added = false;
    } else {
      data_.adblock_whitelist.push_back(h);
      added = true;
    }
  }
  Save();
  return added;
}

std::string SettingsStore::ToJson() const {
  const auto s = Get();
  std::ostringstream oss;
  oss << "{"
      << "\"homepage\":\"" << util::JsonEscape(s.homepage) << "\","
      << "\"search_engine\":\"" << util::JsonEscape(s.search_engine) << "\","
      << "\"theme\":\"" << util::JsonEscape(s.theme) << "\","
      << "\"gpu_backend\":\"" << util::JsonEscape(s.gpu_backend) << "\","
      << "\"renderer_process_limit\":" << s.renderer_process_limit << ","
      << "\"js_heap_limit_mb\":" << s.js_heap_limit_mb << ","
      << "\"hardware_video_decode\":" << (s.hardware_video_decode ? "true" : "false") << ","
      << "\"disable_background_throttling\":" << (s.disable_background_throttling ? "true" : "false") << ","
      << "\"show_bookmarks_bar\":" << (s.show_bookmarks_bar ? "true" : "false") << ","
      << "\"session_restore\":" << (s.session_restore ? "true" : "false") << ","
      << "\"sleep_minutes\":" << s.sleep_minutes << ","
      << "\"enable_adblock\":" << (s.enable_adblock ? "true" : "false") << ","
      << "\"enable_twitch_adblock\":" << (s.enable_twitch_adblock ? "true" : "false") << ","
      << "\"enable_sponsorblock\":" << (s.enable_sponsorblock ? "true" : "false") << ","
      << "\"enable_cookie_dismisser\":" << (s.enable_cookie_dismisser ? "true" : "false") << ","
      << "\"strip_tracking_params\":" << (s.strip_tracking_params ? "true" : "false") << ","
      << "\"adblock_whitelist\":" << JsonStringArray(s.adblock_whitelist) << ","
      << "\"force_dark_sites\":" << JsonStringArray(s.force_dark_sites) << ","
      << "\"enable_seventv\":" << (s.enable_seventv ? "true" : "false") << ","
      << "\"enable_twitch_autoclaim\":" << (s.enable_twitch_autoclaim ? "true" : "false") << ","
      << "\"youtube_auto_max_quality\":" << (s.youtube_auto_max_quality ? "true" : "false") << ","
      << "\"sfx_enabled\":" << (s.sfx_enabled ? "true" : "false") << ","
      << "\"sfx_volume\":" << s.sfx_volume << ","
      << "\"sfx_pack\":\"" << util::JsonEscape(s.sfx_pack) << "\""
      << "}";
  return oss.str();
}

std::wstring SettingsStore::BuildSearchUrl(const std::wstring& query) const {
  const auto s = Get();
  const std::string encoded = util::UrlEncode(util::WideToUtf8(query));
  if (s.search_engine == "duckduckgo") {
    return util::Utf8ToWide("https://duckduckgo.com/?q=" + encoded);
  }
  if (s.search_engine == "brave") {
    return util::Utf8ToWide("https://search.brave.com/search?q=" + encoded);
  }
  if (s.search_engine == "startpage") {
    return util::Utf8ToWide("https://www.startpage.com/do/search?q=" + encoded);
  }
  return util::Utf8ToWide("https://www.google.com/search?q=" + encoded);
}

}  // namespace zerg
