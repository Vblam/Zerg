#pragma once

#include <string>

namespace zerg::scripts {

const char* GetSevenTvScript();
const char* GetTwitchAdblockScript();
const char* GetTwitchAutoClaimScript();
const char* GetYouTubeAdblockScript();
const char* GetSponsorBlockScript();
const char* GetYouTubeAutoQualityScript();
const char* GetYouTubeShortcutsFixScript();
const char* GetCookieDismisserScript();
const char* GetForceDarkApplyScript();
const char* GetForceDarkRemoveScript();
const char* GetVideoKeysScript();
const char* GetShiftScrollVolumeScript();
const char* GetAudioDetectScript();
const char* GetPipToggleScript();
const char* GetMiniCalculatorScript();
const char* GetScratchpadScript();
const char* GetToggleMuteMediaScript();
const char* GetCycleSpeedScript();
std::string BuildContextMenuScript(const std::string& search_engine);
std::string BuildTypingSfxScript(const std::string& pack, int volume);

}  // namespace zerg::scripts
