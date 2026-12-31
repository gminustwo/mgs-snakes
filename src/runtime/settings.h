// Player settings: settings.ini in the user folder (mods::userDir), edited in the in-game menu (F1 or the
// controller's Back/Select button, see gfx/menu.cpp). Automated runs (R2_BACKGROUND,
// R2_HEADLESS, R2_INPUT) neither read nor write the file; R2_SET="key=value;..." overrides
// any setting for them (and for the player's own runs).
#pragma once
#include <array>
#include <string>

namespace rt::settings {

enum class Resolution : int { Window = 0, X1, X2, X3, X4K, Count };  // internal (EFB) resolution
// settings.ini keeps the numbers of the old list: 0 4:3, 1 16:9, 2 16:10, 3 21:9, 4 (was 32:9:
// 32:9 again), 5 match the window, 6 48:9 (added later: the menu lists it before Match window)
enum class Aspect : int { R4_3 = 0, R16_9, R16_10, R21_9, R32_9, Window, R48_9, Count };  // (stored as these numbers)
// gyro aiming (gyro.cpp): when the controller's gyro steers. Held / Paused / Toggle use gyroButton.
enum class GyroMode : int { Off = 0, Always, Held, Toggle, Paused, Count };

// The widest aspect the game is rendered at: 48:9 (three 16:9 screens side by side: 5760x1080,
// 7680x1440). A wider window gets a 48:9 frame with bars at the sides. (Red Two stopped at 21:9
// because Rogue Leader's own VM pager ran out of ARAM slots for the wider view; the SDK VM library
// here has a fixed backing store for all of its virtual memory, so a wider view only swaps more.)
inline constexpr float kMaxAspect = 48.f / 9.f;

// The game's button prompts (gfx/button_icons.cpp): Auto shows PlayStation symbols while port 1's
// controller is a PlayStation one and Xbox buttons otherwise; Xbox / PlayStation always those;
// GameCube the game's own. settings.ini: button_prompts=auto|xbox|playstation|gamecube (the
// older xbox_buttons=1/0 reads as auto / gamecube).
enum class ButtonPrompts : int { Auto = 0, Xbox, PlayStation, GameCube, Count };

// How the view's turn rate in first person follows the control stick (input.cpp mainStickToGame):
// GameCube passes the stick to the game as it is (its own response: in proportion up to 80% of the
// stick, then full speed), Linear spreads that over the whole stick, Smooth grows with the
// deflection to the power 1.5. settings.ini: stick_curve=smooth|linear|gamecube
enum class StickCurve : int { Smooth = 0, Linear, GameCube, Count };

// Sound output (audio.cpp): Auto follows the default device's channels (the system's speaker
// setup); 5.1 / 7.1 play the game's Pro Logic II surround on speakers of their own, stereo plays
// it matrix-encoded (a receiver's Pro Logic II decoder unfolds it). settings.ini:
// speakers=auto|stereo|5.1|7.1
enum class Speakers : int { Auto = 0, Stereo, Surround51, Surround71, Count };

// settings.ini's names for mantis_card (-1 first) and mantis_saves (-1 first)
// The keyboard's actions in the Master Collection layouts (input.cpp kbmApply): each plays the player's
// own key or mouse button (settings kbm_<name>; "" = the layout's, "none" = nothing)
enum KbmId : int {
    KbmUp, KbmDown, KbmLeft, KbmRight, KbmWalk, KbmCrawl, KbmPunch, KbmUse, KbmWeapon, KbmFirst, KbmItems, KbmWeapons,
    KbmPause, KbmCodec, KbmLower, KbmCamUp, KbmCamDown, KbmCamLeft, KbmCamRight, kKbmActionCount
};
inline constexpr const char* kKbmActionKeys[kKbmActionCount] = {
    "up",      "down",    "left",  "right", "walk",  "crawl", "punch",     "action",      "weapon",      "first_person",
    "items",   "weapons", "pause", "codec", "lower", "corner_up", "corner_down", "corner_left", "corner_right"};
// The controller's actions in the MGS2 layout (input.cpp mgs2Layout; issue #46): each plays the player's
// own buttons (settings pad_<name>: SDL's gamepad button names, two with a comma; "" = the layout's,
// "none" = nothing). The triggers stay the items and weapons; in menus the face buttons confirm and
// cancel by position.
enum PadId : int { PadWeapon, PadPunch, PadCrawl, PadAction, PadFirst, PadAimMove, PadPause, PadCodec, kPadActionCount };
inline constexpr const char* kPadActionKeys[kPadActionCount] = {"weapon",       "punch",    "crawl", "action",
                                                                "first_person", "aim_move", "pause", "codec"};
inline constexpr const char* kMantisCardNames[] = {"card", "melee", "sunshine", "windwaker", "eternaldarkness", "all", "none"};
inline constexpr int kMantisCardCount = 7;
// The game's text and subtitle language (setting language; hle_BootStartGame): "game" = the disc's
// own (USA English, Japan Japanese, Europe English), else the game's language number (index 1-6 ->
// 1 English, 2 French, 3 German, 4 Italian, 5 Spanish, 7 Japanese)
inline constexpr const char* kLanguageNames[] = {"game", "english", "french", "german", "italian", "spanish", "japanese"};
inline constexpr int kLanguageCount = 7;
inline constexpr int kLanguageGameValue[] = {0, 1, 2, 3, 4, 5, 7};
inline constexpr const char* kMantisSavesNames[] = {"game", "few", "many"};

struct Settings {
    // start: the launcher (the settings menu before the game boots, gfx/menu.cpp) or straight
    // into the game. On until the player turns it off; --launcher / R2_LAUNCHER=1 show it anyway.
    bool launcher = true;
    // At start, ask GitHub whether a newer release is out (update.cpp); the menu offers it.
    bool checkUpdates = true;
    // Discord Rich Presence (discord.cpp): the player's Discord profile shows the area Snake is in
    // and what he is doing, through the Discord app on this computer. Off: nothing goes to Discord.
    bool discordPresence = true;
    // Online co-op (coop.cpp; the CO-OP page): the name the partner sees, whether a hosted game is in the list of open
    // games (else only its code finds it), and whether the two computers may connect directly (each then learns the
    // other's internet address; else everything goes through a relay)
    std::string coopName = "Snake";
    bool coopListed = false, coopDirect = false;
    // Disc 1's image chosen in the launcher (its disc page): used at every start unless --disc
    // gives another; empty or unusable: found next to the program, else asked for.
    std::string discPath;
    // Disc 2's image chosen on the launcher's disc page (any folder). Empty or unusable: the one next
    // to disc 1, else one in the usual folders (main.cpp discFindSecondFor).
    std::string disc2Path;
    // display
    bool fullscreen = false;
    // Fullscreen for this session only, not saved: started from RecompLauncher's Big Picture mode
    // (RECOMPLAUNCHER_MODE=bigpicture) with the setting off. F11 or the menu's Fullscreen row ends it
    // (and saves the player's choice). fullscreenNow() is what the window does.
    bool fullscreenSession = false;
    Resolution resolution = Resolution::Window;
    Aspect aspect = Aspect::Window;  // (4:3 up to 2.0.0, whose settings files keep it: the window is 16:9 now)
    bool hudEdges = true;  // widescreen: the flight HUD at the screen edges
    // A controller's buttons (input.cpp): 0 as in Metal Gear Solid 2 (Master Collection) - in play A
    // crouches, X uses the weapon, Menu pauses, View opens the codec; menus A confirm, B cancel - read
    // by position on any controller; 1 the GameCube buttons as bound (the Controls page's rows)
    int buttonLayout = 0;
    // The keyboard and mouse (input.cpp kbm): 0 Metal Gear Solid 2's Master Collection layout B (keyboard
    // and mouse: the weapon on the left click, first person on the wheel click or C, the view with the
    // mouse), 1 its layout A (keyboard; the mouse looks in first person), 2 the GameCube buttons as bound
    // (the Controls page's keyboard rows). mouseSpeed: first-person mouse look, percent of the default.
    int keyboardLayout = 0;
    // lowering a drawn weapon without firing (the game: Y pressed with A held, A let go first): a
    // controller's stick click does it, as the Master Collection's L3 - 0 off, 1 L3, 2 R3, 3 either
    int lowerWeapon = 1;
    int mouseSpeed = 100;  // 25..400
    // Raw mouse look (issue #5): the mouse turns the first-person view directly (hle_game.cpp), straight
    // into the game's view angles, with no top speed. Off: through the game's stick (at most ~200
    // degrees a second, a faster move caught up over the next frames).
    bool mouseRaw = true;
    bool tileMenus = true;  // widescreen: menu backgrounds continue into the sides
    // The game's own dither: a screen-space texture blended over every frame, sized for 640x480;
    // above that it shows as a coarse grid (the Hoth sky). Off like Dolphin's "Disable Dithering" code.
    bool gameDither = false;
    // CRT gamma correction when presenting, percent: 100 the full filter (MGSHDFix's for the Master
    // Collection: component video into a calibrated Sony PVM), 0 off, up to 200 stronger
    int crtGamma = 100;
    int fps = 60;  // 60, 90, 120 or 144: the emulated retrace rate
    bool showFps = false;
    // Speedrun displays (issue #64; menu.cpp, drawn over the game): the game's own play time (the one its
    // saves and the results screen show) and the controls as the game gets them. 0 off, else a place on
    // the screen (kOverlayPlaceNames)
    int gameTime = 0, inputDisplay = 0;
    // The game holds still while the port's menu is open in play (gx_bridge.cpp pauseWhileMenuOpen;
    // issue #27): no time passes for it, as on the console's own pause
    bool pauseInMenu = true;
    // Keep the mouse in the window (issue #57): in play with the keyboard and mouse, the pointer stays
    // inside the game's window (SDL's mouse grab), so it cannot wander to another monitor or click a
    // window behind a borderless fullscreen one; menus, another window in front and the controller let
    // it go (input.cpp kbmApply)
    bool confineMouse = true;
    // V-Sync: 1 each frame waits for the display's refresh (Aurora's Fifo present mode); 0 frames go
    // out as soon as they are ready (Mailbox: no tearing where the system has it, else Immediate); the
    // game paces itself on the emulated retrace either way. -1 Auto (the default; issue #45): on where
    // every frame crosses from the graphics chip the game renders on to another that drives the display
    // (a laptop's dedicated and integrated chips: sysinfo framesCrossGpus - one such laptop ran the dock
    // at 24 fps with it off and 54 with it on), else off
    int vsync = -1;
    // Multisample anti-aliasing: 1 (off) or 4 samples (WebGPU allows no other count); Aurora sets
    // it up when it starts, so a change applies from the next start
    int msaa = 1;
    // NVIDIA DLSS (gfx/dlss.cpp; discussion #69; Windows, Direct3D 12, RTX cards): 0 off, 1 DLAA (the 3D
    // picture at its full size, smoothed), 2 quality, 3 balanced, 4 performance, 5 ultra performance
    // (drawn smaller and scaled up). In place of MSAA, which is off with it
    int dlss = 0;
    // Anisotropic filtering forced on mipmapped, filtered textures: 1 (off: the game's own), 2, 4,
    // 8 or 16 (Aurora patch 0030; applies at once)
    int anisotropy = 1;
    // While a shader compiles, a generic one (Aurora's ubershader) draws the object instead of it
    // being skipped (Dolphin's hybrid ubershaders). Without it a shader never seen before on this
    // PC skips its objects for a few frames: flicker all through a first playthrough (issue #7).
    // On by default (since 1.2): its pipelines take ~20 s to compile once (8 workers here), then
    // load from the cache in under a second. Off on a Steam Deck's first start (slower to compile
    // there) and in automated runs (their shader cache stays as it was).
    bool ubershaders = true;
    // Every shader in the cache compiled before the game starts ("PREPARING SHADERS",
    // gx_bridge.cpp precompileShaders). Off: the game starts at once and they compile while it
    // runs (objects whose shader is not ready yet are skipped for a few frames: pop-in).
    bool precompileShaders = true;
    // SteamOS: the CPU governor "performance" while the game runs, the one found at start again
    // when it quits (cpu_speed.cpp; a Steam Deck otherwise held the game at 30 fps at 2.4 GHz)
    bool fullCpuSpeed = true;
    // audio
    int volume = 100;            // master volume, 0..100 (output gain (volume/100)^2)
    bool backgroundAudio = true;  // keep playing while the window is in the background
    Speakers speakers = Speakers::Auto;
    // game
    // The black bars of cutscenes and event cameras (setting no_letterbox): 0 kept, 1 left out (the whole
    // picture behind them shows), 2 fill - in widescreen the band between them zoomed to the screen's
    // height, the sides opening up (issue #43: what the bars hid stays hidden); at 4:3 the bars stay
    int noLetterbox = 0;
    // The crawl view's dark ring (first person in a duct or a gap under a wall; hle_ShadeRingDraw):
    // shown as the game draws it (a soft gradient toward the screen's edges), or left out
    bool crawlShade = true;
    bool skipLogos = false;      // boot straight to the title screen (past the logos and the intro)
    // Android: leaving the app in play saves a state of its own (the suspend slot); the next start
    // offers to resume it (savestate.cpp, gfx/menu.cpp)
    bool autoSuspend = true;
    // Android comforts (gx_bridge.cpp, gyro.cpp, gfx/touch.cpp, TwinSnakesRecompActivity.java):
    bool matchRefresh = true;     // tell Android the game's frame rate (a 120 Hz screen runs at 60 for it)
    bool homeShortcuts = true;    // the app icon's long-press shortcuts: resume, a save state
    bool followGameMode = true;   // Android's Game Mode: Battery caps the internal resolution at 480p
    bool coolDown = true;         // a hot phone (Android's thermal status): the resolution steps down a while
    bool phoneGyro = true;        // first-person aiming with the phone's own gyro (no controller with one)
    bool touchContext = true;     // touch controls: only the buttons that apply (cutscene, codec, menus, play)
    bool touchFpToggle = true;    // touch controls: a tap on FIRST PERSON stays in it until the next tap
    bool touchSwipe = true;       // touch controls: slide on ITEMS / WEAPONS to step through the window; a flick swaps
    // The staff roll at the end ends as it starts (issue #64; hle_StaffRollUpdate): the game goes on to the
    // scenes after it and the results
    bool skipCredits = false;
    // The question after a save loads, "Read Mission Log?", left out (hle_LoadMenuUpdate)
    bool skipMissionLog = false;
    // First-person mode (fps_mode.cpp): in play the camera is Snake's eyes and the right stick or the mouse looks around;
    // the codec, cutscenes, menus and the game's own first-person view keep the game's camera
    int fpsMode = 0;  // 0 the game's camera, 1 first person, 2 over the shoulder (fps_mode.cpp)
    // ... its controls on a controller (input.cpp shooterPad): as first-person shooters (L2 raises the weapon, R2
    // fires, L1 items, R1 weapons, R3 the game's own first-person view), or the usual ones (false)
    bool fpsShooter = true;
    // ... over the shoulder: how far behind Snake the view sits, in centimeters (the game's units are millimeters)
    int shoulderDistance = 90;
    // ... the dot in the picture's middle, where he looks and shoots: 0 always, 1 only while a weapon is aimed, 2 never
    int fpsReticle = 0;
    // The first-person view button (R3 in the shooter controls, RB / Z else) as a switch: a press turns the view on, the next
    // one off; off: the view lasts while it is held, as the game's
    bool firstPersonToggle = false;
    // ... Snake's body in view (fps_mode.cpp: the view ahead of his face): looking down shows him; his own animations
    // were not made for it (his raised arm, his swinging arms and leaning head cross the view), so off by default -
    // none of him, as the game's own first-person view
    bool fpsBody = false;
    // The GameCube port the player's controller (and keyboard) is plugged into, 1-4: Psycho Mantis
    // reads the mind of a player on port 1 (the game's own hint: move it to port 2). Not saved: every
    // start is on port 1.
    int controllerPort = 1;
    // The keyboard and mouse: each action's own inputs (KbmId; names as SDL calls the keys, "Mouse
    // Left/Right/Middle/X1/X2"; "" the layout's), and aiming with the right mouse button (left click
    // fires, punches without it; issue #33)
    std::array<std::string, kKbmActionCount> kbmBinds{};
    // The controller's buttons for the MGS2 layout's actions (PadId; SDL's button names, "" the layout's)
    std::array<std::string, kPadActionCount> padBinds{};
    bool aimMouse = false;
    // HDR output (menu.cpp hdrTick, Aurora patch 0060; Windows, a display in HDR mode): the picture's
    // highlights expanded toward hdrPeak nits (0: the display's peak, at most 1000), its white and
    // the menus at hdrPaper nits (0: the brightness Windows gives SDR content on that display)
    bool hdr = false;
    int hdrPeak = 0, hdrPaper = 0;
    // The language of the game's text and subtitles (kLanguageNames index; 0 = the disc's own): the
    // game picks it at start, so a change applies from the next start. Voices stay English (Japan:
    // as on its disc).
    int language = 0;
    // Play as another character (chars::kList index, character_list.h; 0 = Snake): his body is theirs,
    // from the next stage load (character_swap.cpp)
    int playAs = 0;
    // The player's copies of Metal Gear Solid 2 and 3 their characters are read from (characters.cpp): a disc image, or the
    // Master Collection's folder. Empty: looked for (Steam's libraries, the user folder's "characters")
    std::string mgs2Path, mgs3Path;
    // What Psycho Mantis finds on the memory card (hle_MantisReadCard): -1 the card as it is, 0-3
    // a save of Super Smash Bros. Melee / Super Mario Sunshine / The Wind Waker / Eternal Darkness,
    // 4 all four, 5 no memory card at all
    int mantisCard = -1;
    // The saves he counts (the game's own count, the rank's): -1 as played, 0 few (8 or fewer), 1 many
    int mantisSaves = -1;
    // Disc reads at 1 GB/s with no command overhead instead of the drive's 3 MB/s (Dolphin's "Speed up Disc Transfer
    // Rate"): the hangar + Battle of Hoth load read ~50 MiB, ~16 s of it waiting on the drive.
    // Automated runs default to the drive's speed (their input scripts are timed for it).
    bool fastDisc = true;
    // cheats (hle_game.cpp cheatsTick: applied every retrace while in play)
    bool invincible = false;    // Snake's life kept full
    bool passTorture = false;   // his life kept full in cutscene and event stages too (Ocelot's torture)
    bool infiniteAmmo = false;  // every weapon Snake has kept at its most ammo
    bool infiniteO2 = false;    // the O2 gauge kept full (underwater, gas)
    bool infiniteGrip = false;  // hanging from a ledge: the grip time does not run down
    bool noReload = false;      // the magazine in hand stays full
    bool stealthSuit = false;   // the stealth suit given (the game's reward for finishing it)
    bool bandana = false;       // the bandana given (likewise)
    // Dolphin's codes for this game, built in (cheat_list.h): bit i = cheats::kItems[i] / kWeapons[i]
    unsigned long long cheatItems = 0;  // items given and kept at their count
    unsigned cheatWeapons = 0;          // weapons given, their ammo kept at the most
    int palKey = -1;                    // the PAL key's form held: -1 the game's own, 0 none, 1 warm, 2 cold, 3 hot
    bool maxGrip = false;               // the grip level at its most (the pull-ups' 300)
    bool radarAlert = false;            // the radar's map during alerts too (hle_RadarUpdate; Dolphin's "keep radar in alert mode")
    // the end-of-game rank's figures: total time, saves, continues, kills, rations used
    bool rankLowTime = false, rankNoSaves = false, rankNoContinues = false, rank999Kills = false, rankNoRations = false;
    // RetroAchievements (achievements.cpp): softcore only. The account's name and its login token
    // (from logging in with the password in the menu, or Dolphin's RetroAchievements.ini); the
    // password itself is never stored.
    bool achievements = false;
    std::string raUser, raToken;
    bool raNotifications = true;  // pop-ups for unlocks, leaderboards, the game's progress
    bool raEncore = false;        // achievements already unlocked can trigger (and pop up) again
    // mods
    bool customTextures = true;  // texture packs in the textures folder (Dolphin's format; mods.cpp)
    bool prefetchTextures = false;  // the packs loaded into memory up front (Dolphin's prefetch; off by default, the port rules)
    // A folder anywhere (picked in the MODS page's folder browser) whose texture packs load too,
    // besides Twin Snakes Decomp's own textures folder: e.g. a pack unpacked in ~/Downloads. Empty: none.
    std::string texturesFolder;
    // file mods (folders in user/mods, file_mods.cpp) switched off in the menu, '|' between names;
    // every other folder there is on
    std::string modsOff;
    // controls
    ButtonPrompts buttonPrompts = ButtonPrompts::Auto;  // the game's on-screen button prompts (gfx/button_icons.cpp)
    // Controller sticks (input.cpp shapeStick): a round deadzone in % of the stick's travel that
    // the output rescales from (both sticks), and the control stick's sensitivity in % (output =
    // input x sensitivity, clamped: above 100 full deflection comes sooner, below it never does)
    int stickDeadzone = 15;      // 0..50 (the control stick; the C-stick has its own)
    int cStickDeadzone = 15;     // 0..50
    int cStickSensitivity = 100;  // 25..200
    int stickSensitivity = 100;  // 25..200
    StickCurve stickCurve = StickCurve::GameCube;  // the game's own response (the user's call, 2026-11-26)
    // First-person view (Z / RB held): stick up looks down and down looks up (Red Two's Invert Y,
    // its issue #59). Not in the crawl view, where up crawls ahead (input.cpp poll).
    bool invertY = false;
    // A full push of the control stick runs in every direction (hle_game.cpp hle_PADClampCircle).
    // The game clamps the stick to a circle, and its engine (MGS2's, made for a PS2 stick that
    // reaches its corners) runs only when one direction reads near full: at a diagonal the circle
    // gives 177 of 255 on each and Snake walks - a known bug of the original (issue #12; speedrunners
    // use the D-pad). On: each main stick goes from the circle to a square after the clamp, in the
    // same direction. Off: as on a GameCube.
    bool diagonalRun = true;
    // Vibration strength in percent (issue #55): 0 off, 100 the strength the game's rumble had before
    // (Aurora's half of the motors' range), up to 200 (the motors' full range). input.cpp applyRumble.
    int rumble = 100;
    // Quick change on trigger taps (issue #35; input.cpp poll): in play the triggers' click (the
    // GameCube L / R button) does not reach the game, only the pull. The game quick-changes the item /
    // weapon on a short pull without the click and opens the window when the pull is held; the click
    // opens the window at once, so a full or digital trigger could never quick-change. Off: as the
    // GameCube controller (a full pull clicks).
    bool triggerQuick = true;
    // Gyro aiming (gyro.cpp): turning and tilting the controller (the Steam Deck itself, a
    // DualSense, a Switch Pro Controller) turns the view in first person, on top of the stick. The
    // button is an SDL gamepad button name (misc3 is the Deck's left stick touch; "touch" a finger
    // on a touchpad); on a controller without it the gyro uses the first of misc3, touch and
    // leftstick it has. Sensitivities are percent (100: the view turns as far as the controller).
    GyroMode gyroMode = GyroMode::Off;
    std::string gyroButton = "misc3";
    int gyroSpeedX = 100, gyroSpeedY = 100;
    bool gyroInvertY = false;
    // on-screen touch controls (gfx/touch.cpp; phones and tablets): shown after a touch; size and
    // opacity in percent; the arranged layout ("" = the default): "<control>=<x>,<y>,<scale>[,hidden]"
    // for each control the player moved, ';' between - x / y as fractions of the screen's width / height
    bool touchControls = true;
    int touchSize = 100, touchOpacity = 100;  // 60..160, 20..100
    // A touch on no button: the left half of the screen the control stick, the right half the C-stick
    // (the corner view), each centered where the thumb lands (issue #27); off: the stick near its place
    bool touchHalves = true;
    std::string touchLayout;
    // save states (savestate.cpp): the slot the hotkeys use, and the hotkeys (hotkeys.cpp), each a
    // combination held together: controller buttons by SDL name, keys by SDL key name, " + "
    // between them; empty = none
    int stateSlot = 1;
    std::string hotkeyPad[7] = {"back + rightshoulder", "back + leftshoulder", "back + dpright", "back + dpleft", "back + dpup",
                                "back + dpdown", "back + rightstick"};
    std::string hotkeyKeys[7] = {"F5", "F8", "F7", "F6", "F9", "F10", "F2"};
};
// hotkey actions (the index into hotkeyPad / hotkeyKeys)
// (HkToggleTextures: texture packs hidden / shown at once, mods.cpp toggleTexturesShown)
// (HkLogMarker: a numbered marker line in the session log, for bug reports: "marker 3 is where it went wrong")
// (HkCamera: the next camera in play, fpsMode: the game's, first person, over the shoulder)
enum HotkeyAction : int { HkSaveState = 0, HkLoadState, HkNextSlot, HkPrevSlot, HkToggleTextures, HkLogMarker, HkCamera, HkCount };
const char* hotkeyDefault(int action, bool pad);

Settings& get();
void load();  // once at startup, before anything reads the settings
bool save();  // after a change in the menu (no-op for automated runs); false: the file could not be written
inline bool fullscreenNow() { return get().fullscreen || get().fullscreenSession; }
bool firstStart();  // this start had no settings file (the first start's defaults were applied)
std::string summary();  // every setting on one line (the session log)

const char* resolutionName(Resolution r);
constexpr int kDlssModes = 6;
const char* dlssName(int mode);  // "DLAA", "QUALITY", ...
const char* aspectName(Aspect a);
const char* buttonPromptsName(ButtonPrompts p);  // as settings.ini writes it
const char* keyboardLayoutName(int layout);    // as settings.ini writes it (mc_b, mc_a, gamecube)
// where gameTime / inputDisplay go, as settings.ini writes it (index 0: off)
inline constexpr const char* kOverlayPlaceNames[] = {"off", "top_right", "top_center", "top_left", "bottom_left", "bottom_center", "bottom_right"};
inline constexpr int kOverlayPlaceCount = 7;
inline constexpr const char* kReticleNames[] = {"always", "aiming", "off"};  // fpsReticle, as settings.ini writes it
const char* lowerWeaponName(int which);        // as settings.ini writes it (off, l3, r3, both)
const char* gyroModeName(GyroMode m);
const char* speakersName(Speakers s);  // as settings.ini writes it
const char* stickCurveName(StickCurve c);  // as settings.ini writes it
inline constexpr int kGyroSpeedMin = 10, kGyroSpeedMax = 400;
float resolutionScale(Resolution r);  // Aurora frame buffer scale; 0 = the window's own size
float aspectValue(Aspect a);          // width / height (4:3 = the game's own); -1 = the window's
inline constexpr int kFpsChoices[] = {60, 90, 120, 144};
// The Twin Snakes advances its logic once per frame it draws, paced by the retrace: above 60 Hz
// it ran too fast and uneven (the dock at a 120 setting: 94-99 frames a second, half of them
// half drawn). Until a high frame rate mode is found for it (as Red Two's frame delta for
// Rogue Leader), the retrace stays at 60 whatever the setting says (the setting is kept).
inline constexpr bool kGameHighFps = false;
// The retrace rate the game runs at (hw.cpp viSetRate): 60 (59.94 Hz), or 50 for the European
// release, whose game logic counts 50 frames a second (settings.cpp).
int appliedFps(int fps);
bool palTiming();  // the disc's release is built for 50 Hz (the European release)

}  // namespace rt::settings
