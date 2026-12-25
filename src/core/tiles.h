#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace zerg {

struct QuickTile {
  uint64_t id = 0;
  std::string title;
  std::string url;
};

class TileStore {
 public:
  static TileStore& Instance();

  void Load();
  void Save() const;
  std::vector<QuickTile> List() const;
  void Add(const std::string& title, const std::string& url);
  void Remove(uint64_t id);
  std::string ToJson() const;

 private:
  TileStore() = default;
  mutable std::mutex mu_;
  uint64_t next_id_ = 1;
  std::vector<QuickTile> tiles_;
};

}  // namespace zerg
