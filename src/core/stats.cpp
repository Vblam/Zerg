#include "core/stats.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <chrono>
#include <string>
#include <thread>

namespace zerg {

Stats& Stats::Instance() {
  static Stats inst;
  return inst;
}

void Stats::StartRamMonitor() {
  bool expected = false;
  if (!running_.compare_exchange_strong(expected, true)) return;

  std::thread([this]() {
    std::this_thread::sleep_for(std::chrono::seconds(3));
    while (running_.load(std::memory_order_relaxed)) {
      const uint64_t mb = SampleZergRamMb();
      if (mb > 0) {
        ram_mb_.store(mb, std::memory_order_relaxed);
      }
      for (int i = 0; i < 60 && running_.load(std::memory_order_relaxed); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }
  }).detach();
}

void Stats::StopRamMonitor() {
  running_.store(false, std::memory_order_relaxed);
}

uint64_t Stats::SampleZergRamMb() {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE || snap == nullptr) return 0;

  uint64_t total_bytes = 0;
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  if (Process32FirstW(snap, &pe)) {
    do {
      std::wstring name(pe.szExeFile);
      for (wchar_t& c : name) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
      }
      if (name == L"zerg.exe") {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
                                FALSE, pe.th32ProcessID);
        if (hp) {
          PROCESS_MEMORY_COUNTERS_EX pmc{};
          pmc.cb = sizeof(pmc);
          if (GetProcessMemoryInfo(hp,
                                   reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
                                   sizeof(pmc))) {
            const SIZE_T bytes =
                pmc.PrivateUsage > 0 ? pmc.PrivateUsage : pmc.WorkingSetSize;
            total_bytes += static_cast<uint64_t>(bytes);
          }
          CloseHandle(hp);
        }
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return total_bytes / (1024ULL * 1024ULL);
}

}  // namespace zerg
