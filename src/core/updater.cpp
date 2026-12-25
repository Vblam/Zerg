#include "core/updater.h"

#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <thread>
#include <vector>

#include "core/paths.h"
#include "version.h"

namespace zerg {

namespace {

constexpr UINT kWmAppRefreshUi = WM_APP + 10;
constexpr UINT kWmAppQuitForUpdate = WM_APP + 11;

struct SemVer {
  int major = 0;
  int minor = 0;
  int patch = 0;
};

SemVer ParseSemVer(std::string s) {
  while (!s.empty() && (s[0] == ' ' || s[0] == 'v' || s[0] == 'V')) {
    s.erase(s.begin());
  }
  SemVer v;
  sscanf_s(s.c_str(), "%d.%d.%d", &v.major, &v.minor, &v.patch);
  return v;
}

bool IsNewerVersion(const std::string& candidate, const std::string& current) {
  const auto a = ParseSemVer(candidate);
  const auto b = ParseSemVer(current);
  if (a.major != b.major) return a.major > b.major;
  if (a.minor != b.minor) return a.minor > b.minor;
  return a.patch > b.patch;
}

std::string ToLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string ExtractJsonString(const std::string& json,
                              const std::string& key,
                              size_t start_pos = 0) {
  const std::string needle = "\"" + key + "\"";
  size_t pos = json.find(needle, start_pos);
  if (pos == std::string::npos) return {};
  pos = json.find(':', pos + needle.size());
  if (pos == std::string::npos) return {};
  pos = json.find('"', pos + 1);
  if (pos == std::string::npos) return {};
  ++pos;
  std::string out;
  while (pos < json.size() && json[pos] != '"') {
    if (json[pos] == '\\' && pos + 1 < json.size()) {
      ++pos;
      switch (json[pos]) {
        case 'n': out.push_back('\n'); break;
        case 'r': break;
        case 't': out.push_back('\t'); break;
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        default: out.push_back(json[pos]); break;
      }
    } else {
      out.push_back(json[pos]);
    }
    ++pos;
  }
  return out;
}

std::string FindZergExeAssetUrl(const std::string& json) {
  size_t pos = 0;
  while ((pos = json.find("\"browser_download_url\"", pos)) != std::string::npos) {
    const std::string url = ExtractJsonString(json, "browser_download_url", pos);
    const auto qpos = url.find('?');
    const std::string clean = (qpos != std::string::npos) ? url.substr(0, qpos) : url;
    const auto slash = clean.rfind('/');
    const std::string fname = ToLower((slash != std::string::npos) ? clean.substr(slash + 1) : clean);
    if (fname == "zerg.exe") {
      return url;
    }
    pos += 22;
  }
  return {};
}

bool CrackHttpsUrl(const std::wstring& url,
                   std::wstring& host,
                   std::wstring& path,
                   INTERNET_PORT& port) {
  URL_COMPONENTSW uc{};
  uc.dwStructSize = sizeof(uc);
  wchar_t host_buf[256]{};
  wchar_t path_buf[2048]{};
  uc.lpszHostName = host_buf;
  uc.dwHostNameLength = 256;
  uc.lpszUrlPath = path_buf;
  uc.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) return false;
  host = host_buf;
  path = path_buf;
  port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
  return true;
}

bool HttpGetString(const std::wstring& url, std::string& body, std::string& err) {
  std::wstring host, path;
  INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
  if (!CrackHttpsUrl(url, host, path, port)) {
    err = "Invalid URL";
    return false;
  }

  HINTERNET hSession = WinHttpOpen(L"ZergBrowser/" ZERG_VERSION_WSTR,
                                   WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                   WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, 0);
  if (!hSession) {
    err = "WinHttpOpen failed (err " + std::to_string(GetLastError()) + ")";
    return false;
  }

  WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 20000);

  HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
  if (!hConnect) {
    err = "WinHttpConnect failed (err " + std::to_string(GetLastError()) + ")";
    WinHttpCloseHandle(hSession);
    return false;
  }

  HINTERNET hRequest = WinHttpOpenRequest(
      hConnect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
      WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
  if (!hRequest) {
    err = "WinHttpOpenRequest failed (err " + std::to_string(GetLastError()) + ")";
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return false;
  }

  DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
  WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
  WinHttpAddRequestHeaders(hRequest,
                           L"Accept: application/vnd.github+json\r\n"
                           L"X-GitHub-Api-Version: 2022-11-28\r\n",
                           static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);

  bool ok = false;
  if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                         WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
      WinHttpReceiveResponse(hRequest, nullptr)) {
    DWORD status = 0;
    DWORD status_sz = sizeof(status);
    WinHttpQueryHeaders(hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz,
                        WINHTTP_NO_HEADER_INDEX);
    if (status >= 200 && status < 300) {
      DWORD avail = 0;
      while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        std::vector<char> buf(avail);
        DWORD read = 0;
        if (WinHttpReadData(hRequest, buf.data(), avail, &read) && read > 0) {
          body.append(buf.data(), read);
        }
      }
      ok = true;
    } else if (status == 404) {
      err = "No published GitHub release found yet (HTTP 404)";
    } else if (status == 403) {
      err = "GitHub API rate limit or access denied (HTTP 403)";
    } else {
      err = "GitHub API returned HTTP " + std::to_string(status);
    }
  } else {
    err = "Network request failed (err " + std::to_string(GetLastError()) + ")";
  }

  WinHttpCloseHandle(hRequest);
  WinHttpCloseHandle(hConnect);
  WinHttpCloseHandle(hSession);
  return ok;
}

}  // namespace

AutoUpdater& AutoUpdater::Instance() {
  static AutoUpdater inst;
  return inst;
}

void AutoUpdater::NotifyUi() const {
  if (main_hwnd_) {
    PostMessageW(main_hwnd_, kWmAppRefreshUi, 0, 0);
  }
}

bool AutoUpdater::HasUpdateAvailable() const {
  std::lock_guard<std::mutex> lock(mu_);
  return state_.status == "available";
}

void AutoUpdater::CheckForUpdatesAsync() {
  if (busy_.exchange(true)) return;
  {
    std::lock_guard<std::mutex> lock(mu_);
    state_.current_version = ZERG_VERSION_STR;
    state_.status = "checking";
    state_.error_message.clear();
  }
  NotifyUi();

  std::thread([this]() {
    const std::wstring api_url =
        L"https://api.github.com/repos/" +
        util::Utf8ToWide(ZERG_GITHUB_REPO) + L"/releases/latest";

    std::string body, err;
    if (!HttpGetString(api_url, body, err)) {
      std::lock_guard<std::mutex> lock(mu_);
      state_.status = "error";
      state_.error_message = err;
    } else {
      const std::string tag = ExtractJsonString(body, "tag_name");
      const std::string notes = ExtractJsonString(body, "body");
      const std::string exe_url = FindZergExeAssetUrl(body);
      std::lock_guard<std::mutex> lock(mu_);
      state_.latest_version = tag;
      state_.release_notes = notes;
      state_.exe_download_url = exe_url;
      if (!tag.empty() && IsNewerVersion(tag, ZERG_VERSION_STR)) {
        if (!exe_url.empty()) {
          state_.status = "available";
        } else {
          state_.status = "error";
          state_.error_message = "Release " + tag + " has no Zerg.exe asset";
        }
      } else {
        state_.status = "up_to_date";
      }
    }
    busy_.store(false);
    NotifyUi();
  }).detach();
}

void AutoUpdater::StartDownloadAndApplyAsync() {
  std::string dl_url;
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_.exe_download_url.empty()) return;
    dl_url = state_.exe_download_url;
  }
  if (busy_.exchange(true)) return;

  {
    std::lock_guard<std::mutex> lock(mu_);
    state_.status = "downloading";
    state_.downloaded_bytes = 0;
    state_.total_bytes = 0;
    state_.percent = 0;
    state_.speed_mbps = 0.0;
    state_.error_message.clear();
  }

  std::thread([this, dl_url]() {
    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    const std::filesystem::path exe_path(exe_buf);
    const std::filesystem::path new_path = exe_path.wstring() + L".new";

    std::wstring host, path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    if (!CrackHttpsUrl(util::Utf8ToWide(dl_url), host, path, port)) {
      std::lock_guard<std::mutex> lock(mu_);
      state_.status = "error";
      state_.error_message = "Invalid release asset URL";
      busy_.store(false);
      return;
    }

    HINTERNET hSession = WinHttpOpen(L"ZergBrowser/" ZERG_VERSION_WSTR,
                                     WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (hSession) WinHttpSetTimeouts(hSession, 10000, 15000, 30000, 60000);
    HINTERNET hConnect = hSession ? WinHttpConnect(hSession, host.c_str(), port, 0) : nullptr;
    HINTERNET hRequest = hConnect ? WinHttpOpenRequest(
        hConnect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;

    bool ok = false;
    std::string err;

    if (hRequest) {
      DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
      WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

      if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                             WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
          WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD status = 0;
        DWORD status_sz = sizeof(status);
        WinHttpQueryHeaders(hRequest,
                            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz,
                            WINHTTP_NO_HEADER_INDEX);
        if (status < 200 || status >= 300) {
          err = "Download returned HTTP " + std::to_string(status);
        } else {
          wchar_t cl_buf[64]{};
          DWORD cl_sz = sizeof(cl_buf);
          uint64_t total = 0;
          if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH,
                                  WINHTTP_HEADER_NAME_BY_INDEX, cl_buf, &cl_sz,
                                  WINHTTP_NO_HEADER_INDEX)) {
            total = _wcstoui64(cl_buf, nullptr, 10);
          }
          {
            std::lock_guard<std::mutex> lock(mu_);
            state_.total_bytes = total;
          }

          std::ofstream out(new_path, std::ios::binary | std::ios::trunc);
          if (!out) {
            err = "Could not write Zerg.exe.new (check folder permissions)";
          } else {
            const auto t0 = std::chrono::steady_clock::now();
            uint64_t downloaded = 0;
            std::vector<char> buf(65536);
            DWORD read = 0;
            while (WinHttpReadData(hRequest, buf.data(),
                                   static_cast<DWORD>(buf.size()), &read) &&
                   read > 0) {
              out.write(buf.data(), read);
              downloaded += read;
              const double sec = std::chrono::duration<double>(
                                     std::chrono::steady_clock::now() - t0)
                                     .count();
              std::lock_guard<std::mutex> lock(mu_);
              state_.downloaded_bytes = downloaded;
              state_.speed_mbps = sec > 0.05 ? (downloaded / 1048576.0) / sec : 0.0;
              state_.percent = total > 0 ? static_cast<int>((downloaded * 100) / total) : 0;
            }
            out.close();
            ok = (downloaded > 100000) && (total == 0 || downloaded == total);
            if (!ok) err = "Downloaded binary was incomplete";
          }
        }
      } else {
        err = "Failed to download Zerg.exe (err " + std::to_string(GetLastError()) + ")";
      }
    } else {
      err = "WinHTTP initialization failed";
    }

    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    if (hSession) WinHttpCloseHandle(hSession);

    if (!ok) {
      std::error_code ec;
      std::filesystem::remove(new_path, ec);
      std::lock_guard<std::mutex> lock(mu_);
      state_.status = "error";
      state_.error_message = err;
      busy_.store(false);
      return;
    }

    {
      std::lock_guard<std::mutex> lock(mu_);
      state_.status = "applying";
      state_.percent = 100;
    }

    // Silent detached swapper that waits for main PID + retries move while CEF helpers exit
    const DWORD pid = GetCurrentProcessId();
    const std::filesystem::path bat_path = util::GetUserDataDir() / L"apply_update.cmd";
    {
      std::ofstream bat(bat_path, std::ios::trunc);
      bat << "@echo off\r\n"
          << "set \"EXE=" << exe_path.string() << "\"\r\n"
          << "set \"NEW=" << new_path.string() << "\"\r\n"
          << "set \"OLD=" << exe_path.string() << ".old\"\r\n"
          << "set /a tries=0\r\n"
          << ":wait\r\n"
          << "tasklist /FI \"PID eq " << pid << "\" 2>NUL | find /I \"" << pid << "\" >NUL\r\n"
          << "if not errorlevel 1 (timeout /t 1 /nobreak >NUL & goto wait)\r\n"
          << ":swap\r\n"
          << "set /a tries+=1\r\n"
          << "if not exist \"%NEW%\" goto done\r\n"
          << "move /Y \"%EXE%\" \"%OLD%\" >NUL 2>&1\r\n"
          << "move /Y \"%NEW%\" \"%EXE%\" >NUL 2>&1\r\n"
          << "if not exist \"%EXE%\" (\r\n"
          << "  if %tries% LSS 15 (timeout /t 1 /nobreak >NUL & goto swap)\r\n"
          << "  move /Y \"%OLD%\" \"%EXE%\" >NUL 2>&1\r\n"
          << "  goto done\r\n"
          << ")\r\n"
          << "start \"\" \"%EXE%\"\r\n"
          << "del /F /Q \"%OLD%\" >NUL 2>&1\r\n"
          << ":done\r\n"
          << "del /F /Q \"%~f0\" >NUL 2>&1\r\n";
    }

    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"cmd.exe /C \"" + bat_path.wstring() + L"\"";
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr,
                       &si, &pi)) {
      CloseHandle(pi.hThread);
      CloseHandle(pi.hProcess);
      if (main_hwnd_) {
        PostMessageW(main_hwnd_, kWmAppQuitForUpdate, 0, 0);
      }
    } else {
      std::lock_guard<std::mutex> lock(mu_);
      state_.status = "error";
      state_.error_message = "Could not start update swapper";
      busy_.store(false);
    }
  }).detach();
}

std::string AutoUpdater::ToJson() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::ostringstream os;
  os << std::fixed << std::setprecision(2)
     << "{"
     << "\"status\":\"" << state_.status << "\","
     << "\"current_version\":\"" << ZERG_VERSION_STR << "\","
     << "\"latest_version\":\"" << util::JsonEscape(state_.latest_version) << "\","
     << "\"release_notes\":\"" << util::JsonEscape(state_.release_notes) << "\","
     << "\"error\":\"" << util::JsonEscape(state_.error_message) << "\","
     << "\"downloaded_bytes\":" << state_.downloaded_bytes << ","
     << "\"total_bytes\":" << state_.total_bytes << ","
     << "\"speed_mbps\":" << state_.speed_mbps << ","
     << "\"percent\":" << state_.percent
     << "}";
  return os.str();
}

}  // namespace zerg
