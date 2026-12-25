#include "core/settings.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "core/paths.h"

namespace zerg {

SettingsStore& SettingsStore::Instance() {
  static SettingsStore inst;
  return inst;
}

void SettingsStore::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  const auto path = util::GetUserDataDir() / L"settings.ini";
  std::ifstream in(path);
  if (!in) return;

  std::string line;
  while (std::getline(in, line)) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = line.substr(0, eq);
    const std::string v = line.substr(eq + 1);
    if (k == "homepage" && !v.empty()) data_.homepage = v;
    else if (k == "search_engine" && !v.empty()) data_.search_engine = v;
    else if (k == "show_bookmarks_bar") data_.show_bookmarks_bar = (v == "1");
    else if (k == "session_restore") data_.session_restore = (v == "1");
    else if (k == "sleep_minutes") data_.sleep_minutes = std::max(0, atoi(v.c_str()));
    else if (k == "sfx_enabled") data_.sfx_enabled = (v == "1");
    else if (k == "sfx_volume") data_.sfx_volume = std::clamp(atoi(v.c_str()), 0, 100);
    else if (k == "sfx_pack" && !v.empty()) data_.sfx_pack = v;
  }
}

void SettingsStore::Save() const {
  std::lock_guard<std::mutex> lock(mu_);
  const auto path = util::GetUserDataDir() / L"settings.ini";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  out << "homepage=" << util::SanitizeTsvField(data_.homepage) << "\n"
      << "search_engine=" << util::SanitizeTsvField(data_.search_engine) << "\n"
      << "show_bookmarks_bar=" << (data_.show_bookmarks_bar ? "1" : "0") << "\n"
      << "session_restore=" << (data_.session_restore ? "1" : "0") << "\n"
      << "sleep_minutes=" << data_.sleep_minutes << "\n"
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

std::string SettingsStore::ToJson() const {
  const auto s = Get();
  std::ostringstream os;
  os << "{"
     << "\"version\":\"" << ZERG_VERSION_STRING << "\","
     << "\"homepage\":\"" << util::JsonEscape(s.homepage) << "\","
     << "\"search_engine\":\"" << util::JsonEscape(s.search_engine) << "\","
     << "\"show_bookmarks_bar\":" << (s.show_bookmarks_bar ? "true" : "false") << ","
     << "\"session_restore\":" << (s.session_restore ? "true" : "false") << ","
     << "\"sleep_minutes\":" << s.sleep_minutes << ","
     << "\"sfx_enabled\":" << (s.sfx_enabled ? "true" : "false") << ","
     << "\"sfx_volume\":" << s.sfx_volume << ","
     << "\"sfx_pack\":\"" << util::JsonEscape(s.sfx_pack) << "\""
     << "}";
  return os.str();
}

std::wstring SettingsStore::BuildSearchUrl(const std::wstring& query) const {
  const auto s = Get();
  std::wstring encoded;
  encoded.reserve(query.size() + 16);
  for (wchar_t ch : query) {
    if (ch == L' ') encoded += L'+';
    else if (ch == L'&') encoded += L"%26";
    else if (ch == L'#') encoded += L"%23";
    else if (ch == L'?') encoded += L"%3F";
    else encoded += ch;
  }
  if (s.search_engine == "duckduckgo") {
    return L"https://duckduckgo.com/?q=" + encoded;
  }
  if (s.search_engine == "brave") {
    return L"https://search.brave.com/search?q=" + encoded;
  }
  if (s.search_engine == "bing") {
    return L"https://www.bing.com/search?q=" + encoded;
  }
  return L"https://www.google.com/search?q=" + encoded;
}

}  // namespace zerg
