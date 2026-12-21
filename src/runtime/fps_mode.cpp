// First-person mode (setting fps_mode, GAME > GAMEPLAY): the whole game played from Snake's eyes.
//
// The game's camera: every frame the camera actor's update (CameraUpdate, 7F0250A0) picks the camera for each
// of its two views and hands the result to CameraApply (7F025224: index r3, the camera's state r4 - eye x, y, z,
// roll at +0x00, target x, y, z at +0x10, zoom at +0x20 - the camera object r5, its last state r6, the look-at
// setter r7). CameraApply copies the eye and target, calls the setter (SetCameraLookAt 7F3BF4BC: the view object's
// matrices, 8059915C for view 0: the world's), keeps them as the camera's last state with its angles, and writes
// them into the status record (the game's own idea of where the camera is). With the mode on, view 0's eye is
// put at Snake's eyes and its target ahead of him, where the player looks, for that call only: the game's own
// camera state is put back after, so its camera goes on from where it was when the mode lets go (the codec,
// cutscenes, the game's first-person view, elevators). Everything after the call - the view, what the game
// culls, where it thinks the camera is - follows the first-person camera.
//
// Snake's actor (the actor's base is *SnakeActorPtr - 0x1D0, the address FirstPersonView gets): his eyes at
// +0xAD0 (x, y, z, from his skeleton, every frame: ~1,630 above the floor standing, ~1,450 running), his facing
// at +0x62 (4096 a turn; forward is (sin, 0, cos)), his drawn object's pointer at +0x1D0 (its flags at +0x50:
// 0x1000 << view leaves it out of that view, what the game's own first-person view sets). Found in the Tank
// Hangar's elevator (2026-12-21).
//
// The walk: the engine turns every stick and D-pad direction by its pad origin (PadOrigin, MGS1's GV_PadOrigin: the
// GV pad records' direction is the stick's angle - up is 2048 - plus the origin; the camera sets it to its own yaw +
// 2048, CameraPadOrigin): put at the first-person yaw + 2048 after each camera update, so up on the stick walks
// where the player looks. (The pad update runs at the frame's start, the camera after the actors.)
//
// The look: the right stick (the C-stick, taken from the game while the mode has the camera; input.cpp), the mouse and
// the gyro (gyro.cpp). Snake faces the look while his weapon is raised (his shots go there) and turns to it when the
// weapon, punch or action button goes down; the game's own first-person view (Z, ducts, the elevator's panel) begins
// where the look was and the mode goes on from where it ended.
#include "runtime.h"
#include "settings.h"
#include "table.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace rt {
namespace fps {
namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kUnit = 2.f * kPi / 4096.f;  // the game's angle unit (4096 a turn)
constexpr u32 kBodyField = 0x1D0;           // Snake's actor: his body (SnakeActorPtr points here)
constexpr u32 kEye = 0xAD0;                 // his eyes (floats x, y, z)
constexpr u32 kRoot = 0x500;                // his body's root (floats x, y, z: the pelvis, moving smoothly)
constexpr float kEyeSmooth = 0.25f;         // the eye's offset from the root: this much of the change a frame
constexpr u32 kFacing = 0x62;               // s16 yaw
constexpr u32 kTurnTarget = 0x282;          // s16: the yaw his facing is brought to each frame (his turn's target)
constexpr u32 kDrawFlags = 0x50;            // his drawn object's flags
constexpr u32 kHideBits = 0x3000;           // left out of views 0 and 1
constexpr float kZoom = 2.f;                // the game's first-person view's zoom (53 degrees across at 4:3)
constexpr float kMaxPitch = 80.f * kPi / 180.f;

constexpr u32 kFpTargetPitch = 0xAE0;       // the game's first-person view: the angles its update moves toward
constexpr u32 kFpTargetYaw = 0xAE2;
constexpr u32 kFpEntryYaw = 0xAE6;          // (its facing when the view began)
constexpr int kFpPitchUp = -800, kFpPitchDown = 640;  // the game's own range for its pitch (hle_game.cpp)
constexpr u32 kGvButtons = 0x04;            // a GV pad record: its buttons (PS2's bits: 0x80 square, the weapon)
constexpr u32 kGvWeapon = 0x80;
constexpr u32 kGvDir = 0x10;                // ... its direction (s16: -1 none; up is 2048 + the origin)

float s_yaw = 0.f, s_pitch = 0.f;  // radians; pitch up is positive
float s_turnYaw = 0.f, s_turnPitch = 0.f;
bool s_on = false;     // view 0's camera was ours at its last update
bool s_have = false;   // s_yaw / s_pitch are this stage's (kept while the game has the camera for a moment)
u32 s_onAt = 0;        // the retrace of that update
u32 s_gameFpAt = 0;    // the retrace the game's own first-person view was last seen
bool s_gameFp = false; // ... and whether it is on now
u32 s_actorSeen = 0;   // Snake's actor at the last update (a new one: a new stage)
float s_eyeOff[3] = {}; // the eye's offset from the root across, and its height: smoothed (his head bobs as he walks)
float s_rootSeen[2] = {}; // his root (x, z) at the last update: a jump is another stage or a loaded state
bool s_standing = false;  // his eyes well above his root (~570 standing, ~0-100 crouched or prone)
bool s_eyeSet = false;
u32 s_hidObj = 0;      // the drawn object we hid, and the bits that were ours
u32 s_hidBits = 0;

u32 snakeActor() {
    static const u32 ptr = gameSym("SnakeActorPtr");
    if (!ptr) return 0;
    const u32 body = rd32(ptr);
    if (!isMem1(body) || body < 0x80000000u + kBodyField) return 0;
    const u32 a = body - kBodyField;
    return isMem1(a) && isMem1(a + 0xB10) ? a : 0;
}

float rdf(u32 a) { return bflt(rd32(a)); }
void wrf(u32 a, float v) { wr32(a, fbits(v)); }

void showBody() {
    if (s_hidObj && isMem1(s_hidObj + kDrawFlags + 4)) {
        static const u32 fpFlag = gameSym("FirstPersonFlag");
        // (the game's own first-person view hides him too: its bits stay)
        if (!fpFlag || rd32(fpFlag) == 0) wr32(s_hidObj + kDrawFlags, rd32(s_hidObj + kDrawFlags) & ~s_hidBits);
    }
    s_hidObj = s_hidBits = 0;
}

void hideBody(u32 actor) {
    const u32 obj = rd32(actor + kBodyField);
    if (obj != s_hidObj) showBody();
    if (!isMem1(obj) || !isMem1(obj + kDrawFlags + 4)) return;
    const u32 f = rd32(obj + kDrawFlags);
    s_hidBits |= kHideBits & ~f;
    s_hidObj = obj;
    wr32(obj + kDrawFlags, f | kHideBits);
}

bool gameFirstPerson() {
    static const u32 fpFlag = gameSym("FirstPersonFlag");
    return fpFlag && rd32(fpFlag) != 0;
}

// The camera the game picked (its flags at +0x90, its mode at +0x98; 2026-12-21): the areas' are 0x2002 mode 6 (the dock as
// Snake surfaces), 0x2231 (the dock), 0x402 mode 4 (a zone of the dock's, picked as he walks into it), 0x2202 (the hangar's
// elevator); the game's own first-person views 0x300, modes 1 and 2 (the cutscenes' 0 or 2, mode 1). One with 0x100 is
// a first-person view of the game's: its to show.
constexpr u32 kCamFlags = 0x90, kCamFirstPerson = 0x100;
bool areaCamera(u32 cam) { return isMem1(cam) && isMem1(cam + kCamFlags + 4) && (rd32(cam + kCamFlags) & kCamFirstPerson) == 0; }

// Whether view 0's camera is the player's eyes this frame
bool wanted(u32 actor, u32 cam) {
    if (!settings::get().fpsMode || !actor || !gameInPlay() || codecOpen() || gamePaused()) return false;
    if (gameFirstPerson()) return false;  // the game's own first-person view (Z, ducts, the elevator's panel)
    if (!areaCamera(cam)) {
        static u32 told = 0;
        if (cam != told) {
            told = cam;
            logf("fps", "the game's camera %08X is a first-person view of its own (flags %08X, mode %u): the game shows it", cam,
                 isMem1(cam) ? rd32(cam + kCamFlags) : 0, isMem1(cam) ? rd32(cam + 0x98) : 0);
        }
        return false;
    }
    return true;
}

s16 units(float rad) { return s16(int(std::lround(rad / kUnit))); }

// The stick's direction in the game's pad record for port 1 (-1: none), as Snake's code reads it
int padDirection() {
    static const u32 pads = gameSym("GvPads");
    if (!pads) return -1;
    const u32 w = peekGuest32(pads + kGvDir);  // (module data: read only if its page is in)
    return int(s16(w >> 16));
}

// The weapon button held (Snake has it raised)
bool weaponHeld() {
    static const u32 pads = gameSym("GvPads");
    return pads && (peekGuest32(pads + kGvButtons) & kGvWeapon) != 0;
}

// The game's own first-person view begins: it looks where the player looked (it starts from Snake's facing and
// level, and moves its angles toward targets of its own)
void handToGameView(u32 actor) {
    static const u32 pitchAddr = gameSym("FirstPersonPitch"), yawAddr = gameSym("FirstPersonYaw");
    const s16 yaw = units(s_yaw);
    const s16 pitch = s16(std::clamp(-int(units(s_pitch)), kFpPitchUp, kFpPitchDown));
    wr16(actor + kFacing, u16(yaw));
    wr16(actor + kTurnTarget, u16(yaw));
    wr16(actor + kFpEntryYaw, u16(yaw));
    wr16(actor + kFpTargetYaw, u16(yaw));
    wr16(actor + kFpTargetPitch, u16(pitch));
    if (yawAddr) wr16(yawAddr, u16(yaw));
    if (pitchAddr) wr16(pitchAddr, u16(pitch));
    logf("fps", "the game's first-person view takes over, looking at yaw %d, pitch %d", yaw, pitch);
}

// ... and ends: first-person mode goes on looking where it looked last
void takeFromGameView() {
    static const u32 pitchAddr = gameSym("FirstPersonPitch"), yawAddr = gameSym("FirstPersonYaw");
    if (!pitchAddr || !yawAddr) return;
    s_yaw = float(s16(rd16(yawAddr))) * kUnit;
    s_pitch = std::clamp(-float(s16(rd16(pitchAddr))) * kUnit, -kMaxPitch, kMaxPitch);
}

void end() {
    if (s_hidObj) showBody();
    if (!s_on) return;
    s_on = false;
    logf("fps", "first-person mode lets go of the camera");
}
}  // namespace

bool active() { return s_on && viRetraceCount() - s_onAt < 10; }

// Save states: the body the mode hid and which of its flags were the mode's (the state's memory has them set; loaded
// with the mode off, Snake must show again). What was looked at goes with the old state: looking starts again from
// Snake's facing.
void saveState(u32& obj, u32& bits) {
    obj = s_hidObj;
    bits = s_hidBits;
}
void loadState(u32 obj, u32 bits) {
    s_hidObj = obj;
    s_hidBits = bits;
    s_on = s_have = s_gameFp = false;
    s_gameFpAt = 0;
}

// Snake turned to where the player looks, now (his facing and the target his turning brings it to)
void faceLook() {
    if (!active() || snakeAgainstWall()) return;
    const u32 actor = snakeActor();
    if (!actor || actor != s_actorSeen) return;
    wr16(actor + kFacing, u16(units(s_yaw)));
    wr16(actor + kTurnTarget, u16(units(s_yaw)));
}

bool aimWalk() { return active() && s_standing && !snakeAgainstWall(); }

void look(float yaw, float pitch) {
    if (!active()) return;
    s_turnYaw += yaw;
    s_turnPitch += pitch;
}

}  // namespace fps

void hle_CameraApply(Ctx& c) {
    using namespace fps;
    static const GuestFn orig = lookupOrig(gameSym("CameraApply"));
    if (!orig) fatal("hle_CameraApply: CameraApply is not hooked at its symbols.txt address");
    const u32 state = c.r[4];
    if (c.r[3] != 0) {
        orig(c);
        return;
    }
    const u32 actor = snakeActor();
    const u32 now = viRetraceCount();
    // R2_FPS_SET=<seconds>:<0|1>[,...] (tests): the setting switched then, as the menu does
    if (static const char* sw = getenv("R2_FPS_SET"); sw) {
        static const u64 t0 = tbNow();
        static const char* next = sw;
        char* end = nullptr;
        const double at = next && *next ? strtod(next, &end) : -1.0;
        if (at >= 0.0 && end && *end == ':' && double(tbNow() - t0) / double(kTbClock) >= at) {
            settings::get().fpsMode = end[1] == '1';
            logf("fps", "test: first-person mode %s", settings::get().fpsMode ? "on" : "off");
            next = strchr(end, ',');
            if (next) next++;
        }
    }
    {  // each camera the game picks for the world's view (with the mode on: which kinds it keeps)
        static u32 lastCam = 0;
        static int lines = 0;
        const u32 cam = c.r[5];
        if (cam != lastCam && settings::get().fpsMode && lines < 300 && isMem1(cam) && isMem1(cam + 0xA0)) {
            lines++;
            lastCam = cam;
            logf("fps", "the game's camera: %08X (flags %08X, mode %u)", cam, rd32(cam + 0x90), rd32(cam + 0x98));
        }
    }
    // (a new stage, or Snake put elsewhere at once: what was looked at belongs to where he was)
    if (actor) {
        const float x = rdf(actor + kRoot), z = rdf(actor + kRoot + 8);
        if (actor != s_actorSeen || std::fabs(x - s_rootSeen[0]) + std::fabs(z - s_rootSeen[1]) > 2000.f) s_have = false;
        s_rootSeen[0] = x;
        s_rootSeen[1] = z;
    }
    if (actor != s_actorSeen) s_actorSeen = actor;
    if (!gameInPlay()) s_have = false;
    const bool gameFp = settings::get().fpsMode && actor && gameFirstPerson();
    if (gameFp && !s_gameFp && s_have && now - s_onAt < 30) handToGameView(actor);
    s_gameFp = gameFp;
    if (gameFp) s_gameFpAt = now;
    if (!wanted(actor, c.r[5]) || !isMem1(state) || !isMem1(state + 0x24)) {
        end();
        orig(c);
        return;
    }
    if (!s_on) {
        s_on = true;
        const char* from = "where it looked";
        if (s_gameFpAt && now - s_gameFpAt < 30) {
            takeFromGameView();
            from = "where the game's first-person view looked";
        } else if (!s_have) {
            s_yaw = float(s16(rd16(actor + kFacing))) * kUnit;
            s_pitch = 0.f;
            from = "Snake's facing";
        }
        s_have = true;
        s_eyeSet = false;
        s_turnYaw = s_turnPitch = 0.f;
        logf("fps", "first-person mode has the camera (Snake's actor %08X; looking from %s: yaw %d, pitch %d)", actor, from,
             units(s_yaw), units(s_pitch));
    }
    s_onAt = now;
    s_yaw = std::remainder(s_yaw + s_turnYaw, 2.f * kPi);
    s_pitch = std::clamp(s_pitch + s_turnPitch, -kMaxPitch, kMaxPitch);
    s_turnYaw = s_turnPitch = 0.f;
    float ex, ey, ez;
    {
        const float root[3] = {rdf(actor + kRoot), rdf(actor + kRoot + 4), rdf(actor + kRoot + 8)};
        const float head[3] = {rdf(actor + kEye), rdf(actor + kEye + 4), rdf(actor + kEye + 8)};
        s_standing = head[1] - root[1] > 300.f;
        for (int i = 0; i < 3; i++) {
            // (across: the head's offset from the root, which goes where he walks; up: the height itself - the
            // root bobs as much as the head)
            const float off = i == 1 ? head[i] : head[i] - root[i];
            // (a jump of more than a body's length: a new pose all at once - a climb, a fall - taken as it is)
            if (!s_eyeSet || std::fabs(off - s_eyeOff[i]) > 1500.f) s_eyeOff[i] = off;
            else s_eyeOff[i] += (off - s_eyeOff[i]) * kEyeSmooth;
        }
        s_eyeSet = true;
        ex = root[0] + s_eyeOff[0];
        ey = s_eyeOff[1];
        ez = root[2] + s_eyeOff[2];
    }
    const float cp = std::cos(s_pitch);
    const float fx = std::sin(s_yaw) * cp, fy = std::sin(s_pitch), fz = std::cos(s_yaw) * cp;
    u32 saved[9];
    for (u32 i = 0; i < 9; i++) saved[i] = rd32(state + i * 4);
    wrf(state + 0x00, ex);
    wrf(state + 0x04, ey);
    wrf(state + 0x08, ez);
    wrf(state + 0x10, ex + fx * 1000.f);
    wrf(state + 0x14, ey + fy * 1000.f);
    wrf(state + 0x18, ez + fz * 1000.f);
    wrf(state + 0x20, kZoom);
    hideBody(actor);
    static const bool trace = envFlag("R2_FPS_LOG");  // (tests: four times a second, where Snake is and looks)
    if (trace && now % 15 == 0) {
        static const u32 pads = gameSym("GvPads");
        logf("fps", "eye %.0f %.0f %.0f, facing %d, look %d / %d, pad %08X dir %d, game camera %08X eye %.0f %.0f %.0f", ex, ey,
             ez, s16(rd16(actor + kFacing)), units(s_yaw), units(s_pitch), pads ? peekGuest32(pads + 4) : 0, padDirection(),
             c.r[5], bflt(saved[0]), bflt(saved[1]), bflt(saved[2]));
    }
    orig(c);
    for (u32 i = 0; i < 9; i++) wr32(state + i * 4, saved[i]);
    // (after the camera's own: CameraPadOrigin runs before CameraApply in CameraUpdate)
    static const u32 padOrigin = gameSym("PadOrigin");
    // (the stick's up is 2048 before the origin: the camera's yaw + 2048, as the camera sets it)
    if (padOrigin) wr32(padOrigin, u32(int(units(s_yaw)) + 2048) & 0xFFF);
    // With the weapon raised Snake faces where the player looks, every frame: his shots go there (input.cpp: the
    // stick walks him ahead, the game's aiming walk). Otherwise he faces the way he last walked, as the game turns
    // him - turned to the look while standing, he would step on the spot each time the view turns, and the view
    // with his eyes - until the weapon, punch or action button goes down (input.cpp: faceLook at the press) or the
    // game's own first-person view begins (handToGameView). Against a wall he keeps his back to it.
    if (weaponHeld()) faceLook();
}

}  // namespace rt
