#include "core/history.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <sstream>

#include "core/paths.h"

namespace zerg {

namespace {

std::string ToLowerAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

}  // namespace

HistoryStore& HistoryStore::Instance() {
  static HistoryStore inst;
  return inst;
}

void HistoryStore::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  entries_.clear();
  const auto path = util::GetUserDataDir() / L"history.tsv";
  std::ifstream in(path);
  if (!in) return;

  std::string line;
  while (std::getline(in, line)) {
    const auto t1 = line.find('\t');
    if (t1 == std::string::npos) continue;
    const auto t2 = line.find('\t', t1 + 1);
    if (t2 == std::string::npos) continue;
    HistoryEntry e;
    e.id = next_id_++;
    e.timestamp = _strtoi64(line.substr(0, t1).c_str(), nullptr, 10);
    e.url = line.substr(t1 + 1, t2 - t1 - 1);
    e.title = line.substr(t2 + 1);
    if (!e.url.empty()) entries_.push_back(std::move(e));
  }
}

void HistoryStore::SaveLocked() const {
  const auto path = util::GetUserDataDir() / L"history.tsv";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  for (const auto& e : entries_) {
    out << e.timestamp << "\t"
        << util::SanitizeTsvField(e.url) << "\t"
        << util::SanitizeTsvField(e.title) << "\n";
  }
}

void HistoryStore::Record(const std::string& url, const std::string& title) {
  if (url.empty() || url.rfind("zerg://", 0) == 0 || url.rfind("about:", 0) == 0) {
    return;
  }
  std::lock_guard<std::mutex> lock(mu_);
  const int64_t now = static_cast<int64_t>(std::time(nullptr));
  // Deduplicate immediate consecutive revisit of same URL (update title/time)
  if (!entries_.empty() && entries_.back().url == url) {
    entries_.back().timestamp = now;
    if (!title.empty()) entries_.back().title = title;
  } else {
    HistoryEntry e;
    e.id = next_id_++;
    e.timestamp = now;
    e.url = url;
    e.title = title.empty() ? url : title;
    entries_.push_back(std::move(e));
    if (entries_.size() > 2000) {
      entries_.erase(entries_.begin(), entries_.begin() + 200);
    }
  }
  SaveLocked();
}

void HistoryStore::Delete(uint64_t id) {
  std::lock_guard<std::mutex> lock(mu_);
  entries_.erase(
      std::remove_if(entries_.begin(), entries_.end(),
                     [id](const HistoryEntry& e) { return e.id == id; }),
      entries_.end());
  SaveLocked();
}

void HistoryStore::ClearAll() {
  std::lock_guard<std::mutex> lock(mu_);
  entries_.clear();
  SaveLocked();
}

std::string HistoryStore::ToJson(const std::string& query) const {
  std::lock_guard<std::mutex> lock(mu_);
  const std::string q = ToLowerAscii(query);
  std::ostringstream os;
  os << "[";
  bool first = true;
  int emitted = 0;
  for (auto it = entries_.rbegin(); it != entries_.rend() && emitted < 300; ++it) {
    if (!q.empty()) {
      if (ToLowerAscii(it->url).find(q) == std::string::npos &&
          ToLowerAscii(it->title).find(q) == std::string::npos) {
        continue;
      }
    }
    if (!first) os << ",";
    first = false;
    ++emitted;
    os << "{"
       << "\"id\":" << it->id << ","
       << "\"timestamp\":" << it->timestamp << ","
       << "\"url\":\"" << util::JsonEscape(it->url) << "\","
       << "\"title\":\"" << util::JsonEscape(it->title) << "\""
       << "}";
  }
  os << "]";
  return os.str();
}

}  // namespace zerg
