#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace zerg {

struct UpdateState {
  std::string status = "idle";  // idle, checking, up_to_date, available, downloading, applying, error
  std::string current_version;
  std::string latest_version;
  std::string release_notes;
  std::string exe_download_url;
  std::string error_message;
  uint64_t downloaded_bytes = 0;
  uint64_t total_bytes = 0;
  double speed_mbps = 0.0;
  int percent = 0;
};

class AutoUpdater {
 public:
  static AutoUpdater& Instance();

  void SetMainWindow(HWND hwnd) { main_hwnd_ = hwnd; }
  void CheckForUpdatesAsync();
  void StartDownloadAndApplyAsync();
  bool HasUpdateAvailable() const;
  std::string ToJson() const;

 private:
  AutoUpdater() = default;
  void NotifyUi() const;

  HWND main_hwnd_ = nullptr;
  mutable std::mutex mu_;
  UpdateState state_;
  std::atomic<bool> busy_{false};
};

}  // namespace zerg
