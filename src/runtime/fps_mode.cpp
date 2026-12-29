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
//
// His weapon: his body is out of the view, and so, with it, the weapon on his hand. While it is up the mode does what
// the game's own first-person view does: his first-person arms in the view, the weapon's first-person model on them.
#include "coop.h"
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
constexpr float kStandEye = 574.f;          // his eyes above his root standing upright (1,633 over 1,059 in the hangar)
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

// His first-person arms (2026-12-21): a second model of his (21 bones like his body, 55 parts; 0x543505), posed by his
// skeleton every frame and drawn only in the game's own first-person view. That view's start and end (7F2940F8) switch
// two things on his actor: bit 0 of +0xAC4 (set: the arms left out of view 0; the arms' update, 7F28E1EC, sets their
// object's flags from it every frame) and +0x9C0, the slot of the object his weapon hangs from (his body's, +0x1D0, or
// the arms', their controller's +0x30; the weapon's update, 7F24A30C, then draws its first-person model on the arms'
// hand while his body is out of the view, or nothing if the arms are out too - why first-person mode showed no weapon).
constexpr u32 kHeldSlot = 0x9C0;
constexpr u32 kViewBits = 0xAC4;
constexpr u32 kArmsHidden = 1;
constexpr u32 kArms = 0xAC8;                // his first-person arms' controller
constexpr u32 kArmsSlot = 0x30;             // ... the slot of their object
constexpr u32 kArmsTail = 45;               // retraces the arms stay after the weapon goes down (it fires as it is let go)

// His body in view (setting fps_body; 2026-12-21): drawn as the game draws it, his head too - seen from inside, the game
// draws none of its faces (it leaves out faces turned away), so looking down shows his shoulders, arms, chest and legs.
// But he leans as he walks and his head moved in front of his eyes' smoothed place: the back of his head filled the view.
// So with his body shown the view sits ahead of his face, across (not with the pitch), clear of his head.
constexpr float kBodyEyeAhead = 150.f;

// Over the shoulder (setting fps_mode 2; 2026-12-21): the same camera, look, controls and aiming as first-person mode, but
// the view sits behind Snake and over his right shoulder - orbiting his eyes as the view turns and tilts - and he is in
// it, his weapon in his own hands. L2 still aims in the game's own first-person view (the shot where it looks).
// (the distance behind him: setting shoulder_distance, centimeters; across: a little right of him, kept near the middle)
constexpr float kShoulderRight = 140.f, kShoulderUp = 120.f;
bool shoulderView() { return settings::get().fpsMode == 2; }
float s_aimBlend = 0.f;  // over the shoulder: 0 walking, 1 aiming (L2) - the view eased in closer, as aiming games do
float s_tilt = 0.f;      // over the shoulder, aiming: his chest tilted by the aim's pitch (radians, up +; ObjectPose)
u32 s_tiltObj = 0;       // ... the drawn object (his body) it is for

// the shoulder view's place from his eyes and the look (yaw, pitch in radians; blend: walking 0 .. aiming 1)
void shoulderPlace(float yaw, float pitch, float blend, float& ex, float& ey, float& ez) {
    const float back = float(std::clamp(settings::get().shoulderDistance, 40, 200)) * 10.f * (1.f - 0.35f * blend);
    const float right = kShoulderRight + 160.f * blend, up = kShoulderUp - 40.f * blend;
    // (aiming, the view swings up and down around him less than it looks: he stays in it as the aim tilts)
    const float orbit = pitch * (1.f - 0.6f * blend);
    const float cp = std::cos(orbit);
    const float fx = std::sin(yaw) * cp, fy = std::sin(orbit), fz = std::cos(yaw) * cp;
    ex += -fx * back - std::cos(yaw) * right;
    ey += -fy * back + up;
    ez += -fz * back + std::sin(yaw) * right;
}

float s_yaw = 0.f, s_pitch = 0.f;  // radians; pitch up is positive
float s_turnYaw = 0.f, s_turnPitch = 0.f;
bool s_on = false;     // view 0's camera was ours at its last update
bool s_have = false;   // s_yaw / s_pitch are this stage's (kept while the game has the camera for a moment)
u32 s_onAt = 0;        // the retrace of that update
u32 s_gameFpAt = 0;    // the retrace the game's own first-person view was last seen
u32 s_handAt = 0;      // the retrace the mode last handed its look to the game's first-person view
float s_shown[6] = {}; // the eye and the point looked at the mode gave view 0 last (x y z, x y z)
bool s_gameFp = false; // ... and whether it is on now
u32 s_actorSeen = 0;   // Snake's actor at the last update (a new one: a new stage)
float s_eyeOff[3] = {}; // the eye's offset from the root across, and its height: smoothed (his head bobs as he walks)
float s_rootSeen[2] = {}; // his root (x, z) at the last update: a jump is another stage or a loaded state
bool s_standing = false;  // his eyes well above his root (~570 standing, ~0-100 crouched or prone)
bool s_eyeSet = false;
u32 s_hidObj = 0;      // the drawn object we hid, and the bits that were ours
u32 s_hidBits = 0;
u32 s_armsActor = 0;   // the actor whose first-person arms the mode shows (0: none)
u32 s_weaponAt = 0;    // the retrace the weapon was last up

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

// The arms' object in view 0 (their update leaves them out each frame unless the game's own first-person camera is on)
void unhideArms(u32 slot) {
    const u32 obj = rd32(slot);
    if (isMem1(obj) && isMem1(obj + kDrawFlags + 4)) wr32(obj + kDrawFlags, rd32(obj + kDrawFlags) & ~0x1000u);
}

// His first-person arms' object slot (0: none)
u32 armsSlot(u32 actor) {
    const u32 ctl = rd32(actor + kArms);
    if (!isMem1(ctl) || !isMem1(ctl + kArmsSlot + 4)) return 0;
    return isMem1(rd32(ctl + kArmsSlot)) ? ctl + kArmsSlot : 0;
}

// The arms back out of view, his weapon back on his body - once the game's own first-person view, if it has them now,
// is over (they stay as that view leaves them if it ends with them so); nothing if the actor is gone (another stage)
void hideArms() {
    const u32 a = s_armsActor;
    if (!a || gameFirstPerson()) return;
    s_armsActor = 0;
    if (a != snakeActor()) return;
    if (const u32 slot = armsSlot(a); slot && rd32(a + kHeldSlot) == slot) wr32(a + kHeldSlot, a + kBodyField);
    wr32(a + kViewBits, rd32(a + kViewBits) | kArmsHidden);
}

// ... in view, with his weapon on their hand, as the game's own first-person view has them
void showArms(u32 actor) {
    if (s_armsActor && s_armsActor != actor) hideArms();
    const u32 slot = armsSlot(actor);
    if (!slot) return;
    if (!s_armsActor) logf("fps", "his first-person arms shown (his weapon on them)");
    s_armsActor = actor;
    if (rd32(actor + kHeldSlot) == actor + kBodyField) wr32(actor + kHeldSlot, slot);
    wr32(actor + kViewBits, rd32(actor + kViewBits) & ~kArmsHidden);
    unhideArms(slot);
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
    firstPersonAimFrom(yaw, pitch);
    logf("fps", "the game's first-person view takes over, looking at yaw %d, pitch %d", yaw, pitch);
}

// ... and ends: first-person mode goes on looking where it looked last
void takeFromGameView() {
    static const u32 pitchAddr = gameSym("FirstPersonPitch"), yawAddr = gameSym("FirstPersonYaw");
    if (int yaw, pitch; firstPersonOwnAim(yaw, pitch)) {  // (aimed with L2: where the player aimed last)
        s_yaw = float(s16(yaw)) * kUnit;
        s_pitch = std::clamp(-float(pitch) * kUnit, -kMaxPitch, kMaxPitch);
        return;
    }
    if (!pitchAddr || !yawAddr) return;
    s_yaw = float(s16(rd16(yawAddr))) * kUnit;
    s_pitch = std::clamp(-float(s16(rd16(pitchAddr))) * kUnit, -kMaxPitch, kMaxPitch);
}

void end() {
    s_tilt = 0.f;
    s_tiltObj = 0;
    hideArms();
    if (s_hidObj) showBody();
    if (!s_on) return;
    s_on = false;
    logf("fps", "first-person mode lets go of the camera");
}
}  // namespace

bool active() { return s_on && viRetraceCount() - s_onAt < 10; }

// Save states: the body the mode hid and which of its flags were the mode's, and whose first-person arms it showed (the
// state's memory has them so; loaded with the mode off, Snake must show again and his weapon go back on his body). What
// was looked at goes with the old state: looking starts again from Snake's facing.
void saveState(u32& obj, u32& bits, u32& arms) {
    obj = s_hidObj;
    bits = s_hidBits;
    arms = s_armsActor;
}
void loadState(u32 obj, u32 bits, u32 arms) {
    s_hidObj = obj;
    s_hidBits = bits;
    s_armsActor = arms;
    s_on = s_have = s_gameFp = false;
    s_gameFpAt = s_weaponAt = 0;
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

// Strafing while aiming (2026-12-21): the game's walking aim walks Snake the way he faces and turns him toward the stick,
// so it only ever walks ahead of the aim. The mode turns him toward the push at the start of each game frame (frameStart,
// before the game moves him: its own walk and walls), and back to the aim after the game's update (CameraApply's
// faceLook) - he goes sideways or back, facing the aim.
bool s_strafe = false;
float s_strafeAngle = 0.f;  // the push's direction from the aim (radians, left +)
float s_turnBack = 0.f;     // ... his drawn pose turned back by this (ObjectPose), for these drawn objects (his body, his
u32 s_turnObj = 0, s_turnArms = 0;  // first-person arms: the same pose)
void strafe(bool on, float angle) {
    s_strafe = on;
    s_strafeAngle = angle;
}
void frameStart() {
    s_turnBack = 0.f;
    s_turnObj = s_turnArms = 0;
    if (!s_strafe || !active() || snakeAgainstWall()) return;
    const u32 actor = snakeActor();
    if (!actor || actor != s_actorSeen) return;
    s_turnBack = -s_strafeAngle;
    s_turnObj = rd32(actor + kBodyField);
    if (const u32 slot = armsSlot(actor)) s_turnArms = rd32(slot);
    const u16 yaw = u16(units(s_yaw + s_strafeAngle));
    wr16(actor + kFacing, yaw);
    wr16(actor + kTurnTarget, yaw);
}

// After the arms' update (FirstPersonArmsUpdate): kept in view if the mode shows them - before his weapon's update looks
// at them (it shows its first-person model on their hand only while they are in view)
void armsUpdated(u32 ctl) {
    if (!s_armsActor || !active() || !isMem1(s_armsActor + kArms + 4) || rd32(s_armsActor + kArms) != ctl) return;
    if (const u32 slot = armsSlot(s_armsActor)) unhideArms(slot);
}

void look(float yaw, float pitch) {
    if (!active()) return;
    s_turnYaw += yaw;
    s_turnPitch += pitch;
}

// Snake's eyes for the view (smoothed: across, the head's offset from the root; up, its height)
void eyeAt(u32 actor, float& ex, float& ey, float& ez) {
    const float root[3] = {rdf(actor + kRoot), rdf(actor + kRoot + 4), rdf(actor + kRoot + 8)};
    const float head[3] = {rdf(actor + kEye), rdf(actor + kEye + 4), rdf(actor + kEye + 8)};
    s_standing = head[1] - root[1] > 300.f;
    // (his weapon up while he stands: not below his standing eyes - with the M9 he stands bent, his head ~200 lower
    // and between his arms; the SOCOM's stance keeps it there, the FAMAS's ~30 lower)
    const float eyeY = s_armsActor == actor && s_standing ? std::max(head[1], root[1] + kStandEye) : head[1];
    for (int i = 0; i < 3; i++) {
        // (across: the head's offset from the root, which goes where he walks; up: the height itself - the
        // root bobs as much as the head)
        const float off = i == 1 ? eyeY : head[i] - root[i];
        // (a jump of more than a body's length: a new pose all at once - a climb, a fall - taken as it is)
        if (!s_eyeSet || std::fabs(off - s_eyeOff[i]) > 1500.f) s_eyeOff[i] = off;
        else s_eyeOff[i] += (off - s_eyeOff[i]) * kEyeSmooth;
    }
    s_eyeSet = true;
    ex = root[0] + s_eyeOff[0];
    ey = s_eyeOff[1];
    ez = root[2] + s_eyeOff[2];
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
            settings::get().fpsMode = std::clamp(end[1] - '0', 0, 2);
            logf("fps", "test: first-person mode %d", settings::get().fpsMode);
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
    if (gameFp && !s_gameFp && s_have && now - s_onAt < 30) {
        handToGameView(actor);
        s_handAt = now;
    }
    s_gameFp = gameFp;
    if (gameFp) s_gameFpAt = now;
    // The game eases its view from the camera it had to the one it picks (its state here keeps the view and moves a step
    // a frame toward the camera): under first-person mode the camera it had is its own area camera, far above (the mode
    // puts that state back after each frame), so its first-person view swept down from there to Snake's eyes - through
    // walls and ceilings each time L2 aimed (the user's clip; the state was 6,600 above the eyes). Handed over from the
    // mode, the state starts where the mode's view was (its eye and the point it looked at), and the game eases on from
    // there to its own first-person camera: the same eyes, the same way.
    if (gameFp && s_handAt == now && isMem1(state) && isMem1(state + 0x24)) {
        static const bool trace = envFlag("R2_FPS_LOG");
        if (trace)
            logf("fps", "hand-over: the view's state %.0f %.0f %.0f -> the mode's eye %.0f %.0f %.0f", rdf(state), rdf(state + 4),
                 rdf(state + 8), s_shown[0], s_shown[1], s_shown[2]);
        for (u32 i = 0; i < 3; i++) {
            wrf(state + i * 4, s_shown[i]);
            wrf(state + 0x10 + i * 4, s_shown[3 + i]);
        }
    }
    // The aiming view (L2, the right mouse button: the game's own first-person view, where the shot goes where it looks):
    // the mode draws it too, from the angles it keeps there (hle_game.cpp: the player's alone, no auto-aim) - the game's
    // own camera of that view moved on its own at times (the user: "still some snapping of the camera to enemies").
    // First person: from his eyes. Over the shoulder (as aiming works in third-person shooters): the view eases in
    // closer behind his shoulder and he stays in it, his weapon in his own hands - his body shown again (the game hides
    // it in its first-person view: flags 0x3000), his first-person arms left out and his weapon back on his body (+0xAC4
    // bit 0, +0x9C0: as the game's view leaves them when it ends). He stands still while he aims, as the game keeps him.
    if (float aimYaw, aimPitch; gameFp && s_have && isMem1(state) && isMem1(state + 0x24) && firstPersonAimView(aimYaw, aimPitch)) {
        end();
        const float yaw = aimYaw * kUnit, pitch = std::clamp(-aimPitch * kUnit, -kMaxPitch, kMaxPitch);
        float ex, ey, ez;
        eyeAt(actor, ex, ey, ez);
        if (shoulderView()) {
            s_aimBlend += (1.f - s_aimBlend) * 0.2f;
            s_tilt = pitch;
            s_tiltObj = rd32(actor + kBodyField);
            shoulderPlace(yaw, pitch, s_aimBlend, ex, ey, ez);
            const u32 obj = rd32(actor + kBodyField);
            if (isMem1(obj) && isMem1(obj + kDrawFlags + 4)) wr32(obj + kDrawFlags, rd32(obj + kDrawFlags) & ~kHideBits);
            // (the game's view hides each of his parts too: the parts' flags, +0xC0 of each record 0x144 apart from
            // +0x1BC, count s16 at +0x5C - its 7F2BBD04 / 7F2BBC84 set 0x1000 << his view there as the view begins)
            if (isMem1(obj) && isMem1(obj + 0x60)) {
                const int parts = std::clamp(int(s16(rd16(obj + 0x5C))), 0, 64);
                for (int i = 0; i < parts; i++) {
                    const u32 f = obj + 0x1BC + u32(i) * 0x144 + 0xC0;
                    if (isMem1(f + 4)) wr32(f, rd32(f) & ~kHideBits);
                }
            }
            wr32(actor + kHeldSlot, actor + kBodyField);
            wr32(actor + kViewBits, rd32(actor + kViewBits) | kArmsHidden);
        }
        const float cp = std::cos(pitch);
        const float fx = std::sin(yaw) * cp, fy = std::sin(pitch), fz = std::cos(yaw) * cp;
        u32 saved[9];
        for (u32 i = 0; i < 9; i++) saved[i] = rd32(state + i * 4);
        wrf(state + 0x00, ex);
        wrf(state + 0x04, ey);
        wrf(state + 0x08, ez);
        wrf(state + 0x10, ex + fx * 1000.f);
        wrf(state + 0x14, ey + fy * 1000.f);
        wrf(state + 0x18, ez + fz * 1000.f);
        wrf(state + 0x20, kZoom);
        if (static const bool trace = envFlag("R2_FPS_LOG"); trace && now % 15 == 0)
            logf("fps", "aiming view: camera %.0f %.0f %.0f, yaw %d pitch %d, his root %.0f %.0f %.0f", ex, ey, ez, int(aimYaw),
                 int(aimPitch), rdf(actor + kRoot), rdf(actor + kRoot + 4), rdf(actor + kRoot + 8));
        static int lines = 0;
        if (lines++ < 20 && (now - s_handAt) == 1)
            logf("fps", "aiming view drawn by the mode (%s)", shoulderView() ? "over the shoulder" : "first person");
        orig(c);
        for (u32 i = 0; i < 9; i++) wr32(state + i * 4, saved[i]);
        return;
    }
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
    eyeAt(actor, ex, ey, ez);
    const float cp = std::cos(s_pitch);
    const float fx = std::sin(s_yaw) * cp, fy = std::sin(s_pitch), fz = std::cos(s_yaw) * cp;
    // His weapon in view while it is up, and a moment after (it fires as it is let go, then he lowers it), the way the
    // game's own first-person view shows it: his first-person arms holding it (they take his body's pose). His body: in
    // view (setting fps_body), or out of the view while his first-person arms show (his weapon goes on them only then, and
    // his own arms would be a second pair); shown, the view sits ahead of his face (kBodyEyeAhead).
    const bool shoulder = shoulderView();
    const bool weaponUp = weaponHeld();
    if (weaponUp) s_weaponAt = now;
    const bool arms = !shoulder && (weaponUp || (s_weaponAt && now - s_weaponAt < kArmsTail));
    const bool body = shoulder || (settings::get().fpsBody && !arms);
    // (eased in and out: the weapon raised and lowered moves the view along, not in a jump)
    static float ahead = 0.f;
    ahead += ((body && !shoulder ? kBodyEyeAhead : 0.f) - ahead) * 0.25f;
    ex += std::sin(s_yaw) * ahead;
    ez += std::cos(s_yaw) * ahead;
    s_aimBlend += ((shoulder && input::shooterAimHeld() ? 1.f : 0.f) - s_aimBlend) * 0.2f;
    s_tilt = 0.f;
    s_tiltObj = 0;
    if (shoulder) shoulderPlace(s_yaw, s_pitch, s_aimBlend, ex, ey, ez);  // (behind him, over his right shoulder)
    u32 saved[9];
    for (u32 i = 0; i < 9; i++) saved[i] = rd32(state + i * 4);
    wrf(state + 0x00, ex);
    wrf(state + 0x04, ey);
    wrf(state + 0x08, ez);
    wrf(state + 0x10, ex + fx * 1000.f);
    wrf(state + 0x14, ey + fy * 1000.f);
    wrf(state + 0x18, ez + fz * 1000.f);
    wrf(state + 0x20, kZoom);
    for (u32 i = 0; i < 6; i++) s_shown[i] = rdf(state + (i < 3 ? i * 4 : 0x10 + (i - 3) * 4));
    if (arms) showArms(actor);
    else hideArms();
    if (body) showBody();
    else hideBody(actor);
    static const bool trace = envFlag("R2_FPS_LOG");  // (tests: four times a second, where Snake is and looks)
    if (trace && now % 15 == 0) {
        static const u32 pads = gameSym("GvPads");
        logf("fps", "eye %.0f %.0f %.0f (head %.0f, root %.0f), facing %d, look %d / %d, pad %08X dir %d, game camera %08X eye %.0f %.0f %.0f",
             ex, ey, ez, rdf(actor + kEye + 4), rdf(actor + kRoot + 4), s16(rd16(actor + kFacing)), units(s_yaw), units(s_pitch),
             pads ? peekGuest32(pads + 4) : 0, padDirection(), c.r[5], bflt(saved[0]), bflt(saved[1]), bflt(saved[2]));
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
    if (weaponUp) faceLook();
}

// Before the game poses a drawn object: over the shoulder, while he aims, Snake's upper body turned up or down by the aim's
// pitch - the game keeps his aiming pose level whatever its first-person
// view looks at. His pose's rotations are quaternions (pose +0x34, 16 bytes a bone), made again each frame: the turn goes
// in for this pose and the quaternion is put back after it.
void hle_ObjectPose(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("ObjectPose"));
    if (!orig) fatal("hle_ObjectPose: ObjectPose is not hooked at its symbols.txt address");
    using namespace fps;
    const u32 pose = c.r[3], obj = c.r[4];
    coop::beforePose(pose, obj);  // (online co-op: a guard that the partner's game moves)
    // R2_LISTS_LOG=1: what the game's lists for drawing a swapped body come to (cast_model.cpp counts it beforehand)
    static const bool listsLog = getenv("R2_LISTS_LOG") != nullptr;
    if (listsLog && isMem1(obj) && isMem1(obj + 0x144) && isMem1(rd32(obj + 0x48)) && rd32(rd32(obj + 0x48) + 0x10) >> 24 == 1) {
        static u32 seen[3];
        const u32 now[3] = {rd32(obj + 0x13C), rd32(obj + 0x140), rd32(obj + 0x144)};
        if (memcmp(seen, now, sizeof now)) logf("game", "lists of the body %08X: %d plain, %d blended, %d shadow", obj, int(now[0]), int(now[1]), int(now[2]));
        memcpy(seen, now, sizeof now);
    }
    const bool tilt = s_tiltObj && obj == s_tiltObj && s_tilt != 0.f;
    const bool turn = s_turnBack != 0.f && obj && (obj == s_turnObj || obj == s_turnArms);
    const u32 rots = (tilt || turn) && isMem1(pose) && isMem1(pose + 0x40) ? rd32(pose + 0x34) : 0;
    constexpr u32 kBones = 21;
    if (!rots || !isMem1(rots) || !isMem1(rots + kBones * 16)) {
        orig(c);
        coop::afterPose(pose, obj);  // (Snake as he stands now, for the partner's game)
        return;
    }
    u32 saved[kBones * 4];
    for (u32 i = 0; i < kBones * 4; i++) saved[i] = rd32(rots + i * 4);
    auto get = [&](u32 b, float q[4]) {
        for (u32 i = 0; i < 4; i++) q[i] = bflt(rd32(rots + b * 16 + i * 4));
    };
    auto put = [&](u32 b, const float q[4]) {
        for (u32 i = 0; i < 4; i++) wr32(rots + b * 16 + i * 4, fbits(q[i]));
    };
    // (each bone's rotation is his body's own, not its parent's: turned alone, the chest only moved where the arms hang,
    // not where they point - measured, the gun's matrix unchanged. So his whole upper body turns together: the chest 2,
    // the arms 3-10, the neck 11 and the head 12, about the line across his body (model X); the positions follow.)
    if (tilt) {
        // (measured from the gun's matrix, aiming 31 degrees down: this way its barrel pointed 35 down, the other way 26 up)
        static const float sign = getenv("R2_TILT_SIGN") ? float(atof(getenv("R2_TILT_SIGN"))) : -1.f;  // (tests)
        const float h = sign * s_tilt * 0.5f, rx = std::sin(h), rw = std::cos(h);
        for (u32 b = 2; b <= 12; b++) {  // r * q, r a turn about model X
            float q[4], n[4];
            get(b, q);
            n[0] = rw * q[0] + rx * q[3];
            n[1] = rw * q[1] - rx * q[2];
            n[2] = rw * q[2] + rx * q[1];
            n[3] = rw * q[3] - rx * q[0];
            put(b, n);
        }
    }
    // Strafing: the game drew him the way he moved (the facing he had as it moved him); all of him turned back to the aim
    // about the upright (model Y), round his root
    if (turn) {
        // (seen strafing right: this way he faces the aim; the other way he turned twice as far)
        static const float sign = getenv("R2_TURN_SIGN") ? float(atof(getenv("R2_TURN_SIGN"))) : 1.f;  // (tests)
        const float h = sign * s_turnBack * 0.5f, ry = std::sin(h), rw = std::cos(h);
        for (u32 b = 0; b < kBones; b++) {  // r * q, r a turn about model Y
            float q[4], n[4];
            get(b, q);
            n[0] = rw * q[0] + ry * q[2];
            n[1] = rw * q[1] + ry * q[3];
            n[2] = rw * q[2] - ry * q[0];
            n[3] = rw * q[3] - ry * q[1];
            put(b, n);
        }
    }
    orig(c);
    coop::afterPose(pose, obj);
    for (u32 i = 0; i < kBones * 4; i++) wr32(rots + i * 4, saved[i]);
}

void hle_FirstPersonArmsUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("FirstPersonArmsUpdate"));
    if (!orig) fatal("hle_FirstPersonArmsUpdate: FirstPersonArmsUpdate is not hooked at its symbols.txt address");
    const u32 ctl = c.r[3];
    orig(c);
    fps::armsUpdated(ctl);
}

}  // namespace rt
