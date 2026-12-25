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
  if (th == "indigo") {
    return ":root{--bg:#060a16;--bg2:#0c1326;--card:rgba(14,22,43,.78);--card-solid:#0e162b;--card2:#162242;--border:rgba(129,140,248,.22);--border-soft:rgba(255,255,255,.07);--text:#f8fafc;--muted:#94a3b8;--accent:#818cf8;--accent2:#38bdf8;--glow:rgba(129,140,248,.22);--glow2:rgba(56,189,248,.12);}";
  }
  if (th == "crimson") {
    return ":root{--bg:#100509;--bg2:#1a0910;--card:rgba(30,11,19,.8);--card-solid:#1e0b13;--card2:#2e121e;--border:rgba(244,63,94,.24);--border-soft:rgba(255,255,255,.07);--text:#fff1f2;--muted:#fda4af;--accent:#f43f5e;--accent2:#fb923c;--glow:rgba(244,63,94,.22);--glow2:rgba(251,146,60,.12);}";
  }
  if (th == "emerald") {
    return ":root{--bg:#05100c;--bg2:#0a1c15;--card:rgba(13,36,28,.8);--card-solid:#0d241c;--card2:#14362a;--border:rgba(16,185,129,.24);--border-soft:rgba(255,255,255,.07);--text:#ecfdf5;--muted:#6ee7b7;--accent:#10b981;--accent2:#34d399;--glow:rgba(16,185,129,.22);--glow2:rgba(52,211,153,.12);}";
  }
  if (th == "amber") {
    return ":root{--bg:#110b04;--bg2:#1b1207;--card:rgba(34,23,10,.8);--card-solid:#22170a;--card2:#33220f;--border:rgba(245,158,11,.24);--border-soft:rgba(255,255,255,.07);--text:#fffbeb;--muted:#fde68a;--accent:#f59e0b;--accent2:#fde047;--glow:rgba(245,158,11,.2);--glow2:rgba(253,224,71,.1);}";
  }
  if (th == "oled") {
    return ":root{--bg:#000000;--bg2:#09090d;--card:rgba(12,12,18,.9);--card-solid:#0c0c12;--card2:#171721;--border:rgba(192,132,252,.22);--border-soft:rgba(255,255,255,.08);--text:#fafafa;--muted:#a1a1aa;--accent:#c084fc;--accent2:#f472b6;--glow:rgba(192,132,252,.18);--glow2:rgba(244,114,182,.09);}";
  }
  return ":root{--bg:#07060e;--bg2:#100d1f;--card:rgba(19,16,36,.78);--card-solid:#131024;--card2:#1e1838;--border:rgba(157,92,255,.24);--border-soft:rgba(255,255,255,.07);--text:#f5f3ff;--muted:#a9a2be;--accent:#9d5cff;--accent2:#53fc18;--glow:rgba(157,92,255,.22);--glow2:rgba(83,252,24,.09);}";
}

std::string BuildCommonHead(const std::string& title) {
  return "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>" + title +
         " - Zerg</title><style>" + ThemeVarsCss() +
         R"CSS(
*{box-sizing:border-box;margin:0;padding:0}
html{color-scheme:dark}
body{
  background:
    radial-gradient(900px 480px at 14% -8%,var(--glow),transparent 62%),
    radial-gradient(760px 440px at 92% 6%,var(--glow2),transparent 58%),
    radial-gradient(circle at 1px 1px,rgba(255,255,255,.045) 1px,transparent 0) 0 0/26px 26px,
    var(--bg);
  color:var(--text);
  font:14px/1.55 "Segoe UI Variable Text","Segoe UI",system-ui,sans-serif;
  min-height:100vh;
  -webkit-font-smoothing:antialiased;
}
.shell{max-width:1020px;margin:0 auto;padding:20px 24px 72px}
.nav{
  position:sticky;top:12px;z-index:20;
  display:flex;gap:6px;flex-wrap:wrap;align-items:center;
  padding:8px 12px;margin-bottom:28px;
  background:rgba(10,8,20,.72);
  backdrop-filter:blur(16px);
  border:1px solid var(--border-soft);
  border-radius:16px;
  box-shadow:0 12px 36px rgba(0,0,0,.42),inset 0 1px 0 rgba(255,255,255,.06);
}
.brand{
  display:inline-flex;align-items:center;gap:8px;
  font-weight:800;font-size:15px;letter-spacing:.4px;
  color:var(--text);text-decoration:none;margin-right:8px;padding:4px 8px 4px 4px;
}
.brand-mark{
  width:26px;height:26px;border-radius:8px;
  background:linear-gradient(135deg,var(--accent),#4c1d95);
  border:1px solid rgba(255,255,255,.18);
  display:inline-flex;align-items:center;justify-content:center;
  box-shadow:0 0 16px var(--glow);
}
.ver{
  font-size:11px;font-weight:700;padding:2px 7px;border-radius:999px;
  background:rgba(255,255,255,.06);color:var(--muted);border:1px solid var(--border-soft);
}
.nav-links{display:flex;gap:4px;flex-wrap:wrap;flex:1;justify-content:flex-end}
.nav-links a{
  color:var(--muted);text-decoration:none;
  padding:6px 11px;border-radius:10px;
  font-weight:600;font-size:12.5px;
  border:1px solid transparent;
  transition:all .16s ease;
}
.nav-links a:hover{background:rgba(255,255,255,.06);color:var(--text)}
.nav-links a.active{
  background:linear-gradient(135deg,rgba(157,92,255,.22),rgba(157,92,255,.08));
  color:var(--text);border-color:var(--border);
  box-shadow:inset 0 1px 0 rgba(255,255,255,.08);
}
.page-head{margin-bottom:22px;display:flex;align-items:flex-end;justify-content:space-between;gap:16px;flex-wrap:wrap}
h1{font-size:28px;font-weight:800;letter-spacing:-.5px;line-height:1.15}
.sub{color:var(--muted);font-size:13.5px;margin-top:4px}
.sec-title{
  font-size:11.5px;font-weight:800;text-transform:uppercase;letter-spacing:1.1px;
  color:var(--muted);margin:20px 4px 10px;display:flex;align-items:center;gap:8px;
}
.sec-title::before{content:'';width:6px;height:6px;border-radius:99px;background:var(--accent);box-shadow:0 0 10px var(--accent)}
.card{
  background:var(--card);
  backdrop-filter:blur(12px);
  border:1px solid var(--border-soft);
  border-radius:18px;
  padding:6px 20px;
  margin-bottom:14px;
  box-shadow:0 10px 30px rgba(0,0,0,.28),inset 0 1px 0 rgba(255,255,255,.045);
}
.card.pad{padding:18px 20px}
.row{
  display:flex;align-items:center;justify-content:space-between;gap:20px;
  padding:14px 0;border-bottom:1px solid var(--border-soft);
}
.row:last-child{border-bottom:none}
.label{font-weight:650;font-size:14px;color:var(--text)}
.hint{color:var(--muted);font-size:12.5px;margin-top:2px;line-height:1.4}
input[type=text],input[type=number],select{
  background:rgba(0,0,0,.38);
  border:1px solid var(--border-soft);
  color:var(--text);padding:9px 12px;border-radius:10px;
  font:inherit;font-size:13px;outline:none;transition:border-color .15s,box-shadow .15s;
}
input[type=text]:focus,input[type=number]:focus,select:focus{
  border-color:var(--accent);box-shadow:0 0 0 3px var(--glow);
}
select option{background:#100d1f;color:#f5f3ff}
input[type=range]{accent-color:var(--accent);cursor:pointer;width:160px}

/* Custom animated toggle switch */
.sw{position:relative;display:inline-block;width:44px;height:24px;flex-shrink:0}
.sw input{opacity:0;width:0;height:0}
.sw span{
  position:absolute;inset:0;cursor:pointer;border-radius:999px;
  background:rgba(255,255,255,.11);border:1px solid var(--border-soft);
  transition:all .18s ease;
}
.sw span::before{
  content:'';position:absolute;left:3px;top:3px;width:16px;height:16px;border-radius:50%;
  background:#e2e8f0;transition:transform .18s cubic-bezier(.34,1.56,.64,1);
  box-shadow:0 2px 5px rgba(0,0,0,.4);
}
.sw input:checked+span{
  background:var(--accent);border-color:var(--accent);
  box-shadow:0 0 14px var(--glow);
}
.sw input:checked+span::before{transform:translateX(20px);background:#fff}

.btn{
  background:linear-gradient(135deg,var(--accent),color-mix(in srgb,var(--accent) 72%,#000));
  color:#fff;border:1px solid rgba(255,255,255,.14);
  padding:9px 16px;border-radius:11px;font-weight:700;cursor:pointer;
  font-size:13px;text-decoration:none;display:inline-flex;align-items:center;gap:7px;
  box-shadow:0 6px 18px var(--glow);transition:transform .12s,filter .15s;
}
.btn:hover{filter:brightness(1.12);transform:translateY(-1px)}
.btn:active{transform:translateY(0)}
.btn.sec{background:rgba(255,255,255,.06);color:var(--text);border:1px solid var(--border-soft);box-shadow:none}
.btn.sec:hover{background:rgba(255,255,255,.11)}
.btn.danger{background:linear-gradient(135deg,#e11d48,#9f1239);box-shadow:0 6px 18px rgba(225,29,72,.28)}
.toolbar{display:flex;gap:10px;margin-bottom:14px;align-items:center;flex-wrap:wrap}
.toolbar input{flex:1;min-width:220px}
.item{
  display:flex;align-items:center;justify-content:space-between;gap:14px;
  padding:12px 12px;border-radius:12px;border-bottom:1px solid var(--border-soft);
  transition:background .12s;
}
.item:last-child{border-bottom:none}
.item:hover{background:rgba(255,255,255,.045)}
.item-main{min-width:0;flex:1}
.item-title{font-weight:650;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:var(--text)}
.item-url{color:var(--muted);font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;margin-top:2px}
.item a{color:inherit;text-decoration:none}
.badge{
  display:inline-flex;align-items:center;gap:5px;padding:3px 9px;border-radius:999px;
  font-size:11px;font-weight:750;background:rgba(157,92,255,.18);color:var(--text);
  border:1px solid var(--border);
}
.badge.ok{background:rgba(34,197,94,.16);color:#4ade80;border-color:rgba(74,222,128,.3)}
.badge.err{background:rgba(244,63,94,.16);color:#fb7185;border-color:rgba(251,113,133,.3)}
.badge.warn{background:rgba(245,158,11,.16);color:#fcd34d;border-color:rgba(252,211,77,.3)}
.prog{height:8px;background:rgba(0,0,0,.45);border-radius:999px;overflow:hidden;margin-top:10px;border:1px solid var(--border-soft)}
.prog>div{height:100%;background:linear-gradient(90deg,var(--accent),var(--accent2));width:0;transition:width .25s ease}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(175px,1fr));gap:12px}
.tile{
  background:var(--card);border:1px solid var(--border-soft);border-radius:16px;
  padding:16px;display:flex;flex-direction:column;gap:10px;position:relative;
  text-decoration:none;color:var(--text);
  transition:border-color .16s,transform .16s,box-shadow .16s;
}
.tile:hover{border-color:var(--accent);transform:translateY(-3px);box-shadow:0 12px 28px rgba(0,0,0,.38),0 0 0 1px var(--glow)}
.tile-ico{
  width:36px;height:36px;border-radius:11px;display:flex;align-items:center;justify-content:center;
  font-weight:800;font-size:16px;color:#fff;box-shadow:inset 0 1px 0 rgba(255,255,255,.25);
}
.tile-del{
  position:absolute;top:10px;right:10px;width:22px;height:22px;border-radius:7px;
  background:rgba(0,0,0,.45);border:1px solid var(--border-soft);color:var(--muted);
  cursor:pointer;font-size:11px;display:none;align-items:center;justify-content:center;
}
.tile:hover .tile-del{display:flex}
.tile-del:hover{background:#e11d48;color:#fff;border-color:#e11d48}
.stat-row{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin-bottom:22px}
.stat{
  background:var(--card);border:1px solid var(--border-soft);border-radius:16px;
  padding:16px 18px;box-shadow:inset 0 1px 0 rgba(255,255,255,.04);
}
.stat-num{font-size:28px;font-weight:800;letter-spacing:-.5px;color:var(--accent2);margin-top:4px}
kbd{
  display:inline-block;padding:2px 6px;border-radius:6px;font:600 11px/1.2 "Consolas",monospace;
  background:rgba(255,255,255,.07);border:1px solid var(--border-soft);color:var(--text);
}
.themes{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:10px;margin-top:8px}
.tcard{
  cursor:pointer;padding:12px;border-radius:13px;border:1.5px solid var(--border-soft);
  background:rgba(0,0,0,.28);transition:all .15s;display:flex;flex-direction:column;gap:8px;
}
.tcard:hover{transform:translateY(-2px);border-color:rgba(255,255,255,.22)}
.tcard.sel{border-color:var(--accent);box-shadow:0 0 0 3px var(--glow)}
.tswatch{height:26px;border-radius:8px;border:1px solid rgba(255,255,255,.12)}
.tname{font-size:12.5px;font-weight:700;color:var(--text)}
.empty{text-align:center;padding:34px 16px;color:var(--muted)}
.empty b{display:block;color:var(--text);font-size:15px;margin-bottom:4px}
.savebar{
  position:sticky;bottom:16px;margin-top:20px;display:flex;align-items:center;justify-content:space-between;
  gap:12px;padding:12px 16px;border-radius:14px;
  background:rgba(10,8,20,.82);backdrop-filter:blur(16px);
  border:1px solid var(--border);box-shadow:0 14px 36px rgba(0,0,0,.5);
}
.toast{
  position:fixed;bottom:22px;right:22px;z-index:99;
  background:var(--card-solid);color:var(--text);
  border:1px solid var(--accent2);padding:10px 16px;border-radius:12px;
  font-weight:700;font-size:13px;box-shadow:0 12px 30px rgba(0,0,0,.5),0 0 18px var(--glow2);
  opacity:0;transform:translateY(10px);pointer-events:none;transition:all .2s ease;
}
.toast.show{opacity:1;transform:translateY(0)}
</style></head><body><div class='shell'>)CSS";
}

std::string BuildNav(const std::string& active) {
  auto link = [&](const std::string& id, const std::string& label, const std::string& href) {
    return "<a href='" + href + "'" + (id == active ? " class='active'" : "") + ">" + label + "</a>";
  };
  const std::string multi_url = util::WideToUtf8(MultistreamServer::Instance().BuildUrl());
  return "<div class='nav'>"
         "<a class='brand' href='zerg://newtab'>"
         "<span class='brand-mark'><svg width='15' height='15' viewBox='0 0 24 24' fill='none' stroke='#fff' stroke-width='2.6' stroke-linecap='round' stroke-linejoin='round'><path d='M5 6h14L5 18h14'/></svg></span>"
         "ZERG <span class='ver'>v" ZERG_VERSION_STR "</span></a>"
         "<div class='nav-links'>" +
         link("newtab", "Home", "zerg://newtab") +
         link("multi", "Multistream", multi_url) +
         link("shields", "Shields", "zerg://shields") +
         link("settings", "Settings", "zerg://settings") +
         link("history", "History", "zerg://history") +
         link("downloads", "Downloads", "zerg://downloads") +
         link("bookmarks", "Bookmarks", "zerg://bookmarks") +
         link("updates", "Updates", "zerg://updates") +
         "</div></div>";
}

std::string RenderNewTabPage() {
  return BuildCommonHead("New Tab") + BuildNav("newtab") + R"HTML(
<div style="text-align:center;margin:28px 0 30px">
  <div id="clock" style="font-size:52px;font-weight:800;letter-spacing:-1.5px;line-height:1">00:00</div>
  <div id="greet" class="sub" style="font-size:15px;margin-top:8px;margin-bottom:22px">Welcome back to Zerg.</div>
  <form id="searchForm" style="max-width:620px;margin:0 auto;display:flex;gap:8px;padding:6px;background:rgba(10,8,20,.68);backdrop-filter:blur(14px);border:1px solid var(--border);border-radius:16px;box-shadow:0 16px 40px rgba(0,0,0,.42),0 0 36px var(--glow)">
    <input id="q" type="text" placeholder="Search anything or drop a URL...  (try >multi, >dark, >settings)" autofocus style="flex:1;padding:11px 14px;border:none;background:transparent;box-shadow:none;font-size:15px">
    <button class="btn" type="submit" style="border-radius:11px;padding:0 22px">Go</button>
  </form>
</div>
<div class="stat-row">
  <div class="stat"><div class="hint">Ads &amp; Trackers Blocked</div><div class="stat-num" id="sAds">0</div></div>
  <div class="stat"><div class="hint">Browser RAM Usage</div><div class="stat-num" id="sRam">-- MB</div></div>
  <div class="stat">
    <div class="hint" style="margin-bottom:8px">Power Hotkeys</div>
    <div style="display:flex;flex-wrap:wrap;gap:6px;font-size:12px;color:var(--muted)">
      <span><kbd>Alt+P</kbd> PiP</span>
      <span><kbd>Alt+C</kbd> Calc</span>
      <span><kbd>Alt+N</kbd> Notes</span>
      <span><kbd>Ctrl+Shift+D</kbd> Dark</span>
    </div>
  </div>
</div>
<div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px">
  <div class="sec-title" style="margin:0">Speed Dial</div>
  <button class="btn sec" onclick="addTile()">+ Add Tile</button>
</div>
<div class="grid" id="tiles"></div>
</div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const colors=['linear-gradient(135deg,#9146ff,#5b21b6)','linear-gradient(135deg,#ef4444,#991b1b)','linear-gradient(135deg,#22c55e,#15803d)','linear-gradient(135deg,#3b82f6,#1d4ed8)','linear-gradient(135deg,#f59e0b,#b45309)','linear-gradient(135deg,#ec4899,#9d174d)'];
function pickColor(s){
  s=String(s||'').toLowerCase();
  if(s.includes('twitch'))return colors[0];
  if(s.includes('youtube'))return colors[1];
  if(s.includes('kick'))return colors[2];
  if(s.includes('github'))return 'linear-gradient(135deg,#475569,#1e293b)';
  let h=0;for(let i=0;i<s.length;i++)h=(h*31+s.charCodeAt(i))>>>0;
  return colors[h%colors.length];
}
function tick(){
  const d=new Date();
  document.getElementById('clock').textContent=d.toLocaleTimeString([],{hour:'2-digit',minute:'2-digit'});
  const hr=d.getHours();
  const g=hr<5?'Late-night grind?':hr<12?'Good morning.':hr<18?'Good afternoon.':'Good evening.';
  document.getElementById('greet').textContent=g+' Native Direct2D &bull; Zero-bloat CEF 150.';
  document.getElementById('greet').innerHTML=g+' Native Direct2D &middot; Zero-bloat CEF 150 &middot; Built-in 7TV.';
}
tick();setInterval(tick,15000);
document.getElementById('searchForm').onsubmit=(e)=>{
  e.preventDefault();
  const q=document.getElementById('q').value.trim();
  if(!q)return;
  if(/^https?:\/\//i.test(q)||/^zerg:\/\//i.test(q)||(!q.includes(' ')&&q.includes('.')))location.href=/^(https?|zerg):\/\//i.test(q)?q:'https://'+q;
  else location.href='https://www.google.com/search?q='+encodeURIComponent(q);
};
async function load(){
  const [st,tiles]=await Promise.all([fetch('/api/stats').then(r=>r.json()),fetch('/api/tiles').then(r=>r.json())]);
  document.getElementById('sAds').textContent=st.ads_blocked;
  document.getElementById('sRam').textContent=(st.ram_mb||'--')+' MB';
  const box=document.getElementById('tiles');
  box.innerHTML=tiles.map(t=>{
    const host=String(t.url||'').replace(/^https?:\/\/(www\.)?/,'').split('/')[0];
    const ch=(String(t.title||host||'?')[0]||'?').toUpperCase();
    return `<a class="tile" href="${esc(t.url)}"><button class="tile-del" onclick="delTile(event,${t.id})">x</button><div class="tile-ico" style="background:${pickColor(t.url+' '+t.title)}">${esc(ch)}</div><div><div style="font-weight:750;font-size:14.5px">${esc(t.title)}</div><div class="hint" style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(host)}</div></div></a>`;
  }).join('');
}
async function addTile(){
  const title=prompt('Tile title (e.g. Twitch):');if(!title)return;
  const url=prompt('URL (e.g. https://www.twitch.tv):');if(!url)return;
  await fetch('/api/tiles/add?title='+encodeURIComponent(title)+'&url='+encodeURIComponent(url));
  load();
}
async function delTile(e,id){e.preventDefault();e.stopPropagation();await fetch('/api/tiles/delete?id='+id);load();}
load();
</script></body></html>)HTML";
}

std::string RenderShieldsPage() {
  return BuildCommonHead("Shields") + BuildNav("shields") + R"HTML(
<div class="page-head">
  <div><h1>Shields &amp; Privacy</h1><div class="sub">Native C++ network adblocker, Twitch HLS adblock, YouTube SponsorBlock &amp; tracker stripping.</div></div>
  <span class="badge ok" id="sState">Shields UP</span>
</div>
<div class="stat-row">
  <div class="stat"><div class="hint">Blocked This Session</div><div class="stat-num" id="sAds">0</div></div>
  <div class="stat"><div class="hint">Protection Engine</div><div class="stat-num" style="font-size:20px;margin-top:8px;color:var(--text)">CEF Network + VAFT</div></div>
</div>
<div class="sec-title">Protection Layers</div>
<div class="card">
  <div class="row"><div><div class="label">Network Ad &amp; Tracker Blocker</div><div class="hint">Blocks 100+ ad, telemetry, and popup domains before they even hit the renderer</div></div><label class="sw"><input id="enable_adblock" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Twitch Stream Adblock</div><div class="hint">VAFT-style HLS Worker backup playlist interceptor (preserves 1080p60 &amp; React chat)</div></div><label class="sw"><input id="enable_twitch_adblock" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">YouTube SponsorBlock</div><div class="hint">Auto-skips sponsor, self-promo, intro &amp; outro segments</div></div><label class="sw"><input id="enable_sponsorblock" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Cookie Banner Dismisser</div><div class="hint">Automatically rejects or hides noisy GDPR cookie popups</div></div><label class="sw"><input id="enable_cookie_dismisser" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Strip Tracking URL Parameters</div><div class="hint">Removes utm_*, fbclid, gclid, si, igsh, and similar tracking tags</div></div><label class="sw"><input id="strip_tracking_params" type="checkbox"><span></span></label></div>
</div>
<div class="sec-title">Whitelisted Sites (Shields Off)</div>
<div class="card pad">
  <div class="toolbar"><input id="wlInput" type="text" placeholder="Add domain to whitelist (e.g. example.com)"><button class="btn" onclick="addWl()">Add Domain</button></div>
  <div id="wlList"></div>
</div>
<div class="savebar">
  <div class="hint">Changes apply immediately across open tabs.</div>
  <button class="btn" onclick="save()">Save Shields Settings</button>
</div>
<div class="toast" id="toast">Shields saved</div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function showToast(m){const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');setTimeout(()=>t.classList.remove('show'),1700);}
async function load(){
  const [s,st]=await Promise.all([fetch('/api/settings').then(r=>r.json()),fetch('/api/stats').then(r=>r.json())]);
  document.getElementById('sAds').textContent=st.ads_blocked;
  const stEl=document.getElementById('sState');
  stEl.textContent=s.enable_adblock?'Shields UP':'Paused';
  stEl.className='badge '+(s.enable_adblock?'ok':'warn');
  for(const k of ['enable_adblock','enable_twitch_adblock','enable_sponsorblock','enable_cookie_dismisser','strip_tracking_params']){
    document.getElementById(k).checked=!!s[k];
  }
  const box=document.getElementById('wlList');
  const wl=s.adblock_whitelist||[];
  box.innerHTML=wl.length?wl.map(h=>`<div class="item"><div class="item-title">${esc(h)}</div><button class="btn sec" onclick="toggleWl('${esc(h)}')">Remove</button></div>`).join(''):'<div class="hint">No whitelisted domains. Shields are active everywhere.</div>';
}
async function save(){
  const q=new URLSearchParams({
    enable_adblock:document.getElementById('enable_adblock').checked?'1':'0',
    enable_twitch_adblock:document.getElementById('enable_twitch_adblock').checked?'1':'0',
    enable_sponsorblock:document.getElementById('enable_sponsorblock').checked?'1':'0',
    enable_cookie_dismisser:document.getElementById('enable_cookie_dismisser').checked?'1':'0',
    strip_tracking_params:document.getElementById('strip_tracking_params').checked?'1':'0'
  });
  await fetch('/api/settings/save?'+q.toString());
  showToast('Shields saved');
  load();
}
async function addWl(){const h=document.getElementById('wlInput').value.trim();if(!h)return;await fetch('/api/shields/whitelist?host='+encodeURIComponent(h));document.getElementById('wlInput').value='';load();}
async function toggleWl(h){await fetch('/api/shields/whitelist?host='+encodeURIComponent(h));load();}
load();
</script></body></html>)HTML";
}

std::string RenderSettingsPage() {
  return BuildCommonHead("Settings") + BuildNav("settings") + R"HTML(
<div class="page-head">
  <div><h1>Settings</h1><div class="sub">Crafted for speed, low RAM, and your exact vibe. Theme syncs straight to native Direct2D.</div></div>
  <span class="badge">Live Sync</span>
</div>

<div class="sec-title">Theme Studio</div>
<div class="card pad">
  <input id="theme" type="hidden" value="juicer">
  <div class="themes" id="themeGrid">
    <div class="tcard" data-theme="juicer"><div class="tswatch" style="background:linear-gradient(135deg,#07060e 0%,#9d5cff 58%,#53fc18 100%)"></div><div class="tname">Juicer</div></div>
    <div class="tcard" data-theme="indigo"><div class="tswatch" style="background:linear-gradient(135deg,#060a16 0%,#818cf8 60%,#38bdf8 100%)"></div><div class="tname">Indigo</div></div>
    <div class="tcard" data-theme="crimson"><div class="tswatch" style="background:linear-gradient(135deg,#100509 0%,#f43f5e 60%,#fb923c 100%)"></div><div class="tname">Crimson</div></div>
    <div class="tcard" data-theme="emerald"><div class="tswatch" style="background:linear-gradient(135deg,#05100c 0%,#10b981 60%,#34d399 100%)"></div><div class="tname">Emerald</div></div>
    <div class="tcard" data-theme="amber"><div class="tswatch" style="background:linear-gradient(135deg,#110b04 0%,#f59e0b 60%,#fde047 100%)"></div><div class="tname">Amber</div></div>
    <div class="tcard" data-theme="oled"><div class="tswatch" style="background:linear-gradient(135deg,#000000 0%,#c084fc 60%,#f472b6 100%)"></div><div class="tname">Pure OLED</div></div>
  </div>
</div>

<div class="sec-title">General &amp; Chrome</div>
<div class="card">
  <div class="row"><div><div class="label">Homepage</div><div class="hint">Default page opened in new tabs</div></div><input id="homepage" type="text" style="width:270px"></div>
  <div class="row"><div><div class="label">Default Search Engine</div></div>
    <select id="search_engine"><option value="google">Google</option><option value="duckduckgo">DuckDuckGo</option><option value="brave">Brave Search</option><option value="startpage">Startpage</option></select>
  </div>
  <div class="row"><div><div class="label">Show Bookmarks Bar</div><div class="hint">Toggle anytime with <kbd>Ctrl+Shift+B</kbd></div></div><label class="sw"><input id="show_bookmarks_bar" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Restore Previous Session</div><div class="hint">Reopen your open tabs next time Zerg launches</div></div><label class="sw"><input id="session_restore" type="checkbox"><span></span></label></div>
</div>

<div class="sec-title">Streaming &amp; 7TV</div>
<div class="card">
  <div class="row"><div><div class="label">Built-in 7TV Emotes</div><div class="hint">Zero-extension 7TV emotes on Twitch &amp; Kick (including Multistream chat)</div></div><label class="sw"><input id="enable_seventv" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Twitch Channel Points Auto-Claim</div><div class="hint">Automatically clicks bonus chests while watching streams</div></div><label class="sw"><input id="enable_twitch_autoclaim" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">YouTube Auto-Max-Quality</div><div class="hint">Forces highest available playback quality on YouTube (off by default)</div></div><label class="sw"><input id="youtube_auto_max_quality" type="checkbox"><span></span></label></div>
</div>

<div class="sec-title">Engine &amp; Memory</div>
<div class="card">
  <div class="row"><div><div class="label">GPU Backend <span class="badge warn" style="margin-left:6px">Restart</span></div><div class="hint">Direct3D 11 delivers the smoothest frame pacing on Windows</div></div>
    <select id="gpu_backend"><option value="d3d11">Direct3D 11 (Recommended)</option><option value="d3d11on12">D3D11on12</option><option value="vulkan">Vulkan</option></select>
  </div>
  <div class="row"><div><div class="label">Hardware Video Decode <span class="badge warn" style="margin-left:6px">Restart</span></div><div class="hint">NVDEC / D3D11 hardware H.264 &amp; HEVC decode</div></div><label class="sw"><input id="hardware_video_decode" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Renderer Process Limit <span class="badge warn" style="margin-left:6px">Restart</span></div><div class="hint">Lower = less RAM (2 to 8)</div></div><input id="renderer_process_limit" type="number" min="2" max="8" style="width:92px"></div>
  <div class="row"><div><div class="label">V8 JS Heap Limit MB <span class="badge warn" style="margin-left:6px">Restart</span></div><div class="hint">Default 384 MB keeps Twitch &amp; YouTube lean</div></div><input id="js_heap_limit_mb" type="number" min="256" max="2048" step="64" style="width:110px"></div>
  <div class="row"><div><div class="label">Disable Background Throttling <span class="badge warn" style="margin-left:6px">Restart</span></div><div class="hint">Keeps background streams/timers at full speed (uses slightly more CPU)</div></div><label class="sw"><input id="disable_background_throttling" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Sleep Idle Tabs (minutes)</div><div class="hint">Cleanly sleeps inactive background tabs (0 = off)</div></div><input id="sleep_minutes" type="number" min="0" max="120" style="width:92px"></div>
</div>

<div class="sec-title">Sound Effects</div>
<div class="card">
  <div class="row"><div><div class="label">UI &amp; Keyboard Sound Effects</div><div class="hint">Optional typing SFX (OFF by default)</div></div><label class="sw"><input id="sfx_enabled" type="checkbox"><span></span></label></div>
  <div class="row"><div><div class="label">Sound Pack</div></div>
    <select id="sfx_pack"><option value="juicer">Juicer</option><option value="soft">Soft</option><option value="mechanical">Mechanical</option><option value="glass">Glass</option><option value="cyber">Cyber</option></select>
  </div>
  <div class="row"><div><div class="label">SFX Volume</div></div>
    <div style="display:flex;align-items:center;gap:12px">
      <input id="sfx_volume" type="range" min="0" max="100" oninput="document.getElementById('volLbl').textContent=this.value+'%'">
      <span class="badge" id="volLbl" style="min-width:46px;justify-content:center">35%</span>
      <button class="btn sec" type="button" onclick="testSfx()">Test Sound</button>
    </div>
  </div>
</div>

<div class="savebar">
  <div class="hint">Tip: Click any Theme swatch above to apply it instantly.</div>
  <button class="btn" onclick="save(false)">Save Settings</button>
</div>
<div class="toast" id="toast">Settings saved</div></div>
<script>
function showToast(m){const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');setTimeout(()=>t.classList.remove('show'),1600);}
function setThemeUI(th){
  document.getElementById('theme').value=th;
  document.querySelectorAll('.tcard').forEach(el=>el.classList.toggle('sel',el.dataset.theme===th));
}
document.querySelectorAll('.tcard').forEach(el=>{
  el.onclick=async()=>{
    setThemeUI(el.dataset.theme);
    await save(true);
  };
});
async function load(){
  const s=await fetch('/api/settings').then(r=>r.json());
  setThemeUI(s.theme||'juicer');
  for(const k of ['homepage','search_engine','gpu_backend','renderer_process_limit','js_heap_limit_mb','sleep_minutes','sfx_pack','sfx_volume']){
    document.getElementById(k).value=s[k];
  }
  document.getElementById('volLbl').textContent=s.sfx_volume+'%';
  for(const k of ['show_bookmarks_bar','session_restore','enable_seventv','enable_twitch_autoclaim','youtube_auto_max_quality','hardware_video_decode','disable_background_throttling','sfx_enabled']){
    document.getElementById(k).checked=!!s[k];
  }
}
function testSfx(){
  const Ctx=window.AudioContext||window.webkitAudioContext;
  if(!Ctx)return;
  const c=new Ctx();if(c.state==='suspended')c.resume().catch(()=>{});
  const vol=Math.max(5,parseInt(document.getElementById('sfx_volume').value||'35',10));
  const pk=document.getElementById('sfx_pack').value||'juicer';
  const now=c.currentTime,v=(vol/100)*0.24;
  const osc=c.createOscillator(),g=c.createGain();
  osc.type=pk==='cyber'?'sawtooth':(pk==='mechanical'?'triangle':'sine');
  const f0=pk==='glass'?1080:pk==='cyber'?540:240;
  const f1=pk==='glass'?520:pk==='cyber'?180:88;
  osc.frequency.setValueAtTime(f0,now);
  osc.frequency.exponentialRampToValueAtTime(f1,now+0.045);
  g.gain.setValueAtTime(v,now);
  g.gain.exponentialRampToValueAtTime(0.0001,now+0.065);
  osc.connect(g);g.connect(c.destination);osc.start(now);osc.stop(now+0.07);
}
async function save(reloadAfter){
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
    disable_background_throttling:document.getElementById('disable_background_throttling').checked?'1':'0',
    renderer_process_limit:document.getElementById('renderer_process_limit').value,
    js_heap_limit_mb:document.getElementById('js_heap_limit_mb').value,
    sleep_minutes:document.getElementById('sleep_minutes').value,
    sfx_enabled:document.getElementById('sfx_enabled').checked?'1':'0',
    sfx_pack:document.getElementById('sfx_pack').value,
    sfx_volume:document.getElementById('sfx_volume').value
  });
  await fetch('/api/settings/save?'+q.toString());
  showToast('Saved');
  if(reloadAfter)setTimeout(()=>location.reload(),220);
}
// Auto-save instantly on any toggle, dropdown, slider, or field change
document.querySelectorAll('input[type=checkbox],select,input[type=range],input[type=number],input[type=text]').forEach(el=>{
  el.addEventListener('change',()=>save(false));
});
load();
</script></body></html>)HTML";
}

std::string RenderHistoryPage() {
  return BuildCommonHead("History") + BuildNav("history") + R"HTML(
<div class="page-head">
  <div><h1>History</h1><div class="sub">Every page you've visited in Zerg, stored locally on your machine.</div></div>
  <button class="btn danger" onclick="clearAll()">Clear All</button>
</div>
<div class="toolbar">
  <input id="q" type="text" placeholder="Search titles or URLs..." oninput="load()">
</div>
<div class="card" id="list"><div class="empty">Loading history...</div></div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function load(){
  const q=document.getElementById('q').value;
  const rows=await fetch('/api/history?q='+encodeURIComponent(q)).then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="empty"><b>Nothing here yet</b>Visited sites will show up right here.</div>';return;}
  el.innerHTML=rows.map(r=>`<div class="item"><div class="item-main"><a href="${esc(r.url)}"><div class="item-title">${esc(r.title||r.url)}</div><div class="item-url">${esc(r.url)}</div></a></div><button class="btn sec" onclick="del(${r.id})">Remove</button></div>`).join('');
}
async function del(id){await fetch('/api/history/delete?id='+id);load();}
async function clearAll(){if(!confirm('Clear all browsing history?'))return;await fetch('/api/history/clear');load();}
load();
</script></body></html>)HTML";
}

std::string RenderDownloadsPage() {
  return BuildCommonHead("Downloads") + BuildNav("downloads") + R"HTML(
<div class="page-head">
  <div><h1>Downloads</h1><div class="sub">Active and completed file downloads.</div></div>
</div>
<div class="card" id="list"><div class="empty">Loading downloads...</div></div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const fmt=b=>b>1048576?(b/1048576).toFixed(1)+' MB':b>1024?(b/1024).toFixed(0)+' KB':b+' B';
async function load(){
  const rows=await fetch('/api/downloads').then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="empty"><b>No downloads yet</b>Files you download will appear here with live progress.</div>';return;}
  el.innerHTML=rows.map(d=>{
    const done=d.state==='complete';
    const canc=d.state==='canceled';
    const pct=d.percent>=0?d.percent:(d.total_bytes>0?Math.round(d.received_bytes*100/d.total_bytes):0);
    const badge=done?'<span class="badge ok">Complete</span>':canc?'<span class="badge err">Canceled</span>':`<span class="badge">${pct}%</span>`;
    const acts=done?`<button class="btn sec" onclick="act('open',${d.id})">Open</button><button class="btn sec" onclick="act('folder',${d.id})">Show in Folder</button>`:(!canc?`<button class="btn danger" onclick="act('cancel',${d.id})">Cancel</button>`:'');
    const spd=(!done&&!canc&&d.speed_bps>0)?` &middot; ${fmt(d.speed_bps)}/s`:'';
    return `<div class="item"><div class="item-main"><div class="item-title">${esc(d.filename||'Download')} ${badge}</div><div class="item-url">${fmt(d.received_bytes||0)} / ${d.total_bytes>0?fmt(d.total_bytes):'?'}${spd}</div>${!done&&!canc?`<div class="prog"><div style="width:${pct}%"></div></div>`:''}</div><div style="display:flex;gap:8px">${acts}</div></div>`;
  }).join('');
}
async function act(a,id){await fetch('/api/downloads/'+a+'?id='+id);load();}
load();setInterval(load,1200);
</script></body></html>)HTML";
}

std::string RenderBookmarksPage() {
  return BuildCommonHead("Bookmarks") + BuildNav("bookmarks") + R"HTML(
<div class="page-head">
  <div><h1>Bookmarks</h1><div class="sub">Saved sites synced straight to your bookmarks bar (<kbd>Ctrl+Shift+B</kbd>).</div></div>
</div>
<div class="card pad">
  <div class="toolbar" style="margin-bottom:0">
    <input id="bt" type="text" placeholder="Title (e.g. Twitch)">
    <input id="bu" type="text" placeholder="https://www.twitch.tv">
    <button class="btn" onclick="addBm()">+ Add Bookmark</button>
  </div>
</div>
<div class="card" id="list"><div class="empty">Loading bookmarks...</div></div></div>
<script>
const esc=s=>String(s||'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function load(){
  const rows=await fetch('/api/bookmarks').then(r=>r.json());
  const el=document.getElementById('list');
  if(!rows.length){el.innerHTML='<div class="empty"><b>No bookmarks yet</b>Add one above or press <kbd>Ctrl+D</kbd> on any page.</div>';return;}
  el.innerHTML=rows.map(b=>`<div class="item"><div class="item-main"><a href="${esc(b.url)}"><div class="item-title">${esc(b.title)}</div><div class="item-url">${esc(b.url)}</div></a></div><button class="btn sec" onclick="del(${b.id})">Delete</button></div>`).join('');
}
async function addBm(){
  const t=document.getElementById('bt').value.trim(),u=document.getElementById('bu').value.trim();
  if(!u)return;
  await fetch('/api/bookmarks/add?title='+encodeURIComponent(t||u)+'&url='+encodeURIComponent(u));
  document.getElementById('bt').value='';document.getElementById('bu').value='';load();
}
async function del(id){await fetch('/api/bookmarks/delete?id='+id);load();}
load();
</script></body></html>)HTML";
}

std::string RenderUpdatesPage() {
  return BuildCommonHead("Updates") + BuildNav("updates") + R"HTML(
<div class="page-head">
  <div><h1>Auto-Update</h1><div class="sub">Checks GitHub Releases for <b>Vblam/Zerg</b> and swaps Zerg.exe silently in-place.</div></div>
  <span class="badge" id="statusBadge">Idle</span>
</div>
<div class="card">
  <div class="row"><div><div class="label">Installed Version</div><div class="hint">Running native C++20 + CEF 150 Alloy</div></div><span class="badge">v<span id="cur"></span></span></div>
  <div class="row"><div><div class="label">Latest GitHub Release</div><div class="hint" id="msg">Click Check for Updates to query GitHub.</div></div><span class="badge ok" id="lat">-</span></div>
  <div id="notesWrap" style="display:none;padding:12px 0;border-bottom:1px solid var(--border-soft)">
    <div class="label" style="margin-bottom:6px">Release Notes</div>
    <pre id="notes" style="white-space:pre-wrap;font:12.5px/1.5 'Segoe UI',sans-serif;color:var(--muted)"></pre>
  </div>
  <div id="progWrap" style="display:none;padding:14px 0">
    <div class="hint" id="progTxt">Downloading...</div>
    <div class="prog"><div id="progBar"></div></div>
  </div>
  <div style="display:flex;gap:10px;padding:16px 0 10px">
    <button class="btn sec" onclick="checkNow()">Check for Updates</button>
    <button class="btn" id="installBtn" style="display:none" onclick="installNow()">Download &amp; Restart</button>
  </div>
</div></div>
<script>
const fmtMB=b=>(b/1048576).toFixed(2)+' MB';
async function poll(){
  const s=await fetch('/api/update/status').then(r=>r.json());
  document.getElementById('cur').textContent=s.current_version;
  document.getElementById('lat').textContent=s.latest_version?('v'+s.latest_version.replace(/^v/,'')):'-';
  const badge=document.getElementById('statusBadge');
  badge.textContent=s.status.replace(/_/g,' ');
  badge.className='badge '+(s.status==='up_to_date'||s.status==='available'?'ok':s.status==='error'?'err':'');
  const msgMap={
    idle:'Click Check for Updates to query GitHub.',
    checking:'Checking Vblam/Zerg releases...',
    up_to_date:'You are on the latest version.',
    available:'New release is ready to install.',
    downloading:'Downloading update...',
    applying:'Swapping Zerg.exe and relaunching...',
    error:s.error||'Update check failed.'
  };
  document.getElementById('msg').textContent=msgMap[s.status]||s.status;
  const nw=document.getElementById('notesWrap');
  if(s.release_notes){nw.style.display='block';document.getElementById('notes').textContent=s.release_notes;}
  else{nw.style.display='none';}
  document.getElementById('installBtn').style.display=(s.status==='available')?'inline-flex':'none';
  const pw=document.getElementById('progWrap');
  if(s.status==='downloading'||s.status==='applying'){
    pw.style.display='block';
    const pct=Math.max(0,Math.min(100,s.percent||0));
    document.getElementById('progBar').style.width=pct+'%';
    document.getElementById('progTxt').textContent=s.status==='applying'
      ?'Swapping Zerg.exe and relaunching...'
      :`${pct}% (${fmtMB(s.downloaded_bytes||0)} / ${s.total_bytes>0?fmtMB(s.total_bytes):'?'} at ${(s.speed_mbps||0).toFixed(2)} MB/s)`;
  }else{pw.style.display='none';}
}
async function checkNow(){await fetch('/api/update/check');poll();}
async function installNow(){await fetch('/api/update/install');poll();}
poll();setInterval(poll,700);
</script></body></html>)HTML";
}

class MemoryResourceHandler final : public CefResourceHandler {
 public:
  MemoryResourceHandler(std::string body, std::string mime, std::string charset = "utf-8")
      : body_(std::move(body)), mime_(std::move(mime)), charset_(std::move(charset)) {}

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
    if (!charset_.empty()) response->SetCharset(charset_);
    response->SetStatus(200);
    response->SetHeaderByName("Cache-Control", "no-store", true);
    response->SetHeaderByName("Access-Control-Allow-Origin", "*", true);
    response->SetHeaderByName("Access-Control-Allow-Methods", "GET, POST, OPTIONS", true);
    response->SetHeaderByName("Access-Control-Allow-Headers", "*", true);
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
  std::string charset_;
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

    // Support both zerg://api/... and same-origin zerg://<page>/api/...
    if (const auto api_pos = rest.find("/api/"); api_pos != std::string::npos) {
      rest = rest.substr(api_pos + 1);
    }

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
      applyBool("disable_background_throttling", s.disable_background_throttling);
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
      HistoryStore::Instance().Delete(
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
      AutoUpdater::Instance().StartDownloadAndApplyAsync();
      return new MemoryResourceHandler("{\"ok\":true}", "application/json");
    }

    if (rest == "multi" || rest == "multistream") {
      const std::string target = util::WideToUtf8(MultistreamServer::Instance().BuildUrl(GetQueryParam(query, "c")));
      return new MemoryResourceHandler(
          "<!doctype html><html><head><meta http-equiv='refresh' content='0;url=" + target + "'></head><body style='background:#07060e'></body></html>",
          "text/html");
    }
    if (rest == "shields") return new MemoryResourceHandler(RenderShieldsPage(), "text/html");
    if (rest == "history") return new MemoryResourceHandler(RenderHistoryPage(), "text/html");
    if (rest == "downloads") return new MemoryResourceHandler(RenderDownloadsPage(), "text/html");
    if (rest == "bookmarks") return new MemoryResourceHandler(RenderBookmarksPage(), "text/html");
    if (rest == "updates") return new MemoryResourceHandler(RenderUpdatesPage(), "text/html");
    if (rest == "settings") return new MemoryResourceHandler(RenderSettingsPage(), "text/html");
    return new MemoryResourceHandler(RenderNewTabPage(), "text/html");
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
