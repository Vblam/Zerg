#pragma once

#include <atomic>
#include <cstdint>

namespace zerg {

class Stats {
 public:
  static Stats& Instance();

  void StartRamMonitor();
  void StopRamMonitor();

  void IncAdsBlocked() { ads_blocked_.fetch_add(1, std::memory_order_relaxed); }
  uint64_t AdsBlocked() const { return ads_blocked_.load(std::memory_order_relaxed); }
  uint64_t RamMb() const { return ram_mb_.load(std::memory_order_relaxed); }

 private:
  Stats() = default;
  static uint64_t SampleZergRamMb();

  std::atomic<uint64_t> ads_blocked_{0};
  std::atomic<uint64_t> ram_mb_{0};
  std::atomic<bool> running_{false};
};

}  // namespace zerg
