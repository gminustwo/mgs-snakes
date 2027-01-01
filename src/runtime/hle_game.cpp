// The game module: The Twin Snakes' hooks (config/GGSEA4/hooks.txt) and the addresses the
// runtime needs from the game.
//
// Nothing of the game itself is identified yet beyond the SDK: the port options Red Two has for
// Rogue Leader (frame delta at high frame rates, cutscene skip, widescreen cameras and culling,
// HUD anchoring, cheats) are found again here one by one; Red Two's hle_game.cpp shows what each
// needed there.
#include <dolphin/pad.h>

#include "coop.h"
#include "code_patch.h"
#include "runtime.h"
#include "achievements.h"
#include "cheat_list.h"
#include "discord.h"
#include "gyro.h"
#include "settings.h"
#include "table.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <set>

namespace rt {

// An address named in config/<release>/symbols.txt (functions and data the runtime uses), or 0
// when it has not been identified: callers then leave out what needs it. Callers keep it in
// statics, so it must not be asked before the disc's release is chosen (main.cpp): logged if it is.
u32 gameSym(const char* name) {
    if (!regionChosen()) {
        static int n = 0;
        if (n++ < 20) logf("region", "error: %s looked up before the disc's release was chosen", name);
    }
    for (const SymName* s = g_symNames; s->name; s++)
        if (!strcmp(s->name, name)) return s->addr;
    return 0;
}

// OSLink(module r3, bss r4): the game's code is a module (shared/mgso.rel) the recompiler linked
// ahead of time at the addresses layout.txt names (g_relModules). Its code refers to its bss in
// thousands of places, so the game has to link it exactly there: the module is copied to a fixed
// virtual address, the bss comes from the heap. Any other address would run code that does not
// match the module, so that stops with a message instead.
void hle_OSLink(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("OSLink"));
    if (!orig) fatal("hle_OSLink: OSLink is not hooked at its symbols.txt address");
    const u32 module = c.r[3], bss = c.r[4];
    const u32 id = rd32(module), bssSize = rd32(module + 0x20);
    logf("boot", "OSLink: module %u at %08X, bss %08X (%u bytes)", id, module, bss, bssSize);
    bool linked = false;
    for (const RelModule* m = g_relModules; m->path; m++)
        linked |= m->addr == module;
    if (!linked) logf("boot", "module %u at %08X is not recompiled: it runs in the interpreter", id, module);
    orig(c);
    // a bss elsewhere than the build linked it for (the heap differs, or a patched disc's module
    // is another size): the code that uses it runs in the interpreter (layout.txt has the address)
    codepatch::moduleLinked(module, bss);
}

std::string stageName(const char* sym);

// --- Skip intro logos (the setting) -----------------------------------------------------------
// From power-on the game shows its logos for ~13 s (Konami, Konami Computer Entertainment Japan,
// Silicon Knights, Dolby Pro Logic II; in the title stage n_title, after the boot stage init),
// then checks the memory card (it may ask the player something: a card to format), then plays the
// intro (stage demo50a, ~4 min) and only then shows the title screen. Start does nothing during
// the logos; the intro the game skips by itself on Start (to the title).
// With the setting on, the player sees none of it: from power-on to the title screen nothing is
// drawn (gx_bridge.cpp: black frames) and the sound is silent. The logos run flat out - retraces
// at kSkipHz, the sound clock and disc reads as fast (Red Two's cinematic skip) - until the game
// first sends the memory card a command (its check: never during the logos). The check runs at
// normal speed: if the intro has not begun loading kCardAskRetraces later, the game is asking the
// player something (a card to format) and the picture and sound come back for it. Once the intro
// has loaded it runs flat out again with Start pressed for the player until the game leaves it,
// and the picture comes back when the title stage has loaded. Measured with the player's card:
// the card check at 19.2 s of the game's time from power-on (~1,150 retraces), the intro's load
// begun ~0.3 s after it.
constexpr int kSkipHz = 600;
constexpr u32 kLogoRetracesMax = 3000;  // (a safety net: 50 s of the game's time)
constexpr u32 kCardAskRetraces = 90;    // 1.5 s at normal speed
constexpr u32 kTitleRetracesMax = 600;  // the title's load: shown after 10 s whatever happens
constexpr int kIntroPressesMax = 20;    // Start pressed every 30 retraces, 20 times at most
enum class BootSkip { Unset, Logos, CardCheck, Intro, Title, Done };
BootSkip s_boot = BootSkip::Unset;
bool s_hide = false;  // nothing drawn (the boot is being skipped)
bool s_fast = false;  // retraces, sound and disc at kSkipHz
bool s_mute = false;
bool cinematicSkip() { return s_hide; }

// Applies s_fast and s_mute (after a change).
void bootApply() {
    const int normal = settings::appliedFps(settings::get().fps);
    const double speed = s_fast ? kSkipHz / (normal == 60 ? 60000.0 / 1001.0 : double(normal)) : 1.0;
    viSetRate(s_fast ? kSkipHz : normal);
    setAudioSpeed(speed, s_mute);
    setDvdBoost(speed);
}

void bootShow(const char* why) {
    input::holdStartForGame(false);
    s_hide = s_fast = s_mute = false;
    bootApply();
    s_boot = BootSkip::Done;
    logf("skip", "%s", why);
}

void bootSkipTick() {
    static u32 since = 0, startCard = 0;
    static int presses = 0;
    static bool asked = false;
    if (s_boot == BootSkip::Done) return;
    const u32 now = viRetraceCount();
    if (s_boot == BootSkip::Unset) {
        if (!settings::get().skipLogos) {
            s_boot = BootSkip::Done;
            return;
        }
        s_boot = BootSkip::Logos;
        since = now;
        startCard = cardCommandCount();
        s_hide = s_fast = s_mute = true;
        bootApply();
        logf("skip", "skipping the logos and the intro (Skip intro logos)");
        return;
    }
    const std::string a = stageName("StageSlotA"), b = stageName("StageSlotB");
    // (a retrace can fall inside the game's copy of the name, which goes byte by byte: the start of
    // "n_title" is the title on its way, not another stage)
    const bool boot = a.empty() || a == "init" || !std::string("n_title").compare(0, a.size(), a);
    const u32 n = now - since;
    switch (s_boot) {
    case BootSkip::Logos:
        if (cardCommandCount() != startCard) {
            logf("skip", "logos skipped: the memory card check after %u retraces (%.1f s of the game's time)", n,
                 n * 1001.0 / 60000.0);
            s_fast = false;
            bootApply();
            s_boot = BootSkip::CardCheck;
            since = now;
        } else if (!boot && a != "demo50a") {
            bootShow(("stage " + a + " before the intro: nothing to skip").c_str());
        } else if (n > kLogoRetracesMax) {
            bootShow("the logos did not end in time: left to play");
        } else if (a == "demo50a") {
            s_boot = BootSkip::CardCheck;  // (the intro came first: taken at the next retrace)
            since = now;
        }
        return;
    case BootSkip::CardCheck:
        // (the check may wait for the player for any time; the intro follows it)
        if (a == "demo50a") {
            s_boot = BootSkip::Intro;
            since = now;
            presses = 0;
            s_hide = s_fast = s_mute = true;
            bootApply();
        } else if (!boot) {
            bootShow(("stage " + a + " before the intro: nothing to skip").c_str());
        } else if (!asked && n > kCardAskRetraces) {
            asked = true;
            s_hide = s_mute = false;
            bootApply();
            logf("skip", "the memory card check is asking something: shown");
        }
        return;
    case BootSkip::Intro: {
        if (a != "demo50a") {
            input::holdStartForGame(false);
            logf("skip", "intro skipped (Start pressed %d time%s): stage %s", presses, presses == 1 ? "" : "s",
                 a.c_str());
            s_fast = s_mute = false;  // (the title's music may begin while it loads)
            bootApply();
            s_boot = BootSkip::Title;
            since = now;
            return;
        }
        if (b != "demo50a") return;  // (loading: Start waits until it has loaded)
        const u32 t = n % 30;
        if (t == 0) {
            if (presses == kIntroPressesMax) {
                bootShow("the intro did not take Start: left to play");
                return;
            }
            presses++;
        }
        input::holdStartForGame(t < 8);
        return;
    }
    case BootSkip::Title:
        if (a == b) bootShow(("title screen shown: stage " + a).c_str());
        else if (n > kTitleRetracesMax) bootShow("the title took long to load: shown");
        return;
    default: return;
    }
}

// The area the game has loaded: two stage records in the module's bss (StageSlotA / StageSlotB in
// symbols.txt; the module's data points at them from 0x7F493638) hold its name at +0x30 -
// "area01a" at the dock, "area02a_helipad" and the like elsewhere. Which of the two is the
// current one and which the next is not known yet: the log names both when they differ. Read
// from MEM1 directly (fixed addresses: the bss is checked at OSLink), never through the VM. Only
// once the module is linked: before, its bss is heap the loader used (Japan's disc leaves bytes
// there that read as a name).
std::string stageName(const char* sym) {
    const u32 a = codepatch::moduleLive() ? gameSym(sym) : 0;
    if (!a) return {};
    const u8* p = physPtr((a + 0x30) & 0x01FFFFFFu, 24);
    if (!p) return {};
    std::string s;
    for (int i = 0; i < 24 && p[i]; i++) {
        if (p[i] < 0x20 || p[i] > 0x7E) return {};  // not a name (yet)
        s += char(p[i]);
    }
    return s;
}

// Stage names say what kind of moment it is (seen in a run: init at boot, n_title for the title
// and its menus, demo50a the intro, demo01a the opening cutscene, area01a the dock in play).
const char* stageKind(const std::string& n) {
    if (n == "init") return "booting";
    if (n.rfind("n_", 0) == 0) return "title and menus";
    if (n.rfind("demo", 0) == 0) return "cutscene";
    if (n.rfind("area", 0) == 0) return "in play";
    return "";
}

// The story's progress: an s16 of the status record (+0x15DA), the counter the stage scripts check
// and set at each event of the story (stage.dat's scripts name it as variable 0x8015DA, their most
// used one: 18 and 19 at the heliport; the holding cells, area05a, set 25, 27, 29, 37 and 39 before
// their cutscenes, and demo05a picks its scene by it). The stage lines show it, so a log says where
// in the story the game was.
constexpr u32 kProgress = 0x15DA;

// A stage of a run (not the boot, the title or its intro): the record holds a game there
bool runStage(const std::string& n) { return !n.empty() && n != "init" && n != "demo50a" && n.rfind("n_", 0) != 0; }

// Slot A takes a new stage first and slot B follows it a moment later (B: the stage before).
std::string areaText() {
    const std::string a = stageName("StageSlotA"), b = stageName("StageSlotB");
    if (a.empty() && b.empty()) return "no stage loaded";
    const std::string& cur = a.empty() ? b : a;
    const char* k = stageKind(cur);
    std::string s = (a != b && !a.empty() && !b.empty() ? "loading stage " : "stage ") + cur;
    if (*k) s += std::string(" (") + k + ")";
    if (a != b && !a.empty() && !b.empty()) s += " from " + b;
    if (const u32 p = runStage(cur) ? statusField(kProgress) : 0) s += ", progress " + std::to_string(s16(rd16(p)));
    return s;
}

// R2_PROGRESS=<n>[:<stage>] (tests): the story's progress set to n, once, as the record first names
// <stage> (by default R2_STAGE's, else the first stage of a run), before that stage's script starts.
// With R2_STAGE, a new game that starts at a moment of the story: R2_STAGE=demo01a:area05a
// R2_PROGRESS=34 is the holding cells after Meryl's cutscene (#92).
void progressTestTick() {
    static int want = -2;
    static std::string at;
    if (want == -2) {
        want = -1;
        if (const char* v = getenv("R2_PROGRESS"); v && *v) {
            want = atoi(v);
            if (const char* c = strchr(v, ':')) at = c + 1;
            else if (const char* s = getenv("R2_STAGE"); s && strchr(s, ':')) at = strchr(s, ':') + 1;
        }
    }
    if (want < 0) return;
    const std::string a = stageName("StageSlotA");
    if (!runStage(a) || (!at.empty() && a != at)) return;
    const u32 p = statusField(kProgress);
    if (!p) return;
    logf("state", "test: story progress %d in %s (it was %d)", want, a.c_str(), int(s16(rd16(p))));
    wr16(p, u16(want));
    want = -1;
}

// For marker and state lines: what the game is doing.
std::string gameStateText() {
    char b[64];
    snprintf(b, sizeof b, "; retrace %u", viRetraceCount());
    return areaText() + b;
}

// The current stage is one the player plays (area*): the MGS2 button layout's play buttons
// (input.cpp), the codec on View (menu.cpp)
bool s_inPlay = false;
bool gameInPlay() { return s_inPlay; }
bool s_inScene = false;  // a cutscene or event stage (demo*): the torture cheat works there too
bool s_inTitle = false;  // the title stage (n_*: the title screen and its menus)
bool gameInTitle() { return s_inTitle; }

// The codec: XfbToTexture snapshots the frame on screen as it opens (its background), and it is
// on screen until a frame draws the 3D scene again (it is all 2D; 30 retraces' grace for the
// frames before its first). The MGS2 layout's Menu closes it (input.cpp).
bool s_codec = false;
u32 s_codecAt = 0;
bool codecOpen() {
    if (s_codec && (!s_inPlay || (viRetraceCount() - s_codecAt > 30 && gfx::frameHadWorld()))) {
        s_codec = false;
        logf("state", "codec closed");
    }
    return s_codec;
}

// --- language ---------------------------------------------------------------------------------
// The game's text and subtitle language (setting language). main.dol's GameBoot picks it from the
// disc's region byte - 'E' English, 'J' Japanese, 'P' the console's language - into GameLanguage,
// which the module reads whenever it loads text, and calls BootStartGame right after: the setting's
// language goes in there, before anything has read it. Every release's data holds the languages
// (the USA disc hides its others: a known Gecko code changes the same byte).
static const char* languageName(int v) {
    switch (v) {
    case 1: return "English";
    case 2: return "French";
    case 3: return "German";
    case 4: return "Italian";
    case 5: return "Spanish";
    case 7: return "Japanese";
    }
    return "?";
}

void hle_BootStartGame(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("BootStartGame"));
    if (!orig) fatal("hle_BootStartGame: BootStartGame is not hooked at its symbols.txt address");
    if (const u32 at = gameSym("GameLanguage")) {
        const int game = rd8(at);
        const int i = std::clamp(settings::get().language, 0, settings::kLanguageCount - 1);
        const int want = settings::kLanguageGameValue[i];
        if (want && want != game) {
            wr8(at, u32(want));
            logf("game", "language: %s (the setting Language; the disc's own is %s)", languageName(want), languageName(game));
        } else {
            logf("game", "language: %s%s", languageName(game), want ? "" : " (the disc's own)");
        }
    }
    orig(c);
}

// --- cheats -----------------------------------------------------------------------------------
// The game keeps Snake's state in one status record (the area's name at +0x30 - StageSlotA - and
// what the LIFE bar and the O2 gauge show: life +0x11E with its most at +0x120, O2 +0x122 with its
// most at +0x124), and the module's bss points at its arrays per weapon (ammo, and the most each can
// hold; -1: a weapon Snake does not have) and per item. The cheats write the game's own maximums
// back every retrace in play: a hit or a breath underwater takes some, the next retrace fills it
// again. Life is only filled while Snake is alive (0 is the game's death: left alone). Damage is
// taken from Snake's actor (SnakeActorPtr: life +0x5B2, the record shows a copy), so that is filled
// too; so is its grip time (+0x158, counting down while he hangs) and the magazine in hand.
// Dolphin's code list for this game (GGSEA4.ini) names the same places. The stealth suit and the
// bandana (the game's rewards for finishing it) are items 8 and 32: given while the cheat is on.
// Pass the torture (pass_torture): Ocelot's torture (stage area16a, in play) drains Snake's life and
// he dies when it runs out; he passes a round by holding out until it ends. The life it drains is a
// field of the torture's own object (hle_TortureUpdate below): the record and the actor only show
// copies of it there. Here the cheat also keeps the record's life full in cutscene stages.
constexpr u32 kLife = 0x11E, kLifeMax = 0x120, kO2 = 0x122, kO2Max = 0x124, kAmmoInRecord = 0x2D4;
constexpr u32 kActorLife = 0x5B2, kActorGrip = 0x158;
constexpr int kWeapons = 22;  // weapon slots: M9 1, SOCOM 3, ... FAMAS 18, PSG1-T 19, book 21
constexpr int kItemStealth = 8, kItemBandana = 32;
// More of the record (Dolphin's code list names them): the grip level (s16), the alert phase (s16:
// 0 sneaking, 1 alert, 2 evasion, 3 caution; hle_RadarUpdate below), and the figures the
// end-of-game rank counts
constexpr u32 kGripLevel = 0x154, kAlertPhase = 0x13E, kGameTime = 0x160 /* u32 */, kSaves = 0x15E,
              kContinues = 0x158, kKills = 0x16C, kRationsUsed = 0x15B8;

inline s16 rd16s(u32 a) { return s16(rd16(a)); }

// The offsets above are the USA release's. Europe and Japan (later builds) have 4 more bytes in the
// record at +0xE0: every field from there on is 4 further (their code's accesses to each one, matched
// function by function with the USA code, and the records in memory at the dock line up that way).
// Snake's actor, the torture's object, the first-person view and Psycho Mantis's results are unchanged.
inline u32 recOff(u32 usa) { return usa >= 0xE0 && regionId()[3] != 'E' ? usa + 4 : usa; }

// The status record (StageSlotTable's first pointer; that table is in paged module data), found from
// the bss pointer to its weapon array: 0 while the game has none in MEM1.
u32 statusRecord() {
    static const u32 ammoPtr = gameSym("WeaponAmmoPtr");
    const u32 ammo = ammoPtr ? rd32(ammoPtr) : 0;
    return isMem1(ammo) && ammo >= 0x80000000u + recOff(kAmmoInRecord) ? ammo - recOff(kAmmoInRecord) : 0;
}
u32 statusField(u32 usaOffset) {
    const u32 rec = statusRecord();
    return rec ? rec + recOff(usaOffset) : 0;
}

// The game's own play time (issue #64): the status record's counter, 60 a second - the European
// release counts 50 (its save screen divides by that, then by 60 and 3600; USA and Japan by 60).
// The saves and the results screen show it, and it stands still where the game does not count
// (loads). It also runs on the title screen and in the intro, until a game starts: none there.
bool s_runOn = false;  // a stage of a run (gameStateTick): not the boot, the title or the intro
bool gameRunOn() { return s_runOn; }
int gamePlaySeconds() {
    const u32 rec = s_runOn ? statusRecord() : 0;
    return rec ? int(rd32(rec + recOff(kGameTime)) / (regionId()[3] == 'P' ? 50u : 60u)) : -1;
}

void cheatsTick() {
    const settings::Settings& s = settings::get();
    const bool sceneLife = s.passTorture && s_inScene;  // (outside play: only the torture cheat's life)
    const bool any = s.invincible || s.passTorture || s.infiniteAmmo || s.infiniteO2 || s.infiniteGrip || s.noReload ||
                     s.stealthSuit || s.bandana || s.cheatItems || s.cheatWeapons || s.palKey >= 0 || s.maxGrip ||
                     s.radarAlert || s.rankLowTime || s.rankNoSaves || s.rankNoContinues || s.rank999Kills ||
                     s.rankNoRations;
    if (!(s_inPlay || sceneLife) || !any) return;
    static const u32 ammoPtr = gameSym("WeaponAmmoPtr"), ammoMaxPtr = gameSym("WeaponAmmoMaxPtr");
    if (!ammoPtr || !ammoMaxPtr) return;
    const u32 ammo = rd32(ammoPtr), ammoMax = rd32(ammoMaxPtr);
    // (only while the record is where the game keeps it: MEM1, the bss)
    if (!isMem1(ammo) || !isMem1(ammoMax) || ammo < 0x80000000u + recOff(kAmmoInRecord)) return;
    const u32 rec = ammo - recOff(kAmmoInRecord);
    // R2_GIVE_WEAPON=<slot> (tests, with a cheat on): Snake has that weapon (3: the SOCOM) - the
    // weapon window with something in it
    if (static const char* give = getenv("R2_GIVE_WEAPON"); give && *give) {
        const int w = atoi(give);
        if (w >= 0 && w < kWeapons && rd16s(ammo + 2 * w) < 0) {
            const s16 most = rd16s(ammoMax + 2 * w);
            wr16(ammo + 2 * w, u16(most > 0 ? most : 12));
            logf("cheat", "test: weapon %d given (%d rounds, most %d)", w, rd16s(ammo + 2 * w), most);
        }
    }
    // R2_EQUIP=<weapon>[,<item>] (tests, with a cheat on): that weapon and that item in Snake's hands (slots as in cheat_list.h, 0
    // none), two seconds after he comes into play
    if (static const char* equip = getenv("R2_EQUIP"); equip && *equip) {
        static int wait = 0;
        if (s_inPlay && wait >= 0 && ++wait > 120) {
            wait = -1;
            const int w = atoi(equip), i = strchr(equip, ',') ? atoi(strchr(equip, ',') + 1) : -1;
            wr16(rec + recOff(0x128), u16(w));
            if (i >= 0) wr16(rec + recOff(0x12A), u16(i));
            logf("cheat", "test: weapon %d and item %d in hand", w, i);
        }
    }
    static bool told = false;
    if (!told) {
        told = true;
        logf("cheat", "status record %08X: life %d/%d, O2 %d/%d", rec, rd16s(rec + recOff(kLife)), rd16s(rec + recOff(kLifeMax)),
             rd16s(rec + recOff(kO2)), rd16s(rec + recOff(kO2Max)));
    }
    static const u32 actorPtr = gameSym("SnakeActorPtr");
    const u32 actor = actorPtr ? rd32(actorPtr) : 0;
    const bool actorOk = isMem1(actor) && isMem1(actor + 0x600);
    // R2_CHEAT_LOG=1: life (record, actor), O2, grip and the magazine whenever one changes, before
    // the cheats write (what the game did since the last retrace)
    if (static const bool log = envFlag("R2_CHEAT_LOG"); log) {
        static s16 last[5] = {};
        static const u32 rounds = gameSym("MagazineRounds");
        const s16 now[5] = {rd16s(rec + recOff(kLife)), actorOk ? rd16s(actor + kActorLife) : s16(-999), rd16s(rec + recOff(kO2)),
                            actorOk ? rd16s(actor + kActorGrip) : s16(-999), rounds ? rd16s(rounds) : s16(-999)};
        if (memcmp(now, last, sizeof now)) {
            memcpy(last, now, sizeof now);
            logf("cheat", "life %d (actor %d) of %d, O2 %d, grip %d, magazine %d", now[0], now[1], rd16s(rec + recOff(kLifeMax)),
                 now[2], now[3], now[4]);
        }
    }
    if (s.invincible || s.passTorture) {
        const s16 life = rd16s(rec + recOff(kLife)), most = rd16s(rec + recOff(kLifeMax));
        if (life > 0 && most > 0 && life < most) {
            wr16(rec + recOff(kLife), u16(most));
            if (!s_inPlay) {  // (the torture cheat in a cutscene or event stage: once a stage)
                static std::string told;
                const std::string stage = stageName("StageSlotA");
                if (stage != told) {
                    told = stage;
                    logf("cheat", "pass the torture: Snake's life filled in stage %s (%d of %d)", stage.c_str(), life, most);
                }
            }
        }
        // (the actor only in play: in a cutscene stage the pointer may still name a removed actor)
        if (s_inPlay && actorOk && most > 0) {
            const s16 a = rd16s(actor + kActorLife);
            if (a > 0 && a < most) wr16(actor + kActorLife, u16(most));
        }
    }
    if (!s_inPlay) return;  // (the rest only in play)
    if (s.infiniteO2) {
        const s16 o2 = rd16s(rec + recOff(kO2)), most = rd16s(rec + recOff(kO2Max));
        if (o2 >= 0 && most > 0 && o2 < most) wr16(rec + recOff(kO2), u16(most));
    }
    if (s.infiniteAmmo)
        for (int w = 0; w < kWeapons; w++) {
            const s16 have = rd16s(ammo + 2 * w), most = rd16s(ammoMax + 2 * w);
            if (have >= 0 && most >= 2 && have < most) wr16(ammo + 2 * w, u16(most));
        }
    // Grip: the time left while hanging counts down from the grip level's (1800, 3600 or 5400
    // retraces); it is held where it was when it starts to fall.
    if (s.infiniteGrip && actorOk) {
        static u32 lastActor = 0;
        static s16 held = 0;
        const s16 g = rd16s(actor + kActorGrip);
        if (actor != lastActor || g <= 0 || g > 5400) held = 0;
        lastActor = actor;
        if (g > 0 && g <= 5400) {
            if (held > g) wr16(actor + kActorGrip, u16(held));
            else held = g;
        }
    }
    if (s.noReload) {
        static const u32 size = gameSym("MagazineSize"), rounds = gameSym("MagazineRounds");
        const s16 n = size ? rd16s(size) : 0, left = rounds ? rd16s(rounds) : 0;
        if (n > 0 && n <= 200 && left >= 0 && left < n) wr16(rounds, u16(n));
    }
    static const u32 itemsPtr = gameSym("ItemCountPtr");
    const u32 items = itemsPtr ? rd32(itemsPtr) : 0;
    if (isMem1(items) && items == rec + recOff(0x364)) {  // (the item array right after the weapons')
        if (s.stealthSuit && rd16s(items + 2 * kItemStealth) < 1) wr16(items + 2 * kItemStealth, 1);
        if (s.bandana && rd16s(items + 2 * kItemBandana) < 1) wr16(items + 2 * kItemBandana, 1);
        // Dolphin's codes (cheat_list.h): items kept at least at their count, the PAL key's form held
        for (size_t i = 0; i < std::size(cheats::kItems); i++)
            if (s.cheatItems >> i & 1) {
                const auto& g = cheats::kItems[i];
                if (rd16s(items + 2 * g.slot) < g.amount) wr16(items + 2 * g.slot, u16(g.amount));
            }
        if (s.palKey >= 0 && s.palKey <= 3 && rd16s(items + 2 * cheats::kItemPalKey) != s.palKey)
            wr16(items + 2 * cheats::kItemPalKey, u16(s.palKey));
    }
    // weapons given, their ammo kept at the most the game allows (the codes' own numbers where it has none)
    for (size_t i = 0; i < std::size(cheats::kWeapons); i++)
        if (s.cheatWeapons >> i & 1) {
            const auto& g = cheats::kWeapons[i];
            const s16 most = rd16s(ammoMax + 2 * g.slot), want = most > 1 ? most : s16(g.amount);
            if (rd16s(ammo + 2 * g.slot) < want) wr16(ammo + 2 * g.slot, u16(want));
        }
    // The grip level (the pull-ups, up to 300). (The radar in alert mode: hle_RadarUpdate.)
    if (s.maxGrip && rd16s(rec + recOff(kGripLevel)) < 300) wr16(rec + recOff(kGripLevel), 300);
    // the end-of-game rank's figures (the codes' values): total time 160 retraces, saves 0,
    // continues 0, kills 999, rations used 0
    if (s.rankLowTime && rd32(rec + recOff(kGameTime)) != 160) wr32(rec + recOff(kGameTime), 160);
    if (s.rankNoSaves && rd16(rec + recOff(kSaves)) != 0) wr16(rec + recOff(kSaves), 0);
    if (s.rankNoContinues && rd16(rec + recOff(kContinues)) != 0) wr16(rec + recOff(kContinues), 0);
    if (s.rank999Kills && rd16(rec + recOff(kKills)) != 999) wr16(rec + recOff(kKills), 999);
    if (s.rankNoRations && rd16(rec + recOff(kRationsUsed)) != 0) wr16(rec + recOff(kRationsUsed), 0);
}

// --- Ocelot's torture ----------------------------------------------------------------------------
// TortureUpdate (7F0A41E4; r3 the torture's object, every frame of it) copies the object's life
// (+0x5F2) into the status record's life (7F0A43C4), and the LIFE gauge and Snake's actor copy that:
// the cheats' writes to the record and the actor were undone every frame and the counter ran down
// to the end (the user's state, 2026-11-27: 100 -> 92 -> ... -> -45 with pass_torture on). With the
// cheat on, the field is filled before and after each update while Snake is alive: verified on the
// user's state with that field held full from outside - the rounds end ("Oh, we're not finished
// yet", then "You're a strong man ... that's enough for now") with no button pressed.
constexpr u32 kTortureLife = 0x5F2;
static u32 s_tortureAt = 0;  // the retrace of its last update
bool tortureRunning() { return s_inPlay && s_tortureAt && viRetraceCount() - s_tortureAt < 10; }
void hle_TortureUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("TortureUpdate"));
    if (!orig) fatal("hle_TortureUpdate: TortureUpdate is not hooked at its symbols.txt address");
    if (!tortureRunning()) logf("state", "Ocelot's torture");
    s_tortureAt = viRetraceCount();
    const u32 obj = c.r[3];
    const bool on = settings::get().passTorture && isMem1(obj) && isMem1(obj + kTortureLife + 2);
    const u32 rec = on ? statusRecord() : 0;
    const s16 most = rec ? rd16s(rec + recOff(kLifeMax)) : 0;
    const auto fill = [&] {
        const s16 life = rd16s(obj + kTortureLife);
        if (life > 0 && life < most) wr16(obj + kTortureLife, u16(most));
    };
    static u32 s_logged = 0;
    if (most > 0 && obj != s_logged) {
        s_logged = obj;
        logf("cheat", "pass the torture: the torture's life (object %08X) kept at %d", obj, most);
    }
    if (most > 0) fill();
    orig(c);
    if (most > 0) fill();
}

// --- Radar in alert mode -----------------------------------------------------------------------------
// During an alert, evasion or caution the radar shows the alert instead of the map. Dolphin's "keep
// radar in alert mode" code writes `li r0,0` over the alert start's `li r0,1` (7F171820), and this port's
// first version put the phase (the record + 0x13E) back to 0 every retrace: either way the game started
// a new alert every frame (the alert code, the music, the alert count 60 a second) and the enemies, who
// read the phase in some 300 places, never went through a real alert. That left the Communication Tower
// B elevator's ambush unfinished (the user's state, 2026-11-28: the ride never ended). Now the phase is
// left alone and only the radar sees sneaking: RadarUpdate (7F2ED5A8, its object's act function) is the
// radar's only reader of the phase (its mode getter 7F2EBC94 and 7F2ED0DC); the phase is 0 while it runs
// and back to what it was after. The jammed radar (game flags 16 / 128: mode 4) stays jammed.
void hle_RadarUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("RadarUpdate"));
    if (!orig) fatal("hle_RadarUpdate: RadarUpdate is not hooked at its symbols.txt address");
    const u32 rec = settings::get().radarAlert && s_inPlay ? statusRecord() : 0;
    const s16 phase = rec ? rd16s(rec + recOff(kAlertPhase)) : 0;
    static s16 s_told = 0;
    if (phase < 1 || phase > 3) {
        if (rec) s_told = 0;
        orig(c);
        return;
    }
    if (phase != s_told) {
        s_told = phase;
        logf("cheat", "radar in alert mode: the radar shows the map (the game's phase: %s)",
             phase == 1 ? "alert" : phase == 2 ? "evasion" : "caution");
    }
    wr16(rec + recOff(kAlertPhase), 0);
    orig(c);
    if (rd16s(rec + recOff(kAlertPhase)) == 0) wr16(rec + recOff(kAlertPhase), u16(phase));
}

// --- Skip credits (issue #64) -----------------------------------------------------------------------
// The staff roll (stage "ending", after the closing messages) is an object of its own that reads a
// text with markup ("&c" centered, "&l" a second column, "&s<n>" ..., "&e" its end), makes a line
// whenever the last one has scrolled up far enough, and ends itself when the text is out and no
// line is left; the stage's script then goes on to the film, the last call and the results. Start
// does nothing there. With the setting the text pointer goes to the text's end before the update:
// the roll finds nothing to show and tells the script so, as always. The script then gives the last
// line 13 s to scroll off the screen - of black, here - before it starts the film: the first 11 run
// flat out, like the logos. Not all of them: the film must find the disc at its own speed (read
// faster, its first frames crashed the game: issue #10).
constexpr u32 kRollText = 0x598;  // (the object's) -> the next character of the text
constexpr int kRollFastSecs = 11;
int s_rollFast = 0;  // retraces of it left
void rollSkipTick() {  // every retrace
    if (s_rollFast <= 0 || --s_rollFast > 0) return;
    s_hide = s_fast = s_mute = false;
    bootApply();
    logf("skip", "credits skipped: the scenes after them");
}
void hle_StaffRollUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StaffRollUpdate"));
    if (!orig) fatal("hle_StaffRollUpdate: StaffRollUpdate is not hooked at its symbols.txt address");
    const u32 obj = c.r[3];
    static u32 s_rollObj = 0, s_rollAt = 0;
    const bool fresh = obj != s_rollObj || viRetraceCount() - s_rollAt > 120;
    s_rollObj = obj;
    s_rollAt = viRetraceCount();
    if (fresh) logf("game", "the staff roll starts%s", settings::get().skipCredits ? ": skipped (Skip credits)" : "");
    if (settings::get().skipCredits && isMem1(obj) && isMem1(obj + kRollText)) {
        const u32 text = rd32(obj + kRollText);
        // (the whole text is ~16 KB; its end is "&s3&e", the byte after it 0)
        for (u32 at = text; isMem1(text) && isMem1(at + 2) && at - text < 0x8000; at++) {
            const u32 ch = rd8(at);
            if (!ch) break;
            if (ch != '&' || rd8(at + 1) != 'e') continue;
            if (at == text) break;
            wr32(obj + kRollText, at);
            if (s_rollFast == 0 && (s_boot == BootSkip::Done || s_boot == BootSkip::Unset)) {
                s_rollFast = kRollFastSecs * (settings::palTiming() ? 50 : 60);
                s_hide = s_fast = s_mute = true;
                bootApply();
            }
            break;
        }
    }
    orig(c);
}

// --- raw mouse look (issue #5) --------------------------------------------------------------------
// input.cpp kbmApply, setting mouse_raw: the mouse's turn, in the game's view units (4096 a turn;
// right lowers the yaw and up lowers the pitch, as the stick does), put straight into the
// first-person view - no stick, so no top speed and no easing in. The view's update (FirstPersonView,
// every frame) moves its pitch (FirstPersonPitch) and copies its yaw from Snake's facing (the view
// object + 0x62; writing FirstPersonYaw itself was undone at once) - or, when 7F29011C(0, 8), turns a
// yaw of its own; after each update the hook notes which, and the view object. The turn goes in at
// the start of the next frame (the game's pad update, PADClampCircle): the game works out its targets
// from the angles before the view's update, and a write just before that update moved the pitch at
// most 38 a frame; at the retrace, where the input is polled, a write could fall between the game
// reading an angle and writing it back. Measured in the hangar elevator: the pitch moves by exactly
// the turn and stops at the game's range; Snake's facing moves by 88% of each frame's turn (50 a
// frame gave 44, 100 gave 88: the game's own smoothing of his turn, not a cap), the view with it.
// The game's own range for the pitch (the stick held up / down in the hangar elevator, 2026-12-03:
// -800 up, +640 down; back to 0 when the view ends). The yaw runs free (-11,134 after 5 s of turning:
// the game takes it modulo a turn), so it wraps as a halfword, as the game's own turning does.
constexpr int kPitchUp = -800, kPitchDown = 640;
constexpr u32 kViewFacing = 0x62;
static float s_turnYaw = 0.f, s_turnPitch = 0.f;
static u32 s_viewObj = 0;              // the first-person view's object, from its last update
static bool s_viewYawIsFacing = true;  // its yaw copied Snake's facing in that update
void firstPersonTurn(float yaw, float pitch) {
    s_turnYaw += yaw;
    s_turnPitch += pitch;
}

// The aim first-person mode keeps (2026-12-21): while its shooter controls aim (L2, the right mouse button) the angles
// of the game's first-person view are the player's alone. The game also turns that view on its own - its auto-aim swung
// it 34 degrees onto a guard in the hangar with no input, then followed him (Snake's facing, the view's targets +0xAE0
// / +0xAE2 and its angles all moved) - so the mode holds its own yaw and pitch, turns them by the player's input, and
// writes them over the game's before each update of the view: the view (and the shot) stay where the player aims.
// Begun where the mode looked (fps_mode.cpp handToGameView: firstPersonAimFrom), else where the view was.
constexpr u32 kViewTurnTarget = 0x282, kViewTargetPitch = 0xAE0, kViewTargetYaw = 0xAE2;
// Once begun it lasts as long as the game keeps its first-person view up - about a second after L2 is let go (the weapon
// lowered): before, the game's auto-aim (and the left stick, which turns that view) moved it then, and its pitch went
// back to level, and the mode took back that moved view (the user's clip: aimed at yaw -268, back at -842). The mode then
// goes on from the last angles the player aimed at (firstPersonOwnAim).
static bool s_ownAim = false, s_aimSession = false;
static float s_ownYaw = 0.f, s_ownPitch = 0.f;  // the game's units
static int s_ownLastYaw = 0, s_ownLastPitch = 0;
static u32 s_ownLastAt = 0;
// (every first-person view of his while he stands, walks or squats; ducts, lockers, scopes and panels keep the game's own.
// s_aimSession: it is the shooter controls' aiming view, not the player's own first-person view)
// (hit while he aims he does something else for a moment: the view stays the player's, his facing is the game's meanwhile)
static u32 s_ownFreeAt = 0;
static bool ownAimWanted() {
    if (!settings::get().fpsMode || !firstPersonAim()) return false;
    if (fps::freeAct()) {
        s_ownFreeAt = viRetraceCount();
        return true;
    }
    return s_ownAim && !fps::aimAct() && !fps::lockerAct() && viRetraceCount() - s_ownFreeAt < 90;
}
bool firstPersonOwnNow() { return s_ownAim && ownAimWanted(); }
bool firstPersonAimSession() { return s_aimSession && firstPersonAim(); }
bool firstPersonAimView(float& yaw, float& pitch) {
    if (!s_ownAim || !ownAimWanted() || !(s_aimSession || input::shooterAiming())) return false;
    yaw = s_ownYaw;
    pitch = s_ownPitch;
    return true;
}
bool firstPersonOwnAim(int& yaw, int& pitch) {
    if (!s_ownLastAt || viRetraceCount() - s_ownLastAt > 30) return false;
    yaw = s_ownLastYaw;
    pitch = s_ownLastPitch;
    return true;
}
void firstPersonAimFrom(int yaw, int pitch) {
    s_ownAim = true;
    s_ownYaw = float(s16(yaw));
    s_ownPitch = float(std::clamp(pitch, kPitchUp, kPitchDown));
}

static void applyFirstPersonTurn() {
    if (s_ownAim && ownAimWanted()) {  // (the mode's own aim: written in hle_FirstPersonView)
        s_ownYaw = std::remainder(s_ownYaw + s_turnYaw, 4096.f);
        s_ownPitch = std::clamp(s_ownPitch + s_turnPitch, float(kPitchUp), float(kPitchDown));
        s_turnYaw = s_turnPitch = 0.f;
        return;
    }
    if (s_turnYaw == 0.f && s_turnPitch == 0.f) return;
    static const u32 yawAddr = gameSym("FirstPersonYaw"), pitchAddr = gameSym("FirstPersonPitch");
    const u32 obj = s_viewObj;
    if (!yawAddr || !pitchAddr || !isMem1(obj) || !isMem1(obj + 0x100) || !firstPersonAim()) {
        s_turnYaw = s_turnPitch = 0.f;
        return;
    }
    const int dy = int(s_turnYaw), dp = int(s_turnPitch);  // (whole units; the rest waits)
    s_turnYaw -= float(dy);
    s_turnPitch -= float(dp);
    const u32 yaw = s_viewYawIsFacing ? obj + kViewFacing : yawAddr;
    if (dy) wr16(yaw, u16(int(s16(rd16(yaw))) + dy));
    if (dp) wr16(pitchAddr, u16(s16(std::clamp(int(s16(rd16(pitchAddr))) + dp, kPitchUp, kPitchDown))));
}

void hle_FirstPersonView(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("FirstPersonView"));
    if (!orig) fatal("hle_FirstPersonView: FirstPersonView is not hooked at its symbols.txt address");
    static const u32 yawAddr = gameSym("FirstPersonYaw");
    static const u32 pitchAddr = gameSym("FirstPersonPitch");
    const u32 obj = c.r[3];
    if (ownAimWanted() && yawAddr && pitchAddr && isMem1(obj) && isMem1(obj + 0xB00)) {
        if (!s_ownAim) firstPersonAimFrom(s16(rd16(obj + kViewFacing)), s16(rd16(pitchAddr)));
        const u16 yaw = u16(s16(int(std::lround(s_ownYaw)))), pitch = u16(s16(int(std::lround(s_ownPitch))));
        if (fps::freeAct())
            for (u32 a : {obj + kViewFacing, obj + kViewTurnTarget}) wr16(a, yaw);
        for (u32 a : {obj + kViewTargetYaw, yawAddr}) wr16(a, yaw);
        for (u32 a : {obj + kViewTargetPitch, pitchAddr}) wr16(a, pitch);
        if (input::shooterAiming()) s_aimSession = true;
        s_ownLastYaw = s16(yaw);
        s_ownLastPitch = s16(pitch);
        s_ownLastAt = viRetraceCount();
        static bool logged = false;
        if (!logged) {
            logged = true;
            logf("fps", "aiming: the view's angles are the player's (the game's auto-aim does not turn it)");
        }
    } else {
        s_ownAim = s_aimSession = false;
    }
    orig(c);
    if (!yawAddr || !isMem1(obj) || !isMem1(obj + 0x100)) return;
    s_viewObj = obj;
    const bool facing = rd16(yawAddr) == rd16(obj + kViewFacing);
    if (facing != s_viewYawIsFacing) {
        s_viewYawIsFacing = facing;
        static int lines = 0;
        if (lines++ < 10)
            logf("input", "first-person view: its yaw %s (raw mouse look turns that)",
                 facing ? "follows Snake's facing" : "is its own");
    }
}

// --- Skip the mission log (setting skip_mission_log; the user, 2026-12-21 and 2026-12-29) --------------
// Once a save is read the load screen puts up "Read Mission Log?" and waits (LoadMenuUpdate r3, the decompilation's
// CardScreen: state kCardWorks -> kCardLoaded). With the setting that step is left out: as the game goes to the question,
// its movement (the last one queued) and its text are taken back, and what the game does for NO is done in the same
// frame - the title screen ends, the script's function gets 0, the chosen row and the slot's mark leave. The same
// offsets and names of movements in every release.
void hle_LoadMenuUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("LoadMenuUpdate")), titleSend = lookupFn(gameSym("TitleSend"));
    if (!orig) fatal("hle_LoadMenuUpdate: LoadMenuUpdate is not hooked at its symbols.txt address");
    constexpr u32 kKind = 0x34, kQueue = 0x40, kQueueWrite = 0x68, kIsTwoLines = 0x70, kResult = 0x88, kState = 0x8C, kHasText = 0x90,
                  kFirst = 0x134, kSlot = 0x340, kChosen = 0x434A, kSize = 0x13E60;  // (CardScreen)
    constexpr u32 kKindLoads = 0, kWorks = 9, kLoaded = 10, kLeaves = 19;
    constexpr u32 kTitleEnd = 7;
    constexpr u32 kQuestionComes = 0xF394B1, kRowLeaves = 0xA4E93A, kMarkLeaves = 0x5A7E60;  // (+ the row, + the slot)
    const u32 self = c.r[3];
    const bool works = settings::get().skipMissionLog && titleSend && isMem1(self) && isMem1(self + kSize) &&
                       rd32(self + kKind) == kKindLoads && rd32(self + kState) == kWorks;
    orig(c);
    if (!works || rd32(self + kState) != kLoaded) return;
    u32 write = rd32(self + kQueueWrite);
    const u32 last = (write + 9) % 10;
    const u32 row = u32(s8(rd8(self + kChosen))) - rd32(self + kFirst), slot = rd8(self + kSlot);
    if (write >= 10 || rd32(self + kQueue + 4 * last) != kQuestionComes || row > 8 || slot > 1) {
        logf("game", "Read Mission Log?: the load screen is not as expected, the question stays");
        return;
    }
    write = last;
    for (const u32 movement : {kRowLeaves + row, kMarkLeaves + slot}) {
        wr32(self + kQueue + 4 * write, movement);
        write = (write + 1) % 10;
    }
    wr32(self + kQueueWrite, write);
    wr32(self + kHasText, 0);
    wr32(self + kIsTwoLines, 0);
    wr32(self + kResult, 0);
    wr32(self + kState, kLeaves);
    c.r[3] = kTitleEnd;
    titleSend(c);
    logf("game", "Read Mission Log?: not asked (setting skip_mission_log)");
}

// --- Run on diagonals (issue #12) ------------------------------------------------------------
// The game clamps each controller's sticks to circles (the SDK's PADClampCircle: the main stick to
// 56 past a dead zone of 15) and its pad update (7F3CAA00) turns them into a PS2 pad's readings:
// 255 per 56, and a "pressure" for each direction. Snake runs only when one direction reads near
// full - the engine is MGS2's, made for a PS2 stick that reaches its corners - so a full push to a
// diagonal (39, 39: 177 each) walks: 1,600 units a second against 3,900 straight, measured with
// the keyboard and a scripted pad (a known bug of the original; speedrunners use the D-pad). With
// the setting each main stick goes from the circle to a square after the clamp: the same direction,
// its larger axis as far out as the push is (a full push: 56 on it, 255 for its direction).
void hle_PADClampCircle(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("PADClampCircle"));
    if (!orig) fatal("hle_PADClampCircle: PADClampCircle is not hooked at its symbols.txt address");
    applyFirstPersonTurn();  // (raw mouse look, above: at the start of the frame)
    coop::frame(c);          // (online co-op: what the partner's game sent)
    fps::frameStart();       // (strafing while aiming: turned toward the push before the game moves him)
    const u32 status = c.r[3];
    orig(c);
    if (!settings::get().diagonalRun || !status) return;
    static const u32 region = gameSym("PadClampRegion");
    const int radius = region ? int(rd8(region + 8)) : 56;
    for (u32 i = 0; i < 4; i++) {
        const u32 p = status + i * 12;  // PADStatus: buttons, stick x / y, C-stick x / y, triggers, A / B, err
        if (rd8(p + 10) != 0) continue;  // no controller there (the clamp leaves those alone too)
        const int x = s8(rd8(p + 2)), y = s8(rd8(p + 3));
        const int big = std::max(std::abs(x), std::abs(y));
        if (x == 0 || y == 0) continue;
        const float k = std::sqrt(float(x * x + y * y)) / float(big);
        const int nx = std::clamp(int(std::lround(float(x) * k)), -radius, radius);
        const int ny = std::clamp(int(std::lround(float(y) * k)), -radius, radius);
        wr8(p + 2, u8(s8(nx)));
        wr8(p + 3, u8(s8(ny)));
        static bool told = false;
        if (!told) {
            told = true;
            logf("input", "run on diagonals: the stick's %d, %d reaches the game as %d, %d (a square, as a PS2 stick)", x, y,
                 nx, ny);
        }
    }
}

// --- Psycho Mantis reads the memory card ---------------------------------------------------------
// As his fight begins, his actor (0x710 bytes) has the game scan both memory card slots (7F31C3B4
// starts it: 7F31C158 probes and mounts, 7F31C0A8 counts this game's files, 7F31BFB4 the files of
// four other games - Super Smash Bros. Melee, Super Mario Sunshine, The Wind Waker and Eternal
// Darkness, game codes GAL / GMS / GZL / GED in any region, table 7F489CF0). The results land at the
// actor + 0x6F8: [0] a card is there, [1] saves of this game, [2] how many files, [3..6] the four
// games' file counts. MantisReadCard (7F04E08C; r3 his actor, r4 0 at its first call) is what he
// says about them: no card is a line of its own, and each game found is another; then the saves
// the game has counted (the record + 0x15E, the rank's figure): more than 8 is another line than 8
// or fewer. Settings mantis_card / mantis_saves (the GAMEPLAY tab): the scan's results as chosen,
// written before his first read; the save count as chosen only while his reading runs (the rank
// keeps the real one).
static const char* const kMantisGames[] = {"Super Smash Bros. Melee", "Super Mario Sunshine", "The Wind Waker",
                                           "Eternal Darkness"};
void hle_MantisReadCard(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("MantisReadCard"));
    if (!orig) fatal("hle_MantisReadCard: MantisReadCard is not hooked at its symbols.txt address");
    const settings::Settings& s = settings::get();
    const u32 res = c.r[3] + 0x6F8;
    // (the actor starts this only once the scan has finished, 7F04D610: these writes are the last)
    static u32 s_logged = 0;  // the actor last logged: one set of lines per fight
    const bool log = c.r[4] == 0 && c.r[3] != s_logged;
    if (c.r[4] == 0 && isMem1(c.r[3]) && isMem1(res + 7)) {
        if (log) logf("game", "Psycho Mantis reads the memory card: %s; saves of this game %u (%u files); Melee %u, Sunshine %u, "
                     "Wind Waker %u, Eternal Darkness %u files",
             rd8(res) ? "a card" : "no card", rd8(res + 1), rd8(res + 2), rd8(res + 3), rd8(res + 4), rd8(res + 5),
             rd8(res + 6));
        if (s.mantisCard == settings::kMantisCardCount - 2) {
            wr8(res, 0);
            if (log) logf("game", "  as set: no memory card");
        } else if (s.mantisCard >= 0) {
            wr8(res, 1);
            for (int g = 0; g < 4; g++) wr8(res + 3 + g, s.mantisCard == 4 || s.mantisCard == g ? 1 : 0);
            if (log) logf("game", "  as set: a save of %s", s.mantisCard == 4 ? "all four" : kMantisGames[s.mantisCard]);
        }
    }
    const u32 rec = s.mantisSaves >= 0 ? statusRecord() : 0;
    const u32 real = rec ? rd16(rec + recOff(kSaves)) : 0;
    if (rec) {
        const u32 shown = s.mantisSaves ? 20 : 3;
        if (log) logf("game", "  saves he counts: %u as set (the game's own %u)", shown, real);
        wr16(rec + recOff(kSaves), shown);
    }
    if (log) s_logged = c.r[3];
    orig(c);
    if (rec) wr16(rec + recOff(kSaves), real);
}

static void areaRingTick();  // (below, with firstPersonAim)

// Every retrace (hw.cpp onVi): the cheats, and a [state] line whenever the area changes.
void gameStateTick() {
    static std::string last;
    static u32 n = 0;
    bootSkipTick();
    rollSkipTick();
    progressTestTick();
    cheatsTick();
    areaRingTick();
    {  // gyro aiming and Invert Y: in first-person view only (firstPersonAim, below)
        static bool was = false;
        static int lines = 0;
        const bool fp = firstPersonAim();
        gyro::setFlight(fp);
        if (fp != was && lines < 60) {
            lines++;
            logf("state", "first-person view %s%s", fp ? "on" : "off", lines == 60 ? " (no more of these lines)" : "");
        }
        was = fp;
    }
    if (++n % 15) return;  // (four times a second is enough)
    codecOpen();  // (its "codec closed" line)
    // Widescreen HUD at the screen edges (the setting): in play and in cutscenes. Aurora moves 2D
    // pieces that sit clearly at one side of the 4:3 frame (the life bar, the radar; the intro's
    // scanner: its scale and readouts, its frame bars stretched to join them) out to that edge of
    // the wide one; title screens and menus keep their 4:3 layout, and so do all-2D screens such
    // as the codec (menu.cpp hudFrameEnd).
    {
        const std::string a = stageName("StageSlotA"), b = stageName("StageSlotB");
        const std::string& cur = a.empty() ? b : a;
        const char* kind = stageKind(cur);
        s_inPlay = !strcmp(kind, "in play");
        s_inScene = !strcmp(kind, "cutscene");
        s_inTitle = !strcmp(kind, "title and menus");
        // Android: the first title screen of a start after the app was left in play: the menu offers
        // to resume (a suspend state, savestate.cpp)
        if (static bool offered = false; s_inTitle && !offered) {
            offered = true;
            gfx::offerResume();
        }
        s_runOn = !cur.empty() && cur != "init" && cur != "demo50a" && !s_inTitle;
        gfx::setHudAnchoring(settings::get().hudEdges && (s_inPlay || !strcmp(kind, "cutscene")));
        // Discord Rich Presence: the area in play (RetroAchievements' name for stages the port has
        // none for), the codec, cutscenes, the title
        using discord::Phase;
        const Phase phase = s_inPlay ? Phase::Play : s_inScene ? Phase::Cutscene : s_inTitle ? Phase::Title : Phase::Booting;
        const bool known = *discord::areaName(cur);
        discord::gameUpdate(phase, cur, s_inPlay && codecOpen(), s_inPlay && !known ? ra::richPresenceArea() : std::string());
    }
    const std::string now = areaText();
    if (now == last) return;
    last = now;
    logf("state", "%s", now.c_str());
}

// --- widescreen: the game's own views at the display aspect --------------------------------
// The aspect the frame is rendered at (menu.cpp sets it every frame: the setting's or the
// window's, 4:3 for the original).
double s_gameAspect = 4.0 / 3.0;
void setGameAspect(double aspect) { s_gameAspect = aspect > 0.5 ? aspect : 4.0 / 3.0; }

// MakeProjection(out matrix r3, zoom f1, horizontal scale f2, vertical scale f3, center offset
// f4 / f5, depth range f6 / f7 and f8 / one on the stack) builds a view's projection as a
// uniform zoom times the projection proper. Every 3D view the game sets up comes through it
// (ViewSetup at stage load; the dock: m00 2.0, m11 2.667), always at exactly 4:3: the
// horizontal scale is 0.75 of the vertical one. Aurora widened those on the GPU, but the game
// still culled for 4:3 - objects at the sides of a wide picture could go missing.
// In widescreen the horizontal scale (and its center offset) shrinks by 4:3 over the display
// aspect: the game projects and culls for the wide view itself, and Aurora is told this aspect
// is already widened (noteWidenedAspect) so it shows the projection as it is.
void hle_MakeProjection(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("MakeProjection"));
    if (!orig) fatal("hle_MakeProjection: MakeProjection is not hooked at its symbols.txt address");
    const double a = s_gameAspect;
    const double sx = c.f[2], sy = c.f[3];
    if (a > 4.0 / 3.0 + 0.01 && sx > 0.0 && sy > 0.0 && std::fabs(sx / sy - 0.75) < 0.005) {
        // 16:9 and wider: the 4:3 view widened to the display's aspect. Narrower widescreen (16:10,
        // issue #44): 16:9's view across and more of it up and down, as native widescreen games do
        // (widened only by the aspect, 16:10 showed less at the sides than 16:9).
        const double wide = 16.0 / 9.0;
        const double kx = (4.0 / 3.0) / std::max(a, wide), ky = std::min(a / wide, 1.0);
        c.f[2] = sx * kx;
        c.f[4] *= kx;
        c.f[3] = sy * ky;
        c.f[5] *= ky;
        gfx::noteWidenedAspect(float(a));
        static int logged = 0;
        if (logged++ < 6)
            logf("wide", "view projection for %.4f (from %08X): horizontal scale %.4f -> %.4f, vertical %.4f -> %.4f", a, c.lr,
                 sx, c.f[2], sy, c.f[3]);
    }
    orig(c);
}

void hle_XfbToTexture(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("XfbToTexture"));
    if (!orig) fatal("hle_XfbToTexture: XfbToTexture is not hooked at its symbols.txt address");
    const u32 rmode = rd32(gameSym("XfbRenderModePtr"));
    const u32 w = rmode ? rd16(rmode + 4) : 0, xfbHeight = rmode ? rd16(rmode + 8) : 0;
    const bool black = rd32(gameSym("XfbToTextureBlack")) != 0;
    const u32 dest = c.r[4], textureHeight = rmode ? rd16(rmode + 6) : 0;
    pipeSync();  // (what the game has drawn so far reaches the renderer first)
    if (!black) gfx::readXfbToRam(c.r[3], w, xfbHeight);
    orig(c);  // Convert YUYV to tiled RGB565 in guest RAM.
    gfx::codecSnapshotWritten(dest, w, textureHeight, black);
    if (s_inPlay) {
        if (!s_codec) logf("state", "codec open");
        s_codec = true;
        s_codecAt = viRetraceCount();
    }
}

// DVDChangeDiskAsync(command block r3, disc ID r4, callback r5): the SDK's disc change. The game
// asks for disc 2 this way near the middle of the story (and for disc 1 when a save from it is
// loaded on disc 2); the ID's byte 6 is the disc number it wants. The drive model (hw.cpp) then
// changes the disc by itself: the player never swaps anything.
void hle_DVDChangeDiskAsync(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("DVDChangeDiskAsync"));
    if (!orig) fatal("hle_DVDChangeDiskAsync: DVDChangeDiskAsync is not hooked at its symbols.txt address");
    const u32 id = c.r[4];
    if (id) diWantDisc(int(rd8(id + 6)));  // (before the request: its first command stops the motor)
    orig(c);
}

// --- both discs as one -------------------------------------------------------------------------
// With both discs' images found the drive holds all of the game's data as one disc
// (src/common/disc_merge.h), and the game never has to change discs. Its scripts still say which
// disc a stage is on: when that is not the number of the one in the drive, the load command puts
// the load off (StageLoadAskDisk: r3 the load, r4 1 / 2) and goes to the stage "disk1" / "disk2",
// which asks for the disc and then goes on with the load. Here the load starts at once.
namespace {
// the game's hash of a name (NameHash)
u32 nameHash(const std::string& s) {
    u32 h = 0;
    for (const char c : s) h = ((h << 5 | h >> 19) + u8(c)) & 0xFFFFFF;
    return h ? h : 1;
}
constexpr u32 kStage = 0xE0, kStagesBefore = 0xE8, kStageBefore = 0xF8;  // status record: hashes; the last four
}  // namespace

void hle_StageLoadAskDisk(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StageLoadAskDisk")), start = lookupFn(gameSym("StageLoadStart"));
    if (!orig) fatal("hle_StageLoadAskDisk: StageLoadAskDisk is not hooked at its symbols.txt address");
    const u32 disc = c.r[4], rec = gameSym("StageSlotA");
    if (!discBoth() || !start || !rec) {
        orig(c);
        return;
    }
    const u32 before = rec + recOff(kStagesBefore), running = rd32(rec + recOff(kStage));
    u32 was[4];
    for (u32 i = 0; i < 4; i++) was[i] = rd32(before + 4 * i);
    start(c);
    // The stages before this one, as they are after a change of discs: "disk1" / "disk2" came last.
    // (Not when the game was stopped and refused the load.)
    if (rd32(before) == running && rd32(before + 4) == was[0] && rd32(before + 8) == was[1] && rd32(before + 12) == was[2]) {
        const u32 disk = nameHash("disk" + std::to_string(disc));
        wr32(before + 12, was[1]);
        wr32(before + 8, was[0]);
        wr32(before + 4, running);
        wr32(before, disk);
        wr32(rec + recOff(kStageBefore), disk);
        logf("disc", "stage %s is on disc %u: loaded without a change of discs", stageName("StageSlotA").c_str(), disc);
    }
}

// NewDiskChange: the screen that asks for a disc and then calls a function of the script. The title makes
// it for every save it loads. It compares the disc wanted with the ID in low memory, where the number
// 0xFF fits any (DVDCompareDiskID): then it shows nothing and calls the function at once.
void hle_NewDiskChange(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("NewDiskChange"));
    if (!orig) fatal("hle_NewDiskChange: NewDiskChange is not hooked at its symbols.txt address");
    constexpr u32 kDiscNumber = 0x80000006;
    const u8 was = u8(rd8(kDiscNumber));
    if (discBoth()) wr8(kDiscNumber, 0xFF);
    orig(c);
    wr8(kDiscNumber, was);
}

// DataFilePlace(file r3, sector r4) -> a place on the disc. The cutscenes' file, demo.dat (5), is another
// one on each disc, the same only at its beginning; as one disc holds both, disc 2's comes after disc 1's.
// A stage only disc 2 has means disc 2's; the stages on both discs use the common beginning only.
void hle_DataFilePlace(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("DataFilePlace"));
    if (!orig) fatal("hle_DataFilePlace: DataFilePlace is not hooked at its symbols.txt address");
    const bool demo = c.r[3] == 5;
    const u32 sector = c.r[4] & 0xFFFFFF;
    orig(c);
    if (!demo || !discBoth() || s32(c.r[3]) < 0) return;
    static const u32 stageNow = gameSym("StageNow");
    static const std::set<u32> second = [] {
        std::set<u32> s;
        for (const std::string& n : discSecondStages()) s.insert(nameHash(n));
        return s;
    }();
    const bool of2 = stageNow && second.count(rd32(stageNow));
    if (of2) c.r[3] += discDemoShift();
    logf("disc", "cutscene at sector %u of disc %d's demo.dat", sector, of2 ? 2 : 1);
}

// Whether the game puts the picture the GP is copying out to `dest` on the screen (1), or not (0); -1: not known. It ends every frame saying so
// (its 8004B8A8: 1 shown, 0 not), before the GP is let on to it. As a stage goes, it draws on without showing it: the actors are
// gone by then, the fade with them. The first of those pictures was presented here and stayed for the whole load: the intro
// faded to black and its last scene came back at full brightness, without the diver, until the title (discussion 68: "it will
// de-filter / de-populate the scene before switching the scene").
int pictureShown(u32 dest) {
    static const u32 sys = gameSym("RenderSystem");
    if (!sys) return -1;
    const u32 done = rd32(sys + 0x16F8);
    if (done >= 4) return -1;
    const u32 frame = sys + 0x58 + done * 0x18;
    if (!rd32(frame) || ((rd32(frame + 0x14) ^ dest) & 0x01FFFFFF) != 0) return -1;
    return rd32(frame + 4) != 0;
}

// --- the crawl view's dark ring -----------------------------------------------------------------
// When Snake crawls into a duct or a gap under a wall, the view goes to first person and the game
// darkens the screen toward its edges: its 2D overlay pass (OverlayDraw, 0x7F2E43A4, a draw
// callback registered at boot and called every frame; it also draws the radar's box and the
// first-person tint and head shadow) then draws a ring of 2 x 32 black quads around the middle of
// the screen with a white 8x8 texture, alpha 160 at the inner edge and 255 at the outer one,
// orthographic in the game's 1/16 pixel units - a soft gradient at 4:3. In widescreen Aurora took
// each quad for a HUD piece of its own: those out at the sides went to the screen's edges and the
// rest stayed, and the ring fell apart into hard black shards with gaps (the user's recording,
// 2026-11-26: "the black circle doesn't look right"). The pass is bracketed for the bridge
// (gx_bridge.cpp ringKind): the ring's quads go to Aurora as one full-screen layer (screen space:
// stretched to the width as a whole, as the game sizes it to the 4:3 screen), or are dropped with
// the setting crawl_shade off; the rest of the pass is drawn as before.
static void gatherBp(u32 v) {
    wr8(0xCC008000, 0x61);
    wr32(0xCC008000, v);
}
void hle_OverlayDraw(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("OverlayDraw"));
    if (!orig) fatal("hle_OverlayDraw: OverlayDraw is not hooked at its symbols.txt address");
    const bool shown = settings::get().crawlShade;
    static int logged = -1;
    if (logged != int(shown)) {
        logged = int(shown);
        logf("wide", "crawl view's shade ring %s", shown ? "drawn as one layer" : "left out (setting crawl_shade)");
    }
    // (aiming over his shoulder: the game draws what he sees through a mask or his hood over a view that is not his)
    const u32 mark = fps::aims() && settings::get().fpsMode == 2 ? 0x7E5C5240 : shown ? 0x7E5C5220 : 0x7E5C5230;
    gatherBp(mark | 1);
    orig(c);
    gatherBp(mark);
}

// --- first-person view: Invert Y and gyro aiming -----------------------------------------------
// FirstPersonFlag (bss) is 1 while the view is Snake's own: Z / RB held, and the crawl view (found
// by memory diffs in the holding cells). The look is the stick: up looks up, right turns right,
// pitch and yaw at FirstPersonPitch / FirstPersonYaw. The crawl view is left out - there the stick
// crawls ahead and turns - by its dark ring: the bridge notes the retrace the ring's bracket last held
// draws (gfx::shadeRingSeenAt; also with the ring left out).
// The pause screen (Start in play): HudWindowFlags has 0x40000 while it is up (0x0004003F; 0x800 in
// play, 0x0100180F with the codec - the cell and the Tower B roof, 2026-11-28). The first-person flag
// stays set behind it.
bool gamePaused() {
    static const u32 flags = gameSym("HudWindowFlags");
    return s_inPlay && flags && (rd32(flags) & 0x40000);
}

// Snake up against a wall (issue #51: the triggers peek around its corner there): his actor's +0x220
// is -1 away from walls and the wall's number (0x800, 0x801) from the moment he walks into one, about
// 0.3 s before the game turns the camera to him flattened against it; +0x218 then points at the wall.
// Found at the cargo dock's first wall (memory diffs walking into it and away, twice).
bool snakeAgainstWall() {
    static const u32 actorPtr = gameSym("SnakeActorPtr");
    if (!s_inPlay || !actorPtr) return false;
    const u32 actor = rd32(actorPtr);
    if (!isMem1(actor) || !isMem1(actor + 0x224)) return false;
    return rd32(actor + 0x220) != 0xFFFFFFFFu;
}

// The ring is not always the crawl view's: Communication Tower A (area17a) draws the same one all the time, its
// dark edges, and first-person view was never seen there - no mouse look, Invert Y or gyro (issue #83, "on the
// second disc"). The crawl view sets the flag as well; a ring that stays for half a second with the flag clear is
// the area's own, until it goes (every retrace: gameStateTick).
static bool s_areaRing = false;
static bool ringDrawn() {
    const u32 ring = gfx::shadeRingSeenAt();
    return ring && viRetraceCount() - ring < 10;
}
static void areaRingTick() {
    static const u32 flag = gameSym("FirstPersonFlag");
    static u32 n = 0;
    if (!s_inPlay || !flag || !ringDrawn()) {
        n = 0;
        s_areaRing = false;
    } else if (!s_areaRing && rd32(flag) != 1 && ++n >= 30) {
        s_areaRing = true;
        static int lines = 0;
        if (lines++ < 5) logf("state", "the dark ring here is the area's own, not the crawl view's");
    }
}

bool firstPersonAim() {
    static const u32 flag = gameSym("FirstPersonFlag");
    if (!s_inPlay || !flag || codecOpen()) return false;
    // (the crawl view's ring; the diving mask at the dock draws one like it, and there he stands)
    if (ringDrawn() && !s_areaRing && !fps::freeAct() && !fps::aims()) return false;
    return rd32(flag) == 1;
}

// --- the item and weapon windows -----------------------------------------------------------------
// HudWindowFlags (bss): 0x800 while the usual HUD is up (the equipped item's and weapon's boxes),
// 0x200 while the item window is open, 0x100 the weapon window (0x800 then clear); 0x1000 with them
// while the window is still opening (from the press, ~20 retraces; a quick tap ends there), when
// the usual HUD is still drawn. Found by memory diffs in the Tank Hangar. Not the triggers
// themselves: in first-person view L / R lean, with no window open (the HUD went to the other side
// and the far box into the middle).
int hudWindowSide(bool* opening) {
    static const u32 flags = gameSym("HudWindowFlags");
    const u32 f = s_inPlay && flags ? rd32(flags) : 0x800;
    const int side = (f & 0x800) ? 0 : (f & 0x200) ? -1 : (f & 0x100) ? 1 : 0;
    if (opening) *opening = side != 0 && (f & 0x1000) != 0;
    return side;
}

// Rogue Leader's passcode unlocks have no counterpart here: the menu lists none (state -1).
namespace unlocks {
const char* name(int) { return ""; }
const char* help(int) { return ""; }
int state(int) { return -1; }
void set(int, bool) {}
}  // namespace unlocks

}  // namespace rt

// --- save states ----------------------------------------------------------------------------
#include "savestate.h"
namespace rt {
void hleSaveState(state::Writer& w) {
    w.section("HLE ");
    u32 obj = 0, bits = 0, arms = 0;
    fps::saveState(obj, bits, arms);  // (first-person mode: Snake's body hidden, his first-person arms shown)
    w.pod(obj);
    w.pod(bits);
    w.pod(arms);
}
void hleLoadState(state::Reader& r) {
    r.section("HLE ");
    const u32 obj = r.get<u32>(), bits = r.get<u32>(), arms = r.get<u32>();
    fps::loadState(obj, bits, arms);
}
void hleAfterLoad() {}
}  // namespace rt
