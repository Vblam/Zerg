#pragma once

#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace zerg {

class AdblockEngine {
 public:
  static AdblockEngine& Instance();

  void Load();
  bool ShouldBlock(const std::string& url, const std::string& source_url) const;
  static std::string StripTrackingParams(const std::string& raw_url);

 private:
  AdblockEngine() = default;
  void AddDomainRule(const std::string& domain);

  mutable std::mutex mu_;
  bool loaded_ = false;
  std::unordered_set<std::string> blocked_domains_;
  std::vector<std::string> blocked_substrings_;
};

}  // namespace zerg
