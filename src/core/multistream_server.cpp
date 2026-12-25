#include "core/multistream_server.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <sstream>
#include <thread>
#include <vector>

#include "core/paths.h"
#include "core/settings.h"

namespace zerg {

namespace {

std::string SanitizeChannel(const std::string& raw) {
  std::string s = util::ToLowerAscii(raw);
  auto strip_prefix = [&](const std::string& p) {
    if (s.rfind(p, 0) == 0) s = s.substr(p.size());
  };
  strip_prefix("https://");
  strip_prefix("http://");
  strip_prefix("www.");
  strip_prefix("twitch.tv/");
  auto cut = s.find_first_of("/?#&");
  if (cut != std::string::npos) s = s.substr(0, cut);
  std::string out;
  for (char c : s) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') {
      out.push_back(c);
      if (out.size() >= 32) break;
    }
  }
  return out;
}

std::string ChannelsJsonFromQuery(const std::string& csv) {
  std::vector<std::string> chs;
  std::stringstream ss(csv);
  std::string item;
  while (std::getline(ss, item, ',')) {
    std::string c = SanitizeChannel(item);
    if (!c.empty() && chs.size() < 4) {
      bool dup = false;
      for (const auto& x : chs) if (x == c) dup = true;
      if (!dup) chs.push_back(c);
    }
  }
  std::string out = "[";
  for (size_t i = 0; i < chs.size(); ++i) {
    if (i > 0) out += ',';
    out += "\"" + chs[i] + "\"";
  }
  out += "]";
  return out;
}

}  // namespace

MultistreamServer& MultistreamServer::Instance() {
  static MultistreamServer inst;
  return inst;
}

void MultistreamServer::Start() {
  bool expected = false;
  if (!running_.compare_exchange_strong(expected, true)) return;

  WSADATA wsa{};
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    running_.store(false);
    return;
  }

  SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listen_sock == INVALID_SOCKET) {
    running_.store(false);
    return;
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;  // ephemeral port

  if (bind(listen_sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
      listen(listen_sock, 8) == SOCKET_ERROR) {
    closesocket(listen_sock);
    running_.store(false);
    return;
  }

  sockaddr_in bound{};
  int blen = sizeof(bound);
  if (getsockname(listen_sock, reinterpret_cast<sockaddr*>(&bound), &blen) == 0) {
    port_.store(ntohs(bound.sin_port), std::memory_order_relaxed);
  }

  std::thread([this, listen_sock]() {
    while (running_.load(std::memory_order_relaxed)) {
      fd_set fds;
      FD_ZERO(&fds);
      FD_SET(listen_sock, &fds);
      timeval tv{0, 250000};
      if (select(0, &fds, nullptr, nullptr, &tv) <= 0) continue;

      SOCKET client = accept(listen_sock, nullptr, nullptr);
      if (client == INVALID_SOCKET) continue;

      char req[4096]{};
      const int n = recv(client, req, sizeof(req) - 1, 0);
      if (n > 0) {
        std::string r(req, static_cast<size_t>(n));
        std::string csv;
        auto qpos = r.find("GET /multi?");
        if (qpos != std::string::npos) {
          auto sp = r.find(' ', qpos + 4);
          std::string path = r.substr(qpos + 4, sp - (qpos + 4));
          auto cpos = path.find("c=");
          if (cpos != std::string::npos) {
            auto amp = path.find('&', cpos);
            csv = util::UrlDecode(
                amp == std::string::npos ? path.substr(cpos + 2)
                                         : path.substr(cpos + 2, amp - (cpos + 2)));
          }
        }
        const std::string body =
            RenderHtml(csv, SettingsStore::Instance().Get().theme);
        std::ostringstream resp;
        resp << "HTTP/1.1 200 OK\r\n"
             << "Content-Type: text/html; charset=utf-8\r\n"
             << "Content-Length: " << body.size() << "\r\n"
             << "Connection: close\r\n\r\n"
             << body;
        const std::string wire = resp.str();
        send(client, wire.data(), static_cast<int>(wire.size()), 0);
      }
      closesocket(client);
    }
    closesocket(listen_sock);
  }).detach();
}

void MultistreamServer::Stop() {
  running_.store(false, std::memory_order_relaxed);
}

std::wstring MultistreamServer::BuildUrl(const std::string& channels_csv) const {
  const uint16_t p = port_.load(std::memory_order_relaxed);
  if (p == 0) return L"zerg://newtab";
  std::string url = "http://127.0.0.1:" + std::to_string(p) + "/multi";
  if (!channels_csv.empty()) {
    url += "?c=" + util::UrlEncode(channels_csv);
  }
  return util::Utf8ToWide(url);
}

std::string MultistreamServer::RenderHtml(const std::string& channels_csv,
                                          const std::string& theme) {
  std::string bg = "#07060d", bar = "#100d1d", accent = "#9146ff", accent2 = "#53fc18", text = "#f5f3ff";
  if (theme == "indigo") { bg = "#070b18"; bar = "#0b1124"; accent = "#6366f1"; accent2 = "#38bdf8"; }
  else if (theme == "crimson") { bg = "#12060a"; bar = "#18090f"; accent = "#ef4444"; accent2 = "#fb7185"; }
  else if (theme == "emerald") { bg = "#06120e"; bar = "#091913"; accent = "#10b981"; accent2 = "#34d399"; }
  else if (theme == "amber") { bg = "#120c05"; bar = "#191107"; accent = "#f59e0b"; accent2 = "#fbbf24"; }
  else if (theme == "oled") { bg = "#000000"; bar = "#070709"; accent = "#a855f7"; accent2 = "#e879f9"; }

  const std::string init_json = ChannelsJsonFromQuery(channels_csv);
  std::ostringstream oss;
  oss << "<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'><title>Zerg Multistream</title><style>"
      << ":root{--bg:" << bg << ";--bar:" << bar << ";--accent:" << accent << ";--accent2:" << accent2 << ";--text:" << text << ";--muted:#9ca3af;--border:rgba(255,255,255,0.10);}"
      << R"HTML(*{box-sizing:border-box;margin:0;padding:0}
html,body{width:100%;height:100%;overflow:hidden;background:var(--bg);color:var(--text);font-family:"Segoe UI",system-ui,sans-serif}
.app{display:flex;flex-direction:column;width:100%;height:100%}
.topbar{height:44px;flex-shrink:0;display:flex;align-items:center;gap:8px;padding:0 12px;background:var(--bar);border-bottom:1px solid var(--border)}
.brand{display:flex;align-items:center;gap:7px;font-weight:800;font-size:13.5px;margin-right:4px}
.dot{width:9px;height:9px;border-radius:50%;background:var(--accent2);box-shadow:0 0 9px var(--accent2)}
.add-form{display:flex;align-items:center;gap:6px}
.add-input{height:29px;width:190px;padding:0 10px;border-radius:8px;border:1px solid var(--border);background:rgba(0,0,0,0.35);color:var(--text);font-size:12.5px;outline:none}
.add-input:focus{border-color:var(--accent)}
.btn{height:29px;padding:0 10px;border-radius:8px;border:1px solid var(--border);background:rgba(255,255,255,0.06);color:var(--text);font-size:12px;font-weight:600;cursor:pointer;white-space:nowrap}
.btn:hover{background:rgba(255,255,255,0.13)}
.btn.primary{background:var(--accent);border-color:var(--accent);color:#fff}
.btn.active{border-color:var(--accent2);color:var(--accent2)}
.spacer{flex:1}
.main{flex:1;min-height:0;display:flex;overflow:hidden}
.video-area{flex:1;min-width:0;min-height:0;display:grid;gap:4px;padding:4px;background:#000}
.video-area.n1{grid-template-columns:1fr;grid-template-rows:1fr}
.video-area.n2{grid-template-columns:1fr 1fr;grid-template-rows:1fr}
.video-area.n3,.video-area.n4{grid-template-columns:1fr 1fr;grid-template-rows:1fr 1fr}
.video-area.focus{display:flex;flex-direction:column}
.video-area.focus .tile.is-focus{flex:3;min-height:0}
.video-area.focus .mini-row{flex:1;min-height:140px;display:flex;gap:4px}
.video-area.focus .mini-row .tile{flex:1;min-width:0}
.tile{position:relative;background:#09090b;border:1px solid rgba(255,255,255,0.08);border-radius:6px;overflow:hidden;min-width:0;min-height:0}
.tile iframe{width:100%;height:100%;border:0;display:block}
.tile-hud{position:absolute;top:8px;left:8px;display:flex;align-items:center;gap:6px;opacity:0.3;transition:opacity .15s}
.tile:hover .tile-hud{opacity:1}
.tile-name{padding:3px 8px;border-radius:999px;background:rgba(10,10,16,0.82);color:#fff;border:1px solid rgba(255,255,255,0.16);font-size:11.5px;font-weight:700}
.tile-btn{padding:3px 7px;border-radius:7px;background:rgba(10,10,16,0.82);color:#e5e7eb;border:1px solid rgba(255,255,255,0.16);font-size:11px;font-weight:600;cursor:pointer}
.tile-btn:hover{background:var(--accent);color:#fff;border-color:var(--accent)}
.tile-btn.del:hover{background:#ef4444;border-color:#ef4444}
.chat-col{width:340px;flex-shrink:0;display:flex;flex-direction:column;background:var(--bar);border-left:1px solid var(--border)}
.chat-col.hidden{display:none}
.resizer{width:5px;flex-shrink:0;cursor:col-resize;background:transparent}
.resizer:hover,.resizer.dragging{background:var(--accent)}
.resizer.hidden{display:none}
body.resizing iframe{pointer-events:none!important}
.recent-chips{display:flex;align-items:center;gap:4px;overflow-x:auto;max-width:34vw}
.rchip{height:24px;padding:0 8px;border-radius:999px;border:1px solid var(--border);background:rgba(255,255,255,0.04);color:var(--muted);font-size:11px;font-weight:600;cursor:pointer;white-space:nowrap}
.rchip:hover{color:var(--text);border-color:var(--accent2)}
.chat-tabs{height:36px;flex-shrink:0;display:flex;align-items:center;gap:4px;padding:4px 6px;overflow-x:auto;border-bottom:1px solid var(--border)}
.chat-tab{height:26px;padding:0 10px;border-radius:7px;border:1px solid transparent;background:transparent;color:var(--muted);font-size:12px;font-weight:600;cursor:pointer;white-space:nowrap}
.chat-tab.active{background:rgba(255,255,255,0.10);color:var(--text);border-color:var(--accent);box-shadow:inset 0 -2px 0 var(--accent2)}
.chat-frames{position:relative;flex:1;min-height:0}
.chat-frame{position:absolute;inset:0;width:100%;height:100%;border:0;display:none}
.chat-frame.active{display:block}
.empty{grid-column:1/-1;grid-row:1/-1;display:flex;align-items:center;justify-content:center;color:var(--muted);font-size:14px}
</style></head><body><div class="app">
<header class="topbar">
  <div class="brand"><span class="dot"></span>Zerg Multi</div>
  <form class="add-form" id="addForm">
    <input class="add-input" id="addInput" type="text" placeholder="Add Twitch channel (e.g. xqc)" autocomplete="off" spellcheck="false">
    <button class="btn primary" type="submit">+ Add</button>
  </form>
  <div class="recent-chips" id="recentChips"></div>
  <div class="spacer"></div>
  <button class="btn active" id="layoutGridBtn">Grid</button>
  <button class="btn" id="layoutFocusBtn">Focus</button>
  <button class="btn active" id="chatToggleBtn">Chat</button>
</header>
<main class="main">
  <section class="video-area n1" id="videoArea"></section>
  <div class="resizer" id="chatResizer"></div>
  <aside class="chat-col" id="chatCol">
    <div class="chat-tabs" id="chatTabs"></div>
    <div class="chat-frames" id="chatFrames"></div>
  </aside>
</main></div><script>
let channels = )HTML" << init_json << R"HTML(;
let activeChat = channels[0] || '', focusChannel = channels[0] || '', layout = 'grid', chatOpen = true;
const videoEls = new Map(), chatEls = new Map();
function sanitize(raw){return (raw||'').trim().toLowerCase().replace(/^https?:\/\//,'').replace(/^www\./,'').replace(/^twitch\.tv\//,'').split(/[/?#&]/)[0].replace(/[^a-z0-9_]/g,'').slice(0,32);}
function syncUrl(){const c=channels.join(',');history.replaceState(null,'','/multi'+(c?'?c='+encodeURIComponent(c):''));}
function ensureVideoTile(ch,idx){
  if(videoEls.has(ch))return videoEls.get(ch);
  const tile=document.createElement('div');tile.className='tile';
  const ifr=document.createElement('iframe');
  ifr.src='https://player.twitch.tv/?channel='+encodeURIComponent(ch)+'&parent=127.0.0.1&autoplay=true&muted='+(idx===0?'false':'true');
  ifr.allow='autoplay; fullscreen; picture-in-picture';ifr.allowFullscreen=true;
  const hud=document.createElement('div');hud.className='tile-hud';
  const nm=document.createElement('span');nm.className='tile-name';nm.textContent=ch;
  const cb=document.createElement('button');cb.className='tile-btn';cb.textContent='Chat';cb.onclick=()=>{activeChat=ch;if(!chatOpen)toggleChat();renderChatTabs();};
  const fb=document.createElement('button');fb.className='tile-btn';fb.textContent='Focus';fb.onclick=()=>{focusChannel=ch;activeChat=ch;layout='focus';render();};
  const db=document.createElement('button');db.className='tile-btn del';db.textContent='X';db.onclick=()=>removeChannel(ch);
  hud.append(nm,cb,fb,db);tile.append(ifr,hud);videoEls.set(ch,tile);return tile;
}
function ensureChatFrame(ch){
  if(chatEls.has(ch))return chatEls.get(ch);
  const ifr=document.createElement('iframe');ifr.className='chat-frame';
  ifr.src='https://www.twitch.tv/embed/'+encodeURIComponent(ch)+'/chat?parent=127.0.0.1&darkpopout';
  chatEls.set(ch,ifr);document.getElementById('chatFrames').appendChild(ifr);return ifr;
}
function renderChatTabs(){
  if(!channels.includes(activeChat))activeChat=channels[0]||'';
  const tabs=document.getElementById('chatTabs');tabs.textContent='';
  for(const ch of channels){ensureChatFrame(ch);const b=document.createElement('button');b.className='chat-tab'+(ch===activeChat?' active':'');b.textContent=ch;b.onclick=()=>{activeChat=ch;renderChatTabs();};tabs.appendChild(b);}
  for(const [ch,ifr] of chatEls.entries())ifr.className='chat-frame'+(ch===activeChat?' active':'');
}
function render(){
  const area=document.getElementById('videoArea');
  document.getElementById('layoutGridBtn').className='btn'+(layout==='grid'?' active':'');
  document.getElementById('layoutFocusBtn').className='btn'+(layout==='focus'?' active':'');
  for(const [ch,el] of Array.from(videoEls.entries()))if(!channels.includes(ch)){el.remove();videoEls.delete(ch);}
  for(const [ch,el] of Array.from(chatEls.entries()))if(!channels.includes(ch)){el.remove();chatEls.delete(ch);}
  area.textContent='';
  if(!channels.length){area.className='video-area n1';const e=document.createElement('div');e.className='empty';e.textContent='Add a Twitch channel above (up to 4 streams with tabbed 7TV chat).';area.appendChild(e);renderChatTabs();syncUrl();return;}
  if(!channels.includes(focusChannel))focusChannel=channels[0];
  if(layout==='focus'&&channels.length>1){
    area.className='video-area focus';
    const mt=ensureVideoTile(focusChannel,0);mt.className='tile is-focus';area.appendChild(mt);
    const row=document.createElement('div');row.className='mini-row';
    channels.filter(c=>c!==focusChannel).forEach((ch,i)=>{const t=ensureVideoTile(ch,i+1);t.className='tile';row.appendChild(t);});
    area.appendChild(row);
  }else{
    area.className='video-area n'+Math.min(4,channels.length);
    channels.forEach((ch,i)=>{const t=ensureVideoTile(ch,i);t.className='tile';area.appendChild(t);});
  }
  renderChatTabs();syncUrl();
}
function addChannel(raw){const ch=sanitize(raw);if(!ch)return;if(channels.includes(ch)){activeChat=ch;renderChatTabs();return;}if(channels.length>=4){alert('Up to 4 streams at once.');return;}channels.push(ch);activeChat=ch;remember([ch]);render();renderRecent();}
function removeChannel(ch){channels=channels.filter(c=>c!==ch);render();renderRecent();}
function toggleChat(){chatOpen=!chatOpen;document.getElementById('chatCol').className='chat-col'+(chatOpen?'':' hidden');document.getElementById('chatResizer').className='resizer'+(chatOpen?'':' hidden');document.getElementById('chatToggleBtn').className='btn'+(chatOpen?' active':'');}
document.getElementById('addForm').onsubmit=(e)=>{e.preventDefault();const i=document.getElementById('addInput');addChannel(i.value);i.value='';};
document.getElementById('layoutGridBtn').onclick=()=>{layout='grid';render();};
document.getElementById('layoutFocusBtn').onclick=()=>{layout='focus';render();};
document.getElementById('chatToggleBtn').onclick=toggleChat;
const RKEY='zerg_multi_recent';
function loadRecent(){try{return JSON.parse(localStorage.getItem(RKEY)||'[]');}catch(_){return [];}}
function remember(list){let r=loadRecent();for(const ch of list)r=[ch,...r.filter(x=>x!==ch)];try{localStorage.setItem(RKEY,JSON.stringify(r.slice(0,12)));}catch(_){}}
function renderRecent(){const box=document.getElementById('recentChips');box.textContent='';for(const ch of loadRecent().filter(c=>!channels.includes(c)).slice(0,8)){const b=document.createElement('button');b.className='rchip';b.textContent='+ '+ch;b.onclick=()=>addChannel(ch);box.appendChild(b);}}
const chatCol=document.getElementById('chatCol'),rz=document.getElementById('chatResizer');
rz.addEventListener('pointerdown',(e)=>{e.preventDefault();rz.classList.add('dragging');document.body.classList.add('resizing');rz.setPointerCapture(e.pointerId);const mv=(ev)=>{chatCol.style.width=Math.max(260,Math.min(620,window.innerWidth-ev.clientX))+'px';};const up=()=>{rz.classList.remove('dragging');document.body.classList.remove('resizing');rz.removeEventListener('pointermove',mv);rz.removeEventListener('pointerup',up);};rz.addEventListener('pointermove',mv);rz.addEventListener('pointerup',up);});
remember(channels);render();renderRecent();
</script></body></html>)HTML";
  return oss.str();
}

}  // namespace zerg
