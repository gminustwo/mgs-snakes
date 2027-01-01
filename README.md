# Twin Snakes Decomp

[![release](https://img.shields.io/github/v/release/gminustwo/mgs-snakes?filter=v%2A&sort=semver&display_name=tag&label=release&color=orange)](https://github.com/gminustwo/mgs-snakes/releases/latest)
[![downloads](https://img.shields.io/github/downloads/gminustwo/mgs-snakes/total?label=downloads&color=brightgreen)](https://github.com/gminustwo/mgs-snakes/releases)
[![Discord](https://img.shields.io/discord/1576049471647912086?label=Discord&logo=discord&logoColor=white&color=5865F2)](https://discord.gg/8ZPcu2gJpM)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-support-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/rengar)

A PC port of **Metal Gear Solid: The Twin Snakes** (GameCube), built on a decompilation of the game.

The game's code is in [`decomp/`](decomp) as C, written from the original function by function, and runs on a
native runtime that stands in for the console's hardware. That is the USA release; the European and Japanese
releases' code is still recompiled: translated from the disc's machine code when the port is built.

**Twin Snakes Decomp does not include any copyrighted assets.** You need your own copy of the game: disc images of
discs 1 and 2 of the same release - USA (`GGSEA4`), Europe (`GGSPA4`) or Japan (`GGSJA4`), revision 0; RVZ,
ISO/GCM (NKit ISOs too), WIA or GCZ - for the downloads as for your own build. The disc you start decides which one
runs; each has its own saves. The European release runs at 50 frames a second, as on a PAL console: its game timing
is built for 50 Hz (at 60 it ran 1.2 times too fast).

**Downloads**: Windows (zip), Linux / Steam Deck (AppImage), macOS (Apple Silicon, zip) and
Android (APK, experimental) builds are on the [Releases](../../releases) page. They contain the
game's code in compiled form, none of its data: start the program and choose your disc images
on the launcher's disc page (type or paste a path, pick it in the file dialog, or find it in the
built-in browser). Disc 2 next to disc 1 is found by itself. The USA discs run decompiled code: 18,349
of its 18,643 functions, with the rest and the other releases from the recompiler. Or build it yourself
(below), from your own disc 1. The Windows zip is portable (everything of yours
stays in its `user` folder) and brings the Visual C++ runtime with it; it needs a CPU with AVX2
(Intel Haswell / AMD Ryzen or newer) and says so otherwise. For older processors there is a
**compat** download (`-windows-x64-compat.zip`, `-x86_64-compat.AppImage`), a little slower, which
updates itself from the compat downloads.

> Status: playable on Windows, Linux (also as an AppImage for the Steam Deck) and macOS, with
> sound, widescreen and ultrawide, the port's menu, cheats, save states, texture packs, Discord
> Rich Presence and RetroAchievements; the Android build is experimental (see below). Played
> through disc 1 and into disc 2; disc 2 has had less testing.

## What's in it

The port's menu opens with F1, or Back + Start on a controller in play (Back alone elsewhere). It
fills the screen, with its pages in tabs across the top (LB / RB, Q / E or the mouse): GAME, GAMEPLAY,
DISPLAY, AUDIO, CONTROLS, CHEATS, ACHIEVEMENTS, CHARACTERS, MODS and CO-OP. In play the game holds
still while it is open (GAMEPLAY > "Pause in this menu"), and GAME starts with the quick rows: resume,
the save state slot, save and load.

- **No disc changes.** The game has both of your discs as one: it never asks for a disc, and the
  "insert disc 2" screen is gone. (With only disc 1 chosen it plays up to where the original asks
  for disc 2, and goes on once you choose it.)
- **Languages.** GAME > "Language" shows the game's text and subtitles in English, French,
  German, Italian, Spanish or Japanese on any release (the discs all carry them; the USA release
  hides its others). The voices are English.
- **Widescreen and ultrawide.** 16:9, 16:10, 21:9, 32:9 and 48:9 (three screens side by side),
  with the game's view widened (not stretched; 16:10 shows what 16:9 does across and more above
  and below, as native widescreen games do) and the HUD moved to the screen edges: life and
  O2 bars, radar, item and weapon windows, the pause screen's map. The PSG1 scope and the
  Stinger's sight keep their shape. The cutscene letterbox can be kept, removed, or filled: in
  widescreen the picture between the bars zoomed to the screen's height, opening up at the sides.
- **CRT gamma.** The picture's gamma and colors moved toward how the game looked on a CRT TV (the
  filter MGSHDFix uses for the Master Collection), at full strength by default: DISPLAY > "CRT
  gamma correction" sets it from 0% (off) to 200%.
- **NVIDIA DLSS.** On a GeForce RTX card (Windows, Direct3D 12), DISPLAY > "DLSS" smooths edges,
  fences and textures (MSAA smooths the edges of objects only) and keeps them steady in motion.
  DLAA works at the full internal resolution: the best picture. Quality, Balanced, Performance and
  Ultra Performance draw the 3D picture smaller and scale it up, for speed at high resolutions. The
  HUD, text, rain and snow are drawn over it at full size. Off by default; it takes the place of MSAA.
- **HDR.** With the display in HDR mode, DISPLAY > HDR lets lights and glows go above the
  picture's white: on Windows (Use HDR in Windows' display settings), the Steam Deck (an OLED Deck
  or an HDR TV, with HDR on in Steam's display settings) and Linux desktops that offer HDR to games.
  Highlights and paper white are set in nits (the defaults come from the display, with a reset
  button); the menus, the title and the codec stay at paper white. macOS stays SDR for now.
- **V-Sync.** DISPLAY > "V-Sync": on, each frame waits for the display's refresh; off, frames go
  out as soon as they are ready, without tearing where the system allows it. Auto (the default)
  turns it on where a laptop shows its dedicated graphics chip's frames through its other chip
  (frames got out much faster that way on one such laptop) and off elsewhere. The game keeps its
  own speed either way. If the frame rate drops in fullscreen, try another setting, and set the
  graphics driver's own V-Sync to "Use the 3D application setting".
- **Controls.** The MGS2 Master Collection layout by default (the GameCube layout is an option),
  the Master Collection's keyboard and mouse layouts (A and B; every key and mouse button can be
  changed on the CONTROLS page with the keyboard shown, and "Aim with the right mouse button" plays
  as Metal Gear Solid V: hold it to aim, left click to fire), mouse and gyro aiming in first
  person (the mouse turns the view directly, with no top speed; "Raw mouse look" off steers the
  game's stick instead), Invert Y and rebinding: in the MGS2 layout each action (weapon, punch,
  crawl, action, first person, moving with the weapon up, pause, codec) takes any controller
  button, and the GameCube layout's rows say what each button does. L3 puts a drawn weapon down without firing, as in
  the Master Collection (R3 or off in the menu; N or the right click on the keyboard), and LB held
  with the weapon up moves Snake with it aimed. A tap of LT / RT takes the item / weapon off or
  puts it back on and a hold opens the window, digital triggers and the keyboard included ("Quick
  change on taps"; off, a full pull clicks and opens the window at once, as on the GameCube); up
  against a wall they peek around its corner. Snake
  runs at a diagonal too: the original walks when the stick is pushed fully to a diagonal (Run on
  diagonals in the menu turns that back on). Button prompts (pause screen, codec, incoming calls,
  the torture) show your controller's buttons or your keys, and so do the item and weapon help
  texts ("Press X Button to use", "Press Left Click to use"; PlayStation controllers get the cross,
  circle, square and triangle symbols, drawn into the game's font), and the menus' "A Button = OK" /
  "B Button = EXIT" show the button or key that confirms and goes back. With a texture pack, a help text
  changed this way gets an HD picture of its own, as the pack's are. Vibration goes from off to 200% (100% is
  the usual strength), and with the keyboard and mouse the pointer stays inside the game's window
  in play (GAMEPLAY > "Keep mouse in window").
- **First-person and over-the-shoulder cameras (highly experimental).** The game was not made for
  them, so expect rough edges; the game's own cameras are the default. GAMEPLAY > "Camera" set to FIRST
  PERSON plays the whole game from Snake's eyes; OVER THE SHOULDER plays it from behind him, over
  his right shoulder, as far back as GAMEPLAY > "Shoulder distance" says (up to 4 m) and nearer where a
  wall is in the way. View and the right stick pressed in, or F2, changes the camera at any moment.
  The right stick, the mouse or the gyro looks around, the left stick moves him where you look, and
  his punches and actions go where you look. Shots go where the middle of the view points: the dot
  there marks it (GAMEPLAY > "Reticle": always, only while aiming, or off), and the game's auto-aim does
  not pull your aim. Aiming over the shoulder brings the view in closer, and in both views you can
  move while aiming, ahead, back or to the sides (he holds still for the moment a shot goes).

  On a controller the controls are a shooter's (GAMEPLAY > "Camera controls", SHOOTER by default): L2
  aims and R2 fires (alone, from the hip), also with the FAMAS (it fires as long as R2 is held), the
  Nikita (either stick steers the missile; letting go of L2 puts it down unfired), the PSG1 and the
  Stinger; R2 lays a Claymore or C4 and, with bare hands, grabs a guard and chokes him. L1 and R1 are
  the items and weapons (a tap changes, held opens the window; the weapon window moves with the right
  stick), and R3 is the game's own first-person view, held or switched on and off by presses (GAMEPLAY >
  "First-person view: switch"); the right stick looks around in that view too, with every kind of
  controls. The face buttons, Start and View stay. On the keyboard and mouse the right button aims
  and the left one fires. The right stick turns like a modern shooter's: fine near the middle, a turn
  that speeds up when held at the edge, and a quick, smooth stop.

  GAMEPLAY > "Snake's body" draws his own body in first person too (off by default: his animations were
  not made for it). Cutscenes, the codec, lockers, ducts and the game's other first-person views keep
  the game's own camera, and so do the moments when the game takes the controls to show you something.
- **Play as another character.** The CHARACTERS page shows every character turning in front of you
  and puts Snake's moves on their body: Meryl, Otacon, Liquid Snake, Revolver Ocelot, Sniper Wolf (also in her parka), Psycho Mantis,
  Vulcan Raven, the Ninja, Kenneth Baker, the DARPA Chief, or a Genome Soldier (arctic gear,
  parka, heavy armor or hazmat suit). The bodies are the game's own, read from your disc, with
  their own hair, coats and belt gear in place of Snake's bandana and pouches. The change applies
  at the next area or loaded save. Cutscenes keep Snake.
- **Characters of Metal Gear Solid 2 and 3.** With your own copy of those games, 35 characters of
  *Sons of Liberty* (Raiden, Pliskin, Olga, Fortune, Vamp, Fatman, Solidus and more) and 36 of
  *Snake Eater* (Naked Snake, The Boss, EVA, Ocelot, Volgin, the Cobras and more) are on the
  CHARACTERS page too. Metal Gear Solid 2 is read from the Master Collection on Steam (found by
  itself) or a PlayStation 2 disc image, Metal Gear Solid 3 from a PlayStation 2 disc image: choose
  it on the page, or put the `.iso` in the `characters` folder next to your saves. Nothing of
  either game comes with this program, and nothing is written to your copy.
- **Online co-op for two (highly experimental).** The CO-OP page opens a game for a partner, or joins
  one by its code or from the list of open games. Each of you plays your own copy of the game, and the
  two are linked: you see each other as the characters you chose, fight the same guards, raise the same
  alarm, find the same weapons and items, and go from area to area together. Someone who joins starts
  at the host's last checkpoint. Out of life, you are down for ten seconds and get up beside your
  partner; with both of you down the game is over, and Continue takes both back to the checkpoint. Both
  need the same release of the game and the same version of the port. The game was made for one player,
  so expect rough edges: guards fight the player they are nearest to, each of you sees cutscenes,
  the codec and menus alone (the game goes on for the other one), and save states are off while you are
  linked. With "Direct connection" on, each of you could see the other's internet address; with it off
  (the default) everything goes through the room service's relay.
- **Psycho Mantis.** Move the controller to port 2, 3 or 4 from the menu, and choose which games
  he finds on your memory card and how many saves he counts. The menu also has Meryl's codec
  frequency, for anyone without the case's back.
- **Cheats.** Invincibility, infinite ammo, O2 and grip, no reloading, the stealth suit and
  bandana, any item or weapon, the PAL key's form, passing Ocelot's torture, a radar that keeps
  its map during alerts, and the rank figures. Weapons that can start a fight early (the PSG1)
  ask first.
- **Texture packs.** Dolphin's packs work as they are (their `GGSEA4` folder goes in `textures`
  next to the saves; `GGSPA4`, `GGSJA4` or `GGS` too), and the menu can import the ones in
  Dolphin's folder. A pack made for one release also works on the others. Images saved without
  mipmaps get them built as they load, so the pack's textures stay smooth in the distance and
  anisotropic filtering applies to them.
- **Mods.** The MODS page lists the mods of the [mods site](https://gminustwo.github.io/mods/mgs-snakes/):
  characters, looks for the whole picture, other ways to play, controls and texture packs. They
  download, install, update, go on and off and come off again there. To put up one of your own, see
  [gminustwo/mods](https://github.com/gminustwo/mods).
- **Your own characters.** Any model with a skeleton (`.glb`, which Blender exports, or `.vrm`) can take
  Snake's place: put it in a folder of its own in `mods` with a few lines of text, and it is on the
  CHARACTERS page. [Making a character](https://github.com/gminustwo/mods/blob/main/mgs-snakes/MAKING-A-CHARACTER.md)
  says how.
- **Codes and file mods.** Gecko and Action Replay codes as Dolphin runs them (`codes.ini` next to the saves, or
  imported from Dolphin; MODS switches them), including codes that change the game's code: the
  functions they change run in an interpreter, the rest stays recompiled. File mods replace the
  disc's files without patching your disc image: each mod is a folder in `mods` next to the saves,
  with its files laid out like the disc's (or under `files`, as Dolphin extracts a disc). Patched
  disc images work too.
- **Save states, fast loading and skipped intro logos.** The game starts straight at its title
  screen.
- **For speedruns** (all off by default). The game's own play time on the screen, the one its saves
  and the results show (GAMEPLAY, "In-game time"); an input display of the controls as the game gets
  them (CONTROLS, "Input display"); and "Skip credits" (GAMEPLAY), which ends the staff roll at once and
  goes on to the scenes after it and the results.
- **RetroAchievements** (sign in through your browser, so a password manager can fill it in) and
  **Discord Rich Presence**.
- **Steam Deck.** A steady 60 fps with room to spare: without the limit, the busiest place
  measured, the Cargo Dock, runs at 84 fps on a Deck OLED. The game asks for full CPU speed while
  it runs (see Building (Linux)).
- **Session logs.** Every start writes one, for bug reports (see Reporting a problem).

**RecompLauncher.** The Windows zip, the Linux AppImages and the macOS zip carry a
`recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com) can set Twin Snakes Decomp
up: it asks for your disc 1 and disc 2 images, checks them (a disc of another region or revision,
or the discs the wrong way round or of two releases, is named as such), and Play goes straight
into the game. Its
page for the game has the port's settings (cheats under Show Advanced Options), backs up the
memory card and opens the log, mods and texture pack folders. Big Picture starts the game
fullscreen. Started from it, the game keeps everything of yours (settings, the memory card, save
states, logs, texture packs, mods) in the game's `recompdata` folder, which RecompLauncher moves
and keeps through updates, and leaves updates to it. A copy started without RecompLauncher uses
its own folder (`user`, or the ones under Reporting a problem): copy the memory card
(`saves/GGSEA4_A.raw`; Europe `GGSPA4_A.raw`, Japan `GGSJA4_A.raw`) over to bring your saves
along. For the launcher, or by hand:

```text
mgs_snakes --prepare --disc1=<disc 1 image> --disc2=<disc 2 image>   # check the discs and remember them
mgs_snakes --play [--disc1=<disc 1 image>] [--disc2=<disc 2 image>]  # straight into the game
mgs_snakes --data=<folder>                                           # everything of yours in that folder
```

Known limits:

- The game runs at 60 fps. Higher frame rates are not supported yet: the game's logic is tied to
  its frame rate.
- A save state loads only into the version that made it (on macOS, only in the same session). The
  game's own saves on the memory card are not affected.

## Building (Windows)

Requirements: Visual Studio 2022 Build Tools (C++), CMake 3.25+, Ninja, clang-cl (LLVM); for the
decompiled code also Python 3 and [MSYS2](https://www.msys2.org)'s clang
(`pacman -S mingw-w64-ucrt-x86_64-clang`; LLVM's own Windows installer may lack PowerPC).

```powershell
# 1. Build, with your disc 1 image (RVZ, WIA, GCZ, ISO or GCM)
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Disc "<your Twin Snakes disc 1.rvz>"

# 2. Run
build\windows\mgs_snakes.exe --disc "<your Twin Snakes disc 1.rvz>"
```

**The decompiled code.** The build turns [`decomp/`](decomp) into the port's code (`tools/decomp.py`) and
takes the few functions it lacks from your disc. It says "The USA release's game code: .../decomp" when it
does; without Python or a recent clang that knows PowerPC (23 works, 18 is too old) it says so and recompiles
everything. CMake's `R2_DECOMP_CLANG` and `R2_DECOMP_PYTHON` name others, `R2_DECOMP=OFF` leaves the decompiled
code out.

**Online co-op.** Its network libraries (libdatachannel, libjuice, usrsctp and Mbed TLS) are built once,
before CMake is configured: `powershell -ExecutionPolicy Bypass -File tools\build_netdeps.ps1` (Linux and
macOS: `tools/build_netdeps.sh`; Android: `tools/build_netdeps.sh --android`, on Windows from Git Bash).
Without them the port builds without co-op.

The code generated from your disc ends up in `build/` and is yours alone: never share it.
`tools\rvz.py` (Python + libzstd) can extract a disc or convert it to ISO.

`-Disc` is the USA disc 1, which every build needs. The European and Japanese releases are built
in when CMake finds their disc 1 too: add `-CMakeArgs "-DR2_DOL_GGSPA4=<Europe disc 1>",
"-DR2_DOL_GGSJA4=<Japan disc 1>"` (Linux and macOS: `-DR2_DOL_GGSPA4=...` on the build script's
command line), or put their `main.dol` and module in `orig\GGSPA4` / `orig\GGSJA4`
(`python tools\disc_extract.py <disc 1 ISO> orig\<ID>`). A build without one of them refuses that
release's discs. Their function and data names (`config/GGSPA4`, `config/GGSJA4`) come from the
USA ones: `python tools\region_match.py symbols <ID> build\windows\mgsrecomp.exe`.

For frame-rate development, set `R2_FRAME_LOG=2` before launching. The frame log reports
emulated retraces, new pictures and repeat frames separately in two-second windows. Aurora
frame ends describe work submitted by the runtime. Displayed refreshes require a display capture.

## Building (Linux)

Requirements: clang, lld, CMake 3.25+, Ninja, git, and SDL3's build dependencies (X11, Wayland,
xkbcommon, ALSA / PulseAudio / PipeWire, udev and D-Bus development packages).

```bash
tools/build_linux.sh --disc "<your Twin Snakes disc 1.rvz>"     # -> build/linux/mgs_snakes
```

On a Steam Deck the game asks SteamOS for full CPU speed while it runs (F1, DISPLAY ->
PERFORMANCE, "Full CPU speed", on by default) and puts the old setting back when it quits:
SteamOS otherwise keeps the CPU near its base clock.

## Building (macOS, Apple Silicon)

Requirements: the Xcode command line tools (`xcode-select --install`), CMake 3.25+ and Ninja
(`brew install cmake ninja`). Dawn (Metal), SDL3 and the other libraries are fetched and linked
in statically: the app needs nothing installed to run.

```bash
tools/build_macos.sh --disc "<your Twin Snakes disc 1.rvz>"     # -> build/macos/Twin Snakes Decomp.app
```

Copy `Twin Snakes Decomp.app` anywhere; disc images in the same folder as the app are found by
themselves. Settings, saves, states and logs live in
`~/Library/Application Support/Twin Snakes Recomp/`. The arm64 loader allows only
position-independent programs, so a save state loads only into the session that
made it; the game's own saves on the memory card are not affected.

If the app or the discs are in Downloads, Desktop or Documents, macOS asks once whether the app
may use that folder: allow it (System Settings > Privacy & Security > Files and Folders changes it
later). The app is signed ad hoc. A downloaded copy is quarantined: open it once, then choose
Open Anyway in System Settings > Privacy & Security (or run
`xattr -dr com.apple.quarantine "Twin Snakes Decomp.app"`). Updates: the menu says when a new
version is out and opens its page.

## Android (experimental)

The APK (`TwinSnakesDecomp-v<version>-android-arm64.apk`) is for 64-bit ARM phones and handhelds
with Vulkan 1.1 (Android 10 or newer). It is new and has had little testing on real devices:
reports are welcome. Install it, start it and choose your disc 1 image in the system's file
picker. For disc 2, open "Game discs" on the launcher's first page and use DISC 2's "Choose the
file" (the same picker; any folder, a memory card or a USB stick), or copy its image into
`Android/data/io.github.gminustwo.mgssnakes/files` over USB (that folder is also where settings,
the memory card, save states and logs are). Both are remembered for the next starts. A controller
works, and so does touch: the launcher and the menu take taps (drag a page to scroll it), and in
the game on-screen controls are named for what they do (WEAPON, PUNCH, CROUCH, ACTION, ITEMS,
WEAPONS, FIRST PERSON, CODEC), with SAVE and LOAD state buttons that take a short hold; START opens
the game's pause screen, and PAUSE holds the whole game with a card to go on, or to save or load any
of the eight states. Sliding the thumb on ITEMS or WEAPONS steps through their window, a tap on FIRST
PERSON stays in that view until the next tap, and only the buttons that apply are shown (each of
these can be turned off under CONTROLS > TOUCH CONTROLS). A touch on no button
in the left half of the screen is the control stick, in the right half the C-stick (the corner
view), each where the thumb lands. On a phone the menu is drawn larger, across the whole screen.
CONTROLS > TOUCH CONTROLS sets their size and opacity, and "Arrange controls" moves, sizes or hides
each one. A controller's vibration needs Android 12 or newer and a controller whose motors Android
can drive; with any other one the phone or tablet vibrates instead, if it can (the log's controller
line says which). The back button or gesture, or the menu button at the left, opens the menu.

Leaving the app during the game (Home, a call, the screen off) saves it as it is, and the next start
offers to go on from there: "Where you left off" at the top of the GAME tab (GAMEPLAY > "Suspend in
the background" turns this off). It works until an update, like every save state. Android deletes the
saves with the app, so the GAME tab can back them up: "Back up saves" writes the memory card and the
save states into one .zip where you choose, and "Restore saves" brings them back. "Logs" shares the
session logs with another app, for a bug report; "Save logs" writes them into a .zip on the phone.
Long-pressing the app's icon offers to resume where you left off or from the newest save state.

DISPLAY > THIS PHONE: the first start picks the internal resolution that suits the phone's graphics
chip, the screen is asked for a refresh rate that matches the game's, and the resolution steps down
for a while when the phone gets hot or Android's Game Mode for the app is set to Battery. Without a
controller that has a gyro, the phone's own aims in first person (CONTROLS).

Updates: the menu says when a new version is out and opens its page; install the new APK over the
old one.

To build it (on Windows): `powershell -ExecutionPolicy Bypass -File tools\build_android.ps1 -Disc
"<your disc 1.rvz>"` after `tools\build.ps1` (it needs the Android SDK with an NDK, build-tools,
platforms;android-35 and a JDK 17+). On Linux: `tools/build_android.sh --disc "<your disc 1.rvz>"`.

## Reporting a problem

Open an issue on the [Issues](../../issues/new/choose) page and pick **Bug report**: the form asks
for what helps. Please check the open issues first, and report one problem per issue. Ideas and
requests go to [Discussions > Feature Requests](../../discussions/categories/feature-requests),
where others can upvote them. What to have at hand for a bug report:

- **The version**: at the bottom right of the menu (F1, or the controller's Back / Select), e.g.
  "TWIN SNAKES DECOMP 2.0.1" (up to 2.0.0 under its title). Newer versions may already fix it: the
  menu offers updates at the top of its first page.
- **What happened and where**: the area (or menu, cutscene, codec call) and the moment, whether
  it happens every time, and how to get there.
- **The session log (required)**: a bug report needs the log of the play session where the
  problem happened. Every start writes a new one, named by the date and time it started, so if
  you started the game again afterwards, the newest log is from that later start: pick the right
  one by its date and time, and drag it into the issue. It's in:
  - Windows: `user\logs` next to `mgs_snakes.exe`
  - Steam Deck / Linux: `~/.local/share/Twin Snakes Recomp/logs`
  - macOS: `~/Library/Application Support/Twin Snakes Recomp/logs`
  - Android: "Logs" on the menu's GAME tab shares this session's log and the one before (1.1.4 and
    older: `Android/data/io.github.gminustwo.mgssnakes/files/logs`, over USB from a PC)
  - Started from RecompLauncher: the **Log folder** button on the game's page there

  It lists your settings, the frame rate and memory use every 30 seconds, why single pictures came late, and
  what the game was doing in a freeze or a crash. It also shows folder paths, which can include your user name: edit those
  out if you like.
- **Your setup**: the controller (and whether Steam starts the game), your display and aspect
  ratio, a texture pack if you use one, your CPU and graphics card.
- **A screenshot or a short video** for anything you can see.

## How it works

- [`decomp/`](decomp): the decompiled game, C for the console's processor, checked function by function against
  the original. `tools/decomp.py` has clang compile it for that processor and writes the result as C++ that uses
  the console's memory as the recompiled code does, so that both kinds of function call each other and the hooks,
  cheats, code mods and save states work the same with either.
- `src/recompiler`: finds the functions of `main.dol` and of the module (`shared/mgso.rel`,
  linked here at the addresses the game gives it) without symbols, and writes one C++ function
  per PowerPC function. It follows registers and stack slots through the whole program
  (`flow.cpp`), so that the C++ keeps the game's registers in local variables and the compiler can
  optimize them like any other code.
- `src/runtime`: the console's hardware (CPU state, memory and the virtual memory the game pages
  from ARAM, video, disc drive, controllers, memory card, audio DSP; on Linux the game's virtual
  memory is mapped where the code reads it, so that a load is one instruction), rendering through
  [Aurora](https://github.com/encounter/aurora), the menu, save states, mods and the updater.

Built on [Red Two](https://github.com/gminustwo/red_two), the Rogue Leader recompilation: its
recompiler and runtime are this project's base, and the macOS port comes from Red Two's, by Matt
Bousendorfer. Rendering is [Aurora](https://github.com/encounter/aurora)'s.

## Legal

Twin Snakes Decomp is not affiliated with or endorsed by Konami, Silicon Knights or Nintendo.
This repository contains no assets from the game, and we do not condone piracy: play with your own
copy. Licensed under the MIT license (see `LICENSE`), which covers the port's own code only, not the game's:
neither the decompiled source in [`decomp/`](decomp) nor the game code that a build (and the prebuilt
downloads) contain in compiled form; third-party libraries (NVIDIA DLSS among them, © NVIDIA Corporation) keep their
own licenses.
