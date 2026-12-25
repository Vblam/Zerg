#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace zerg {

struct HistoryEntry {
  uint64_t id = 0;
  int64_t timestamp = 0;
  std::string url;
  std::string title;
};

class HistoryStore {
 public:
  static HistoryStore& Instance();

  void Load();
  void Record(const std::string& url, const std::string& title);
  void Delete(uint64_t id);
  void ClearAll();
  std::string ToJson(const std::string& query = "") const;

 private:
  HistoryStore() = default;
  void SaveLocked() const;

  mutable std::mutex mu_;
  uint64_t next_id_ = 1;
  std::vector<HistoryEntry> entries_;
};

}  // namespace zerg
