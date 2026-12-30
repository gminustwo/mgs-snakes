#include "settings.h"

#include "character_list.h"
#include "cheat_list.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "mods.h"
#include "runtime.h"

namespace rt::settings {
namespace {

Settings s_settings;
bool s_firstStart = false;  // no settings file yet: the first start's defaults (Android: the GPU's follow)
std::string s_path;  // empty: do not persist (automated runs)
const char* const kHotkeyNames[HkCount] = {"save_state", "load_state", "next_slot", "previous_slot", "toggle_textures",
                                           "log_marker", "camera"};

bool parseBool(const std::string& v) { return v == "1" || v == "true" || v == "on" || v == "yes"; }

// cheat_items= / cheat_weapons=: keys from cheat_list.h, comma-separated -> bit i for entry i
template <size_t N>
unsigned long long parseNames(const std::string& v, const cheats::Give (&list)[N]) {
    unsigned long long bits = 0;
    size_t at = 0;
    while (at <= v.size()) {
        size_t end = v.find_first_of(",+", at);  // (+ too: R2_SET lists)
        if (end == std::string::npos) end = v.size();
        const std::string name = v.substr(at, end - at);
        for (size_t i = 0; i < N; i++)
            if (name == list[i].key) bits |= 1ull << i;
        at = end + 1;
    }
    return bits;
}
template <size_t N>
std::string namesOf(unsigned long long bits, const cheats::Give (&list)[N]) {
    std::string s;
    for (size_t i = 0; i < N; i++)
        if (bits >> i & 1) s += (s.empty() ? "" : ",") + std::string(list[i].key);
    return s;
}

#ifndef _WIN32
std::string dmiField(const char* name) {
    std::string s;
    if (FILE* f = fopen((std::string("/sys/devices/virtual/dmi/id/") + name).c_str(), "r")) {
        char buf[64];
        if (fgets(buf, sizeof buf, f)) s = buf;
        fclose(f);
    }
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
    return s;
}
#endif

// A Steam Deck. Steam sets SteamDeck=1 for what it starts (Game Mode, or a Steam shortcut in
// Desktop Mode), but not for a start from the desktop (Dolphin, a terminal): the user's first
// start was one, so it got the desktop defaults (4:3 in a window). The DMI names say it either
// way: Valve's Jupiter (LCD) and Galileo (OLED).
bool steamDeck() {
    if (const char* deck = getenv("SteamDeck"); deck && !strcmp(deck, "1")) return true;
#ifdef _WIN32
    return false;
#else
    if (dmiField("sys_vendor") != "Valve") return false;
    const std::string product = dmiField("product_name");
    return product == "Jupiter" || product == "Galileo";
#endif
}

// settings.ini's names for Settings::dlss
const char* const kDlssKeys[kDlssModes] = {"off", "dlaa", "quality", "balanced", "performance", "ultra_performance"};

void set(const std::string& key, const std::string& value) {
    Settings& s = s_settings;
    const int n = atoi(value.c_str());
    if (key == "launcher") s.launcher = parseBool(value);
    // (an "fd:<n>" path - an Android document's descriptor - meant something only in the run that
    // opened it: never kept; the app remembers the documents themselves)
    else if (key == "disc_path") s.discPath = value.rfind("fd:", 0) == 0 ? std::string() : value;
    else if (key == "disc2_path") s.disc2Path = value.rfind("fd:", 0) == 0 ? std::string() : value;
    else if (key == "fullscreen") s.fullscreen = parseBool(value);
    else if (key == "resolution") { if (n >= 0 && n < int(Resolution::Count)) s.resolution = Resolution(n); }
    else if (key == "msaa") s.msaa = n >= 4 ? 4 : 1;
    else if (key == "dlss") {
        s.dlss = 0;
        for (int i = 1; i < kDlssModes; i++)
            if (value == kDlssKeys[i]) s.dlss = i;
    }
    else if (key == "anisotropy") s.anisotropy = n >= 16 ? 16 : n >= 8 ? 8 : n >= 4 ? 4 : n >= 2 ? 2 : 1;
    else if (key == "aspect") {
        if (n >= 0 && n < int(Aspect::Count)) s.aspect = Aspect(n);
    }
    else if (key == "fps") { for (int f : kFpsChoices) if (f == n) s.fps = n; }
    else if (key == "show_fps") s.showFps = parseBool(value);
    else if (key == "show_game_time" || key == "show_input") {
        int& place = key == "show_input" ? s.inputDisplay : s.gameTime;
        for (int i = 0; i < kOverlayPlaceCount; i++)
            if (value == kOverlayPlaceNames[i]) place = i;
    }
    else if (key == "skip_credits") s.skipCredits = parseBool(value);
    else if (key == "skip_mission_log") s.skipMissionLog = parseBool(value);
    else if (key == "fps_mode") s.fpsMode = value == "2" ? 2 : parseBool(value) ? 1 : 0;
    else if (key == "fps_controls") s.fpsShooter = value != "game";
    else if (key == "shoulder_distance") s.shoulderDistance = std::clamp(atoi(value.c_str()), 40, 400);
    else if (key == "fps_body") s.fpsBody = parseBool(value);
    else if (key == "fps_reticle") s.fpsReticle = value == "aiming" ? 1 : value == "off" ? 2 : 0;
    else if (key == "first_person_toggle") s.firstPersonToggle = parseBool(value);
    // auto / on / off (1.1.1 wrote 0 or 1: its 0 was everyone's default, so it reads as auto)
    else if (key == "vsync") s.vsync = value == "on" || value == "1" ? 1 : value == "off" ? 0 : -1;
    else if (key == "pause_in_menu") s.pauseInMenu = parseBool(value);
    else if (key == "confine_mouse") s.confineMouse = parseBool(value);
    else if (key == "rumble_strength") s.rumble = std::clamp(atoi(value.c_str()), 0, 200);
    else if (key == "ubershaders") s.ubershaders = parseBool(value);
    else if (key == "precompile_shaders") s.precompileShaders = parseBool(value);
    else if (key == "full_cpu_speed") s.fullCpuSpeed = parseBool(value);
    else if (key == "hud_edges") s.hudEdges = parseBool(value);
    else if (key == "no_letterbox") s.noLetterbox = value == "2" || value == "fill" ? 2 : parseBool(value) ? 1 : 0;
    else if (key == "crawl_shade") s.crawlShade = parseBool(value);
    else if (key == "controller_port") s.controllerPort = std::clamp(n, 1, 4);  // (R2_SET; never written)
    else if (key == "start_disc") {}  // (retired: with both discs the game has them as one)
    else if (key == "language") {
        for (int i = 0; i < kLanguageCount; i++)
            if (value == kLanguageNames[i]) s.language = i;
    }
    else if (key == "play_as") {
        for (int i = 0; i < chars::kCount; i++)
            if (value == chars::kList[i].key) s.playAs = i;
    }
    else if (key == "mgs2_path") s.mgs2Path = value;
    else if (key == "mgs3_path") s.mgs3Path = value;
    else if (key == "mantis_card") {
        for (int i = 0; i < kMantisCardCount; i++)
            if (value == kMantisCardNames[i]) s.mantisCard = i - 1;
    }
    else if (key == "mantis_saves") {
        for (int i = 0; i < 3; i++)
            if (value == kMantisSavesNames[i]) s.mantisSaves = i - 1;
    }
    else if (key == "button_layout") s.buttonLayout = value == "gamecube" ? 1 : 0;
    else if (key == "lower_weapon") s.lowerWeapon = value == "off" ? 0 : value == "r3" ? 2 : value == "both" ? 3 : 1;
    else if (key == "keyboard_layout") s.keyboardLayout = value == "gamecube" ? 2 : value == "mc_a" ? 1 : 0;
    else if (key == "mouse_speed") s.mouseSpeed = std::clamp(n, 25, 400);
    else if (key == "mouse_raw") s.mouseRaw = parseBool(value);
    else if (key == "aim_mouse") s.aimMouse = parseBool(value);
    else if (key.rfind("pad_", 0) == 0) {
        for (int i = 0; i < kPadActionCount; i++)
            if (key.compare(4, std::string::npos, kPadActionKeys[i]) == 0) s.padBinds[size_t(i)] = value;
    } else if (key.rfind("kbm_", 0) == 0) {
        for (int i = 0; i < kKbmActionCount; i++)
            if (key.compare(4, std::string::npos, kKbmActionKeys[i]) == 0) s.kbmBinds[size_t(i)] = value;
    }
    else if (key == "trigger_quick") s.triggerQuick = parseBool(value);
    else if (key == "tile_menus") s.tileMenus = parseBool(value);
    else if (key == "game_dither") s.gameDither = parseBool(value);
    else if (key == "crt_gamma") s.crtGamma = std::clamp(n, 0, 200);
    else if (key == "hdr") s.hdr = parseBool(value);
    else if (key == "hdr_peak") s.hdrPeak = n <= 0 ? 0 : std::clamp(n, 400, 4000);
    else if (key == "hdr_paper") s.hdrPaper = n <= 0 ? 0 : std::clamp(n, 80, 500);
    else if (key == "color_correction") s.crtGamma = parseBool(value) ? 100 : 0;  // (its first form: on / off)
    else if (key == "volume") s.volume = n < 0 ? 0 : n > 100 ? 100 : n;
    else if (key == "background_audio") s.backgroundAudio = parseBool(value);
    else if (key == "check_updates") s.checkUpdates = parseBool(value);
    else if (key == "discord_presence") s.discordPresence = parseBool(value);
    else if (key == "coop_name") s.coopName = value.empty() ? "Snake" : value.substr(0, 16);
    else if (key == "coop_listed") s.coopListed = parseBool(value);
    else if (key == "coop_direct") s.coopDirect = parseBool(value);
    else if (key == "speakers") {
        for (int i = 0; i < int(Speakers::Count); i++)
            if (value == speakersName(Speakers(i))) s.speakers = Speakers(i);
    }
    else if (key == "skip_logos") s.skipLogos = parseBool(value);
    else if (key == "auto_suspend") s.autoSuspend = parseBool(value);
    else if (key == "match_refresh") s.matchRefresh = parseBool(value);
    else if (key == "home_shortcuts") s.homeShortcuts = parseBool(value);
    else if (key == "follow_game_mode") s.followGameMode = parseBool(value);
    else if (key == "cool_down") s.coolDown = parseBool(value);
    else if (key == "phone_gyro") s.phoneGyro = parseBool(value);
    else if (key == "touch_context") s.touchContext = parseBool(value);
    else if (key == "touch_fp_toggle") s.touchFpToggle = parseBool(value);
    else if (key == "touch_swipe") s.touchSwipe = parseBool(value);
    else if (key == "fast_disc") s.fastDisc = parseBool(value);
    else if (key == "skip_cutscenes") {}  // (retired: the game skips its own cutscenes on Start)
    else if (key == "invincible") s.invincible = parseBool(value);
    else if (key == "pass_torture") s.passTorture = parseBool(value);
    else if (key == "infinite_ammo") s.infiniteAmmo = parseBool(value);
    else if (key == "infinite_o2") s.infiniteO2 = parseBool(value);
    else if (key == "infinite_grip") s.infiniteGrip = parseBool(value);
    else if (key == "no_reload") s.noReload = parseBool(value);
    else if (key == "stealth_suit") s.stealthSuit = parseBool(value);
    else if (key == "bandana") s.bandana = parseBool(value);
    else if (key == "cheat_items") s.cheatItems = parseNames(value, cheats::kItems);
    else if (key == "cheat_weapons") s.cheatWeapons = unsigned(parseNames(value, cheats::kWeapons));
    else if (key == "pal_key") {
        for (int i = 0; i < 5; i++)
            if (value == cheats::kPalKeyNames[i]) s.palKey = i - 1;
    }
    else if (key == "max_grip") s.maxGrip = parseBool(value);
    else if (key == "radar_alert") s.radarAlert = parseBool(value);
    else if (key == "rank_low_time") s.rankLowTime = parseBool(value);
    else if (key == "rank_no_saves") s.rankNoSaves = parseBool(value);
    else if (key == "rank_no_continues") s.rankNoContinues = parseBool(value);
    else if (key == "rank_999_kills") s.rank999Kills = parseBool(value);
    else if (key == "rank_no_rations") s.rankNoRations = parseBool(value);
    else if (key == "achievements") s.achievements = parseBool(value);
    else if (key == "ra_user") s.raUser = value;
    else if (key == "ra_token") s.raToken = value;
    else if (key == "ra_notifications") s.raNotifications = parseBool(value);
    else if (key == "ra_encore") s.raEncore = parseBool(value);
    else if (key == "custom_textures") s.customTextures = parseBool(value);
    else if (key == "prefetch_textures") s.prefetchTextures = parseBool(value);
    else if (key == "textures_folder") s.texturesFolder = value;
    else if (key == "mods_off") s.modsOff = value;
    else if (key == "button_prompts") {
        for (int i = 0; i < int(ButtonPrompts::Count); i++)
            if (value == buttonPromptsName(ButtonPrompts(i))) s.buttonPrompts = ButtonPrompts(i);
    } else if (key == "stick_deadzone") s.stickDeadzone = std::clamp(n, 0, 50);
    else if (key == "stick_sensitivity") s.stickSensitivity = std::clamp(n, 25, 200);
    else if (key == "cstick_deadzone") s.cStickDeadzone = std::clamp(n, 0, 50);
    else if (key == "cstick_sensitivity") s.cStickSensitivity = std::clamp(n, 25, 200);
    else if (key == "stick_curve") {
        for (int i = 0; i < int(StickCurve::Count); i++)
            if (value == stickCurveName(StickCurve(i))) s.stickCurve = StickCurve(i);
    }
    else if (key == "xbox_buttons")  // (before button_prompts: on = Xbox or, now, PlayStation)
        s.buttonPrompts = parseBool(value) ? ButtonPrompts::Auto : ButtonPrompts::GameCube;
    else if (key == "gyro") { if (n >= 0 && n < int(GyroMode::Count)) s.gyroMode = GyroMode(n); }
    else if (key == "gyro_button") s.gyroButton = value;
    else if (key == "bumper_clicks") {}  // (the triggers' clicks on LB / RB: removed, they stay on the triggers)
    else if (key == "gyro_speed_x") s.gyroSpeedX = std::clamp(n, kGyroSpeedMin, kGyroSpeedMax);
    else if (key == "gyro_speed_y") s.gyroSpeedY = std::clamp(n, kGyroSpeedMin, kGyroSpeedMax);
    else if (key == "gyro_invert_y") s.gyroInvertY = parseBool(value);
    else if (key == "touch_controls") s.touchControls = parseBool(value);
    else if (key == "touch_size") s.touchSize = std::clamp(n, 60, 160);
    else if (key == "touch_opacity") s.touchOpacity = std::clamp(n, 20, 100);
    else if (key == "touch_halves") s.touchHalves = parseBool(value);
    else if (key == "touch_layout") s.touchLayout = value;
    else if (key == "invert_y") s.invertY = parseBool(value);
    else if (key == "diagonal_run") s.diagonalRun = parseBool(value);
    else if (key == "state_slot") s.stateSlot = n < 1 ? 1 : n > 8 ? 8 : n;
    else {
        for (int a = 0; a < HkCount; a++) {
            const std::string base = std::string("hotkey_") + kHotkeyNames[a];
            if (key == base + "_pad") return void(s.hotkeyPad[a] = value);
            if (key == base + "_keys") return void(s.hotkeyKeys[a] = value);
        }
        logf("config", "unknown setting '%s'", key.c_str());
    }
}

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    return s.substr(i);
}

void parseLine(const std::string& line) {
    const std::string l = trim(line);
    if (l.empty() || l[0] == '#' || l[0] == ';' || l[0] == '[') return;
    const size_t eq = l.find('=');
    if (eq == std::string::npos) return;
    set(trim(l.substr(0, eq)), trim(l.substr(eq + 1)));
}

}  // namespace

Settings& get() { return s_settings; }
bool firstStart() { return s_firstStart; }

void load() {
    const bool automated = envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS") || getenv("R2_INPUT");
    if (automated) {
        s_settings.fastDisc = false;     // input scripts are timed for the drive's speed
        s_settings.ubershaders = false;  // (their tests and shader cache were made without)
    }
    if (const std::string note = mods::userDirNote(); !note.empty()) logf("config", "%s", note.c_str());
    if (!automated) {
        if (const std::string dir = mods::userDir(); !dir.empty()) s_path = dir + "settings.ini";
    }
    if (!s_path.empty()) {
        if (FILE* f = fopen(s_path.c_str(), "r")) {
            char buf[4096];  // (textures_folder holds a path)
            while (fgets(buf, sizeof buf, f)) parseLine(buf);
            fclose(f);
            logf("config", "settings from %s", s_path.c_str());
        } else if (steamDeck()) {
            // the first start on a Steam Deck: fullscreen, the picture as wide as its 16:10
            // screen, and texture packs read from the SSD when used rather than all prefetched:
            // the Deck's 16 GB are shared with the GPU, which keeps up to 4 GB of replacement
            // textures itself, and prefetching the user's 6 GB pack made the process hold ~7 GiB
            // more (on the PC) - most of the memory Steam and the system leave. DDS packs load on
            // Aurora's workers in time anyway (on the PC one load pending in 526 Hoth samples).
            s_settings.fullscreen = true;
            s_settings.aspect = Aspect::Window;
            s_settings.prefetchTextures = false;
            s_settings.ubershaders = false;  // (a faster start: they take long to compile there)
            logf("config", "first start on a Steam Deck: fullscreen, aspect of the screen, no texture prefetch, no ubershaders");
        } else {
#ifdef __ANDROID__
            // the first start on Android: the picture as wide as the screen (wider phones get
            // 21:9 and bars), rendered at 960 lines rather than the screen's own (a phone's GPU)
            s_settings.fullscreen = true;
            s_settings.aspect = Aspect::Window;
            s_settings.resolution = Resolution::X2;
            s_settings.ubershaders = false;
            s_firstStart = true;  // (the GPU's recommendation follows: gx_bridge.cpp)
            logf("config", "first start on Android: aspect of the screen, 960p");
#endif
        }
    }
    // R2_SET="fps=120;aspect=1": overrides, e.g. for test runs
    if (const char* o = getenv("R2_SET")) {
        std::string all = o;
        size_t start = 0;
        while (start <= all.size()) {
            const size_t end = all.find(';', start);
            parseLine(all.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos) break;
            start = end + 1;
        }
    }
    // RecompLauncher's Big Picture mode (a TV, a controller): fullscreen for this session, the
    // player's own window setting kept
    if (const char* mode = getenv("RECOMPLAUNCHER_MODE"); mode && !strcmp(mode, "bigpicture") && !s_settings.fullscreen) {
        s_settings.fullscreenSession = true;
        logf("config", "started from RecompLauncher's Big Picture mode: fullscreen for this session (the setting stays windowed)");
    }
    logf("config", "settings: %s", summary().c_str());
}

// every setting on one line, for the session log
std::string summary() {
    const Settings& s = s_settings;
    int ownKeys = 0;
    for (const auto& k : s.kbmBinds) ownKeys += k.empty() ? 0 : 1;
    int ownButtons = 0;
    for (const auto& k : s.padBinds) ownButtons += k.empty() ? 0 : 1;
    char b[4096];
    snprintf(b, sizeof b,
             "disc_path=%s disc2_path=%s launcher=%d check_updates=%d discord_presence=%d fullscreen=%d resolution=%s msaa=%d dlss=%s anisotropy=%d aspect=%s fps=%d ubershaders=%d precompile_shaders=%d full_cpu_speed=%d hud_edges=%d tile_menus=%d game_dither=%d crt_gamma=%d hdr=%d hdr_peak=%d hdr_paper=%d "
             "show_fps=%d show_game_time=%s show_input=%s skip_credits=%d skip_mission_log=%d fps_mode=%d fps_controls=%s shoulder_distance=%d fps_body=%d fps_reticle=%s first_person_toggle=%d vsync=%s pause_in_menu=%d confine_mouse=%d volume=%d background_audio=%d speakers=%s no_letterbox=%d crawl_shade=%d language=%s play_as=%s controller_port=%d mantis_card=%s mantis_saves=%s skip_logos=%d fast_disc=%d invincible=%d pass_torture=%d "
             "infinite_ammo=%d infinite_o2=%d infinite_grip=%d no_reload=%d stealth_suit=%d bandana=%d custom_textures=%d prefetch_textures=%d "
             "textures_folder=%s button_layout=%s keyboard_layout=%s lower_weapon=%s mouse_speed=%d mouse_raw=%d aim_mouse=%d kbm_own=%d pad_own=%d trigger_quick=%d button_prompts=%s stick_deadzone=%d stick_sensitivity=%d stick_curve=%s cstick_deadzone=%d cstick_sensitivity=%d invert_y=%d diagonal_run=%d rumble_strength=%d gyro=%s gyro_button=%s gyro_speed=%d/%d gyro_invert_y=%d touch_controls=%d touch_size=%d touch_opacity=%d touch_layout=%s state_slot=%d achievements=%d ra_account=%s ra_notifications=%d ra_encore=%d",
             s.discPath.empty() ? "-" : s.discPath.c_str(), s.disc2Path.empty() ? "-" : s.disc2Path.c_str(), s.launcher, s.checkUpdates, s.discordPresence, s.fullscreen, resolutionName(s.resolution), s.msaa, kDlssKeys[std::clamp(s.dlss, 0, kDlssModes - 1)], s.anisotropy, aspectName(s.aspect), s.fps, s.ubershaders, s.precompileShaders, s.fullCpuSpeed, s.hudEdges,
             s.tileMenus, s.gameDither, s.crtGamma, s.hdr, s.hdrPeak, s.hdrPaper, s.showFps, kOverlayPlaceNames[std::clamp(s.gameTime, 0, kOverlayPlaceCount - 1)],
             kOverlayPlaceNames[std::clamp(s.inputDisplay, 0, kOverlayPlaceCount - 1)], s.skipCredits, s.skipMissionLog, s.fpsMode, s.fpsShooter ? "shooter" : "game", s.shoulderDistance, s.fpsBody, kReticleNames[std::clamp(s.fpsReticle, 0, 2)], s.firstPersonToggle, s.vsync < 0 ? "auto" : s.vsync ? "on" : "off", s.pauseInMenu, s.confineMouse, s.volume, s.backgroundAudio, speakersName(s.speakers), s.noLetterbox, s.crawlShade,
             kLanguageNames[std::clamp(s.language, 0, kLanguageCount - 1)], chars::kList[std::clamp(s.playAs, 0, chars::kCount - 1)].key, s.controllerPort,
             kMantisCardNames[std::clamp(s.mantisCard, -1, kMantisCardCount - 2) + 1], kMantisSavesNames[std::clamp(s.mantisSaves, -1, 1) + 1], s.skipLogos,
             s.fastDisc, s.invincible, s.passTorture, s.infiniteAmmo, s.infiniteO2, s.infiniteGrip, s.noReload, s.stealthSuit, s.bandana,
             s.customTextures,
             s.prefetchTextures, s.texturesFolder.empty() ? "-" : s.texturesFolder.c_str(), s.buttonLayout ? "gamecube" : "mgs2",
             keyboardLayoutName(s.keyboardLayout), lowerWeaponName(s.lowerWeapon), s.mouseSpeed, s.mouseRaw, s.aimMouse, ownKeys, ownButtons, s.triggerQuick, buttonPromptsName(s.buttonPrompts), s.stickDeadzone, s.stickSensitivity, stickCurveName(s.stickCurve), s.cStickDeadzone, s.cStickSensitivity, s.invertY, s.diagonalRun, s.rumble, gyroModeName(s.gyroMode),
             s.gyroButton.c_str(), s.gyroSpeedX, s.gyroSpeedY, s.gyroInvertY, s.touchControls, s.touchSize, s.touchOpacity,
             s.touchLayout.empty() ? "default" : "arranged", s.stateSlot, s.achievements, s.raUser.empty() ? "-" : "set",  // (no account name: players attach the log)
             s.raNotifications, s.raEncore);
    // Dolphin's codes, built in
    char c[256];
    snprintf(c, sizeof c,
             " pal_key=%s max_grip=%d radar_alert=%d rank_low_time=%d rank_no_saves=%d rank_no_continues=%d "
             "rank_999_kills=%d rank_no_rations=%d",
             cheats::kPalKeyNames[std::clamp(s.palKey, -1, 3) + 1], s.maxGrip, s.radarAlert, s.rankLowTime, s.rankNoSaves,
             s.rankNoContinues, s.rank999Kills, s.rankNoRations);
    const std::string items = namesOf(s.cheatItems, cheats::kItems), weapons = namesOf(s.cheatWeapons, cheats::kWeapons);
    return std::string(b) + " cheat_items=" + (items.empty() ? "-" : items) + " cheat_weapons=" +
           (weapons.empty() ? "-" : weapons) + c + " mods_off=" + (s.modsOff.empty() ? "-" : s.modsOff);
}

bool save() {
    logf("config", "settings changed: %s", summary().c_str());
    if (s_path.empty()) return false;
    const Settings& s = s_settings;
    FILE* f = fopen(s_path.c_str(), "w");
    if (!f) {
        logf("config", "cannot write %s", s_path.c_str());
        return false;
    }
    fprintf(f, "# Twin Snakes Recomp settings (also editable in game: F1 or the controller's Back/Select button)\n");
    fprintf(f, "# your Twin Snakes disc 1 image (chosen in the launcher); empty: one next to Twin Snakes Recomp, else it asks\n");
    const auto kept = [](const std::string& p) { return p.rfind("fd:", 0) == 0 ? std::string() : p; };
    fprintf(f, "disc_path=%s\n", kept(s.discPath).c_str());
    fprintf(f, "# your disc 2 image (chosen in the launcher; any folder); empty: the one next to disc 1\n");
    fprintf(f, "disc2_path=%s\n", kept(s.disc2Path).c_str());
    fprintf(f, "# the launcher (these settings before the game starts); 0: straight into the game\n");
    fprintf(f, "launcher=%d\n", s.launcher);
    fprintf(f, "fullscreen=%d\n", s.fullscreen);
    fprintf(f, "# 0 window size, 1 480p, 2 960p, 3 1440p, 4 2160p (4K)\n");
    fprintf(f, "resolution=%d\n", int(s.resolution));
    fprintf(f, "# multisample anti-aliasing: 1 off, 4 (4x); from the next start\n");
    fprintf(f, "msaa=%d\n", s.msaa);
    fprintf(f, "# NVIDIA DLSS (RTX cards, Direct3D 12), in place of multisampling: off, dlaa, quality, balanced, performance,\n"
               "# ultra_performance\n");
    fprintf(f, "dlss=%s\n", kDlssKeys[std::clamp(s.dlss, 0, kDlssModes - 1)]);
    fprintf(f, "# anisotropic filtering forced on: 1 off (the game's own), 2, 4, 8, 16\n");
    fprintf(f, "anisotropy=%d\n", s.anisotropy);
    fprintf(f, "# 0 4:3, 1 16:9, 2 16:10, 3 21:9, 4 32:9, 6 48:9 (three screens), 5 match the window (at most 48:9)\n");
    fprintf(f, "aspect=%d\n", int(s.aspect));
    fprintf(f, "fps=%d\n", s.fps);
    fprintf(f, "show_fps=%d\n", s.showFps);
    fprintf(f, "# the game's own play time / the controls as the game gets them, over the game: off, top_right, top_center,\n"
               "# top_left, bottom_left, bottom_center, bottom_right\n");
    fprintf(f, "show_game_time=%s\n", kOverlayPlaceNames[std::clamp(s.gameTime, 0, kOverlayPlaceCount - 1)]);
    fprintf(f, "show_input=%s\n", kOverlayPlaceNames[std::clamp(s.inputDisplay, 0, kOverlayPlaceCount - 1)]);
    fprintf(f, "# 1: the staff roll at the end of the game is skipped (the scenes after it still play)\n");
    fprintf(f, "skip_credits=%d\n", s.skipCredits);
    fprintf(f, "# 1: after a save loads, the question \"Read Mission Log?\" is answered NO for you\n");
    fprintf(f, "skip_mission_log=%d\n", s.skipMissionLog);
    fprintf(f, "# 1: first-person mode - in play the camera is Snake's eyes, the right stick or the mouse looks around;\n");
    fprintf(f, "# 2: the same over his shoulder (third person); 0: the game's own camera\n");
    fprintf(f, "fps_mode=%d\n", s.fpsMode);
    fprintf(f, "# its controls on a controller: shooter (L2 raises the weapon, R2 fires, L1 items, R1 weapons, R3 the game's\n");
    fprintf(f, "# first-person view) or game (the usual ones)\n");
    fprintf(f, "fps_controls=%s\n", s.fpsShooter ? "shooter" : "game");
    fprintf(f, "# over the shoulder: how far behind Snake the view sits, in centimeters (40-400)\n");
    fprintf(f, "shoulder_distance=%d\n", s.shoulderDistance);
    fprintf(f, "# 1: Snake's body in view in first-person mode (his arms and head can cross the view); 0: none of him, as the game's first-person view\n");
    fprintf(f, "fps_body=%d\n", s.fpsBody);
    fprintf(f, "# ... the dot where he looks and shoots: always, aiming (only with a weapon raised), off\n");
    fprintf(f, "fps_reticle=%s\n", kReticleNames[std::clamp(s.fpsReticle, 0, 2)]);
    fprintf(f, "# the first-person view button switches the view on and off (1) or shows it while it is held (0)\n");
    fprintf(f, "first_person_toggle=%d\n", s.firstPersonToggle);
    fprintf(f, "# V-Sync: frames wait for the display's refresh (0: shown as soon as they are ready)\n");
    fprintf(f, "# V-Sync: auto (on where a laptop shows its dedicated graphics chip's frames through the other), on or off\n");
    fprintf(f, "vsync=%s\n", s.vsync < 0 ? "auto" : s.vsync ? "on" : "off");
    fprintf(f, "# the game holds still while this menu is open in play\n");
    fprintf(f, "pause_in_menu=%d\n", s.pauseInMenu);
    fprintf(f, "# keep the mouse inside the window in play with the keyboard and mouse: 1 on, 0 off\n");
    fprintf(f, "confine_mouse=%d\n", s.confineMouse);
    fprintf(f, "# a generic shader draws objects whose own shader is still compiling (no pop-in)\n");
    fprintf(f, "ubershaders=%d\n", s.ubershaders);
    fprintf(f, "# every shader this PC has seen compiled before the game starts (0: start at once, shaders compile in play)\n");
    fprintf(f, "precompile_shaders=%d\n", s.precompileShaders);
    fprintf(f, "# SteamOS: the CPU at full speed while the game runs (the governor \"performance\")\n");
    fprintf(f, "full_cpu_speed=%d\n", s.fullCpuSpeed);
    fprintf(f, "hud_edges=%d\n", s.hudEdges);
    fprintf(f, "# cutscenes and event cameras without the black bars above and below (1)\n");
    fprintf(f, "# cutscenes' black bars: 0 kept, 1 left out (the whole picture), 2 fill the widescreen (zoomed, the sides opened up)\n");
    fprintf(f, "no_letterbox=%d\n", s.noLetterbox);
    fprintf(f, "# the dark ring of the crawl view (first person in a duct or under a wall); 0: left out\n");
    fprintf(f, "crawl_shade=%d\n", s.crawlShade);
    fprintf(f, "# what Psycho Mantis finds on the memory card: card (as it is), melee, sunshine, windwaker, eternaldarkness, all, none\n");
    fprintf(f, "mantis_card=%s\n", kMantisCardNames[std::clamp(s.mantisCard, -1, kMantisCardCount - 2) + 1]);
    fprintf(f, "# the saves he counts: game (as played), few (8 or fewer), many (more than 8)\n");
    fprintf(f, "mantis_saves=%s\n", kMantisSavesNames[std::clamp(s.mantisSaves, -1, 1) + 1]);
    fprintf(f, "# a controller's buttons: mgs2 (as in Metal Gear Solid 2, Master Collection) or gamecube (as bound)\n");
    fprintf(f, "button_layout=%s\n", s.buttonLayout ? "gamecube" : "mgs2");
    fprintf(f, "# the keyboard and mouse: mc_b / mc_a (Metal Gear Solid 2 Master Collection's layout B / A) or gamecube (as bound)\n");
    fprintf(f, "keyboard_layout=%s\n", keyboardLayoutName(s.keyboardLayout));
    fprintf(f, "# first-person mouse look speed, percent\n");
    fprintf(f, "mouse_speed=%d\n", s.mouseSpeed);
    fprintf(f, "# 1: the mouse turns the first-person view directly (no top speed); 0: through the game's stick\n");
    fprintf(f, "mouse_raw=%d\n", s.mouseRaw);
    fprintf(f, "# the right mouse button aims and the left click fires (punches without aiming), as in MGS V\n");
    fprintf(f, "aim_mouse=%d\n", s.aimMouse);
    fprintf(f, "# keyboard and mouse: your own keys for the Master Collection layouts' actions (empty: the layout's;\n");
    fprintf(f, "# SDL's key names, Mouse Left / Right / Middle / X1 / X2, two with a comma, none for nothing)\n");
    for (int i = 0; i < kKbmActionCount; i++) fprintf(f, "kbm_%s=%s\n", kKbmActionKeys[i], s.kbmBinds[size_t(i)].c_str());
    fprintf(f, "# controller: your own buttons for the MGS2 layout's actions (empty: the layout's; SDL's button\n");
    fprintf(f, "# names - a b x y as south east west north, leftshoulder, back, start, dpup, ... - two with a comma, none)\n");
    for (int i = 0; i < kPadActionCount; i++) fprintf(f, "pad_%s=%s\n", kPadActionKeys[i], s.padBinds[size_t(i)].c_str());
    fprintf(f, "# 1: a short pull of a trigger quick-changes the item / weapon, a held one opens the window (its click is not passed on in play); 0: a full pull clicks, as on the GameCube\n");
    fprintf(f, "trigger_quick=%d\n", s.triggerQuick);
    fprintf(f, "# a drawn weapon put down without firing by a stick click (the Master Collection's L3): off, l3, r3, both\n");
    fprintf(f, "lower_weapon=%s\n", lowerWeaponName(s.lowerWeapon));
    fprintf(f, "tile_menus=%d\n", s.tileMenus);
    fprintf(f, "# the game's own dither pattern (made for 640x480: a grid at higher resolutions)\n");
    fprintf(f, "game_dither=%d\n", s.gameDither);
    fprintf(f, "# CRT gamma correction, percent: gamma and colors closer to a CRT TV's; 100 the full filter, 0 off, up to 200\n");
    fprintf(f, "crt_gamma=%d\n", s.crtGamma);
    fprintf(f, "# HDR output (Windows, a display in HDR mode): highlights and paper white in nits, 0 = the display's\n");
    fprintf(f, "hdr=%d\n", s.hdr);
    fprintf(f, "hdr_peak=%d\n", s.hdrPeak);
    fprintf(f, "hdr_paper=%d\n", s.hdrPaper);
    fprintf(f, "# master volume 0..100\n");
    fprintf(f, "volume=%d\n", s.volume);
    fprintf(f, "background_audio=%d\n", s.backgroundAudio);
    fprintf(f, "# ask GitHub for a newer release at start (the menu offers to install it)\n");
    fprintf(f, "check_updates=%d\n", s.checkUpdates);
    fprintf(f, "# the game's text and subtitles: game (the disc's own), english, french, german, italian, spanish or japanese\n");
    fprintf(f, "language=%s\n", kLanguageNames[std::clamp(s.language, 0, kLanguageCount - 1)]);
    fprintf(f, "# play as another character, with Snake's moves (from the next area): snake");
    for (int i = 1; i < chars::kCount; i++) fprintf(f, ", %s", chars::kList[i].key);
    fprintf(f, "\n");
    fprintf(f, "play_as=%s\n", chars::kList[std::clamp(s.playAs, 0, chars::kCount - 1)].key);
    fprintf(f, "# your copies of Metal Gear Solid 2 and 3, for their characters: a PlayStation 2 disc image (.iso), or the Master\n");
    fprintf(f, "# Collection's folder; empty: looked for in Steam's libraries and in this folder's \"characters\"\n");
    fprintf(f, "mgs2_path=%s\n", s.mgs2Path.c_str());
    fprintf(f, "mgs3_path=%s\n", s.mgs3Path.c_str());
    fprintf(f, "# Discord Rich Presence: your Discord profile shows where Snake is (through the Discord app on this PC)\n");
    fprintf(f, "discord_presence=%d\n", s.discordPresence);
    fprintf(f, "# online co-op: the name your partner sees, a hosted game in the list of open games, and a direct connection\n");
    fprintf(f, "# (0: through a relay; 1: faster, and the two of you learn each other's internet address)\n");
    fprintf(f, "coop_name=%s\n", s.coopName.c_str());
    fprintf(f, "coop_listed=%d\n", s.coopListed);
    fprintf(f, "coop_direct=%d\n", s.coopDirect);
    fprintf(f, "# auto (the system's speaker setup), stereo (Pro Logic II matrix-encoded), 5.1 or 7.1\n");
    fprintf(f, "speakers=%s\n", speakersName(s.speakers));
    fprintf(f, "# start on the title screen (the logos and the intro movie skipped)\n");
    fprintf(f, "skip_logos=%d\n", s.skipLogos);
    fprintf(f, "auto_suspend=%d\n", s.autoSuspend);
    fprintf(f, "match_refresh=%d\nhome_shortcuts=%d\nfollow_game_mode=%d\ncool_down=%d\nphone_gyro=%d\ntouch_context=%d\ntouch_fp_toggle=%d\ntouch_swipe=%d\n", s.matchRefresh,
            s.homeShortcuts, s.followGameMode, s.coolDown, s.phoneGyro, s.touchContext, s.touchFpToggle, s.touchSwipe);
    fprintf(f, "# disc reads at SSD speed rather than the GameCube drive's 3 MB/s (shorter loading)\n");
    fprintf(f, "fast_disc=%d\n", s.fastDisc);
    fprintf(f, "# cheats: Snake's life kept full, every weapon's ammo kept at its most, the O2 gauge kept full\n");
    fprintf(f, "invincible=%d\n", s.invincible);
    fprintf(f, "# Ocelot's torture: Snake's life kept full in cutscene and event stages too (he holds out)\n");
    fprintf(f, "pass_torture=%d\n", s.passTorture);
    fprintf(f, "infinite_ammo=%d\n", s.infiniteAmmo);
    fprintf(f, "infinite_o2=%d\n", s.infiniteO2);
    fprintf(f, "# grip time that does not run down, magazines that stay full, the stealth suit and the bandana given\n");
    fprintf(f, "infinite_grip=%d\n", s.infiniteGrip);
    fprintf(f, "no_reload=%d\n", s.noReload);
    fprintf(f, "stealth_suit=%d\n", s.stealthSuit);
    fprintf(f, "bandana=%d\n", s.bandana);
    fprintf(f, "# Dolphin's codes for this game, built in: items and weapons given (comma-separated keys:\n");
    fprintf(f, "# items %s;\n", namesOf(~0ull, cheats::kItems).c_str());
    fprintf(f, "# weapons %s)\n", namesOf(~0ull, cheats::kWeapons).c_str());
    fprintf(f, "cheat_items=%s\n", namesOf(s.cheatItems, cheats::kItems).c_str());
    fprintf(f, "cheat_weapons=%s\n", namesOf(s.cheatWeapons, cheats::kWeapons).c_str());
    fprintf(f, "# the PAL key's form held: game (as the game has it), none, warm, cold or hot\n");
    fprintf(f, "pal_key=%s\n", cheats::kPalKeyNames[std::clamp(s.palKey, -1, 3) + 1]);
    fprintf(f, "# the grip level at its most; the radar's map shown during alerts too\n");
    fprintf(f, "max_grip=%d\n", s.maxGrip);
    fprintf(f, "radar_alert=%d\n", s.radarAlert);
    fprintf(f, "# the end-of-game rank's figures: a low total time, no saves, no continues, 999 kills, no rations used\n");
    fprintf(f, "rank_low_time=%d\n", s.rankLowTime);
    fprintf(f, "rank_no_saves=%d\n", s.rankNoSaves);
    fprintf(f, "rank_no_continues=%d\n", s.rankNoContinues);
    fprintf(f, "rank_999_kills=%d\n", s.rank999Kills);
    fprintf(f, "rank_no_rations=%d\n", s.rankNoRations);
    fprintf(f, "# texture packs in the textures folder next to this file (Dolphin's format)\n");
    fprintf(f, "custom_textures=%d\n", s.customTextures);
    fprintf(f, "# texture packs loaded into memory before the game starts (up to half the RAM)\n");
    fprintf(f, "prefetch_textures=%d\n", s.prefetchTextures);
    fprintf(f, "# another folder whose texture packs load too (the folder holding GGSEA4, or GGSEA4 itself); empty: none\n");
    fprintf(f, "textures_folder=%s\n", s.texturesFolder.c_str());
    fprintf(f, "# file mods (the folders in the mods folder next to this file) switched off, | between names\n");
    fprintf(f, "mods_off=%s\n", s.modsOff.c_str());
    fprintf(f, "# on-screen button prompts: auto (PlayStation symbols for a PlayStation controller, else Xbox), xbox, playstation, gamecube\n");
    fprintf(f, "button_prompts=%s\n", buttonPromptsName(s.buttonPrompts));
    fprintf(f, "# controller sticks: a round deadzone in %% of the travel (0-50, both sticks), the control stick's sensitivity in %% (25-200)\n");
    fprintf(f, "stick_deadzone=%d\n", s.stickDeadzone);
    fprintf(f, "stick_sensitivity=%d\n", s.stickSensitivity);
    fprintf(f, "# the C-stick (the controller's right stick): deadzone 0..50, sensitivity 25..200\n");
    fprintf(f, "cstick_deadzone=%d\n", s.cStickDeadzone);
    fprintf(f, "cstick_sensitivity=%d\n", s.cStickSensitivity);
    fprintf(f, "# how turning follows the control stick: smooth, linear or gamecube (the game's own curve)\n");
    fprintf(f, "stick_curve=%s\n", stickCurveName(s.stickCurve));
    fprintf(f, "# first-person view: stick up looks down, down looks up (1)\n");
    fprintf(f, "invert_y=%d\n", s.invertY);
    fprintf(f, "# a full push of the control stick runs at a diagonal too (0: walks there, as on a GameCube)\n");
    fprintf(f, "diagonal_run=%d\n", s.diagonalRun);
    fprintf(f, "# vibration strength in percent: 0 off, 100 the usual, up to 200\n");
    fprintf(f, "rumble_strength=%d\n", s.rumble);
    fprintf(f, "# gyro aiming in first-person view: 0 off, 1 always, 2 while the button is held, 3 the button toggles it, 4 off while held\n");
    fprintf(f, "gyro=%d\n", int(s.gyroMode));
    fprintf(f, "# SDL gamepad button name: misc3 / misc4 the Steam Deck's left / right stick touch, paddle1-4 R4 L4 R5 L5\n");
    fprintf(f, "gyro_button=%s\n", s.gyroButton.c_str());
    fprintf(f, "# percent (%d-%d): turning (left / right) and pitch (up / down)\n", kGyroSpeedMin, kGyroSpeedMax);
    fprintf(f, "gyro_speed_x=%d\n", s.gyroSpeedX);
    fprintf(f, "gyro_speed_y=%d\n", s.gyroSpeedY);
    fprintf(f, "gyro_invert_y=%d\n", s.gyroInvertY);
    fprintf(f, "# on-screen touch controls (phones, tablets): shown after a touch; size percent (60-160), opacity percent (20-100)\n");
    fprintf(f, "touch_controls=%d\n", s.touchControls);
    fprintf(f, "touch_size=%d\n", s.touchSize);
    fprintf(f, "touch_opacity=%d\n", s.touchOpacity);
    fprintf(f, "# a touch on no button: the left half the stick, the right half the C-stick (each where the thumb lands)\n");
    fprintf(f, "touch_halves=%d\n", s.touchHalves);
    fprintf(f, "# where each control was moved (Arrange controls): <control>=<x>,<y>,<scale>[,hidden], ';' between; empty: the default\n");
    fprintf(f, "touch_layout=%s\n", s.touchLayout.c_str());
    fprintf(f, "# RetroAchievements (softcore): the account and its login token (not the password)\n");
    fprintf(f, "achievements=%d\n", s.achievements);
    fprintf(f, "ra_user=%s\n", s.raUser.c_str());
    fprintf(f, "ra_token=%s\n", s.raToken.c_str());
    fprintf(f, "ra_notifications=%d\n", s.raNotifications);
    fprintf(f, "ra_encore=%d\n", s.raEncore);
    fprintf(f, "# save states: the slot (1-8) and the hotkeys, buttons or keys held together (SDL names, \" + \" between)\n");
    fprintf(f, "state_slot=%d\n", s.stateSlot);
    for (int a = 0; a < HkCount; a++) {
        fprintf(f, "hotkey_%s_pad=%s\n", kHotkeyNames[a], s.hotkeyPad[a].c_str());
        fprintf(f, "hotkey_%s_keys=%s\n", kHotkeyNames[a], s.hotkeyKeys[a].c_str());
    }
    return fclose(f) == 0;
}

const char* hotkeyDefault(int action, bool pad) {
    static const Settings d;
    if (action < 0 || action >= HkCount) return "";
    return pad ? d.hotkeyPad[action].c_str() : d.hotkeyKeys[action].c_str();
}

const char* dlssName(int mode) {
    static const char* const names[kDlssModes] = {"OFF", "DLAA", "QUALITY", "BALANCED", "PERFORMANCE", "ULTRA PERFORMANCE"};
    return names[std::clamp(mode, 0, kDlssModes - 1)];
}

const char* resolutionName(Resolution r) {
    switch (r) {
    case Resolution::Window: return "Window size";
    case Resolution::X1: return "480p (native)";
    case Resolution::X2: return "960p (2x)";
    case Resolution::X3: return "1440p (3x)";
    case Resolution::X4K: return "2160p (4K)";
    default: return "?";
    }
}

// The European release (GGSPA4) counts its game time in 50 Hz frames (its grip lasts 1500 frames
// where the USA and Japanese releases count 1800; Snake runs 1.2 times as far a frame): at 60 it ran
// 1.2 times too fast (subtitles ahead of the voices, O2 running out sooner). It gets the 50 Hz a PAL
// console gives it. (The runtime still says NTSC at 0x800000CC: the game keeps its 512x448 picture.)
bool palTiming() { return !strcmp(regionId(), "GGSPA4"); }

int appliedFps(int fps) {
    if (palTiming()) return 50;
    return kGameHighFps ? fps : 60;
}

const char* aspectName(Aspect a) {
    switch (a) {
    case Aspect::R4_3: return "4:3 (original)";
    case Aspect::R16_9: return "16:9 widescreen";
    case Aspect::R16_10: return "16:10";
    case Aspect::R21_9: return "21:9 ultrawide";
    case Aspect::R32_9: return "32:9 super ultrawide";
    case Aspect::R48_9: return "48:9 triple screen";
    case Aspect::Window: return "Match window";
    default: return "?";
    }
}

const char* lowerWeaponName(int which) {
    static const char* const kNames[] = {"off", "l3", "r3", "both"};
    return kNames[std::clamp(which, 0, 3)];
}
const char* keyboardLayoutName(int layout) { return layout == 2 ? "gamecube" : layout == 1 ? "mc_a" : "mc_b"; }

const char* buttonPromptsName(ButtonPrompts p) {
    switch (p) {
    case ButtonPrompts::Xbox: return "xbox";
    case ButtonPrompts::PlayStation: return "playstation";
    case ButtonPrompts::GameCube: return "gamecube";
    default: return "auto";
    }
}

const char* stickCurveName(StickCurve c) {
    switch (c) {
    case StickCurve::Linear: return "linear";
    case StickCurve::GameCube: return "gamecube";
    default: return "smooth";
    }
}

const char* speakersName(Speakers s) {
    switch (s) {
    case Speakers::Stereo: return "stereo";
    case Speakers::Surround51: return "5.1";
    case Speakers::Surround71: return "7.1";
    default: return "auto";
    }
}

const char* gyroModeName(GyroMode m) {
    switch (m) {
    case GyroMode::Off: return "Off";
    case GyroMode::Always: return "Always on";
    case GyroMode::Held: return "While held";
    case GyroMode::Toggle: return "Button toggles";
    case GyroMode::Paused: return "Off while held";
    default: return "?";
    }
}

float resolutionScale(Resolution r) {
    switch (r) {
    case Resolution::X1: return 1.f;
    case Resolution::X2: return 2.f;
    case Resolution::X3: return 3.f;
    case Resolution::X4K: return 4.5f;  // 480 * 4.5 = 2160 lines
    default: return 0.f;
    }
}

float aspectValue(Aspect a) {
    switch (a) {
    case Aspect::R16_9: return 16.f / 9.f;
    case Aspect::R16_10: return 16.f / 10.f;
    case Aspect::R21_9: return 64.f / 27.f;  // 2560x1080 / 3440x1440 / 5120x2160 class panels
    case Aspect::R32_9: return 32.f / 9.f;   // 5120x1440 / 7680x2160
    case Aspect::R48_9: return 48.f / 9.f;   // three 16:9 screens: 5760x1080 / 7680x1440
    case Aspect::Window: return -1.f;
    default: return 4.f / 3.f;  // the game's own aspect, pillarboxed in a wider window
    }
}

}  // namespace rt::settings
