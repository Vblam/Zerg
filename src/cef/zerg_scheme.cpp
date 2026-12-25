#include "cef/zerg_scheme.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string>

#include "core/bookmarks.h"
#include "core/downloads.h"
#include "core/history.h"
#include "core/paths.h"
#include "core/settings.h"
#include "core/updater.h"
#include "include/cef_resource_handler.h"
#include "version.h"

namespace zerg {

namespace {

constexpr UINT kWmAppRefreshUi = WM_APP + 10;

std::map<std::string, std::string> ParseQueryParams(const std::string& url) {
  std::map<std::string, std::string> out;
  const auto q = url.find('?');
  if (q == std::string::npos) return out;
  std::string qs = url.substr(q + 1);
  size_t pos = 0;
  while (pos < qs.size()) {
    const auto amp = qs.find('&', pos);
    const std::string pair = qs.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
    const auto eq = pair.find('=');
    if (eq != std::string::npos) {
      out[util::UrlDecode(pair.substr(0, eq))] = util::UrlDecode(pair.substr(eq + 1));
    }
    if (amp == std::string::npos) break;
    pos = amp + 1;
  }
  return out;
}

std::string CommonShellHead(const std::string& title, const std::string& active_nav) {
  auto nav_cls = [&](const std::string& k) {
    return k == active_nav ? "nav-item active" : "nav-item";
  };
  return std::string(R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>)HTML") + title + R"HTML( - Zerg</title>
<style>
  :root {
    --bg: #09090b; --surface: #111115; --card: #16161d; --border: #22222b;
    --accent: #8b5cf6; --accent-hi: #a855f7; --text: #f4f4f5; --muted: #a1a1aa; --dim: #71717a;
    --danger: #e11d48; --ok: #22c55e;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body { background: var(--bg); color: var(--text); font: 14px/1.5 "Segoe UI Variable Text","Segoe UI",sans-serif; display: flex; min-height: 100vh; }
  aside { width: 220px; background: var(--surface); border-right: 1px solid var(--border); padding: 20px 12px; display: flex; flex-direction: column; gap: 4px; position: sticky; top: 0; height: 100vh; }
  .brand { font-size: 18px; font-weight: 700; letter-spacing: .5px; padding: 4px 12px 18px; display: flex; align-items: center; gap: 8px; }
  .brand span { color: var(--accent); }
  .ver { font-size: 11px; color: var(--dim); font-weight: 500; margin-left: auto; }
  .nav-item { display: block; padding: 9px 12px; border-radius: 8px; color: var(--muted); text-decoration: none; font-weight: 500; transition: background .12s, color .12s; }
  .nav-item:hover { background: #1c1c25; color: var(--text); }
  .nav-item.active { background: rgba(139,92,246,.16); color: var(--text); box-shadow: inset 3px 0 0 var(--accent); }
  main { flex: 1; padding: 32px 40px; max-width: 980px; }
  h1 { font-size: 24px; font-weight: 700; margin-bottom: 6px; }
  .sub { color: var(--muted); margin-bottom: 24px; font-size: 13px; }
  .card { background: var(--card); border: 1px solid var(--border); border-radius: 12px; padding: 18px 20px; margin-bottom: 14px; }
  .row { display: flex; align-items: center; justify-content: space-between; gap: 16px; padding: 12px 0; border-bottom: 1px solid var(--border); }
  .row:last-child { border-bottom: none; padding-bottom: 0; }
  .row:first-child { padding-top: 0; }
  .label { font-weight: 600; }
  .desc { color: var(--muted); font-size: 12.5px; margin-top: 2px; }
  input[type=text], input[type=number], select { background: #0e0e13; border: 1px solid var(--border); color: var(--text); padding: 8px 12px; border-radius: 8px; font: inherit; outline: none; }
  input[type=text]:focus, select:focus { border-color: var(--accent); }
  input[type=checkbox] { width: 18px; height: 18px; accent-color: var(--accent); cursor: pointer; }
  input[type=range] { accent-color: var(--accent); width: 150px; }
  .btn { background: var(--accent); color: #fff; border: none; padding: 8px 15px; border-radius: 8px; font-weight: 600; cursor: pointer; font-size: 13px; }
  .btn:hover { background: var(--accent-hi); }
  .btn.sec { background: #23232d; color: var(--text); }
  .btn.sec:hover { background: #2d2d3a; }
  .btn.danger { background: rgba(225,29,72,.18); color: #fda4af; border: 1px solid rgba(225,29,72,.35); }
  .btn.danger:hover { background: var(--danger); color: #fff; }
  .btn:disabled { opacity: .45; cursor: not-allowed; }
  .toolbar { display: flex; gap: 10px; margin-bottom: 18px; align-items: center; }
  .toolbar input { flex: 1; }
  .list-item { display: flex; align-items: center; gap: 12px; padding: 12px 16px; background: var(--card); border: 1px solid var(--border); border-radius: 10px; margin-bottom: 8px; }
  .list-item a { color: var(--text); text-decoration: none; font-weight: 600; display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .list-item a:hover { color: var(--accent-hi); }
  .meta { color: var(--dim); font-size: 12px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .grow { flex: 1; min-width: 0; }
  .bar { width: 100%; height: 8px; background: #0e0e13; border-radius: 99px; overflow: hidden; margin: 10px 0 6px; border: 1px solid var(--border); }
  .bar-fill { height: 100%; background: linear-gradient(90deg, var(--accent), var(--accent-hi)); transition: width .18s linear; }
  .toast { position: fixed; bottom: 20px; right: 24px; background: #1e1b2e; border: 1px solid var(--accent); color: var(--text); padding: 10px 16px; border-radius: 10px; font-size: 13px; display: none; }
  pre { background: #0d0d12; border: 1px solid var(--border); border-radius: 8px; padding: 12px; color: var(--muted); white-space: pre-wrap; font-size: 12.5px; margin-top: 10px; }
</style>
</head>
<body>
<aside>
  <div class="brand"><span>ZERG</span><span class="ver">v)HTML" + std::string(ZERG_VERSION_STRING) + R"HTML(</span></div>
  <a class=")HTML" + nav_cls("settings") + R"HTML(" href="zerg://settings">Settings</a>
  <a class=")HTML" + nav_cls("history") + R"HTML(" href="zerg://history">History</a>
  <a class=")HTML" + nav_cls("downloads") + R"HTML(" href="zerg://downloads">Downloads</a>
  <a class=")HTML" + nav_cls("bookmarks") + R"HTML(" href="zerg://bookmarks">Bookmarks</a>
  <a class=")HTML" + nav_cls("updates") + R"HTML(" href="zerg://updates">Updates</a>
</aside>
<main>
)HTML";
}

std::string RenderSettingsPage() {
  return CommonShellHead("Settings", "settings") + R"HTML(
<h1>Settings</h1>
<p class="sub">Changes save immediately to your local Zerg profile.</p>

<div class="card">
  <div class="row">
    <div><div class="label">Homepage</div><div class="desc">URL opened for new tabs</div></div>
    <input type="text" id="homepage" style="width:320px">
  </div>
  <div class="row">
    <div><div class="label">Default Search Engine</div><div class="desc">Used when typing queries in the address bar</div></div>
    <select id="search_engine">
      <option value="google">Google</option>
      <option value="duckduckgo">DuckDuckGo</option>
      <option value="brave">Brave Search</option>
      <option value="bing">Bing</option>
    </select>
  </div>
  <div class="row">
    <div><div class="label">Show Bookmarks Bar</div><div class="desc">Toggle with Ctrl+Shift+B</div></div>
    <input type="checkbox" id="show_bookmarks_bar">
  </div>
  <div class="row">
    <div><div class="label">Restore Previous Session</div><div class="desc">Reopen your last tabs when Zerg starts</div></div>
    <input type="checkbox" id="session_restore">
  </div>
  <div class="row">
    <div><div class="label">Idle Tab Sleeping (minutes)</div><div class="desc">Frees renderer RAM for idle background tabs (0 = off)</div></div>
    <input type="number" id="sleep_minutes" min="0" max="240" style="width:90px">
  </div>
</div>

<div class="card">
  <div class="row">
    <div><div class="label">UI & Typing Sound Effects</div><div class="desc">OFF by default (sound engine hooks in next release)</div></div>
    <input type="checkbox" id="sfx_enabled">
  </div>
  <div class="row">
    <div><div class="label">Sound Pack</div><div class="desc">Select sound profile when sound effects are enabled</div></div>
    <select id="sfx_pack">
      <option value="juicer">Juicer</option>
      <option value="subtle">Subtle Mechanical</option>
      <option value="off">Off</option>
    </select>
  </div>
  <div class="row">
    <div><div class="label">Sound Volume</div><div class="desc" id="vol_lbl">50%</div></div>
    <input type="range" id="sfx_volume" min="0" max="100">
  </div>
</div>

<button class="btn" onclick="saveSettings()">Save Settings</button>
<div class="toast" id="toast">Settings saved</div>

<script>
async function load() {
  const s = await (await fetch('zerg://api/settings')).json();
  document.getElementById('homepage').value = s.homepage;
  document.getElementById('search_engine').value = s.search_engine;
  document.getElementById('show_bookmarks_bar').checked = s.show_bookmarks_bar;
  document.getElementById('session_restore').checked = s.session_restore;
  document.getElementById('sleep_minutes').value = s.sleep_minutes;
  document.getElementById('sfx_enabled').checked = s.sfx_enabled;
  document.getElementById('sfx_pack').value = s.sfx_pack;
  document.getElementById('sfx_volume').value = s.sfx_volume;
  document.getElementById('vol_lbl').textContent = s.sfx_volume + '%';
}
document.getElementById('sfx_volume').oninput = e => {
  document.getElementById('vol_lbl').textContent = e.target.value + '%';
};
async function saveSettings() {
  const p = new URLSearchParams({
    homepage: document.getElementById('homepage').value,
    search_engine: document.getElementById('search_engine').value,
    show_bookmarks_bar: document.getElementById('show_bookmarks_bar').checked ? '1' : '0',
    session_restore: document.getElementById('session_restore').checked ? '1' : '0',
    sleep_minutes: document.getElementById('sleep_minutes').value || '0',
    sfx_enabled: document.getElementById('sfx_enabled').checked ? '1' : '0',
    sfx_pack: document.getElementById('sfx_pack').value,
    sfx_volume: document.getElementById('sfx_volume').value
  });
  await fetch('zerg://api/settings/save?' + p.toString());
  const t = document.getElementById('toast');
  t.style.display = 'block';
  setTimeout(() => t.style.display = 'none', 1600);
}
load();
</script>
</main></body></html>)HTML";
}

std::string RenderHistoryPage() {
  return CommonShellHead("History", "history") + R"HTML(
<h1>History</h1>
<p class="sub">Search or clear your browsing history (Ctrl+H).</p>
<div class="toolbar">
  <input type="text" id="q" placeholder="Search history..." oninput="load()">
  <button class="btn danger" onclick="clearAll()">Clear All</button>
</div>
<div id="list"></div>
<script>
function fmt(ts) { return new Date(ts * 1000).toLocaleString(); }
function esc(s) { return s.replace(/[&<>"']/g, m => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m])); }
async function load() {
  const q = encodeURIComponent(document.getElementById('q').value);
  const items = await (await fetch('zerg://api/history?q=' + q)).json();
  const el = document.getElementById('list');
  if (!items.length) { el.innerHTML = '<div class="card"><div class="desc">No history entries.</div></div>'; return; }
  el.innerHTML = items.map(i => `
    <div class="list-item">
      <div class="grow">
        <a href="${esc(i.url)}">${esc(i.title || i.url)}</a>
        <div class="meta">${esc(i.url)} &middot; ${fmt(i.timestamp)}</div>
      </div>
      <button class="btn sec" onclick="del(${i.id})">Remove</button>
    </div>`).join('');
}
async function del(id) { await fetch('zerg://api/history/delete?id=' + id); load(); }
async function clearAll() { await fetch('zerg://api/history/clear'); load(); }
load();
</script>
</main></body></html>)HTML";
}

std::string RenderDownloadsPage() {
  return CommonShellHead("Downloads", "downloads") + R"HTML(
<h1>Downloads</h1>
<p class="sub">Files download directly to your Windows Downloads folder (Ctrl+J).</p>
<div class="toolbar">
  <div class="grow"></div>
  <button class="btn sec" onclick="clearDone()">Clear Finished</button>
</div>
<div id="list"></div>
<script>
function mb(b) { return (b / 1048576).toFixed(2) + ' MB'; }
function esc(s) { return s.replace(/[&<>"']/g, m => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m])); }
async function load() {
  const items = await (await fetch('zerg://api/downloads')).json();
  const el = document.getElementById('list');
  if (!items.length) { el.innerHTML = '<div class="card"><div class="desc">No downloads in this session.</div></div>'; return; }
  el.innerHTML = items.map(d => {
    const pct = d.percent >= 0 ? d.percent : 0;
    const speed = (d.speed_bps / 1048576).toFixed(2) + ' MB/s';
    const sub = d.state === 'in_progress'
      ? `${pct}% &middot; ${mb(d.received_bytes)} / ${d.total_bytes > 0 ? mb(d.total_bytes) : '?'} &middot; ${speed}`
      : `${d.state.toUpperCase()} &middot; ${mb(d.received_bytes)}`;
    return `<div class="card">
      <div class="row" style="padding:0;border:none">
        <div class="grow">
          <div class="label">${esc(d.filename || d.url)}</div>
          <div class="desc">${sub}</div>
          ${d.state === 'in_progress' ? `<div class="bar"><div class="bar-fill" style="width:${pct}%"></div></div>` : ''}
        </div>
        <div style="display:flex;gap:8px">
          ${d.state === 'complete' ? `<button class="btn" onclick="act('open',${d.id})">Open</button><button class="btn sec" onclick="act('folder',${d.id})">Show in Folder</button>` : ''}
          ${d.state === 'in_progress' ? `<button class="btn danger" onclick="act('cancel',${d.id})">Cancel</button>` : ''}
        </div>
      </div>
    </div>`;
  }).join('');
}
async function act(a, id) { await fetch(`zerg://api/downloads/${a}?id=${id}`); load(); }
async function clearDone() { await fetch('zerg://api/downloads/clear'); load(); }
load();
setInterval(load, 500);
</script>
</main></body></html>)HTML";
}

std::string RenderBookmarksPage() {
  return CommonShellHead("Bookmarks", "bookmarks") + R"HTML(
<h1>Bookmarks</h1>
<p class="sub">Press Ctrl+D on any page to bookmark it, or Ctrl+Shift+B to toggle the native Bookmarks Bar.</p>
<div class="toolbar">
  <input type="text" id="btitle" placeholder="Title">
  <input type="text" id="burl" placeholder="https://...">
  <button class="btn" onclick="addBm()">Add Bookmark</button>
</div>
<div id="list"></div>
<script>
function esc(s) { return s.replace(/[&<>"']/g, m => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m])); }
async function load() {
  const items = await (await fetch('zerg://api/bookmarks')).json();
  const el = document.getElementById('list');
  if (!items.length) { el.innerHTML = '<div class="card"><div class="desc">No bookmarks saved yet.</div></div>'; return; }
  el.innerHTML = items.map(b => `
    <div class="list-item">
      <div class="grow">
        <a href="${esc(b.url)}">${esc(b.title || b.url)}</a>
        <div class="meta">${esc(b.url)}</div>
      </div>
      <button class="btn sec" onclick="del(${b.id})">Delete</button>
    </div>`).join('');
}
async function addBm() {
  const t = encodeURIComponent(document.getElementById('btitle').value);
  const u = encodeURIComponent(document.getElementById('burl').value);
  if (!u) return;
  await fetch(`zerg://api/bookmarks/add?title=${t}&url=${u}`);
  document.getElementById('btitle').value = '';
  document.getElementById('burl').value = '';
  load();
}
async function del(id) { await fetch('zerg://api/bookmarks/delete?id=' + id); load(); }
load();
</script>
</main></body></html>)HTML";
}

std::string RenderUpdatesPage() {
  return CommonShellHead("Updates", "updates") + R"HTML(
<h1>Zerg Auto-Updater</h1>
<p class="sub">Silent in-place binary updater from GitHub Releases (Vblam/Zerg) &mdash; no installer wizard required.</p>
<div class="card">
  <div class="row">
    <div>
      <div class="label" id="status_title">Current Version: v)HTML" + std::string(ZERG_VERSION_STRING) + R"HTML(</div>
      <div class="desc" id="status_sub">Click Check for Updates to query GitHub Releases.</div>
    </div>
    <div style="display:flex;gap:8px">
      <button class="btn sec" id="btn_check" onclick="checkNow()">Check for Updates</button>
      <button class="btn" id="btn_apply" style="display:none" onclick="applyNow()">Download &amp; Update Silently</button>
    </div>
  </div>
  <div id="prog_wrap" style="display:none;margin-top:12px">
    <div class="bar"><div class="bar-fill" id="bar_fill" style="width:0%"></div></div>
    <div class="desc" id="prog_text">0%</div>
  </div>
  <pre id="notes" style="display:none"></pre>
</div>
<script>
function mb(b) { return (b / 1048576).toFixed(2); }
async function poll() {
  const u = await (await fetch('zerg://api/updater/status')).json();
  const title = document.getElementById('status_title');
  const sub = document.getElementById('status_sub');
  const btnCheck = document.getElementById('btn_check');
  const btnApply = document.getElementById('btn_apply');
  const progWrap = document.getElementById('prog_wrap');
  const barFill = document.getElementById('bar_fill');
  const progText = document.getElementById('prog_text');
  const notes = document.getElementById('notes');

  if (u.release_notes) { notes.style.display = 'block'; notes.textContent = u.release_notes; }

  if (u.status === 'checking') {
    title.textContent = 'Checking GitHub Releases...';
    sub.textContent = 'Current version: v' + u.current_version;
    btnCheck.disabled = true; btnApply.style.display = 'none'; progWrap.style.display = 'none';
  } else if (u.status === 'up_to_date') {
    title.textContent = 'Zerg is up to date (v' + u.current_version + ')';
    sub.textContent = u.latest_version ? 'Latest GitHub Release: ' + u.latest_version : 'You are running the latest version.';
    btnCheck.disabled = false; btnApply.style.display = 'none'; progWrap.style.display = 'none';
  } else if (u.status === 'available') {
    title.textContent = 'Update Available: ' + u.latest_version;
    sub.textContent = 'Installed: v' + u.current_version + ' -> Ready to download raw Zerg.exe and swap silently.';
    btnCheck.disabled = false; btnApply.style.display = 'inline-block'; progWrap.style.display = 'none';
  } else if (u.status === 'downloading') {
    title.textContent = 'Downloading ' + u.latest_version + '...';
    sub.textContent = 'Zerg will swap the binary silently and relaunch once complete.';
    btnCheck.disabled = true; btnApply.style.display = 'none'; progWrap.style.display = 'block';
    barFill.style.width = u.percent + '%';
    progText.textContent = `${u.percent}%  -  ${mb(u.downloaded_bytes)} MB / ${u.total_bytes > 0 ? mb(u.total_bytes) : '?'} MB  (${u.speed_mbps.toFixed(2)} MB/s)`;
  } else if (u.status === 'applying') {
    title.textContent = 'Applying update & relaunching...';
    sub.textContent = 'Swapping Zerg.exe silently in place.';
    btnCheck.disabled = true; btnApply.style.display = 'none'; progWrap.style.display = 'block';
    barFill.style.width = '100%'; progText.textContent = '100% - Relaunching...';
  } else if (u.status === 'error') {
    title.textContent = 'Update check failed';
    sub.textContent = u.error || 'Unknown error';
    btnCheck.disabled = false; btnApply.style.display = 'none'; progWrap.style.display = 'none';
  } else {
    title.textContent = 'Current Version: v' + u.current_version;
    sub.textContent = 'Click Check for Updates to query GitHub Releases.';
    btnCheck.disabled = false;
  }
}
async function checkNow() { await fetch('zerg://api/updater/check'); poll(); }
async function applyNow() { await fetch('zerg://api/updater/apply'); poll(); }
poll();
setInterval(poll, 350);
</script>
</main></body></html>)HTML";
}

class MemoryResourceHandler final : public CefResourceHandler {
 public:
  MemoryResourceHandler(std::string data, std::string mime)
      : data_(std::move(data)), mime_(std::move(mime)) {}

  bool Open(CefRefPtr<CefRequest> request,
            bool& handle_request,
            CefRefPtr<CefCallback> callback) override {
    handle_request = true;
    return true;
  }

  void GetResponseHeaders(CefRefPtr<CefResponse> response,
                          int64_t& response_length,
                          CefString& redirectUrl) override {
    response->SetStatus(200);
    response->SetMimeType(mime_);
    response_length = static_cast<int64_t>(data_.size());
  }

  bool Read(void* data_out,
            int bytes_to_read,
            int& bytes_read,
            CefRefPtr<CefResourceReadCallback> callback) override {
    if (offset_ >= data_.size()) {
      bytes_read = 0;
      return false;
    }
    const size_t avail = data_.size() - offset_;
    const size_t n = std::min<size_t>(avail, static_cast<size_t>(bytes_to_read));
    std::memcpy(data_out, data_.data() + offset_, n);
    offset_ += n;
    bytes_read = static_cast<int>(n);
    return true;
  }

  void Cancel() override {}

 private:
  std::string data_;
  std::string mime_;
  size_t offset_ = 0;

  IMPLEMENT_REFCOUNTING(MemoryResourceHandler);
};

class ZergSchemeFactory final : public CefSchemeHandlerFactory {
 public:
  explicit ZergSchemeFactory(HWND main_hwnd) : main_hwnd_(main_hwnd) {}

  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser> browser,
                                       CefRefPtr<CefFrame> frame,
                                       const CefString& scheme_name,
                                       CefRefPtr<CefRequest> request) override {
    const std::string url = request->GetURL().ToString();
    auto strip_query = url.substr(0, url.find('?'));
    while (!strip_query.empty() && strip_query.back() == '/') strip_query.pop_back();
    const auto params = ParseQueryParams(url);

    // --- JSON API endpoints ---
    if (strip_query == "zerg://api/settings") {
      return new MemoryResourceHandler(SettingsStore::Instance().ToJson(),
                                       "application/json");
    }
    if (strip_query == "zerg://api/settings/save") {
      auto s = SettingsStore::Instance().Get();
      if (params.count("homepage") && !params.at("homepage").empty())
        s.homepage = params.at("homepage");
      if (params.count("search_engine")) s.search_engine = params.at("search_engine");
      if (params.count("show_bookmarks_bar"))
        s.show_bookmarks_bar = (params.at("show_bookmarks_bar") == "1");
      if (params.count("session_restore"))
        s.session_restore = (params.at("session_restore") == "1");
      if (params.count("sleep_minutes"))
        s.sleep_minutes = std::max(0, atoi(params.at("sleep_minutes").c_str()));
      if (params.count("sfx_enabled"))
        s.sfx_enabled = (params.at("sfx_enabled") == "1");
      if (params.count("sfx_pack")) s.sfx_pack = params.at("sfx_pack");
      if (params.count("sfx_volume"))
        s.sfx_volume = std::clamp(atoi(params.at("sfx_volume").c_str()), 0, 100);
      SettingsStore::Instance().Update(s);
      if (main_hwnd_) PostMessageW(main_hwnd_, kWmAppRefreshUi, 0, 0);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/history") {
      const std::string q = params.count("q") ? params.at("q") : "";
      return new MemoryResourceHandler(HistoryStore::Instance().ToJson(q),
                                       "application/json");
    }
    if (strip_query == "zerg://api/history/delete") {
      if (params.count("id")) {
        HistoryStore::Instance().Delete(
            _strtoui64(params.at("id").c_str(), nullptr, 10));
      }
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/history/clear") {
      HistoryStore::Instance().ClearAll();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/downloads") {
      return new MemoryResourceHandler(DownloadManager::Instance().ToJson(),
                                       "application/json");
    }
    if (strip_query == "zerg://api/downloads/open") {
      if (params.count("id"))
        DownloadManager::Instance().OpenFile(
            static_cast<uint32_t>(strtoul(params.at("id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/downloads/folder") {
      if (params.count("id"))
        DownloadManager::Instance().ShowInFolder(
            static_cast<uint32_t>(strtoul(params.at("id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/downloads/cancel") {
      if (params.count("id"))
        DownloadManager::Instance().Cancel(
            static_cast<uint32_t>(strtoul(params.at("id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/downloads/clear") {
      DownloadManager::Instance().ClearFinished();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/bookmarks") {
      return new MemoryResourceHandler(BookmarkStore::Instance().ToJson(),
                                       "application/json");
    }
    if (strip_query == "zerg://api/bookmarks/add") {
      if (params.count("url")) {
        BookmarkStore::Instance().Add(
            params.at("url"), params.count("title") ? params.at("title") : "");
        if (main_hwnd_) PostMessageW(main_hwnd_, kWmAppRefreshUi, 0, 0);
      }
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/bookmarks/delete") {
      if (params.count("id")) {
        BookmarkStore::Instance().RemoveById(
            _strtoui64(params.at("id").c_str(), nullptr, 10));
        if (main_hwnd_) PostMessageW(main_hwnd_, kWmAppRefreshUi, 0, 0);
      }
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/updater/status") {
      return new MemoryResourceHandler(AutoUpdater::Instance().ToJson(),
                                       "application/json");
    }
    if (strip_query == "zerg://api/updater/check") {
      AutoUpdater::Instance().CheckForUpdatesAsync();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (strip_query == "zerg://api/updater/apply") {
      AutoUpdater::Instance().StartDownloadAndApplyAsync();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }

    // --- HTML Internal Pages ---
    if (strip_query == "zerg://history") {
      return new MemoryResourceHandler(RenderHistoryPage(), "text/html");
    }
    if (strip_query == "zerg://downloads") {
      return new MemoryResourceHandler(RenderDownloadsPage(), "text/html");
    }
    if (strip_query == "zerg://bookmarks") {
      return new MemoryResourceHandler(RenderBookmarksPage(), "text/html");
    }
    if (strip_query == "zerg://updates") {
      return new MemoryResourceHandler(RenderUpdatesPage(), "text/html");
    }
    return new MemoryResourceHandler(RenderSettingsPage(), "text/html");
  }

 private:
  HWND main_hwnd_;
  IMPLEMENT_REFCOUNTING(ZergSchemeFactory);
};

}  // namespace

void RegisterZergSchemeHandler(HWND main_hwnd) {
  CefRegisterSchemeHandlerFactory("zerg", "", new ZergSchemeFactory(main_hwnd));
}

}  // namespace zerg
