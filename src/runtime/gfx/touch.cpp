// On-screen touch controls, for phones and tablets without a controller (Android; R2_TOUCH=1 shows
// them anywhere, for screenshots), drawn over the picture with ImGui in the menus' look: a stick
// that starts where the left thumb lands, the game's buttons named for what they do in play
// (WEAPON, PUNCH, CROUCH, ACTION, ITEMS, WEAPONS, FIRST PERSON; OK and BACK elsewhere), the C-stick
// (the corner view), the d-pad, START, CODEC and PAUSE (the game's Start + A / Start + B), SAVE and
// LOAD (the save state hotkeys' actions, after a hold) and a menu button. Touches become port 1's
// controller, merged with a real one (input.cpp). They show after the screen is touched and hide
// when a controller or the keyboard is used, and never while the settings menu is open (the menu
// takes touches as clicks: menuTouch below). Arrange controls (the CONTROLS page) moves, resizes
// and hides each one; the setting touch_layout keeps that (issue #13).
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <aurora/aurora.h>
#include <dolphin/pad.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../hotkeys.h"
#include "../runtime.h"
#include "../settings.h"
#include "gx_bridge.h"

namespace rt::gfx {
namespace {

enum Ctl { Stick, CStick, DPad, A, B, X, Y, Z, L, R, Start, Codec, Pause, SaveState, LoadState, MenuBtn, kCtlCount };

struct Def {
    const char* key;    // the setting touch_layout's name for it
    const char* name;   // Arrange controls: what is selected
    const char* play;   // its label in play
    const char* other;  // elsewhere (title, menus, cutscenes, the codec)
    u16 bits;           // the GameCube buttons it holds
};
const Def kDefs[kCtlCount] = {
    {"stick", "STICK", "", "", 0},
    {"cstick", "C-STICK: CORNER VIEW", "C", "C", 0},
    {"dpad", "D-PAD", "", "", 0},
    {"a", "A: WEAPON", "WEAPON", "OK", PAD_BUTTON_A},
    {"b", "B: PUNCH", "PUNCH", "BACK", PAD_BUTTON_B},
    {"x", "X: CROUCH", "CROUCH", "X", PAD_BUTTON_X},
    {"y", "Y: ACTION", "ACTION", "Y", PAD_BUTTON_Y},
    {"z", "Z: FIRST PERSON", "FIRST\nPERSON", "Z", PAD_TRIGGER_Z},
    {"l", "L: ITEMS", "ITEMS", "L", PAD_TRIGGER_L},
    {"r", "R: WEAPONS", "WEAPONS", "R", PAD_TRIGGER_R},
    {"start", "START", "START", "START", PAD_BUTTON_START},
    {"codec", "CODEC (START + A)", "CODEC", "CODEC", 0},
    {"pause", "PAUSE (HOLDS THE GAME)", "PAUSE", "PAUSE", 0},
    {"save", "SAVE STATE (HOLD)", "SAVE", "SAVE", 0},
    {"load", "LOAD STATE (HOLD)", "LOAD", "LOAD", 0},
    {"menu", "MENU", "", "", 0},
};
constexpr float kHoldSeconds = 0.5f;  // SAVE / LOAD: held this long (a stray tap does nothing)

// the menus' colors (gfx/menu.cpp)
constexpr ImU32 kGreen = IM_COL32(150, 255, 180, 255), kCyan = IM_COL32(110, 220, 210, 255), kRed = IM_COL32(196, 30, 36, 255);
constexpr ImU32 kText = IM_COL32(214, 232, 220, 255), kFill = IM_COL32(10, 26, 17, 255);

struct Place {
    float x = 0.f, y = 0.f, r = 0.f;  // screen points
    bool hidden = false;
};
// the player's arrangement, per control (touch_layout): where (fractions of the screen), how big
// (times the default), shown or not
struct Over {
    bool moved = false;
    float fx = 0.f, fy = 0.f, scale = 1.f;
    bool hidden = false;
};

// The default layout, in units of the screen's height (landscape) from the corners and edges.
Place defaultPlace(int i, float w, float h) {
    const float u = std::min(w, h), m = 0.04f * u;
    const float ax = w - m - 0.28f * u, ay = h - m - 0.22f * u;  // A: the right thumb's middle
    switch (i) {
    case Stick: return {m + 0.21f * u, h - m - 0.21f * u, 0.17f * u};
    case CStick: return {w - m - 0.40f * u, 0.30f * u, 0.075f * u};
    case DPad: return {m + 0.36f * u, 0.32f * u, 0.11f * u};
    case A: return {ax, ay, 0.105f * u};
    case B: return {ax - 0.19f * u, ay + 0.11f * u, 0.07f * u};
    case X: return {ax + 0.20f * u, ay - 0.06f * u, 0.07f * u};
    case Y: return {ax - 0.05f * u, ay - 0.20f * u, 0.07f * u};
    // (FIRST PERSON on the left, up and right of the stick: the right thumb stays on WEAPON while it draws)
    case Z: return {m + 0.50f * u, h - m - 0.40f * u, 0.068f * u};
    case L: return {m + 0.10f * u, 0.32f * u, 0.075f * u};
    case R: return {w - m - 0.10f * u, 0.32f * u, 0.075f * u};
    case Start: return {w * 0.5f, m + 0.06f * u, 0.06f * u};
    case Codec: return {w * 0.5f + 0.15f * u, m + 0.06f * u, 0.055f * u};
    case Pause: return {w * 0.5f - 0.15f * u, m + 0.06f * u, 0.055f * u};
    // (the top middle: the game's HUD sits at the corners - the LIFE bar, the radar)
    case SaveState: return {w * 0.5f - 0.30f * u, m + 0.06f * u, 0.05f * u};
    case LoadState: return {w * 0.5f + 0.30f * u, m + 0.06f * u, 0.05f * u};
    default: return {m + 0.05f * u, 0.16f * u, 0.045f * u};  // MenuBtn (under the LIFE bar)
    }
}

struct Finger {
    SDL_FingerID id;
    int ctl;         // a control, or -1 (a touch on nothing)
    float x, y;      // where it is (screen points)
    float cx, cy;    // Stick: where the stick's middle is (where the thumb landed)
    u64 downNs;      // when it went down (SAVE / LOAD: the hold)
    bool fired;      // SAVE / LOAD done
    bool applied = false;   // the game's controller has seen it (touchApply)
    bool floating = false;  // CStick: centered where the thumb landed (cx, cy), not at its place
    bool released = false;  // lifted before that: kept for one more poll, so a quick tap still presses
    float swipeY = 0.f;     // ITEMS / WEAPONS: where the last step of a slide was counted (0: not yet)
    float startY = 0.f;     // ... where the thumb went down
    int stepped = 0;        // ... the steps its slide made (for the session log)
};

#ifdef __ANDROID__
constexpr bool kPlatform = true;
#else
constexpr bool kPlatform = false;
#endif
bool s_init = false, s_forced = false, s_visible = false;
float s_w = 0.f, s_h = 0.f;  // screen size in ImGui's points (the last frame's)
std::vector<Finger> s_fingers;
Over s_over[kCtlCount];
std::string s_overFrom = "\x01";  // the touch_layout s_over was read from
Place s_place[kCtlCount];

bool enabled() { return (kPlatform || s_forced) && settings::get().touchControls; }

// touch_layout -> s_over (when it changed: a reset, another start)
void readLayout() {
    const std::string& text = settings::get().touchLayout;
    if (text == s_overFrom) return;
    s_overFrom = text;
    for (Over& o : s_over) o = {};
    size_t pos = 0;
    while (pos < text.size()) {
        const size_t end = std::min(text.find(';', pos), text.size());
        const std::string item = text.substr(pos, end - pos);
        pos = end + 1;
        const size_t eq = item.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = item.substr(0, eq);
        for (int i = 0; i < kCtlCount; i++) {
            if (key != kDefs[i].key) continue;
            float fx = 0, fy = 0, sc = 1;
            int hid = 0;
            const int n = sscanf(item.c_str() + eq + 1, "%f,%f,%f,%d", &fx, &fy, &sc, &hid);
            if (n >= 3 && std::isfinite(fx) && std::isfinite(fy) && std::isfinite(sc))
                s_over[i] = {true, std::clamp(fx, 0.f, 1.f), std::clamp(fy, 0.f, 1.f), std::clamp(sc, 0.4f, 2.5f), n >= 4 && hid != 0};
        }
    }
}

std::string writeLayout() {
    std::string out;
    char buf[96];
    for (int i = 0; i < kCtlCount; i++) {
        const Over& o = s_over[i];
        if (!o.moved) continue;
        snprintf(buf, sizeof buf, "%s%s=%.4f,%.4f,%.2f%s", out.empty() ? "" : ";", kDefs[i].key, o.fx, o.fy, o.scale,
                 o.hidden ? ",1" : "");
        out += buf;
    }
    return out;
}

// s_place for this screen: the default, the arrangement, the size setting
void placeAll() {
    readLayout();
    const float size = float(settings::get().touchSize) / 100.f;
    for (int i = 0; i < kCtlCount; i++) {
        Place p = defaultPlace(i, s_w, s_h);
        const Over& o = s_over[i];
        if (o.moved) {
            p.x = o.fx * s_w, p.y = o.fy * s_h, p.r *= o.scale;
            p.hidden = o.hidden;
        }
        p.r *= size;
        s_place[i] = p;
    }
}

// TOUCH CONTROLS > "Only the buttons that apply": what a moment of the game has no use for is left out
// - a cutscene: START (skip), PAUSE, SAVE / LOAD, the menu; the codec, the title and the game's menus:
// the stick, the d-pad, OK, BACK, START, the menu (and LOAD at the title); in play: every button.
// TOUCH CONTROLS > "First person: tap to stay in": FIRST PERSON (Z) held by a tap until the next tap, so
// the left thumb is free for the stick (aiming) and the right one for WEAPON; let go out of play
bool s_zLatched = false;

// TOUCH CONTROLS > "Slide for items and weapons": on ITEMS or WEAPONS a thumb slid up or down steps
// through the open window (a d-pad press per step, as on a controller), the stick thumb left where it is;
// a flick (a quick slide, then let go) opens the window, steps once and equips. A tap is as before.
int s_steps = 0;          // d-pad steps waiting: < 0 up, > 0 down
int s_pulse = 0;          // frames of the step being pressed (> 0) or of the gap after it (< 0)
int s_pulseDir = 0;
struct Flick { int ctl = -1, dir = 0, frames = 0; bool stepped = false; } s_flick;  // a flick still under way

float swipeStep() { return 0.05f * std::min(s_w, s_h); }

void afterLoadReset() {  // (savestate.cpp touchAfterLoad: a load - the view the state holds, not ours)
    if (s_zLatched) logf("input", "touch: FIRST PERSON off (a state was loaded)");
    s_zLatched = false;
    s_steps = s_pulse = 0;
    s_flick = {};
}

bool contextHides(int ctl) {
    if (!settings::get().touchContext) return false;  // (arranging the controls: drawn and hit "hidden too")
    if (gameInPlay() && !codecOpen()) return false;
    const bool scene = gameRunOn() && !gameInPlay();  // (a cutscene: not the title, not in play)
    switch (ctl) {
    case Start: case Pause: case MenuBtn: return false;
    case SaveState: return !scene && !gameInPlay();  // (no save state before the title screen is over)
    case LoadState: return false;
    case Stick: case DPad: case A: case B: return scene;
    default: return true;  // C-stick, X, Y, Z, L, R, CODEC
    }
}

int hit(float x, float y, bool hiddenToo = false) {
    int best = -1;
    float bestD = 1e9f;
    for (int i = CStick; i < kCtlCount; i++) {
        const Place& c = s_place[i];
        if ((c.hidden || contextHides(i)) && !hiddenToo) continue;
        const float d = std::hypot(x - c.x, y - c.y);
        if (d <= c.r * 1.25f && d / c.r < bestD) best = i, bestD = d / c.r;
    }
    return best;
}

// the d-pad's buttons for a finger at x, y: eight ways (a diagonal holds two), none near the middle
u16 dpadBits(const Place& c, float x, float y) {
    const float dx = x - c.x, dy = y - c.y;
    if (std::hypot(dx, dy) <= c.r * 0.25f) return 0;
    constexpr float kPi = 3.14159265f;
    const float a = std::atan2(-dy, dx);  // 0 right, up positive
    auto near = [&](float dir) { return std::abs(std::remainder(a - dir, 2.f * kPi)) < kPi * 3.f / 8.f; };
    u16 b = 0;
    if (near(0.f)) b |= PAD_BUTTON_RIGHT;
    if (near(kPi * 0.5f)) b |= PAD_BUTTON_UP;
    if (near(kPi)) b |= PAD_BUTTON_LEFT;
    if (near(-kPi * 0.5f)) b |= PAD_BUTTON_DOWN;
    return b;
}

// the floating stick: a touch on no button within this reach of where the stick rests
bool inStickZone(float x, float y) {
    const Place& s = s_place[Stick];
    return !s.hidden && std::hypot(x - s.x, y - s.y) <= s.r * 2.6f;
}

void screenSize() {
    if (s_w > 0.f) return;
    int w = 0, h = 0;
    if (SDL_Window* win = aurora_get_window()) SDL_GetWindowSize(win, &w, &h);
    s_w = float(w), s_h = float(h);
}

void initOnce() {
    if (s_init) return;
    s_init = true;
    s_forced = envFlag("R2_TOUCH");
    s_visible = kPlatform || s_forced;  // until a controller is used
}

// --- Arrange controls ---------------------------------------------------------------------------
// Every control drawn over a darkened picture; a finger drags one, and the selected one gets the
// bar's SMALLER / BIGGER / HIDE (SHOW); RESET ALL brings the default back, DONE (or the back key)
// keeps it in touch_layout. The game gets no touches meanwhile.
enum Tool { ToolSmaller, ToolBigger, ToolHide, ToolReset, ToolDone, kToolCount };
const char* const kToolNames[kToolCount] = {"SMALLER", "BIGGER", "HIDE", "RESET ALL", "DONE"};
bool s_editing = false;
int s_editSel = -1;
struct EditDrag {
    SDL_FingerID id = 0;
    bool down = false;
    int ctl = -1, tool = -1;  // what the finger went down on
    float dx = 0.f, dy = 0.f;  // the control's middle from the finger
};
EditDrag s_drag;

ImRect toolRect(int t) {
    const float u = std::min(s_w, s_h), bw = 0.26f * u, bh = 0.085f * u, gap = 0.025f * u;
    const float total = kToolCount * bw + (kToolCount - 1) * gap, x0 = (s_w - total) * 0.5f, y0 = s_h * 0.5f - bh * 0.5f;
    const float x = x0 + t * (bw + gap);
    return ImRect(x, y0, x + bw, y0 + bh);
}

void editFinish() {
    s_editing = false;
    s_editSel = -1;
    s_drag = {};
    settings::Settings& st = settings::get();
    st.touchLayout = writeLayout();
    s_overFrom = st.touchLayout;
    settings::save();
    int moved = 0;
    for (const Over& o : s_over) moved += o.moved;
    logf("input", "touch: the on-screen controls arranged (%d of %d changed)", moved, int(kCtlCount));
    toast(moved ? "TOUCH CONTROLS ARRANGED" : "TOUCH CONTROLS: THE DEFAULT LAYOUT");
}

// one finger arranges (others are ignored)
void editTouch(const SDL_Event& e, float x, float y) {
    const SDL_FingerID id = e.tfinger.fingerID;
    switch (e.type) {
    case SDL_EVENT_FINGER_DOWN: {
        if (s_drag.down) return;
        s_drag = {id, true, -1, -1, 0.f, 0.f};
        for (int t = 0; t < kToolCount; t++)
            if (toolRect(t).Contains(ImVec2(x, y))) s_drag.tool = t;
        if (s_drag.tool >= 0) return;
        int c = hit(x, y, true);
        if (c < 0 && std::hypot(x - s_place[Stick].x, y - s_place[Stick].y) <= s_place[Stick].r) c = Stick;
        s_editSel = c;
        if (c >= 0) {
            s_drag.ctl = c;
            s_drag.dx = s_place[c].x - x, s_drag.dy = s_place[c].y - y;
        }
        return;
    }
    case SDL_EVENT_FINGER_MOTION:
        if (!s_drag.down || id != s_drag.id || s_drag.ctl < 0) return;
        {
            Over& o = s_over[s_drag.ctl];
            if (!o.moved) o = {true, 0.f, 0.f, 1.f, s_place[s_drag.ctl].hidden};
            o.fx = std::clamp((x + s_drag.dx) / s_w, 0.f, 1.f);
            o.fy = std::clamp((y + s_drag.dy) / s_h, 0.f, 1.f);
        }
        return;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: {
        if (!s_drag.down || id != s_drag.id) return;
        const int tool = s_drag.tool;
        s_drag = {};
        if (e.type != SDL_EVENT_FINGER_UP || tool < 0 || !toolRect(tool).Contains(ImVec2(x, y))) return;
        if (tool == ToolDone) {
            editFinish();
            return;
        }
        if (tool == ToolReset) {
            for (Over& o : s_over) o = {};
            s_editSel = -1;
            return;
        }
        if (s_editSel < 0) return;
        Over& o = s_over[s_editSel];
        if (!o.moved) o = {true, s_place[s_editSel].x / s_w, s_place[s_editSel].y / s_h, 1.f, false};
        if (tool == ToolSmaller) o.scale = std::max(0.4f, o.scale - 0.1f);
        if (tool == ToolBigger) o.scale = std::min(2.5f, o.scale + 0.1f);
        if (tool == ToolHide && s_editSel != MenuBtn) o.hidden = !o.hidden;  // (the menu button stays)
        return;
    }
    default:
        return;
    }
}

// --- touches in the menus (the launcher too) -------------------------------------------------
// Aurora keeps SDL from turning touches into mouse events (it tells the two apart), and ImGui's
// SDL backend knows touches only as those: on a phone the launcher and the menu took no tap at
// all (issues #6, #11). While a menu is open, one finger is ImGui's mouse, marked as a touch
// screen: a tap clicks where it lands, a sideways drag stays a press (the sliders), and a drag
// up or down past kScrollStart scrolls the page with the finger instead (the press is moved off
// the screen before it is let go, so nothing is clicked). Any platform: a Windows touch screen
// had the same problem.
struct MenuFinger {
    SDL_FingerID id = 0;
    bool down = false, scrolling = false;
    float x0 = 0.f, y0 = 0.f, y = 0.f;
};
MenuFinger s_menuFinger;
constexpr float kScrollStart = 0.025f;  // of the screen's height
int s_menuTaps = 0, s_menuScrolls = 0;  // logged: the first few of each

void menuTouch(const SDL_Event& e, float x, float y) {
    if (!ImGui::GetCurrentContext()) return;
    ImGuiIO& io = ImGui::GetIO();
    MenuFinger& f = s_menuFinger;
    const SDL_FingerID id = e.tfinger.fingerID;
    auto pointer = [&](float px, float py) {
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        io.AddMousePosEvent(px, py);
    };
    switch (e.type) {
    case SDL_EVENT_FINGER_DOWN:
        if (f.down) return;  // a second finger: not a mouse
        f = {id, true, false, x, y, y};
        pointer(x, y);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        return;
    case SDL_EVENT_FINGER_MOTION:
        if (!f.down || id != f.id) return;
        if (!f.scrolling && std::abs(y - f.y0) > kScrollStart * s_h && std::abs(y - f.y0) > std::abs(x - f.x0)) {
            f.scrolling = true;
            pointer(-FLT_MAX, -FLT_MAX);  // (off everything: letting go clicks nothing)
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            if (s_menuScrolls++ < 5) logf("input", "touch: the menu scrolled by a drag");
        }
        if (f.scrolling) {
            menuTouchScroll(y - f.y);
            f.y = y;
        } else {
            pointer(x, y);
        }
        return;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (!f.down || id != f.id) return;
        if (!f.scrolling) {
            const bool tap = e.type == SDL_EVENT_FINGER_UP;
            if (tap) pointer(x, y);
            else pointer(-FLT_MAX, -FLT_MAX);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            pointer(-FLT_MAX, -FLT_MAX);  // (the next frame: no row stays lit under a lifted finger)
            if (tap && s_menuTaps++ < 20) logf("input", "touch: tap in the menu at %.0f%% %.0f%%", 100.f * x / s_w, 100.f * y / s_h);
        }
        f = {};
        return;
    default:
        return;
    }
}

// --- R2_TOUCH_SCRIPT (automated runs): fingers on the screen without one --------------------
// "<seconds>:tap:<x>:<y>,<seconds>:hold:<x>:<y>:<seconds held>,<seconds>:drag:<x0>:<y0>:<x1>:<y1>:
// <seconds>,<seconds>:quick:<x>:<y>" (quick: down and up at once, a tap shorter than a frame) - positions as fractions of the window (0..1), times from the first poll. Each step
// is a finger of its own (several can be down at once). Pushed as SDL's finger events, so they
// take the path a phone's do.
struct ScriptTouch {
    double at = 0, len = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int phase = 0;  // 0 not yet, 1 down, 2 done
};
std::vector<ScriptTouch> s_script;

void scriptParse() {
    const char* s = getenv("R2_TOUCH_SCRIPT");
    if (!s) return;
    std::string all(s);
    size_t pos = 0;
    while (pos < all.size()) {
        const size_t end = std::min(all.find(',', pos), all.size());
        const std::string item = all.substr(pos, end - pos);
        pos = end + 1;
        std::vector<std::string> f;
        for (size_t a = 0; a <= item.size();) {
            const size_t b = std::min(item.find(':', a), item.size());
            f.push_back(item.substr(a, b - a));
            a = b + 1;
        }
        auto num = [&](size_t i) { return i < f.size() ? float(atof(f[i].c_str())) : 0.f; };
        ScriptTouch t;
        t.at = num(0);
        if (f.size() >= 4 && f[1] == "tap") t = {t.at, 0.1, num(2), num(3), num(2), num(3)};
        else if (f.size() >= 4 && f[1] == "quick") t = {t.at, -1.0, num(2), num(3), num(2), num(3)};
        else if (f.size() >= 5 && f[1] == "hold") t = {t.at, num(4), num(2), num(3), num(2), num(3)};
        else if (f.size() >= 7 && f[1] == "drag") t = {t.at, num(6), num(2), num(3), num(4), num(5)};
        else continue;
        s_script.push_back(t);
    }
    logf("input", "%zu scripted touches", s_script.size());
}

void pushFinger(Uint32 type, size_t finger, float x, float y) {
    SDL_Event e{};
    e.type = type;
    e.tfinger.touchID = 1;
    e.tfinger.fingerID = SDL_FingerID(finger + 1);
    e.tfinger.x = x, e.tfinger.y = y;
    e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.f : 1.f;
    if (SDL_Window* w = aurora_get_window()) e.tfinger.windowID = SDL_GetWindowID(w);
    SDL_PushEvent(&e);
}

// --- drawing ------------------------------------------------------------------------------------
ImU32 withAlpha(ImU32 c, float a) { return (c & 0x00FFFFFF) | (ImU32(std::clamp(a, 0.f, 255.f)) << 24); }

void drawLabel(ImDrawList* dl, ImFont* font, float cx, float cy, float r, const char* s, ImU32 col) {
    if (!*s) return;
    float size = r * 0.42f;
    ImVec2 ts = font->CalcTextSizeA(size, 1e9f, 0.f, s);
    if (ts.x > r * 1.6f) {  // a long word: smaller to fit
        size *= r * 1.6f / ts.x;
        ts = font->CalcTextSizeA(size, 1e9f, 0.f, s);
    }
    // each line centered
    float y = cy - ts.y * 0.5f;
    const char* line = s;
    while (*line) {
        const char* end = line;
        while (*end && *end != '\n') end++;
        const ImVec2 ls = font->CalcTextSizeA(size, 1e9f, 0.f, line, end);
        dl->AddText(font, size, ImVec2(cx - ls.x * 0.5f, y), col, line, end);
        y += ls.y;
        line = *end ? end + 1 : end;
    }
}

}  // namespace

bool touchEditing() { return s_editing; }
bool touchShown() { return s_editing || (enabled() && s_visible && !menuOpen()); }

void touchEditStart() {
    initOnce();
    screenSize();
    placeAll();
    s_editing = true;
    s_editSel = -1;
    s_drag = {};
    s_fingers.clear();
    logf("input", "touch: arranging the on-screen controls");
}

void touchLayoutReset() {
    settings::get().touchLayout.clear();
    settings::save();
    readLayout();
    logf("input", "touch: the on-screen controls' default layout");
}

void touchScriptTick() {
    static bool init = false;
    static u64 t0 = 0;
    if (!init) {
        init = true;
#ifdef __ANDROID__
        // (Android: R2_* variables reach only a debuggable test build, through the launch intent's
        // extras - TwinSnakesRecompActivity.testEnvironment - so a script given is a test run's)
        scriptParse();
#else
        if (envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS")) scriptParse();  // (test runs only)
#endif
        t0 = SDL_GetTicksNS();
    }
    if (s_script.empty()) return;
    const double t = double(SDL_GetTicksNS() - t0) * 1e-9;  // (the host's clock: the launcher runs no guest time)
    for (size_t i = 0; i < s_script.size(); i++) {
        ScriptTouch& s = s_script[i];
        if (s.phase == 2 || t < s.at) continue;
        const double k = s.len > 0 ? std::clamp((t - s.at) / s.len, 0.0, 1.0) : 1.0;
        const float x = s.x0 + float(k) * (s.x1 - s.x0), y = s.y0 + float(k) * (s.y1 - s.y0);
        if (s.phase == 0 && s.len < 0) {  // quick: both in one go
            pushFinger(SDL_EVENT_FINGER_DOWN, i, s.x0, s.y0);
            pushFinger(SDL_EVENT_FINGER_UP, i, s.x0, s.y0);
            s.phase = 2;
        } else if (s.phase == 0) {
            pushFinger(SDL_EVENT_FINGER_DOWN, i, s.x0, s.y0);
            s.phase = 1;
        } else if (k < 1.0) {
            pushFinger(SDL_EVENT_FINGER_MOTION, i, x, y);
        } else {
            pushFinger(SDL_EVENT_FINGER_MOTION, i, s.x1, s.y1);
            pushFinger(SDL_EVENT_FINGER_UP, i, s.x1, s.y1);
            s.phase = 2;
        }
    }
}

void touchEvent(const void* p) {
    initOnce();
    const SDL_Event& e = *static_cast<const SDL_Event*>(p);
    const bool finger = e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION ||
                        e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED;
    if (s_editing) {
        if (e.type == SDL_EVENT_KEY_DOWN && (e.key.key == SDLK_AC_BACK || e.key.key == SDLK_ESCAPE)) editFinish();
        if (finger) {
            screenSize();
            placeAll();
            editTouch(e, e.tfinger.x * s_w, e.tfinger.y * s_h);
        }
        return;
    }
    if (finger && menuOpen()) {  // any platform: the menus take touches as clicks
        s_fingers.clear();
        screenSize();
        menuTouch(e, e.tfinger.x * s_w, e.tfinger.y * s_h);
        return;
    }
    if (finger && s_menuFinger.down) s_menuFinger = {};  // (the menu closed under the finger)
    if (!enabled()) return;
    switch (e.type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!s_forced) s_visible = false, s_fingers.clear();
        return;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (!s_forced && std::abs(e.gaxis.value) > 20000) s_visible = false, s_fingers.clear();
        return;
    case SDL_EVENT_KEY_DOWN:
        if (!s_forced && e.key.key != SDLK_AC_BACK) s_visible = false, s_fingers.clear();
        return;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        break;
    default:
        return;
    }
    screenSize();
    placeAll();
    const SDL_TouchFingerEvent& t = e.tfinger;
    const float x = t.x * s_w, y = t.y * s_h;
    auto it = std::find_if(s_fingers.begin(), s_fingers.end(), [&](const Finger& f) { return f.id == t.fingerID; });
    if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
        if (it == s_fingers.end()) return;
        if (e.type == SDL_EVENT_FINGER_UP && (it->ctl == L || it->ctl == R) && settings::get().touchSwipe) {
            const float dy = y - it->startY;
            const double held = double(SDL_GetTicksNS() - it->downNs) * 1e-9;
            if (it->stepped)
                logf("input", "touch: %s slid %d step%s %s", it->ctl == L ? "ITEMS" : "WEAPONS", std::abs(it->stepped),
                     std::abs(it->stepped) == 1 ? "" : "s", it->stepped < 0 ? "up" : "down");
            if (std::fabs(dy) >= swipeStep() * 1.5f && held < 0.35 && it->swipeY == 0.f) {  // a flick, not a slide
                s_flick = {it->ctl, dy < 0 ? -1 : 1, 0, false};
                logf("input", "touch: %s flicked %s", it->ctl == L ? "ITEMS" : "WEAPONS", dy < 0 ? "up" : "down");
            }
        }
        // a tap shorter than a frame: the game reads the controller once a frame and would miss it
        if (e.type == SDL_EVENT_FINGER_UP && !it->applied && it->ctl >= DPad && it->ctl <= Start) it->released = true;
        else s_fingers.erase(it);
        return;
    }
    if (e.type == SDL_EVENT_FINGER_DOWN) {
        if (!s_visible) logf("input", "touch: on-screen controls shown");
        s_visible = true;
        Finger f{t.fingerID, hit(x, y), x, y, 0.f, 0.f, SDL_GetTicksNS(), false};
        f.startY = y;
        switch (f.ctl) {
        case MenuBtn: {  // the menu, as the back button: menuEvent's own path
            SDL_Event k{};
            k.type = SDL_EVENT_KEY_DOWN;
            k.key.key = SDLK_AC_BACK;
            menuEvent(&k);
            s_fingers.clear();
            return;
        }
        case Codec: input::codecPress(); break;
        case Z:
            if (settings::get().touchFpToggle) {
                s_zLatched = !s_zLatched;
                logf("input", "touch: FIRST PERSON %s", s_zLatched ? "on (tap again to leave)" : "off");
                return;
            }
            break;
        case Pause:  // the whole game held (its own pause screen: START)
            logf("input", "touch: PAUSE");
            requestPause();
            s_fingers.clear();
            return;
        default: break;
        }
        // a touch on no button: the stick where the thumb landed - with touch_halves the left half of the
        // screen the stick, the right half the C-stick (issue #27), else near the stick's place
        const bool halves = settings::get().touchHalves;
        if (f.ctl < 0 && (halves ? x < s_w * 0.5f : inStickZone(x, y))) {
            const float r = s_place[Stick].r;
            f.ctl = Stick;
            f.cx = std::clamp(x, r * 0.6f, s_w - r * 0.6f);
            f.cy = std::clamp(y, r * 0.6f, s_h - r * 0.6f);
        } else if (f.ctl < 0 && halves && !s_place[CStick].hidden) {
            const float r = std::max(s_place[CStick].r, s_place[Stick].r * 0.7f);
            f.ctl = CStick;
            f.floating = true;
            f.cx = std::clamp(x, r * 0.6f, s_w - r * 0.6f);
            f.cy = std::clamp(y, r * 0.6f, s_h - r * 0.6f);
        }
        if (it != s_fingers.end()) *it = f;
        else s_fingers.push_back(f);
        return;
    }
    if (it == s_fingers.end()) return;  // motion
    it->x = x, it->y = y;
    if ((it->ctl == L || it->ctl == R) && settings::get().touchSwipe) {
        // steps once the window is open (the game ignores the d-pad while it opens)
        bool opening = false;
        const int side = hudWindowSide(&opening);
        if (side != 0 && !opening) {
            // (the windows are lists from top to bottom: a thumb slid up steps up, down steps down)
            if (it->swipeY == 0.f) it->swipeY = it->startY;
            const float step = swipeStep();
            while (y - it->swipeY >= step) s_steps++, it->stepped++, it->swipeY += step;
            while (it->swipeY - y >= step) s_steps--, it->stepped--, it->swipeY -= step;
        }
        return;  // (a slide stays on ITEMS / WEAPONS)
    }
    if (it->ctl >= A && it->ctl <= R) {  // a thumb slides from one of the game's buttons to the next
        const int now = hit(x, y);
        if (now < 0 || (now >= A && now <= R)) it->ctl = now;
    }
}

bool touchApply(void* padStatus) {
    if (!enabled() || !s_visible || s_editing || menuOpen()) return false;
    auto& st = *static_cast<PADStatus*>(padStatus);
    st.err = PAD_ERR_NONE;  // (the game asks for a controller on port 1 otherwise)
    screenSize();
    placeAll();
    const u64 now = SDL_GetTicksNS();
    for (Finger& f : s_fingers) {
        if (f.ctl < 0 || f.ctl >= kCtlCount) continue;
        const Place& c = s_place[f.ctl];
        if (f.ctl == Stick) {
            float dx = (f.x - f.cx) / c.r, dy = (f.y - f.cy) / c.r;
            const float len = std::hypot(dx, dy);
            if (len > 1.f) dx /= len, dy /= len;
            st.stickX = s8(std::lround(dx * 127.f));
            st.stickY = s8(std::lround(-dy * 127.f));
        } else if (f.ctl == CStick) {
            // (floating: as big as the stick's ring, near enough, so a thumb's swipe turns it fully)
            const float r = f.floating ? std::max(c.r, s_place[Stick].r * 0.7f) : c.r;
            float dx = (f.x - (f.floating ? f.cx : c.x)) / r, dy = (f.y - (f.floating ? f.cy : c.y)) / r;
            const float len = std::hypot(dx, dy);
            if (len > 1.f) dx /= len, dy /= len;
            st.substickX = s8(std::lround(dx * 127.f));
            st.substickY = s8(std::lround(-dy * 127.f));
        } else if (f.ctl == DPad) {
            st.button |= dpadBits(c, f.x, f.y);
        } else if (f.ctl == SaveState || f.ctl == LoadState) {
            if (!f.fired && double(now - f.downNs) * 1e-9 >= kHoldSeconds) {
                f.fired = true;
                logf("input", "touch: %s held", f.ctl == SaveState ? "SAVE" : "LOAD");
                hotkeys::run(f.ctl == SaveState ? settings::HkSaveState : settings::HkLoadState);
            }
        } else {
            st.button |= kDefs[f.ctl].bits;
            if (f.ctl == L) st.triggerLeft = 255;
            if (f.ctl == R) st.triggerRight = 255;
        }
    }
    if (s_zLatched && (!gameInPlay() || codecOpen() || gamePaused() || !settings::get().touchFpToggle)) {
        s_zLatched = false;
        logf("input", "touch: FIRST PERSON off (out of play)");
    }
    if (s_zLatched) st.button |= kDefs[Z].bits;
    // a flick: its button held until its window is open, one step, then let go (the game equips)
    if (s_flick.ctl >= 0) {
        bool opening = false;
        const int side = hudWindowSide(&opening);
        st.button |= kDefs[s_flick.ctl].bits;
        if (s_flick.ctl == L) st.triggerLeft = 255;
        else st.triggerRight = 255;
        if (!s_flick.stepped && side != 0 && !opening) s_steps += s_flick.dir, s_flick.stepped = true;
        if ((s_flick.stepped && s_steps == 0 && s_pulse == 0) || ++s_flick.frames > 90 || !gameInPlay()) s_flick = {};
    }
    // the waiting steps as d-pad presses: 2 frames pressed, 2 released (the game counts each press)
    if (s_pulse == 0 && s_steps != 0) {
        s_pulseDir = s_steps < 0 ? -1 : 1;
        s_steps -= s_pulseDir;
        s_pulse = 2;
    }
    if (s_pulse > 0) {
        st.button |= s_pulseDir < 0 ? PAD_BUTTON_UP : PAD_BUTTON_DOWN;
        if (--s_pulse == 0) s_pulse = -2;
    } else if (s_pulse < 0) {
        ++s_pulse;
    }
    for (Finger& f : s_fingers) f.applied = true;
    s_fingers.erase(std::remove_if(s_fingers.begin(), s_fingers.end(), [](const Finger& f) { return f.released; }), s_fingers.end());
    return true;
}

void touchDraw() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx || !ctx->WithinFrameScope) return;
    initOnce();
    const ImGuiIO& io = ImGui::GetIO();
    s_w = io.DisplaySize.x, s_h = io.DisplaySize.y;
    if (s_w <= 0.f || menuOpen()) return;
    if (!s_editing && (!enabled() || !s_visible)) return;
    placeAll();
    bool down[kCtlCount] = {};
    float hold[kCtlCount] = {};
    const Finger* stick = nullptr;
    const u64 now = SDL_GetTicksNS();
    for (const Finger& f : s_fingers) {
        if (f.ctl < 0 || f.ctl >= kCtlCount) continue;
        down[f.ctl] = true;
        if (f.ctl == Stick) stick = &f;
        if (f.ctl == SaveState || f.ctl == LoadState)
            hold[f.ctl] = f.fired ? 1.f : std::min(1.f, float(double(now - f.downNs) * 1e-9) / kHoldSeconds);
    }
    if (s_zLatched) down[Z] = true;  // (lit while it holds)
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font = static_cast<ImFont*>(menuFontHandle());
    if (!font) font = ImGui::GetFont();
    const float o = s_editing ? 1.f : float(settings::get().touchOpacity) / 100.f;
    const bool inPlay = gameInPlay() && !codecOpen() && !gamePaused();
    if (s_editing) dl->AddRectFilled(ImVec2(0, 0), ImVec2(s_w, s_h), IM_COL32(0, 0, 0, 140));
    auto disc = [&](const Place& c, bool pressed, bool selected) {
        const float a = c.hidden ? 0.3f : 1.f;
        dl->AddCircleFilled(ImVec2(c.x, c.y), c.r, withAlpha(pressed ? kCyan : kFill, (pressed ? 120.f : 150.f) * o * a), 40);
        dl->AddCircle(ImVec2(c.x, c.y), c.r, withAlpha(selected ? kCyan : kGreen, (pressed || selected ? 255.f : 170.f) * o * a), 40,
                      std::max(1.5f, c.r * (selected ? 0.08f : 0.045f)));
        if (!pressed) dl->AddCircle(ImVec2(c.x, c.y), c.r * 0.82f, withAlpha(kGreen, 40.f * o * a), 40, 1.f);
    };
    {
        // (the session log: which set of buttons is up - "Only the buttons that apply")
        static const char* last = nullptr;
        const char* now = !settings::get().touchContext ? "all (the setting off)"
                          : gameInPlay() && !codecOpen()  ? "play"
                          : gameRunOn() && !gameInPlay()  ? "a cutscene"
                                                          : "the codec or a menu";
        if (now != last) {
            last = now;
            logf("input", "touch: buttons for %s", now);
        }
    }
    for (int i = 0; i < kCtlCount; i++) {
        const Place& c = s_place[i];
        if ((c.hidden || contextHides(i)) && !s_editing) continue;
        const bool sel = s_editing && s_editSel == i;
        const float a = c.hidden ? 0.3f : 1.f;
        const ImU32 textCol = withAlpha(kText, 230.f * o * a);
        if (i == Stick) {  // its ring where it is held (else at rest), the knob under the thumb
            const float cx = stick ? stick->cx : c.x, cy = stick ? stick->cy : c.y;
            Place ring = c;
            ring.x = cx, ring.y = cy;
            disc(ring, false, sel);
            float kx = cx, ky = cy;
            if (stick) {
                float dx = stick->x - cx, dy = stick->y - cy;
                const float len = std::hypot(dx, dy);
                if (len > c.r) dx *= c.r / len, dy *= c.r / len;
                kx += dx, ky += dy;
            }
            dl->AddCircleFilled(ImVec2(kx, ky), c.r * 0.44f, withAlpha(stick ? kCyan : kGreen, (stick ? 170.f : 90.f) * o * a), 32);
            continue;
        }
        // the C-stick: at its place, or its ring where the thumb landed (floating)
        const Finger* cfloat = nullptr;
        if (i == CStick)
            for (const Finger& f : s_fingers)
                if (f.ctl == CStick && f.floating) cfloat = &f;
        Place cp = c;
        if (cfloat) cp.x = cfloat->cx, cp.y = cfloat->cy, cp.r = std::max(c.r, s_place[Stick].r * 0.7f);
        disc(cp, down[i], sel);
        if (i == CStick) {
            float kx = cp.x, ky = cp.y;
            for (const Finger& f : s_fingers)
                if (f.ctl == CStick) {
                    float dx = f.x - cp.x, dy = f.y - cp.y;
                    const float len = std::hypot(dx, dy);
                    if (len > cp.r) dx *= cp.r / len, dy *= cp.r / len;
                    kx += dx, ky += dy;
                }
            dl->AddCircleFilled(ImVec2(kx, ky), cp.r * 0.42f, withAlpha(down[i] ? kCyan : kGreen, (down[i] ? 170.f : 80.f) * o * a), 24);
            drawLabel(dl, font, kx, ky, cp.r * 0.9f, "C", textCol);
        } else if (i == DPad) {  // four arrows; the held ones lit
            u16 held = 0;
            for (const Finger& f : s_fingers)
                if (f.ctl == DPad) held |= dpadBits(c, f.x, f.y);
            const float s = c.r * 0.22f, d = c.r * 0.58f;
            const struct { float dx, dy; u16 bit; } arrows[] = {{0, -1, PAD_BUTTON_UP}, {0, 1, PAD_BUTTON_DOWN}, {-1, 0, PAD_BUTTON_LEFT}, {1, 0, PAD_BUTTON_RIGHT}};
            for (const auto& ar : arrows) {
                const ImVec2 tip(c.x + ar.dx * (d + s), c.y + ar.dy * (d + s));
                const ImVec2 base(c.x + ar.dx * (d - s * 0.6f), c.y + ar.dy * (d - s * 0.6f));
                const ImVec2 side(-ar.dy * s, ar.dx * s);
                dl->AddTriangleFilled(tip, ImVec2(base.x + side.x, base.y + side.y), ImVec2(base.x - side.x, base.y - side.y),
                                      withAlpha((held & ar.bit) ? kCyan : kGreen, ((held & ar.bit) ? 255.f : 200.f) * o * a));
            }
        } else if (i == MenuBtn) {  // three lines
            for (int k = -1; k <= 1; k++)
                dl->AddLine(ImVec2(c.x - c.r * 0.45f, c.y + k * c.r * 0.35f), ImVec2(c.x + c.r * 0.45f, c.y + k * c.r * 0.35f),
                            withAlpha(kGreen, 230.f * o * a), std::max(1.5f, c.r * 0.1f));
        } else {
            drawLabel(dl, font, c.x, c.y, c.r, inPlay ? kDefs[i].play : kDefs[i].other, textCol);
            if (hold[i] > 0.f) {  // SAVE / LOAD: the hold filling the rim
                dl->PathArcTo(ImVec2(c.x, c.y), c.r * 1.12f, -1.5708f, -1.5708f + 6.2832f * hold[i], 40);
                dl->PathStroke(withAlpha(i == LoadState ? kRed : kCyan, 255.f), 0, std::max(2.f, c.r * 0.1f));
            }
        }
        if (c.hidden && s_editing)  // hidden: crossed out
            dl->AddLine(ImVec2(c.x - c.r * 0.7f, c.y - c.r * 0.7f), ImVec2(c.x + c.r * 0.7f, c.y + c.r * 0.7f), withAlpha(kRed, 200.f), 3.f);
    }
    if (!s_editing) return;
    // the bar: what is selected, the tools
    const float u = std::min(s_w, s_h);
    const char* title = s_editSel >= 0 ? kDefs[s_editSel].name : "ARRANGE CONTROLS: DRAG ONE TO MOVE IT, TAP ONE TO SIZE OR HIDE IT";
    {
        const float size = 0.05f * u;
        const ImVec2 ts = font->CalcTextSizeA(size, 1e9f, 0.f, title);
        dl->AddText(font, size, ImVec2((s_w - ts.x) * 0.5f, s_h * 0.5f - 0.11f * u), kGreen, title);
    }
    for (int t = 0; t < kToolCount; t++) {
        const ImRect r = toolRect(t);
        const bool usable = t >= ToolReset || (s_editSel >= 0 && (t != ToolHide || s_editSel != MenuBtn));
        const bool pressed = s_drag.down && s_drag.tool == t;
        dl->AddRectFilled(r.Min, r.Max, withAlpha(pressed ? kCyan : kFill, pressed ? 200.f : 235.f), 3.f);
        dl->AddRect(r.Min, r.Max, withAlpha(t == ToolDone ? kCyan : kGreen, usable ? 255.f : 80.f), 3.f, 0, 2.f);
        const char* name = t == ToolHide && s_editSel >= 0 && s_place[s_editSel].hidden ? "SHOW" : kToolNames[t];
        const float size = 0.042f * u;
        const ImVec2 ts = font->CalcTextSizeA(size, 1e9f, 0.f, name);
        dl->AddText(font, size, ImVec2((r.Min.x + r.Max.x - ts.x) * 0.5f, (r.Min.y + r.Max.y - ts.y) * 0.5f),
                    withAlpha(kText, usable ? 255.f : 90.f), name);
    }
}

}  // namespace rt::gfx

namespace rt {
void touchAfterLoad() { gfx::afterLoadReset(); }
}  // namespace rt
