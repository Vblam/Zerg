#include "core/tiles.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "core/paths.h"

namespace zerg {

TileStore& TileStore::Instance() {
  static TileStore inst;
  return inst;
}

void TileStore::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  tiles_.clear();
  const auto path = util::GetUserDataDir() / L"newtab_tiles.tsv";
  std::ifstream in(path);
  if (in) {
    std::string line;
    while (std::getline(in, line)) {
      const auto t1 = line.find('\t');
      if (t1 == std::string::npos) continue;
      const auto t2 = line.find('\t', t1 + 1);
      if (t2 == std::string::npos) continue;
      QuickTile qt;
      qt.id = static_cast<uint64_t>(strtoull(line.substr(0, t1).c_str(), nullptr, 10));
      qt.title = line.substr(t1 + 1, t2 - t1 - 1);
      qt.url = line.substr(t2 + 1);
      if (qt.id >= next_id_) next_id_ = qt.id + 1;
      tiles_.push_back(std::move(qt));
    }
  }
  if (tiles_.empty()) {
    tiles_ = {
        {next_id_++, "Twitch", "https://www.twitch.tv"},
        {next_id_++, "Kick", "https://kick.com"},
        {next_id_++, "YouTube", "https://www.youtube.com"},
        {next_id_++, "GitHub", "https://github.com"},
        {next_id_++, "Reddit", "https://www.reddit.com"},
        {next_id_++, "X", "https://x.com"},
    };
  }
}

void TileStore::Save() const {
  std::lock_guard<std::mutex> lock(mu_);
  const auto path = util::GetUserDataDir() / L"newtab_tiles.tsv";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  for (const auto& t : tiles_) {
    out << t.id << "\t" << util::SanitizeTsvField(t.title) << "\t"
        << util::SanitizeTsvField(t.url) << "\n";
  }
}

std::vector<QuickTile> TileStore::List() const {
  std::lock_guard<std::mutex> lock(mu_);
  return tiles_;
}

void TileStore::Add(const std::string& title, const std::string& url) {
  if (title.empty() || url.empty()) return;
  std::string full_url = url;
  if (full_url.find("://") == std::string::npos) {
    full_url = "https://" + full_url;
  }
  {
    std::lock_guard<std::mutex> lock(mu_);
    tiles_.push_back({next_id_++, title.substr(0, 28), full_url});
  }
  Save();
}

void TileStore::Remove(uint64_t id) {
  {
    std::lock_guard<std::mutex> lock(mu_);
    tiles_.erase(std::remove_if(tiles_.begin(), tiles_.end(),
                                [&](const QuickTile& t) { return t.id == id; }),
                 tiles_.end());
  }
  Save();
}

std::string TileStore::ToJson() const {
  const auto list = List();
  std::ostringstream oss;
  oss << "[";
  for (size_t i = 0; i < list.size(); ++i) {
    if (i > 0) oss << ",";
    oss << "{\"id\":" << list[i].id << ",\"title\":\""
        << util::JsonEscape(list[i].title) << "\",\"url\":\""
        << util::JsonEscape(list[i].url) << "\"}";
  }
  oss << "]";
  return oss.str();
}

}  // namespace zerg
