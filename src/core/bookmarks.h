#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace zerg {

struct BookmarkEntry {
  uint64_t id = 0;
  std::string url;
  std::string title;
};

class BookmarkStore {
 public:
  static BookmarkStore& Instance();

  void Load();
  bool IsBookmarked(const std::string& url) const;
  bool Toggle(const std::string& url, const std::string& title);
  void Add(const std::string& url, const std::string& title);
  void RemoveById(uint64_t id);
  void RemoveByUrl(const std::string& url);
  std::vector<BookmarkEntry> List() const;
  std::string ToJson() const;

 private:
  BookmarkStore() = default;
  void SaveLocked() const;

  mutable std::mutex mu_;
  uint64_t next_id_ = 1;
  std::vector<BookmarkEntry> items_;
};

}  // namespace zerg
