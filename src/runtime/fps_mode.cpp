// First-person mode (setting fps_mode, the GAMEPLAY tab): the whole game played from Snake's eyes.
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
#include <array>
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
constexpr int kShoulderFar = 400;  // (settings.cpp and the menu have the same range)
bool shoulderView() { return settings::get().fpsMode == 2; }
float s_aimBlend = 0.f;  // over the shoulder: 0 walking, 1 aiming (L2) - the view eased in closer, as aiming games do
float s_tilt = 0.f;      // over the shoulder, aiming: his chest tilted by the aim's pitch (radians, up +; ObjectPose)
u32 s_tiltObj = 0;       // ... the drawn object (his body) it is for

// the shoulder view's place from his eyes and the look (yaw, pitch in radians; blend: walking 0 .. aiming 1)
void shoulderPlace(float yaw, float pitch, float blend, float& ex, float& ey, float& ez) {
    const float back = float(std::clamp(settings::get().shoulderDistance, 40, kShoulderFar)) * 10.f * (1.f - 0.35f * blend);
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
u32 s_aimsAt = 0;      // the retrace the mode last drew the aiming view (L2, the right mouse button)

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

// What Snake does (his actor's act, +0xA44: the function that is his work now). The mode writes his facing only while he
// stands, walks or squats: everything else (a grip on a guard, a ladder, a locker) turns him itself, and a facing of the
// mode's put him through walls (discussion 68: out of a locker into the void) or broke the grip.
constexpr u32 kAct = 0xA44, kUpperAct = 0xA58, kArmsStep = 0xA78, kShotAt = 0xA84;
constexpr u32 kWeapon = 0x9B0, kWeaponKind = 0x9BC;  // the weapon's slot, and what the game's table says of it
enum class Act { None, Free, Aims, Locker, Other };
Act actNow() {
    const u32 a = snakeActor();
    if (!a) return Act::None;
    static const u32 free[] = {gameSym("SnakeStandAct"), gameSym("SnakeMoveAct"), gameSym("SnakeSquatAct")};
    // (weapons with a view of their own: the PSG1's scope, the Stinger's sight, the Nikita and its missile)
    static const u32 aims[] = {gameSym("SnakeAimRifleAct"), gameSym("SnakeAimStingerAct"), gameSym("SnakeNikitaAct")};
    static const u32 locker[] = {gameSym("SnakeGetsIn"), gameSym("SnakeInLocker"), gameSym("SnakeGetsOut"), gameSym("SnakeIsFound"),
                                 gameSym("SnakeToNextLocker")};
    const u32 act = rd32(a + kAct);
    for (const u32 x : free)
        if (act && act == x) return Act::Free;
    for (const u32 x : aims)
        if (act && act == x) return Act::Aims;
    for (const u32 x : locker)
        if (act && act == x) return Act::Locker;
    return Act::Other;
}

// His gun is up (his arms are at the act of aiming and shooting), or a thrown weapon is about to go
bool armsBusy(u32 actor) { return rd32(actor + kUpperAct) != 0; }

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

// A scene of the script's in play (an elevator that comes, Meryl opening a door): the script has taken the controller and
// shows it with another camera than the one before - the game's to show (discussion 68)
bool scriptShows(u32 cam, bool newStage) {
    static const u32 pads = gameSym("Pads");
    static u32 before = 0;
    static bool was = false;
    constexpr u32 kPadFlags = 0x28, kOffByScript = 2;
    const bool off = pads && (peekGuest32(pads + kPadFlags) & kOffByScript) != 0;
    if (!off || newStage) before = cam;
    const bool shows = off && cam != before;
    if (shows != was) {
        was = shows;
        static int lines = 0;
        if (lines++ < 100) logf("fps", "%s", shows ? "a scene of the script's: the game's camera shows it" : "the script's scene is over");
    }
    return shows;
}

// Whether view 0's camera is the player's eyes this frame
// His head and his root as an area's first pictures find them: not posed yet, they are no place to look from (the
// Heliport's searchlights take their beams' length from the view's distance: from such a place the game counted without end)
bool posed(u32 actor) {
    float apart = 0.f, most = 0.f;
    bool good = true;
    float v[6];
    for (u32 i = 0; i < 3; i++) {
        v[i] = rdf(actor + kRoot + i * 4), v[3 + i] = rdf(actor + kEye + i * 4);
        good = good && std::isfinite(v[i]) && std::isfinite(v[3 + i]);
        apart = std::max(apart, std::fabs(v[3 + i] - v[i]));
        most = std::max(most, std::fabs(v[3 + i]));
    }
    good = good && apart > 1.f && apart < 4000.f && most < 1e7f;
    static bool was = true;
    if (good != was)
        logf("fps", "Snake's pose %s: root %.0f %.0f %.0f, head %.0f %.0f %.0f", good ? "is there" : "is not there yet: the game's view", v[0], v[1],
             v[2], v[3], v[4], v[5]);
    was = good;
    return good;
}

bool wanted(u32 actor, u32 cam, bool newStage) {
    const bool script = scriptShows(cam, newStage);
    if (!settings::get().fpsMode || !actor || !gameInPlay() || codecOpen() || gamePaused()) return false;
    if (gameFirstPerson()) return false;  // the game's own first-person view (Z, ducts, the elevator's panel)
    const Act act = actNow();
    if (script || act == Act::Locker || act == Act::Aims) return false;
    if (!areaCamera(cam)) {
        static u32 told = 0;
        if (cam != told) {
            told = cam;
            logf("fps", "the game's camera %08X is a first-person view of its own (flags %08X, mode %u): the game shows it", cam,
                 isMem1(cam) ? rd32(cam + kCamFlags) : 0, isMem1(cam) ? rd32(cam + 0x98) : 0);
        }
        return false;
    }
    return posed(actor);
}

// --- the world's walls (the game's own line test, what its cameras and its bullets ask) ---
// A call of the game's in the middle of another one of its functions: the registers that a call may change are put back
struct Aside {
    Ctx& c;
    u32 r[13], lr, ctr, so, ov, ca, xerBytes, sp;
    double f[14], ps1[14];
    u8 cr[8];
    u32 at;  // room for the call's vectors: 0x40 bytes
    explicit Aside(Ctx& ctx) : c(ctx), lr(ctx.lr), ctr(ctx.ctr), so(ctx.so), ov(ctx.ov), ca(ctx.ca), xerBytes(ctx.xerBytes), sp(ctx.r[1]) {
        memcpy(r, c.r, sizeof r), memcpy(f, c.f, sizeof f), memcpy(ps1, c.ps1, sizeof ps1), memcpy(cr, c.cr, sizeof cr);
        at = (sp - 0x60) & ~31u;
        wr32(at - 0x20, sp);
        c.r[1] = at - 0x20;
    }
    ~Aside() {
        memcpy(c.r, r, sizeof r), memcpy(c.f, f, sizeof f), memcpy(c.ps1, ps1, sizeof ps1), memcpy(c.cr, cr, sizeof cr);
        c.lr = lr, c.ctr = ctr, c.so = so, c.ov = ov, c.ca = ca, c.xerBytes = xerBytes;
        c.r[1] = sp;
    }
    Aside(const Aside&) = delete;
};
// How far the line from a to b goes before a wall or a floor (1: all the way), as the game's lasers and bullets ask it: its
// walls and floors and those that move (0xF), but for what they go through (0x44)
float freePart(Aside& aside, const float a[3], const float b[3]) {
    static const u32 shown = gameSym("ShownGrounds");  // (the number of the part of the stage that is shown)
    static const GuestFn blocked = lookupFn(gameSym("LineIsBlocked")), where = lookupFn(gameSym("LineBlockedAt"));
    if (!blocked || !where || !shown) return 1.f;
    Ctx& c = aside.c;
    for (u32 i = 0; i < 3; i++) wrf(aside.at + i * 4, a[i]), wrf(aside.at + 0x10 + i * 4, b[i]);
    wrf(aside.at + 0x0C, 1.f), wrf(aside.at + 0x1C, 1.f);
    callGame(c, blocked, {rd32(shown), aside.at, aside.at + 0x10, 0xF, 0x44, 0x44});
    if (!c.r[3]) return 1.f;
    callGame(c, where, {aside.at + 0x20});
    float all = 0.f, part = 0.f;
    for (u32 i = 0; i < 3; i++) {
        all += (b[i] - a[i]) * (b[i] - a[i]);
        const float d = rdf(aside.at + 0x20 + i * 4) - a[i];
        part += d * d;
    }
    return all > 1.f && part >= 0.f ? std::min(1.f, std::sqrt(part / all)) : 1.f;
}

// The view behind him kept on his side of the walls: as far from his eyes as the lines to it (and to around it, for the
// picture's edges) are free, less a little. At once when a wall comes between, eased back out. Too near him, his body is
// left out as in first person (it would fill the picture).
float s_free = 1.f;
bool s_squeezed = false;
void keepInside(Ctx& c, const float eye[3], float yaw, float& ex, float& ey, float& ez) {
    static const bool off = envFlag("R2_FPS_NO_WALLS");  // (tests)
    const float way[3] = {ex - eye[0], ey - eye[1], ez - eye[2]};
    const float length = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    float part = 1.f;
    if (length > 1.f && !off) {
        constexpr float kAround = 160.f, kApart = 130.f;
        const float rx = -std::cos(yaw), rz = std::sin(yaw);
        Aside aside(c);
        for (const auto& o : {std::array<float, 2>{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const float to[3] = {ex + rx * o[0] * kAround, ey + o[1] * kAround, ez + rz * o[0] * kAround};
            part = std::min(part, freePart(aside, eye, to));
        }
        if (part < 1.f) part = std::max(0.05f, part - kApart / length);
    }
    s_free = part < s_free ? part : s_free + (part - s_free) * 0.08f;
    ex = eye[0] + way[0] * s_free, ey = eye[1] + way[1] * s_free, ez = eye[2] + way[2] * s_free;
    const float from = length * s_free;
    s_squeezed = from < (s_squeezed ? 520.f : 380.f);
}

// --- where his shots go ---
// The game shoots along the gun in his hand. The mode's view is beside and above that line, so what was in the picture's
// middle was not what the shot met: a wall behind a guard's head, not the head (discussion 68). While the mode draws the view
// the gun points at what its middle shows (HeldGunUpdate: its laser and its shots, not its picture in his hand).
float s_ray[6] = {};     // the view the mode drew last: its eye, and the way it looks (length 1)
float s_rayFrom = 0.f;   // ... how far ahead of that eye Snake is
u32 s_rayAt = 0;         // ... the retrace of it

void noteRay(const float eye[3], float ex, float ey, float ez, float fx, float fy, float fz) {
    s_ray[0] = ex, s_ray[1] = ey, s_ray[2] = ez, s_ray[3] = fx, s_ray[4] = fy, s_ray[5] = fz;
    s_rayFrom = std::max(0.f, (eye[0] - ex) * fx + (eye[1] - ey) * fy + (eye[2] - ez) * fz);
    s_rayAt = viRetraceCount();
}

// What the middle of the view shows: somebody who can be aimed at (they are no walls: the game's list of them), else the
// first wall, else far away. Returns how far it is from the view's eye.
float middleShows(Ctx& c, float at[3], bool* somebody) {
    constexpr float kFar = 40000.f, kWide = 420.f;
    const float* e = s_ray;
    const float* f = s_ray + 3;
    const float start = s_rayFrom + 250.f;  // (past Snake himself)
    static const u32 list = gameSym("AimTargets");
    float depth = kFar;
    {
        const float a[3] = {e[0] + f[0] * start, e[1] + f[1] * start, e[2] + f[2] * start};
        const float b[3] = {e[0] + f[0] * kFar, e[1] + f[1] * kFar, e[2] + f[2] * kFar};
        Aside aside(c);
        depth = start + (kFar - start) * freePart(aside, a, b);
    }
    *somebody = false;
    const float flat = f[0] * f[0] + f[2] * f[2];
    u32 t = list ? rd32(list) : 0;
    for (int n = 0; n < 64 && isMem1(t) && isMem1(t + 0x20) && flat > 0.01f; n++, t = rd32(t + 0x1C)) {
        const u32 place = rd32(t), control = rd32(t + 0x10);
        if (!isMem1(place) || !isMem1(place + 0x40)) continue;
        // (upright: his feet's place, up to above the place that the game aims at)
        const bool feet = isMem1(control) && isMem1(control + 0x10);
        const float x = feet ? rdf(control) : rdf(place + 0x30), z = feet ? rdf(control + 8) : rdf(place + 0x38);
        const float top = rdf(place + 0x34) + 650.f, low = (feet ? std::min(rdf(control + 4), top - 1200.f) : top - 1300.f) - 200.f;
        const float d = ((x - e[0]) * f[0] + (z - e[2]) * f[2]) / flat;
        if (!(d > start) || d >= depth) continue;
        const float px = e[0] + f[0] * d - x, pz = e[2] + f[2] * d - z, y = e[1] + f[1] * d;
        if (px * px + pz * pz > kWide * kWide || y < low || y > top) continue;
        depth = d;
        *somebody = true;
    }
    for (int i = 0; i < 3; i++) at[i] = e[i] + f[i] * depth;
    return depth;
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

// The game's own first-person view goes on without the mode's aiming view from behind him (a wall too near, R3): his body out
// of it again and his arms in, as the game had them when it began (its 7F2940F8)
u32 s_aimShown = 0;  // the actor whose body the aiming view showed (0: none)
void hideFromHisView(u32 actor) {
    if (!s_aimShown || s_aimShown != actor) return;
    s_aimShown = 0;
    const u32 obj = rd32(actor + kBodyField), bit = 0x1000u << (rd32(actor + 0xF8C) & 1);
    if (isMem1(obj) && isMem1(obj + 0x60)) {
        wr32(obj + kDrawFlags, rd32(obj + kDrawFlags) | bit);
        const int parts = std::clamp(int(s16(rd16(obj + 0x5C))), 0, 64);
        for (int i = 0; i < parts; i++) {
            const u32 f = obj + 0x1BC + u32(i) * 0x144 + 0xC0;
            if (isMem1(f + 4)) wr32(f, rd32(f) | bit);
        }
    }
    if (const u32 slot = armsSlot(actor)) wr32(actor + kHeldSlot, slot);
    wr32(actor + kViewBits, rd32(actor + kViewBits) & ~kArmsHidden);
}

void end() {
    s_squeezed = false;
    s_free = 1.f;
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
bool aims() { return s_aimsAt && viRetraceCount() - s_aimsAt < 10; }
bool freeAct() { return actNow() == Act::Free; }
bool aimAct() { return actNow() == Act::Aims; }
bool lockerAct() { return actNow() == Act::Locker; }
bool missileFlies() {
    static const u32 state = gameSym("NikitaState");
    return state && rd32(state) != 0;
}
bool heldWeapon(int& slot, u32& flags, bool& ownView) {
    const u32 actor = snakeActor();
    if (!actor) return false;
    slot = int(rd32(actor + kWeapon));
    // (the table is the module's data: its page may be out now, so what was read last for a weapon is kept)
    static std::array<u32, 32> flagsOf{};
    static std::array<bool, 32> ownOf{};
    const u32 kind = rd32(actor + kWeaponKind), i = u32(slot) < 32 ? u32(slot) : 0;
    if (i && (kind >> 24 == 0x7F || isMem1(kind)) && (peekGuest32(kind) || peekGuest32(kind + 8))) {
        ownOf[i] = peekGuest32(kind + 4) != 0;
        flagsOf[i] = peekGuest32(kind + 8);
    }
    ownView = ownOf[i], flags = flagsOf[i];
    return true;
}
// The gun kept up between the FAMAS's bursts (input.cpp lightPress): its act lowers it after a shot once the button is only
// lightly down, by the frame of that shot
void keepGunUp() {
    const u32 actor = snakeActor();
    static const u32 shoots = gameSym("SnakeShootAct");
    if (actor && shoots && rd32(actor + kUpperAct) == shoots && rd32(actor + kArmsStep) == 0) wr32(actor + kShotAt, 0);
}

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
    if (!active() || snakeAgainstWall() || !freeAct()) return;
    const u32 actor = snakeActor();
    if (!actor || actor != s_actorSeen) return;
    wr16(actor + kFacing, u16(units(s_yaw)));
    wr16(actor + kTurnTarget, u16(units(s_yaw)));
}

bool aimWalk() {
    if (!active() || !s_standing || snakeAgainstWall() || !freeAct()) return false;
    const u32 actor = snakeActor();
    return actor && rd32(actor + kWeapon) != 0 && armsBusy(actor);
}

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
    if (!s_strafe || !active() || snakeAgainstWall() || !freeAct()) return;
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
    // (punches, kicks, a grip on a guard: his head goes with them, the view only a little - discussion 68)
    const float smooth = actNow() == Act::Other ? kEyeSmooth * 0.3f : kEyeSmooth;
    for (int i = 0; i < 3; i++) {
        // (across: the head's offset from the root, which goes where he walks; up: the height itself - the
        // root bobs as much as the head)
        const float off = i == 1 ? eyeY : head[i] - root[i];
        // (a jump of more than a body's length: a new pose all at once - a climb, a fall - taken as it is)
        if (!s_eyeSet || std::fabs(off - s_eyeOff[i]) > 1500.f) s_eyeOff[i] = off;
        else s_eyeOff[i] += (off - s_eyeOff[i]) * smooth;
    }
    s_eyeSet = true;
    ex = root[0] + s_eyeOff[0];
    ey = s_eyeOff[1];
    ez = root[2] + s_eyeOff[2];
}

}  // namespace fps

// R2_SNAKE_AT=<s>:<place>,... (tests): that many seconds after the start Snake stands at that place - "locker<n>" (before the
// stage's n-th locker, facing it), "target<n>/<millimeters>" (that far behind the n-th one who can be aimed at, facing him;
// less than 0: before him) or "<x>/<y>/<z>/<facing>" (the game's units)
static u32 testTarget(int n) {
    u32 t = rd32(gameSym("AimTargets"));
    for (; n > 0 && isMem1(t); n--) t = rd32(t + 0x1C);
    return isMem1(t) && isMem1(rd32(t)) ? t : 0;
}
// R2_LOOK_AT=<s>:<n>/<height>[*<s>] (tests): the view's middle is kept on that target meanwhile, that far above its feet
static void testLook() {
    using namespace fps;
    static const char* s = getenv("R2_LOOK_AT");
    static const u64 t0 = tbNow();
    if (!s || !*s) return;
    static double from = 0, len = 4;
    static int n = -1;
    static float height = 1650;
    if (n < 0) {
        char* e;
        from = strtod(s, &e), n = int(strtol(e + 1, &e, 10));
        if (*e == '/') height = float(strtod(e + 1, &e));
        if (*e == '*') len = strtod(e + 1, &e);
    }
    const double t = double(tbNow() - t0) / double(kTbClock);
    if (t < from || t > from + len || viRetraceCount() - s_rayAt > 6) return;
    const u32 target = testTarget(n), control = target ? rd32(target + 0x10) : 0;
    if (!isMem1(control)) return;
    const float d[3] = {rdf(control) - s_ray[0], rdf(rd32(target) + 0x34) + height - 1300.f - s_ray[1], rdf(control + 8) - s_ray[2]};
    const float yaw = std::atan2(d[0], d[2]), pitch = std::atan2(d[1], std::sqrt(d[0] * d[0] + d[2] * d[2]));
    const float yawNow = std::atan2(s_ray[3], s_ray[5]), pitchNow = std::asin(std::clamp(s_ray[4], -1.f, 1.f));
    if (active()) {
        s_yaw = yaw, s_pitch = std::clamp(pitch, -kMaxPitch, kMaxPitch);
    } else if (aims()) {
        firstPersonTurn(std::remainder(yaw - yawNow, 2.f * kPi) / kUnit * 0.5f, -(pitch - pitchNow) / kUnit * 0.5f);
    }
}
static void testPlace(Ctx& c, u32 actor) {
    using fps::rdf, fps::wrf;
    static const char* s = getenv("R2_SNAKE_AT");
    static const u64 t0 = tbNow();
    if (!s || !*s || !actor) return;
    char* end;
    if (double(tbNow() - t0) / double(kTbClock) < strtod(s, &end)) return;
    float at[3] = {};
    int facing = 0;
    const char* what = *end ? end + 1 : end;
    if (!strncmp(what, "locker", 6)) {
        const u32 lockers = rd32(gameSym("LockersPtr")), n = u32(atoi(what + 6));
        const u32 count = isMem1(lockers) ? rd16(lockers + 0x20) : 0;
        logf("fps", "test: %u lockers here", count);
        for (u32 i = 0; i < count; i++) {
            const u32 l = rd32(lockers + 0x24) + i * 0x470;
            logf("fps", "test: locker %u: name %06X flags %X at %.0f %.0f %.0f yaw %d", i, rd32(l + 0x290), rd32(l + 0x294), rdf(l + 0xBC), rdf(l + 0xC0),
                 rdf(l + 0xC4), s16(rd16(l + 0x2B0)));
        }
        if (n < count) {
            const u32 l = rd32(lockers + 0x24) + n * 0x470;
            const u32 m = rd32(l) + 4;  // (its matrix; Snake uses it from (-500, 0, 950) in it, looking to its -z)
            for (u32 i = 0; i < 3; i++) at[i] = rdf(m + 0x30 + i * 4) - 500.f * rdf(m + i * 4) + 950.f * rdf(m + 0x20 + i * 4);
            at[1] = rdf(actor + 0x44);
            facing = int(std::lround(std::atan2(-rdf(m + 0x20), -rdf(m + 0x28)) / fps::kUnit));
        }
    } else if (int n = 0, apart = 700; sscanf(what, "target%d/%d", &n, &apart) >= 1) {
        for (int i = 0; i < 24; i++)
            if (const u32 t = testTarget(i))
                logf("fps", "test: target %d: %08X at %.0f %.0f %.0f, control %08X", i, t, rdf(rd32(t) + 0x30), rdf(rd32(t) + 0x34), rdf(rd32(t) + 0x38),
                     rd32(t + 0x10));
        const u32 t = testTarget(n), control = t ? rd32(t + 0x10) : 0;
        if (isMem1(control)) {
            facing = s16(rd16(control + 0x22));
            const float y = float(facing) * fps::kUnit;
            at[0] = rdf(control) - std::sin(y) * float(apart), at[1] = rdf(control + 4), at[2] = rdf(control + 8) - std::cos(y) * float(apart);
            if (apart < 0) facing += 2048;
            static const GuestFn maps = lookupFn(gameSym("ControlSetMaps"));
            fps::Aside aside(c);
            callGame(c, maps, {actor + 0x40, rd32(control + 0xA0)});
        }
    } else if (sscanf(what, "%f/%f/%f/%d", &at[0], &at[1], &at[2], &facing) != 4) {
        return;
    }
    const char* next = strchr(what, ',');
    s = next ? next + 1 : "";
    static const GuestFn place = lookupFn(gameSym("ControlSetPosition"));
    fps::Aside aside(c);
    for (u32 i = 0; i < 3; i++) wrf(aside.at + i * 4, at[i]);
    wr32(aside.at + 12, rd32(actor + 0x4C));
    callGame(c, place, {actor + 0x40, aside.at});
    wr16(actor + fps::kFacing, u16(facing)), wr16(actor + fps::kTurnTarget, u16(facing)), wr16(actor + 0x6A, u16(facing));
    fps::end();
    fps::s_have = false;
    logf("fps", "test: Snake stands at %.0f %.0f %.0f, facing %d", at[0], at[1], at[2], facing);
}

// The world's camera jumped (its eye by more than a meter, or its look by more than 25 degrees, from one frame to the
// next): a cut to another camera, for the log's [slow] lines.
static u32 s_cutAt = 0;
static void noteCameraCut(u32 state, u32 now) {
    using namespace fps;
    static float last[6] = {};
    float v[6];
    for (u32 i = 0; i < 3; i++) v[i] = rdf(state + i * 4), v[3 + i] = rdf(state + 0x10 + i * 4) - v[i];
    const auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const float moved[3] = {v[0] - last[0], v[1] - last[1], v[2] - last[2]};
    const float lengths = std::sqrt(dot(v + 3, v + 3) * dot(last + 3, last + 3));
    if (dot(moved, moved) > 1000.f * 1000.f || dot(v + 3, last + 3) < 0.906f * lengths) s_cutAt = now;
    std::copy(v, v + 6, last);
}
bool cameraCutLately() { return s_cutAt && viRetraceCount() - s_cutAt <= 4; }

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
    if (isMem1(state) && isMem1(state + 0x18)) noteCameraCut(state, now);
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
        if (actor != s_actorSeen || std::fabs(x - s_rootSeen[0]) + std::fabs(z - s_rootSeen[1]) > 2000.f) {
            if (s_on) end();  // (starts again below, from his facing)
            s_have = false;
        }
        s_rootSeen[0] = x;
        s_rootSeen[1] = z;
    }
    testPlace(c, gameInPlay() ? actor : 0);
    testLook();
    const bool newStage = actor != s_actorSeen;
    if (newStage) s_actorSeen = actor;
    if (!gameInPlay()) s_have = false;
    const Act act = actNow();
    if (act == Act::Locker) s_have = false;  // (out of it he faces the other way: the look starts from there)
    const bool gameFp = settings::get().fpsMode && actor && gameFirstPerson();
    if (gameFp && !s_gameFp && s_have && now - s_onAt < 30) {
        // (his facing and the view's angles only where they are his to turn: not in a duct, a locker, at a panel)
        if (act == Act::Free || act == Act::Aims) handToGameView(actor);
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
    // With the player's own first-person view on (R3 held or switched on), aiming stays in it: the game's camera, his eyes.
    if (float aimYaw, aimPitch; gameFp && s_have && isMem1(state) && isMem1(state + 0x24) && firstPersonAimView(aimYaw, aimPitch) &&
                                !(shoulderView() && input::firstPersonHeld())) {
        const float freeWas = s_free;
        const bool squeezedWas = s_squeezed;
        end();
        s_free = freeWas, s_squeezed = squeezedWas;  // (the same place behind him: no new start)
        s_aimsAt = now;
        const float yaw = aimYaw * kUnit, pitch = std::clamp(-aimPitch * kUnit, -kMaxPitch, kMaxPitch);
        float ex, ey, ez;
        eyeAt(actor, ex, ey, ez);
        const float eye[3] = {ex, ey, ez};
        if (shoulderView()) {
            s_aimBlend += (1.f - s_aimBlend) * 0.2f;
            shoulderPlace(yaw, pitch, s_aimBlend, ex, ey, ez);
            keepInside(c, eye, yaw, ex, ey, ez);
        }
        if (shoulderView() && !s_squeezed) {
            s_tilt = pitch;
            s_tiltObj = rd32(actor + kBodyField);
            s_aimShown = actor;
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
        if (s_squeezed) hideFromHisView(actor);
        const float cp = std::cos(pitch);
        const float fx = std::sin(yaw) * cp, fy = std::sin(pitch), fz = std::cos(yaw) * cp;
        noteRay(eye, ex, ey, ez, fx, fy, fz);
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
    if (gameFp) hideFromHisView(actor);
    s_aimShown = 0;
    if (!wanted(actor, c.r[5], newStage) || !isMem1(state) || !isMem1(state + 0x24)) {
        static const bool trace = envFlag("R2_FPS_LOG");
        if (trace && actor && settings::get().fpsMode && now % 15 == 0)
            logf("fps", "the game's view: facing %d, act %08X / %08X, first person %d (aim %d, own %d, L2 %d, session %d, held %d), at %.0f %.0f %.0f", s16(rd16(actor + kFacing)),
                 rd32(actor + kAct), rd32(actor + kUpperAct), int(gameFirstPerson()), int(firstPersonAim()), int(firstPersonOwnNow()),
                 int(input::shooterAiming()), int(firstPersonAimSession()), int(input::firstPersonHeld()), rdf(actor + kRoot), rdf(actor + kRoot + 4), rdf(actor + kRoot + 8));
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
    const float eye[3] = {ex, ey, ez};
    const float cp = std::cos(s_pitch);
    const float fx = std::sin(s_yaw) * cp, fy = std::sin(s_pitch), fz = std::cos(s_yaw) * cp;
    // His weapon in view while it is up, and a moment after (it fires as it is let go, then he lowers it), the way the
    // game's own first-person view shows it: his first-person arms holding it (they take his body's pose). His body: in
    // view (setting fps_body), or out of the view while his first-person arms show (his weapon goes on them only then, and
    // his own arms would be a second pair); shown, the view sits ahead of his face (kBodyEyeAhead).
    s_aimBlend += ((shoulderView() && input::shooterAimHeld() ? 1.f : 0.f) - s_aimBlend) * 0.2f;
    if (shoulderView()) {  // (behind him, over his right shoulder, on his side of the walls)
        shoulderPlace(s_yaw, s_pitch, s_aimBlend, ex, ey, ez);
        keepInside(c, eye, s_yaw, ex, ey, ez);
    }
    const bool shoulder = shoulderView() && !s_squeezed;
    // (a weapon in his hands and nothing else to do with them: the same button grips a guard with bare hands)
    const bool weaponUp = weaponHeld() && act == Act::Free && rd32(actor + kWeapon) != 0;
    if (weaponUp) s_weaponAt = now;
    const bool arms = !shoulder && (weaponUp || (s_weaponAt && now - s_weaponAt < kArmsTail));
    const bool body = shoulder || (settings::get().fpsBody && !arms && !shoulderView());
    // (eased in and out: the weapon raised and lowered moves the view along, not in a jump)
    static float ahead = 0.f;
    ahead += ((body && !shoulderView() ? kBodyEyeAhead : 0.f) - ahead) * 0.25f;
    ex += std::sin(s_yaw) * ahead;
    ez += std::cos(s_yaw) * ahead;
    s_tilt = 0.f;
    s_tiltObj = 0;
    noteRay(eye, ex, ey, ez, fx, fy, fz);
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
        logf("fps", "eye %.0f %.0f %.0f (head %.0f, root %.0f), facing %d, look %d / %d, pad %08X dir %d, game camera %08X eye %.0f %.0f %.0f, act %08X / %08X, view %.0f%% free%s",
             ex, ey, ez, rdf(actor + kEye + 4), rdf(actor + kRoot + 4), s16(rd16(actor + kFacing)), units(s_yaw), units(s_pitch),
             pads ? peekGuest32(pads + 4) : 0, padDirection(), c.r[5], bflt(saved[0]), bflt(saved[1]), bflt(saved[2]), rd32(actor + kAct),
             rd32(actor + kUpperAct), s_free * 100.f, s_squeezed ? " (his body left out)" : "");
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

// A gun in Snake's hand, every frame: its laser and its shots go along the hand's matrix (its -Y). While the mode draws the
// view, that matrix points at what the view's middle shows for this call (middleShows); put back after it.
void hle_HeldGunUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("HeldGunUpdate"));
    if (!orig) fatal("hle_HeldGunUpdate: HeldGunUpdate is not hooked at its symbols.txt address");
    using namespace fps;
    constexpr u32 kHolder = 0x1C4, kPart = 0x224, kState = 0x228, kKind = 0x248, kHidden = 0x260, kAims = 1, kShoots = 2;
    constexpr u32 kParts = 0x1BC, kPartSize = 0x144;
    const u32 gun = c.r[3];
    const u32 now = viRetraceCount();
    u32 m = 0;
    if (s_rayAt && now - s_rayAt < 6 && isMem1(gun) && isMem1(gun + 0x270) && isMem1(rd32(gun + kState))) {
        const u32 state = rd32(rd32(gun + kState));
        const u32 holder = rd32(gun + kHolder), part = isMem1(rd32(gun + kPart)) ? rd32(rd32(gun + kPart)) : 99;
        if ((state == kAims || state == kShoots) && isMem1(holder) && isMem1(rd32(holder)) && isMem1(rd32(rd32(holder))) && part < 64)
            m = rd32(rd32(holder)) + kParts + part * kPartSize;
    }
    if (!m || !isMem1(m + 0x40)) {
        orig(c);
        return;
    }
    u32 saved[16];
    for (u32 i = 0; i < 16; i++) saved[i] = rd32(m + i * 4);
    float row[4][3];
    for (u32 i = 0; i < 4; i++)
        for (u32 k = 0; k < 3; k++) row[i][k] = bflt(saved[i * 4 + k]);
    // where the shots' line lies beside the hand (the game's table of the guns' muzzles: x and z, by kind and by whose model)
    static const float own[10][2] = {{17.5f, 69.7f}, {17, 67}, {17.5f, 78.7f}, {17, 17}, {17.5f, 70.7f}, {20, 57}, {47, 92}, {20, 57}, {17.5f, 78.7f}, {17, 67}};
    static const float his[10][2] = {{17.5f, 28}, {17.5f, -7}, {17.5f, -10}, {17, 42}, {17.5f, 44.7f}, {20, 57}, {47, 92}, {20, 57}, {26.5f, 34.7f}, {17.5f, -7}};
    const u32 kind = std::min(rd32(gun + kKind), 9u);
    static const u32 body = gameSym("SnakeActorPtr");
    const u32 obj = isMem1(rd32(body)) ? rd32(rd32(body)) : 0;
    const bool eyes = isMem1(obj) && (rd32(obj + kDrawFlags) & rd32(gun + kHidden)) != 0;
    const float* side = eyes ? own[kind] : his[kind];
    float at[3];
    bool somebody;
    const float depth = middleShows(c, at, &somebody);
    float worst = 1.f;
    for (int pass = 0; pass < 2; pass++) {
        float d[3], a[3], dl = 0.f, al = 0.f;
        for (int k = 0; k < 3; k++) {
            d[k] = at[k] - (row[3][k] + side[0] * row[0][k] + side[1] * row[2][k]);
            a[k] = -row[1][k];
            dl += d[k] * d[k], al += a[k] * a[k];
        }
        dl = std::sqrt(dl), al = std::sqrt(al);
        if (dl < 700.f || al < 0.5f) break;
        float cosv = 0.f;
        for (int k = 0; k < 3; k++) d[k] /= dl, a[k] /= al, cosv += a[k] * d[k];
        if (pass == 0) worst = cosv;
        if (cosv < 0.5f) break;  // (still on its way up: more than 60 degrees off)
        const float v[3] = {a[1] * d[2] - a[2] * d[1], a[2] * d[0] - a[0] * d[2], a[0] * d[1] - a[1] * d[0]};
        for (int i = 0; i < 3; i++) {  // (the smallest turn that takes a to d)
            const float p[3] = {row[i][0], row[i][1], row[i][2]};
            const float vp = v[0] * p[0] + v[1] * p[1] + v[2] * p[2];
            const float x[3] = {v[1] * p[2] - v[2] * p[1], v[2] * p[0] - v[0] * p[2], v[0] * p[1] - v[1] * p[0]};
            for (int k = 0; k < 3; k++) row[i][k] = p[k] * cosv + x[k] + v[k] * vp / (1.f + cosv);
        }
    }
    for (u32 i = 0; i < 3; i++)
        for (u32 k = 0; k < 3; k++) wrf(m + i * 16 + k * 4, row[i][k]);
    static const bool trace = envFlag("R2_FPS_LOG");
    if (trace && (rd32(rd32(gun + kState)) == kShoots || now % 30 == 0))
        logf("fps", "%s: at %.0f %.0f %.0f, %.1f m from the view (%s), the gun was %.1f degrees off", rd32(rd32(gun + kState)) == kShoots ? "shot" : "aim",
             at[0], at[1], at[2], depth / 1000.f, somebody ? "somebody" : "a wall or far", std::acos(std::clamp(worst, -1.f, 1.f)) * 180.f / kPi);
    orig(c);
    for (u32 i = 0; i < 16; i++) wr32(m + i * 4, saved[i]);
}

// The pad records are filled (every frame's start): how hard the weapon button is pressed. The game was written for a pad
// with buttons that feel it: lightly pressed the FAMAS is only raised, and a Nikita let down so is not fired. A GameCube
// pad's button is always hard; the shooter controls press it as they need (input.cpp weaponPressure).
void hle_PadsUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("PadsUpdate"));
    if (!orig) fatal("hle_PadsUpdate: PadsUpdate is not hooked at its symbols.txt address");
    orig(c);
    const int pressure = input::weaponPressure();
    if (pressure < 0) return;
    static const u32 pads = gameSym("Pads"), gv = gameSym("GvPads");
    constexpr u32 kButtons = 0x04, kPressures = 0x18, kSquare = 7;
    for (const u32 p : {pads, gv})
        if (rd32(p + kButtons) & fps::kGvWeapon) wr8(p + kPressures + kSquare, u8(pressure));
    if (pressure >= 24) fps::keepGunUp();
}

void hle_FirstPersonArmsUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("FirstPersonArmsUpdate"));
    if (!orig) fatal("hle_FirstPersonArmsUpdate: FirstPersonArmsUpdate is not hooked at its symbols.txt address");
    const u32 ctl = c.r[3];
    orig(c);
    fps::armsUpdated(ctl);
}

}  // namespace rt
