// Runtime internals shared by the host side (not used by generated code).
#pragma once
#include <cstdarg>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

#include "ctx.h"

namespace rt {

// --- logging --------------------------------------------------------------------------
void logf(const char* tag, const char* fmt, ...);
[[noreturn]] void fatal(const char* fmt, ...);
[[noreturn]] void quit(int code);  // terminate now (no DLL teardown)
const char* symName(u32 addr);  // nearest known name or nullptr
std::string describeAddr(u32 addr);
bool envFlag(const char* name);
std::string traceRing(int n);  // recent guest function entries (R2_TRACE)
void printTraceRing(FILE* f, int n);
void debugInit();  // R2_LOGFN, R2_WATCH, R2_STAGE
void debugRegionChosen();  // after selectRegion: R2_STAGE's function in that release
void dumpThreads();  // guest OSThread list (debugging)
u32 peekGuest32(u32 a);  // a guest word without faulting (VM pages not mapped read as 0)
std::string guestBacktrace();  // threads.cpp: the running guest thread's call chain (fatal errors)
void printHostStack(FILE* f, int skip);  // main.cpp: the host call stack, symbolized (fatal errors)
#ifndef _WIN32
[[noreturn]] void hostCrash(int sig, void* siginfo, void* ucontext);  // main.cpp: a host crash (signal handlers)
#endif

// --- memory ---------------------------------------------------------------------------
constexpr u32 kMem1Size = 0x01800000;
constexpr u32 kVmBase = 0x7E000000, kVmSize = 0x02000000;
constexpr u32 kLockedCache = 0xE0000000, kLockedCacheSize = 0x4000;
// The port's own guest memory, past the end of MEM1 in the BAT window (no game code addresses
// it): enlarged copies of tables the game sizes for its 4:3 view (hle_game.cpp, port tables).
// Committed at start and saved in states.
constexpr u32 kPortArena = 0x8F000000, kPortArenaSize = 0x80000;
// The game's pager runs on a stack of its own, after the arena (vm.cpp pageFault): a page fault
// comes in the middle of a recompiled function, whose stack pointer may be in a host register only
constexpr u32 kPagerStack = kPortArena + kPortArenaSize, kPagerStackSize = 0x10000;
// Constants of the decompilation's functions that have no place in the game (tools/decomp.py DATA)
constexpr u32 kDecompData = kPagerStack + kPagerStackSize, kDecompDataSize = 0x40000;
static_assert(kDecompData == 0x8F090000);
#ifdef R2_DECOMP
extern const u8 g_decompData[];
extern const u32 g_decompDataSize, g_decompFunctions;
// The game's constants (numbers, texts, tables) those functions have copies of: the game's function reads them from its data,
// where a mod may change them (code_patch.cpp). FNV-1a 32 of the bytes; users: indices in the function table.
struct DecompCopy {
    u32 addr;
    u16 size;
    u32 hash;
    u32 first;
    u16 users;
};
extern const DecompCopy g_decompCopies[];
extern const u32 g_decompCopyCount;
extern const u16 g_decompCopyUsers[];
#endif
constexpr u32 kPortMapped = kPortArenaSize + kPagerStackSize + kDecompDataSize;
// The game's heap extension: 8 MiB of RAM right after MEM1 (physical 0x01800000-0x01FFFFFF,
// cached 0x81800000 and uncached 0xC1800000, mapped with MEM1 like a 32 MiB console), which the
// game is never told about (0x80000028 says 24 MiB) and only gets for an allocation its full
// heap would fail (hle_game.cpp, heap extension). Inside 32 MiB so every device register that
// holds a physical address reaches it (texture bases keep 20-21 bits of address >> 5).
constexpr u32 kMem1Ext = 0x00800000, kMem1Mapped = kMem1Size + kMem1Ext;
bool memInit();
// MEM1 or its extension (guest RAM at g_base + a)
inline bool isMem1(u32 a) { return (a >= 0x80000000u && a < 0x80000000u + kMem1Mapped) || (a >= 0xC0000000u && a < 0xC0000000u + kMem1Mapped); }
// Physical address (as DMA engines see it) -> host pointer into MEM1, or nullptr.
u8* physPtr(u32 phys, u32 len);
#if R2_FASTMEM
int mem1Fd();  // the memfd MEM1 is mapped from (vm.cpp maps its pages into the VM region)
#endif
// game_text.cpp: guest memory the port keeps below arena high for rewritten game texts (main.cpp sets it)
inline constexpr u32 kTextScratchSize = 0x4000;
extern u32 g_textScratch;
// game_text.cpp: each texture bound (gfx/gx_bridge.cpp): an HD version of a help picture a texture pack lacks
void gameTextNoteTexture(u32 fmt, u32 w, u32 h, const u8* data, u32 bytes);

// --- VM region (vm.cpp) ---------------------------------------------------------------
void vmFlushAll();
void vmCheckMappings();  // R2_VM_CHECK=1: the direct mappings against the page table
void vmSetSdr1(u32 v);
void vmAramReport();  // R2_VM_SLOTS: the game's ARAM swap slots
// a VM address's host byte without running the game's pager (null: the page is not in memory);
// store: as a store (sets the page's R/C bits so the pager keeps the change)
u8* vmPeek(u32 a, bool store);

// --- guest functions ------------------------------------------------------------------
GuestFn lookupFn(u32 addr);
GuestFn lookupOrig(u32 addr);  // translated body of a hooked function
// A game function called by the port, on the game thread (character_swap.cpp): r3 on, those past the eighth on the stack. The
// registers a call may change are changed
void callGame(Ctx& c, GuestFn fn, std::initializer_list<u32> args);
void tableInit();
void interpret(Ctx& c, u32 addr);  // interp.cpp: code with no recompiled function
void interpretFunction(Ctx& c, u32 addr);  // interp.cpp: a function, quietly (code_patch.cpp, codes)
void profilerStart();  // profiler.cpp: R2_PROFILE=<seconds> (call on the guest's host thread)
// profiler.cpp, always on: stall reports (no frame for 250 ms: where the game thread is) and a
// perf line every 30 s. diagStart on the guest's host thread; diagFramePresented per frame.
void diagStart();
void diagFramePresented(u32 draws, u64 presentTb);  // presentTb: time in aurora_end_frame
void diagPause(bool paused);  // the game paused (gfx pauseLoop): no stall reports, the perf window starts over after
// gx_bridge.cpp: the game thread's time waiting for Aurora's render thread (syncs, a free frame slot)
extern u64 g_auroraWaitTb;
extern u64 g_idleTb;  // time the guest's host thread waited for the next event (idleWait)

// --- time and events ------------------------------------------------------------------
constexpr u64 kBusClock = 162000000, kCpuClock = 486000000, kTbClock = kBusClock / 4;
u64 tbNow();                       // guest time base (40.5 MHz)
void schedule(int id, u64 atTb);   // (re)arm event id at time base value
void unschedule(int id);
bool scheduled(int id);
void eventsInit();
void runDueEvents();               // on the guest thread: fire every due event
void wakeGuest();                  // from any host thread: make the guest poll
enum Event : int {
    EV_VI = 0,
    EV_DEC,
    EV_DI,
    EV_AI,
    EV_ARAM,
    EV_DSP,
    EV_SI,
    EV_EXI0,
    EV_EXI1,
    EV_EXI2,
    EV_DICOVER,  // hw.cpp: the drive's lid opening and closing for a disc change
    EV_COUNT
};
void decWrite(u32 v);
u32 decRead();

// --- interrupts -----------------------------------------------------------------------
// PI interrupt sources (INTSR bits)
enum : u32 {
    PI_ERROR = 1 << 0,
    PI_RSW = 1 << 1,
    PI_DI = 1 << 2,
    PI_SI = 1 << 3,
    PI_EXI = 1 << 4,
    PI_AI = 1 << 5,
    PI_DSP = 1 << 6,
    PI_MEM = 1 << 7,
    PI_VI = 1 << 8,
    PI_PE_TOKEN = 1 << 9,
    PI_PE_FINISH = 1 << 10,
    PI_CP = 1 << 11,
    PI_DEBUG = 1 << 12,
    PI_HSP = 1 << 13,
};
void piSetIrq(u32 bits, bool on);
bool piPending();
bool decPending();
void decAck();

// --- threads (threads.cpp) ------------------------------------------------------------
void threadsInit(Ctx*& bootCtx);
Ctx& curCtx();
void deliverException(Ctx& c, u32 exc, u32 pc);
// threads.cpp: to that handler(context, arg); sp: the stack it runs on (0: the interrupted code's)
void deliverExceptionTo(Ctx& c, u32 exc, u32 pc, u32 handlerFn, u32 arg, u32 sp = 0);

// --- devices --------------------------------------------------------------------------
bool discOpen(const std::string& path);
bool discRead(u64 off, void* dst, u32 len);
// main.cpp: whether an image is the disc Twin Snakes Decomp needs (Twin Snakes, USA, GGSEA4 revision 0):
// "" if so, else why not in a sentence; *what: what it is ("Metal Gear Solid: The Twin Snakes (GGSEA4),
// RVZ image, 1.4 GiB") when it could be read; *number: 0 / 1 for disc 1 / disc 2 of that release (disc 2
// is a "problem" here: the game starts from disc 1), -1 for anything else
std::string discProblem(const std::string& path, std::string* what = nullptr, int* number = nullptr);
std::string discFileAt(u64 off);  // "path+0xoffset" of the disc file containing off (debugging)
// main.cpp: main.dol / a file of the disc in the drive, as stored (code_patch.cpp: the game's code)
bool discReadDolData(std::string& out, std::string& err);
bool discReadFileData(const std::string& path, std::string& out, std::string& err);
// main.cpp: the two discs. The game starts from disc 1 and asks for disc 2 later; the port finds
// disc 2 next to disc 1 and changes it without the player (hw.cpp diWantDisc).
int discNumber();                  // the disc in the drive (0 = disc 1, 1 = disc 2)
std::string discPath(int number);  // that disc's image, "" if not known
bool discInsert(int number);       // that disc into the drive (false: no image for it)
// Both discs as one in the drive (boot.cpp, src/common/disc_merge.h): the game never changes discs
bool discInsertBoth();             // (false: an image is missing or damaged)
bool discBoth();                   // it is in the drive
u32 discDemoShift();               // sectors from disc 1's demo.dat to disc 2's in it (0: not that disc)
const std::vector<std::string>& discSecondStages();  // the stages only disc 2 has
std::string discSecondProblem(const std::string& path);  // "" if the image is disc 2, else why not
// the other disc of the set next to the image at path (number 0 = disc 1): the same name with the
// digit changed, else any image of that disc in the folder; "" if none
std::string discFindPartner(const std::string& path, int number);
bool discSetSecond(const std::string& path);             // disc 2 as the player chose it (launcher)
// disc 2 for this disc 1: the one chosen (setting disc2_path, any folder), else next to disc 1, else
// in the usual folders; "" if none. *note: why the one chosen before cannot be used.
std::string discFindSecondFor(const std::string& first, std::string* note = nullptr);
// Android (threads.cpp): calls that reach Java (JNI) made on the game thread's own stack. The guest's
// threads run on fibers whose stacks ART does not know: a JNI call from one fails with a
// StackOverflowError and the call quietly does nothing (the cursor, a link, the restart), or, where
// another JNI call follows with that pending, the app aborts. Direct when already on the thread's
// stack (another thread, the root, before the first fiber). Elsewhere a plain call.
#ifdef __ANDROID__
void onThreadStack(void (*fn)(void*), void* arg);
template <class F> void onThreadStack(F&& f) {
    using Fn = std::remove_reference_t<F>;
    onThreadStack([](void* p) { (*static_cast<Fn*>(p))(); }, const_cast<void*>(static_cast<const void*>(&f)));
}
#else
template <class F> void onThreadStack(F&& f) { f(); }
#endif
#ifdef __ANDROID__
// Android (main.cpp): disc images are documents from the system's picker, read through descriptors
// ("fd:<n>" paths, which last one run). pickDocument shows the picker and waits for the choice (call
// it off the render thread): the document's address, "" if canceled. openDocument: that document as
// a disc path, "" if it cannot be opened. rememberDisc: the document is that disc (0 = disc 1) from
// the next start on (its permission kept).
// Android (main.cpp): the home screen shortcut this run was started from ("", "resume", "state")
std::string launchAction();
// The session logs (main.cpp): this session's, the one before's (empty: none), and whether that one
// ended in a crash (a FATAL line in it).
std::string sessionLogPath();
std::string previousLogPath();
bool previousSessionCrashed();
namespace android {
// Android's share sheet with these logs (the menu's Logs row): Discord, mail, a drive...
void shareLogs(const std::vector<std::string>& paths);
void saveLogs(const std::vector<std::string>& paths);  // ... or into a .zip where the player picks
// The menu's Saves rows: the memory card and save states to a .zip the player places, or back from one
// (staged; the game restarts and the next start moves them in)
void exportSaves();
void importSaves();
std::string pickDocument();
std::string openDocument(const std::string& uri);
void rememberDisc(int number, const std::string& uri);
std::string callString(const char* name);  // a static method of the activity that returns a String
void callVoidWithString(const char* name, const std::string& arg);  // one that takes a String
}  // namespace android
#endif
// --- releases of the game (region.cpp) --------------------------------------------------------
// One program holds the recompiled code of every release it was built with (USA GGSEA4, Europe
// GGSPA4, Japan GGSJA4; table.h). The disc decides which runs: selectRegion before the game boots.
struct RegionCode;
const RegionCode* findRegion(const std::string& gameId);  // nullptr: not built into this program
void selectRegion(const RegionCode* r);                   // nullptr: the first built in (USA)
const char* regionId();                                    // "GGSEA4" ...
const char* regionName(const std::string& gameId);         // "USA", "Europe", "Japan" or ""
std::string regionList();  // the releases built in, for messages ("USA (GGSEA4), Europe (GGSPA4) or Japan (GGSJA4)")
// main.cpp: the game ID of the disc being run, or before it boots of disc 1 as chosen so far (the
// launcher can pick another); "GGSEA4" when none is known. Per-release files: the card, save states.
std::string currentGameId();
bool regionChosen();  // region.cpp: the disc's release is selected (main.cpp, before it boots)
bool inGameText(u32 addr);  // region.cpp: in main.dol's or the module's code (the release's translated functions)
void diWantDisc(int number);  // hw.cpp: the game asked for this disc (hle_game.cpp, DVDChangeDiskAsync)
void diDiscChosen();          // hw.cpp: disc 2 chosen while the game waits for it: change it now
void hwInit();
void viFrameHook();  // called once per guest frame (XFB handoff)
bool viIsFramebuffer(u32 addr);  // hw.cpp: has the VI been told to scan out this XFB?
u32 viFlipCount();    // hw.cpp: times the VI was pointed at another frame buffer (flips)
u32 viFrontBuffer();  // hw.cpp: the frame buffer the VI scans out now (top field), 0 if none yet
void viSetRate(int fps);   // hw.cpp: retrace rate (60 = 59.94 Hz NTSC, or 90/120/144)
double viRate();           // current retrace rate in Hz
u32 viRetraceCount();      // retraces so far
u64 viRetracesObserved();  // host diagnostic count, independent of save-state loads
u32 viXfbLines();          // lines the VI scans out (304 for letterboxed cinematics, 450 in game)
void setAudioSpeed(double speed, bool mute);  // hw.cpp: AI (audio) clock speed-up, output muted
void setDvdBoost(double boost);               // hw.cpp: disc reads that much faster
void gameStateTick();         // hle_game.cpp: every retrace: [state] lines when the area changes
std::string gameStateText();  // hle_game.cpp: what the game is doing, for the log (marker lines): "" while unknown
u32 gameSym(const char* name);  // hle_game.cpp: an address from config/GGSEA4/symbols.txt, 0 if not identified
bool cinematicSkip();                         // hle_game.cpp: a cinematic is being skipped
bool gameInPlay();                            // hle_game.cpp: a stage the player plays (area*), not a menu or cutscene
bool codecOpen();                             // hle_game.cpp: the codec is on screen (in play)
bool gameInTitle();                           // hle_game.cpp: the title stage (the title screen and its menus)
bool gameRunOn();                             // hle_game.cpp: a stage of a run - play, a cutscene - not the boot, the title or its intro
int gamePlaySeconds();                        // hle_game.cpp: the game's own play time, -1 while no run is on
bool firstPersonAim();                        // hle_game.cpp: in play, the view is Snake's own (not the crawl view)
// hle_game.cpp: turn the first-person view by this much at the game's next pad update (view units, 4096
// a turn; positive yaw turns left, positive pitch looks down): raw mouse look
void firstPersonTurn(float yaw, float pitch);
void firstPersonAimFrom(int yaw, int pitch);  // hle_game.cpp: first-person mode's own aim in the game's view begins there
bool firstPersonOwnNow();                    // ... its angles are the player's now (not the game's, nor a scope's or a locker's)
bool firstPersonAimSession();                // ... it lasts (the game's view still up after L2 was let go)
bool firstPersonAimView(float& yaw, float& pitch);  // ... its angles now (the game's units), while it holds
bool firstPersonOwnAim(int& yaw, int& pitch);  // ... the angles last aimed at (false: none lately)
namespace fps {  // fps_mode.cpp: first-person mode (setting fps_mode)
bool active();                          // the world's camera is Snake's eyes now (the right stick and the mouse look)
void look(float yaw, float pitch);      // radians: yaw left positive, pitch up positive (at the camera's next update)
void faceLook();                         // Snake turned to where the view looks, now (a punch or an action about to be done)
bool aimWalk();                          // the stick may walk him with the weapon raised (standing, not at a wall)
bool aims();                             // the mode draws the aiming view (L2, the right mouse button)
bool freeAct();                          // he stands, walks or squats: where he faces is the player's
bool aimAct();                           // ... looks through the PSG1's scope or the Stinger's sight, or has the Nikita up
bool lockerAct();                        // ... gets into a locker, stands in it, gets out
bool missileFlies();                     // a Nikita's missile is on its way
// the weapon in his hands (slot 0: none), its flags in the game's table, and whether it has a view of its own all the time
bool heldWeapon(int& slot, u32& flags, bool& ownView);
void keepGunUp();
void strafe(bool on, float angle);       // walking aim: he goes this way from the aim (radians, left +), facing the aim
void frameStart();                       // hle_game.cpp: the game frame begins (before the game moves him)
void saveState(u32& hiddenObj, u32& hiddenBits, u32& armsActor);  // (save states: the body it hid, the arms it showed;
void loadState(u32 hiddenObj, u32 hiddenBits, u32 armsActor);       // hle_game.cpp)
}  // namespace fps
int pictureShown(u32 dest);                   // hle_game.cpp: 1 the game shows this picture, 0 it does not, -1 not known
bool cameraCutLately();                       // fps_mode.cpp: the world's camera cut to another place in the last frames
bool gamePaused();                            // hle_game.cpp: the pause screen is up (HudWindowFlags 0x40000)
bool snakeAgainstWall();                      // hle_game.cpp: in play, Snake is up against a wall (his actor's +0x220)
u32 statusField(u32 usaOffset);                 // hle_game.cpp: a field of the game's status record by its USA offset, 0: no record
bool tortureRunning();                        // hle_game.cpp: in play, a session of Ocelot's torture is running
// hle_game.cpp: in play, the item window is open (-1, at the left), the weapon window (1, right), 0 neither;
// *opening: that window is still opening (the usual HUD drawn with it)
int hudWindowSide(bool* opening = nullptr);
void touchAfterLoad();  // gfx/touch.cpp: a state was loaded (first person tapped in, a swipe under way: let go)
void setGameAspect(double aspect);  // hle_game.cpp: the game's camera aspect (widescreen)
// hw.cpp: a display copy to dest lands at this line of the VI's (front or back) frame buffer
bool viLocateCopy(u32 dest, u32 strideBytes, u32& line, u32& lines);
// hw.cpp: memory card images (the save importer, dolphin_import.cpp)
std::string cardImagePath(int slot);                       // the image file of slot A
std::string cardImagePathFor(const std::string& gameId);   // a release's card image (R2_CARD_A not applied)
bool cardCurrentImage(int slot, std::vector<u8>& out);     // the inserted card (false: none yet)
void cardDetach(int slot);  // the file was replaced: keep the game's later writes in memory only
void cardFlushNow();        // card writes not yet in the image file go there now (before quitting)
u32 cardCommandCount();     // memory card commands the game has sent so far (any slot)
// main.cpp: start a new instance with the same arguments, then quit. The new instance goes
// straight into the game, or to the launcher with toLauncher (R2_LAUNCHER=1/0 in its environment).
void restartGame(bool toLauncher = false);
void resetGame(bool toLauncher = false);
void setRestartProgram(const std::string& path);  // main.cpp: restarts start this program instead (an update)  // main.cpp: the menu's reset (card writes flushed, then restartGame)
// main.cpp: the window was closed or the menu's quit chosen: a save state being written and the
// memory card's last writes reach their files, then the process ends
[[noreturn]] void quitToDesktop();

// hle_game.cpp: the game's own passcode unlocks (two flag words of its progress block, kept in
// its save), for the menu's cheats page
namespace unlocks {
enum Item : int { AllMissions, TechUpgrades, AceMode, ArtGallery, MusicHall, Documentary, Commentary, Credits, BlackWhite, Count };
const char* name(int item);
const char* help(int item);
int state(int item);          // 1 on, 0 off, -1 not known yet (the game has not run a frame)
void set(int item, bool on);  // applied at the game's next frame
}  // namespace unlocks

namespace gfx {
bool menuOpen();  // gfx/menu.cpp: the settings menu has the controls (the game sees idle pads)
bool vsyncAtStart();  // gx_bridge.cpp: V-Sync as Aurora was started with it
bool launcherShowing();  // gfx/menu.cpp: the launcher is up (the game has not started)
void toast(const std::string& text, double seconds = 2.5);  // gfx/menu.cpp: a short message on screen
void requestPause();  // gfx/gx_bridge.cpp: hold the whole game until a touch, a button or a key (the touch PAUSE)
void offerResume();   // gfx/menu.cpp: Android: open the menu on "Where you left off" when a suspend state is there
// gx_bridge.cpp (Android): the internal resolution's cap - Game Mode Battery, a hot phone - as a frame
// buffer scale (0: none), and the GPU's recommended resolution (first start, the DISPLAY page)
float resolutionCapScale();
std::string gpuName();
int recommendedResolution();  // a settings::Resolution
// gfx/touch.cpp: on-screen touch controls (Android): every SDL event, drawn inside a frame,
// merged into port 1's PADStatus (false: not in use)
void touchEvent(const void* sdlEvent);
void touchDraw();
bool touchApply(void* padStatus);
void* menuFontHandle();           // gfx/menu.cpp: the menus' body font (an ImFont*; null before it loads)
bool touchShown();                 // gfx/touch.cpp: the on-screen controls are on screen (or being arranged)
bool touchEditing();               // gfx/touch.cpp: Arrange controls is on screen (it takes the touches and the back key)
void touchEditStart();             // gfx/touch.cpp: Arrange controls (the menu closes first)
void touchLayoutReset();           // gfx/touch.cpp: the default layout again
void touchScriptTick();             // gfx/touch.cpp: R2_TOUCH_SCRIPT's fingers (test runs), before each poll
void menuTouchScroll(float dy);     // gfx/menu.cpp: a finger dragged the menu's page this far (points)
void setHudAnchoring(bool on);  // gfx/menu.cpp: widescreen HUD pieces at the screen edges (in flight)
bool frameHadWorld();           // gfx/menu.cpp: the frame last shown drew the 3D scene (not an all-2D screen: the codec)
u32 shadeRingSeenAt();          // gfx/gx_bridge.cpp: the retrace the crawl view's ring last drew (0: never)
void noteWidenedAspect(float aspect);  // gfx/menu.cpp: a projection aspect a camera was widened to
void readXfbToRam(u32 addr, u32 width, u32 height);
void codecSnapshotWritten(u32 addr, u32 width, u32 height, bool black);
void buttonIconsUpdate();  // gfx/button_icons.cpp: Xbox / PlayStation button prompts per the setting, controller and bindings
void buttonIconsNoteTexture(u32 fmt, u32 w, u32 h, const u8* data, u32 bytes);  // a bound texture (baked prompts)
int buttonPromptStyle();  // gfx/button_icons.cpp: the prompts' buttons: -1 GameCube (the setting), 0 Xbox, 1 PlayStation
int gameButtonFace(int which);  // gfx/button_icons.cpp: the SDL button the GameCube A / B / X / Y (0-3) is on
// gfx/prompt_text.cpp: the game's "PRESS START + B / + A BUTTON TO EXIT" and "PUSH START + A
// BUTTON" as the MGS2 layout works ("PRESS START BUTTON TO EXIT", "PUSH [View] BUTTON"): a bound
// texture (palette textures: their palette), and the layout, controller or prompt style changed
void promptTextNoteTexture(u32 fmt, u32 w, u32 h, const u8* data, u32 bytes, u32 tlutFmt, const u8* tlut, u32 tlutEntries);
void promptTextUpdate();
void setMenuTiling(bool on);    // gfx/gx_bridge.cpp: widescreen menu backgrounds tiled into the sides
void setXfbScaleX(float scale); // gfx/gx_bridge.cpp: the VI's horizontal scaler (hw.cpp, VI HSR)
}

namespace input {
void init(bool pads);  // pads: Aurora PAD (after the window exists); false = R2_INPUT script only
void poll();  // once per frame: Aurora pads/keyboard -> SI controller state
bool shooterAiming();  // first-person mode's shooter controls aim now (L2, the right mouse button: the game's first-person view)
bool firstPersonHeld();  // the player's own first-person view button is on (held, or switched on: first_person_toggle)
int weaponPressure();    // how hard the weapon button is pressed for the game now (0-255), -1: as the pad says
bool shooterAimHeld();  // ... L2 / the right button held with a weapon, standing or moving (moving: the game's walking aim)
void rumble(int chan, u32 cmd);  // SI motor bits: 0 stop, 1 rumble, 2 hard stop
void previewRumble();  // the Vibration setting changed: a short rumble at its strength
// Android: where the rumble goes when both can shake - 0 the controller, 1 the phone or tablet; -1 no choice
int vibrationDevice();
void setVibrationDevice(int which);
void menuFrame();      // every frame the port's menu draws: ends that rumble, lets the mouse leave the window
// the MGS2 button layout's View: the codec (the game's Start + A), sent for a moment (gfx/menu.cpp)
void codecPress();
// the pause screen opened or closed (the game's Start + B), sent for a moment (the touch controls' PAUSE)
void pausePress();
// the MGS2 button layout drives the game: chosen, and port 1 has a controller (as of the last poll)
bool mgs2LayoutInUse();
// a Master Collection keyboard layout is chosen and the keyboard or mouse was used last (prompts)
bool kbmPromptsInUse();
int kbmLayout();  // the Master Collection keyboard layout: 0 B (keyboard and mouse), 1 A
// the keyboard's actions (settings.h KbmId) for the menu and the prompts: their inputs (scancodes > 0,
// mouse buttons < 0: -1 left, -2 right, -3 middle, -6 / -7 side), names and the player's own binding
const char* kbmActionLabel(int action);
std::vector<int> kbmInputs(int action);
std::string kbmInputName(int code);   // as stored ("Space", "Mouse Left")
std::string kbmInputLabel(int code);  // for the menu ("SPACE", "LEFT CLICK")
void kbmBind(int action, int code);   // (0: nothing)
void kbmResetBindings();
bool kbmCustomized();
// the controller's actions in the MGS2 layout (settings.h PadId; issue #46): their buttons (SDL button
// numbers), the buttons bound to any action (a bit per SDL button; 0 in the GameCube layout), whether
// the codec is on View (gfx/menu.cpp's tap of Back), binding one (a button leaves the other actions)
const char* padActionLabel(int action);
std::vector<int> padButtons(int action);
u32 padActionButtons();
bool padCodecOnView();
void padBind(int action, int button);  // (-1: nothing)
void padResetBindings();
bool padCustomized();
// Start held on port 1 for the game while on (hle_game.cpp: Skip intro logos skips the intro)
void holdStartForGame(bool on);
bool isPlayStation(int sdlGamepadType);  // an SDL_GamepadType of a PS3 / PS4 / PS5 controller
bool port1PlayStation();  // port 1's controller is a PlayStation one (as of the last poll; button prompts)
// the settings' deadzone (round, rescaled) and sensitivity of the control stick or the C-stick; -1..1
void shapeStick(float& x, float& y, bool mainStick);
// The control stick (-1..1, as the controller reports it) as the game gets it: raw PADStatus
// values, which the game's own PADClamp then takes 15 off and limits to 72 (stick menu meter: the
// turn / pitch rate that gives in flight, 0..1 of the craft's maximum, in rateX / rateY).
void mainStickToGame(float x, float y, s8& rawX, s8& rawY, float* rateX = nullptr, float* rateY = nullptr);
// The C-stick likewise (PADClamp: 15 off, at most 59, 31 each on the diagonal); gameX / gameY: the
// fraction of its range the game reads (stick menu meter).
void cStickToGame(float x, float y, s8& rawX, s8& rawY, float* gameX = nullptr, float* gameY = nullptr);
// Port 1's triggers for the menu's trigger meter: how far each is pulled (0..1, from SDL), what
// the game gets (analog 0..255 after the travel curve; the click bit) and where the click sits on
// the travel (0: not on the trigger - the bumpers have it). 1: read; 0: no controller on port 1;
// -1: the input thread has the controllers (a device scan): keep the last reading.
struct TriggerView {
    float travel[2];
    u8 analog[2];
    bool click[2];
    float clickAt[2];
};
int port1Triggers(TriggerView& v);
// The game thread may call SDL's controller API while this is held. Not held: the input thread
// is updating the controllers, maybe a device scan of seconds - use the previous state instead.
class JoystickAccess {
public:
    JoystickAccess();
    ~JoystickAccess();
    JoystickAccess(const JoystickAccess&) = delete;
    JoystickAccess& operator=(const JoystickAccess&) = delete;
    explicit operator bool() const { return m_held; }

private:
    bool m_held = false;
};
}  // namespace input

}  // namespace rt
