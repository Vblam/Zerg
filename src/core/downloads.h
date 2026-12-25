#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "include/cef_download_handler.h"

namespace zerg {

struct DownloadRecord {
  uint32_t id = 0;
  std::string filename;
  std::string full_path;
  std::string url;
  int64_t received_bytes = 0;
  int64_t total_bytes = 0;
  int64_t speed_bps = 0;
  int percent = 0;
  std::string state = "in_progress";  // in_progress, complete, canceled
  CefRefPtr<CefDownloadItemCallback> callback;
};

class DownloadManager {
 public:
  static DownloadManager& Instance();

  void Update(CefRefPtr<CefDownloadItem> item,
              CefRefPtr<CefDownloadItemCallback> callback);
  void Cancel(uint32_t id);
  void OpenFile(uint32_t id) const;
  void ShowInFolder(uint32_t id) const;
  void ClearFinished();
  bool HasActiveDownloads() const;
  std::string ToJson() const;

 private:
  DownloadManager() = default;
  mutable std::mutex mu_;
  std::vector<DownloadRecord> items_;
};

}  // namespace zerg
