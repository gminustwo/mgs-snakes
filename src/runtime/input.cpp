// Controllers: Aurora reads gamepads (SDL3, GameCube adapters) and the keyboard; the result
// feeds the SI model (hw/hw.cpp), which answers the game's own controller polling.
#ifdef _WIN32
#include <windows.h>
#endif

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <aurora/aurora.h>
#include <aurora/input.hpp>
#include <aurora/pad.hpp>
#include <dolphin/pad.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "coop.h"
#include "gyro.h"
#include "hw/gx_fifo.h"
#include "hotkeys.h"
#include "mod_store.h"
#include "runtime.h"
#include "settings.h"

namespace rt::input {

namespace {
bool s_ready = false;

// R2_INPUT="<vblank>:<BUTTON>[*frames],...": scripted presses for automated runs.
struct Press {
    u64 start, frames;
    u32 button;  // GameCube buttons; kStick* / kTrig* above them
    u8 value = 0;  // kTrig*: the analog trigger value
};
// script names SUP / SDOWN / SLEFT / SRIGHT: the main stick pushed fully that way; CUP / CDOWN /
// CLEFT / CRIGHT: the C-stick; LT<n> / RT<n>: the left / right trigger's analog value n (0-255)
// without the digital L / R press
constexpr u32 kStickUp = 1u << 16, kStickDown = 1u << 17, kStickLeft = 1u << 18, kStickRight = 1u << 19;
constexpr u32 kTrigL = 1u << 20, kTrigR = 1u << 21;
constexpr u32 kCUp = 1u << 22, kCDown = 1u << 23, kCLeft = 1u << 24, kCRight = 1u << 25;
std::vector<Press> s_script;
u64 s_vblank = 0;

void parseScript(const char* s) {
    static const struct {
        const char* name;
        u32 bit;
    } names[] = {{"LEFT", 0x0001},      {"RIGHT", 0x0002},     {"DOWN", 0x0004},      {"UP", 0x0008},
                 {"Z", 0x0010},         {"R", 0x0020},         {"L", 0x0040},         {"A", 0x0100},
                 {"B", 0x0200},         {"X", 0x0400},         {"Y", 0x0800},         {"START", 0x1000},
                 {"SUP", kStickUp},     {"SDOWN", kStickDown}, {"SLEFT", kStickLeft}, {"SRIGHT", kStickRight},
                 {"CUP", kCUp},         {"CDOWN", kCDown},     {"CLEFT", kCLeft},     {"CRIGHT", kCRight}};
    while (*s) {
        char* end;
        const u64 start = strtoull(s, &end, 10);
        if (*end != ':') break;
        s = end + 1;
        std::string name;
        while (*s && *s != '*' && *s != ',') name += *s++;
        u64 frames = 6;
        if (*s == '*') frames = strtoull(s + 1, const_cast<char**>(&s), 10);
        for (auto& n : names)
            if (name == n.name) s_script.push_back({start, frames, n.bit});
        if (name.size() > 2 && (name[0] == 'L' || name[0] == 'R') && name[1] == 'T' && isdigit(u8(name[2])))
            s_script.push_back({start, frames, name[0] == 'L' ? kTrigL : kTrigR, u8(std::min(255, atoi(name.c_str() + 2)))});
        while (*s == ',') s++;
    }
    logf("input", "%zu scripted presses", s_script.size());
}

// The keyboard's GameCube bindings (keyboard_layout=gamecube; the Controls page's keyboard rows): the
// keys stand for the GameCube buttons. With the Master Collection layouts the port reads the keys
// itself (kbmApply) and port 1 takes no keyboard bindings at all (useAuroraKeyboard). Those layouts
// used to hand Aurora an empty default list instead, which changed nothing (Aurora replaces defaults
// control by control), so these keys stayed on beside the layout's: E crouched as well as acting, R
// went to first person as well as the weapons, 1 opened the items with the codec, 2 the weapons
// instead of pausing (issues #12, #40, #42).
void defaultKeyboard() {
    using aurora::binding::Binding;
    using aurora::binding::PhysicalInput;
    const auto& c = aurora::pad::controls();
    std::vector<Binding> keys;
    auto key = [&](aurora::binding::ControlId target, SDL_Scancode k, float scale = 1.f) {
        keys.push_back({.input = {.control = PhysicalInput::Key{k}}, .target = target, .scale = scale});
    };
    // Moving: WASD or the arrow keys; C-stick: IJKL.
    key(c.leftX, SDL_SCANCODE_A, -1.f);
    key(c.leftX, SDL_SCANCODE_D, 1.f);
    key(c.leftY, SDL_SCANCODE_W, 1.f);
    key(c.leftY, SDL_SCANCODE_S, -1.f);
    key(c.leftX, SDL_SCANCODE_LEFT, -1.f);
    key(c.leftX, SDL_SCANCODE_RIGHT, 1.f);
    key(c.leftY, SDL_SCANCODE_UP, 1.f);
    key(c.leftY, SDL_SCANCODE_DOWN, -1.f);
    key(c.rightX, SDL_SCANCODE_J, -1.f);
    key(c.rightX, SDL_SCANCODE_L, 1.f);
    key(c.rightY, SDL_SCANCODE_I, 1.f);
    key(c.rightY, SDL_SCANCODE_K, -1.f);
    key(c.a, SDL_SCANCODE_SPACE);
    key(c.b, SDL_SCANCODE_LSHIFT);
    key(c.x, SDL_SCANCODE_E);
    key(c.y, SDL_SCANCODE_Q);
    key(c.z, SDL_SCANCODE_R);
    key(c.l, SDL_SCANCODE_1);
    key(c.triggerL, SDL_SCANCODE_1);
    key(c.r, SDL_SCANCODE_2);
    key(c.triggerR, SDL_SCANCODE_2);
    key(c.start, SDL_SCANCODE_RETURN);
    key(c.up, SDL_SCANCODE_T);
    key(c.down, SDL_SCANCODE_G);
    key(c.left, SDL_SCANCODE_F);
    key(c.right, SDL_SCANCODE_H);
    aurora::pad::set_default_keyboard_bindings(0, std::move(keys));
}

// Aurora's keyboard bindings feed port 1 only with keyboard_layout=gamecube (Aurora patch 0059);
// the player's own GameCube key bindings stay stored for that layout either way.
// Test runs (R2_BACKGROUND, R2_HEADLESS, R2_INPUT) never read the real keyboard and mouse: their window
// can still get the keyboard focus, and then took the keys typed on the PC meanwhile (a run of 2026-12-06
// lost a scripted press to them). Scripted keys come from R2_KEY_SCRIPT.
bool automatedInput() {
    static const bool a = envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS") || getenv("R2_INPUT");
    return a;
}

void useAuroraKeyboard(int keyboardLayout) {
    aurora::pad::set_keyboard_enabled(0, keyboardLayout == 2 && (!automatedInput() || getenv("R2_KEY_EVENTS")));
}

// --- controller updates off the game thread ---------------------------------------------------
// SDL rescans its controllers inside SDL_UpdateJoysticks when Windows reports a device change:
// DirectInput, SDL's HIDAPI driver and its raw input driver each open every HID device and ask
// it for its names (on the user's machine 52 interfaces, ~0.5 s a pass: a Steam Controller
// puck's 13 at 18 ms each, wireless receivers, RGB controllers), holding SDL's joystick lock.
// SDL's event pump ran that on the game's thread: frames of 3-4 s at random moments, mid-cutscene
// too (Battle of Hoth; the profile showed hid.dll under dinput8.dll and SDL3.dll). The input
// thread now updates the controllers (SDL_HINT_AUTO_UPDATE_JOYSTICKS is off, gx_bridge.cpp)
// under s_joyMutex, and the game thread's own SDL controller calls (pads, rumble, hotkeys, menu)
// only try that mutex (JoystickAccess): while a scan runs they keep the previous state. Aurora's
// controller state itself comes from SDL events, which the window's event pump still delivers.
std::mutex s_joyMutex;

#ifdef __ANDROID__
// Android: rumble reaches the motors through Java (SDL's haptic and controller calls, JNI), and the
// game asks for it on a guest thread's fiber, whose stack ART does not know: it took the call for a
// stack overflow (StackOverflowError) and aborted the app at the game's first vibration, a touch
// player's phone included (e7ad05b). The game thread only marks the change; the input thread
// (joystickThread, a thread of its own) applies it.
std::atomic<bool> s_rumbleDirty{false};
void applyRumble();
#endif

void joystickThread() {
#ifdef _WIN32
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    LARGE_INTEGER due{};
    due.QuadPart = -20000;  // 2 ms (100 ns units), then every 2 ms: 500 Hz
    SetWaitableTimer(timer, &due, 2, nullptr, nullptr, FALSE);
#else
    auto next = std::chrono::steady_clock::now();
#endif
    u64 lastLog = 0;
    for (;;) {
#ifdef _WIN32
        WaitForSingleObject(timer, INFINITE);
#else
        next += std::chrono::milliseconds(2);  // 500 Hz
        std::this_thread::sleep_until(next);
#endif
        // A controller came or went: Aurora opens or closes it on the game thread (SDL calls that
        // wait for the joystick lock), so no new scan starts before it has.
        if (SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_EVENT_GAMEPAD_ADDED, SDL_EVENT_GAMEPAD_REMAPPED) > 0) continue;
        const u64 t0 = tbNow();
        {
            std::lock_guard lock(s_joyMutex);
            SDL_UpdateJoysticks();
#ifdef __ANDROID__
            if (s_rumbleDirty.exchange(false)) applyRumble();  // (set only with Aurora's pads up)
#endif
        }
        const u64 t1 = tbNow();
        if (t1 - t0 > kTbClock / 10 && t1 - lastLog > kTbClock) {
            lastLog = t1;
            logf("input", "controller scan: %.0f ms on the input thread (the game kept running)",
                 double(t1 - t0) * 1000.0 / double(kTbClock));
        }
    }
}

// R2_JOY_SCAN_TEST=<seconds>: from then on, every 5 s the input thread holds SDL's joystick lock
// for 3 s, as a slow device scan does (the game thread must keep its frame rate)
void scanTest() {
    const char* e = getenv("R2_JOY_SCAN_TEST");
    if (!e) return;
    const double start = atof(e);
    std::thread([start] {
        std::this_thread::sleep_for(std::chrono::duration<double>(start));
        for (int i = 0; i < 6; i++) {
            {
                std::lock_guard lock(s_joyMutex);
                SDL_LockJoysticks();
                logf("input", "scan test: joystick lock held for 3 s");
                std::this_thread::sleep_for(std::chrono::seconds(3));
                SDL_UnlockJoysticks();
            }
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }).detach();
}

PADStatus s_lastPads[PAD_CHANMAX] = {};  // what PADRead gave last (reused while a scan runs)
u32 s_rumbleWant[PAD_CHANMAX] = {}, s_rumbleSent[PAD_CHANMAX] = {};

// Keep the mouse in the window (setting confine_mouse, issue #57): SDL's mouse grab while in play
// with the keyboard and mouse and the window focused. Without it the pointer (hidden in play) went
// on to a second monitor, or a click at a borderless fullscreen window's edge landed on another
// window and the game lost the mouse. Menus, the controller, Alt + Tab and test runs let it go.
bool s_grab = false;
void setGrab(bool on) {
    if (on == s_grab) return;
    s_grab = on;
    if (SDL_Window* w = aurora_get_window()) SDL_SetWindowMouseGrab(w, on);
    static int lines = 0;
    if (lines++ < 40) logf("input", "mouse %s", on ? "kept in the window (setting Keep mouse in window)" : "free to leave the window");
}

u64 s_rumblePreviewEndTb = 0;  // the Vibration row's short rumble at the new strength (previewRumble)

// Vibration (settings rumble, issue #55): 0% sends no rumble at all; otherwise the player's controller
// runs its motors at the strength's share of their range - Aurora's controller intensity, half of the
// range at 100% (what the game's rumble always had), the whole range at 200%.
void applyRumble() {  // JoystickAccess held
    const int strength = std::clamp(settings::get().rumble, 0, 200);
    const bool preview = s_rumblePreviewEndTb && tbNow() < s_rumblePreviewEndTb;
    if (!preview) s_rumblePreviewEndTb = 0;
    bool any = preview;
    for (u32 i = 0; i < PAD_CHANMAX; i++) any |= s_rumbleWant[i] == PAD_MOTOR_RUMBLE;
    if (strength > 0 && any) {
        const u16 v = u16(std::min(65535l, std::lround(32767.5 * strength / 100.0)));
        u16 lo = 0, hi = 0;
        if (PADGetRumbleIntensity(0, &lo, &hi) && (lo != v || hi != v) && PADSetRumbleIntensity(0, v, v)) {
            static int lines = 0;
            if (lines++ < 20) logf("input", "vibration %d%%: the motors at %.0f%% of their range", strength, v * 100.0 / 65535.0);
            if (s_rumbleSent[0] == PAD_MOTOR_RUMBLE) s_rumbleSent[0] = ~0u;  // (a running motor takes the new strength)
        }
    }
    for (u32 i = 0; i < PAD_CHANMAX; i++) {
        u32 cmd = i == 0 && preview ? PAD_MOTOR_RUMBLE : s_rumbleWant[i];
        if (strength == 0 && cmd == PAD_MOTOR_RUMBLE) cmd = PAD_MOTOR_STOP;
        if (cmd != s_rumbleSent[i]) {
            s_rumbleSent[i] = cmd;
            if (static bool told = false; !told && cmd == PAD_MOTOR_RUMBLE && !preview) {
                told = true;  // (for reports of no vibration: did the game ask for any?)
                logf("input", "the game's first vibration, sent to port %u", i + 1);
            }
            PADControlMotor(i, cmd);
        }
    }
}

// The game thread's rumble change: applied now (JoystickAccess held), or on Android by the input thread
void rumbleChanged() {
#ifdef __ANDROID__
    s_rumbleDirty = true;
#else
    applyRumble();
#endif
}

// Port 1 follows the controller in use: one on no port that has a button pressed (or a trigger
// or stick pushed most of the way) takes port 1 over. Aurora's automatic assignment gives port 1
// to the first controller it saw, and the order in which SDL finds them (XInput, Bluetooth, USB
// receivers, Steam's virtual pads) is arbitrary: the user's 8BitDo on its USB receiver did nothing
// next to an Elite 2. The takeover pins port 1 to that controller in Aurora; a pin left in
// input.json (the menu saves the profiles) is undone at the next start, and a pin whose
// controller went away goes back to automatic.
void followActiveController() {  // JoystickAccess held
    const aurora::input::SourceId current = aurora::pad::port_controller(0);
    if (!current && aurora::pad::port_preference(0).state == aurora::pad::PortAssignment::Controller) aurora::pad::set_port_auto(0);
    static std::vector<std::pair<SDL_JoystickID, bool>> s_active;  // per gamepad: in use at the last poll
    decltype(s_active) now;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    if (!ids) return;
    for (int i = 0; i < n; i++) {
        SDL_Gamepad* g = SDL_GetGamepadFromID(ids[i]);
        const aurora::input::SourceId src = g ? aurora::input::source_for_gamepad(ids[i]) : 0;
        if (!src) continue;
        bool active = false;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && !active; b++) active = SDL_GetGamepadButton(g, SDL_GamepadButton(b));
        for (SDL_GamepadAxis a : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER})
            active |= SDL_GetGamepadAxis(g, a) > 16000;
        for (SDL_GamepadAxis a : {SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY})
            active |= std::abs(int(SDL_GetGamepadAxis(g, a))) > 24000;
        // a controller seen for the first time counts as in use: one connecting with a button held
        // (or a stick resting off-centre) takes nothing over until it is let go and used again
        bool was = true;
        for (const auto& [id, act] : s_active)
            if (id == ids[i]) was = act;
        now.emplace_back(ids[i], active);
        if (!active || was || src == current) continue;
        bool otherPort = false;
        for (u32 p = 1; p < 4; p++) otherPort |= aurora::pad::port_controller(p) == src;
        if (otherPort || !aurora::pad::set_port_controller(0, src)) continue;
        logf("input", "port 1: '%s' (vid %04x, pid %04x) took over, a button was pressed", SDL_GetGamepadName(g),
             SDL_GetGamepadVendor(g), SDL_GetGamepadProduct(g));
    }
    SDL_free(ids);
    s_active = std::move(now);
}

bool s_port1PlayStation = false;  // port 1's controller is a PlayStation one (button prompts)

// What shakes when the game rumbles (issue #66). A controller's motors are what SDL reports: on Android
// only those the system can drive (Android 12 and later, over its own driver for the controller), and
// with none of those the phone or tablet vibrates instead, if it can (Aurora patch 0067).
const char* vibrationText(SDL_Gamepad* g) {  // JoystickAccess held
    if (SDL_GetBooleanProperty(SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false))
        return PADGetForceDeviceRumble(0) ? "on this device (chosen; the controller has motors too)" : "the controller's motors";
#ifdef __ANDROID__
    return PADSupportsRumbleIntensity(0) ? "on this device (the controller has no motors Android can drive)"
                                         : "none (no motors Android can drive, in the controller or this device)";
#else
    return "none reported by the controller";
#endif
}

// the session log says which controller port 1 has whenever that changes (automatic or taken over)
void logPort1() {  // JoystickAccess held
    static aurora::input::SourceId s_logged = 0;
    const auto src = aurora::pad::port_controller(0);
    if (src == s_logged) return;
    s_logged = src;
    SDL_Gamepad* g = src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
    const SDL_GamepadType type = g ? SDL_GetGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
    s_port1PlayStation = isPlayStation(type);
    const char* typeName = SDL_GetGamepadStringForType(type);
    if (g) {
        // how it is connected, and whether it is Steam Input's virtual pad (Valve's vendor id,
        // 28de: Steam then reads the real controller and its own layout sits in between)
        const SDL_JoystickConnectionState cs = SDL_GetGamepadConnectionState(g);
        const char* conn = cs == SDL_JOYSTICK_CONNECTION_WIRED      ? "wired"
                           : cs == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless"
                                                                    : "connection unknown";
        const bool steamVirtual = SDL_GetGamepadVendor(g) == 0x28DE && SDL_GetGamepadProduct(g) == 0x11FF;
        logf("input", "port 1 controller: '%s' (vid %04x, pid %04x, type %s, %s)%s; vibration: %s", SDL_GetGamepadName(g),
             SDL_GetGamepadVendor(g), SDL_GetGamepadProduct(g), typeName ? typeName : "standard", conn,
             steamVirtual ? "; Steam Input's virtual pad (Steam reads the real controller)" : "", vibrationText(g));
    } else
        logf("input", "port 1 controller: none (keyboard only)");
}

// Aurora's stick deadzone works on each axis alone and cuts without rescaling: with its default
// (24%) an axis jumped from 0 to a quarter of its travel as the stick left the deadzone, and
// small aiming moves snapped to the axes ("jittery, not smooth": issue #9). It is turned off for
// every controller (the profile's useDeadzones, once per controller and session) and shapeStick
// applies the settings instead.
// Triggers: Aurora presses the digital L / R (the GameCube trigger's click) at the profile's
// trigger threshold (95% of the travel). A trigger rebound in the Controls page before 1.1 bound
// the click to the trigger's axis at the default threshold (0.5): full boost / brake from half
// travel on ("only full-press boosts and full brakes": issue #6). Such bindings get the
// profile's threshold here; the menu binds new ones with it (menu.cpp bindRow).
// s_curveTriggers: the port's controller has emulated triggers (not a GameCube adapter's).
bool s_curveTriggers[4] = {};
std::vector<aurora::input::SourceId> s_setUp;  // controllers set up this session
void setUpControllers() {  // JoystickAccess held
    auto& s_done = s_setUp;
    for (u32 port = 0; port < 4; port++) {
        const auto src = aurora::pad::port_controller(port);
        const auto target = aurora::pad::ProfileTarget::controller(src);
        const aurora::pad::Profile* prof = src ? aurora::pad::profile(target) : nullptr;
        s_curveTriggers[port] = prof && prof->settings.emulateTriggers;
        if (!src || std::find(s_done.begin(), s_done.end(), src) != s_done.end()) continue;
        s_done.push_back(src);
        aurora::pad::ProfileSettings s = prof ? prof->settings : aurora::pad::ProfileSettings{};
        if (s.useDeadzones) {
            s.useDeadzones = false;
            if (!aurora::pad::set_settings(target, s)) logf("input", "port %u: Aurora's stick deadzone could not be turned off", port + 1);
        }
        const auto& c = aurora::pad::controls();
        for (const bool left : {true, false}) {
            const float threshold = left ? s.leftTriggerThreshold : s.rightTriggerThreshold;
            auto list = aurora::pad::bindings_for_control(target, left ? c.l : c.r);
            bool changed = false;
            for (auto& b : list)
                if (const auto* ax = b.input.control.get_if<aurora::binding::PhysicalInput::GamepadAxis>();
                    ax && (ax->axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || ax->axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) &&
                    b.threshold < threshold) {
                    b.threshold = threshold;
                    changed = true;
                }
            if (changed && aurora::pad::set_binding(target, left ? c.l : c.r, std::move(list)))
                logf("input", "port %u: the %s trigger's click moved to %.0f%% of its travel (was a rebind at half)", port + 1,
                     left ? "left" : "right", threshold * 100.f);
        }
    }
}

// A controller's analog trigger spread over its travel up to the click. The game takes a trigger
// through the SDK's PADClamp (values up to 30 read 0, 170 and more full: (v - 30) / 140, measured
// in flight) as an analog throttle and brake (0x7FC31D30: half a trigger = half throttle, the
// click adds the boost / full brake). Aurora reports the travel as 0-255, so the throttle was
// full at 67% and the last quarter before the click did nothing; a GameCube trigger builds up
// until it clicks. Now 4% of the travel reads 0 and the click's threshold full (170). (Those notes are Red Two's, from
// Rogue Leader; the curve and the click point are kept the same here.) The Twin Snakes uses the
// same SDK PADClamp (0x8002DE34, its table 800630B0: 30 / 180) and opens the item (L) / weapon (R)
// window at any value past it: raw 31, ~4% of the pull (measured at the dock, 2026-11-23); the
// click at 95% adds nothing it needs.
void curveTrigger(u8& v, bool clicked) {
    if (clicked) return;  // Aurora's full press with the click (180)
    constexpr float kRest = 0.04f, kClick = 31151.f / 32767.f;  // Aurora's trigger threshold
    const float t = float(v) / 255.f, full = kClick;
    v = t <= kRest ? 0 : u8(std::min(170l, std::lround(30.f + (t - kRest) / (full - kRest) * 140.f)));
}

// R2_TRIGGER_TEST=<seconds> (automated runs, with R2_BG_PADS=1): a virtual gamepad takes port 1
// with a full right trigger, then holds it at several depths and logs what port 1 gets; then
// the right trigger's click is bound at half travel (a rebind from before 1.1) and set up again:
// at 60% the click must stay off.
void triggerTest(const PADStatus& p1) {  // JoystickAccess held
    static const double start = getenv("R2_TRIGGER_TEST") ? atof(getenv("R2_TRIGGER_TEST")) : -1.0;
    if (start < 0) return;
    static const auto t0 = std::chrono::steady_clock::now();
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() - start;
    static SDL_Joystick* joy = nullptr;
    static SDL_JoystickID id = 0;
    static int step = -1;
    constexpr int kSteps = 14, kRebind = 9;
    if (t < 0 || step >= kSteps) return;
    if (!joy) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Twin Snakes Decomp trigger test pad";
        id = SDL_AttachVirtualJoystick(&desc);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
        logf("input", "trigger test: virtual gamepad %s", joy ? "attached" : SDL_GetError());
        if (!joy) step = 99;
        return;
    }
    // every 0.5 s from 1 s on: set the trigger, and log what port 1 got from the previous one
    static const float depth[kSteps] = {1.f, 0.f, 0.02f, 0.25f, 0.5f, 0.75f, 0.9f, 0.94f, 0.97f, 0.f, 0.f, 0.6f, 0.97f, 0.f};
    const int now = int((t - 1.0) / 0.5);
    if (now <= step || now < 0) return;
    if (step >= 0)
        logf("input", "trigger test: right trigger at %3.0f%%: port 1 trigger R %3u, R click %d", depth[step] * 100.f,
             p1.triggerRight, int((p1.button & PAD_TRIGGER_R) != 0));
    step = now;
    if (step >= kSteps) return;
    if (step == kRebind) {  // an old rebind: the click on the trigger's axis at half travel
        const auto src = aurora::pad::port_controller(0);
        const auto target = aurora::pad::ProfileTarget::controller(src);
        aurora::binding::Binding b;
        b.input.control = aurora::binding::PhysicalInput::GamepadAxis{SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                                                       aurora::binding::PhysicalInput::GamepadAxis::Direction::Positive};
        const bool ok = aurora::pad::set_binding(target, aurora::pad::controls().r, {b});
        std::erase(s_setUp, src);  // set up again at the next poll
        logf("input", "trigger test: R click bound at half travel (%s), controller %llu", ok ? "ok" : "failed",
             (unsigned long long)src);
    }
    // (a virtual joystick's trigger axis spans -32768 (released) to 32767)
    SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, Sint16(std::lround(-32768.0 + depth[step] * 65535.0)));
}

// R2_STICK_TEST=<seconds> (automated runs, with R2_BG_PADS=1; R2_GYRO_LOG=1 logs the craft's
// turn rate meanwhile): a virtual gamepad takes port 1 and holds its left stick right at several
// deflections, 3 s each; what port 1 got and the turn rate expected are logged for each.
void stickTest(const PADStatus& p1) {  // JoystickAccess held
    static const double start = getenv("R2_STICK_TEST") ? atof(getenv("R2_STICK_TEST")) : -1.0;
    if (start < 0) return;
    static const auto t0 = std::chrono::steady_clock::now();
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() - start;
    static SDL_Joystick* joy = nullptr;
    static int step = -1;
    static const float kDefl[] = {0.f, 0.2f, 0.35f, 0.5f, 0.65f, 0.8f, 0.9f, 1.f, 0.f};
    constexpr int kN = int(std::size(kDefl));
    if (step >= kN) return;
    if (!joy) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Twin Snakes Decomp stick test pad";
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
        logf("input", "stick test: virtual gamepad %s", joy ? "attached" : SDL_GetError());
        if (!joy) step = 99;
        return;
    }
    if (t < 0) return;
    const int now = int(t / 3.0);
    if (now <= step) return;
    if (step >= 0) {
        s8 rx = 0, ry = 0;
        float rate = 0.f;
        mainStickToGame(kDefl[step], 0.f, rx, ry, &rate);
        logf("input", "stick test (%s): stick %3.0f%% -> port 1 x %d, turn rate expected %3.0f%%",
             settings::stickCurveName(settings::get().stickCurve), kDefl[step] * 100.f, p1.stickX, rate * 100.f);
    }
    step = now;
    if (step < kN) SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, Sint16(std::lround(kDefl[step] * 32767.f)));
}

}  // namespace

// --- the control stick as the game takes it (issues #9, #20: "small movements barely do anything,
// then a sudden jump") ---
// The game's PADClamp (the SDK's, ClampRegion r13-0x51C0) takes 15 units off each axis and limits
// the stick to an octagon of 72 (40 each on the diagonal), and in flight the craft turns and
// pitches at half the stick's fraction up to 80% of it, then three times as steep to its maximum
// (measured for gyro.cpp: X-wing, Death Star Attack, both axes). Aurora reports a controller's
// travel as -127..127: on top of the settings' deadzone the clamp's 15 left the first quarter of
// the travel dead, 87 was full at 73% of it, and the game's steep last fifth - 40% to 100% of the
// turn rate - was a tenth of the stick's travel. Now the travel past the deadzone is the game's
// range (15 put back in front, full at full), and the rate follows the stick by settings
// stick_curve: Smooth (deflection^1.5), Linear, or the game's own curve (GameCube).
// The response model is The Twin Snakes' (measured in first-person view, gyro.cpp): the view turns
// in proportion to the clamped stick up to 80% of it, then at its most (200 deg/s). (Rogue
// Leader's, above, was what Smooth and Linear used here before: partial pushes reached the game
// larger than meant - 50% of the stick as 83%.) A full stick stays full for both, so Snake
// still runs.
constexpr int kStickDead = 15, kStickMax = 72, kStickXY = 40;
constexpr int kSubMax = 59, kSubXY = 31;  // the C-stick's (the SDK's ClampRegion, read from the game's copy)
float gameStickResponse(float g) {  // the view's turn rate (fraction of its most) for a stick fraction
    const float a = std::min(std::fabs(g), 1.f);
    return std::copysign(std::min(a / 0.8f, 1.f), g);
}
float gameStickInverse(float r) {
    const float a = std::min(std::fabs(r), 1.f);
    return std::copysign(a >= 0.999f ? 1.f : a * 0.8f, r);  // (full stays full)
}
void gameStickClamp(int& x, int& y, int max = kStickMax, int xy = kStickXY) {  // the SDK's ClampStick
    const int sx = x < 0 ? -1 : 1, sy = y < 0 ? -1 : 1;
    x = std::abs(x) <= kStickDead ? 0 : std::abs(x) - kStickDead;
    y = std::abs(y) <= kStickDead ? 0 : std::abs(y) - kStickDead;
    if (x == 0 && y == 0) return;
    const int d = y <= x ? xy * x + (max - xy) * y : xy * y + (max - xy) * x;
    if (xy * max < d) {
        x = xy * max * x / d;
        y = xy * max * y / d;
    }
    x *= sx;
    y *= sy;
}

// a fraction of a stick's range (-1..1) as a raw value: the clamp's 15 in front, full at full
s8 stickRaw(float v, int max) {
    const int u = int(std::lround(std::fabs(v) * float(max)));
    return u ? s8(v < 0 ? -(kStickDead + u) : kStickDead + u) : 0;
}

void cStickToGame(float x, float y, s8& rawX, s8& rawY, float* gameX, float* gameY) {
    shapeStick(x, y, false);  // its deadzone and sensitivity
    rawX = stickRaw(x, kSubMax);
    rawY = stickRaw(y, kSubMax);
    if (gameX || gameY) {
        int cx = rawX, cy = rawY;
        gameStickClamp(cx, cy, kSubMax, kSubXY);
        if (gameX) *gameX = float(cx) / float(kSubMax);
        if (gameY) *gameY = float(cy) / float(kSubMax);
    }
}

void mainStickToGame(float x, float y, s8& rawX, s8& rawY, float* rateX, float* rateY) {
    shapeStick(x, y, true);  // deadzone and sensitivity
    const float m = std::min(1.f, std::sqrt(x * x + y * y));
    float g[2] = {0.f, 0.f};
    if (m > 0.f) {
        const auto curve = settings::get().stickCurve;
        const float target = curve == settings::StickCurve::Smooth ? std::pow(m, 1.5f) : m;
        const float n = std::sqrt(x * x + y * y);
        const float t[2] = {x / n * target, y / n * target};
        for (int i = 0; i < 2; i++) g[i] = curve == settings::StickCurve::GameCube ? t[i] : gameStickInverse(t[i]);
    }
    rawX = stickRaw(g[0], kStickMax);
    rawY = stickRaw(g[1], kStickMax);
    if (rateX || rateY) {
        int cx = rawX, cy = rawY;
        gameStickClamp(cx, cy);
        if (rateX) *rateX = gameStickResponse(float(cx) / float(kStickMax));
        if (rateY) *rateY = gameStickResponse(float(cy) / float(kStickMax));
    }
}

// A round deadzone (settings stick_deadzone) the output rescales from, so it starts at 0 at the
// deadzone's edge and keeps its direction, then the control stick's sensitivity; x, y in -1..1
// (a keyboard's diagonal reaches past 1: it stays full on both axes).
void shapeStick(float& x, float& y, bool mainStick) {
    const auto& s = settings::get();
    const float dz = float(std::clamp(mainStick ? s.stickDeadzone : s.cStickDeadzone, 0, 50)) / 100.f;
    const float sens = float(std::clamp(mainStick ? s.stickSensitivity : s.cStickSensitivity, 25, 200)) / 100.f;
    const float m = std::sqrt(x * x + y * y);
    if (m <= dz || m <= 0.f) {
        x = y = 0.f;
        return;
    }
    const float k = (m - dz) / (1.f - dz) / m * sens;
    x = std::clamp(x * k, -1.f, 1.f);
    y = std::clamp(y * k, -1.f, 1.f);
}

bool isPlayStation(int sdlGamepadType) {
    return sdlGamepadType == SDL_GAMEPAD_TYPE_PS3 || sdlGamepadType == SDL_GAMEPAD_TYPE_PS4 ||
           sdlGamepadType == SDL_GAMEPAD_TYPE_PS5;
}
bool port1PlayStation() { return s_port1PlayStation; }

JoystickAccess::JoystickAccess() : m_held(s_joyMutex.try_lock()) {}
JoystickAccess::~JoystickAccess() {
    if (m_held) s_joyMutex.unlock();
}

bool s_pads = false;  // Aurora PAD available (not with R2_NO_GFX)
namespace {
void parseKeyScript();  // (the keyboard and mouse, below)
}

void init(bool pads) {
    s_pads = pads;
    for (auto& e : s_lastPads) e.err = PAD_ERR_NO_CONTROLLER;
    if (pads) {
        defaultKeyboard();
        useAuroraKeyboard(settings::get().keyboardLayout);
        PADInit();
        // a port 1 pin is followActiveController's, from the last session: start automatic
        if (aurora::pad::port_preference(0).state == aurora::pad::PortAssignment::Controller)
            aurora::pad::set_port_auto(0);
        // The mouse pointer hides after 2 s without mouse input (Aurora's AutoHide; any movement,
        // click or wheel shows it again), windowed or fullscreen. A passive input layer under the
        // game's states that preference; ImGui's layer above keeps the pointer while the menu
        // has the mouse.
        (void)aurora::input::register_layer({
            .label = "mgs_snakes.pointer",
            .priority = aurora::input::kGameLayerPriority - 1,
            .onEvent = [](const aurora::input::InputEvent&, void*) { return aurora::input::EventResult::Pass; },
            // in play with the keyboard and mouse (the Master Collection layouts) the pointer has no use
            // and stays hidden (issue #5: it showed whenever the mouse moved); menus keep it
            .pointerMode =
                [](void*) {
                    const bool hide = kbmPromptsInUse() && gameInPlay() && !gfx::menuOpen();
                    static int was = -1;
                    if (int(hide) != was) {
                        was = int(hide);
                        static int lines = 0;
                        if (lines++ < 40)
                            logf("input", "mouse pointer: %s", hide ? "hidden (in play with the keyboard and mouse)"
                                                                    : "shown when the mouse moves");
                    }
                    return hide ? aurora::input::PointerMode::Hidden : aurora::input::PointerMode::AutoHide;
                },
        });
        gyro::init();
        std::thread(joystickThread).detach();
        scanTest();
    }
    if (const char* s = getenv("R2_INPUT")) parseScript(s);
    parseKeyScript();
    s_ready = true;
}

// The player's controller is Aurora's port 1 whichever port the game sees it on (settings
// controller_port): the game's rumble for that port goes to it, and none goes to an empty port 1.
// (Psycho Mantis moves the controller with his power before the player changes ports, and the
// game may rumble it after.)
static int playerPort() { return std::clamp(settings::get().controllerPort, 1, 4) - 1; }

void rumble(int chan, u32 cmd) {
    if (!s_pads || chan < 0 || chan > 3) return;
    if (const int port = playerPort(); port > 0) {
        if (chan == 0) return;
        if (chan == port) chan = 0;
    }
    s_rumbleWant[chan] = cmd;
#ifdef __ANDROID__
    rumbleChanged();
#else
    if (JoystickAccess joy; joy) applyRumble();  // else at the next poll
#endif
}

int vibrationDevice() {
    if (!s_pads) return -1;
    static int last = -1;  // (the controllers are being scanned: as before)
    if (JoystickAccess joy; joy) last = !PADCanForceDeviceRumble(0) ? -1 : PADGetForceDeviceRumble(0) ? 1 : 0;
    return last;
}
void setVibrationDevice(int which) {
    if (!s_pads) return;
    if (JoystickAccess joy; joy) {
        PADControlMotor(0, PAD_MOTOR_STOP);  // (what shakes now, before the other takes over)
        s_rumbleSent[0] = ~0u;
        if (PADSetForceDeviceRumble(0, which == 1)) logf("input", "vibration on %s", which == 1 ? "this device" : "the controller");
    }
}

// The Vibration row changed: a quarter second of rumble at the new strength (none at 0%). The menu
// calls menuFrame every frame to end it (the game, paused in the menu, polls no controllers then).
void previewRumble() {
    if (!s_pads) return;  // (no controllers yet)
    s_rumblePreviewEndTb = tbNow() + kTbClock / 4;
#ifdef __ANDROID__
    rumbleChanged();
#else
    if (JoystickAccess joy; joy) applyRumble();
#endif
}

void menuFrame() {
    setGrab(false);  // (the menu has the mouse: kbmApply keeps it in the window again in play)
    if (!s_rumblePreviewEndTb) return;
#ifdef __ANDROID__
    rumbleChanged();
#else
    if (JoystickAccess joy; joy) applyRumble();
#endif
}

namespace {
PADStatus s_port1Game{};  // port 1 as the last poll shaped it (the trigger meter)
u64 s_port1Tb = 0;

void curvePort(PADStatus& e, int i) {
    if (!s_curveTriggers[i]) return;
    curveTrigger(e.triggerLeft, e.button & PAD_TRIGGER_L);
    curveTrigger(e.triggerRight, e.button & PAD_TRIGGER_R);
}
}  // namespace

int port1Triggers(TriggerView& v) {
    if (!s_ready || !s_pads) return 0;
    JoystickAccess joy;
    if (!joy) return -1;
    const auto src = aurora::pad::port_controller(0);
    SDL_Gamepad* g = src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
    if (!g) return 0;
    PADStatus p = s_port1Game;
    if (!s_port1Tb || tbNow() - s_port1Tb > kTbClock / 10) {  // no game reading the pads (the launcher)
        setUpControllers();
        PADStatus st[PAD_CHANMAX] = {};
        PADRead(st);
        curvePort(st[0], 0);
        p = st[0];
    }
    const aurora::pad::Profile* prof = aurora::pad::profile(aurora::pad::ProfileTarget::controller(src));
    for (int i = 0; i < 2; i++) {
        v.travel[i] = float(SDL_GetGamepadAxis(g, i ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) / 32767.f;
        v.analog[i] = i ? p.triggerRight : p.triggerLeft;
        v.click[i] = p.button & (i ? PAD_TRIGGER_R : PAD_TRIGGER_L);
        v.clickAt[i] = !prof || !prof->settings.emulateTriggers ? 0.f
                       : i ? prof->settings.rightTriggerThreshold : prof->settings.leftTriggerThreshold;
    }
    return 1;
}

// --- the MGS2 button layout (settings button_layout=mgs2, the default) -----------------------------
// Metal Gear Solid 2 in the Master Collection (Konami's manual): A crawl / confirm, B punch / cancel,
// X weapon, Y action, RB first person view, LT item menu, RT weapon menu, the right stick the corner
// camera, Menu pause, View codec. The Twin Snakes has the same moves on the GameCube's X (crouch),
// B (punch), A (weapon), Y (action), Z (first person view), L / R (items / weapons) and the C-stick;
// it pauses with Start + B and opens the codec with Start + A, and its menus confirm with A. So in
// play the face buttons go by function (A -> X, X -> A), Menu sends Start + B and View the codec
// (menu.cpp: a tap of Back; Back + Start opens this menu); in menus - the title's, the codec (an
// all-2D frame) - A confirms and B cancels. The buttons are read by position (south, east, west,
// north), the same on Xbox, PlayStation and Nintendo controllers; the D-pad, sticks and triggers
// stay as bound: LT / RT open the item / weapon windows (the triggers' pull and click), RB is Z;
// LB / RB never open those windows. button_layout=gamecube: the GameCube buttons as bound (the
// Controls page).
namespace {
// port 1's controller's buttons: a bit each, by SDL's button number (SDL_GAMEPAD_BUTTON_COUNT < 30)
enum : u32 {
    kPhysSouth = 1u << SDL_GAMEPAD_BUTTON_SOUTH, kPhysEast = 1u << SDL_GAMEPAD_BUTTON_EAST,
    kPhysWest = 1u << SDL_GAMEPAD_BUTTON_WEST, kPhysNorth = 1u << SDL_GAMEPAD_BUTTON_NORTH,
    kPhysBack = 1u << SDL_GAMEPAD_BUTTON_BACK, kPhysStart = 1u << SDL_GAMEPAD_BUTTON_START,
    kPhysRb = 1u << SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kPhysLb = 1u << SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
    kPhysL3 = 1u << SDL_GAMEPAD_BUTTON_LEFT_STICK, kPhysR3 = 1u << SDL_GAMEPAD_BUTTON_RIGHT_STICK,
    // (not buttons) the triggers pulled well in: first-person mode's shooter controls read them as buttons
    kPhysLt = 1u << 28, kPhysRt = 1u << 29
};
static_assert(SDL_GAMEPAD_BUTTON_COUNT < 28);
u32 s_phys = 0;  // port 1's controller's buttons as last read (JoystickAccess held)
bool s_physValid = false;
// a combination sent for a moment: `first` from the start, `second` added after 3 retraces (the
// game sees Start held, then A or B pressed)
struct Pulse {
    int frame = -1;
    u16 first = 0, second = 0;
};
Pulse s_pulse;

// R2_LAYOUT_TEST=<seconds> (automated runs): from then on port 1's buttons are scripted, no
// controller read - south, west, east, north, RB, Start held 0.5 s each with 0.5 s between, then
// a tap of View (the codec) - and the game's buttons are logged while each is held.
double s_layoutTestAt = -2.0;
int s_layoutTestLog = -1;  // the step whose buttons the next poll logs
const char* const kLayoutTestNames[] = {"A (south)", "X (west)", "B (east)", "Y (north)", "RB", "Menu (Start)"};
constexpr u32 kLayoutTestBits[] = {kPhysSouth, kPhysWest, kPhysEast, kPhysNorth, kPhysRb, kPhysStart};
bool layoutTest() {
    if (s_layoutTestAt < -1.0) s_layoutTestAt = getenv("R2_LAYOUT_TEST") ? atof(getenv("R2_LAYOUT_TEST")) : -1.0;
    if (s_layoutTestAt < 0) return false;
    static const u64 t0 = tbNow();
    const double t = double(tbNow() - t0) / double(kTbClock) - s_layoutTestAt;
    if (t < 0) return false;
    s_physValid = true;
    const int step = int(t / 0.5);
    s_phys = (step % 2 == 0 && step / 2 < 6) ? kLayoutTestBits[step / 2] : 0;
    static int logged = -1;
    const double into = t - step * 0.5;
    if (step % 2 == 0 && step / 2 < 6 && into > 0.25 && logged != step) {
        logged = step;
        s_layoutTestLog = step / 2;
    }
    static bool codec = false;
    if (step == 12 && !codec) {
        codec = true;
        codecPress();
    }
    return true;
}

// R2_PAD_SCRIPT="<seconds>:<button>[*<seconds held>],..." (automated runs): port 1's controller
// buttons by position from the first entry's time on (counted from the first poll), no controller
// read - south, east, west, north, start (Menu), rb, lb, l3, r3, view (a tap: the codec, as gfx/menu.cpp sends
// it), pad (no button: a controller connected from then); held 0.2 s unless given.
struct PhysPress {
    double at, len;
    u32 bits;  // 0: View
};
std::vector<PhysPress> s_padScript;
bool padScript() {
    static int state = -1;  // -1 not read, 0 none, 1 on
    if (state < 0) {
        state = 0;
        const char* s = getenv("R2_PAD_SCRIPT");
        static const struct {
            const char* name;
            u32 bits;
        } names[] = {{"south", kPhysSouth}, {"east", kPhysEast}, {"west", kPhysWest}, {"north", kPhysNorth},
                     {"start", kPhysStart}, {"rb", kPhysRb},     {"lb", kPhysLb},       {"view", 0},
                     {"pad", 1u << 30},     {"l3", kPhysL3},       {"r3", kPhysR3},       {"lt", kPhysLt},
                     {"rt", kPhysRt}};  // (pad: no button's bit; lt / rt: the triggers pulled in)
        while (s && *s) {
            char* end;
            const double at = strtod(s, &end);
            if (*end != ':') break;
            s = end + 1;
            std::string name;
            while (*s && *s != '*' && *s != ',') name += *s++;
            double len = 0.2;
            if (*s == '*') len = strtod(s + 1, const_cast<char**>(&s));
            for (auto& n : names)
                if (name == n.name) s_padScript.push_back({at, len, n.bits});
            while (*s == ',') s++;
        }
        if (!s_padScript.empty()) {
            state = 1;
            logf("input", "%zu scripted controller presses (R2_PAD_SCRIPT)", s_padScript.size());
        }
    }
    if (state == 0) return false;
    static const u64 t0 = tbNow();
    const double t = double(tbNow() - t0) / double(kTbClock);
    static const double from = std::min_element(s_padScript.begin(), s_padScript.end(), [](const PhysPress& a, const PhysPress& b) {
                                   return a.at < b.at;
                               })->at;
    if (t < from) return false;  // (no controller yet: a scripted R2_INPUT route plays as bound)
    s_physValid = true;
    s_phys = 0;
    for (auto& p : s_padScript) {
        if (t < p.at) continue;
        if (p.bits == 0) {
            if (p.len >= 0) {
                p.len = -1;  // (once)
                logf("input", "script: View");
                codecPress();
            }
        } else if (t < p.at + p.len) {
            s_phys |= p.bits;
        }
    }
    return true;
}

void readPhysical() {
    if (layoutTest()) return;
    if (padScript()) return;
    s_physValid = false;
    const auto src = aurora::pad::port_controller(0);
    SDL_Gamepad* g = src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
    if (!g) return;
    s_physValid = true;
    s_phys = 0;
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
        if (SDL_GetGamepadButton(g, SDL_GamepadButton(b))) s_phys |= 1u << b;
    // the triggers as buttons: in past a third of their travel, out again under a fifth
    static bool pulled[2] = {};
    const SDL_GamepadAxis axes[2] = {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    for (int i = 0; i < 2; i++) {
        const int v = SDL_GetGamepadAxis(g, axes[i]);
        pulled[i] = v > (pulled[i] ? 6500 : 11000);
        if (pulled[i]) s_phys |= i ? kPhysRt : kPhysLt;
    }
}

// --- the MGS2 layout's actions on the controller (settings pad_<name>; issue #46) ----------------
// Each action is played by the player's own buttons, the Master Collection's by default: weapon X,
// punch B, crawl A, action Y, first person RB, move with the weapon up LB, pause Menu, codec View.
// A button bound to one action leaves the others (padBind). In menus the face buttons confirm and
// cancel by position whatever is bound; the triggers stay the items and weapons.
constexpr const char* kPadDefaults[settings::kPadActionCount] = {"x", "b", "a", "y", "rightshoulder", "leftshoulder",
                                                                 "start", "back"};
u32 padMaskOf(const std::string& names) {
    u32 m = 0;
    for (size_t at = 0; at <= names.size();) {
        const size_t comma = names.find(',', at);
        std::string n = names.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        while (!n.empty() && n.front() == ' ') n.erase(n.begin());
        while (!n.empty() && n.back() == ' ') n.pop_back();
        if (!n.empty() && n != "none") {
            const SDL_GamepadButton b = SDL_GetGamepadButtonFromString(n.c_str());
            if (b != SDL_GAMEPAD_BUTTON_INVALID) m |= 1u << b;
        }
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    return m;
}
// each action's buttons as a mask (parsed again when the settings change)
u32 padMask(int action) {
    static std::array<std::string, settings::kPadActionCount> seen{};
    static std::array<u32, settings::kPadActionCount> masks{};
    static bool init = false;
    const auto& binds = settings::get().padBinds;
    if (!init || binds != seen) {
        init = true;
        seen = binds;
        for (int i = 0; i < settings::kPadActionCount; i++)
            masks[size_t(i)] = padMaskOf(binds[size_t(i)].empty() ? std::string(kPadDefaults[i]) : binds[size_t(i)]);
    }
    return action >= 0 && action < settings::kPadActionCount ? masks[size_t(action)] : 0;
}

// The GameCube buttons Aurora's bindings make of these controller buttons (port 1): a button bound to
// an action plays only that action - not also the D-pad direction or trigger Aurora binds it to.
u16 auroraBitsOf(u32 phys) {
    static const void* seenSet = nullptr;
    static u16 bits[32] = {};
    const auto set = aurora::pad::binding_set(0);
    if (set.get() != seenSet) {
        seenSet = set.get();
        std::fill(std::begin(bits), std::end(bits), u16(0));
        if (set) {
            using aurora::binding::PhysicalInput;
            const auto& c = aurora::pad::controls();
            const std::pair<aurora::binding::ControlId, u16> map[] = {
                {c.a, PAD_BUTTON_A},  {c.b, PAD_BUTTON_B},     {c.x, PAD_BUTTON_X},       {c.y, PAD_BUTTON_Y},
                {c.z, PAD_TRIGGER_Z}, {c.start, PAD_BUTTON_START}, {c.l, PAD_TRIGGER_L},  {c.r, PAD_TRIGGER_R},
                {c.up, PAD_BUTTON_UP}, {c.down, PAD_BUTTON_DOWN}, {c.left, PAD_BUTTON_LEFT}, {c.right, PAD_BUTTON_RIGHT}};
            for (const auto& bd : set->bindings)
                if (const auto* g = bd.input.control.get_if<PhysicalInput::GamepadButton>(); g && int(g->button) < 32)
                    for (const auto& [ctl, bit] : map)
                        if (bd.target == ctl) bits[int(g->button)] |= bit;
        }
    }
    u16 out = 0;
    for (int i = 0; i < 32; i++)
        if (phys & (1u << i)) out |= bits[i];
    return out;
}

void startPulse(u16 first, u16 second, const char* what) {
    s_pulse = {0, first, second};
    logf("input", "%s (the game's %s)", what, second == PAD_BUTTON_A ? "Start + A" : "Start + B");
}

bool shooterControls();
constexpr u32 kShooterPhys = kPhysLb | kPhysRb | kPhysR3 | kPhysLt | kPhysRt;  // (the buttons shooterPad gives their actions)

bool s_viewKey = false;   // the first-person view button is down this poll (whichever controls)
bool s_viewHeld = false;  // ... and the view is on by it (held, or switched on: setting first_person_toggle)

// port 1's buttons in the MGS2 layout (st: after the hotkeys' mute; muted: leave it)
void mgs2Layout(PADStatus& p, bool muted) {
    if ((s_layoutTestAt >= 0 || !s_padScript.empty()) && s_physValid && p.err != PAD_ERR_NONE) {  // (a test's scripted pad)
        p = PADStatus{};
        p.err = PAD_ERR_NONE;
    }
    if (settings::get().buttonLayout != 0 || !s_physValid || p.err != PAD_ERR_NONE || muted) return;
    const bool play = gameInPlay() && gfx::frameHadWorld();
    // the codec (an all-2D screen in play) closes with Start + A: Menu does that there, so the
    // pause screen and the codec both close with Menu (their "PRESS START BUTTON TO EXIT",
    // gfx/prompt_text.cpp); a tap of View still does too
    const bool codec = !play && codecOpen();
    u32 used = 0;  // every button bound to an action
    for (int i = 0; i < settings::kPadActionCount; i++) used |= padMask(i);
    // first-person mode's shooter controls take the shoulder buttons, the triggers and R3 (shooterPad)
    const u32 phys = play && shooterControls() ? s_phys & ~kShooterPhys : s_phys;
    u16 b = p.button & ~u16(PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_X | PAD_BUTTON_Y | PAD_BUTTON_START | PAD_TRIGGER_Z);
    b &= ~auroraBitsOf(used & phys);  // (a bound button plays its action only)
    const auto held = [&](int action) { return (phys & padMask(action)) != 0; };
    if (play) {
        if (held(settings::PadWeapon)) b |= PAD_BUTTON_A;
        if (held(settings::PadPunch)) b |= PAD_BUTTON_B;
        if (held(settings::PadCrawl)) b |= PAD_BUTTON_X;
        if (held(settings::PadAction)) b |= PAD_BUTTON_Y;
    } else {  // menus, the title, the codec: confirm / cancel by position, whatever is bound
        if (s_phys & kPhysSouth) b |= PAD_BUTTON_A;
        if (s_phys & kPhysEast) b |= PAD_BUTTON_B;
        if (s_phys & kPhysWest) b |= PAD_BUTTON_X;
        if (s_phys & kPhysNorth) b |= PAD_BUTTON_Y;
    }
    if (held(settings::PadFirst)) {  // (first person view)
        b |= PAD_TRIGGER_Z;
        s_viewKey = true;
    }
    // Move with the weapon up (LB; issues #31, #34): as L1 does in the Master Collection. The game's own
    // move is the weapon button with B held (measured in the hangar: the weapon held and the stick only
    // turns Snake; with B too he moves, the weapon still up, and fires when it is let go) - on a
    // GameCube pad two neighboring buttons, on Xbox and PlayStation pads both under the thumb. Alone it
    // does nothing (B alone punches).
    if (play && held(settings::PadAimMove) && (b & PAD_BUTTON_A)) b |= PAD_BUTTON_B;
    // the codec on a button other than View (View's tap is gfx/menu.cpp's: Back is also its menu key)
    static bool codecWas = false;
    const bool codecBtn = (s_phys & padMask(settings::PadCodec) & ~kPhysBack) != 0;
    if (codecBtn && !codecWas && (play || codec)) codecPress();
    codecWas = codecBtn;
    static bool startWas = false;
    const bool start = held(settings::PadPause);
    if (play) {
        if (start && !startWas) startPulse(PAD_BUTTON_START, PAD_BUTTON_B, "Menu: pause");
    } else if (codec) {
        if (start && !startWas) startPulse(PAD_BUTTON_START, PAD_BUTTON_A, "Menu: close the codec");
    } else if (start) {
        b |= PAD_BUTTON_START;
    }
    startWas = start;
    p.button = b;
}

void applyPulse(PADStatus& p) {
    if (s_pulse.frame < 0) return;
    if (p.err == PAD_ERR_NONE) {
        p.button |= s_pulse.first;
        if (s_pulse.frame >= 3 && s_pulse.frame < 10) p.button |= s_pulse.second;
    }
    if (++s_pulse.frame >= 12) s_pulse.frame = -1;
}

// Lower weapon (issue #4; the Master Collection's L3 and its keyboard's ready / unready key): the
// game's own way - its manual: "To put the weapon down after drawing it, press the Y Button while
// pressing the A Button" - Y pressed with the weapon held, then the weapon let go while Y is still
// down (letting go of A first fires). A click while the weapon is up (A held, in play): 4 frames
// A + Y, 6 frames Y alone, then A stays off until the weapon button is let go (still held then).
bool s_kbmLower = false;  // the keyboard's lower key went down (kbmApply)
int s_lowerFrame = -1;
void lowerWeapon(PADStatus& p, bool muted) {
    static u32 physWas = 0;
    const int which = settings::get().lowerWeapon;  // 0 off, 1 L3, 2 R3, 3 either
    u32 clicks = (which & 1 ? kPhysL3 : 0) | (which & 2 ? kPhysR3 : 0);
    if (shooterControls()) clicks &= ~kPhysR3;  // (R3 is the game's first-person view there)
    const u32 phys = s_physValid ? s_phys : 0;
    const bool click = ((phys & ~physWas) & clicks) || s_kbmLower;
    physWas = phys;
    s_kbmLower = false;
    const bool weaponHeld = p.button & PAD_BUTTON_A;
    if (s_lowerFrame < 0) {
        if (!click || !weaponHeld || muted || !gameInPlay() || p.err != PAD_ERR_NONE) return;
        s_lowerFrame = 0;
        logf("input", "lower weapon (the game's Y with the weapon held, then the weapon let go)");
    }
    const int f = s_lowerFrame++;
    if (f < 4) {
        p.button |= PAD_BUTTON_Y;  // (A still held)
    } else if (f < 10) {
        p.button = u16((p.button & ~PAD_BUTTON_A) | PAD_BUTTON_Y);
    } else {
        p.button &= u16(~PAD_BUTTON_A);
        if (!weaponHeld) s_lowerFrame = -1;  // the player let go of the weapon button
    }
}

// --- first-person mode's shooter controls (setting fps_controls; the user's design, 2026-12-21) ----------
// On a controller, as first-person shooters lay one out: L2 aims (down the sights: the game's own first-person view,
// turned by the right stick - the only view where the game aims up and down) and R2 fires, L1 the items and
// R1 the weapons (a tap the quick change, held the window: the triggers' own way, Quick change on taps), R3 the
// game's own first-person view (it aims up and down). The face buttons, Start and View stay. The game has one
// weapon button, so the triggers play it as the weapon needs (measured in the hangar, the magazine's rounds
// peeked): the SOCOM, the M9, the PSG1 and grenades fire as the button is let go (held: raised, aimed) - L2
// holds it, R2 lets go of it 4 frames (a shot) and it is held again, L2 let go without a shot puts the weapon
// down (the lower step) instead of firing; R2 alone taps it (fired from the hip). The game was written for a pad that
// feels how hard its buttons are pressed (hle_PadsUpdate puts that in for them): the FAMAS is raised by a light press and
// fires while it is pressed hard - L2 a light one, R2 a hard one; and a Nikita is not fired when the button is let go
// from a light press - what L2 let go does. The PSG1 and the Stinger look through their scope all the time and fire as the
// button goes down, and mines, C4 and the book are laid then: R2 alone. No weapon: the button grips, throws and chokes: R2.
enum class WeaponFire { None, OnRelease, ByPressure, OnPress };
constexpr int kNikita = 6;
WeaponFire equippedFire(int* slotOut = nullptr) {
    constexpr int kFamas = 18;
    constexpr u32 kShootsOnPress = 0x10, kLaid = 0x1000000;  // (of the game's weapon table)
    int slot = 0;
    u32 flags = 0;
    bool ownView = false;
    if (!fps::heldWeapon(slot, flags, ownView)) {
        // the status record: s16, the weapon slot in hand (1 M9, 3 SOCOM, 18 FAMAS; 0 none - an R1 tap put it away); the
        // item's at +0x12A (8 the stealth camouflage, 0 none)
        const u32 f = statusField(0x128);
        slot = f ? int(s16(rd16(f))) : 1;
    }
    if (slotOut) *slotOut = slot;
    if (slot <= 0) return WeaponFire::None;
    if (ownView || (flags & kLaid)) return WeaponFire::OnPress;
    return slot == kFamas || (flags & kShootsOnPress) ? WeaponFire::ByPressure : WeaponFire::OnRelease;
}
int s_pressure = -1;  // how hard the weapon button is pressed for the game this poll (-1: as the pad says)
struct Shooter {
    static constexpr int kRaises = 40, kPutsDown = 10;  // (the game's: 24 raises, 60 fires the FAMAS; under 24 nothing goes off)
    bool aimWas = false, fireWas = false;
    int letGo = 0;  // frames the weapon button is still let go (a shot with the weapon raised)
    int tap = 0;    // frames the weapon button is still held for a pull of R2 (from the hip, or the FAMAS)
    int light = 0;  // the Nikita put down: frames the button is still pressed lightly
    // the game's weapon button for these triggers; *lower: the weapon goes down now (lowerWeapon)
    u16 apply(bool aim, bool fire, bool* lower) {
        int slot = 0;
        const WeaponFire kind = equippedFire(&slot);
        if (fps::missileFlies()) {  // (steered with the stick; the button would only be refused)
            *this = {};
            return 0;
        }
        const bool pulled = fire && !fireWas;
        u16 b = 0;
        static int lines = 0;
        if (kind == WeaponFire::ByPressure) {
            if (pulled) tap = aim ? 3 : 24;  // (from the hip the raise comes first)
            if (fire || tap > 0) {
                b |= PAD_BUTTON_A;
            } else if (aim) {
                b |= PAD_BUTTON_A;
                s_pressure = kRaises;
            }
            letGo = 0;
        } else if (kind == WeaponFire::OnRelease && aim) {
            if (pulled && letGo == 0) {
                letGo = 4;
                if (lines++ < 40) logf("input", "shooter controls: fire (the weapon button let go 4 frames)");
            }
            if (letGo > 0) letGo--;
            else b |= PAD_BUTTON_A;
            tap = 0;
        } else if (kind == WeaponFire::OnRelease) {
            if (aimWas && letGo == 0) {
                if (slot == kNikita) {
                    light = 6;
                } else {
                    b |= PAD_BUTTON_A;  // (held this one frame more: lowerWeapon takes the press from here)
                    *lower = true;
                }
            }
            letGo = 0;
            if (pulled) {
                tap = 4;
                if (lines++ < 40) logf("input", "shooter controls: fire from the hip (a tap of the weapon button)");
            }
            if (tap > 0) b |= PAD_BUTTON_A;
        } else {  // (OnPress, None: R2 is the button)
            if (fire) b |= PAD_BUTTON_A;
            letGo = tap = 0;
        }
        if (light > 0) {
            light--;
            b |= PAD_BUTTON_A;
            s_pressure = kPutsDown;
        }
        if (tap > 0 && !(kind == WeaponFire::OnRelease && aim)) tap--;
        aimWas = aim && kind == WeaponFire::OnRelease;
        fireWas = fire;
        return b;
    }
};
// L2 / the right button with this weapon: aimed in the game's first-person view (Z), or only held up (the Nikita: its act has
// that view itself)
bool aimsWithZ() {
    int slot = 0;
    const WeaponFire kind = equippedFire(&slot);
    return (kind == WeaponFire::OnRelease && slot != kNikita) || kind == WeaponFire::ByPressure;
}
bool raisedByAim() {
    const WeaponFire kind = equippedFire();
    return kind == WeaponFire::OnRelease || kind == WeaponFire::ByPressure;
}
Shooter s_padShooter, s_mouseShooter;
bool s_shooterAiming = false;  // L2 held with a weapon in hand: the game's own first-person view, aimed by the right stick
bool s_shooterAimHeld = false; // ... L2 held with a weapon, standing or moving (moving: the game's walking aim instead)

// --- the right stick's look in first-person mode (and its aiming view) --------------------------------------
// As modern console shooters turn (the user asked for it: "how the movement accelerates and stops"), our own
// model, not any game's code: a curve that keeps small pushes fine (0.15 r + 0.85 r^2.4 past a small dead zone, the
// edge reached a little before the stick's rim), a turn boost across when the stick stays at its edge (after
// 0.12 s it builds over 0.35 s from 170 to 360 degrees a second; up and down stay at 110), and the turn's speed
// eased toward the stick's: 70 ms to speed up, 35 ms to slow down and stop - quick, never a jolt.
struct LookModel {
    float vYaw = 0.f, vPitch = 0.f;  // radians a second: the turn now (yaw left +, pitch up +)
    float edge = 0.f;                // seconds the stick has stayed at its edge
    // x, y: the stick, -1..1 (right +, up +); scale: the speed's share (the aiming view's is lower); out: this
    // frame's turn in radians
    void step(float x, float y, float dt, float scale, float& yaw, float& pitch) {
        constexpr float kDead = 0.06f, kRim = 0.92f, deg = 3.14159265f / 180.f;
        constexpr float kYaw = 170.f * deg, kYawBoost = 190.f * deg, kPitch = 110.f * deg;
        const float m = std::sqrt(x * x + y * y);
        float tYaw = 0.f, tPitch = 0.f;
        if (m > kDead) {
            const float r = std::min(1.f, (m - kDead) / (kRim - kDead));
            const float c = 0.15f * r + 0.85f * std::pow(r, 2.4f);
            const float ux = x / m, uy = y / m;
            edge = r >= 1.f ? edge + dt : 0.f;
            const float boost = std::clamp((edge - 0.12f) / 0.35f, 0.f, 1.f);
            tYaw = -ux * (c * kYaw + boost * std::fabs(ux) * kYawBoost) * scale;
            tPitch = uy * c * kPitch * scale;
        } else {
            edge = 0.f;
        }
        auto ease = [dt](float& v, float t) {
            const bool faster = std::fabs(t) > std::fabs(v) && t * v >= 0.f;
            v += (t - v) * (1.f - std::exp(-dt / (faster ? 0.07f : 0.035f)));
            if (t == 0.f && std::fabs(v) < 0.2f * 3.14159265f / 180.f) v = 0.f;
        };
        ease(vYaw, tYaw);
        ease(vPitch, tPitch);
        yaw = vYaw * dt;
        pitch = vPitch * dt;
    }
};
LookModel s_look;

bool shooterControls() {
    const auto& s = settings::get();
    return s.fpsMode && s.fpsShooter && gameInPlay() && !codecOpen() && !gamePaused() && !gfx::menuOpen() && !tortureRunning();
}

// port 1's controller in the shooter controls (after mgs2Layout, which leaves these buttons to it)
void shooterPad(PADStatus& p, bool muted) {
    static bool logged = false;
    if (settings::get().buttonLayout != 0 || !s_physValid || p.err != PAD_ERR_NONE || muted || !gfx::frameHadWorld() ||
        !shooterControls()) {
        s_padShooter = {};
        s_shooterAiming = s_shooterAimHeld = false;
        logged = false;
        return;
    }
    if (!logged) {
        logged = true;
        logf("input", "shooter controls: L2 aims (the game's first-person view), R2 fires, L1 items, R1 weapons, R3 the game's first-person view");
    }
    // the game's triggers come from L1 / R1 here, not from L2 / R2 (and Aurora's bindings of these buttons are left out)
    p.button &= u16(~(PAD_TRIGGER_L | PAD_TRIGGER_R | PAD_TRIGGER_Z | auroraBitsOf(s_phys & kShooterPhys)));
    p.triggerLeft = p.triggerRight = 0;
    if (s_phys & kPhysLb) {
        p.button |= PAD_TRIGGER_L;
        p.triggerLeft = 200;
    }
    if (s_phys & kPhysRb) {
        p.button |= PAD_TRIGGER_R;
        p.triggerRight = 200;
    }
    if (s_phys & kPhysR3) {
        p.button |= PAD_TRIGGER_Z;
        s_viewKey = true;
    }
    // L2 with a weapon in hand aims down its sights: the game's own first-person view (Z held), the one view where the
    // game aims where it looks, up and down too - first-person mode hands it its look (fps_mode.cpp) and the right
    // stick turns it (poll). The game keeps Snake still in it.
    const bool aim = (s_phys & kPhysLt) != 0 && !fps::missileFlies();
    s_shooterAimHeld = aim && raisedByAim();
    s_shooterAiming = aim && aimsWithZ();
    if (s_shooterAiming) p.button |= PAD_TRIGGER_Z;
    bool lower = false;
    p.button |= s_padShooter.apply(aim, (s_phys & kPhysRt) != 0, &lower);
    if (lower) s_kbmLower = true;
}

}  // namespace

// --- the keyboard and mouse (settings keyboard_layout) -----------------------------------------
// Metal Gear Solid 2 in the Master Collection on PC (Konami's manual, its keyboard page: layouts A
// and B), each key on the same move here - in play: Space crawl (X: crouch; while running a roll),
// punch (B), E action (Y), the weapon (A: held raises it, let go fires), first person view (Z, held),
// the item / weapon keys (L / R: a tap the quick change, held the window), pause (as Menu: the game's
// Start + B) and the codec (as View: Start + A); WASD move, Left Shift + WASD walk, I / J / K / L the
// C-stick (the corner view; the Master Collection's right stick keys). Menus as the Master
// Collection's: WASD the cursor, H / Enter confirm (A), Space / Backspace cancel (B); the pause key
// is Start there (cutscenes) and closes the codec. In the title stage Enter sends Start, then A:
// "PRESS START" takes Start only (A did nothing there) and its menu A only (Start alone and A with
// Start did nothing there); Start then A passes the title (the A comes while the menu fades in and
// is not taken) and confirms in the menu (tested, 2026-11-27). The mouse looks around in first person
// (both layouts; the view turns by as much as the mouse moved, through the game's own stick
// response, and the pointer is held in the window meanwhile). Not here: the Master Collection's
// lock-on (M / V) and ready / unready weapon (N / right click) - The Twin Snakes raises the weapon
// while its button is held and fires when it is let go, so a weapon held ready would fire on putting
// it away - its pause menu (F + M), the coolant spray and the blade.
namespace {
using namespace settings;  // (the keyboard's actions: KbmId)
// The actions the keyboard and mouse play (settings kbm_<name>: the player's own inputs, else the
// layout's). An input: a scancode (> 0), or a mouse button: -1 left, -2 right, -3 middle, -6 / -7 the
// side buttons (X1 / X2). (-4 / -5 are R2_KEY_SCRIPT's mouse motion.)
constexpr int kMouseLeft = -1, kMouseRight = -2, kMouseMiddle = -3, kMouseX1 = -6, kMouseX2 = -7;
using Inputs = std::array<int, 2>;  // (0: none)
constexpr Inputs in(int a, int b = 0) { return {a, b}; }
// Layout B (keyboard and mouse) and A (keyboard): Konami's manual for the Master Collection
constexpr Inputs kDefaultsB[kKbmActionCount] = {
    in(SDL_SCANCODE_W), in(SDL_SCANCODE_S), in(SDL_SCANCODE_A), in(SDL_SCANCODE_D), in(SDL_SCANCODE_LSHIFT),
    in(SDL_SCANCODE_SPACE), in(SDL_SCANCODE_F), in(SDL_SCANCODE_E), in(kMouseLeft), in(SDL_SCANCODE_C, kMouseMiddle),
    in(SDL_SCANCODE_Q), in(SDL_SCANCODE_R), in(SDL_SCANCODE_2), in(SDL_SCANCODE_1, SDL_SCANCODE_TAB), in(kMouseRight),
    in(SDL_SCANCODE_I), in(SDL_SCANCODE_K), in(SDL_SCANCODE_J), in(SDL_SCANCODE_L)};
constexpr Inputs kDefaultsA[kKbmActionCount] = {
    in(SDL_SCANCODE_W), in(SDL_SCANCODE_S), in(SDL_SCANCODE_A), in(SDL_SCANCODE_D), in(SDL_SCANCODE_LSHIFT),
    in(SDL_SCANCODE_SPACE), in(SDL_SCANCODE_H), in(SDL_SCANCODE_E), in(SDL_SCANCODE_U), in(SDL_SCANCODE_F),
    in(SDL_SCANCODE_1, SDL_SCANCODE_9), in(SDL_SCANCODE_2, SDL_SCANCODE_0), in(SDL_SCANCODE_TAB), in(SDL_SCANCODE_ESCAPE),
    in(SDL_SCANCODE_N), in(SDL_SCANCODE_I), in(SDL_SCANCODE_K), in(SDL_SCANCODE_J), in(SDL_SCANCODE_L)};

std::string inputName(int code) {
    switch (code) {
    case kMouseLeft: return "Mouse Left";
    case kMouseRight: return "Mouse Right";
    case kMouseMiddle: return "Mouse Middle";
    case kMouseX1: return "Mouse X1";
    case kMouseX2: return "Mouse X2";
    }
    const char* n = code > 0 ? SDL_GetScancodeName(SDL_Scancode(code)) : "";
    return n ? n : "";
}

int inputFromName(const std::string& name) {
    if (name == "Mouse Left") return kMouseLeft;
    if (name == "Mouse Right") return kMouseRight;
    if (name == "Mouse Middle") return kMouseMiddle;
    if (name == "Mouse X1") return kMouseX1;
    if (name == "Mouse X2") return kMouseX2;
    return int(SDL_GetScancodeFromName(name.c_str()));  // (0 = SDL_SCANCODE_UNKNOWN)
}

// what an action plays: the player's binding if set ("none": nothing), else the layout's
Inputs bound(int action) {
    const auto& st = settings::get();
    const std::string& own = st.kbmBinds[size_t(action)];
    if (own.empty()) return (st.keyboardLayout == 1 ? kDefaultsA : kDefaultsB)[action];
    Inputs r{0, 0};
    if (own == "none") return r;
    size_t n = 0, at = 0;
    while (at <= own.size() && n < 2) {
        const size_t comma = own.find(',', at);
        std::string part = own.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        while (!part.empty() && part.front() == ' ') part.erase(part.begin());
        while (!part.empty() && part.back() == ' ') part.pop_back();
        if (const int c = inputFromName(part)) r[n++] = c;
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    return r;
}
constexpr float kWalk = 0.4f;  // Left Shift: the stick's share (Snake walks)
// first-person view: the game turns 38 units (of 4096 a circle) a frame at a clamped stick of 59 and in
// proportion below (measured, gyro.cpp); the mouse moves 0.5 units a count at 100%
constexpr float kUnitsPerStick = 38.f / 59.f, kUnitsPerCount = 0.5f;

bool s_kbmActive = false;  // the keyboard or mouse was used last (prompts, the mouse held in the window)
bool s_relative = false;
float s_lookX = 0.f, s_lookY = 0.f;  // mouse movement not yet turned (game units)

// R2_KEY_SCRIPT="<seconds>:<key>[*<seconds held>],..." (automated runs): keys by SDL scancode name
// (Space, Tab, Escape, U, Left Shift, W, ...), lmb / rmb / mmb, mx<n> / my<n> (the mouse moved n counts a
// poll while held); seconds from the first poll; held 0.2 s unless given.
struct KeyPress {
    double at, len;
    int code;  // a scancode, or -1 / -2 / -3 the left / right / middle button, -4 mouse x, -5 mouse y
    float amount = 0.f;
};
std::vector<KeyPress> s_keyScript;
double keyScriptTime() {
    static const u64 t0 = tbNow();
    return double(tbNow() - t0) / double(kTbClock);
}
void parseKeyScript() {
    const char* s = getenv("R2_KEY_SCRIPT");
    while (s && *s) {
        char* end;
        const double at = strtod(s, &end);
        if (*end != ':') break;
        s = end + 1;
        std::string name;
        while (*s && *s != '*' && *s != ',') name += *s++;
        double len = 0.2;
        if (*s == '*') len = strtod(s + 1, const_cast<char**>(&s));
        KeyPress k{at, len, 0};
        if (name == "lmb") k.code = -1;
        else if (name == "rmb") k.code = -2;
        else if (name == "mmb") k.code = -3;
        else if (name.size() > 2 && name[0] == 'm' && (name[1] == 'x' || name[1] == 'y')) {
            k.code = name[1] == 'x' ? -4 : -5;
            k.amount = float(atof(name.c_str() + 2));
        } else k.code = int(SDL_GetScancodeFromName(name.c_str()));
        if (k.code != int(SDL_SCANCODE_UNKNOWN)) s_keyScript.push_back(k);
        else logf("input", "R2_KEY_SCRIPT: no key '%s'", name.c_str());
        while (*s == ',') s++;
    }
    if (!s_keyScript.empty()) logf("input", "%zu scripted keys (R2_KEY_SCRIPT)", s_keyScript.size());
}
bool scriptHeld(int code) {
    const double t = keyScriptTime();
    for (const auto& k : s_keyScript)
        if (k.code == code && t >= k.at && t < k.at + k.len) return true;
    return false;
}
// R2_KEY_EVENTS=1: the scripted keys also go out as SDL key events, as a real keyboard's would (what
// Aurora's keyboard bindings see; the port reads its own from the script)
void scriptKeyEvents() {
    static const bool on = envFlag("R2_KEY_EVENTS");
    if (!on || s_keyScript.empty()) return;
    static std::vector<bool> was(s_keyScript.size(), false);
    for (size_t i = 0; i < s_keyScript.size(); i++) {
        const auto& k = s_keyScript[i];
        if (k.code <= 0) continue;
        const double t = keyScriptTime();
        const bool held = t >= k.at && t < k.at + k.len;
        if (held == was[i]) continue;
        was[i] = held;
        SDL_Event e{};
        e.type = held ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.timestamp = SDL_GetTicksNS();
        e.key.windowID = aurora_get_window() ? SDL_GetWindowID(aurora_get_window()) : 0;
        e.key.scancode = SDL_Scancode(k.code);
        e.key.key = SDL_GetKeyFromScancode(SDL_Scancode(k.code), SDL_KMOD_NONE, false);
        e.key.down = held;
        SDL_PushEvent(&e);
    }
}
float scriptMotion(int code) {
    const double t = keyScriptTime();
    float m = 0.f;
    for (const auto& k : s_keyScript)
        if (k.code == code && t >= k.at && t < k.at + k.len) m += k.amount;
    return m;
}

void setRelative(bool on) {
    if (on == s_relative) return;
    s_relative = on;
    if (SDL_Window* w = aurora_get_window()) onThreadStack([&] { SDL_SetWindowRelativeMouseMode(w, on); });
}


// a stick count of the game's (signed, after its clamp's 15) from the movement waiting in acc
int takeLook(float& acc) {
    const int c = int(std::clamp(std::lround(acc / kUnitsPerStick), -59l, 59l));
    acc -= float(c) * kUnitsPerStick;
    return c;
}

// Aim with the right mouse button (setting aim_mouse; issue #33, as in Metal Gear Solid V): the right
// button held raises the weapon (the game's weapon button held), a left click fires (the weapon button
// let go for 4 frames - The Twin Snakes fires on letting go - then held again while the right button
// still is), the right button let go without a shot puts the weapon down (the lower step: Y with the
// weapon held, lowerWeapon). The left button without the right one punches. Returns the game's buttons.
// plain: the right button is the weapon button and nothing else. In Ocelot's torture the game counts
// its presses, and the lower step after each one kept the next away for 10 frames: 3 to 4 presses a
// second got through, whatever the player did, and nobody can resist with that (issue #82).
u16 aimWithMouse(bool rmb, bool lmb, bool active, bool plain) {
    static bool rmbWas = false, lmbWas = false;
    static int fireFrames = 0;  // frames the weapon button is still let go after a shot
    u16 b = 0;
    if (plain) {
        fireFrames = 0;
        rmbWas = false;  // (no lower step for a press the torture had)
        lmbWas = lmb;
        return rmb ? PAD_BUTTON_A : 0;
    }
    const bool lmbPressed = lmb && !lmbWas;
    static int lines = 0;
    if (rmb) {
        if (lmbPressed && fireFrames == 0) {
            fireFrames = 4;
            if (lines++ < 40) logf("input", "aim with the mouse: fire (the weapon button let go 4 frames)");
        }
        if (fireFrames > 0) fireFrames--;
        else b |= PAD_BUTTON_A;
    } else {
        if (rmbWas && fireFrames == 0 && active) {
            b |= PAD_BUTTON_A;  // (held this one frame more: lowerWeapon takes the press from here)
            s_kbmLower = true;
        }
        fireFrames = 0;
        if (lmb) b |= PAD_BUTTON_B;  // punch
    }
    rmbWas = rmb;
    lmbWas = lmb;
    return b;
}

}  // namespace
void kbmBind(int action, int code);
namespace {
// port 1 from the keyboard and mouse; padActive: the controller was used this poll
void kbmApply(PADStatus& p, bool muted, bool padActive) {
    const auto& st = settings::get();
    static int applied = -1;
    if (st.keyboardLayout != applied) {
        applied = st.keyboardLayout;
        useAuroraKeyboard(applied);
        logf("input", "keyboard and mouse: %s", applied == 2   ? "the GameCube buttons as bound"
                                                : applied == 1 ? "Master Collection layout A (keyboard; the mouse looks in first person)"
                                                               : "Master Collection layout B (keyboard and mouse)");
    }
    scriptKeyEvents();
    // R2_KBM_BIND="<action>=<key>,..." (tests): bound as the menu binds (kbmBind), once
    static bool bindTest = false;
    if (!bindTest) {
        bindTest = true;
        if (const char* e = getenv("R2_KBM_BIND")) {
            std::string all = e;
            for (size_t at = 0; at < all.size();) {
                const size_t comma = all.find(',', at), eq = all.find('=', at);
                const std::string item = all.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                if (eq != std::string::npos && eq < (comma == std::string::npos ? all.size() : comma))
                    for (int i = 0; i < settings::kKbmActionCount; i++)
                        if (item.substr(0, eq - at) == settings::kKbmActionKeys[i]) kbmBind(i, inputFromName(item.substr(eq - at + 1)));
                if (comma == std::string::npos) break;
                at = comma + 1;
            }
        }
    }
    float mdx = 0.f, mdy = 0.f;
    const SDL_MouseButtonFlags mb = SDL_GetRelativeMouseState(&mdx, &mdy);  // (also gathers the motion since the last poll)
    if (applied == 2) {
        s_kbmActive = false;
        setRelative(false);
        setGrab(false);
        return;
    }
    Inputs k[kKbmActionCount];
    for (int i = 0; i < kKbmActionCount; i++) k[i] = bound(i);
    SDL_Window* win = aurora_get_window();
    const bool focus = win && SDL_GetKeyboardFocus() == win && !automatedInput();
    const bool* ks = SDL_GetKeyboardState(nullptr);
    auto key = [&](SDL_Scancode sc) {
        return sc != SDL_SCANCODE_UNKNOWN && ((focus && ks && ks[sc]) || (!s_keyScript.empty() && scriptHeld(int(sc))));
    };
    auto button = [&](int code, SDL_MouseButtonFlags mask) {
        return (focus && (mb & mask)) || (!s_keyScript.empty() && scriptHeld(code));
    };
    if (!s_keyScript.empty()) {
        mdx += scriptMotion(-4);
        mdy += scriptMotion(-5);
    } else if (!focus) {
        mdx = mdy = 0.f;
    }
    const bool lmb = button(-1, SDL_BUTTON_LMASK), mmb = button(-3, SDL_BUTTON_MMASK), rmb = button(-2, SDL_BUTTON_RMASK);
    const bool x1 = button(kMouseX1, SDL_BUTTON_X1MASK), x2 = button(kMouseX2, SDL_BUTTON_X2MASK);
    // an input held: a key, or a mouse button
    auto inHeld = [&](int c) {
        switch (c) {
        case 0: return false;
        case kMouseLeft: return lmb;
        case kMouseRight: return rmb;
        case kMouseMiddle: return mmb;
        case kMouseX1: return x1;
        case kMouseX2: return x2;
        }
        return key(SDL_Scancode(c));
    };
    auto held = [&](int a) { return inHeld(k[a][0]) || inHeld(k[a][1]); };
    static const SDL_Scancode kWatched[] = {SDL_SCANCODE_RETURN, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_H,
                                            SDL_SCANCODE_SPACE};
    bool used = lmb || mmb || rmb || std::fabs(mdx) + std::fabs(mdy) > 3.f;
    for (SDL_Scancode sc : kWatched) used |= key(sc);
    for (int i = 0; i < kKbmActionCount; i++) used |= held(i);
    if (used != padActive && (used || padActive)) {
        const bool now = used;
        if (now != s_kbmActive) {
            static int lines = 0;
            if (lines++ < 40) logf("input", "prompts and controls follow the %s", now ? "keyboard and mouse" : "controller");
            s_kbmActive = now;
        }
    }
    const bool menu = gfx::menuOpen();
    const bool play = gameInPlay() && gfx::frameHadWorld();
    const bool codec = !play && codecOpen();
    const bool look = play && firstPersonAim() && !menu;
    const bool fpsLook = play && fps::active() && !menu;  // first-person mode: the mouse looks around
    setRelative((look || fpsLook) && focus && s_kbmActive);
    setGrab(st.confineMouse && play && !menu && focus && s_kbmActive);
    if (!look) s_lookX = s_lookY = 0.f;
    // the pause and codec keys act when pressed (not with Alt: Alt + Tab), and not for a press the
    // menu had (Esc closes it: still held after, it is no codec press)
    static bool pauseWas = false, codecWas = false;
    const bool alt = focus && (SDL_GetModState() & SDL_KMOD_ALT);
    const bool pause = !alt && held(KbmPause), codecKey = !alt && held(KbmCodec);
    const bool pausePressed = pause && !pauseWas, codecPressed = codecKey && !codecWas;
    pauseWas = pause;
    codecWas = codecKey;
    static bool lowerWas = false;  // the lower key: a press (lowerWeapon)
    // (the shooter controls take the left and right mouse buttons: an action bound to them waits)
    const bool shooter = shooterControls();
    auto heldOffAim = [&](int a) {
        auto one = [&](int c) { return !(shooter && (c == kMouseLeft || c == kMouseRight)) && inHeld(c); };
        return one(k[a][0]) || one(k[a][1]);
    };
    const bool lower = !st.aimMouse && heldOffAim(KbmLower);
    if (lower && !lowerWas && s_kbmActive) s_kbmLower = true;
    lowerWas = lower;
    if (p.err != PAD_ERR_NONE) {  // (no controller: the keyboard is port 1's, the menu open or not)
        p = PADStatus{};
        p.err = PAD_ERR_NONE;
    }
    if (menu) return;  // (the menu has them; port 1 is left alone)
    // WASD: the control stick (a diagonal as a stick's full push there: the game clamps it to 39, 39 of
    // its circle, and Run on diagonals squares it so Snake runs - hle_game.cpp), Left Shift walks
    float x = float(held(KbmRight)) - float(held(KbmLeft)), y = float(held(KbmUp)) - float(held(KbmDown));
    if (x != 0.f || y != 0.f) {
        const float n = std::sqrt(x * x + y * y), m = held(KbmWalk) ? kWalk : 1.f;
        p.stickX = stickRaw(x / n * m, kStickMax);
        p.stickY = stickRaw(y / n * m, kStickMax);
    }
    const float cx = float(held(KbmCamRight)) - float(held(KbmCamLeft)), cy = float(held(KbmCamUp)) - float(held(KbmCamDown));
    if (cx != 0.f || cy != 0.f) {
        p.substickX = stickRaw(cx, kSubMax);
        p.substickY = stickRaw(cy, kSubMax);
    }
    // first-person mode (fps_mode.cpp): the mouse turns its camera, 0.5 of the game's units a count at 100% (as raw
    // mouse look in the game's own first-person view)
    if (fpsLook && !look) {
        const float rad = kUnitsPerCount * float(std::clamp(st.mouseSpeed, 25, 400)) / 100.f * 6.2831853f / 4096.f;
        fps::look(-mdx * rad, (st.invertY ? mdy : -mdy) * rad);
    }
    // the mouse in first-person view: what it moved, turned at the game's rate (up to its most a frame;
    // the rest the next frames, at most four frames' worth)
    if (look && st.mouseRaw) {
        // raw (the default): straight into the view angles at the game's next pad update, no top speed
        const float units = kUnitsPerCount * float(std::clamp(st.mouseSpeed, 25, 400)) / 100.f;
        firstPersonTurn(-mdx * units, (st.invertY ? -mdy : mdy) * units);
        s_lookX = s_lookY = 0.f;
    } else if (look) {
        const float units = kUnitsPerCount * float(std::clamp(st.mouseSpeed, 25, 400)) / 100.f, most = 4.f * 38.f;
        s_lookX = std::clamp(s_lookX + mdx * units, -most, most);
        s_lookY = std::clamp(s_lookY + (st.invertY ? mdy : -mdy) * units, -most, most);
        if (const int c = takeLook(s_lookX)) p.stickX = s8(c > 0 ? kStickDead + c : -(kStickDead - c));
        if (const int c = takeLook(s_lookY)) p.stickY = s8(c > 0 ? kStickDead + c : -(kStickDead - c));
    }
    if (muted) return;
    u16 b = 0;
    if (play) {
        if (held(KbmCrawl)) b |= PAD_BUTTON_X;
        if (held(KbmPunch)) b |= PAD_BUTTON_B;
        if (held(KbmUse)) b |= PAD_BUTTON_Y;
        if (shooterControls()) {
            // first-person mode's shooter controls: the right button raises the weapon, the left one fires (Shooter);
            // the weapon key still holds the weapon button unless it is one of those two
            bool lower = false;
            b |= s_mouseShooter.apply(rmb, lmb, &lower);
            // the right button aims down the sights as L2 does: the game's own first-person view (the mouse turns it)
            if (rmb && !fps::missileFlies()) {
                if (raisedByAim()) s_shooterAimHeld = true;
                if (aimsWithZ()) {
                    b |= PAD_TRIGGER_Z;
                    s_shooterAiming = true;
                }
            }
            if (lower && s_kbmActive) s_kbmLower = true;
            if (heldOffAim(KbmWeapon)) b |= PAD_BUTTON_A;
        } else if (st.aimMouse) {
            s_mouseShooter = {};
            b |= aimWithMouse(rmb, lmb, s_kbmActive, tortureRunning());
        } else if (held(KbmWeapon)) {
            s_mouseShooter = {};
            b |= PAD_BUTTON_A;
        }
        if (held(KbmFirst)) {
            b |= PAD_TRIGGER_Z;
            s_viewKey = true;
        }
        if (held(KbmItems)) {
            b |= PAD_TRIGGER_L;
            p.triggerLeft = 200;
        }
        if (held(KbmWeapons)) {
            b |= PAD_TRIGGER_R;
            p.triggerRight = 200;
        }
        if (pausePressed) startPulse(PAD_BUTTON_START, PAD_BUTTON_B, "pause key: pause");
        if (codecPressed) codecPress();
    } else {
        const bool enter = key(SDL_SCANCODE_RETURN) || key(SDL_SCANCODE_KP_ENTER), title = gameInTitle();
        static bool enterWas = false;
        static int titleEnter = -1;  // frames into the title's Enter: Start 0-3, A 6-12
        if (title && enter && !enterWas && titleEnter < 0) titleEnter = 0;
        enterWas = enter;
        if (titleEnter >= 0) {
            if (titleEnter < 4) b |= PAD_BUTTON_START;
            else if (titleEnter >= 6) b |= PAD_BUTTON_A;
            if (++titleEnter > 12) titleEnter = -1;
        }
        if (key(SDL_SCANCODE_H) || (enter && !title)) b |= PAD_BUTTON_A;
        if (key(SDL_SCANCODE_SPACE) || key(SDL_SCANCODE_BACKSPACE)) b |= PAD_BUTTON_B;
        if (codec) {
            if (pausePressed || codecPressed) startPulse(PAD_BUTTON_START, PAD_BUTTON_A, "close the codec");
        } else if (pause) {
            b |= PAD_BUTTON_START;
        }
    }
    p.button |= b;
}
}  // namespace

void codecPress() {
    if (s_pulse.frame < 0) startPulse(PAD_BUTTON_START, PAD_BUTTON_A, "View: codec");
}

void pausePress() {
    if (s_pulse.frame < 0) startPulse(PAD_BUTTON_START, PAD_BUTTON_B, "pause");
}

bool kbmPromptsInUse() { return settings::get().keyboardLayout != 2 && s_kbmActive; }
int kbmLayout() { return settings::get().keyboardLayout == 1 ? 1 : 0; }

// --- the keyboard's bindings, for the menu and the prompts ---------------------------------------
using settings::kKbmActionCount;
const char* kbmActionLabel(int action) {
    static const char* const kLabels[kKbmActionCount] = {
        "Move up",       "Move down",          "Move left", "Move right",        "Walk (hold with moving)",
        "Crawl",         "Punch",              "Action",    "Weapon (hold to aim, let go to fire)",
        "First person view (hold)",            "Items: switch / window (hold)",     "Weapons: switch / window (hold)",
        "Pause",         "Codec",              "Lower the weapon", "Corner view up", "Corner view down",
        "Corner view left", "Corner view right"};
    return action >= 0 && action < kKbmActionCount ? kLabels[action] : "";
}

std::vector<int> kbmInputs(int action) {
    std::vector<int> v;
    if (action < 0 || action >= kKbmActionCount) return v;
    for (int c : bound(action))
        if (c) v.push_back(c);
    return v;
}

std::string kbmInputName(int code) { return inputName(code); }

// a key's or button's name for the menu: upper case, short
std::string kbmInputLabel(int code) {
    switch (code) {
    case kMouseLeft: return "LEFT CLICK";
    case kMouseRight: return "RIGHT CLICK";
    case kMouseMiddle: return "WHEEL CLICK";
    case kMouseX1: return "MOUSE 4";
    case kMouseX2: return "MOUSE 5";
    }
    std::string n = inputName(code);
    for (char& c : n) c = char(toupper(static_cast<unsigned char>(c)));
    return n;
}

// (a key or button bound here leaves the other actions that had it: one key, one action)
void kbmBind(int action, int code) {
    if (action < 0 || action >= kKbmActionCount) return;
    auto& binds = settings::get().kbmBinds;
    if (code)
        for (int i = 0; i < kKbmActionCount; i++) {
            if (i == action) continue;
            const Inputs had = bound(i);
            if (had[0] != code && had[1] != code) continue;
            std::string rest;
            for (int c : had)
                if (c && c != code) rest += (rest.empty() ? "" : ", ") + inputName(c);
            binds[size_t(i)] = rest.empty() ? std::string("none") : rest;
            logf("input", "keyboard: %s no longer on %s", kbmActionLabel(i), inputName(code).c_str());
        }
    binds[size_t(action)] = code ? inputName(code) : std::string("none");
    logf("input", "keyboard: %s -> %s", kbmActionLabel(action), code ? binds[size_t(action)].c_str() : "nothing");
}

void kbmResetBindings() {
    for (auto& b : settings::get().kbmBinds) b.clear();
    logf("input", "keyboard: the layout's keys again");
}

bool kbmCustomized() {
    for (const auto& b : settings::get().kbmBinds)
        if (!b.empty()) return true;
    return false;
}

bool shooterAiming() { return s_shooterAiming; }
bool firstPersonHeld() { return s_viewHeld; }
int weaponPressure() { return s_pressure; }
bool shooterAimHeld() { return s_shooterAimHeld; }

bool mgs2LayoutInUse() { return settings::get().buttonLayout == 0 && s_physValid; }

// --- the controller's actions (MGS2 layout), for the menu and the hotkeys -----------------------
const char* padActionLabel(int action) {
    static const char* const kLabels[settings::kPadActionCount] = {
        "Weapon (hold to aim)", "Punch", "Crawl", "Action", "First person view (hold)",
        "Move with the weapon up (hold)",       "Pause", "Codec"};
    return action >= 0 && action < settings::kPadActionCount ? kLabels[action] : "";
}

std::vector<int> padButtons(int action) {
    std::vector<int> v;
    const u32 m = padMask(action);
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
        if (m & (1u << b)) v.push_back(b);
    return v;
}

u32 padActionButtons() {
    if (settings::get().buttonLayout != 0) return 0;
    u32 m = 0;
    // (View for the codec is a tap gfx/menu.cpp plays: it stays the hotkeys' modifier, Back + RB saving
    // without sending RB's action)
    for (int i = 0; i < settings::kPadActionCount; i++) m |= padMask(i) & (i == settings::PadCodec ? ~kPhysBack : ~0u);
    return m;
}

bool padCodecOnView() { return settings::get().buttonLayout == 0 && (padMask(settings::PadCodec) & kPhysBack); }

// (a button bound here leaves the other actions that had it: one button, one action)
void padBind(int action, int button) {
    if (action < 0 || action >= settings::kPadActionCount) return;
    auto& binds = settings::get().padBinds;
    const auto nameOf = [](u32 m) {
        std::string s;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            if (m & (1u << b)) s += (s.empty() ? "" : ",") + std::string(SDL_GetGamepadStringForButton(SDL_GamepadButton(b)));
        return s.empty() ? std::string("none") : s;
    };
    const u32 bit = button >= 0 && button < SDL_GAMEPAD_BUTTON_COUNT ? 1u << button : 0;
    std::array<u32, settings::kPadActionCount> m{};
    for (int i = 0; i < settings::kPadActionCount; i++) m[size_t(i)] = padMask(i);
    if (bit)
        for (int i = 0; i < settings::kPadActionCount; i++)
            if (i != action && (m[size_t(i)] & bit)) {
                binds[size_t(i)] = nameOf(m[size_t(i)] & ~bit);
                logf("input", "controller: %s no longer on %s", padActionLabel(i), SDL_GetGamepadStringForButton(SDL_GamepadButton(button)));
            }
    binds[size_t(action)] = nameOf(bit);
    logf("input", "controller: %s -> %s", padActionLabel(action), binds[size_t(action)].c_str());
}

void padResetBindings() {
    for (auto& b : settings::get().padBinds) b.clear();
    logf("input", "controller: the MGS2 layout's buttons again");
}

bool padCustomized() {
    for (const auto& b : settings::get().padBinds)
        if (!b.empty()) return true;
    return false;
}

// Skip intro logos (hle_game.cpp) presses Start for the player while the intro plays: the game's
// own skip to the title. Port 1 counts as connected meanwhile (as for a scripted press).
static bool s_holdStart = false;
void holdStartForGame(bool on) { s_holdStart = on; }

void poll() {
    if (!s_ready) return;
    s_vblank++;
    PADStatus st[PAD_CHANMAX] = {};
    // the sticks' deadzone and sensitivity (settings) and the triggers' travel, then gyro aiming
    // on port 1's main stick (its own scale: not through the thumb's deadzone and sensitivity)
    // Invert Y (settings invert_y; Red Two's issue #59): in first-person view the stick looks up when
    // pushed up; flipped there only (the crawl view, menus and walking keep up = up). Gyro aiming
    // has its own Invert setting.
    const bool flipY = settings::get().invertY && firstPersonAim();
    // A mod's (mod_store.h): in play the right stick walks and the left one is the C-stick
    const bool southpaw = modstore::feature(modstore::Feature::Southpaw) && gameInPlay() && !codecOpen() && !gamePaused() && !gfx::menuOpen();
    auto shape = [&st, flipY, southpaw] {
        for (int i = 0; i < PAD_CHANMAX; i++)
            if (auto& e = st[i]; e.err == PAD_ERR_NONE) {
                if (southpaw && i == 0) std::swap(e.stickX, e.substickX), std::swap(e.stickY, e.substickY);
                mainStickToGame(float(e.stickX) / 127.f, float(e.stickY) / 127.f, e.stickX, e.stickY);
                if (flipY && i == 0) e.stickY = s8(std::clamp(-int(e.stickY), -127, 127));
                cStickToGame(float(e.substickX) / 127.f, float(e.substickY) / 127.f, e.substickX, e.substickY);
                curvePort(e, i);
            }
        s_port1Game = st[0];
        s_port1Tb = tbNow();
    };
    if (!s_pads) {
        for (auto& e : st) e.err = PAD_ERR_NO_CONTROLLER;
    } else if (JoystickAccess joy; joy) {
        followActiveController();
        logPort1();
        setUpControllers();
        PADRead(st);
        readPhysical();
        if (s_curveTriggers[0] && st[0].err == PAD_ERR_NONE) {  // (the test's log: after the curve)
            PADStatus p1 = st[0];
            curveTrigger(p1.triggerRight, p1.button & PAD_TRIGGER_R);
            triggerTest(p1);
        } else {
            triggerTest(st[0]);
        }
        memcpy(s_lastPads, st, sizeof st);
        rumbleChanged();
        shape();
        stickTest(st[0]);
        gyro::apply(st[0], true);
    } else {
        memcpy(st, s_lastPads, sizeof st);
        shape();
        gyro::apply(st[0], false);
    }
    // the controller in use this poll (its buttons, a stick or a trigger pushed well out): the
    // prompts and the mouse follow whichever was used last (kbmApply)
    const bool padActive = s_physValid && st[0].err == PAD_ERR_NONE &&
                           (s_phys || (st[0].button & 0x1F7F) || std::abs(int(st[0].stickX)) > 50 || std::abs(int(st[0].stickY)) > 50 ||
                            std::abs(int(st[0].substickX)) > 50 || std::abs(int(st[0].substickY)) > 50 ||
                            st[0].triggerLeft > 100 || st[0].triggerRight > 100);
    // a hotkey's modifier (Back) is down, or a hotkey just fired: its buttons are not the game's
    const bool muted = hotkeys::muteGame();
    if (muted)
        for (auto& e : st) {
            e.button = 0;
            e.triggerLeft = e.triggerRight = 0;
        }
    s_pressure = -1;
    s_viewKey = settings::get().buttonLayout != 0 && st[0].err == PAD_ERR_NONE && (st[0].button & PAD_TRIGGER_Z);
    if (s_pads) mgs2Layout(st[0], muted);
    if (s_pads) shooterPad(st[0], muted);
    if (s_pads) kbmApply(st[0], muted, padActive);
    if (s_pads) lowerWeapon(st[0], muted);
    {  // The first-person view button as a switch (setting first_person_toggle): a press turns the view on, the next one off
        static bool on = false, was = false;
        const bool play = gameInPlay() && !codecOpen() && !gamePaused() && st[0].err == PAD_ERR_NONE;
        if (settings::get().firstPersonToggle && play) {
            if (s_viewKey && !was) on = !on;
            if (on) st[0].button |= PAD_TRIGGER_Z;
            else if (!s_shooterAiming) st[0].button &= u16(~PAD_TRIGGER_Z);
        } else {
            on = false;
        }
        was = s_viewKey;
        s_viewHeld = settings::get().firstPersonToggle ? on : s_viewKey;
    }
    const bool pulsing = s_pulse.frame >= 3 && s_pulse.frame < 10;
    applyPulse(st[0]);
    if (s_layoutTestLog >= 0 || (s_layoutTestAt >= 0 && pulsing && s_pulse.frame == 6)) {
        logf("input", "layout test: %s -> the game's buttons %04X (in play %d, the 3D scene %d)",
             s_layoutTestLog >= 0 ? kLayoutTestNames[s_layoutTestLog] : "pulse", st[0].button, int(gameInPlay()),
             int(gfx::frameHadWorld()));
        s_layoutTestLog = -1;
    }
    gfx::touchApply(&st[0]);  // on-screen touch controls (Android), with or without a controller
    u32 scripted = 0;
    // script times count 59.94 Hz retraces, whatever the retrace rate (settings fps; it also
    // changes while a cinematic is skipped)
    static double scriptTime = 0;
    scriptTime += (60000.0 / 1001.0) / viRate();
    const u64 t = u64(scriptTime);
    u8 trigL = 0, trigR = 0;
    for (auto& p : s_script)
        if (t >= p.start && t < p.start + p.frames) {
            scripted |= p.button;
            if (p.button == kTrigL) trigL = std::max(trigL, p.value);
            if (p.button == kTrigR) trigR = std::max(trigR, p.value);
        }
    if (scripted) {
        if (southpaw) {  // (its sticks stand for thumbs as well)
            constexpr u32 kMain = kStickUp | kStickDown | kStickLeft | kStickRight, kSub = kCUp | kCDown | kCLeft | kCRight;
            constexpr u32 kApart = kCUp / kStickUp;
            static_assert(kCRight / kStickRight == kApart && kCLeft / kStickLeft == kApart && kCDown / kStickDown == kApart);
            scripted = (scripted & ~(kMain | kSub)) | (scripted & kMain) * kApart | (scripted & kSub) / kApart;
        }
        st[0].err = PAD_ERR_NONE;
        st[0].button |= u16(scripted);
        if (scripted & kTrigL) st[0].triggerLeft = trigL;
        if (scripted & kTrigR) st[0].triggerRight = trigR;
        // (a scripted stick stands for a thumb on it: Invert Y applies as in shape)
        if (scripted & kStickUp) st[0].stickY = flipY ? -127 : 127;
        if (scripted & kStickDown) st[0].stickY = flipY ? 127 : -127;
        if (scripted & kStickLeft) st[0].stickX = -127;
        if (scripted & kStickRight) st[0].stickX = 127;
        if (scripted & kCUp) st[0].substickY = 127;
        if (scripted & kCDown) st[0].substickY = -127;
        if (scripted & kCLeft) st[0].substickX = -127;
        if (scripted & kCRight) st[0].substickX = 127;
    }
    // Quick change on trigger taps (setting trigger_quick): in play the triggers' click does not reach the
    // game, only the pull - a short pull quick-changes the item / weapon and a held one opens the window,
    // as a tap and a hold do in the Master Collection. Measured in the hangar (scripted, 6 retraces):
    // the pull alone (LT 200) took the stealth item off and on again with no window; the click alone and
    // pull + click (a digital trigger) only flashed the window. Leaning in first person (L / R) works the
    // same with the pull alone. Not in the codec or on the pause screen (theirs, unchanged).
    // Held past a tap (kTapPolls), the click goes through again: the pull alone opens the window only
    // after the game's own ~0.5 s, and a digital trigger (a Switch Pro Controller's ZL / ZR, the
    // keyboard's keys) is always the full pull, so every hold waited that long (issue #49); with the
    // click the window opens at once, as before 1.1.0. A pull short of the click counts the same.
    // Up against a wall the click goes through at once: there the triggers peek around the wall's
    // corner, and the game peeks on the click only, never on the pull (issue #51; measured at the
    // dock's first wall: the click alone peeks, the full pull alone does not).
    static int heldPolls[2] = {};
    if (settings::get().triggerQuick && st[0].err == PAD_ERR_NONE && gameInPlay() && !codecOpen() && !gamePaused() &&
        !snakeAgainstWall()) {
        constexpr int kTapPolls = 12;  // (0.2 s)
        constexpr u8 kPulled = 30;     // (PADClamp's trigger threshold: the game sees less as 0)
        const u16 bits[2] = {PAD_TRIGGER_L, PAD_TRIGGER_R};
        u8* analog[2] = {&st[0].triggerLeft, &st[0].triggerRight};
        for (int i = 0; i < 2; i++) {
            const bool click = st[0].button & bits[i];
            heldPolls[i] = click || *analog[i] >= kPulled ? heldPolls[i] + 1 : 0;
            if (heldPolls[i] > kTapPolls) {
                st[0].button |= bits[i];
            } else if (click) {
                st[0].button &= u16(~bits[i]);
                *analog[i] = std::max<u8>(*analog[i], 200);  // (a click with no pull: a bound button)
            }
        }
    } else {
        heldPolls[0] = heldPolls[1] = 0;
        // (against a wall, half a pull counts as the click too: the peek on a firm press, as the
        // Master Collection's L2 / R2, not only at the end of the trigger's travel)
        if (settings::get().triggerQuick && st[0].err == PAD_ERR_NONE && gameInPlay() && snakeAgainstWall()) {
            if (st[0].triggerLeft >= 100) st[0].button |= PAD_TRIGGER_L;
            if (st[0].triggerRight >= 100) st[0].button |= PAD_TRIGGER_R;
        }
    }
    if (s_holdStart) {
        if (st[0].err != PAD_ERR_NONE) {
            st[0] = PADStatus{};
            st[0].err = PAD_ERR_NONE;
        }
        st[0].button |= PAD_BUTTON_START;
    }
    // Moving while aiming: the game keeps Snake still in its first-person view (the left stick looks there), so while the
    // left stick moves him the aim is the game's walking aim instead - the first-person view let go (it ends at once with
    // the weapon still held), the weapon still raised, first-person mode's camera all the while - and a moment after he
    // stops the first-person aim comes back (where the shot goes up and down too). The walking aim walks him ahead only
    // (pushed back or to a side the game turns him that way: fps_mode.cpp aimWalk).
    {
        static int movedPolls = 0;
        const bool moving = std::abs(int(st[0].stickX)) > 30 || std::abs(int(st[0].stickY)) > 30;
        if (s_shooterAimHeld && st[0].err == PAD_ERR_NONE) {
            movedPolls = moving ? 12 : std::max(0, movedPolls - 1);
            // (not with the player's own first-person view on: there the stick looks; nor with the Nikita up)
            if (movedPolls > 0 && !s_viewHeld && s_shooterAiming) {
                st[0].button &= u16(~PAD_TRIGGER_Z);
                s_shooterAiming = false;
            }
        } else {
            movedPolls = 0;
        }
    }
    // Shooter controls: the weapon window (R1) moves with the right stick, as R1 sits on the right; the item window (L1)
    // keeps the left one. (The game moves both windows' cursors with the stick: the right stick is put there, the left one
    // left out - and the look does not turn meanwhile.)
    if (st[0].err == PAD_ERR_NONE && settings::get().buttonLayout == 0 && shooterControls() &&
        (hudWindowSide() == 1 || (s_physValid && (s_phys & kPhysRb)))) {
        static int lines = 0;
        if ((st[0].substickX || st[0].substickY) && lines++ < 5)
            logf("input", "shooter controls: the right stick moves the weapon window (%d, %d)", st[0].substickX, st[0].substickY);
        st[0].stickX = st[0].substickX;
        st[0].stickY = st[0].substickY;
        st[0].substickX = st[0].substickY = 0;
    }
    // First-person mode (fps_mode.cpp): while the world's camera is Snake's eyes the C-stick (the right stick, the
    // keyboard's look keys) turns it, and the game gets none of it (LookModel: a modern shooter's turn). While the
    // shooter controls aim (L2: the game's own first-person view) the right stick turns that view the same way, a
    // little slower, and the left stick is left out (the game would look with it; Snake stands still there).
    // Online co-op (coop.cpp): down, Snake does nothing
    if (coop::fallen() && st[0].err == PAD_ERR_NONE) st[0] = PADStatus{};
    static u16 fpsButtonsWas = 0;
    auto cNorm = [](int v) {
        const float m = float(std::max(0, std::abs(v) - kStickDead)) / float(kSubMax);
        return std::min(1.f, m) * (v < 0 ? -1.f : 1.f);
    };
    const float lookDt = settings::palTiming() ? 1.f / 50.f : 1.f / 59.94f;
    const float lookFlip = settings::get().invertY ? -1.f : 1.f;
    const bool gameView = settings::get().fpsMode && gameInPlay() && !fps::active() && !gfx::menuOpen() && st[0].err == PAD_ERR_NONE;
    auto mNorm = [](int v) {
        const float m = float(std::max(0, std::abs(v) - kStickDead)) / float(kStickMax);
        return std::min(1.f, m) * (v < 0 ? -1.f : 1.f);
    };
    if (gameView && firstPersonAim() && fps::freeAct()) {
        // his own first-person view, aiming or just looking: its angles are the player's (hle_game.cpp), turned as the
        // mode's camera, a little slower with the weapon up. Just looking, the left stick turns it as well, as the game's
        constexpr float kAimScale = 0.6f, kUnitsPerRad = 4096.f / (2.f * 3.14159265f);
        const bool aiming = s_shooterAiming || firstPersonAimSession();
        float x = cNorm(st[0].substickX), y = lookFlip * cNorm(st[0].substickY);
        if (x == 0.f && y == 0.f && !(aiming && !s_viewHeld)) x = mNorm(st[0].stickX), y = mNorm(st[0].stickY);
        float yaw = 0.f, pitch = 0.f;
        s_look.step(x, y, lookDt, aiming || (st[0].button & PAD_BUTTON_A) ? kAimScale : 1.f, yaw, pitch);
        if (yaw != 0.f || pitch != 0.f) firstPersonTurn(yaw * kUnitsPerRad, -pitch * kUnitsPerRad);
        st[0].substickX = st[0].substickY = 0;
        st[0].stickX = st[0].stickY = 0;
    } else if (gameView && (firstPersonAim() || fps::aimAct() || fps::lockerAct())) {
        // the game's other views (a scope, a missile, a locker's slits, a duct): it turns them with the left stick, and the
        // right one does the same here
        if (std::abs(int(st[0].stickX)) <= kStickDead && std::abs(int(st[0].stickY)) <= kStickDead) {
            st[0].stickX = st[0].substickX;
            st[0].stickY = s8(std::clamp(int(lookFlip * float(st[0].substickY)), -127, 127));
        }
        st[0].substickX = st[0].substickY = 0;
    }
    if (fps::active() && !gfx::menuOpen() && st[0].err == PAD_ERR_NONE) {
        // the weapon, punch or action button pressed: Snake turns to the view first (fps_mode.cpp faceLook)
        constexpr u16 kTurnButtons = PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_Y;
        if ((st[0].button & kTurnButtons & ~fpsButtonsWas) != 0) fps::faceLook();
        fpsButtonsWas = st[0].button;
        float yaw = 0.f, pitch = 0.f;
        s_look.step(cNorm(st[0].substickX), lookFlip * cNorm(st[0].substickY), lookDt, 1.f, yaw, pitch);
        if (yaw != 0.f || pitch != 0.f) fps::look(yaw, pitch);
        st[0].substickX = st[0].substickY = 0;
        // The weapon raised (A held), standing and not at a wall: Snake faces where the player looks (fps_mode.cpp),
        // and the game's own aiming walk (A + B + stick) takes him along his facing - ahead only. So a push ahead
        // (within 67 degrees of up) walks him ahead, straight up for the game; any other push is left out. (A +
        // stick alone would turn him: the look does that here.)
        if ((st[0].button & PAD_BUTTON_A) && fps::aimWalk()) {
            auto axis = [](int v) {
                const float m = float(std::max(0, std::abs(v) - kStickDead)) / float(kStickMax);
                return std::min(1.f, m) * (v < 0 ? -1.f : 1.f);
            };
            const float sx = axis(st[0].stickX), sy = axis(st[0].stickY), m = std::min(1.f, std::sqrt(sx * sx + sy * sy));
            // Any push walks him that way, facing the aim (fps_mode.cpp strafe: turned to the push before the game moves
            // him, back to the aim after) - but not while a shot goes (R2 or the left button held, a shot's let-go frames:
            // the game fires the way he faces as it moves him): then ahead only.
            const bool firing = (s_physValid && (s_phys & kPhysRt)) || s_padShooter.letGo > 0 || s_mouseShooter.letGo > 0 ||
                                s_mouseShooter.fireWas;
            const bool ahead = sy > 0.f && std::fabs(sx) <= 2.4f * sy;
            if (m > 0.1f && (ahead || !firing)) {
                const float angle = ahead ? 0.f : std::atan2(-sx, sy);
                fps::strafe(!ahead, angle);
                if (ahead) {
                    st[0].stickX = 0;
                    st[0].stickY = stickRaw(m, kStickMax);
                }
                st[0].button |= PAD_BUTTON_B;
            } else {
                fps::strafe(false, 0.f);
                st[0].stickX = 0;
                st[0].stickY = 0;
            }
        } else {
            fps::strafe(false, 0.f);
        }
    } else {
        fpsButtonsWas = st[0].err == PAD_ERR_NONE ? st[0].button : 0;
        if (!(gameView && firstPersonAim() && fps::freeAct())) s_look = {};
    }
    // The controller port (settings controller_port, the GAMEPLAY tab): the player's controller and
    // keyboard reach the game on that port and port 1 is left empty. Psycho Mantis reads the mind of
    // a player on port 1; the game's own hint is to plug the controller into port 2.
    const int port = playerPort();
    static int lastPort = 0;
    if (port != lastPort) {
        logf("input", "the controller is on port %d for the game%s", port + 1, port ? " (port 1 empty)" : "");
        for (auto& w : s_rumbleWant) w = 0;  // (a motor running for the old port stops)
        lastPort = port;
    }
    if (port > 0) {
        st[port] = st[0];
        st[0] = PADStatus{};
        st[0].err = PAD_ERR_NO_CONTROLLER;
    }
    static const bool padLog = envFlag("R2_PAD_LOG");
    if (padLog && s_vblank % 30 == 0) {
        for (int i = 0; i < 2; i++) {
            const auto src = s_pads ? aurora::pad::port_controller(u32(i)) : 0;
            logf("pad", "port %d: err %d buttons %04X stick %d,%d c %d,%d triggers %u,%u controller %llu", i, st[i].err,
                 st[i].button, st[i].stickX, st[i].stickY, st[i].substickX, st[i].substickY, st[i].triggerLeft,
                 st[i].triggerRight, (unsigned long long)src);
        }
    }
    const bool menu = gfx::menuOpen();
    // After the menu closes, a controller stays idle until its buttons are let go: B (which
    // closes the menu) or A must not reach the game as a press.
    static bool heldFromMenu[PAD_CHANMAX] = {};
    for (int i = 0; i < PAD_CHANMAX; i++) {
        PadState& p = padState(i);
        if (menu) heldFromMenu[i] = true;
        else if (heldFromMenu[i] && (st[i].err != PAD_ERR_NONE || (st[i].button & 0x1F7F) == 0)) heldFromMenu[i] = false;
        const bool idle = menu || heldFromMenu[i];
        if (st[i].err == PAD_ERR_NO_CONTROLLER || idle) {
            // The player's port (1, or the one chosen) always has a controller: the game asks for
            // one otherwise.
            p.connected = i == port || (idle && st[i].err != PAD_ERR_NO_CONTROLLER);
            p.buttons = 0x0080;
            p.stickX = p.stickY = p.substickX = p.substickY = 0x80;
            p.triggerL = p.triggerR = 0;
            continue;
        }
        p.connected = true;
        p.buttons = u16((st[i].button & 0x1F7F) | 0x0080);  // PAD_USE_ORIGIN
        p.stickX = u8(st[i].stickX + 128);
        p.stickY = u8(st[i].stickY + 128);
        p.substickX = u8(st[i].substickX + 128);
        p.substickY = u8(st[i].substickY + 128);
        p.triggerL = st[i].triggerLeft;
        p.triggerR = st[i].triggerRight;
    }
}

}  // namespace rt::input
