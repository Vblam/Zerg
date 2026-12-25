#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace zerg {

class MultistreamServer {
 public:
  static MultistreamServer& Instance();

  void Start();
  void Stop();
  uint16_t Port() const { return port_.load(std::memory_order_relaxed); }
  std::wstring BuildUrl(const std::string& channels_csv = "") const;

 private:
  MultistreamServer() = default;
  static std::string RenderHtml(const std::string& channels_csv,
                                const std::string& theme);

  std::atomic<uint16_t> port_{0};
  std::atomic<bool> running_{false};
};

}  // namespace zerg
