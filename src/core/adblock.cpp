#include "core/adblock.h"

#include <fstream>
#include <sstream>

#include "core/paths.h"
#include "core/settings.h"

namespace zerg {

namespace {

const char* const kDefaultBlockedDomains[] = {
    "doubleclick.net",
    "googlesyndication.com",
    "googleadservices.com",
    "googletagservices.com",
    "adservice.google.com",
    "pagead2.googlesyndication.com",
    "tpc.googlesyndication.com",
    "static.doubleclick.net",
    "pubads.g.doubleclick.net",
    "securepubads.g.doubleclick.net",
    "pagead2.googleadservices.com",
    "imasdk.googleapis.com",
    "s0.2mdn.net",
    "adnxs.com",
    "adsrvr.org",
    "advertising.com",
    "criteo.com",
    "criteo.net",
    "outbrain.com",
    "taboola.com",
    "pubmatic.com",
    "rubiconproject.com",
    "openx.net",
    "moatads.com",
    "media.net",
    "popads.net",
    "popcash.net",
    "propellerads.com",
    "mgid.com",
    "zedo.com",
    "exoclick.com",
    "adroll.com",
    "ads-twitter.com",
    "static.ads-twitter.com",
    "pixel.advertising.com",
    "amazon-adsystem.com",
    "adform.net",
    "casalemedia.com",
    "quantserve.com",
    "sharethrough.com",
    "smartadserver.com",
    "spotxchange.com",
    "teads.tv",
    "revcontent.com",
    "adsterra.com",
    "highperformanceformat.com",
    "effectivegatecpm.com",
    "profitablegatecpm.com",
    "clickadu.com",
    "adcash.com",
    "hilltopads.net",
    "monetag.com",
    "juicyads.com",
    "trafficjunky.net",
    "trafficstars.com",
    "doubleverify.com",
    "scorecardresearch.com",
    "hotjar.com",
    "clarity.ms",
    "bat.bing.com",
    "analytics.tiktok.com",
    "google-analytics.com",
    "googletagmanager.com",
    "spade.twitch.tv",
    "countess.twitch.tv",
    "science.twitch.tv",
    "edge.ads.twitch.tv",
    "ads.twitch.tv",
    "adcolony.com",
    "applovin.com",
    "unityads.unity3d.com",
    "vungle.com",
    "inmobi.com",
    "indexww.com",
    "contextweb.com",
    "lijit.com",
    "sovrn.com",
    "33across.com",
    "bidswitch.net",
    "rlcdn.com",
    "dotomi.com",
    "demdex.net",
    "omtrdc.net",
    "krxd.net",
    "bluekai.com",
    "eyeota.net",
    "agkn.com",
    "everesttech.net",
    "exelator.com",
    "mathtag.com",
    "serving-sys.com",
    "turn.com",
    "yieldmo.com",
    "kargo.com",
    "triplelift.com",
    "gumgum.com",
    "bidtellect.com",
    "nativo.com",
    "zemanta.com",
    "undertone.com",
    "conversantmedia.com",
    "flashtalking.com",
    "innovid.com",
    "histats.com",
    "statcounter.com",
    "clicky.com",
    "fullstory.com",
    "amplitude.com",
    "mixpanel.com",
    "segment.io",
    "segment.com",
    "bugsnag.com",
    "rollbar.com",
};

const char* const kDefaultBlockedSubstrings[] = {
    "youtube.com/api/stats/ads",
    "youtube.com/pagead/",
    "youtube.com/ptracking",
    "connect.facebook.net/signals",
};

const char* const kTrackingParams[] = {
    "fbclid", "gclid", "dclid", "yclid", "msclkid",
    "mc_cid", "mc_eid", "igshid", "igsh", "si",
    "ref_src", "ref_url", "spm", "_ga", "_gl",
    "_hsenc", "_hsmi", "mkt_tok", "oly_anon_id", "oly_enc_id",
};

bool IsTrackingParam(const std::string& key_lower) {
  if (key_lower.rfind("utm_", 0) == 0) return true;
  for (const char* p : kTrackingParams) {
    if (key_lower == p) return true;
  }
  return false;
}

}  // namespace

AdblockEngine& AdblockEngine::Instance() {
  static AdblockEngine inst;
  return inst;
}

void AdblockEngine::AddDomainRule(const std::string& domain) {
  std::string d = util::ToLowerAscii(domain);
  while (!d.empty() && (d.front() == ' ' || d.front() == '.')) d.erase(d.begin());
  while (!d.empty() && (d.back() == ' ' || d.back() == '\r' || d.back() == '\n')) d.pop_back();
  if (d.empty()) return;
  // Safety guard: never block Twitch usher/gql or local endpoints
  if (d == "usher.ttvnw.net" || d == "gql.twitch.tv" || d == "twitch.tv" ||
      d == "youtube.com" || d == "kick.com" || d == "127.0.0.1" || d == "localhost") {
    return;
  }
  blocked_domains_.insert(d);
}

void AdblockEngine::Load() {
  std::lock_guard<std::mutex> lock(mu_);
  if (loaded_) return;
  loaded_ = true;

  for (const char* d : kDefaultBlockedDomains) {
    blocked_domains_.insert(d);
  }
  for (const char* sub : kDefaultBlockedSubstrings) {
    blocked_substrings_.push_back(sub);
  }

  const auto path = util::GetUserDataDir() / L"filters.txt";
  std::ifstream in(path);
  if (!in) return;
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '!' || line[0] == '#') continue;
    if (line.rfind("||", 0) == 0) {
      std::string body = line.substr(2);
      auto caret = body.find('^');
      if (caret != std::string::npos) body = body.substr(0, caret);
      if (body.find('/') == std::string::npos) {
        AddDomainRule(body);
      } else {
        blocked_substrings_.push_back(util::ToLowerAscii(body));
      }
    }
  }
}

bool AdblockEngine::ShouldBlock(const std::string& url,
                                const std::string& source_url) const {
  if (!SettingsStore::Instance().Get().enable_adblock) return false;
  if (url.rfind("zerg://", 0) == 0 || url.rfind("http://127.0.0.1", 0) == 0 ||
      url.rfind("data:", 0) == 0 || url.rfind("about:", 0) == 0 ||
      url.rfind("blob:", 0) == 0) {
    return false;
  }

  const std::string src_host = util::ExtractHost(source_url);
  if (!src_host.empty() && SettingsStore::Instance().IsWhitelistedHost(src_host)) {
    return false;
  }

  const std::string host = util::ExtractHost(url);
  if (host.empty()) return false;

  std::lock_guard<std::mutex> lock(mu_);
  // Check exact host and every parent domain suffix
  std::string cur = host;
  while (!cur.empty()) {
    if (blocked_domains_.find(cur) != blocked_domains_.end()) {
      return true;
    }
    const auto dot = cur.find('.');
    if (dot == std::string::npos) break;
    cur = cur.substr(dot + 1);
  }

  const std::string lower_url = util::ToLowerAscii(url);
  for (const auto& sub : blocked_substrings_) {
    if (lower_url.find(sub) != std::string::npos) {
      return true;
    }
  }
  return false;
}

std::string AdblockEngine::StripTrackingParams(const std::string& raw_url) {
  if (raw_url.rfind("http://", 0) != 0 && raw_url.rfind("https://", 0) != 0) {
    return raw_url;
  }
  const auto qpos = raw_url.find('?');
  if (qpos == std::string::npos) return raw_url;

  const auto hash_pos = raw_url.find('#', qpos);
  const std::string base = raw_url.substr(0, qpos);
  const std::string query =
      hash_pos == std::string::npos
          ? raw_url.substr(qpos + 1)
          : raw_url.substr(qpos + 1, hash_pos - qpos - 1);
  const std::string frag =
      hash_pos == std::string::npos ? "" : raw_url.substr(hash_pos);

  std::vector<std::string> kept;
  std::stringstream ss(query);
  std::string pair;
  bool removed_any = false;
  while (std::getline(ss, pair, '&')) {
    if (pair.empty()) continue;
    const auto eq = pair.find('=');
    const std::string k =
        util::ToLowerAscii(eq == std::string::npos ? pair : pair.substr(0, eq));
    if (IsTrackingParam(k)) {
      removed_any = true;
    } else {
      kept.push_back(pair);
    }
  }
  if (!removed_any) return raw_url;

  std::string out = base;
  if (!kept.empty()) {
    out += '?';
    for (size_t i = 0; i < kept.size(); ++i) {
      if (i > 0) out += '&';
      out += kept[i];
    }
  }
  out += frag;
  return out;
}

}  // namespace zerg
