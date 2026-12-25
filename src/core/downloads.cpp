#include "core/downloads.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <filesystem>
#include <sstream>

#include "core/paths.h"

namespace zerg {

DownloadManager& DownloadManager::Instance() {
  static DownloadManager inst;
  return inst;
}

void DownloadManager::Update(CefRefPtr<CefDownloadItem> item,
                             CefRefPtr<CefDownloadItemCallback> callback) {
  if (!item) return;
  std::lock_guard<std::mutex> lock(mu_);

  const uint32_t id = item->GetId();
  auto it = std::find_if(items_.begin(), items_.end(),
                         [id](const DownloadRecord& r) { return r.id == id; });
  if (it == items_.end()) {
    items_.push_back(DownloadRecord{});
    it = items_.end() - 1;
    it->id = id;
  }

  it->url = item->GetURL().ToString();
  it->full_path = item->GetFullPath().ToString();
  if (!it->full_path.empty()) {
    it->filename =
        std::filesystem::path(util::Utf8ToWide(it->full_path)).filename().string();
  } else {
    it->filename = item->GetSuggestedFileName().ToString();
  }
  it->received_bytes = item->GetReceivedBytes();
  it->total_bytes = item->GetTotalBytes();
  it->speed_bps = item->GetCurrentSpeed();
  it->percent = item->GetPercentComplete();
  it->callback = callback;

  if (item->IsComplete()) {
    it->state = "complete";
    it->percent = 100;
    it->callback = nullptr;
  } else if (item->IsCanceled()) {
    it->state = "canceled";
    it->callback = nullptr;
  } else {
    it->state = "in_progress";
  }
}

void DownloadManager::Cancel(uint32_t id) {
  CefRefPtr<CefDownloadItemCallback> cb;
  {
    std::lock_guard<std::mutex> lock(mu_);
    for (auto& r : items_) {
      if (r.id == id && r.callback) {
        cb = r.callback;
        r.state = "canceled";
        r.callback = nullptr;
        break;
      }
    }
  }
  if (cb) cb->Cancel();
}

void DownloadManager::OpenFile(uint32_t id) const {
  std::wstring path;
  {
    std::lock_guard<std::mutex> lock(mu_);
    for (const auto& r : items_) {
      if (r.id == id && !r.full_path.empty()) {
        path = util::Utf8ToWide(r.full_path);
        break;
      }
    }
  }
  if (!path.empty()) {
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  }
}

void DownloadManager::ShowInFolder(uint32_t id) const {
  std::wstring path;
  {
    std::lock_guard<std::mutex> lock(mu_);
    for (const auto& r : items_) {
      if (r.id == id && !r.full_path.empty()) {
        path = util::Utf8ToWide(r.full_path);
        break;
      }
    }
  }
  if (!path.empty()) {
    const std::wstring args = L"/select,\"" + path + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr,
                  SW_SHOWNORMAL);
  }
}

void DownloadManager::ClearFinished() {
  std::lock_guard<std::mutex> lock(mu_);
  items_.erase(std::remove_if(items_.begin(), items_.end(),
                              [](const DownloadRecord& r) {
                                return r.state != "in_progress";
                              }),
               items_.end());
}

bool DownloadManager::HasActiveDownloads() const {
  std::lock_guard<std::mutex> lock(mu_);
  return std::any_of(items_.begin(), items_.end(), [](const DownloadRecord& r) {
    return r.state == "in_progress";
  });
}

std::string DownloadManager::ToJson() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::ostringstream os;
  os << "[";
  bool first = true;
  for (auto it = items_.rbegin(); it != items_.rend(); ++it) {
    if (!first) os << ",";
    first = false;
    os << "{"
       << "\"id\":" << it->id << ","
       << "\"filename\":\"" << util::JsonEscape(it->filename) << "\","
       << "\"full_path\":\"" << util::JsonEscape(it->full_path) << "\","
       << "\"url\":\"" << util::JsonEscape(it->url) << "\","
       << "\"received_bytes\":" << it->received_bytes << ","
       << "\"total_bytes\":" << it->total_bytes << ","
       << "\"speed_bps\":" << it->speed_bps << ","
       << "\"percent\":" << it->percent << ","
       << "\"state\":\"" << it->state << "\""
       << "}";
  }
  os << "]";
  return os.str();
}

}  // namespace zerg
