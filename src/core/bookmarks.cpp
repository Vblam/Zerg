#include "core/bookmarks.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "core/paths.h"

namespace zerg {

BookmarkStore& BookmarkStore::Instance() {
  static BookmarkStore inst;
  return inst;
}

void BookmarkStore::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  items_.clear();
  const auto path = util::GetUserDataDir() / L"bookmarks.tsv";
  std::ifstream in(path);
  if (!in) {
    // First-run starter bookmarks
    items_.push_back({next_id_++, "https://www.twitch.tv", "Twitch"});
    items_.push_back({next_id_++, "https://www.youtube.com", "YouTube"});
    items_.push_back({next_id_++, "https://kick.com", "Kick"});
    items_.push_back({next_id_++, "https://github.com/Vblam/Zerg", "Zerg GitHub"});
    SaveLocked();
    return;
  }

  std::string line;
  while (std::getline(in, line)) {
    const auto tab = line.find('\t');
    if (tab == std::string::npos) continue;
    BookmarkEntry b;
    b.id = next_id_++;
    b.url = line.substr(0, tab);
    b.title = line.substr(tab + 1);
    if (!b.url.empty()) items_.push_back(std::move(b));
  }
}

void BookmarkStore::SaveLocked() const {
  const auto path = util::GetUserDataDir() / L"bookmarks.tsv";
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  for (const auto& b : items_) {
    out << util::SanitizeTsvField(b.url) << "\t"
        << util::SanitizeTsvField(b.title) << "\n";
  }
}

bool BookmarkStore::IsBookmarked(const std::string& url) const {
  std::lock_guard<std::mutex> lock(mu_);
  return std::any_of(items_.begin(), items_.end(),
                     [&](const BookmarkEntry& b) { return b.url == url; });
}

bool BookmarkStore::Toggle(const std::string& url, const std::string& title) {
  if (url.empty() || url.rfind("zerg://", 0) == 0) return false;
  std::lock_guard<std::mutex> lock(mu_);
  auto it = std::find_if(items_.begin(), items_.end(),
                         [&](const BookmarkEntry& b) { return b.url == url; });
  if (it != items_.end()) {
    items_.erase(it);
    SaveLocked();
    return false;
  }
  items_.push_back({next_id_++, url, title.empty() ? url : title});
  SaveLocked();
  return true;
}

void BookmarkStore::Add(const std::string& url, const std::string& title) {
  if (url.empty()) return;
  std::lock_guard<std::mutex> lock(mu_);
  auto it = std::find_if(items_.begin(), items_.end(),
                         [&](const BookmarkEntry& b) { return b.url == url; });
  if (it != items_.end()) {
    if (!title.empty()) it->title = title;
  } else {
    items_.push_back({next_id_++, url, title.empty() ? url : title});
  }
  SaveLocked();
}

void BookmarkStore::RemoveById(uint64_t id) {
  std::lock_guard<std::mutex> lock(mu_);
  items_.erase(
      std::remove_if(items_.begin(), items_.end(),
                     [id](const BookmarkEntry& b) { return b.id == id; }),
      items_.end());
  SaveLocked();
}

void BookmarkStore::RemoveByUrl(const std::string& url) {
  std::lock_guard<std::mutex> lock(mu_);
  items_.erase(
      std::remove_if(items_.begin(), items_.end(),
                     [&](const BookmarkEntry& b) { return b.url == url; }),
      items_.end());
  SaveLocked();
}

std::vector<BookmarkEntry> BookmarkStore::List() const {
  std::lock_guard<std::mutex> lock(mu_);
  return items_;
}

std::string BookmarkStore::ToJson() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::ostringstream os;
  os << "[";
  for (size_t i = 0; i < items_.size(); ++i) {
    if (i > 0) os << ",";
    os << "{"
       << "\"id\":" << items_[i].id << ","
       << "\"url\":\"" << util::JsonEscape(items_[i].url) << "\","
       << "\"title\":\"" << util::JsonEscape(items_[i].title) << "\""
       << "}";
  }
  os << "]";
  return os.str();
}

}  // namespace zerg
