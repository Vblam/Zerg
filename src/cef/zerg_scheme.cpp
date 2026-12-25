#include "cef/zerg_scheme.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstring>
#include <sstream>
#include <string>

#include "core/adblock.h"
#include "core/bookmarks.h"
#include "core/downloads.h"
#include "core/history.h"
#include "core/multistream_server.h"
#include "core/paths.h"
#include "core/settings.h"
#include "core/stats.h"
#include "core/tiles.h"
#include "core/updater.h"
#include "include/cef_resource_handler.h"
#include "include/cef_scheme.h"
#include "version.h"

namespace zerg {

namespace {

HWND g_main_hwnd = nullptr;
constexpr UINT kWmAppRefreshUi = WM_APP + 10;

std::string GetQueryParam(const std::string& query, const std::string& key) {
  std::stringstream ss(query);
  std::string pair;
  while (std::getline(ss, pair, '&')) {
    const auto eq = pair.find('=');
    const std::string k = (eq == std::string::npos) ? pair : pair.substr(0, eq);
    if (k == key) {
      return (eq == std::string::npos) ? "" : util::UrlDecode(pair.substr(eq + 1));
    }
  }
  return {};
}

std::string ThemeVarsCss() {
  const std::string th = SettingsStore::Instance().Get().theme;
  if (th == "indigo") return ":root{--bg:#070b18;--card:#0e152b;--card2:#162040;--border:#243154;--text:#f1f5f9;--muted:#94a3b8;--accent:#6366f1;--accent2:#38bdf8;}";
  if (th == "crimson") return ":root{--bg:#12060a;--card:#1b0b11;--card2:#28111a;--border:#3e1b29;--text:#fff1f2;--muted:#fda4af;--accent:#ef4444;--accent2:#fb7185;}";
  if (th == "emerald") return ":root{--bg:#06120e;--card:#0b1e17;--card2:#122e24;--border:#1d4234;--text:#ecfdf5;--muted:#6ee7b7;--accent:#10b981;--accent2:#34d399;}";
  if (th == "amber") return ":root{--bg:#120c05;--card:#1c140a;--card2:#291d0f;--border:#423018;--text:#fffbeb;--muted:#fcd34d;--accent:#f59e0b;--accent2:#fbbf24;}";
  if (th == "oled") return ":root{--bg:#000000;--card:#0a0a0d;--card2:#141419;--border:#23232b;--text:#fafafa;--muted:#a1a1aa;--accent:#a855f7;--accent2:#e879f9;}";
  return ":root{--bg:#07060d;--card:#100d1d;--card2:#1a1530;--border:#2c244d;--text:#f5f3ff;--muted:#a1a1aa;--accent:#9146ff;--accent2:#53fc18;}";
}

std::string BuildCommonHead(const std::string& title) {
  return "<!doctype html><html><head><meta charset='utf-8'><title>" + title +
         " - Zerg</title><style>" + ThemeVarsCss() +
         R"CSS(
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--text);font:14px/1.5 "Segoe UI",system-ui,sans-serif;min-height:100vh}
.shell{max-width:980px;margin:0 auto;padding:28px 24px 64px}
.nav{display:flex;gap:8px;flex-wrap:wrap;margin-bottom:26px;border-bottom:1px solid var(--border);padding-bottom:14px;align-items:center}
.brand{font-weight:800;font-size:16px;color:var(--accent);margin-right:12px;letter-spacing:.4px}
.nav a{color:var(--muted);text-decoration:none;padding:6px 12px;border-radius:8px;font-weight:600;font-size:13px}
.nav a:hover{background:var(--card2);color:var(--text)}
.nav a.active{background:rgba(145,70,255,.18);color:var(--text);border:1px solid var(--accent)}
h1{font-size:24px;font-weight:700;margin-bottom:6px}
.sub{color:var(--muted);margin-bottom:22px;font-size:13px}
.card{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:18px 20px;margin-bottom:16px}
.row{display:flex;align-items:center;justify-content:space-between;gap:16px;padding:10px 0;border-bottom:1px solid rgba(255,255,255,.06)}
.row:last-child{border-bottom:none}
.label{font-weight:600}.hint{color:var(--muted);font-size:12px;margin-top:2px}
input[type=text],input[type=number],select{background:#0b0a12;border:1px solid var(--border);color:var(--text);padding:8px 12px;border-radius:8px;font:inherit;outline:none}
input[type=text]:focus,select:focus{border-color:var(--accent)}
input[type=checkbox]{width:18px;height:18px;accent-color:var(--accent);cursor:pointer}
input[type=range]{accent-color:var(--accent)}
.btn{background:var(--accent);color:#fff;border:none;padding:8px 14px;border-radius:8px;font-weight:600;cursor:pointer;font-size:13px;text-decoration:none;display:inline-flex;align-items:center;gap:6px}
.btn:hover{filter:brightness(1.12)}
.btn.sec{background:var(--card2);color:var(--text);border:1px solid var(--border)}
.btn.danger{background:#dc2626}
.toolbar{display:flex;gap:10px;margin-bottom:16px;align-items:center;flex-wrap:wrap}
.toolbar input{flex:1;min-width:200px}
.item{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:10px 12px;border-radius:8px;border-bottom:1px solid rgba(255,255,255,.05)}
.item:hover{background:var(--card2)}
.item-main{min-width:0;flex:1}
.item-title{font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.item-url{color:var(--muted);font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.item a{color:inherit;text-decoration:none}
.badge{display:inline-block;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:700;background:rgba(145,70,255,.18);color:#c4b5fd}
.badge.ok{background:rgba(34,197,94,.18);color:#4ade80}
.badge.err{background:rgba(239,68,68,.18);color:#f87171}
.prog{height:8px;background:#0b0a12;border-radius:999px;overflow:hidden;margin-top:8px;border:1px solid var(--border)}
.prog>div{height:100%;background:linear-gradient(90deg,var(--accent),var(--accent2));width:0;transition:width .2s}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:12px}
.tile{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:16px 14px;display:flex;flex-direction:column;gap:6px;position:relative;text-decoration:none;color:var(--text);transition:border-color .15s,transform .15s}
.tile:hover{border-color:var(--accent);transform:translateY(-2px)}
.tile-del{position:absolute;top:6px;right:8px;background:transparent;border:none;color:var(--muted);cursor:pointer;font-size:12px;display:none}
.tile:hover .tile-del{display:block}
.stat-row{display:flex;gap:12px;flex-wrap:wrap;margin-bottom:20px}
.stat{flex:1;min-width:160px;background:var(--card);border:1px solid var(--border);border-radius:12px;padding:14px 16px}
.stat-num{font-size:24px;font-weight:800;color:var(--accent2)}
.toast{position:fixed;bottom:20px;right:20px;background:var(--accent);color:#fff;padding:10px 16px;border-radius:10px;font-weight:600;display:none}
</style></head><body><div class='shell'>)CSS";
}

std::string BuildNav(const std::string& active) {
  auto link = [&](const std::string& id, const std::string& label, const std::string& href) {
    return "<a href='" + href + "'" + (id == active ? " class='active'" : "") + ">" + label + "</a>";
  };
  const std::string multi_url = util::WideToUtf8(MultistreamServer::Instance().BuildUrl());
  return "<div class='nav'><span class='brand'>ZERG v" ZERG_VERSION_STR "</span>" +
         link("newtab", "Home", "zerg://newtab") +
         link("multi", "Multistream", multi_url) +
         link("shields", "Shields", "zerg://shields") +
         link("settings", "Settings", "zerg://settings") +
         link("history", "History", "zerg://history") +
         link("downloads", "Downloads", "zerg://downloads") +
         link("bookmarks", "Bookmarks", "zerg://bookmarks") +
         link("updates", "Updates", "zerg://updates") + "</div>";
}

std::string RenderNewTabPage() {
  return BuildCommonHead("New Tab") + BuildNav("newtab") + R"HTML(
<div style="text-align:center;margin:18px 0 24px">
  <h1 style="font-size:32px;letter-spacing:-.5px">Zerg Browser</h1>
  <div class="sub">Native Win32 + Direct2D &bull; Zero-bloat CEF 150 &bull; Built-in Adblock &amp; 7TV</div>
  <form id="searchForm" style="max-width:560px;margin:0 auto;display:flex;gap:8px">
    <input id="q" type="text" placeholder="Search the web or type a URL..." autofocus style="flex:1;padding:12px 16px;border-radius:12px;font-size:15px">
    <button class="btn" type="submit" style="padding:0 20px;border-radius:12px">Go</button>
  </form>
</div>
<div class="stat-row">
  <div class="stat"><div class="hint">Ads &amp; Trackers Blocked</div><div class="stat-num" id="sAds">0</div></div>
  <div class="stat"><div class="hint">Total Browser RAM</div><div class="stat-num" id="sRam">-- MB</div></div>
  <div class="stat"><div class="hint">Shortcuts</div><div class="hint" style="margin-top:6px;color:var(--text)">Alt+P PiP &bull; Alt+C Calc &bull; Alt+N Notes &bull; Ctrl+Shift+D Dark</div></div>
</div>
<div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px">
  <div class="label">Speed Dial</div>
  <button class="btn sec" onclick="addTile()">+ Add Tile</button>
</div>
<div class="grid" id="tiles"></div>
</div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
document.getElementById('searchForm').onsubmit=async(e)=>{
  e.preventDefault();
  const q=document.getElementById('q').value.trim();
  if(!q)return;
  if(/^https?:\/\//i.test(q)||(!q.includes(' ')&&q.includes('.')))location.href=/^https?:\/\//i.test(q)?q:'https://'+q;
  else location.href='https://www.google.com/search?q='+encodeURIComponent(q);
};
async function load(){
  const [st,tiles]=await Promise.all([fetch('zerg://api/stats').then(r=>r.json()),fetch('zerg://api/tiles').then(r=>r.json())]);
  document.getElementById('sAds').textContent=st.ads_blocked;
  document.getElementById('sRam').textContent=(st.ram_mb||'--')+' MB';
  const box=document.getElementById('tiles');
  box.innerHTML=tiles.map(t=>`<a class="tile" href="${esc(t.url)}"><button class="tile-del" onclick="delTile(event,${t.id})">X</button><div style="font-weight:700;font-size:15px">${esc(t.title)}</div><div class="hint" style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(t.url)}</div></a>`).join('');
}
async function addTile(){
  const title=prompt('Tile title (e.g. Twitch):');if(!title)return;
  const url=prompt('URL (e.g. https://www.twitch.tv):');if(!url)return;
  await fetch('zerg://api/tiles/add?title='+encodeURIComponent(title)+'&url='+encodeURIComponent(url));
  load();
}
async function delTile(e,id){e.preventDefault();e.stopPropagation();await fetch('zerg://api/tiles/delete?id='+id);load();}
load();
</script></body></html>)HTML";
}

std::string RenderShieldsPage() {
  return BuildCommonHead("Shields") + BuildNav("shields") + R"HTML(
<h1>Zerg Shields &amp; Privacy</h1>
<div class="sub">Native C++ network adblocker, Twitch HLS adblock, YouTube adblock &amp; SponsorBlock.</div>
<div class="stat-row">
  <div class="stat"><div class="hint">Blocked This Session</div><div class="stat-num" id="sAds">0</div></div>
  <div class="stat"><div class="hint">Active Protection</div><div class="stat-num" style="font-size:18px;margin-top:4px" id="sState">Active</div></div>
</div>
<div class="card">
  <div class="row"><div><div class="label">Network Ad &amp; Tracker Blocker</div><div class="hint">Blocks 100+ ad/tracker/popup domains at the CEF network layer</div></div><input id="enable_adblock" type="checkbox"></div>
  <div class="row"><div><div class="label">Twitch Stream Adblock</div><div class="hint">VAFT-style HLS Worker backup playlist interceptor (preserves 1080p60 &amp; React chat)</div></div><input id="enable_twitch_adblock" type="checkbox"></div>
  <div class="row"><div><div class="label">YouTube SponsorBlock</div><div class="hint">Auto-skips sponsor, self-promo, intro &amp; outro segments</div></div><input id="enable_sponsorblock" type="checkbox"></div>
  <div class="row"><div><div class="label">Cookie Banner Dismisser</div><div class="hint">Automatically rejects or hides GDPR cookie popups</div></div><input id="enable_cookie_dismisser" type="checkbox"></div>
  <div class="row"><div><div class="label">Strip Tracking URL Parameters</div><div class="hint">Removes utm_*, fbclid, gclid, si, igsh, etc. from links</div></div><input id="strip_tracking_params" type="checkbox"></div>
</div>
<div class="card">
  <div class="label" style="margin-bottom:8px">Whitelisted Sites (Shields Off)</div>
  <div class="toolbar"><input id="wlInput" type="text" placeholder="Add domain to whitelist (e.g. example.com)"><button class="btn" onclick="addWl()">Add</button></div>
  <div id="wlList"></div>
</div>
<button class="btn" onclick="save()">Save Shields Settings</button>
<div class="toast" id="toast">Saved!</div></div>
<script>
let cfg={};
async function load(){
  const [s,st]=await Promise.all([fetch('zerg://api/settings').then(r=>r.json()),fetch('zerg://api/stats').then(r=>r.json())]);
  cfg=s;
  document.getElementById('sAds').textContent=st.ads_blocked;
  document.getElementById('sState').textContent=s.enable_adblock?'Shields UP':'Paused';
  for(const k of ['enable_adblock','enable_twitch_adblock','enable_sponsorblock','enable_cookie_dismisser','strip_tracking_params']){
    document.getElementById(k).checked=!!s[k];
  }
  const box=document.getElementById('wlList');
  const wl=s.adblock_whitelist||[];
  box.innerHTML=wl.length?wl.map(h=>`<div class="item"><div class="item-title">${h}</div><button class="btn sec" onclick="toggleWl('${h}')">Remove</button></div>`).join(''):'<div class="hint">No whitelisted domains.</div>';
}
async function save(){
  const q=new URLSearchParams({
    enable_adblock:document.getElementById('enable_adblock').checked?'1':'0',
    enable_twitch_adblock:document.getElementById('enable_twitch_adblock').checked?'1':'0',
    enable_sponsorblock:document.getElementById('enable_sponsorblock').checked?'1':'0',
    enable_cookie_dismisser:document.getElementById('enable_cookie_dismisser').checked?'1':'0',
    strip_tracking_params:document.getElementById('strip_tracking_params').checked?'1':'0'
  });
  await fetch('zerg://api/settings/save?'+q.toString());
  const t=document.getElementById('toast');t.style.display='block';setTimeout(()=>t.style.display='none',1600);
  load();
}
async function addWl(){const h=document.getElementById('wlInput').value.trim();if(!h)return;await fetch('zerg://api/shields/whitelist?host='+encodeURIComponent(h));document.getElementById('wlInput').value='';load();}
async function toggleWl(h){await fetch('zerg://api/shields/whitelist?host='+encodeURIComponent(h));load();}
load();
</script></body></html>)HTML";
}

std::string RenderSettingsPage() {
  return BuildCommonHead("Settings") + BuildNav("settings") + R"HTML(
<h1>Settings</h1>
<div class="sub">Native C++20 Zerg Browser preferences. Most changes apply immediately.</div>
<div class="card">
  <div class="row"><div><div class="label">Theme Preset</div><div class="hint">Syncs instantly to both native Direct2D chrome and internal pages</div></div>
    <select id="theme"><option value="juicer">Juicer (Violet &amp; Neon)</option><option value="indigo">Indigo</option><option value="crimson">Crimson</option><option value="emerald">Emerald</option><option value="amber">Amber</option><option value="oled">Pure OLED</option></select>
  </div>
  <div class="row"><div><div class="label">Homepage</div><div class="hint">Default page for new tabs</div></div><input id="homepage" type="text" style="width:280px"></div>
  <div class="row"><div><div class="label">Default Search Engine</div></div>
    <select id="search_engine"><option value="google">Google</option><option value="duckduckgo">DuckDuckGo</option><option value="brave">Brave Search</option><option value="startpage">Startpage</option></select>
  </div>
  <div class="row"><div><div class="label">Show Bookmarks Bar</div><div class="hint">Toggle anytime with Ctrl+Shift+B</div></div><input id="show_bookmarks_bar" type="checkbox"></div>
  <div class="row"><div><div class="label">Restore Previous Session</div><div class="hint">Reopen tabs from your last session on startup</div></div><input id="session_restore" type="checkbox"></div>
</div>
<div class="card">
  <div class="row"><div><div class="label">Built-in 7TV Emotes</div><div class="hint">Zero-extension 7TV emotes on Twitch &amp; Kick (including Multistream chat)</div></div><input id="enable_seventv" type="checkbox"></div>
  <div class="row"><div><div class="label">Twitch Channel Points Auto-Claim</div><div class="hint">Automatically clicks bonus chests on Twitch</div></div><input id="enable_twitch_autoclaim" type="checkbox"></div>
  <div class="row"><div><div class="label">YouTube Auto-Max-Quality</div><div class="hint">Forces highest available quality on YouTube videos (off by default)</div></div><input id="youtube_auto_max_quality" type="checkbox"></div>
</div>
<div class="card">
  <div class="row"><div><div class="label">GPU Backend (restart required)</div><div class="hint">Direct3D 11 is fastest &amp; smoothest on Windows</div></div>
    <select id="gpu_backend"><option value="d3d11">Direct3D 11 (Recommended)</option><option value="d3d11on12">D3D11on12</option><option value="vulkan">Vulkan</option></select>
  </div>
  <div class="row"><div><div class="label">Hardware Video Decode (restart)</div><div class="hint">NVDEC / D3D11 hardware H.264/HEVC video decoding</div></div><input id="hardware_video_decode" type="checkbox"></div>
  <div class="row"><div><div class="label">Renderer Process Limit (restart)</div><div class="hint">Lower = less RAM (2 to 8)</div></div><input id="renderer_process_limit" type="number" min="2" max="8" style="width:90px"></div>
  <div class="row"><div><div class="label">V8 JS Heap Limit MB (restart)</div><div class="hint">Default 384 MB keeps Twitch/YouTube lean</div></div><input id="js_heap_limit_mb" type="number" min="256" max="2048" step="64" style="width:110px"></div>
  <div class="row"><div><div class="label">Sleep Idle Tabs (minutes)</div><div class="hint">Frees RAM on inactive tabs without working-set hacks (0 = off)</div></div><input id="sleep_minutes" type="number" min="0" max="120" style="width:90px"></div>
</div>
<div class="card">
  <div class="row"><div><div class="label">UI &amp; Keyboard Sound Effects</div><div class="hint">Optional typing SFX (OFF by default)</div></div><input id="sfx_enabled" type="checkbox"></div>
  <div class="row"><div><div class="label">Sound Pack</div></div>
    <select id="sfx_pack"><option value="juicer">Juicer</option><option value="soft">Soft</option><option value="mechanical">Mechanical</option><option value="glass">Glass</option><option value="cyber">Cyber</option></select>
  </div>
  <div class="row"><div><div class="label">SFX Volume (<span id="volLbl">35</span>%)</div></div>
    <input id="sfx_volume" type="range" min="0" max="100" oninput="document.getElementById('volLbl').textContent=this.value">
  </div>
</div>
<button class="btn" onclick="save()">Save Settings</button>
<div class="toast" id="toast">Settings saved!</div></div>
<script>
async function load(){
  const s=await fetch('zerg://api/settings').then(r=>r.json());
  for(const k of ['theme','homepage','search_engine','gpu_backend','renderer_process_limit','js_heap_limit_mb','sleep_minutes','sfx_pack','sfx_volume']){
    document.getElementById(k).value=s[k];
  }
  document.getElementById('volLbl').textContent=s.sfx_volume;
  for(const k of ['show_bookmarks_bar','session_restore','enable_seventv','enable_twitch_autoclaim','youtube_auto_max_quality','hardware_video_decode','sfx_enabled']){
    document.getElementById(k).checked=!!s[k];
  }
}
async function save(){
  const q=new URLSearchParams({
    theme:document.getElementById('theme').value,
    homepage:document.getElementById('homepage').value,
    search_engine:document.getElementById('search_engine').value,
    show_bookmarks_bar:document.getElementById('show_bookmarks_bar').checked?'1':'0',
    session_restore:document.getElementById('session_restore').checked?'1':'0',
    enable_seventv:document.getElementById('enable_seventv').checked?'1':'0',
    enable_twitch_autoclaim:document.getElementById('enable_twitch_autoclaim').checked?'1':'0',
    youtube_auto_max_quality:document.getElementById('youtube_auto_max_quality').checked?'1':'0',
    gpu_backend:document.getElementById('gpu_backend').value,
    hardware_video_decode:document.getElementById('hardware_video_decode').checked?'1':'0',
    renderer_process_limit:document.getElementById('renderer_process_limit').value,
    js_heap_limit_mb:document.getElementById('js_heap_limit_mb').value,
    sleep_minutes:document.getElementById('sleep_minutes').value,
    sfx_enabled:document.getElementById('sfx_enabled').checked?'1':'0',
    sfx_pack:document.getElementById('sfx_pack').value,
    sfx_volume:document.getElementById('sfx_volume').value
  });
  await fetch('zerg://api/settings/save?'+q.toString());
  const t=document.getElementById('toast');t.style.display='block';setTimeout(()=>location.reload(),450);
}
load();
</script></body></html>)HTML";
}

std::string RenderHistoryPage() {
  return BuildCommonHead("History") + BuildNav("history") + R"HTML(
<h1>History</h1>
<div class="sub">Pages you've visited in Zerg.</div>
<div class="toolbar">
  <input id="q" type="text" placeholder="Search history..." oninput="load()">
  <button class="btn danger" onclick="clearAll()">Clear All</button>
</div>
<div class="card" id="list">Loading...</div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function load(){
  const q=document.getElementById('q').value;
  const rows=await fetch('zerg://api/history?q='+encodeURIComponent(q)).then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="hint">No history entries found.</div>';return;}
  el.innerHTML=rows.map(r=>`<div class="item"><div class="item-main"><a href="${esc(r.url)}"><div class="item-title">${esc(r.title)}</div><div class="item-url">${esc(r.url)}</div></a></div><button class="btn sec" onclick="del(${r.id})">Remove</button></div>`).join('');
}
async function del(id){await fetch('zerg://api/history/delete?id='+id);load();}
async function clearAll(){await fetch('zerg://api/history/clear');load();}
load();
</script></body></html>)HTML";
}

std::string RenderDownloadsPage() {
  return BuildCommonHead("Downloads") + BuildNav("downloads") + R"HTML(
<h1>Downloads</h1>
<div class="sub">Active and completed file downloads.</div>
<div class="card" id="list">Loading...</div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const fmt=b=>b>1048576?(b/1048576).toFixed(1)+' MB':b>1024?(b/1024).toFixed(0)+' KB':b+' B';
async function load(){
  const rows=await fetch('zerg://api/downloads').then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="hint">No downloads yet.</div>';return;}
  el.innerHTML=rows.map(d=>{
    const pct=d.percent>=0?d.percent:(d.total>0?Math.round(d.received*100/d.total):0);
    const badge=d.complete?'<span class="badge ok">Complete</span>':d.canceled?'<span class="badge err">Canceled</span>':`<span class="badge">${pct}%</span>`;
    const acts=d.complete?`<button class="btn sec" onclick="act('open',${d.id})">Open</button><button class="btn sec" onclick="act('folder',${d.id})">Show in Folder</button>`:(!d.canceled?`<button class="btn danger" onclick="act('cancel',${d.id})">Cancel</button>`:'');
    return `<div class="item"><div class="item-main"><div class="item-title">${esc(d.name)} ${badge}</div><div class="item-url">${fmt(d.received)} / ${d.total>0?fmt(d.total):'?'}</div>${!d.complete&&!d.canceled?`<div class="prog"><div style="width:${pct}%"></div></div>`:''}</div><div style="display:flex;gap:8px">${acts}</div></div>`;
  }).join('');
}
async function act(a,id){await fetch('zerg://api/downloads/'+a+'?id='+id);load();}
load();setInterval(load,1200);
</script></body></html>)HTML";
}

std::string RenderBookmarksPage() {
  return BuildCommonHead("Bookmarks") + BuildNav("bookmarks") + R"HTML(
<h1>Bookmarks</h1>
<div class="sub">Saved sites shown on your bookmarks bar (Ctrl+Shift+B to toggle bar).</div>
<div class="toolbar">
  <input id="bt" type="text" placeholder="Title (e.g. Twitch)">
  <input id="bu" type="text" placeholder="https://www.twitch.tv">
  <button class="btn" onclick="addBm()">Add Bookmark</button>
</div>
<div class="card" id="list">Loading...</div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function load(){
  const rows=await fetch('zerg://api/bookmarks').then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="hint">No bookmarks yet.</div>';return;}
  el.innerHTML=rows.map(b=>`<div class="item"><div class="item-main"><a href="${esc(b.url)}"><div class="item-title">${esc(b.title)}</div><div class="item-url">${esc(b.url)}</div></a></div><button class="btn sec" onclick="del(${b.id})">Delete</button></div>`).join('');
}
async function addBm(){
  const t=document.getElementById('bt').value.trim(),u=document.getElementById('bu').value.trim();
  if(!u)return;
  await fetch('zerg://api/bookmarks/add?title='+encodeURIComponent(t||u)+'&url='+encodeURIComponent(u));
  document.getElementById('bt').value='';document.getElementById('bu').value='';load();
}
async function del(id){await fetch('zerg://api/bookmarks/delete?id='+id);load();}
load();
</script></body></html>)HTML";
}

std::string RenderUpdatesPage() {
  return BuildCommonHead("Updates") + BuildNav("updates") + R"HTML(
<h1>Auto-Update</h1>
<div class="sub">Checks GitHub Releases for <b>Vblam/Zerg</b> and swaps Zerg.exe silently in-place.</div>
<div class="card">
  <div class="row"><div><div class="label">Current Version</div></div><span class="badge">v<span id="cur"></span></span></div>
  <div class="row"><div><div class="label">Latest Release</div><div class="hint" id="msg">Checking...</div></div><span class="badge" id="lat">-</span></div>
  <div id="progWrap" style="display:none;margin-top:12px">
    <div class="hint" id="progTxt">Downloading...</div>
    <div class="prog"><div id="progBar"></div></div>
  </div>
  <div style="display:flex;gap:10px;margin-top:16px">
    <button class="btn sec" onclick="checkNow()">Check for Updates</button>
    <button class="btn" id="installBtn" style="display:none" onclick="installNow()">Download &amp; Restart</button>
  </div>
</div></div>
<script>
const fmtMB=b=>(b/1048576).toFixed(2)+' MB';
async function poll(){
  const s=await fetch('zerg://api/update/status').then(r=>r.json());
  document.getElementById('cur').textContent=s.current;
  document.getElementById('lat').textContent=s.latest?('v'+s.latest):'-';
  document.getElementById('msg').textContent=s.message||s.state;
  const inst=document.getElementById('installBtn');
  inst.style.display=(s.state==='available'&&s.download_url)?'inline-flex':'none';
  const pw=document.getElementById('progWrap');
  if(s.state==='downloading'||s.state==='installing'){
    pw.style.display='block';
    const pct=s.total>0?Math.min(100,Math.round(s.received*100/s.total)):0;
    document.getElementById('progBar').style.width=pct+'%';
    document.getElementById('progTxt').textContent=s.state==='installing'?'Swapping Zerg.exe and relaunching...':`${pct}% (${fmtMB(s.received)} / ${s.total>0?fmtMB(s.total):'?'} at ${fmtMB(s.speed)}/s)`;
  }else{pw.style.display='none';}
}
async function checkNow(){await fetch('zerg://api/update/check');poll();}
async function installNow(){await fetch('zerg://api/update/install');poll();}
poll();setInterval(poll,700);
</script></body></html>)HTML";
}

class MemoryResourceHandler final : public CefResourceHandler {
 public:
  MemoryResourceHandler(std::string body, std::string mime)
      : body_(std::move(body)), mime_(std::move(mime)) {}

  bool Open(CefRefPtr<CefRequest> request,
            bool& handle_request,
            CefRefPtr<CefCallback> callback) override {
    handle_request = true;
    return true;
  }

  void GetResponseHeaders(CefRefPtr<CefResponse> response,
                          int64_t& response_length,
                          CefString& redirectUrl) override {
    response->SetMimeType(mime_);
    response->SetStatus(200);
    response->SetHeaderByName("Cache-Control", "no-store", true);
    response_length = static_cast<int64_t>(body_.size());
  }

  bool Read(void* data_out,
            int bytes_to_read,
            int& bytes_read,
            CefRefPtr<CefResourceReadCallback> callback) override {
    if (offset_ >= body_.size()) {
      bytes_read = 0;
      return false;
    }
    const size_t avail = body_.size() - offset_;
    const size_t n = std::min(avail, static_cast<size_t>(bytes_to_read));
    std::memcpy(data_out, body_.data() + offset_, n);
    offset_ += n;
    bytes_read = static_cast<int>(n);
    return true;
  }

  void Cancel() override {}

 private:
  std::string body_;
  std::string mime_;
  size_t offset_ = 0;

  IMPLEMENT_REFCOUNTING(MemoryResourceHandler);
};

class ZergSchemeHandlerFactory final : public CefSchemeHandlerFactory {
 public:
  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser> browser,
                                       CefRefPtr<CefFrame> frame,
                                       const CefString& scheme_name,
                                       CefRefPtr<CefRequest> request) override {
    const std::string full = request->GetURL().ToString();
    std::string rest = full;
    if (rest.rfind("zerg://", 0) == 0) rest = rest.substr(7);

    std::string query;
    const auto qpos = rest.find('?');
    if (qpos != std::string::npos) {
      query = rest.substr(qpos + 1);
      rest = rest.substr(0, qpos);
    }
    while (!rest.empty() && rest.back() == '/') rest.pop_back();

    if (rest == "api/stats") {
      std::ostringstream oss;
      oss << "{\"ads_blocked\":" << Stats::Instance().AdsBlocked()
          << ",\"ram_mb\":" << Stats::Instance().RamMb() << "}";
      return new MemoryResourceHandler(oss.str(), "application/json");
    }
    if (rest == "api/tiles") {
      return new MemoryResourceHandler(TileStore::Instance().ToJson(), "application/json");
    }
    if (rest == "api/tiles/add") {
      TileStore::Instance().Add(GetQueryParam(query, "title"), GetQueryParam(query, "url"));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/tiles/delete") {
      const uint64_t id = static_cast<uint64_t>(strtoull(GetQueryParam(query, "id").c_str(), nullptr, 10));
      TileStore::Instance().Remove(id);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/shields/whitelist") {
      const std::string h = util::ExtractHost(GetQueryParam(query, "host"));
      const std::string target = h.empty() ? GetQueryParam(query, "host") : h;
      SettingsStore::Instance().ToggleWhitelistHost(target);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/settings") {
      return new MemoryResourceHandler(SettingsStore::Instance().ToJson(), "application/json");
    }
    if (rest == "api/settings/save") {
      auto s = SettingsStore::Instance().Get();
      auto applyStr = [&](const char* k, std::string& dst) {
        const std::string v = GetQueryParam(query, k);
        if (!v.empty()) dst = v;
      };
      auto applyBool = [&](const char* k, bool& dst) {
        const std::string v = GetQueryParam(query, k);
        if (!v.empty()) dst = (v == "1");
      };
      auto applyInt = [&](const char* k, int& dst, int lo, int hi) {
        const std::string v = GetQueryParam(query, k);
        if (!v.empty()) dst = std::clamp(atoi(v.c_str()), lo, hi);
      };
      applyStr("theme", s.theme);
      applyStr("homepage", s.homepage);
      applyStr("search_engine", s.search_engine);
      applyStr("gpu_backend", s.gpu_backend);
      applyStr("sfx_pack", s.sfx_pack);
      applyBool("show_bookmarks_bar", s.show_bookmarks_bar);
      applyBool("session_restore", s.session_restore);
      applyBool("enable_adblock", s.enable_adblock);
      applyBool("enable_twitch_adblock", s.enable_twitch_adblock);
      applyBool("enable_sponsorblock", s.enable_sponsorblock);
      applyBool("enable_cookie_dismisser", s.enable_cookie_dismisser);
      applyBool("strip_tracking_params", s.strip_tracking_params);
      applyBool("enable_seventv", s.enable_seventv);
      applyBool("enable_twitch_autoclaim", s.enable_twitch_autoclaim);
      applyBool("youtube_auto_max_quality", s.youtube_auto_max_quality);
      applyBool("hardware_video_decode", s.hardware_video_decode);
      applyBool("sfx_enabled", s.sfx_enabled);
      applyInt("renderer_process_limit", s.renderer_process_limit, 2, 8);
      applyInt("js_heap_limit_mb", s.js_heap_limit_mb, 256, 2048);
      applyInt("sleep_minutes", s.sleep_minutes, 0, 120);
      applyInt("sfx_volume", s.sfx_volume, 0, 100);
      SettingsStore::Instance().Update(s);
      if (g_main_hwnd) PostMessageW(g_main_hwnd, kWmAppRefreshUi, 0, 0);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/history") {
      return new MemoryResourceHandler(
          HistoryStore::Instance().ToJson(GetQueryParam(query, "q")), "application/json");
    }
    if (rest == "api/history/delete") {
      HistoryStore::Instance().DeleteById(
          static_cast<uint64_t>(strtoull(GetQueryParam(query, "id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/history/clear") {
      HistoryStore::Instance().ClearAll();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/bookmarks") {
      return new MemoryResourceHandler(BookmarkStore::Instance().ToJson(), "application/json");
    }
    if (rest == "api/bookmarks/add") {
      BookmarkStore::Instance().Add(GetQueryParam(query, "url"), GetQueryParam(query, "title"));
      if (g_main_hwnd) PostMessageW(g_main_hwnd, kWmAppRefreshUi, 0, 0);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/bookmarks/delete") {
      BookmarkStore::Instance().RemoveById(
          static_cast<uint64_t>(strtoull(GetQueryParam(query, "id").c_str(), nullptr, 10)));
      if (g_main_hwnd) PostMessageW(g_main_hwnd, kWmAppRefreshUi, 0, 0);
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/downloads") {
      return new MemoryResourceHandler(DownloadManager::Instance().ToJson(), "application/json");
    }
    if (rest == "api/downloads/cancel") {
      DownloadManager::Instance().Cancel(static_cast<uint32_t>(strtoul(GetQueryParam(query, "id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/downloads/open") {
      DownloadManager::Instance().OpenFile(static_cast<uint32_t>(strtoul(GetQueryParam(query, "id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/downloads/folder") {
      DownloadManager::Instance().ShowInFolder(static_cast<uint32_t>(strtoul(GetQueryParam(query, "id").c_str(), nullptr, 10)));
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/update/status") {
      return new MemoryResourceHandler(AutoUpdater::Instance().ToJson(), "application/json");
    }
    if (rest == "api/update/check") {
      AutoUpdater::Instance().CheckForUpdatesAsync();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }
    if (rest == "api/update/install") {
      AutoUpdater::Instance().DownloadAndInstallAsync();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }

    if (rest == "multi" || rest == "multistream") {
      const std::string target = util::WideToUtf8(MultistreamServer::Instance().BuildUrl(GetQueryParam(query, "c")));
      return new MemoryResourceHandler(
          "<!doctype html><html><head><meta http-equiv='refresh' content='0;url=" + target + "'></head><body style='background:#07060d'></body></html>",
          "text/html; charset=utf-8");
    }
    if (rest == "shields") return new MemoryResourceHandler(RenderShieldsPage(), "text/html; charset=utf-8");
    if (rest == "history") return new MemoryResourceHandler(RenderHistoryPage(), "text/html; charset=utf-8");
    if (rest == "downloads") return new MemoryResourceHandler(RenderDownloadsPage(), "text/html; charset=utf-8");
    if (rest == "bookmarks") return new MemoryResourceHandler(RenderBookmarksPage(), "text/html; charset=utf-8");
    if (rest == "updates") return new MemoryResourceHandler(RenderUpdatesPage(), "text/html; charset=utf-8");
    if (rest == "settings") return new MemoryResourceHandler(RenderSettingsPage(), "text/html; charset=utf-8");
    return new MemoryResourceHandler(RenderNewTabPage(), "text/html; charset=utf-8");
  }

 private:
  IMPLEMENT_REFCOUNTING(ZergSchemeHandlerFactory);
};

}  // namespace

void RegisterZergSchemeHandler(HWND main_hwnd) {
  g_main_hwnd = main_hwnd;
  CefRegisterSchemeHandlerFactory("zerg", "", new ZergSchemeHandlerFactory());
}

}  // namespace zerg
