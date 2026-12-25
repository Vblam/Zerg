#include "core/content_scripts.h"

#include <algorithm>
#include <sstream>

namespace zerg::scripts {

const char* GetSevenTvScript() {
  return R"JS((() => {
  const host = (location.hostname || '').toLowerCase();
  if (!host.includes('twitch.tv') && !host.includes('kick.com')) return;
  if (window.__zerg7tvLoaded) return;
  window.__zerg7tvLoaded = true;

  const emoteMap = new Map();
  let lastChannel = '';
  let globalCount = 0;
  let channelCount = 0;

  const CHAT_SELECTORS = host.includes('kick.com')
    ? '[data-chat-entry], .chat-entry-content, .break-words'
    : '[data-a-target="chat-line-message-body"], [data-a-target="chat-message-text"], .text-fragment';

  function injectStyles() {
    const parent = document.head || document.documentElement;
    if (!parent || document.getElementById('zerg-7tv-style')) return;
    const style = document.createElement('style');
    style.id = 'zerg-7tv-style';
    style.textContent = '.zerg-7tv-emote{display:inline-block!important;height:1.9em!important;width:auto!important;vertical-align:middle!important;margin:-3px 2px!important;object-fit:contain!important;}#zerg-7tv-badge{position:fixed;bottom:14px;right:16px;z-index:2147483647;background:rgba(15,18,26,0.92);color:#c4b5fd;border:1px solid rgba(145,70,255,0.5);border-radius:999px;padding:5px 12px;font:600 11.5px/1.4 "Segoe UI",system-ui,sans-serif;box-shadow:0 4px 16px rgba(0,0,0,0.4);pointer-events:none;opacity:0;transition:opacity 220ms ease;}';
    parent.appendChild(style);
  }

  function showStatus(text) {
    const target = document.body || document.documentElement;
    if (!target) return;
    let badge = document.getElementById('zerg-7tv-badge');
    if (!badge) {
      badge = document.createElement('div');
      badge.id = 'zerg-7tv-badge';
      target.appendChild(badge);
    }
    badge.textContent = text;
    badge.style.opacity = '1';
    clearTimeout(badge.__t);
    badge.__t = setTimeout(() => { badge.style.opacity = '0'; }, 3200);
  }

  function registerEmotes(list) {
    if (!Array.isArray(list)) return 0;
    let added = 0;
    for (const e of list) {
      const name = e && e.name;
      const hostObj = e && e.data && e.data.host;
      if (!name || !hostObj || !hostObj.url) continue;
      const files = Array.isArray(hostObj.files) ? hostObj.files : [];
      const pick =
        files.find(f => f.name === '2x.webp') ||
        files.find(f => f.name === '1x.webp') ||
        files.find(f => f.name && f.name.endsWith('.webp')) ||
        files.find(f => f.name && f.name.endsWith('.avif')) ||
        files[0];
      if (!pick) continue;
      const base = hostObj.url.startsWith('//') ? ('https:' + hostObj.url) : hostObj.url;
      emoteMap.set(name, base + '/' + pick.name);
      added++;
    }
    return added;
  }

  function replaceTextNode(node) {
    const text = node.nodeValue;
    if (!text || !text.trim()) return;
    const parts = text.split(/(\s+)/);
    let hasEmote = false;
    for (const p of parts) {
      if (emoteMap.has(p)) { hasEmote = true; break; }
    }
    if (!hasEmote) return;
    const frag = document.createDocumentFragment();
    for (const p of parts) {
      const url = emoteMap.get(p);
      if (url) {
        const img = document.createElement('img');
        img.src = url;
        img.alt = p;
        img.title = '7TV: ' + p;
        img.loading = 'lazy';
        img.decoding = 'async';
        img.className = 'zerg-7tv-emote';
        frag.appendChild(img);
      } else {
        frag.appendChild(document.createTextNode(p));
      }
    }
    if (node.parentNode) node.parentNode.replaceChild(frag, node);
  }

  function processElement(el) {
    if (!el || el.nodeType !== 1) return;
    if (el.dataset && el.dataset.zerg7tv === '1') return;
    if (el.dataset) el.dataset.zerg7tv = '1';
    const walker = document.createTreeWalker(el, NodeFilter.SHOW_TEXT, {
      acceptNode(n) {
        const tag = n.parentElement && n.parentElement.tagName;
        if (tag === 'IMG' || tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SCRIPT' || tag === 'STYLE' || tag === 'BUTTON') {
          return NodeFilter.FILTER_REJECT;
        }
        return NodeFilter.FILTER_ACCEPT;
      }
    });
    let cur = walker.nextNode();
    while (cur) {
      const next = walker.nextNode();
      replaceTextNode(cur);
      cur = next;
    }
  }

  function sweepExistingChat() {
    if (emoteMap.size === 0) return;
    document.querySelectorAll(CHAT_SELECTORS).forEach(processElement);
  }

  async function loadGlobalEmotes() {
    try {
      const res = await fetch('https://7tv.io/v3/emote-sets/global');
      if (!res.ok) return;
      const data = await res.json();
      globalCount = registerEmotes(data.emotes);
      if (globalCount > 0) sweepExistingChat();
    } catch (_) {}
  }

  async function loadTwitchChannelEmotes(login) {
    try {
      const ivrRes = await fetch('https://api.ivr.fi/v2/twitch/user?login=' + encodeURIComponent(login));
      if (!ivrRes.ok) return;
      const ivrData = await ivrRes.json();
      const userId = Array.isArray(ivrData) && ivrData[0] ? ivrData[0].id : null;
      if (!userId) return;
      const res = await fetch('https://7tv.io/v3/users/twitch/' + encodeURIComponent(userId));
      if (!res.ok) return;
      const data = await res.json();
      const emotes = (data && data.emote_set && data.emote_set.emotes) || [];
      channelCount = registerEmotes(emotes);
      if (channelCount > 0) {
        sweepExistingChat();
        showStatus('7TV: ' + login + ' (' + globalCount + ' global + ' + channelCount + ' channel)');
      }
    } catch (_) {}
  }

  async function loadKickChannelEmotes(slug) {
    try {
      const kickRes = await fetch('https://kick.com/api/v2/channels/' + encodeURIComponent(slug));
      if (!kickRes.ok) return;
      const kickData = await kickRes.json();
      const userId = kickData && kickData.user_id;
      if (!userId) return;
      const res = await fetch('https://7tv.io/v3/users/kick/' + encodeURIComponent(userId));
      if (!res.ok) return;
      const data = await res.json();
      const emotes = (data && data.emote_set && data.emote_set.emotes) || [];
      channelCount = registerEmotes(emotes);
      if (channelCount > 0) {
        sweepExistingChat();
        showStatus('7TV: ' + slug + ' (' + globalCount + ' global + ' + channelCount + ' channel)');
      }
    } catch (_) {}
  }

  function detectChannelAndLoad() {
    const segs = location.pathname.split('/').filter(Boolean);
    const first = (segs[0] || '').toLowerCase();
    const skip = ['directory','settings','videos','downloads','jobs','p','popout','moderator','search','categories','following'];
    let channel = first;
    if ((first === 'popout' || first === 'embed') && segs[1]) channel = segs[1].toLowerCase();
    if (!channel || skip.includes(channel) || channel === lastChannel) return;
    lastChannel = channel;
    if (host.includes('kick.com')) loadKickChannelEmotes(channel);
    else loadTwitchChannelEmotes(channel);
  }

  function start() {
    injectStyles();
    loadGlobalEmotes().then(() => { detectChannelAndLoad(); sweepExistingChat(); });
    let observedTarget = null;
    const pendingNodes = new Set();
    let flushScheduled = false;
    function flushPending() {
      flushScheduled = false;
      if (emoteMap.size === 0) { pendingNodes.clear(); return; }
      for (const added of pendingNodes) {
        if (!added.isConnected) continue;
        if (added.matches && added.matches(CHAT_SELECTORS)) processElement(added);
        else if (added.querySelectorAll) added.querySelectorAll(CHAT_SELECTORS).forEach(processElement);
      }
      pendingNodes.clear();
    }
    const obs = new MutationObserver(mutations => {
      if (emoteMap.size === 0) return;
      for (const m of mutations) {
        for (const added of m.addedNodes) {
          if (added.nodeType === 1) pendingNodes.add(added);
        }
      }
      if (pendingNodes.size > 0 && !flushScheduled) {
        flushScheduled = true;
        requestAnimationFrame(flushPending);
      }
    });
    function attachChatObserver() {
      if (observedTarget && observedTarget.isConnected) return;
      const chatRoot =
        document.querySelector('.chat-scrollable-area__message-container') ||
        document.querySelector('[role="log"]') ||
        document.querySelector('#chatroom-messages') ||
        document.body || document.documentElement;
      if (chatRoot && chatRoot !== observedTarget) {
        obs.disconnect();
        obs.observe(chatRoot, { childList: true, subtree: true });
        observedTarget = chatRoot;
      }
    }
    attachChatObserver();
    setInterval(attachChatObserver, 3000);
    let prevHref = location.href;
    setInterval(() => {
      if (location.href !== prevHref) { prevHref = location.href; detectChannelAndLoad(); }
    }, 1500);
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start, { once: true });
  else start();
})();)JS";
}

const char* GetTwitchAdblockScript() {
  return R"JS((() => {
  if (!location.hostname.includes('twitch.tv')) return;
  if (window.__zergTwitchAdblockActive) return;
  window.__zergTwitchAdblockActive = true;

  const toast = (msg) => {
    let el = document.getElementById('__zerg_tw_toast');
    if (!el) {
      el = document.createElement('div');
      el.id = '__zerg_tw_toast';
      el.style.cssText = 'position:fixed;bottom:24px;right:24px;z-index:2147483647;background:rgba(15,18,26,0.92);color:#e2e8f0;border:1px solid rgba(145,70,255,0.55);border-radius:10px;padding:7px 12px;font:600 12px "Segoe UI",system-ui,sans-serif;box-shadow:0 8px 24px rgba(0,0,0,0.45);transition:opacity 180ms ease;pointer-events:none;';
      (document.body || document.documentElement).appendChild(el);
    }
    el.textContent = msg;
    el.style.opacity = '1';
    clearTimeout(el.__t);
    el.__t = setTimeout(() => { el.style.opacity = '0'; }, 2400);
  };

  const injectCss = () => {
    if (document.getElementById('__zerg_tw_adblock_css')) return;
    const style = document.createElement('style');
    style.id = '__zerg_tw_adblock_css';
    style.textContent = '[data-a-target="video-ad-label"],[data-a-target="video-ad-countdown"],[data-a-target="video-ad-countdown-text"],.stream-display-ad__wrapper,.video-player__overlay .ad-banner,.tw-ad-banner,div[data-test-selector="ad-banner-default-text"]{display:none!important;}';
    (document.head || document.documentElement).appendChild(style);
  };
  injectCss();
  document.addEventListener('DOMContentLoaded', injectCss, { once: true });

  const WORKER_PATCH = `
    (function() {
      if (self.__zergTwWorkerPatched) return;
      self.__zergTwWorkerPatched = true;
      const CLIENT_ID = 'kimne78kx3ncx6brgo4mv6wki5h1ko';
      const BACKUP_TYPES = ['site', 'pop_embed', 'autoplay', 'thunderdome', 'picture-by-picture', 'embed'];
      const origFetch = self.fetch;
      let currentChannel = null;
      let cachedBackupMediaUrl = null;
      let cachedBackupAt = 0;

      function notify(msg) {
        try {
          if (typeof self.postMessage === 'function' && !self.document) {
            self.postMessage({ type: '__zerg_tw_ad', msg: msg });
          } else if (self.__zergTwNotify) {
            self.__zergTwNotify(msg);
          }
        } catch (_) {}
      }

      function hasAds(text) {
        if (!text) return false;
        return text.includes('stitched-ad') || text.includes('twitch-stitched-ad') ||
               text.includes('AMAZON-AD') || text.includes('X-TV-TWITCH-AD-URL') || text.includes('stitched');
      }

      function extractChannel(url) {
        if (url) {
          const mu = url.match(/\\/hls\\/([^./?]+)/);
          if (mu) return mu[1].toLowerCase();
        }
        try {
          if (self.location && self.location.search) {
            const ms = self.location.search.match(/[?&]channel=([^&]+)/i);
            if (ms) return decodeURIComponent(ms[1]).toLowerCase();
          }
          if (self.location && self.location.pathname) {
            const mp = self.location.pathname.match(/^\\/([^/]+)/);
            if (mp && mp[1] !== 'videos' && mp[1] !== 'directory' && mp[1] !== 'embed') {
              return mp[1].toLowerCase();
            }
          }
        } catch (_) {}
        return null;
      }

      function pickBackupMediaUrl(masterText) {
        if (!masterText) return null;
        const lines = masterText.split(/\\r?\\n/);
        let bestUrl = null, bestBw = -1, pendingBw = 0;
        for (let i = 0; i < lines.length; i++) {
          const line = lines[i].trim();
          if (line.startsWith('#EXT-X-STREAM-INF')) {
            const bm = line.match(/BANDWIDTH=(\\d+)/);
            pendingBw = bm ? parseInt(bm[1], 10) : 0;
          } else if (line.startsWith('http://') || line.startsWith('https://')) {
            if (pendingBw > bestBw) { bestBw = pendingBw; bestUrl = line; }
            pendingBw = 0;
          }
        }
        return bestUrl;
      }

      async function fetchBackupToken(channel, playerType) {
        try {
          const r = await origFetch('https://gql.twitch.tv/gql', {
            method: 'POST',
            headers: { 'Client-ID': CLIENT_ID, 'Content-Type': 'application/json' },
            body: JSON.stringify({
              operationName: 'PlaybackAccessToken',
              extensions: { persistedQuery: { version: 1, sha256Hash: '0828119ded1c13477966434e15800ff57ddacf13ba1911c129dc2200705b0712' } },
              variables: { isLive: true, login: channel, isVod: false, vodID: '', playerType: playerType }
            })
          });
          if (!r.ok) return null;
          const data = await r.json();
          return data && data.data && data.data.streamPlaybackAccessToken;
        } catch (_) { return null; }
      }

      async function getCleanBackupMediaPlaylist(channel) {
        const now = Date.now();
        if (cachedBackupMediaUrl && (now - cachedBackupAt) < 25000) {
          try {
            const cr = await origFetch(cachedBackupMediaUrl);
            if (cr.ok) {
              const ct = await cr.text();
              if (ct.includes('#EXTINF') && !hasAds(ct)) return ct;
            }
          } catch (_) {}
        }
        for (const pType of BACKUP_TYPES) {
          const tok = await fetchBackupToken(channel, pType);
          if (!tok || !tok.value || !tok.signature) continue;
          const masterUrl = 'https://usher.ttvnw.net/api/channel/hls/' + encodeURIComponent(channel) +
            '.m3u8?allow_source=true&fast_bread=true&player_backend=mediaplayer&sig=' +
            encodeURIComponent(tok.signature) + '&token=' + encodeURIComponent(tok.value) +
            '&p=' + Math.floor(Math.random() * 999999);
          try {
            const mr = await origFetch(masterUrl);
            if (!mr.ok) continue;
            const mt = await mr.text();
            const mediaUrl = pickBackupMediaUrl(mt);
            if (!mediaUrl) continue;
            const vr = await origFetch(mediaUrl);
            if (!vr.ok) continue;
            const vt = await vr.text();
            if (vt.includes('#EXTINF') && !hasAds(vt)) {
              cachedBackupMediaUrl = mediaUrl;
              cachedBackupAt = now;
              return vt;
            }
          } catch (_) {}
        }
        return null;
      }

      self.fetch = async function(input, init) {
        const url = typeof input === 'string' ? input : (input && input.url) || '';
        const resp = await origFetch.apply(this, arguments);
        if (url.includes('usher.ttvnw.net/api/channel/hls/')) {
          const ch = extractChannel(url);
          if (ch) currentChannel = ch;
          return resp;
        }
        if (url.includes('.hls.ttvnw.net/v1/playlist/') || (url.includes('ttvnw.net') && url.includes('.m3u8') && !url.includes('usher.ttvnw.net'))) {
          try {
            const text = await resp.clone().text();
            if (text.includes('#EXTINF') && hasAds(text)) {
              const channel = currentChannel || extractChannel('');
              if (channel) {
                const cleanMedia = await getCleanBackupMediaPlaylist(channel);
                if (cleanMedia) {
                  notify('Zerg Shield: Blocking Twitch ad...');
                  return new Response(cleanMedia, { status: 200, statusText: 'OK', headers: { 'Content-Type': 'application/vnd.apple.mpegurl' } });
                }
              }
              return resp;
            }
          } catch (_) {}
        }
        return resp;
      };
    })();
  `;

  window.__zergTwNotify = toast;
  try { (0, eval)(WORKER_PATCH); } catch (_) {}

  const OrigWorker = window.Worker;
  if (OrigWorker) {
    const patchWorker = function(scriptURL, options) {
      let wrapped = scriptURL;
      try {
        const s = typeof scriptURL === 'string' ? scriptURL : String(scriptURL || '');
        if (s.startsWith('blob:') || s.includes('twitch') || s.includes('ttvnw') || s.includes('amazon-ivs')) {
          const code = WORKER_PATCH + '\nimportScripts(' + JSON.stringify(s) + ');\n';
          const blob = new Blob([code], { type: 'application/javascript' });
          wrapped = URL.createObjectURL(blob);
        }
      } catch (_) {}
      const w = new OrigWorker(wrapped, options);
      if (wrapped !== scriptURL && typeof wrapped === 'string' && wrapped.startsWith('blob:')) {
        setTimeout(() => { try { URL.revokeObjectURL(wrapped); } catch (_) {} }, 5000);
      }
      try {
        w.addEventListener('message', (ev) => {
          if (ev && ev.data && ev.data.type === '__zerg_tw_ad') {
            toast(ev.data.msg || 'Zerg Shield: Blocking Twitch ad...');
          }
        });
      } catch (_) {}
      return w;
    };
    patchWorker.prototype = OrigWorker.prototype;
    window.Worker = patchWorker;
  }

  setInterval(() => {
    try { if (performance && performance.clearResourceTimings) performance.clearResourceTimings(); } catch (_) {}
  }, 15000);

  let lastErrReload = 0;
  setInterval(() => {
    if (document.hidden) return;
    const overlay = document.querySelector('.video-player__overlay, [data-a-target="player-overlay-content-gate"]');
    if (!overlay || !(overlay.textContent || '').includes('Error #3000')) return;
    const now = Date.now();
    if (now - lastErrReload < 10000) return;
    const btn = Array.from(overlay.querySelectorAll('button')).find(b => (b.textContent || '').includes('Reload Player'));
    if (btn) { lastErrReload = now; toast('Zerg: Recovering player (Error #3000)...'); btn.click(); }
  }, 2000);
})();)JS";
}

const char* GetTwitchAutoClaimScript() {
  return R"JS((() => {
  if (!location.hostname.includes('twitch.tv')) return;
  if (window.__zergTwitchClaimActive) return;
  window.__zergTwitchClaimActive = true;
  let lastClick = 0;
  const tryClaim = () => {
    const now = Date.now();
    if (now - lastClick < 2500) return;
    const btn = document.querySelector('button[aria-label="Claim Bonus"], .claimable-bonus__icon, button[aria-label*="Claim Bonus" i]');
    if (btn) {
      const clickable = btn.closest('button') || btn;
      if (clickable && typeof clickable.click === 'function') { clickable.click(); lastClick = now; }
    }
  };
  setInterval(() => { if (!document.hidden) tryClaim(); }, 3500);
})();)JS";
}

const char* GetYouTubeAdblockScript() {
  return R"JS((() => {
  if (!location.hostname.includes('youtube.com')) return;
  if (window.__zergYtAdblockActive) return;
  window.__zergYtAdblockActive = true;
  const AD_KEYS = ['adPlacements','playerAds','adSlots','adBreakHeartbeatParams','adBreakParams'];
  const pruneAds = (obj) => {
    if (!obj || typeof obj !== 'object') return obj;
    for (const k of AD_KEYS) {
      if (k in obj) {
        obj[k] = Array.isArray(obj[k]) ? [] : undefined;
        try { delete obj[k]; } catch (_) {}
      }
    }
    if (obj.playerResponse && typeof obj.playerResponse === 'object') pruneAds(obj.playerResponse);
    if (obj.auxiliaryUi && obj.auxiliaryUi.messageRenderers) delete obj.auxiliaryUi.messageRenderers.enforcementMessageViewModel;
    return obj;
  };
  try {
    let _ytPlayerResp = window.ytInitialPlayerResponse ? pruneAds(window.ytInitialPlayerResponse) : undefined;
    Object.defineProperty(window, 'ytInitialPlayerResponse', {
      configurable: true,
      get() { return _ytPlayerResp; },
      set(v) { _ytPlayerResp = pruneAds(v); }
    });
  } catch (_) {}
  try {
    const origParse = JSON.parse;
    JSON.parse = function(text, reviver) {
      const res = origParse.call(this, text, reviver);
      if (res && typeof res === 'object' && (res.adPlacements || res.playerAds || res.adSlots || res.playerResponse)) pruneAds(res);
      return res;
    };
  } catch (_) {}
  try {
    const origFetch = window.fetch;
    window.fetch = async function(input, init) {
      const url = typeof input === 'string' ? input : (input && input.url) || '';
      const resp = await origFetch.apply(this, arguments);
      if (url.includes('/youtubei/v1/player') || url.includes('/youtubei/v1/next')) {
        try {
          const data = await resp.clone().json();
          pruneAds(data);
          return new Response(JSON.stringify(data), { status: resp.status, statusText: resp.statusText, headers: resp.headers });
        } catch (_) {}
      }
      return resp;
    };
  } catch (_) {}

  const injectCss = () => {
    if (document.getElementById('__zerg_yt_adblock_css')) return;
    const style = document.createElement('style');
    style.id = '__zerg_yt_adblock_css';
    style.textContent = 'ytd-rich-item-renderer:has(ytd-ad-slot-renderer),ytd-rich-item-renderer:has(ytd-in-feed-ad-layout-renderer),ytd-rich-item-renderer:has(ad-slot-renderer),ytd-rich-item-renderer:has(ytd-display-ad-renderer),ytd-ad-slot-renderer,ytd-in-feed-ad-layout-renderer,ytd-promoted-sparkles-web-renderer,ytd-display-ad-renderer,ytd-banner-promo-renderer,ytd-companion-slot-renderer,ytd-action-companion-ad-renderer,#masthead-ad,#player-ads,.ytp-ad-overlay-container,.ytp-ad-image-overlay,.ytp-ad-text-overlay,.ytp-ad-module,.html5-video-player.ad-showing video{display:none!important;}';
    (document.head || document.documentElement).appendChild(style);
  };
  injectCss();
  document.addEventListener('DOMContentLoaded', injectCss, { once: true });

  let wasAd = false, savedMuted = null;
  const tick = () => {
    injectCss();
    const skipBtn = document.querySelector('.ytp-skip-ad-button,.ytp-ad-skip-button,.ytp-ad-skip-button-modern,.ytp-ad-skip-button-slot button');
    if (skipBtn && skipBtn.click) try { skipBtn.click(); } catch (_) {}
    const player = document.querySelector('.html5-video-player');
    const video = document.querySelector('video.html5-main-video');
    if (!player || !video) return;
    const adPlaying = player.classList.contains('ad-showing') || player.classList.contains('ad-interrupting');
    if (adPlaying) {
      wasAd = true;
      if (savedMuted === null) savedMuted = video.muted;
      video.muted = true;
      if (Number.isFinite(video.duration) && video.duration > 0) try { video.currentTime = video.duration; } catch (_) {}
      try { video.playbackRate = 16; } catch (_) {}
    } else if (wasAd) {
      wasAd = false;
      if (savedMuted !== null) { video.muted = savedMuted; savedMuted = null; }
      try { video.playbackRate = 1; } catch (_) {}
      if (video.paused) try { video.play().catch(() => {}); } catch (_) {}
    }
  };
  setInterval(() => { if (!document.hidden) tick(); }, 500);
  window.addEventListener('yt-navigate-finish', tick);
})();)JS";
}

const char* GetSponsorBlockScript() {
  return R"JS((() => {
  if (!location.hostname.includes('youtube.com')) return;
  if (window.__zergSbActive) return;
  window.__zergSbActive = true;
  let lastVid = null, segments = [], lastSkipAt = 0;
  const toast = (msg) => {
    let el = document.getElementById('__zerg_sb_toast');
    if (!el) {
      el = document.createElement('div');
      el.id = '__zerg_sb_toast';
      el.style.cssText = 'position:fixed;bottom:24px;right:24px;z-index:2147483647;background:rgba(15,18,26,0.92);color:#e2e8f0;border:1px solid rgba(145,70,255,0.55);border-radius:10px;padding:7px 12px;font:600 12px "Segoe UI",system-ui,sans-serif;box-shadow:0 8px 24px rgba(0,0,0,0.45);transition:opacity 180ms ease;pointer-events:none;';
      (document.body || document.documentElement).appendChild(el);
    }
    el.textContent = msg;
    el.style.opacity = '1';
    clearTimeout(el.__t);
    el.__t = setTimeout(() => { el.style.opacity = '0'; }, 2200);
  };
  const getVid = () => { try { return new URLSearchParams(location.search).get('v'); } catch (_) { return null; } };
  const loadSegments = async (vid) => {
    segments = [];
    if (!vid) return;
    try {
      const r = await fetch('https://sponsor.ajay.app/api/skipSegments?videoID=' + encodeURIComponent(vid) + '&categories=' + encodeURIComponent('["sponsor","selfpromo","interaction","intro","outro"]'));
      if (!r.ok) return;
      const data = await r.json();
      if (Array.isArray(data)) segments = data.filter(s => Array.isArray(s.segment) && s.segment.length === 2);
    } catch (_) {}
  };
  const tick = () => {
    const vid = getVid();
    if (vid !== lastVid) { lastVid = vid; loadSegments(vid); }
    if (!vid || !segments.length) return;
    const video = document.querySelector('video');
    if (!video || video.paused || !Number.isFinite(video.currentTime)) return;
    const t = video.currentTime, now = Date.now();
    if (now - lastSkipAt < 900) return;
    for (const seg of segments) {
      const [start, end] = seg.segment;
      if (t >= start && t < end - 0.35) {
        video.currentTime = end;
        lastSkipAt = now;
        toast('Skipped ' + (seg.category || 'sponsor') + ' (' + Math.round(end - start) + 's)');
        break;
      }
    }
  };
  setInterval(() => { if (!document.hidden) tick(); }, 600);
  window.addEventListener('yt-navigate-finish', () => { lastVid = null; tick(); });
})();)JS";
}

const char* GetYouTubeAutoQualityScript() {
  return R"JS((() => {
  if (!location.hostname.includes('youtube.com')) return;
  if (window.__zergYtQualityActive) return;
  window.__zergYtQualityActive = true;
  const ORDER = ['highres','hd2160','hd1440','hd1080','hd720','large','medium'];
  let appliedVid = null;
  const applyBest = () => {
    const vid = (() => { try { return new URLSearchParams(location.search).get('v'); } catch (_) { return null; } })();
    if (!vid || vid === appliedVid) return;
    const player = document.getElementById('movie_player');
    if (!player || typeof player.getAvailableQualityLevels !== 'function') return;
    const levels = player.getAvailableQualityLevels();
    if (!Array.isArray(levels) || !levels.length) return;
    const best = ORDER.find(q => levels.includes(q)) || levels[0];
    if (!best || best === 'auto') return;
    try {
      if (player.setPlaybackQualityRange) player.setPlaybackQualityRange(best, best);
      if (player.setPlaybackQuality) player.setPlaybackQuality(best);
      appliedVid = vid;
    } catch (_) {}
  };
  setInterval(() => { if (!document.hidden) applyBest(); }, 1500);
  window.addEventListener('yt-navigate-finish', () => { appliedVid = null; setTimeout(applyBest, 400); });
})();)JS";
}

const char* GetYouTubeShortcutsFixScript() {
  return R"JS((() => {
  if (!location.hostname.includes('youtube.com')) return;
  if (window.__zergYtShortcutsActive) return;
  window.__zergYtShortcutsActive = true;
  function isTyping(el) {
    let cur = el;
    while (cur && cur.nodeType === 1) {
      const tag = cur.tagName;
      if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || cur.isContentEditable) return true;
      const role = cur.getAttribute && cur.getAttribute('role');
      if (role === 'textbox' || role === 'searchbox' || role === 'combobox') return true;
      cur = cur.parentElement;
    }
    return false;
  }
  window.addEventListener('keydown', (e) => {
    if (e.defaultPrevented || e.ctrlKey || e.metaKey || e.altKey || e.isComposing) return;
    const p = location.pathname;
    if (!p.startsWith('/watch') && !p.startsWith('/live') && !p.startsWith('/shorts')) return;
    if (isTyping(e.target) || isTyping(document.activeElement)) return;
    const player = document.querySelector('#movie_player');
    const video = (player && player.querySelector('video')) || document.querySelector('video.html5-main-video');
    if (!video) return;
    if (player && (player.contains(e.target) || player.contains(document.activeElement))) return;
    const k = e.key, lower = (k || '').toLowerCase();
    if (k === 'ArrowLeft') { e.preventDefault(); e.stopPropagation(); video.currentTime = Math.max(0, video.currentTime - 5); }
    else if (k === 'ArrowRight') { e.preventDefault(); e.stopPropagation(); video.currentTime = Math.min(video.duration || 1e9, video.currentTime + 5); }
    else if (lower === 'j') { e.preventDefault(); e.stopPropagation(); video.currentTime = Math.max(0, video.currentTime - 10); }
    else if (lower === 'l') { e.preventDefault(); e.stopPropagation(); video.currentTime = Math.min(video.duration || 1e9, video.currentTime + 10); }
    else if (lower === 'k') { e.preventDefault(); e.stopPropagation(); if (video.paused) video.play().catch(() => {}); else video.pause(); }
    else if (lower === 'm') { e.preventDefault(); e.stopPropagation(); video.muted = !video.muted; }
    else if (lower === 'f') {
      e.preventDefault(); e.stopPropagation();
      const fsBtn = player && player.querySelector('.ytp-fullscreen-button');
      if (fsBtn) fsBtn.click();
      else if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
      else (player || video).requestFullscreen().catch(() => {});
    }
  }, true);
})();)JS";
}

const char* GetCookieDismisserScript() {
  return R"JS((() => {
  if (location.protocol !== 'http:' && location.protocol !== 'https:') return;
  const host = (location.hostname || '').toLowerCase();
  if (host.includes('twitch.tv') || host.includes('youtube.com') || host.includes('kick.com') ||
      host.includes('x.com') || host.includes('twitter.com') || host.includes('accounts.google.com') ||
      host.includes('appleid.apple.com') || host.includes('login.live.com') || host === '127.0.0.1') return;
  const HIDE = ['#onetrust-banner-sdk','#CybotCookiebotDialog','#CybotCookiebotDialogBodyUnderlay','.qc-cmp2-container','#didomi-host','.cc-window','.cookie-banner','.cookie-consent','.cookie-notice','#cookie-banner','#cookie-notice','.gdpr-banner','#sp_message_container_0'];
  const CLICK = ['#onetrust-reject-all-handler','#CybotCookiebotDialogBodyLevelButtonLevelOptinDeclineAll','#CybotCookiebotDialogBodyButtonDecline','#didomi-notice-disagree-button','.qc-cmp2-summary-buttons button[mode="secondary"]'];
  let done = false;
  const run = () => {
    if (done) return;
    for (const sel of CLICK) {
      const btn = document.querySelector(sel);
      if (btn && btn.offsetParent !== null) { try { btn.click(); done = true; return; } catch (_) {} }
    }
    let hid = false;
    for (const sel of HIDE) {
      document.querySelectorAll(sel).forEach(el => {
        if (el.style.display !== 'none') { el.style.setProperty('display', 'none', 'important'); hid = true; }
      });
    }
    if (hid) {
      document.documentElement.style.removeProperty('overflow');
      if (document.body) document.body.style.removeProperty('overflow');
    }
  };
  setTimeout(run, 800);
  setTimeout(run, 2400);
})();)JS";
}

const char* GetForceDarkApplyScript() {
  return R"JS((() => {
  if (document.getElementById('__zerg_force_dark')) return;
  const style = document.createElement('style');
  style.id = '__zerg_force_dark';
  style.textContent = 'html{filter:invert(0.92) hue-rotate(180deg)!important;background:#11141b!important;}img,video,picture,canvas,svg,iframe,[style*="background-image"]{filter:invert(1) hue-rotate(180deg)!important;}';
  (document.head || document.documentElement).appendChild(style);
})();)JS";
}

const char* GetForceDarkRemoveScript() {
  return R"JS((() => { const el = document.getElementById('__zerg_force_dark'); if (el) el.remove(); })();)JS";
}

const char* GetVideoKeysScript() {
  return R"JS((() => {
  if (window.__zergVideoKeysHooked) return;
  window.__zergVideoKeysHooked = true;
  const isTyping = (el) => {
    if (!el) return false;
    const tag = (el.tagName || '').toUpperCase();
    if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || el.isContentEditable) return true;
    return !!(el.closest && el.closest('[contenteditable="true"],[role="textbox"],[data-a-target="chat-input"]'));
  };
  const findActiveVideo = () => {
    const fs = document.fullscreenElement;
    if (fs) { const fv = fs.tagName === 'VIDEO' ? fs : fs.querySelector('video'); if (fv) return fv; }
    const vids = Array.from(document.querySelectorAll('video')).filter(v => { const r = v.getBoundingClientRect(); return r.width > 80 && r.height > 60; });
    if (!vids.length) return null;
    vids.sort((a, b) => (!b.paused - !a.paused) || ((b.clientWidth * b.clientHeight) - (a.clientWidth * a.clientHeight)));
    return vids[0];
  };
  let lastTwitchFocusAt = 0;
  const markTwitchFocus = () => {
    lastTwitchFocusAt = Date.now();
    if (!(location.hostname || '').toLowerCase().includes('twitch.tv')) return;
    const ae = document.activeElement;
    if (ae && ae.matches && ae.matches('[data-a-target="player-theatre-mode-button"],[data-a-target="right-column__toggle-collapse-btn"]')) {
      try { ae.blur(); } catch (_) {}
    }
  };
  window.addEventListener('focus', markTwitchFocus, true);
  document.addEventListener('visibilitychange', () => { if (!document.hidden) markTwitchFocus(); }, true);

  document.addEventListener('keydown', (e) => {
    const host = (location.hostname || '').toLowerCase();
    if (host.includes('twitch.tv')) {
      const k = (e.key || '').toLowerCase();
      if (e.altKey && k === 'tab') { e.stopPropagation(); return; }
      if ((Date.now() - lastTwitchFocusAt) < 450 && ((e.altKey && (k === 't' || k === 'r')) || k === 'alt')) {
        e.preventDefault(); e.stopImmediatePropagation(); return;
      }
    }
    if (e.ctrlKey || e.altKey || e.metaKey) return;
    if (isTyping(e.target) || isTyping(document.activeElement)) return;
    if (e.code !== 'Space' && e.code !== 'KeyK' && e.code !== 'KeyM') return;
    if (host.includes('twitch.tv')) {
      const root = document.fullscreenElement || document;
      const sel = (e.code === 'KeyM') ? '[data-a-target="player-mute-unmute-button"]' : '[data-a-target="player-play-pause-button"]';
      const btn = root.querySelector(sel) || document.querySelector(sel);
      e.preventDefault(); e.stopImmediatePropagation();
      if (btn) btn.click();
      else {
        const v = findActiveVideo();
        if (v) { if (e.code === 'KeyM') v.muted = !v.muted; else if (v.paused) v.play().catch(() => {}); else v.pause(); }
      }
      return;
    }
    if (host.includes('youtube.com')) return;
    const v = findActiveVideo();
    if (!v) return;
    e.preventDefault(); e.stopImmediatePropagation();
    if (e.code === 'KeyM') v.muted = !v.muted;
    else if (v.paused) v.play().catch(() => {}); else v.pause();
  }, true);
})();)JS";
}

const char* GetShiftScrollVolumeScript() {
  return R"JS((() => {
  if (window.__zergShiftScrollVol) return;
  window.__zergShiftScrollVol = true;
  const showHud = (pct) => {
    let el = document.getElementById('__zerg_vol_hud');
    if (!el) {
      el = document.createElement('div');
      el.id = '__zerg_vol_hud';
      el.style.cssText = 'position:fixed;top:24px;left:50%;transform:translateX(-50%);z-index:2147483647;background:rgba(12,15,24,0.88);backdrop-filter:blur(8px);color:#f8fafc;border:1px solid rgba(145,70,255,0.55);border-radius:999px;padding:6px 14px;font:700 12.5px "Segoe UI",system-ui,sans-serif;pointer-events:none;transition:opacity 160ms ease;';
      (document.body || document.documentElement).appendChild(el);
    }
    el.textContent = 'Volume ' + pct + '%';
    el.style.opacity = '1';
    clearTimeout(el.__t);
    el.__t = setTimeout(() => { el.style.opacity = '0'; }, 900);
  };
  window.addEventListener('wheel', (e) => {
    if (!e.shiftKey) return;
    const vid = (e.target && e.target.closest && e.target.closest('video,audio')) ||
      (document.querySelector('video') && e.target && e.target.closest && e.target.closest('.video-player,.html5-video-player') ? document.querySelector('video') : null);
    if (!vid) return;
    e.preventDefault(); e.stopPropagation();
    const next = Math.max(0, Math.min(1, (vid.volume || 0) + (e.deltaY < 0 ? 0.05 : -0.05)));
    vid.muted = next === 0;
    vid.volume = next;
    showHud(Math.round(next * 100));
  }, { passive: false, capture: true });
})();)JS";
}

const char* GetAudioDetectScript() {
  return R"JS((() => {
  if (location.protocol !== 'http:' && location.protocol !== 'https:') return;
  if (location.hostname === '127.0.0.1') return;
  if (window.__zergAudioDetectActive) return;
  window.__zergAudioDetectActive = true;
  const MARK = '\u200B\u200C';
  let lastPlaying = false, scheduled = false;
  const check = () => {
    scheduled = false;
    let playing = false;
    for (const el of document.querySelectorAll('video,audio')) {
      if (!el.paused && !el.ended && el.readyState >= 2 && !el.muted && el.volume > 0) { playing = true; break; }
    }
    if (playing !== lastPlaying) {
      lastPlaying = playing;
      const clean = (document.title || '').replace(/^\u200B\u200C/, '');
      document.title = playing ? (MARK + clean) : clean;
    }
  };
  const schedule = () => { if (!scheduled) { scheduled = true; setTimeout(check, 120); } };
  for (const ev of ['play','playing','pause','ended','volumechange','emptied']) document.addEventListener(ev, schedule, true);
  setInterval(() => { if (lastPlaying) check(); }, 2500);
})();)JS";
}

const char* GetPipToggleScript() {
  return R"JS((() => {
  if (document.pictureInPictureElement) { document.exitPictureInPicture().catch(() => {}); return; }
  const vids = Array.from(document.querySelectorAll('video')).filter(v => v.readyState >= 1 && v.videoWidth > 0);
  if (!vids.length) return;
  vids.sort((a, b) => (b.videoWidth * b.videoHeight) - (a.videoWidth * a.videoHeight));
  const target = vids.find(v => !v.paused) || vids[0];
  if (target && target.requestPictureInPicture) target.requestPictureInPicture().catch(() => {});
})();)JS";
}

const char* GetMiniCalculatorScript() {
  return R"JS((() => {
  const existing = document.getElementById('__zerg_mini_calc');
  if (existing) { existing.remove(); return; }
  const safeEval = (expr) => {
    const cleaned = String(expr || '').replace(/\s+/g,'').replace(/,/g,'').replace(/\^/g,'**');
    if (!cleaned || !/^[0-9+\-*/().%]+$/.test(cleaned)) return '';
    try {
      const val = Function('"use strict";return (' + cleaned + ')')();
      return (typeof val === 'number' && Number.isFinite(val)) ? String(Math.round(val * 1e10) / 1e10) : '';
    } catch (_) { return ''; }
  };
  const wrap = document.createElement('div');
  wrap.id = '__zerg_mini_calc';
  wrap.style.cssText = 'position:fixed;top:64px;right:24px;z-index:2147483647;width:270px;display:flex;flex-direction:column;gap:8px;padding:12px;border-radius:14px;background:rgba(12,15,24,0.92);backdrop-filter:blur(14px);color:#f3f4f6;border:1px solid rgba(145,70,255,0.5);box-shadow:0 18px 42px rgba(0,0,0,0.65);font:500 13px "Segoe UI",system-ui,sans-serif;user-select:none;';
  const hdr = document.createElement('div');
  hdr.style.cssText = 'display:flex;align-items:center;justify-content:space-between;cursor:grab;padding-bottom:4px;border-bottom:1px solid rgba(255,255,255,0.09);';
  hdr.innerHTML = '<span style="font-size:12px;font-weight:700;color:#c4b5fd;">Zerg Calc <span style="font-weight:500;color:#64748b;">(Alt+C)</span></span><button data-act="close" style="background:transparent;border:0;color:#94a3b8;cursor:pointer;font-size:14px;">X</button>';
  const inp = document.createElement('input');
  inp.placeholder = 'e.g. (120 * 1.14) / 3';
  inp.style.cssText = 'width:100%;box-sizing:border-box;background:rgba(0,0,0,0.45);color:#f8fafc;border:1px solid rgba(255,255,255,0.14);border-radius:9px;padding:8px 10px;outline:none;font:600 14px Consolas,monospace;';
  const res = document.createElement('div');
  res.style.cssText = 'min-height:24px;display:flex;align-items:center;padding:4px 8px;border-radius:8px;background:rgba(145,70,255,0.12);border:1px solid rgba(145,70,255,0.22);font:700 15px Consolas,monospace;color:#53fc18;cursor:pointer;';
  res.textContent = '0';
  inp.addEventListener('input', () => { res.textContent = safeEval(inp.value) || (inp.value.trim() ? '...' : '0'); });
  inp.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') { e.preventDefault(); wrap.remove(); }
    else if (e.key === 'Enter') {
      e.preventDefault();
      const out = safeEval(inp.value);
      if (out) { inp.value = out; res.textContent = out; try { navigator.clipboard.writeText(out); } catch (_) {} }
    }
  });
  res.onclick = () => { try { navigator.clipboard.writeText(res.textContent); } catch (_) {} };
  hdr.querySelector('[data-act="close"]').onclick = () => wrap.remove();
  wrap.append(hdr, inp, res);
  (document.body || document.documentElement).appendChild(wrap);
  inp.focus();
})();)JS";
}

const char* GetScratchpadScript() {
  return R"JS((() => {
  const existing = document.getElementById('__zerg_scratchpad');
  if (existing) { existing.remove(); return; }
  const KEY = 'zerg_scratchpad_' + (location.hostname || 'global');
  const wrap = document.createElement('div');
  wrap.id = '__zerg_scratchpad';
  wrap.style.cssText = 'position:fixed;bottom:24px;right:24px;z-index:2147483647;width:300px;height:210px;display:flex;flex-direction:column;gap:6px;padding:10px;border-radius:14px;background:rgba(12,15,24,0.92);backdrop-filter:blur(14px);color:#f3f4f6;border:1px solid rgba(83,252,24,0.38);box-shadow:0 18px 42px rgba(0,0,0,0.65);font:500 13px "Segoe UI",system-ui,sans-serif;';
  const hdr = document.createElement('div');
  hdr.style.cssText = 'display:flex;align-items:center;justify-content:space-between;padding-bottom:4px;border-bottom:1px solid rgba(255,255,255,0.09);';
  hdr.innerHTML = '<span style="font-size:12px;font-weight:700;color:#86efac;">Zerg Notes <span style="font-weight:500;color:#64748b;">(Alt+N)</span></span><button data-act="close" style="background:transparent;border:0;color:#94a3b8;cursor:pointer;font-size:14px;">X</button>';
  const area = document.createElement('textarea');
  area.placeholder = 'Quick note for this site (auto-saved)...';
  area.style.cssText = 'flex:1;width:100%;box-sizing:border-box;resize:none;background:rgba(0,0,0,0.40);color:#e2e8f0;border:1px solid rgba(255,255,255,0.12);border-radius:9px;padding:8px;outline:none;font:500 12.5px "Segoe UI",system-ui,sans-serif;';
  try { area.value = localStorage.getItem(KEY) || ''; } catch (_) {}
  area.addEventListener('input', () => { try { localStorage.setItem(KEY, area.value); } catch (_) {} });
  area.addEventListener('keydown', (e) => { if (e.key === 'Escape') { e.preventDefault(); wrap.remove(); } });
  hdr.querySelector('[data-act="close"]').onclick = () => wrap.remove();
  wrap.append(hdr, area);
  (document.body || document.documentElement).appendChild(wrap);
  area.focus();
})();)JS";
}

const char* GetToggleMuteMediaScript() {
  return R"JS((() => {
  const els = Array.from(document.querySelectorAll('video,audio'));
  if (!els.length) return;
  const anyUnmuted = els.some(m => !m.muted);
  els.forEach(m => { m.muted = anyUnmuted; });
  let el = document.getElementById('__zerg_vol_hud');
  if (!el) {
    el = document.createElement('div');
    el.id = '__zerg_vol_hud';
    el.style.cssText = 'position:fixed;top:24px;left:50%;transform:translateX(-50%);z-index:2147483647;background:rgba(12,15,24,0.88);color:#f8fafc;border:1px solid rgba(145,70,255,0.55);border-radius:999px;padding:6px 14px;font:700 12.5px "Segoe UI",system-ui,sans-serif;pointer-events:none;transition:opacity 160ms ease;';
    (document.body || document.documentElement).appendChild(el);
  }
  el.textContent = anyUnmuted ? 'Muted (Alt+M)' : 'Unmuted (Alt+M)';
  el.style.opacity = '1';
  clearTimeout(el.__t);
  el.__t = setTimeout(() => { el.style.opacity = '0'; }, 1000);
})();)JS";
}

const char* GetCycleSpeedScript() {
  return R"JS((() => {
  const els = Array.from(document.querySelectorAll('video,audio'));
  if (!els.length) return;
  const SPEEDS = [1, 1.25, 1.5, 2];
  const cur = els[0].playbackRate || 1;
  const idx = SPEEDS.findIndex(s => Math.abs(s - cur) < 0.05);
  const next = SPEEDS[(idx + 1) % SPEEDS.length];
  els.forEach(m => { try { m.playbackRate = next; } catch (_) {} });
  let el = document.getElementById('__zerg_vol_hud');
  if (!el) {
    el = document.createElement('div');
    el.id = '__zerg_vol_hud';
    el.style.cssText = 'position:fixed;top:24px;left:50%;transform:translateX(-50%);z-index:2147483647;background:rgba(12,15,24,0.88);color:#f8fafc;border:1px solid rgba(83,252,24,0.45);border-radius:999px;padding:6px 14px;font:700 12.5px "Segoe UI",system-ui,sans-serif;pointer-events:none;transition:opacity 160ms ease;';
    (document.body || document.documentElement).appendChild(el);
  }
  el.textContent = 'Speed ' + next + 'x (Alt+S)';
  el.style.opacity = '1';
  clearTimeout(el.__t);
  el.__t = setTimeout(() => { el.style.opacity = '0'; }, 1000);
})();)JS";
}

std::string BuildContextMenuScript(const std::string& search_engine) {
  std::string prefix = "https://www.google.com/search?q=";
  if (search_engine == "duckduckgo") prefix = "https://duckduckgo.com/?q=";
  else if (search_engine == "brave") prefix = "https://search.brave.com/search?q=";
  else if (search_engine == "startpage") prefix = "https://www.startpage.com/do/search?q=";

  std::ostringstream oss;
  oss << "(() => {\n"
      << "  if (location.protocol !== 'http:' && location.protocol !== 'https:') return;\n"
      << "  if (location.hostname === '127.0.0.1' || window.__zergCtxMenuActive) return;\n"
      << "  window.__zergCtxMenuActive = true;\n"
      << "  const SEARCH_PREFIX = \"" << prefix << "\";\n"
      << R"JS(  let menu = null;
  const closeMenu = () => { if (menu) { menu.remove(); menu = null; } };
  document.addEventListener('click', closeMenu, true);
  document.addEventListener('scroll', closeMenu, true);
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape') closeMenu(); }, true);
  document.addEventListener('contextmenu', (e) => {
    if (e.shiftKey || e.defaultPrevented) return;
    e.preventDefault();
    closeMenu();
    const link = e.target && e.target.closest ? e.target.closest('a[href]') : null;
    const img = e.target && e.target.closest ? e.target.closest('img[src]') : null;
    const sel = (window.getSelection ? window.getSelection().toString() : '').trim();
    const hasVideo = !!document.querySelector('video');
    const items = [];
    if (link && link.href && (link.href.startsWith('http://') || link.href.startsWith('https://'))) {
      items.push({ label: 'Open link in new tab', fn: () => window.open(link.href, '_blank') });
      items.push({ label: 'Copy link address', fn: () => navigator.clipboard && navigator.clipboard.writeText(link.href) });
      items.push({ sep: true });
    }
    if (img && img.src) {
      items.push({ label: 'Open image in new tab', fn: () => window.open(img.src, '_blank') });
      items.push({ label: 'Copy image URL', fn: () => navigator.clipboard && navigator.clipboard.writeText(img.src) });
      items.push({ sep: true });
    }
    if (sel) {
      const shortSel = sel.length > 24 ? sel.slice(0, 24) + '...' : sel;
      items.push({ label: 'Copy', fn: () => navigator.clipboard && navigator.clipboard.writeText(sel) });
      items.push({ label: 'Search "' + shortSel + '"', fn: () => window.open(SEARCH_PREFIX + encodeURIComponent(sel), '_blank') });
      items.push({ sep: true });
    }
    items.push({ label: 'Back', fn: () => history.back() });
    items.push({ label: 'Forward', fn: () => history.forward() });
    items.push({ label: 'Reload', fn: () => location.reload() });
    items.push({ sep: true });
    if (hasVideo) {
      items.push({ label: 'Picture-in-Picture', fn: () => {
        const v = document.querySelector('video');
        if (document.pictureInPictureElement) document.exitPictureInPicture().catch(() => {});
        else if (v && v.requestPictureInPicture) v.requestPictureInPicture().catch(() => {});
      } });
    }
    items.push({ label: 'Copy page URL', fn: () => navigator.clipboard && navigator.clipboard.writeText(location.href) });
    menu = document.createElement('div');
    menu.style.cssText = 'position:fixed;z-index:2147483647;min-width:190px;background:#121723;color:#f3f4f6;border:1px solid #2b354b;border-radius:10px;padding:5px;box-shadow:0 14px 36px rgba(0,0,0,0.6);font:500 12.5px "Segoe UI",system-ui,sans-serif;user-select:none;';
    items.forEach(it => {
      if (it.sep) { const hr = document.createElement('div'); hr.style.cssText = 'height:1px;background:#242d40;margin:4px 6px;'; menu.appendChild(hr); return; }
      const row = document.createElement('div');
      row.textContent = it.label;
      row.style.cssText = 'padding:6px 10px;border-radius:7px;cursor:pointer;white-space:nowrap;';
      row.onmouseenter = () => { row.style.background = '#232c42'; };
      row.onmouseleave = () => { row.style.background = 'transparent'; };
      row.onmousedown = (ev) => { ev.preventDefault(); ev.stopPropagation(); closeMenu(); try { it.fn(); } catch (_) {} };
      menu.appendChild(row);
    });
    (document.body || document.documentElement).appendChild(menu);
    menu.style.left = Math.min(e.clientX, Math.max(4, window.innerWidth - (menu.offsetWidth || 200) - 6)) + 'px';
    menu.style.top = Math.min(e.clientY, Math.max(4, window.innerHeight - (menu.offsetHeight || 220) - 6)) + 'px';
  }, false);
})();)JS";
  return oss.str();
}

std::string BuildTypingSfxScript(const std::string& pack, int volume) {
  std::string safe_pack = "juicer";
  if (pack == "soft" || pack == "mechanical" || pack == "glass" || pack == "cyber" || pack == "juicer") {
    safe_pack = pack;
  }
  const int vol = std::clamp(volume, 0, 100);
  std::ostringstream oss;
  oss << "(() => {\n"
      << "  window.__zergTypeCfg = { pack: \"" << safe_pack << "\", vol: " << vol << " };\n"
      << R"JS(  if (window.__zergTypeSfxBound) return;
  window.__zergTypeSfxBound = true;
  let ctx = null, noiseBuf = null;
  const getCtx = () => {
    const Ctx = window.AudioContext || window.webkitAudioContext;
    if (!Ctx) return null;
    if (!ctx) ctx = new Ctx();
    if (ctx.state === 'suspended') ctx.resume().catch(() => {});
    if (!noiseBuf) {
      const len = Math.floor(ctx.sampleRate * 0.045);
      noiseBuf = ctx.createBuffer(1, len, ctx.sampleRate);
      const ch = noiseBuf.getChannelData(0);
      for (let i = 0; i < len; i++) ch[i] = (Math.random() * 2 - 1) * Math.exp(-i / (len * 0.28));
    }
    return ctx;
  };
  const playKey = (key) => {
    const cfg = window.__zergTypeCfg;
    if (!cfg || !cfg.vol) return;
    const c = getCtx();
    if (!c) return;
    const now = c.currentTime;
    const v = Math.max(0.005, Math.min(1, cfg.vol / 100)) * 0.24;
    const pk = cfg.pack || 'juicer';
    const isBig = key === 'Enter' || key === ' ';
    const isBack = key === 'Backspace';
    const j = 0.92 + Math.random() * 0.16;
    if (pk === 'juicer' || pk === 'mechanical') {
      const src = c.createBufferSource();
      src.buffer = noiseBuf;
      const flt = c.createBiquadFilter();
      flt.type = 'bandpass';
      flt.frequency.setValueAtTime((pk === 'juicer' ? (isBig ? 1400 : 2400) : (isBig ? 1800 : 3200)) * j, now);
      flt.Q.setValueAtTime(1.8, now);
      const ng = c.createGain();
      ng.gain.setValueAtTime(v * (isBig ? 1.15 : 0.85), now);
      ng.gain.exponentialRampToValueAtTime(0.0001, now + (isBig ? 0.038 : 0.024));
      src.connect(flt); flt.connect(ng); ng.connect(c.destination);
      src.start(now);
    }
    const osc = c.createOscillator();
    const g = c.createGain();
    osc.type = pk === 'cyber' ? 'sawtooth' : (pk === 'mechanical' || (pk === 'juicer' && isBig) ? 'triangle' : 'sine');
    const f0 = (pk === 'glass' ? (isBig ? 740 : 1080) : pk === 'cyber' ? (isBig ? 320 : 540) : (isBig ? 160 : isBack ? 195 : 240)) * j;
    const f1 = (pk === 'glass' ? 520 : pk === 'cyber' ? 180 : 88) * j;
    osc.frequency.setValueAtTime(f0, now);
    osc.frequency.exponentialRampToValueAtTime(f1, now + 0.036);
    g.gain.setValueAtTime(v * 0.72, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + 0.045);
    osc.connect(g); g.connect(c.destination);
    osc.start(now); osc.stop(now + 0.05);
  };
  window.addEventListener('keydown', (e) => {
    if (e.repeat || e.ctrlKey || e.altKey || e.metaKey) return;
    if (e.key.length > 1 && e.key !== 'Backspace' && e.key !== 'Enter') return;
    const t = e.target;
    if (!t || (t.tagName !== 'INPUT' && t.tagName !== 'TEXTAREA' && !t.isContentEditable)) return;
    playKey(e.key);
  }, true);
})();)JS";
  return oss.str();
}

}  // namespace zerg::scripts
