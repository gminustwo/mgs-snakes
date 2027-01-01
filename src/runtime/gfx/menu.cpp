// In-game settings menu: Dear ImGui (through Aurora), drawn over the game's frame. F1 or the
// controller's Back/Select button (the GameCube pad has none, so the game never sees it) opens
// and closes it - Back when it is let go without another button pressed meanwhile, since Back
// also starts the save state hotkeys (Back + RB); Escape or the controller's B closes it. While
// it is open the game sees idle controllers (input.cpp, which also keeps buttons held when it
// closes from the game).
//
// It fills the screen (2026-12-30; a panel in its middle before): the tabs in a bar across the top
// between LB / RB (Q / E, Tab), which switch them, the page under it, the buttons in a bar at the
// bottom. A page is a list of rows, a plate each: its label at the left, its value in the column at
// the right. Beside the list a panel tells what the selected row does (a narrow window: a box under
// the list); on CHARACTERS the picture stands there. The d-pad or the left stick (arrow keys) moves
// through the rows and left / right changes the selected value; A (Enter) toggles or picks, X
// (Delete) clears a binding. The mouse works everywhere too.
//
// The look: a tactical terminal in the spirit of the series (an original design, nothing drawn
// from the game): green phosphor type and frame lines on near-black with scanlines, the selected
// value in inverse video, alert red for the active tab, markers and the status lamp, a cyan marker
// on the selected row, a radar grid with a slow sweep behind it all, Bahnschrift (Windows'
// DIN-style face) for type. The palette's names stayed from Red Two (kGold is the primary
// green, kAmber the selection cyan, kHolo the secondary green) so its drawing code carries over.
#include "../coop.h"
#include "../coop_net.h"
#include "gx_bridge.h"
#include "dlss.h"
#include "hdr_layer.h"

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>
#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <aurora/input.hpp>
#include <aurora/pad.hpp>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <atomic>
#include <climits>
#include <iterator>
#include <type_traits>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <filesystem>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifdef __ANDROID__
#include <unistd.h>  // (close: a picked document that was not taken)
#endif

#include "../hotkeys.h"
#include "../hw/gx_fifo.h"  // (padState: the input display)
#include "../hw/musyx_dsp.h"
#include "../file_mods.h"
#include "../mod_store.h"
#include "../mods.h"
#include "../achievements.h"
#include "../characters.h"
#include "../cpu_speed.h"
#include "../discord.h"
#include "../update.h"
#include "../sysinfo.h"
#include "../gyro.h"
#include "../runtime.h"
#include "../recomp_saves_sync.h"
#include "../save_sync.h"
#include "../savestate.h"
#include "../cheat_list.h"
#include "../settings.h"

namespace rt::gfx {
namespace {

// ---------------------------------------------------------------------------------------
// theme
// ---------------------------------------------------------------------------------------
constexpr ImU32 kGold = IM_COL32(150, 255, 180, 255);   // primary: green phosphor (titles, values)
constexpr ImU32 kAmber = IM_COL32(110, 220, 210, 255);  // selection: cyan (the selected row's marker, ON)
constexpr ImU32 kHolo = IM_COL32(70, 200, 125, 255);    // secondary green (subtitles, hover)
constexpr ImU32 kAlert = IM_COL32(196, 30, 36, 255);    // alert red (active tab, markers, status lamp)
constexpr ImU32 kText = IM_COL32(214, 232, 220, 255);
constexpr ImU32 kDim = IM_COL32(112, 146, 124, 255);
constexpr ImU32 kPanelTop = IM_COL32(8, 18, 12, 240);
constexpr ImU32 kPanelBottom = IM_COL32(2, 6, 4, 248);
constexpr ImU32 kFrame = IM_COL32(10, 26, 17, 235);
constexpr ImU32 kInk = IM_COL32(3, 20, 11, 255);        // type on the selected value (inverse video)
constexpr ImU32 kRow = IM_COL32(11, 38, 24, 205);       // a row's plate, and its value's part
constexpr ImU32 kCell = IM_COL32(3, 15, 9, 215);
constexpr ImU32 kTrack = IM_COL32(24, 60, 40, 255);     // the empty part of a bar

ImU32 alpha(ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | (ImU32(std::clamp(a, 0, 255)) << IM_COL32_A_SHIFT); }
ImVec4 vec(ImU32 c, float a = -1.f) {
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
    if (a >= 0.f) v.w = a;
    return v;
}

ImFont* s_font = nullptr;     // body text
ImFont* s_fontBig = nullptr;  // titles
constexpr float kFontPx = 34.f, kBigPx = 72.f;

void applyStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 0.f;
    st.ChildRounding = 0.f;
    st.FrameRounding = 2.f;
    st.PopupRounding = 2.f;
    st.GrabRounding = 2.f;
    st.WindowBorderSize = 0.f;
    st.ChildBorderSize = 0.f;
    st.FrameBorderSize = 1.f;
    st.PopupBorderSize = 1.f;
    st.ScrollbarSize = 10.f;
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = vec(kText);
    c[ImGuiCol_TextDisabled] = vec(kDim);
    c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.02f, 0.07f, 0.04f, 0.98f);
    c[ImGuiCol_Border] = vec(kGold, 0.35f);
    c[ImGuiCol_FrameBg] = ImVec4(0.04f, 0.11f, 0.07f, 0.90f);
    c[ImGuiCol_FrameBgHovered] = vec(kHolo, 0.22f);
    c[ImGuiCol_FrameBgActive] = vec(kHolo, 0.35f);
    c[ImGuiCol_Button] = ImVec4(0.05f, 0.13f, 0.08f, 0.92f);
    c[ImGuiCol_ButtonHovered] = vec(kHolo, 0.30f);
    c[ImGuiCol_ButtonActive] = vec(kAmber, 0.65f);
    c[ImGuiCol_Header] = vec(kAmber, 0.22f);
    c[ImGuiCol_HeaderHovered] = vec(kHolo, 0.28f);
    c[ImGuiCol_HeaderActive] = vec(kAmber, 0.45f);
    c[ImGuiCol_CheckMark] = vec(kGold);
    c[ImGuiCol_SliderGrab] = vec(kAmber);
    c[ImGuiCol_Separator] = vec(kGold, 0.25f);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0.2f);
    c[ImGuiCol_ScrollbarGrab] = vec(kGold, 0.25f);
    c[ImGuiCol_ScrollbarGrabHovered] = vec(kGold, 0.45f);
    c[ImGuiCol_ScrollbarGrabActive] = vec(kAmber, 0.7f);
    c[ImGuiCol_NavCursor] = vec(kAmber);
    c[ImGuiCol_TextSelectedBg] = vec(kHolo, 0.35f);
}

// text with letter spacing (tracking) and an optional glow, at a size in pixels
void drawText(ImDrawList* dl, ImFont* font, float px, ImVec2 at, ImU32 col, const char* text, float tracking = 0.f,
              ImU32 glow = 0) {
    if (!font) font = ImGui::GetFont();
    auto pass = [&](ImVec2 p, ImU32 c) {
        for (const char* s = text; *s; s++) {
            const char buf[2] = {*s, 0};
            dl->AddText(font, px, p, c, buf);
            p.x += font->CalcTextSizeA(px, FLT_MAX, 0.f, buf).x + tracking;
        }
    };
    if (glow) {
        const float r = std::max(1.f, px * 0.05f);
        for (int i = 0; i < 8; i++) {
            const float a = float(i) * 0.785398f;
            pass(ImVec2(at.x + std::cos(a) * r, at.y + std::sin(a) * r), glow);
        }
    }
    pass(at, col);
}
float textWidth(ImFont* font, float px, const char* text, float tracking = 0.f) {
    if (!font) font = ImGui::GetFont();
    const size_t n = strlen(text);
    return font->CalcTextSizeA(px, FLT_MAX, 0.f, text).x + tracking * float(n > 0 ? n - 1 : 0);
}

// a panel with two cut corners (top-left, bottom-right), a vertical gradient and a glowing edge
void panel(ImDrawList* dl, ImVec2 a, ImVec2 b, float cut, ImU32 top, ImU32 bottom, ImU32 edge, float thick) {
    const ImVec2 pts[6] = {ImVec2(a.x + cut, a.y), ImVec2(b.x, a.y), ImVec2(b.x, b.y - cut),
                           ImVec2(b.x - cut, b.y), ImVec2(a.x, b.y), ImVec2(a.x, a.y + cut)};
    const int start = dl->VtxBuffer.Size;
    dl->AddConvexPolyFilled(pts, 6, top);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, start, dl->VtxBuffer.Size, a, ImVec2(a.x, b.y), top, bottom);
    if (edge) {
        dl->AddPolyline(pts, 6, alpha(edge, 40), ImDrawFlags_Closed, thick * 5.f);
        dl->AddPolyline(pts, 6, alpha(edge, 70), ImDrawFlags_Closed, thick * 2.5f);
        dl->AddPolyline(pts, 6, edge, ImDrawFlags_Closed, thick);
    }
}

void brackets(ImDrawList* dl, ImVec2 a, ImVec2 b, float len, ImU32 col, float thick) {
    const float o = thick * 3.f;
    const ImVec2 tr[3] = {ImVec2(b.x - len, a.y - o), ImVec2(b.x + o, a.y - o), ImVec2(b.x + o, a.y + len)};
    const ImVec2 bl[3] = {ImVec2(a.x - o, b.y - len), ImVec2(a.x - o, b.y + o), ImVec2(a.x + len, b.y + o)};
    dl->AddPolyline(tr, 3, col, ImDrawFlags_None, thick);
    dl->AddPolyline(bl, 3, col, ImDrawFlags_None, thick);
}

// behind the panel: a faint tactical grid, a radar ring with a slow sweep and blips it lights
// A fan of triangles behind a sweep's leading edge, fading (no smoothed edges: they would show as rays)
void sweepWedge(ImDrawList* dl, ImVec2 c, float r, float ang, float step, int slices, int strongest) {
    const ImDrawListFlags flags = dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int k = 0; k < slices; k++) {
        const float a0 = ang - float(k) * step, a1 = a0 - step;
        dl->AddTriangleFilled(c, ImVec2(c.x + std::cos(a0) * r, c.y + std::sin(a0) * r), ImVec2(c.x + std::cos(a1) * r, c.y + std::sin(a1) * r),
                              alpha(kGold, strongest * (slices - k) / slices));
    }
    dl->Flags = flags;
}

// (sweep: not where the page has a radar scope of its own)
void radarBackdrop(ImDrawList* dl, ImVec2 size, float t, bool sweep) {
    const float cell = std::max(24.f, size.y / 18.f);
    for (float x = std::fmod(size.x * 0.5f, cell); x < size.x; x += cell)
        dl->AddLine(ImVec2(x, 0), ImVec2(x, size.y), alpha(kHolo, 14), 1.f);
    for (float y = std::fmod(size.y * 0.5f, cell); y < size.y; y += cell)
        dl->AddLine(ImVec2(0, y), ImVec2(size.x, y), alpha(kHolo, 14), 1.f);
    const ImVec2 c(size.x * 0.5f, size.y * 0.5f);
    const float r = std::hypot(size.x, size.y) * 0.5f;
    for (int k = 1; k <= 4; k++) dl->AddCircle(c, r * float(k) / 4.f, alpha(kHolo, 18), 96, 1.f);
    const float ang = std::fmod(t * 0.6f, 6.2831853f);
    if (sweep) sweepWedge(dl, c, r, ang, 0.02f, 24, 34);
    struct Blip {
        float x, y;
    };
    static std::vector<Blip> blips;
    if (blips.empty()) {
        u32 seed = 0x0DE7EC7u;
        auto rnd = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return float(seed >> 8) / float(1 << 24);
        };
        for (int i = 0; i < 14; i++) blips.push_back({rnd(), rnd()});
    }
    for (const Blip& b : blips) {
        const ImVec2 p(b.x * size.x, b.y * size.y);
        float d = ang - std::atan2(p.y - c.y, p.x - c.x);  // how long since the sweep passed it
        d = std::fmod(d + 12.566371f, 6.2831853f);
        const float glow = std::max(0.f, 1.f - d / 2.5f);
        if (glow > 0.f) dl->AddCircleFilled(p, std::max(2.f, size.y / 360.f), alpha(kGold, int(150.f * glow)), 10);
    }
}

// ---------------------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------------------
bool s_open = false;
bool s_focus = false;  // just opened: focus the window
// The launcher: this menu before the game boots (gx_bridge.cpp runLauncher), with the game's
// start on its first row; B / Esc / F1 / Back do not close it. s_launch: start was chosen.
bool s_launcher = false, s_launch = false;
u64 s_fpsFrames = 0, s_fpsTb = 0;
float s_fps = 0.f;
// automated runs: nobody's controller drives the menu (or opens it over a scripted test)
bool automatedRun() {
    static const bool automated = envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS") || getenv("R2_INPUT");
    return automated;
}
// R2_MENU_PAD_TEST=1 (automated runs): a virtual gamepad drives the menu (padSelfTest)
bool padTest() {
    static const bool on = envFlag("R2_MENU_PAD_TEST") && automatedRun();
    return on;
}

// GAME first: in play the quick rows (resume, save states), then start / reset, the discs, updates, Buy
// Me a Coffee (in the launcher), quit - one plain list. GAMEPLAY (a tab of its own since 2026-12-30): how
// the game plays, and its cinematics. DISPLAY keeps the screen and performance. R2_MENU_SECTION: GAME 0,
// GAMEPLAY 1, DISPLAY 2, AUDIO 3, CONTROLS 4, CHEATS 5, ACHIEVEMENTS 6, CHARACTERS 7, MODS 8, CO-OP 9
// (with R2_MENU=1, or the launcher's first page with R2_LAUNCHER=1).
enum Section { Game, Gameplay, Display, Audio, Controls, Cheats, Achievements, Characters, Mods, Coop, SectionCount };
const char* const kSectionNames[SectionCount] = {"GAME", "GAMEPLAY", "DISPLAY", "AUDIO", "CONTROLS", "CHEATS", "ACHIEVEMENTS", "CHARACTERS", "MODS", "CO-OP"};
int s_section = 0;
int s_rowSel[SectionCount] = {};    // each page's selected row
int s_rowCount[SectionCount] = {};  // the rows each page had when it was last drawn

// --- navigation: controllers and keyboard ------------------------------------------------
// The menu reads controllers itself: every gamepad SDL has open (Aurora opens each one as it
// connects). ImGui's SDL backend lists gamepads once and refreshes the list only on connection
// events, which Aurora's input router keeps from it, so a controller that showed up after
// startup (Steam Input's virtual pad, a wireless pad waking up) never reached the menu.
enum Nav { NavUp, NavDown, NavLeft, NavRight, NavAccept, NavBack, NavClear, NavPrevTab, NavNextTab, NavStart, NavCount };
struct NavKey {
    bool held = false;
    double next = 0.0;  // directions: when the held press repeats
};
NavKey s_navKey[NavCount];
bool s_nav[NavCount];    // this frame: pressed (or repeated, for directions)
bool s_padPress[NavCount] = {};  // this frame's controller presses, also while they are not for navigating (typing)
bool s_navFresh = true;  // just opened: buttons already held are not presses
bool s_usingPad = false; // the last input came from a controller (button hints)
// that controller's type (the hints name a PlayStation controller's buttons): the last one
// pressed since the menu opened, else port 1's
SDL_GamepadType s_padType = SDL_GAMEPAD_TYPE_UNKNOWN;
bool s_padPsPressed = false;
const char* padName(const char* xbox, const char* ps) { return input::isPlayStation(s_padType) ? ps : xbox; }
std::string padButtonLabel(int b);  // (below: padName's)
const char* padBackName(bool upper = true) {  // the Back button's name on the controller
    return s_padType == SDL_GAMEPAD_TYPE_PS5 ? (upper ? "CREATE" : "Create")
         : s_padType == SDL_GAMEPAD_TYPE_PS4 ? (upper ? "SHARE" : "Share")
         : s_padType == SDL_GAMEPAD_TYPE_PS3 ? (upper ? "SELECT" : "Select")
                                             : (upper ? "BACK" : "Back");
}
const char* padStartName() { return padName("START", s_padType == SDL_GAMEPAD_TYPE_PS3 ? "START" : "OPTIONS"); }
std::string padButtonLabel(int b) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return padName("A", "CROSS");
    case SDL_GAMEPAD_BUTTON_EAST: return padName("B", "CIRCLE");
    case SDL_GAMEPAD_BUTTON_WEST: return padName("X", "SQUARE");
    case SDL_GAMEPAD_BUTTON_NORTH: return padName("Y", "TRIANGLE");
    case SDL_GAMEPAD_BUTTON_BACK: return padBackName();
    case SDL_GAMEPAD_BUTTON_GUIDE: return padName("GUIDE", "PS");
    case SDL_GAMEPAD_BUTTON_START: return padStartName();
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return padName("LB", "L1");
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return padName("RB", "R1");
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-PAD UP";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-PAD DOWN";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-PAD LEFT";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-PAD RIGHT";
    case SDL_GAMEPAD_BUTTON_MISC1: return padName("SHARE", "MIC");
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return "P1";
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return "P3";
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return "P2";
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return "P4";
    case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "TOUCHPAD";
    default: {
        std::string n = SDL_GetGamepadStringForButton(SDL_GamepadButton(b)) ? SDL_GetGamepadStringForButton(SDL_GamepadButton(b)) : "?";
        for (char& c : n) c = char(toupper(static_cast<unsigned char>(c)));
        return n;
    }
    }
}
// this frame's press is a new one, not the repeat of a held direction: ON / OFF switches take
// only these (a held d-pad / stick / arrow key repeats every 0.09 s, and on a switch row it
// flipped the setting back and forth - the user's log: fast_disc 22 times in 1.4 s)
bool s_navFirst[NavCount];

void readPads(bool held[NavCount]) {
    static bool last[NavCount] = {};  // while the input thread updates the controllers (a device scan)
    input::JoystickAccess joy;
    if (!joy) {
        for (int k = 0; k < NavCount; k++) held[k] |= last[k];
        return;
    }
    struct Keep {  // what this read found, for the frames a scan blocks reading
        bool* held;
        ~Keep() { std::copy(held, held + NavCount, last); }
    } keep{held};
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    if (!ids) return;
    for (int i = 0; i < n; i++) {
        SDL_Gamepad* g = SDL_GetGamepadFromID(ids[i]);
        if (!g) continue;
        auto btn = [g](SDL_GamepadButton b) { return SDL_GetGamepadButton(g, b); };
        const int lx = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);
        const int ly = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
        constexpr int kDead = 16000;
        const bool vertical = std::abs(ly) >= std::abs(lx);  // only the stick's main direction
        bool mine[NavCount] = {};
        mine[NavUp] = btn(SDL_GAMEPAD_BUTTON_DPAD_UP) || (vertical && ly < -kDead);
        mine[NavDown] = btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || (vertical && ly > kDead);
        mine[NavLeft] = btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || (!vertical && lx < -kDead);
        mine[NavRight] = btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || (!vertical && lx > kDead);
        mine[NavAccept] = btn(SDL_GAMEPAD_BUTTON_SOUTH);
        mine[NavBack] = btn(SDL_GAMEPAD_BUTTON_EAST);
        mine[NavClear] = btn(SDL_GAMEPAD_BUTTON_WEST);
        mine[NavPrevTab] = btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        mine[NavNextTab] = btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        mine[NavStart] = btn(SDL_GAMEPAD_BUTTON_START);  // (the launcher: start the game)
        bool any = false;
        for (int k = 0; k < NavCount; k++) {
            held[k] |= mine[k];
            any |= mine[k];
        }
        if (any) {  // (button hints: this controller's names)
            s_padType = SDL_GetGamepadType(g);
            s_padPsPressed = true;
        }
    }
    SDL_free(ids);
    if (!s_padPsPressed) {  // nothing pressed since the menu opened: port 1's controller
        const auto src = aurora::pad::port_controller(0);
        SDL_Gamepad* g = src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
        s_padType = g ? SDL_GetGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
    }
}

// this frame's presses; `enabled` false (a rebind in progress) still tracks what is held
void pollNav(bool enabled) {
    bool held[NavCount] = {};
    if (!automatedRun() || padTest() || getenv("R2_HOTKEY_TEST")) readPads(held);
    const double now = double(SDL_GetTicksNS()) * 1e-9;
    for (int k = 0; k < NavCount; k++) {
        NavKey& st = s_navKey[k];
        const bool repeats = k <= NavRight;
        bool fire = false, again = false;
        if (held[k] && !st.held) {
            fire = !s_navFresh;
            st.next = now + 0.40;
        } else if (held[k] && repeats && now >= st.next) {
            fire = !s_navFresh;
            again = true;
            st.next = now + 0.09;
        }
        st.held = held[k];
        s_padPress[k] = fire;
        s_nav[k] = fire && enabled;
        s_navFirst[k] = s_nav[k] && !again;
        if (s_nav[k]) s_usingPad = true;
    }
    s_navFresh = false;
    if (!enabled) return;
    // keyboard (ImGui does the key repeat)
    const bool shift = ImGui::GetIO().KeyShift;
    bool kb[NavCount] = {};
    kb[NavUp] = ImGui::IsKeyPressed(ImGuiKey_UpArrow, true);
    kb[NavDown] = ImGui::IsKeyPressed(ImGuiKey_DownArrow, true);
    kb[NavLeft] = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true);
    kb[NavRight] = ImGui::IsKeyPressed(ImGuiKey_RightArrow, true);
    kb[NavAccept] = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
                    ImGui::IsKeyPressed(ImGuiKey_Space, false);
    kb[NavClear] = ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
    kb[NavPrevTab] = ImGui::IsKeyPressed(ImGuiKey_Q, false) || (shift && ImGui::IsKeyPressed(ImGuiKey_Tab, false));
    kb[NavNextTab] = ImGui::IsKeyPressed(ImGuiKey_E, false) || (!shift && ImGui::IsKeyPressed(ImGuiKey_Tab, false));
    // (ImGui's repeats: pressed with repeat but not without it)
    const ImGuiKey dirKeys[] = {ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow};
    for (int k = 0; k < NavCount; k++)
        if (kb[k]) {
            s_nav[k] = true;
            if (k > NavRight || ImGui::IsKeyPressed(dirKeys[k], false)) s_navFirst[k] = true;
            s_usingPad = false;
        }
}

// A / Enter / Space still down (a rebind starts once it is released, or it would bind it)
bool acceptHeld() {
    return s_navKey[NavAccept].held || ImGui::IsKeyDown(ImGuiKey_Enter) || ImGui::IsKeyDown(ImGuiKey_KeypadEnter) ||
           ImGui::IsKeyDown(ImGuiKey_Space);
}

// --- control remapping ---------------------------------------------------------------------
struct ControlRow {
    const char* name;
    aurora::binding::ControlId control, second;  // second: the analog half of L/R
    int sign;                                    // stick directions: +1 / -1 (0: a button)
};

std::vector<ControlRow> controlRows() {
    const auto& c = aurora::pad::controls();
    return {
        {"A", c.a, 0, 0},
        {"B", c.b, 0, 0},
        {"X", c.x, 0, 0},
        {"Y", c.y, 0, 0},
        {"Z", c.z, 0, 0},
        {"START", c.start, 0, 0},
        {"L TRIGGER", c.l, c.triggerL, 0},
        {"R TRIGGER", c.r, c.triggerR, 0},
        {"D-PAD UP", c.up, 0, 0},
        {"D-PAD DOWN", c.down, 0, 0},
        {"D-PAD LEFT", c.left, 0, 0},
        {"D-PAD RIGHT", c.right, 0, 0},
        {"STICK UP", c.leftY, 0, +1},
        {"STICK DOWN", c.leftY, 0, -1},
        {"STICK LEFT", c.leftX, 0, -1},
        {"STICK RIGHT", c.leftX, 0, +1},
        {"C-STICK UP", c.rightY, 0, +1},
        {"C-STICK DOWN", c.rightY, 0, -1},
        {"C-STICK LEFT", c.rightX, 0, -1},
        {"C-STICK RIGHT", c.rightX, 0, +1},
    };
}

bool s_padDevice = false;  // controls page: false keyboard, true controller

aurora::pad::ProfileTarget profileTarget() {
    return s_padDevice ? aurora::pad::ProfileTarget::controller(aurora::pad::port_controller(0))
                       : aurora::pad::ProfileTarget::keyboard(0);
}
SDL_Gamepad* targetGamepad() {
    if (!s_padDevice) return nullptr;
    const auto src = aurora::pad::port_controller(0);
    return src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
}


// which output sign a binding produces for an axis control (0: both)
int bindingSign(const aurora::binding::Binding& b) {
    using Dir = aurora::binding::PhysicalInput::GamepadAxis::Direction;
    if (const auto* ax = b.input.control.get_if<aurora::binding::PhysicalInput::GamepadAxis>()) {
        if (ax->direction == Dir::Full) return 0;
    }
    return b.scale < 0.f ? -1 : +1;
}

std::string bindingText(const ControlRow& row) {
    std::string out;
    SDL_Gamepad* pad = targetGamepad();
    for (const auto& b : aurora::pad::bindings_for_control(profileTarget(), row.control)) {
        if (row.sign != 0) {
            const int s = bindingSign(b);
            if (s != 0 && s != row.sign) continue;
        }
        if (!out.empty()) out += " / ";
        out += aurora::binding::input_label(b.input, pad);
    }
    return out.empty() ? std::string("-") : out;
}

// apply a captured input to a row
void bindRow(const ControlRow& row, const aurora::binding::PhysicalInput& in) {
    using namespace aurora::binding;
    using Dir = PhysicalInput::GamepadAxis::Direction;
    const auto target = profileTarget();
    if (row.sign == 0) {
        // L / R on a controller's trigger: its click (the digital L / R) at the profile's trigger
        // threshold, as Aurora binds it by default - the binding's own 0.5 clicked at half travel
        // (issue #6; input.cpp setUpControllers mends older rebinds)
        Binding b{.input = in};
        const auto* ax = in.control.get_if<PhysicalInput::GamepadAxis>();
        if (row.second && ax && (ax->axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || ax->axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
            const aurora::pad::Profile* prof = aurora::pad::profile(target);
            const aurora::pad::ProfileSettings s = prof ? prof->settings : aurora::pad::ProfileSettings{};
            b.threshold = row.control == aurora::pad::controls().l ? s.leftTriggerThreshold : s.rightTriggerThreshold;
        }
        aurora::pad::rebind(target, row.control, b);
        if (row.second) aurora::pad::rebind(target, row.second, in, aurora::pad::ConflictPolicy::Allow);
    } else {
        // keep the other direction's bindings (splitting a full axis into its other half)
        std::vector<Binding> list;
        for (auto b : aurora::pad::bindings_for_control(target, row.control)) {
            const int s = bindingSign(b);
            if (s == row.sign) continue;
            if (s == 0) {
                auto ax = *b.input.control.get_if<PhysicalInput::GamepadAxis>();
                const int other = -row.sign;
                ax.direction = float(other) * b.scale > 0.f ? Dir::Positive : Dir::Negative;
                b.input.control = ax;
                b.scale = float(other);
            }
            list.push_back(b);
        }
        Binding nb{.input = in, .target = row.control};
        nb.scale = float(row.sign);
        list.push_back(nb);
        aurora::pad::set_binding(target, row.control, std::move(list));
    }
    aurora::pad::save_profiles();
}

void clearRow(const ControlRow& row) {
    const auto target = profileTarget();
    std::vector<aurora::binding::Binding> keep;
    if (row.sign != 0)
        for (const auto& b : aurora::pad::bindings_for_control(target, row.control))
            if (bindingSign(b) == -row.sign) keep.push_back(b);
    aurora::pad::set_binding(target, row.control, std::move(keep));
    if (row.second) aurora::pad::set_binding(target, row.second, {});
    aurora::pad::save_profiles();
}

// capture in progress: the row, and the input once it arrives (from the event loop)
int s_captureRow = -1;
int s_pendingCapture = -1;  // chosen with A / Enter: starts once that is released
bool s_captured = false, s_captureCancel = false, s_captureRearm = false;
aurora::binding::PhysicalInput s_capturedInput;
u64 s_navBackTb = 0;  // keyboard/controller navigation resumes after a capture (not on its press)

void startCapture(int row) {
    s_captureRow = row;
    s_captured = s_captureCancel = false;
    aurora::binding::capture_next([](const aurora::binding::PhysicalInput& in) {
        using namespace aurora::binding;
        if (const auto* k = in.control.get_if<PhysicalInput::Key>()) {
            if (k->scancode == SDL_SCANCODE_ESCAPE || k->scancode == SDL_SCANCODE_F1) {
                s_captureCancel = true;
                return;
            }
        }
        if (const auto* g = in.control.get_if<PhysicalInput::GamepadButton>()) {
            if (g->button == SDL_GAMEPAD_BUTTON_BACK) {
                s_captureCancel = true;
                return;
            }
        }
        if (in.control.get_if<PhysicalInput::MouseButton>()) {  // a click elsewhere: cancel
            s_captureCancel = true;
            return;
        }
        // keys for the keyboard page, buttons and sticks for the controller page
        const bool isKey = in.control.get_if<PhysicalInput::Key>() != nullptr;
        if (isKey == s_padDevice) {
            s_captureRearm = true;
            return;
        }
        s_capturedInput = in;
        s_captured = true;
    });
}

void finishCapture(const std::vector<ControlRow>& rows) {
    if (s_captureRow >= 0 && s_captureRearm) {  // the other device's input: keep listening
        s_captureRearm = false;
        startCapture(s_captureRow);
        return;
    }
    if (s_captureRow < 0 || !(s_captured || s_captureCancel)) return;
    if (s_captured && s_captureRow < int(rows.size())) bindRow(rows[size_t(s_captureRow)], s_capturedInput);
    s_captureRow = -1;
    s_captured = s_captureCancel = false;
    s_navBackTb = tbNow() + kTbClock / 4;
}

// the keyboard's actions (Master Collection layouts, input.cpp): a key or mouse button each, captured
// through Aurora as the GameCube rows are; Esc (or F1) cancels
int s_kbmCaptureRow = -1, s_kbmPending = -1;
std::atomic<int> s_kbmCaptured{0};  // the input that arrived: a scancode, or a mouse button (< 0); INT_MIN cancel

void startKbmCapture(int action) {
    s_kbmCaptureRow = action;
    s_kbmCaptured = 0;
    aurora::binding::capture_next([](const aurora::binding::PhysicalInput& in) {
        using namespace aurora::binding;
        if (const auto* k = in.control.get_if<PhysicalInput::Key>()) {
            s_kbmCaptured = k->scancode == SDL_SCANCODE_ESCAPE || k->scancode == SDL_SCANCODE_F1 ? INT_MIN : int(k->scancode);
            return;
        }
        if (const auto* m = in.control.get_if<PhysicalInput::MouseButton>()) {
            switch (m->button) {
            case SDL_BUTTON_LEFT: s_kbmCaptured = -1; return;
            case SDL_BUTTON_RIGHT: s_kbmCaptured = -2; return;
            case SDL_BUTTON_MIDDLE: s_kbmCaptured = -3; return;
            case SDL_BUTTON_X1: s_kbmCaptured = -6; return;
            case SDL_BUTTON_X2: s_kbmCaptured = -7; return;
            }
        }
        s_kbmCaptured = INT_MIN;  // (a controller's button: cancel)
    });
}

// true when a key was bound (settings changed)
bool finishKbmCapture() {
    if (s_kbmCaptureRow < 0) return false;
    const int got = s_kbmCaptured.load();
    if (got == 0) return false;
    if (got != INT_MIN) input::kbmBind(s_kbmCaptureRow, got);
    s_kbmCaptureRow = -1;
    s_kbmCaptured = 0;
    s_navBackTb = tbNow() + kTbClock / 4;
    return got != INT_MIN;
}

// the controller's actions in the MGS2 layout (input.cpp; issue #46): a button each, read from port 1's
// controller while the row listens (not Aurora's capture, which also ends on a stick or trigger past
// half - a virtual pad's resting triggers - and a button pressed before it listened again was lost);
// any button binds (View and Menu included: they are the codec's and the pause's), buttons already
// down when it starts count once let go; Esc, F1, a click or 8 s with none cancels
int s_padCaptureRow = -1, s_padPending = -1;
u32 s_padCaptureHeld = 0;  // buttons down when the row started listening (not taken until let go)
u64 s_padCaptureTb = 0;

u32 padButtonsDown() {  // (every controller's, as the hotkeys read them)
    input::JoystickAccess joy;
    if (!joy) return ~0u;  // (a device scan: try again next frame)
    u32 m = 0;
    int n = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&n)) {
        for (int i = 0; i < n; i++)
            if (SDL_Gamepad* g = SDL_GetGamepadFromID(ids[i]))
                for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
                    if (SDL_GetGamepadButton(g, SDL_GamepadButton(b))) m |= 1u << b;
        SDL_free(ids);
    }
    return m;
}

void startPadCapture(int action) {
    s_padCaptureRow = action;
    s_padCaptureHeld = padButtonsDown();
    if (s_padCaptureHeld == ~0u) s_padCaptureHeld = 0;
    s_padCaptureTb = tbNow();
}

bool finishPadCapture() {
    if (s_padCaptureRow < 0) return false;
    int got = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_F1) || ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) || tbNow() - s_padCaptureTb > 8 * kTbClock) {
        got = INT_MIN;
    } else if (const u32 down = padButtonsDown(); down != ~0u) {
        s_padCaptureHeld &= down;  // (let go: may count from now on)
        const u32 fresh = down & ~s_padCaptureHeld;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && got < 0; b++)
            if (fresh & (1u << b)) got = b;
    }
    if (got == -1) return false;
    if (got != INT_MIN) input::padBind(s_padCaptureRow, got);
    s_padCaptureRow = -1;
    s_navBackTb = tbNow() + kTbClock / 2;  // (its release is no menu press)
    return got != INT_MIN;
}

// hotkey rows (hotkeys.cpp captures a combination: held together, then let go)
int s_pendingHotkey = -1;  // chosen with A / Enter: the capture starts once that is released
bool s_hotkeyWasCapturing = false;

void cancelCapture() {
    if (s_captureRow >= 0 || s_kbmCaptureRow >= 0) aurora::binding::cancel_capture();
    s_captureRow = s_pendingCapture = -1;
    s_kbmCaptureRow = s_kbmPending = -1;
    s_padCaptureRow = s_padPending = -1;
    s_pendingHotkey = -1;
    hotkeys::captureCancel();
}

bool rebindingNow() {
    return s_captureRow >= 0 || s_pendingCapture >= 0 || s_kbmCaptureRow >= 0 || s_kbmPending >= 0 || s_pendingHotkey >= 0 ||
           s_padCaptureRow >= 0 || s_padPending >= 0 ||
           hotkeys::capturing() ||
           (s_navBackTb && tbNow() < s_navBackTb);
}

// ---------------------------------------------------------------------------------------
// rows
// ---------------------------------------------------------------------------------------
// A page is a list of rows: a label on the left, its value from s_valueX. One row is selected
// (the controller's and keyboard's cursor; hovering with a moving mouse selects too) and gets
// this frame's left/right, accept and clear presses.
float s_ui = 1.f;      // size of the UI: the display's height / 1080
// On a phone the display's height is a few centimeters: the UI made for a 1080-line monitor was too
// small to read and to hit (issue #27). A touch screen under 4 inches tall (its pixels over Android's
// density) gets a UI up to 1.6 times bigger.
float touchUiBoost(ImVec2 disp) {
#ifdef __ANDROID__
    static float boost = 0.f;
    static float seenH = -1.f;
    if (disp.y != seenH) {
        seenH = disp.y;
        boost = 1.f;
        if (SDL_Window* w = aurora_get_window()) {
            const float density = SDL_GetWindowDisplayScale(w);  // (Android: the display's density, 160 dpi = 1)
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(w, &pw, &ph);
            const float inches = density > 0.f ? float(std::min(pw, ph)) / (160.f * density) : 99.f;
            if (inches < 4.f) boost = std::clamp(4.f / std::max(inches, 1.f), 1.f, 1.6f);
            logf("menu", "touch screen %.1f inches tall (density %.2f): the menu %.2f times bigger", inches, density, boost);
        }
    }
    return boost;
#else
    if (const char* e = getenv("R2_MENU_BOOST")) return std::clamp(float(atof(e)), 1.f, 2.f);  // (tests: a phone's layout)
    (void)disp;
    return 1.f;
#endif
}
// (made for 1080 lines at 4:3 and up: a narrower window goes by its width)
float uiScale(ImVec2 disp) { return std::clamp(std::min(disp.y / 1080.f, disp.x / 1440.f), 0.6f, 3.f) * touchUiBoost(disp); }
float s_valueX = 0.f;  // where values start in a row, and how wide they are: to the row's end
float s_valueW = 0.f;
float s_time = 0.f;    // seconds, for what moves by itself
struct RowInput {
    int dx = 0;       // left -1 / right +1 (repeating while held)
    int dxFirst = 0;  // the same, new presses only
    bool accept = false, clear = false;
} s_in;
int s_row = 0;               // rows drawn so far on this page
bool s_scrollToSel = false;  // the selection moved: bring it into view
const char* s_help = nullptr;  // the selected row's description
std::string s_helpTitle;       // and its label, whole
ImVec2 s_plateA, s_plateB;     // the last row's plate, and where its label ends
float s_labelEnd = 0.f;
bool s_alertCell = false;      // the next value waits for its second press: in red

void bodyFont(float px) { ImGui::SetWindowFontScale(px / kFontPx); }

// The room a row's label has before the value column (rows draw their labels 20 px in).
float labelRoom() { return s_valueX - (ImGui::GetCursorPosX() + 20.f * s_ui) - 14.f * s_ui; }
// A label too long for its column ends in "..." at the column's edge instead of running under the
// value (RetroAchievements' long names: "We're on an Express Elevator to Hell, Going Down!"). Whole
// UTF-8 characters are dropped.
const char* fitLabel(const char* text, std::string& buf) {
    const float room = labelRoom();
    if (room <= 0.f || ImGui::CalcTextSize(text).x <= room) return text;
    buf = text;
    const float dots = ImGui::CalcTextSize("...").x;
    while (!buf.empty() && ImGui::CalcTextSize(buf.c_str()).x + dots > room) {
        while (!buf.empty() && (static_cast<unsigned char>(buf.back()) & 0xC0) == 0x80) buf.pop_back();
        if (!buf.empty()) buf.pop_back();
    }
    while (!buf.empty() && (buf.back() == ' ' || buf.back() == ',')) buf.pop_back();
    buf += "...";
    return buf.c_str();
}

// how far a plate reaches above and below its row's line
float platePad() { return 3.f * s_ui; }

// Starts a row: its plate, the marker of the selected one, its label; the cursor is then at the value.
// cell: the value has the column at the right (else the row draws it where it likes). title: the
// label for the description, of rows that draw their own.
bool rowBegin(const char* text, const char* help, bool cell = true, const char* title = nullptr) {
    const int idx = s_row++;
    int& selRow = s_rowSel[s_section];
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetFrameHeight(), padY = ImGui::GetStyle().ItemSpacing.y * 0.5f, pp = platePad();
    const float right = p.x + ImGui::GetContentRegionAvail().x;
    const ImVec2 a(p.x, p.y - padY), b(right, p.y + h + padY);  // (the mouse: no gap between rows)
    const ImGuiIO& io = ImGui::GetIO();
    if ((io.MouseDelta.x != 0.f || io.MouseDelta.y != 0.f) && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b))
        selRow = idx;
    const bool sel = idx == selRow;
    s_plateA = ImVec2(p.x, p.y - pp);
    s_plateB = ImVec2(right, p.y + h + pp);
    const ImVec2 cellA(ImGui::GetWindowPos().x + s_valueX, s_plateA.y);
    if (sel) {
        dl->AddRectFilledMultiColor(s_plateA, s_plateB, IM_COL32(28, 112, 66, 240), IM_COL32(14, 60, 36, 240), IM_COL32(12, 52, 31, 240),
                                    IM_COL32(24, 98, 57, 240));
    } else {
        dl->AddRectFilled(s_plateA, s_plateB, kRow);
    }
    if (cell) {
        dl->AddRectFilled(cellA, s_plateB, kCell);
        dl->AddLine(cellA, ImVec2(cellA.x, s_plateB.y), alpha(kHolo, 90), 1.f);
    }
    dl->AddRect(s_plateA, s_plateB, sel ? alpha(kGold, 170) : alpha(kHolo, 75), 0.f, 0, 1.f);
    if (sel) {
        dl->AddRectFilled(ImVec2(s_plateA.x - 2.f * s_ui, s_plateA.y), ImVec2(s_plateA.x + 5.f * s_ui, s_plateB.y), kAmber);
        // (copied: some pages build their descriptions on the fly)
        static std::string helpText;
        helpText = help ? help : "";
        s_help = help ? helpText.c_str() : nullptr;
        s_helpTitle = title ? title : text;
        if (s_scrollToSel) {
            s_scrollToSel = false;
            if (idx == 0) ImGui::SetScrollY(0.f);  // the page's first heading too
            else ImGui::ScrollToRect(ImGui::GetCurrentWindow(), ImRect(a, b), ImGuiScrollFlags_KeepVisibleEdgeY);
        }
    }
    static std::string fitted;
    const char* label = fitLabel(text, fitted);  // (measured from the row's start, before the move in)
    ImGui::SetCursorScreenPos(ImVec2(p.x + 20.f * s_ui, p.y));
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, sel ? IM_COL32(240, 255, 246, 255) : kText);
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    s_labelEnd = ImGui::GetItemRectMax().x;
    ImGui::SameLine(s_valueX);
    return sel;
}

// A value's part of its row (a, b: the row's line; the plate's height is filled): the selected one
// in inverse video, one the mouse is on a little lighter.
void valueFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, bool sel, bool hot) {
    a.y -= platePad();
    b.y += platePad();
    if (sel) {
        const ImU32 top = s_alertCell ? IM_COL32(222, 52, 54, 255) : IM_COL32(178, 255, 202, 255);
        const ImU32 bottom = s_alertCell ? IM_COL32(150, 20, 26, 255) : IM_COL32(112, 226, 152, 255);
        dl->AddRectFilledMultiColor(a, b, top, top, bottom, bottom);
        const float o = 2.f * s_ui;
        dl->AddRect(ImVec2(a.x - o, a.y - o), ImVec2(b.x + o, b.y + o), alpha(s_alertCell ? IM_COL32(255, 120, 120, 255) : kGold, 95 + int(45.f * std::sin(s_time * 4.f))),
                    0.f, 0, 2.f * s_ui);
    } else if (hot) {
        dl->AddRectFilled(a, b, alpha(kHolo, 55));
    }
}
ImU32 valueCol(bool sel, ImU32 normal = kText) { return !sel ? normal : s_alertCell ? IM_COL32(255, 244, 244, 255) : kInk; }

// a value's text in the middle of its place, smaller where it is too long for it
void valueText(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* text, ImU32 col, float inset) {
    ImFont* font = ImGui::GetFont();
    float px = ImGui::GetFontSize();
    const float room = b.x - a.x - 2.f * inset;
    float w = font->CalcTextSizeA(px, FLT_MAX, 0.f, text).x;
    if (w > room) {
        px *= std::max(room / w, 0.55f);
        w = font->CalcTextSizeA(px, FLT_MAX, 0.f, text).x;
    }
    dl->PushClipRect(ImVec2(a.x, a.y - platePad()), ImVec2(b.x, b.y + platePad()), true);
    dl->AddText(font, px, ImVec2(std::max(a.x + inset * 0.5f, (a.x + b.x - w) * 0.5f), (a.y + b.y - px) * 0.5f), col, text);
    dl->PopClipRect();
}

// ON / OFF: both, side by side, the one it is in filled
bool onOff(const char* id, bool& v, bool sel) {
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    const bool clicked = ImGui::InvisibleButton("##onoff", ImVec2(w, h));
    const bool hot = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 b(p.x + w, p.y + h);
    const float mid = p.x + w * 0.5f, in = 2.f * s_ui;
    if (sel) {
        valueFrame(dl, ImVec2(v ? mid : p.x, p.y), ImVec2(v ? b.x : mid, b.y), true, false);
    } else {
        valueFrame(dl, p, b, false, hot);
        dl->AddRectFilled(ImVec2((v ? mid : p.x) + in, p.y - in * 0.5f), ImVec2((v ? b.x : mid) - in, b.y + in * 0.5f),
                          v ? IM_COL32(24, 116, 68, 255) : IM_COL32(20, 50, 34, 255));
    }
    const auto half = [&](float x0, float x1, const char* text, bool on) {
        valueText(dl, ImVec2(x0, p.y), ImVec2(x1, b.y), text,
                  on ? (sel ? kInk : v ? IM_COL32(236, 255, 243, 255) : kText) : alpha(kDim, sel ? 210 : 150), 4.f * s_ui);
    };
    half(p.x, mid, "OFF", !v);
    half(mid, b.x, "ON", v);
    if (clicked) v = !v;
    return clicked;
}

bool toggleRow(const char* text, bool& v, const char* help = nullptr) {
    const bool sel = rowBegin(text, help);
    bool changed = onOff(text, v, sel);
    if (sel && (s_in.accept || s_in.dxFirst != 0)) {  // (held: once)
        v = !v;
        changed = true;
    }
    return changed;
}

// a value with arrows either side: the mouse clicks one half, the controller presses left/right.
// Returns the step clicked (-1 / +1, 0 none).
int selector(const char* id, const char* text, bool canPrev, bool canNext, bool sel) {
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    ImGui::PushID(id);
    const bool clicked = ImGui::InvisibleButton("##selector", ImVec2(w, h));
    const bool hot = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    valueFrame(dl, p, b, sel, hot);
    const float ah = h * 0.18f, cy = p.y + h * 0.5f, inset = 22.f * s_ui;
    auto arrow = [&](float x, float dir, bool on) {
        const ImU32 c = on ? valueCol(sel) : alpha(sel ? kInk : kDim, 70);
        dl->AddTriangleFilled(ImVec2(x + dir * ah, cy), ImVec2(x - dir * ah, cy - ah * 1.3f), ImVec2(x - dir * ah, cy + ah * 1.3f), c);
    };
    arrow(p.x + inset, -1.f, canPrev);
    arrow(b.x - inset, +1.f, canNext);
    valueText(dl, p, b, text, valueCol(sel), 40.f * s_ui);
    if (!clicked) return 0;
    return ImGui::GetIO().MousePos.x < p.x + w * 0.5f ? -1 : +1;
}

// one of `n` choices: left/right step (stopping at the ends), A goes round
int choiceStep(int cur, int n, int clickStep, bool sel) {
    int next = std::clamp(cur + clickStep + (sel ? s_in.dx : 0), 0, n - 1);
    if (sel && s_in.accept) next = (cur + 1) % n;
    return next;
}

template <typename E>
bool enumRow(const char* text, E& value, const char* (*name)(E), const char* help = nullptr) {
    const bool sel = rowBegin(text, help);
    const int n = int(E::Count), cur = int(value);
    const int next = choiceStep(cur, n, selector(text, name(value), cur > 0, cur < n - 1, sel), sel);
    if (next == cur) return false;
    value = E(next);
    return true;
}

void infoRow(const char* text, const std::string& value, const char* help, ImU32 col);  // (below)

// the aspect ratios in the menu's order, narrowest to widest, then Match window (the stored
// numbers have 48:9 after Match window: it came later)
bool aspectRow(const char* text, settings::Aspect& value, const char* help) {
    using settings::Aspect;
    static constexpr Aspect kOrder[] = {Aspect::R4_3,  Aspect::R16_9, Aspect::R16_10, Aspect::R21_9,
                                        Aspect::R32_9, Aspect::R48_9, Aspect::Window};
    constexpr int n = int(sizeof kOrder / sizeof kOrder[0]);
    int cur = 0;
    for (int i = 0; i < n; i++)
        if (kOrder[i] == value) cur = i;
    const bool sel = rowBegin(text, help);
    const int next = choiceStep(cur, n, selector(text, settings::aspectName(value), cur > 0, cur < n - 1, sel), sel);
    if (next == cur) return false;
    value = kOrder[next];
    return true;
}

bool fpsRow(const char* text, int& fps, const char* help) {
    if (settings::palTiming()) {  // (the European release: 50, as on a PAL console)
        infoRow(text, "50 FPS",
                "The European release counts its game time in 50 frames a second, as on a PAL console: at 60 it "
                "would run 1.2 times too fast.",
                kDim);
        return false;
    }
    if (!settings::kGameHighFps) {  // (60 only for now: see settings.h kGameHighFps)
        infoRow(text, "60 FPS",
                "The game's own 60 for now: above it the game ran too fast. Higher frame rates come with a "
                "high frame rate mode for this game.",
                kDim);
        return false;
    }
    const bool sel = rowBegin(text, help);
    constexpr int n = int(std::size(settings::kFpsChoices));
    int cur = 0;
    for (int i = 0; i < n; i++)
        if (settings::kFpsChoices[i] == fps) cur = i;
    char buf[16];
    snprintf(buf, sizeof buf, "%d FPS", fps);
    const int next = choiceStep(cur, n, selector(text, buf, cur > 0, cur < n - 1, sel), sel);
    if (settings::kFpsChoices[next] == fps) return false;
    fps = settings::kFpsChoices[next];
    return true;
}

// 0..100: a bar the mouse drags, left/right step 5
// The Controls page's stick meter: port 1's control stick as it is (dot), the deadzone (shaded)
// and what the game gets after the deadzone and sensitivity (gold), to tune both by eye.
const char* stickCurveLabel(settings::StickCurve c) {
    switch (c) {
    case settings::StickCurve::Linear: return "Linear";
    case settings::StickCurve::GameCube: return "GameCube";
    default: return "Smooth";
    }
}

// port 1's control stick (the controller's left stick) or C-stick (its right one): where it is, the
// deadzone, and what the game gets - the turn / pitch rate in flight for the control stick, the
// fraction of its range for the C-stick
void meterPlate(float height, const char* label) {  // (its place in the list; the meter is drawn over it)
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 a(p.x, p.y - platePad()), b(p.x + ImGui::GetContentRegionAvail().x, p.y + height + platePad());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, kCell);
    dl->AddRect(a, b, alpha(kHolo, 45), 0.f, 0, 1.f);
    dl->AddText(ImVec2(p.x + 20.f * s_ui, p.y + (height - ImGui::GetFontSize()) * 0.5f), kDim, label);
    ImGui::Dummy(ImVec2(0.f, height));
}

void stickMeter(bool mainStick) {
    static float sx[2] = {}, sy[2] = {};
    static bool pads[2] = {};
    const int k = mainStick ? 0 : 1;
    float& rx = sx[k];
    float& ry = sy[k];
    bool& pad = pads[k];
    if (input::JoystickAccess joy; joy) {  // (else the last reading: the input thread is scanning)
        const auto src = aurora::pad::port_controller(0);
        SDL_Gamepad* g = src ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(src)) : nullptr;
        pad = g != nullptr;
        if (g) {
            rx = float(SDL_GetGamepadAxis(g, mainStick ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX)) / 32767.f;
            ry = float(SDL_GetGamepadAxis(g, mainStick ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY)) / 32767.f;
        }
    }
    if (static const char* test = getenv("R2_STICK_METER_TEST"); test) {  // "x,y[,cx,cy]" (screenshots)
        float v[4] = {};
        const int n = sscanf(test, "%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3]);
        if (n >= 2 * (k + 1)) {
            pad = true;
            rx = v[2 * k];
            ry = v[2 * k + 1];
        }
    }
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float r = 54.f * s_ui, size = pad ? 2.f * r + 16.f * s_ui : ImGui::GetFrameHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c(ImGui::GetWindowPos().x + s_valueX + r + 16.f * s_ui, p.y + size * 0.5f);
    meterPlate(size, !pad ? (mainStick ? "Connect a controller to see its control stick here." : "Connect a controller to see its C-stick here.")
                          : mainStick ? "The control stick now" : "The C-stick now");
    if (!pad) return;
    const auto& st = settings::get();
    const float dz = float(mainStick ? st.stickDeadzone : st.cStickDeadzone) / 100.f;
    // the dot: the turn / pitch rate the stick gives the craft in flight (0..1 of its maximum), or
    // the C-stick's fraction of its range
    float ox = 0.f, oy = 0.f;
    s8 gx = 0, gy = 0;
    if (mainStick) input::mainStickToGame(rx, ry, gx, gy, &ox, &oy);
    else input::cStickToGame(rx, ry, gx, gy, &ox, &oy);
    auto at = [&](float x, float y) {
        const float m = std::sqrt(x * x + y * y), k = m > 1.05f ? 1.05f / m : 1.f;  // (a keyboard's diagonal)
        return ImVec2(c.x + x * k * r, c.y + y * k * r);
    };
    dl->AddCircleFilled(c, r, IM_COL32(8, 26, 16, 220), 64);
    dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), alpha(kDim, 50), 1.f);
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), alpha(kDim, 50), 1.f);
    dl->AddCircle(c, r, alpha(kGold, 110), 64, 1.5f);
    if (dz > 0.f) {
        dl->AddCircleFilled(c, r * dz, alpha(kAmber, 45), 48);
        dl->AddCircle(c, r * dz, alpha(kAmber, 150), 48, 1.f);
    }
    dl->AddLine(c, at(ox, oy), alpha(kGold, 140), 2.f * s_ui);
    dl->AddCircleFilled(at(rx, ry), 4.f * s_ui, kText, 16);
    dl->AddCircleFilled(at(ox, oy), 6.f * s_ui, kGold, 16);
    // what it says, a line each
    char lines[3][32];
    int n = 0;
    snprintf(lines[n++], sizeof lines[0], "STICK  %.0f%%", std::min(1.f, std::sqrt(rx * rx + ry * ry)) * 100.f);
    if (mainStick) {
        snprintf(lines[n++], sizeof lines[0], "TURN  %.0f%%", std::fabs(ox) * 100.f);
        snprintf(lines[n++], sizeof lines[0], "PITCH  %.0f%%", std::fabs(oy) * 100.f);
    } else {
        snprintf(lines[n++], sizeof lines[0], "TO THE GAME  %.0f%%", std::min(1.f, std::sqrt(ox * ox + oy * oy)) * 100.f);
    }
    const float lh = ImGui::GetFontSize() * 1.35f;
    for (int i = 0; i < n; i++)
        dl->AddText(ImVec2(c.x + r + 24.f * s_ui, c.y + (float(i) - float(n) * 0.5f) * lh + lh * 0.12f), i ? kText : kDim, lines[i]);
}

// Port 1's triggers, like Dolphin's controller page: how far each is pulled, where it clicks (the
// tick), the click lighting up, and what the game gets
// (its PADClamp reads 30 and less as nothing and 170 as all: (v - 30) / 140).
void triggerMeter() {
    static input::TriggerView v{};
    static bool pad = false;
    static u64 lastTb = 0;
    if (const u64 now = tbNow(); now - lastTb > kTbClock / 120) {  // (read once a frame at most)
        lastTb = now;
        input::TriggerView n{};
        const int got = input::port1Triggers(n);
        if (got > 0) v = n;
        if (got >= 0) pad = got > 0;  // (-1: the input thread is scanning - the last reading)
    }
    if (static const char* test = getenv("R2_TRIGGER_METER_TEST"); test) {  // "l,r" travel (screenshots)
        float l = 0.f, r = 0.f;
        if (sscanf(test, "%f,%f", &l, &r) == 2) {
            pad = true;
            const float t[2] = {l, r};
            for (int i = 0; i < 2; i++) {
                v.travel[i] = t[i];
                v.clickAt[i] = 0.95f;
                v.click[i] = v.clickAt[i] > 0.f && t[i] >= v.clickAt[i];
                const float full = v.clickAt[i] > 0.f ? v.clickAt[i] : 1.f;
                v.analog[i] = v.click[i] ? 180 : t[i] <= 0.04f ? 0 : u8(std::lround(30.f + (t[i] - 0.04f) / (full - 0.04f) * 140.f));
            }
        }
    }
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = ImGui::GetFrameHeight(), gap = 6.f * s_ui, right = p0.x + ImGui::GetContentRegionAvail().x;
    meterPlate(pad ? 2.f * h + gap : h, pad ? "" : "Connect a controller to see its triggers here.");
    if (!pad) return;
    static const char* const kNames[2] = {"L trigger (items)", "R trigger (weapons)"};
    const float textW = ImGui::CalcTextSize("100%   GAME 100%").x, tagW = ImGui::CalcTextSize("CLICK").x + 12.f * s_ui;
    const float x0 = p0.x + 20.f * s_ui + ImGui::CalcTextSize(kNames[1]).x + 30.f * s_ui;
    const float x1 = std::max(x0 + 60.f * s_ui, right - textW - tagW - 56.f * s_ui);
    for (int i = 0; i < 2; i++) {
        const ImVec2 p(p0.x, p0.y + float(i) * (h + gap));
        const float cy = p.y + h * 0.5f;
        dl->AddText(ImVec2(p.x + 20.f * s_ui, cy - ImGui::GetFontSize() * 0.5f), kText, kNames[i]);
        const float th = 12.f * s_ui, t = std::clamp(v.travel[i], 0.f, 1.f), fx = x0 + (x1 - x0) * t;
        dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(x1, cy + th * 0.5f), kTrack, th * 0.3f);
        if (t > 0.f) {
            const ImU32 a = v.click[i] ? IM_COL32(255, 120, 60, 255) : alpha(kAmber, 200);
            const ImU32 b = v.click[i] ? IM_COL32(255, 70, 40, 255) : kGold;
            dl->AddRectFilledMultiColor(ImVec2(x0, cy - th * 0.5f), ImVec2(fx, cy + th * 0.5f), a, b, b, a);
        }
        if (v.clickAt[i] > 0.f) {  // where the click is
            const float cx = x0 + (x1 - x0) * v.clickAt[i];
            dl->AddLine(ImVec2(cx, cy - th * 1.1f), ImVec2(cx, cy + th * 1.1f), alpha(kText, 200), 2.f * s_ui);
        }
        dl->AddRect(ImVec2(x0, cy - th * 0.5f), ImVec2(x1, cy + th * 0.5f), alpha(kGold, 90), th * 0.3f, 0, 1.f);
        const float game = std::clamp((float(v.analog[i]) - 30.f) / 140.f, 0.f, 1.f);
        char buf[64];
        snprintf(buf, sizeof buf, "%3.0f%%   GAME %3.0f%%", t * 100.f, game * 100.f);
        const float tx = x1 + 18.f * s_ui;
        dl->AddText(ImVec2(tx, cy - ImGui::GetFontSize() * 0.5f), kDim, buf);
        // the click (from the trigger, or LB / RB with the option)
        const char* tag = "CLICK";
        const ImVec2 ts = ImGui::CalcTextSize(tag);
        const float bx = tx + textW + 14.f * s_ui, pad2 = 6.f * s_ui;
        const ImVec2 b0(bx, cy - ts.y * 0.5f - 2.f * s_ui), b1(bx + ts.x + 2.f * pad2, cy + ts.y * 0.5f + 2.f * s_ui);
        if (v.click[i]) dl->AddRectFilled(b0, b1, IM_COL32(255, 90, 50, 230), 3.f * s_ui);
        dl->AddRect(b0, b1, v.click[i] ? IM_COL32(255, 160, 120, 255) : alpha(kDim, 90), 3.f * s_ui, 0, 1.f);
        dl->AddText(ImVec2(bx + pad2, cy - ts.y * 0.5f), v.click[i] ? IM_COL32(255, 255, 255, 255) : alpha(kDim, 140), tag);
    }
}

// a bar from lo to hi percent (steps of `step` from the controller / keys, any value by mouse)
bool percentRow(const char* text, int& v, const char* help, int lo = 0, int hi = 100, int step = 5,
                const char* format = "%d%%", const char* atLowest = nullptr) {
    const bool sel = rowBegin(text, help);
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    ImGui::PushID(text);
    ImGui::InvisibleButton("##bar", ImVec2(w, h));
    const bool active = ImGui::IsItemActive(), hot = ImGui::IsItemHovered();
    ImGui::PopID();
    char buf[32];
    snprintf(buf, sizeof buf, format, hi);
    const float numW = ImGui::CalcTextSize(buf).x + 30.f * s_ui;  // (as wide as the most it can say)
    const float x0 = p.x + 22.f * s_ui, x1 = b.x - numW - 6.f * s_ui, cy = p.y + h * 0.5f;
    int nv = v;
    if (active)
        nv = lo + int(std::lround(std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.f, 1.f) * float(hi - lo)));
    if (sel && s_in.dx > 0) nv = std::min(hi, lo + ((v - lo) / step + 1) * step);
    if (sel && s_in.dx < 0) nv = std::max(lo, lo + ((v - lo + step - 1) / step - 1) * step);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    valueFrame(dl, p, b, sel, hot || active);
    const float th = 7.f * s_ui, fx = x0 + (x1 - x0) * float(nv - lo) / float(hi - lo);
    dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(x1, cy + th * 0.5f), sel ? alpha(kInk, 80) : kTrack, th * 0.5f);
    for (int i = 1; i < 10; i++) {
        const float x = x0 + (x1 - x0) * float(i) / 10.f;
        dl->AddLine(ImVec2(x, cy - th * 1.3f), ImVec2(x, cy + th * 1.3f), alpha(sel ? kInk : kDim, 70), 1.f);
    }
    if (nv > lo) {
        if (sel) dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(fx, cy + th * 0.5f), IM_COL32(8, 74, 42, 255), th * 0.5f);
        else dl->AddRectFilledMultiColor(ImVec2(x0, cy - th * 0.5f), ImVec2(fx, cy + th * 0.5f), alpha(kAmber, 200), kGold, kGold, alpha(kAmber, 200));
    }
    dl->AddCircleFilled(ImVec2(fx, cy), th * 1.35f, sel ? kInk : kText, 20);
    if (sel) dl->AddCircleFilled(ImVec2(fx, cy), th * 0.6f, kGold, 16);
    if (atLowest && nv == lo) snprintf(buf, sizeof buf, "%s", atLowest);  // ("OFF")
    else snprintf(buf, sizeof buf, format, nv);
    valueText(dl, ImVec2(b.x - numW, p.y), b, buf, valueCol(sel), 4.f * s_ui);
    if (nv == v) return false;
    v = nv;
    return true;
}

// gyro sensitivity: percent in steps of 10
bool gyroSpeedRow(const char* text, int& v, const char* help) {
    const bool sel = rowBegin(text, help);
    char buf[16];
    snprintf(buf, sizeof buf, "%d%%", v);
    int step = selector(text, buf, v > settings::kGyroSpeedMin, v < settings::kGyroSpeedMax, sel);
    if (sel) step += s_in.dx;
    const int nv = std::clamp(v + step * 10, settings::kGyroSpeedMin, settings::kGyroSpeedMax);
    if (nv == v) return false;
    v = nv;
    return true;
}

// a button with a caption; true when pressed (click or A). alert: it waits for its second press.
bool buttonRow(const char* text, const char* caption, const char* help, ImU32 captionCol = kText, bool alert = false) {
    const bool sel = rowBegin(text, help);
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    ImGui::PushID(text);
    const bool clicked = ImGui::InvisibleButton("##button", ImVec2(w, h));
    const bool hot = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    s_alertCell = alert;
    valueFrame(dl, p, b, sel, hot);
    const ImU32 col = valueCol(sel, captionCol);
    s_alertCell = false;
    valueText(dl, p, b, caption, col, 34.f * s_ui);
    const float ah = h * 0.15f, x = b.x - 20.f * s_ui, cy = p.y + h * 0.5f;  // (it does something, it holds no value)
    dl->AddTriangleFilled(ImVec2(x + ah, cy), ImVec2(x - ah * 0.7f, cy - ah * 1.2f), ImVec2(x - ah * 0.7f, cy + ah * 1.2f),
                          sel ? col : alpha(kDim, 130));
    return clicked || (sel && s_in.accept);
}

// a heading: a red marker, the text in green, a rule after it
void heading(const char* text) {
    if (ImGui::GetCursorPosY() > 20.f * s_ui) ImGui::Dummy(ImVec2(0, 8.f * s_ui));  // (not over the page's first)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float px = 23.f * s_ui;
    dl->AddRectFilled(ImVec2(p0.x, p0.y + px * 0.12f), ImVec2(p0.x + 9.f * s_ui, p0.y + px * 0.94f), kAlert);
    const ImVec2 p(p0.x + 20.f * s_ui, p0.y);
    drawText(dl, s_font, px, p, kGold, text, 3.f * s_ui);
    const float w = textWidth(s_font, px, text, 3.f * s_ui) + 20.f * s_ui, x1 = p0.x + ImGui::GetContentRegionAvail().x;
    const float y = p.y + px * 0.55f;
    dl->AddLine(ImVec2(p0.x + w + 16.f * s_ui, y), ImVec2(x1, y), alpha(kGold, 70), 1.f);
    dl->AddLine(ImVec2(x1 - 46.f * s_ui, y), ImVec2(x1, y), alpha(kGold, 160), 3.f * s_ui);
    ImGui::Dummy(ImVec2(0, px + 3.f * s_ui));
}

// ---------------------------------------------------------------------------------------
// pages
// ---------------------------------------------------------------------------------------
bool s_changed = false, s_display = false;
float s_touchScroll = 0.f;  // points a finger dragged the page since the last frame (menuTouchScroll)
bool s_confirmQuit = false;   // quitting asks for a second press
bool s_confirmImportSaves = false;  // (Saves > IMPORT: a second press chooses the .zip)
bool s_confirmReset = false;  // so does resetting
bool s_confirmLauncher = false;  // and going back to the launcher

// a button that asks for a second press (the selection moving away cancels it)
bool confirmRow(const char* text, const char* caption, const char* again, bool& armed, const char* help) {
    const int row = s_row;
    const bool pressed = buttonRow(text, armed ? again : caption, help, armed ? kAmber : kText, armed);
    if (s_rowSel[s_section] != row) armed = false;
    if (!pressed) return false;
    if (!armed) {
        armed = true;
        return false;
    }
    armed = false;
    return true;
}

// (the game disc's page and the browser come further down)
bool discReady();
bool discSecondFound();
void discPageOpen();
void pageDisc();
bool discPageShown();
bool discBrowserShown();
std::string discRowText();
void pageBrowse(settings::Settings& s);

// --- updates (update.cpp): a newer release, its download and install, the restart into it ---
void infoRow(const char* text, const std::string& value, const char* help, ImU32 col);  // (below)
void openUrl(const std::string& url) {
    if (automatedRun()) {  // (a test opens no windows)
        logf("menu", "would open %s", url.c_str());
        return;
    }
    bool opened = false;
    onThreadStack([&] { opened = SDL_OpenURL(url.c_str()); });  // (Android: through Java)
    if (!opened) logf("menu", "cannot open %s: %s", url.c_str(), SDL_GetError());
    else logf("menu", "opened %s", url.c_str());
}

// the launcher's GAME > Buy Me a Coffee: the project's support page (the README's badge)
constexpr const char* kSupportUrl = "https://buymeacoffee.com/rengar";

bool s_confirmUpdateRestart = false;

void restartIntoUpdate() {
    logf("menu", "restarting into Twin Snakes Decomp %s", update::status().latest.c_str());
    setRestartProgram(update::restartProgram());
    if (s_launcher) restartGame(true);  // (returns only if it could not start the new version)
    else resetGame(true);
}

// a bar that only shows progress (not a value to change)
void progressRow(const char* text, float fraction, const std::string& caption, const char* help) {
    rowBegin(text, help);
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    ImGui::Dummy(ImVec2(w, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float capW = std::min(ImGui::CalcTextSize(caption.c_str()).x + 28.f * s_ui, w * 0.6f);
    const float x0 = p.x + 18.f * s_ui, x1 = b.x - capW, cy = p.y + h * 0.5f, th = 10.f * s_ui;
    dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(x1, cy + th * 0.5f), kTrack, th * 0.3f);
    const float fx = x0 + (x1 - x0) * std::clamp(fraction, 0.f, 1.f);
    if (fx > x0) dl->AddRectFilledMultiColor(ImVec2(x0, cy - th * 0.5f), ImVec2(fx, cy + th * 0.5f), alpha(kAmber, 200), kGold, kGold, alpha(kAmber, 200));
    valueText(dl, ImVec2(x1, p.y), b, caption.c_str(), kText, 8.f * s_ui);
}

void updateSection() {
    using P = update::Phase;
    const update::Status u = update::status();
    if (u.phase != P::Available && u.phase != P::Downloading && u.phase != P::Installing && u.phase != P::Ready &&
        u.phase != P::Failed && u.phase != P::Updated)
        return;
    char buf[192];
    switch (u.phase) {
    case P::Available:
        snprintf(buf, sizeof buf, "Twin Snakes Decomp %s is out (you have %s)", u.latest.c_str(), update::version());
        infoRow("New version", buf, "A newer Twin Snakes Decomp is on GitHub. Its release notes say what changed.", kAmber);
        if (u.canInstall) {
            if (buttonRow("Update", "DOWNLOAD AND INSTALL",
                          "Downloads the new version, checks it and puts it in place of this one; then Twin Snakes Decomp restarts "
                          "into it. Your settings, controls, memory card, save states and texture packs stay as they are "
                          "(save states only load into the version that made them).",
                          kAmber))
                update::install();
        } else if (buttonRow("Update", "OPEN THE DOWNLOAD PAGE",
                             "This copy of Twin Snakes Decomp cannot replace itself (built from source, or not the release download): "
                             "get the new version from its release page.",
                             kAmber)) {
            openUrl(u.pageUrl);
        }
        break;
    case P::Downloading: {
        const float frac = u.total ? float(double(u.got) / double(u.total)) : 0.f;
        snprintf(buf, sizeof buf, "%.0f / %.0f MB", double(u.got) / 1e6, double(u.total) / 1e6);
        progressRow("Downloading", frac, buf, "The new version is downloading. You can keep playing meanwhile.");
        break;
    }
    case P::Installing:
        infoRow("Installing", "Checking the download and putting it in place...", "Almost done.", kText);
        break;
    case P::Ready:
        snprintf(buf, sizeof buf, "RESTART INTO %s", u.latest.c_str());
        if (s_launcher ? buttonRow("Update installed", buf, "Twin Snakes Decomp restarts into the new version.", kAmber)
                       : confirmRow("Update installed", buf, "PRESS AGAIN: RESTART", s_confirmUpdateRestart,
                                    "Twin Snakes Decomp restarts into the new version, in the launcher. What the game saved to its "
                                    "memory card and your save states are kept; progress since the last save is not. Or keep "
                                    "playing: the next start is the new version."))
            restartIntoUpdate();
        break;
    case P::Failed: {
        ImGui::PushStyleColor(ImGuiCol_Text, vec(kAmber));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
        ImGui::TextUnformatted(("The update did not work. " + u.error).c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (buttonRow("Update", "TRY AGAIN", "Download and install the new version again.", kAmber)) update::install();
        break;
    }
    case P::Updated:
        snprintf(buf, sizeof buf, "Twin Snakes Decomp %s (updated from %s)", u.latest.c_str(), u.from.c_str());
        infoRow("Updated", buf, "This is the new version. Its release notes say what changed.", kGold);
        break;
    default:
        break;
    }
    if (!u.pageUrl.empty() && buttonRow("What's new", "RELEASE NOTES", "Opens the release's page on GitHub in your browser."))
        openUrl(u.pageUrl);
}

// R2_UPDATE_TEST=install (tests): restart into the update as soon as it is in place
void updatePoll() {
    static const bool autoRestart = getenv("R2_UPDATE_TEST") && !strcmp(getenv("R2_UPDATE_TEST"), "install");
    static bool done = false;
    if (autoRestart && !done && update::status().phase == update::Phase::Ready) {
        done = true;
        restartIntoUpdate();
    }
}

// --- save sync (save_sync.cpp, the shared recomp-saves engine): shown only when save_server.json
// set it up ---------------------------------------------------------------------------------------
bool s_confirmKeepLocal = false, s_confirmUseServer = false;

// a paragraph across the page
void wrappedText(const std::string& text, ImU32 col) {
    ImGui::PushStyleColor(ImGuiCol_Text, vec(col));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void saveSyncSection() {
    using P = recomp_saves::Phase;
    const recomp_saves::SyncStatus st = recomp_saves::status();
    if (st.phase == P::Off) return;
    heading("SAVE SYNC");
    switch (st.phase) {
    case P::Conflict: {
        wrappedText(st.text, kAmber);
        infoRow("This device", st.localWhen.empty() ? std::string("its memory card") : "saved " + st.localWhen,
                "The save on this device's memory card, and when it last changed.", kText);
        std::string server = (st.serverDevice.empty() ? std::string("?") : st.serverDevice) + ", " + st.serverWhen;
        if (!st.serverNote.empty()) server += ", " + st.serverNote;
        infoRow("Server", server,
                "The newest save on the save server: the device that uploaded it, when, and where Snake was when the "
                "game saved it.",
                kText);
        if (confirmRow("Keep this device's save", "UPLOAD THIS ONE", "PRESS AGAIN: UPLOAD", s_confirmKeepLocal,
                       "This device's memory card goes to the server, and the other devices get it at their next start. "
                       "The server keeps the other save in its history."))
            recomp_saves::keepLocal();
        if (st.booted ? confirmRow("Use the server's save", "AT THE NEXT START", "PRESS AGAIN: NEXT START", s_confirmUseServer,
                                   "The game has already read this device's memory card: the server's save replaces it "
                                   "at the next start (quit and start Twin Snakes Decomp again). A copy of this device's "
                                   "card goes to save-sync/backups first.")
                      : confirmRow("Use the server's save", "DOWNLOAD IT", "PRESS AGAIN: DOWNLOAD", s_confirmUseServer,
                                   "The server's save replaces this device's memory card before the game starts. A copy "
                                   "of this device's card goes to save-sync/backups first."))
            recomp_saves::useServer();
        break;
    }
    case P::Offline:
    case P::Failed:
        wrappedText(st.text, kAmber);
        if (recomp_saves::active() &&
            buttonRow("Save server", "TRY AGAIN", "Asks the save server again now.", kAmber))
            recomp_saves::retry();
        break;
    default:  // checking, up to date, uploading, downloading
        wrappedText(st.text, st.phase == P::Synced ? kText : kHolo);
        break;
    }
    if (!savesync::coversRunningRelease())
        wrappedText("Save sync covers the USA release's memory card. This disc is another release: its card stays on "
                    "this device.",
                    kDim);
}

void setOpen(bool open);  // (below)

bool placeRow(const char* text, int& v, const char* help);  // (below)

void pageGame(settings::Settings& s) {
    if (discBrowserShown()) {
        pageBrowse(s);
        return;
    }
    if (discPageShown()) {
        pageDisc();
        return;
    }
    updateSection();
    if (!s_launcher) {  // in play: what is wanted most, first (issue #27)
#ifdef __ANDROID__
        if (state::hasSuspend()) {  // (the app was left in play last time: its suspend state)
            const std::string when = state::slotInfo(state::kSuspendSlot);
            const std::string caption = "RESUME" + (when.empty() ? std::string() : "   " + when);
            if (buttonRow("Where you left off", caption.c_str(),
                          "The game as it was when you last left the app (Home, another app, a call): "
                          "it goes on from there.",
                          kAmber)) {
                state::resumeSuspend();
                setOpen(false);
            }
        }
#endif
        if (buttonRow("Resume", "BACK TO THE GAME", "Close this menu and go on playing.", kAmber)) setOpen(false);
        {
            settings::Settings& st = settings::get();
            const bool sel = rowBegin("State slot", "The slot the save state buttons below and the hotkeys use.");
            const std::string info = state::slotInfo(st.stateSlot);
            char buf[64];
            snprintf(buf, sizeof buf, "SLOT %d   %s", st.stateSlot, info.empty() ? "EMPTY" : info.c_str());
            const int cur = st.stateSlot - 1;
            const int next = choiceStep(cur, state::kSlots, selector("qslot", buf, cur > 0, cur < state::kSlots - 1, sel), sel);
            if (next != cur) {
                st.stateSlot = next + 1;
                s_changed = true;
            }
        }
        if (buttonRow("Save state", "SAVE", "Saves the game as it is right now into the slot.")) {
            state::request(state::Op::Save, settings::get().stateSlot);
            setOpen(false);
        }
        if (buttonRow("Load state", "LOAD", "Puts the game back the way it was saved in the slot.")) {
            state::request(state::Op::Load, settings::get().stateSlot);
            setOpen(false);
        }
    }
    {   // (the launcher: right after the update; in play: after the quick rows; a line under it, where it shows)
        const float y = ImGui::GetCursorPosY();
        saveSyncSection();
        if (ImGui::GetCursorPosY() > y) {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + 4.f * s_ui), ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + 4.f * s_ui), alpha(kGold, 70), 1.f);
            ImGui::Dummy(ImVec2(0.f, 8.f * s_ui));
        }
    }
    if (s_launcher) {
        if (buttonRow("Start game", discReady() ? "LAUNCH" : "CHOOSE THE DISC FIRST",
                      "Start Twin Snakes with these settings. The controller's START button does this from any page.",
                      kAmber)) {
            if (discReady()) {
                logf("menu", "launcher: start");
                s_launch = true;
            } else {
                discPageOpen();
            }
        }
    } else {
        if (confirmRow("Reset game", "RESET", "PRESS AGAIN: RESET", s_confirmReset,
                       "Start the game over from the boot screen, like the console's reset button. What the game saved to "
                       "its memory card and your save states are kept; progress since the last save is not.")) {
            logf("menu", "reset");
            resetGame();
        }
        if (confirmRow("Back to launcher", "RESTART", "PRESS AGAIN: RESTART", s_confirmLauncher,
                       "Start over in the launcher, where every setting can be changed before the game starts. The "
                       "memory card and your save states are kept; progress since the last save is not.")) {
            logf("menu", "back to launcher");
            resetGame(true);
        }
    }
    if (buttonRow("Game discs", discRowText().c_str(),
                  s_launcher ? "Your Twin Snakes disc images, disc 1 and disc 2: where they are, or choose others. They "
                               "can be in different folders. The game uses both at once and never asks for a disc."
                             : "Your Twin Snakes disc images, disc 1 and disc 2: where they are, or choose others, from the "
                               "next start. The game uses both at once and never asks for a disc.",
                  discReady() && discSecondFound() ? kText : kAmber))
        discPageOpen();
    {
        const bool sel = rowBegin("Language",
                                  "The language of the game's text and subtitles: menus, codec calls, cutscenes. The game "
                                  "picks it as it starts, so a change applies from the next start. The voices are English. "
                                  "As on the disc: the release's own (USA and Europe English, Japan Japanese).");
        static const char* const kNames[] = {"AS ON THE DISC", "ENGLISH", "FRENCH", "GERMAN", "ITALIAN", "SPANISH", "JAPANESE"};
        static_assert(std::size(kNames) == settings::kLanguageCount);
        const int n = settings::kLanguageCount;
        const int cur = std::clamp(s.language, 0, n - 1);
        const int next = choiceStep(cur, n, selector("language", kNames[cur], cur > 0, cur < n - 1, sel), sel);
        if (next != cur) {
            s.language = next;
            s_changed = true;
        }
    }
    if (toggleRow("Show launcher at start", s.launcher,
                  s_launcher ? "Off: from the next start Twin Snakes Decomp goes straight into the game. The launcher comes back "
                               "with this switch in the in-game menu (F1 or the controller's Back)."
                             : "On: Twin Snakes Decomp opens the launcher before the game starts. Off: straight into the game."))
        s_changed = true;
    if (update::launcherManaged()) {  // (started from RecompLauncher: it installs new versions)
        const std::string help = std::string("RecompLauncher keeps Twin Snakes Decomp up to date: it installs new versions itself. "
                                             "This is Twin Snakes Decomp ") +
                                 update::version() + ".";
        infoRow("Updates", "RECOMPLAUNCHER", help.c_str(), kText);
    } else {
        const std::string help = std::string("At start, Twin Snakes Decomp asks GitHub whether a newer version is out, and offers it at "
                                             "the top of this page. Off: it never asks. This is Twin Snakes Decomp ") +
                                 update::version() + ".";
        if (toggleRow("Check for updates", s.checkUpdates, help.c_str())) {
            s_changed = true;
            if (s.checkUpdates) update::check();
        }
    }
#ifndef __ANDROID__
    {
        // Discord Rich Presence (discord.cpp): on and off at once
        const std::string help = "Your Discord profile shows that you're playing Twin Snakes Decomp, the area Snake is in and "
                                 "for how long. It needs the Discord app open on this PC; nothing else is sent anywhere. " +
                                 discord::statusText();
        if (toggleRow("Discord Rich Presence", s.discordPresence, help.c_str())) s_changed = true;
    }
#endif
    if (s_launcher && buttonRow("Buy Me a Coffee", "SUPPORT",
                                "Twin Snakes Decomp is free. To support its development, this opens its Buy Me a Coffee "
                                "page in your browser.")) {
        logf("menu", "launcher: opening Buy Me a Coffee");
        openUrl(kSupportUrl);
    }
#ifdef __ANDROID__
    {
        // the session logs, to another app: a bug report needs them, and Android keeps them in a
        // folder other apps and a file manager may not reach (Android/data)
        const bool crashed = previousSessionCrashed();
        if (buttonRow("Logs", crashed ? "SHARE (LAST TIME CRASHED)" : "SHARE",
                      "Sends this session's log and the one before to another app (Discord, mail, a drive...), as a bug "
                      "report asks for. They list the settings, the device and what the game did; the one before tells "
                      "what happened if the game closed by itself.",
                      crashed ? IM_COL32(255, 160, 120, 255) : kText)) {
            std::vector<std::string> paths{sessionLogPath()};
            if (!previousLogPath().empty()) paths.push_back(previousLogPath());
            logf("menu", "logs: sharing %zu", paths.size());
            android::shareLogs(paths);
        }
        if (buttonRow("Save logs", "SAVE",
                      "Saves the same logs into one .zip on this phone, where you choose (Downloads, a folder, a drive), "
                      "to send later or keep.")) {
            std::vector<std::string> paths{sessionLogPath()};
            if (!previousLogPath().empty()) paths.push_back(previousLogPath());
            logf("menu", "logs: saving %zu", paths.size());
            android::saveLogs(paths);
        }
        // the memory card and the save states, to a .zip and back (a backup, another phone)
        if (buttonRow("Back up saves", "EXPORT",
                      "Writes the memory card (the game's own saves) and your save states into one .zip, where you "
                      "choose: Google Drive, Downloads, a USB stick. Android removes them with the app otherwise.")) {
            logf("menu", "saves: export");
            android::exportSaves();
        }
        if (confirmRow("Restore saves", "IMPORT", "PRESS AGAIN: CHOOSE THE .ZIP", s_confirmImportSaves,
                       "Brings back the saves from a .zip made with EXPORT. The game restarts with them; the saves "
                       "they replace are kept in the backup folder next to them.")) {
            logf("menu", "saves: import");
            android::importSaves();
        }
    }
#endif
    if (confirmRow("Quit to desktop", "QUIT", "PRESS AGAIN: QUIT", s_confirmQuit,
                   "Close Twin Snakes Decomp. What the game saved to its memory card and your save states are kept; progress since the "
                   "last save is not.")) {
        logf("menu", "quit to desktop");
#ifdef __ANDROID__
        state::dropSuspend();  // (the player ended the session: nothing to resume next time)
#endif
        quitToDesktop();
    }
}

void pageGameplay(settings::Settings& s) {
    {  // the camera in play (fps_mode.cpp): the game's, first person, over the shoulder
        const bool sel = rowBegin("Camera",
                                  "HIGHLY EXPERIMENTAL: FIRST PERSON plays from Snake's eyes, OVER THE SHOULDER from behind "
                                  "him. The right stick or the mouse looks around, and he moves and aims where you look. "
                                  "THE GAME'S: the game's own cameras.");
        const int cur = std::clamp(s.fpsMode, 0, 2);
        static const char* const names[] = {"THE GAME'S", "FIRST PERSON", "OVER THE SHOULDER"};
        const int next = choiceStep(cur, 3, selector("fpsmode", names[cur], cur > 0, cur < 2, sel), sel);
        if (next != cur) {
            s.fpsMode = next;
            s_changed = true;
        }
        if (s.fpsMode)
            wrappedText("HIGHLY EXPERIMENTAL: the game was not made for this camera. Expect rough edges.", IM_COL32(240, 96, 88, 255));
    }
    if (s.fpsMode) {  // its controls on a controller (input.cpp shooterPad)
        const bool sel = rowBegin("Camera controls",
                                  "SHOOTER: L2 aims, R2 fires (and grabs with bare hands), L1 the items, R1 the weapons (a tap changes, "
                                  "held opens the window), R3 the game's first-person view; with the mouse, right aims and left fires. "
                                  "THE GAME'S: the usual controls.");
        const int cur = s.fpsShooter ? 0 : 1;
        static const char* const names[] = {"SHOOTER", "THE GAME'S"};
        const int next = choiceStep(cur, 2, selector("fpscontrols", names[cur], cur > 0, cur < 1, sel), sel);
        if (next != cur) {
            s.fpsShooter = next == 0;
            s_changed = true;
        }
        if (s.fpsMode == 2 && percentRow("Shoulder distance", s.shoulderDistance,
                                         "How far behind Snake the over-the-shoulder view sits. With a wall behind him it comes "
                                         "as near as the wall lets it.", 40, 400, 5, "%d CM"))
            s_changed = true;
        {
            const bool rsel = rowBegin("Reticle", "The dot in the picture's middle, where Snake looks and shoots: always there, only "
                                                  "while a weapon is aimed, or never.");
            const int rcur = std::clamp(s.fpsReticle, 0, 2);
            static const char* const rnames[] = {"ALWAYS", "WHILE AIMING", "OFF"};
            const int rnext = choiceStep(rcur, 3, selector("fpsreticle", rnames[rcur], rcur > 0, rcur < 2, rsel), rsel);
            if (rnext != rcur) {
                s.fpsReticle = rnext;
                s_changed = true;
            }
        }
        if (s.fpsMode == 1 && toggleRow("Snake's body", s.fpsBody,
                      "Draw Snake's own body in first-person mode, so looking down shows him. The game's animations were "
                      "not made for a first-person view: his raised arm, his swinging arms and his leaning head can cross "
                      "the view. Off: none of him, as in the game's own first-person view."))
            s_changed = true;
    }
    if (toggleRow("First-person view: switch", s.firstPersonToggle,
                  "The button for the game's first-person view turns it on, and off again with the next press. Off: the "
                  "view lasts while the button is held, as in the game."))
        s_changed = true;
    if (toggleRow("Pause in this menu", s.pauseInMenu,
                  "The game holds still while this menu is open in play: no time passes for it, sound stops, and it "
                  "goes on where it was when the menu closes. Off: the game keeps running behind the menu."))
        s_changed = true;
    if (toggleRow("Fast loading", s.fastDisc,
                  "Disc reads at SSD speed instead of the GameCube drive's 3 MB/s: areas load sooner. What the game "
                  "streams as it plays (cutscenes, the credits' movie, music and voices) still comes at the drive's "
                  "speed: the game is timed for it (faster, it crashed in the credits)."))
        s_changed = true;
    if (toggleRow("Keep mouse in window", s.confineMouse,
                  "Playing with the keyboard and mouse, the mouse pointer stays inside the game's window: it cannot "
                  "wander onto another monitor, and a click at the screen's edge cannot land on a window behind the "
                  "game. Menus, Alt + Tab and a controller let it go."))
        s_changed = true;
    if (toggleRow("Vent silhouette", s.crawlShade,
                  "Crawling into a vent or under a wall, the game darkens the first-person view toward the edges of "
                  "the screen with a soft dark ring. Off: the ring is removed and the view stays clear."))
        s_changed = true;
    if (placeRow("In-game time", s.gameTime,
                 "The game's own play time while you play: the one its saves and the results screen show, "
                 "standing still where the game does not count. For speedruns; choose where it sits."))
        s_changed = true;
    // Psycho Mantis (hle_game.cpp hle_MantisReadCard; input.cpp: the port)
    {
        const bool sel = rowBegin("Controller port",
                                  "The GameCube port your controller and keyboard are plugged into. The game is played "
                                  "on port 1, but Psycho Mantis reads the mind of a player there: when the game hints "
                                  "at it, move to port 2 (3 and 4 work too), and back to port 1 after the fight. "
                                  "Every start is on port 1.");
        static const char* const kNames[] = {"PORT 1", "PORT 2", "PORT 3", "PORT 4"};
        const int cur = std::clamp(s.controllerPort, 1, 4) - 1;
        const int next = choiceStep(cur, 4, selector("ctrlport", kNames[cur], cur > 0, cur < 3, sel), sel);
        if (next != cur) {
            s.controllerPort = next + 1;
            s_changed = true;
        }
    }
    {
        const bool sel = rowBegin("Card Mantis reads",
                                  "Psycho Mantis looks at your memory card and talks about the games he finds saves "
                                  "of: Super Smash Bros. Melee, Super Mario Sunshine, The Wind Waker and Eternal "
                                  "Darkness. Choose what he finds, or no memory card at all (he has a line for that "
                                  "too). As on the card: what this port's memory card holds.");
        static const char* const kNames[] = {"AS ON THE CARD", "SMASH BROS. MELEE", "MARIO SUNSHINE", "THE WIND WAKER",
                                             "ETERNAL DARKNESS", "ALL FOUR", "NO MEMORY CARD"};
        static_assert(std::size(kNames) == settings::kMantisCardCount);
        const int n = settings::kMantisCardCount;
        const int cur = std::clamp(s.mantisCard, -1, n - 2) + 1;
        const int next = choiceStep(cur, n, selector("mantiscard", kNames[cur], cur > 0, cur < n - 1, sel), sel);
        if (next != cur) {
            s.mantisCard = next - 1;
            s_changed = true;
        }
    }
    {
        const bool sel = rowBegin("Saves Mantis counts",
                                  "Psycho Mantis also says how often you save: more than 8 saves is one thing, 8 or "
                                  "fewer another. As played: the game's own count. The count the end-of-game rank "
                                  "uses stays as it is.");
        static const char* const kNames[] = {"AS PLAYED", "FEW (8 OR FEWER)", "MANY (MORE THAN 8)"};
        const int cur = std::clamp(s.mantisSaves, -1, 1) + 1;
        const int next = choiceStep(cur, 3, selector("mantissaves", kNames[cur], cur > 0, cur < 2, sel), sel);
        if (next != cur) {
            s.mantisSaves = next - 1;
            s_changed = true;
        }
    }
    infoRow("Meryl's frequency", "140.15",
            "Meryl's codec frequency, printed on the back of the game's case: when the game asks you to contact "
            "her, tune the codec to 140.15 and call.",
            kText);
#ifdef __ANDROID__
    if (toggleRow("Suspend in the background", s.autoSuspend,
                  "Leaving the app during the game - in play, a cutscene or the codec (Home, another app, a call, the "
                  "screen off) - saves the game as it is, and the "
                  "next start offers to resume it, also after Android closed the app. A save state of its own: the "
                  "slots on the GAME tab are left alone."))
        s_changed = true;
    if (toggleRow("Home screen shortcuts", s.homeShortcuts,
                  "Long-press the app's icon for Resume where you left off and Continue from the newest save state.")) {
        s_changed = true;
        android::callVoidWithString("setShortcuts", s.homeShortcuts ? "1" : "0");
    }
#endif
    heading("CINEMATICS");
    if (toggleRow("Skip intro logos", s.skipLogos,
                  "The game starts on the title screen: the logos and the intro movie are skipped. The memory card "
                  "check still asks if your card needs it. (Start skips cutscenes in the game itself.)"))
        s_changed = true;
    if (toggleRow("Skip credits", s.skipCredits,
                  "At the end of the game the staff roll (over five minutes, and Start does not skip it) ends at "
                  "once: the game goes straight on to the scenes after it and the results."))
        s_changed = true;
    if (toggleRow("Skip the mission log", s.skipMissionLog,
                  "After a save loads, the game does not ask \"Read Mission Log?\": it goes straight on to where you "
                  "saved."))
        s_changed = true;
    {
        const bool sel = rowBegin("Letterbox",
                                  "The black bars of cutscenes and the game's event cameras. Remove: they are left out and "
                                  "the whole picture shows - the game draws it all behind them, also what they were "
                                  "meant to hide (the edges of a set). Fill: in widescreen the picture between them is "
                                  "zoomed to the screen's height and opens up at the sides, framed as the game framed "
                                  "it (at 4:3 the bars stay). Subtitles then sit over the picture.");
        static const char* const kNames[] = {"KEEP", "REMOVE", "FILL THE SCREEN"};
        const int cur = std::clamp(s.noLetterbox, 0, 2);
        const int next = choiceStep(cur, 3, selector("letterbox", kNames[cur], cur > 0, cur < 2, sel), sel);
        if (next != cur) {
            s.noLetterbox = next;
            s_changed = true;
        }
    }
}

// --- speedrun displays (issue #64) ----------------------------------------------------------------------
// The game's own play time and the controls as the game gets them, each at a place the player picks,
// over the game (not over this menu). Both in one place stack; at the top left they start under the
// frame rate. Drawn small, in the screen's margin: at 4:3 the game's own HUD starts ~6% in.
// The controls: the GameCube controller the game reads (after the layout, the keyboard, the dead
// zones), whatever the player holds.
void inputDisplay(ImDrawList* dl, ImVec2 o, float ui) {
    const PadState& p = padState(std::clamp(settings::get().controllerPort, 1, 4) - 1);
    const auto at = [&](float x, float y) { return ImVec2(o.x + x * ui, o.y + y * ui); };
    panel(dl, o, at(236.f, 92.f), 6.f * ui, IM_COL32(5, 16, 10, 170), IM_COL32(2, 7, 4, 190), alpha(kGold, 140), 1.f);
    const auto stick = [&](float cx, float cy, float r, u8 sx, u8 sy, ImU32 col) {
        // (what the game reads: 0x80 centered, at most ~100 either way)
        const float fx = std::clamp(float(int(sx) - 128) / 100.f, -1.f, 1.f), fy = std::clamp(float(int(sy) - 128) / 100.f, -1.f, 1.f);
        const float len = std::max(1.f, std::hypot(fx, fy));
        const ImVec2 c = at(cx, cy), d(c.x + fx / len * r * ui, c.y - fy / len * r * ui);
        dl->AddCircle(c, r * ui, alpha(col, 150), 32, 1.5f * ui);
        dl->AddLine(c, d, alpha(col, 200), 2.f * ui);
        dl->AddCircleFilled(d, r * 0.36f * ui, col, 20);
    };
    const auto letter = [&](float cx, float cy, float r, const char* t, bool on, bool round) {
        const ImVec2 c = at(cx, cy);
        const float hw = (round ? r : r * 1.5f) * ui, hh = r * ui;
        const ImVec2 a(c.x - hw, c.y - hh), b(c.x + hw, c.y + hh);
        if (on) dl->AddRectFilled(a, b, kGold, hh);
        dl->AddRect(a, b, alpha(kGold, on ? 255 : 110), hh, 0, 1.5f * ui);
        const float px = r * 1.45f * ui;
        const ImVec2 ts = (s_font ? s_font : ImGui::GetFont())->CalcTextSizeA(px, FLT_MAX, 0.f, t);
        drawText(dl, s_font, px, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), on ? IM_COL32(4, 14, 8, 255) : alpha(kText, 170), t);
    };
    const auto trigger = [&](float x, const char* t, u8 v, bool click) {  // the pull fills the bar, the click lights its frame
        const ImVec2 a = at(x, 8.f), b = at(x + 62.f, 18.f);
        if (v > 4) dl->AddRectFilled(a, ImVec2(a.x + (b.x - a.x) * std::min(1.f, float(v) / 200.f), b.y), alpha(kGold, 190), 3.f * ui);
        dl->AddRect(a, b, alpha(click ? kAmber : kGold, click ? 255 : 110), 3.f * ui, 0, (click ? 2.5f : 1.5f) * ui);
        drawText(dl, s_font, 12.f * ui, at(x + 66.f, 6.f), click ? kAmber : alpha(kText, 170), t);
    };
    const u16 b = p.connected ? p.buttons : u16(0);
    trigger(10.f, "L", p.triggerL, b & 0x0040);
    trigger(148.f, "R", p.triggerR, b & 0x0020);
    stick(32.f, 55.f, 22.f, p.stickX, p.stickY, kGold);
    stick(124.f, 64.f, 15.f, p.substickX, p.substickY, kAmber);
    // the D-pad
    const auto arm = [&](float x0, float y0, float x1, float y1, bool on) {
        if (on) dl->AddRectFilled(at(x0, y0), at(x1, y1), kGold);
        dl->AddRect(at(x0, y0), at(x1, y1), alpha(kGold, on ? 255 : 110), 0.f, 0, 1.5f * ui);
    };
    arm(74.f, 44.f, 82.f, 54.f, b & 0x0008);
    arm(74.f, 62.f, 82.f, 72.f, b & 0x0004);
    arm(64.f, 54.f, 74.f, 62.f, b & 0x0001);
    arm(82.f, 54.f, 92.f, 62.f, b & 0x0002);
    letter(118.f, 33.f, 8.f, "ST", b & 0x1000, false);
    letter(186.f, 56.f, 13.f, "A", b & 0x0100, true);
    letter(162.f, 72.f, 9.f, "B", b & 0x0200, true);
    letter(213.f, 52.f, 9.f, "X", b & 0x0400, true);
    letter(178.f, 31.f, 9.f, "Y", b & 0x0800, true);
    letter(214.f, 29.f, 7.f, "Z", b & 0x0010, false);
}

// Returns the height taken at the top right (the achievement pop-ups start under it).
float speedrunOverlays(ImDrawList* fg, const settings::Settings& s, float ui, ImVec2 size) {
    float used[settings::kOverlayPlaceCount] = {};
    if (s_open || s_launcher || cinematicSkip()) return 0.f;
    if (s.showFps) used[3] = 34.f * ui;
    const float mx = 8.f * ui, my = 7.f * ui;
    const auto place = [&](int where, float w, float h) {
        const bool top = where <= 3, center = where == 2 || where == 5, right = where == 1 || where == 6;
        const ImVec2 at(center ? (size.x - w) * 0.5f : right ? size.x - mx - w : mx,
                        top ? my + used[where] : size.y - my - used[where] - h);
        used[where] += h + 6.f * ui;
        return at;
    };
    if (const int t = s.gameTime ? gamePlaySeconds() : -1; t >= 0) {
        char buf[32];
        snprintf(buf, sizeof buf, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
        const float px = 20.f * ui, track = 2.f * ui;
        // (as wide as its widest digits: it does not jitter as they change)
        const float w = textWidth(s_font, px, t >= 36000 ? "00:00:00" : "0:00:00", track) + 18.f * ui, h = px + 10.f * ui;
        const ImVec2 a = place(std::clamp(s.gameTime, 1, settings::kOverlayPlaceCount - 1), w, h);
        panel(fg, a, ImVec2(a.x + w, a.y + h), 6.f * ui, IM_COL32(5, 16, 10, 170), IM_COL32(2, 7, 4, 190), alpha(kGold, 140), 1.f);
        drawText(fg, s_font, px, ImVec2(a.x + 9.f * ui, a.y + 5.f * ui), kGold, buf, track);
    }
    if (s.inputDisplay)
        inputDisplay(fg, place(std::clamp(s.inputDisplay, 1, settings::kOverlayPlaceCount - 1), 236.f * ui, 92.f * ui), ui);
    return used[1];
}

// Off or a place on the screen (settings::kOverlayPlaceNames)
bool placeRow(const char* text, int& v, const char* help) {
    static const char* const kNames[] = {"OFF", "TOP RIGHT", "TOP CENTER", "TOP LEFT", "BOTTOM LEFT", "BOTTOM CENTER", "BOTTOM RIGHT"};
    static_assert(std::size(kNames) == settings::kOverlayPlaceCount);
    const bool sel = rowBegin(text, help);
    const int cur = std::clamp(v, 0, settings::kOverlayPlaceCount - 1);
    const int next = choiceStep(cur, settings::kOverlayPlaceCount, selector(text, kNames[cur], cur > 0, cur < settings::kOverlayPlaceCount - 1, sel), sel);
    if (next == cur) return false;
    v = next;
    return true;
}

// --- HDR (Aurora patch 0060) -----------------------------------------------------------------------
// Direct3D 12 (Windows): Aurora presents on a 16-bit float swap chain, which Windows shows as scRGB;
// the display's HDR state from SDL's window properties (Windows' "Use HDR" on the display showing
// the window, the brightness it gives SDR content, how far above that it goes).
// Vulkan (Linux, the Steam Deck's gamescope; Windows if Vulkan is used): Dawn makes its swap chains in
// the sRGB color space, so the port's own Vulkan layer (hdr_layer.h, src/vk_hdr_layer) shows Dawn the
// HDR formats the surface offers and gives the swap chain the HDR color space: scRGB if offered, else
// HDR10 (a 10-bit swap chain, PQ in BT.2020). There the display counts as in HDR mode when its
// surface offers an HDR color space (Windows: and SDL says so); without SDL's brightness figures
// paper white is 203 nits (BT.2408's reference white) and the peak 1000.
// Read twice a second. HDR output while the setting is on and the display is in HDR mode.
struct HdrDisplay {
    bool on = false;
    float paper = 200.f, peak = 1000.f;  // nits: SDR content's white there, the display's peak (at most 1000)
    int encoding = 0;                    // 0 scRGB, 1 HDR10
};
HdrDisplay s_hdrDisplay;
bool s_hdrRead = false;

bool hdrVulkan() { return aurora_get_backend() == BACKEND_VULKAN; }

bool hdrSupportedHere() {
#ifdef _WIN32
    if (aurora_get_backend() == BACKEND_D3D12) return true;
#endif
    return hdrVulkan() && hdrlayer::loaded() && hdrlayer::colorspaceExtension();
}

void hdrReadDisplay() {
    SDL_Window* w = aurora_get_window();
    if (!w) return;
    const SDL_PropertiesID p = SDL_GetWindowProperties(w);
    HdrDisplay d;
    const bool sdlHdr = SDL_GetBooleanProperty(p, SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN, false);
    const float white = SDL_GetFloatProperty(p, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1.f);
    const float headroom = SDL_GetFloatProperty(p, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.f);
    const int caps = hdrVulkan() ? hdrlayer::caps() : 0;
    if (hdrVulkan()) {
        d.encoding = (caps & 1) ? 0 : 1;
        if ((caps & 2) && getenv("R2_HDR10") && *getenv("R2_HDR10") == '1') d.encoding = 1;  // (tests: HDR10 where scRGB is offered too)
#ifdef _WIN32
        d.on = sdlHdr && caps != 0;  // (Windows' Vulkan drivers offer HDR formats in SDR mode too)
#else
        d.on = caps != 0;  // (gamescope and Wayland compositors offer HDR color spaces only in HDR mode)
#endif
    } else {
        d.on = sdlHdr;
    }
    if (sdlHdr) {
        d.paper = std::clamp(white * 80.f, 80.f, 500.f);
        d.peak = std::clamp(white * std::max(headroom, 1.f) * 80.f, d.paper, 1000.f);
    } else {
        d.paper = 203.f;
        d.peak = 1000.f;
    }
    if (!s_hdrRead || d.on != s_hdrDisplay.on || d.encoding != s_hdrDisplay.encoding ||
        std::fabs(d.paper - s_hdrDisplay.paper) > 1.f || std::fabs(d.peak - s_hdrDisplay.peak) > 1.f) {
        if (hdrVulkan())
            logf("display", "the display is %s (Vulkan: the surface offers %s%s; SDL: HDR %s, SDR white %.0f nits, peak %.0f nits)",
                 d.on ? "in HDR mode" : "in SDR mode",
                 caps == 3 ? "scRGB and HDR10" : caps == 1 ? "scRGB" : caps == 2 ? "HDR10" : "no HDR color space",
                 !hdrlayer::loaded() ? ", the port's HDR layer is not loaded"
                 : !hdrlayer::colorspaceExtension() ? ", no VK_EXT_swapchain_colorspace" : "",
                 sdlHdr ? "on" : "off", white * 80.f, white * std::max(headroom, 1.f) * 80.f);
        else
            logf("display", "the display is %s (SDR white %.0f nits, peak %.0f nits%s)", d.on ? "in HDR mode" : "in SDR mode",
                 white * 80.f, white * std::max(headroom, 1.f) * 80.f, hdrSupportedHere() ? "" : "; no HDR output on this system");
    }
    s_hdrDisplay = d;
    s_hdrRead = true;
}

int hdrPeakNits() {
    const settings::Settings& s = settings::get();
    return s.hdrPeak > 0 ? s.hdrPeak : int(std::lround(s_hdrDisplay.peak));
}
int hdrPaperNits() {
    const settings::Settings& s = settings::get();
    return s.hdrPaper > 0 ? s.hdrPaper : int(std::lround(s_hdrDisplay.paper));
}

// V-Sync as the setting applies now (Auto follows the display the window is on: sysinfo vsyncOn),
// from applyDisplaySettings and twice a second from hdrTick (the window may move to another display)
void applyVsync() {
    static int applied = -1;  // (Aurora started with what vsyncOn said then: gx_bridge.cpp)
    const int want = sysinfo::vsyncOn() ? 1 : 0;
    if (applied < 0) applied = gfx::vsyncAtStart() ? 1 : 0;
    if (want != applied) {
        applied = want;
        aurora_enable_vsync(want != 0);
        logf("display", "V-Sync %s%s", want ? "on" : "off", settings::get().vsync < 0 ? " (setting Auto)" : "");
    }
}

void hdrTick() {
    static u64 lastMs = 0;
    const u64 now = SDL_GetTicks();
    if (!s_hdrRead || now - lastMs >= 500) {
        lastMs = now;
        hdrReadDisplay();
        applyVsync();  // (V-Sync Auto: the window may have moved to another display)
    }
    const settings::Settings& s = settings::get();
    const bool want = s.hdr && s_hdrDisplay.on && hdrSupportedHere();
    const int enc = hdrVulkan() ? s_hdrDisplay.encoding : 0;
    const int peak = hdrPeakNits(), paper = std::min(hdrPaperNits(), peak);
    static bool lastWant = false;
    static int lastPeak = -1, lastPaper = -1;
    if (want != lastWant || peak != lastPeak || paper != lastPaper) {
        if (want != lastWant || lastPeak < 0)
            logf("display", "HDR output %s%s", want ? "on" : "off",
                 want ? "" : !s.hdr ? " (the setting)" : !hdrSupportedHere() ? " (not on this system)" : " (the display is in SDR mode)");
        if (want) logf("display", "HDR: highlights %d nits, paper white %d nits", peak, paper);
        lastWant = want;
        lastPeak = peak;
        lastPaper = paper;
    }
    // The title and its menus (3D snakes behind white text) stay at paper white: expanded, the
    // menu's white text went above it (545 nits at 1280x960 with paper white 280). Elsewhere frames
    // all in 2D (the codec, the logos) are left at paper white by Aurora.
    const int applied = gameInTitle() ? paper : peak;
    static bool appliedWant = false;
    static int appliedPeak = -1, appliedPaper = -1, appliedEnc = -1;
    if (want != appliedWant || applied != appliedPeak || paper != appliedPaper || enc != appliedEnc) {
        if (hdrVulkan()) hdrlayer::setMode(want ? (enc == 0 ? 1 : 2) : 0);  // (before Aurora makes the swap chain)
        AuroraSetHdrEncoding(enc);
        AuroraSetHdr(want, float(paper), float(applied));
        appliedWant = want;
        appliedPeak = applied;
        appliedPaper = paper;
        appliedEnc = enc;
    }
    // what Aurora presents (the surface may not take the HDR format), and on Vulkan the color space the
    // swap chain got
    static int lastActive = -1, lastUsed = -1;
    const int active = AuroraHdrActive(), used = hdrVulkan() ? hdrlayer::used() : -1;
    if (active != lastActive || (hdrVulkan() && active && used != lastUsed)) {
        if (lastActive >= 0 || active) {
            if (!active)
                logf("display", "presenting in SDR");
            else if (!hdrVulkan())
                logf("display", "presenting in HDR (16-bit float swap chain, scRGB)");
            else
                logf("display", "presenting in HDR (Vulkan: %s swap chain, color space %s)", enc == 0 ? "16-bit float" : "10-bit",
                     used == 1 ? "scRGB" : used == 2 ? "HDR10 (PQ)" : "sRGB - the layer did not change it");
        }
        lastActive = active;
        lastUsed = used;
    }
}

void pageDisplay(settings::Settings& s) {
    heading("SCREEN");
    {
        bool full = settings::fullscreenNow();  // (RecompLauncher's Big Picture: fullscreen for the session)
        if (toggleRow("Fullscreen", full, "Also F11 or Alt+Enter.")) {
            s.fullscreen = full;
            s.fullscreenSession = false;
            s_changed = s_display = true;
        }
    }
    if (enumRow("Internal resolution", s.resolution, settings::resolutionName,
                "What the game renders at. Window size follows the window; 4K renders 2160 lines whatever the window size."))
        s_changed = s_display = true;
    {
        // MSAA: Aurora sets it up when it starts (WebGPU has 1 or 4 samples only)
        static const int startMsaa = s.msaa;  // (what this session runs with)
        const bool sel = rowBegin("Anti-aliasing", s.msaa != startMsaa
                                                       ? "Smooths the edges of 3D objects (4x MSAA). TAKES EFFECT AT THE NEXT START."
                                                       : "Smooths the edges of 3D objects (4x MSAA). Takes effect at the next start.");
        const int cur = s.msaa >= 4 ? 1 : 0;
        if (s.dlss && dlss::capable()) {  // (DLSS smooths the edges; the choice stays for when it is off)
            selector("msaa", "OFF (DLSS)", false, false, sel);
        } else {
            const char* text = cur ? (startMsaa >= 4 ? "4x MSAA" : "4x MSAA (NEXT START)") : (startMsaa >= 4 ? "OFF (NEXT START)" : "OFF");
            const int next = choiceStep(cur, 2, selector("msaa", text, cur > 0, cur < 1, sel), sel);
            if (next != cur) {
                s.msaa = next ? 4 : 1;
                s_changed = true;
            }
        }
    }
    if (dlss::built()) {
        static const char* const kHelp[settings::kDlssModes] = {
            "NVIDIA DLSS, on GeForce RTX cards: smooth, steady edges, fences and textures (MSAA smooths edges only). DLAA is the best picture; "
            "the other modes draw the 3D picture smaller for speed.",
            "NVIDIA DLSS at the full internal resolution: the best picture.",
            "The 3D picture is drawn at two thirds of the size and scaled up with NVIDIA DLSS. The HUD and text stay sharp.",
            "The 3D picture is drawn at 58% of the size and scaled up with NVIDIA DLSS. The HUD and text stay sharp.",
            "The 3D picture is drawn at half the size and scaled up with NVIDIA DLSS. The HUD and text stay sharp.",
            "The 3D picture is drawn at a third of the size and scaled up with NVIDIA DLSS: for 4K and up.",
        };
        const bool here = dlss::capable();
        const bool restart = s.dlss && aurora::gfx::sample_count() > 1;  // (this session started with MSAA)
        std::string help = here ? kHelp[std::clamp(s.dlss, 0, settings::kDlssModes - 1)] : "NVIDIA DLSS: " + dlss::status() + ".";
        if (restart) help += " TAKES EFFECT AT THE NEXT START (4x MSAA is on until then).";
        const bool sel = rowBegin("DLSS", help.c_str());
        if (!here) {
            selector("dlss", "NOT AVAILABLE", false, false, sel);
        } else {
            const std::string text = std::string(settings::dlssName(s.dlss)) + (restart ? " (NEXT START)" : "");
            const int next = choiceStep(s.dlss, settings::kDlssModes,
                                        selector("dlss", text.c_str(), s.dlss > 0, s.dlss < settings::kDlssModes - 1, sel), sel);
            if (next != s.dlss) {
                s.dlss = next;
                s_changed = true;
            }
        }
    }
    {
        static const int kLevels[] = {1, 2, 4, 8, 16};
        static const char* const kNames[] = {"OFF", "2x", "4x", "8x", "16x"};
        const bool sel = rowBegin("Anisotropic filtering",
                                  "Keeps textures sharp at steep angles (floors, walls and corridors running away from the camera). "
                                  "Off: only where the game asks for it.");
        int cur = 0;
        while (cur < 4 && kLevels[cur] < s.anisotropy) cur++;
        const int next = choiceStep(cur, 5, selector("aniso", kNames[cur], cur > 0, cur < 4, sel), sel);
        if (next != cur) {
            s.anisotropy = kLevels[next];
            s_changed = s_display = true;
        }
    }
    if (aspectRow("Aspect ratio", s.aspect,
                  "Widescreen widens the 3D view and fills the screen in cutscenes. At most 48:9 (three screens "
                  "side by side): a wider window gets bars at the sides."))
        s_changed = s_display = true;
    if (toggleRow("HUD at screen edges", s.hudEdges, "Widescreen: the radar and other HUD pieces sit at the edges of the screen."))
        s_changed = true;
    if (toggleRow("Fill menu backgrounds", s.tileMenus,
                  "Widescreen: the menus' panel backgrounds repeat into the sides of the screen."))
        s_changed = true;
    if (percentRow("CRT gamma correction", s.crtGamma,
                   "Gamma and colors closer to how the game looked on a CRT TV (component video into a calibrated "
                   "Sony PVM, as MGSHDFix does for the Master Collection). 100% is that filter, 0% is off, more is stronger.",
                   0, 200, 5)) {
        AuroraSetColorCorrection(float(s.crtGamma) / 100.f);  // (live while the bar moves)
        s_changed = true;
    }
    {
        const bool here = hdrSupportedHere(), on = s_hdrDisplay.on;
        const char* help =
            !here ? "Brighter highlights on an HDR display. Not available here: Windows (Direct3D 12) or Vulkan with the "
                    "port's HDR layer (Linux, the Steam Deck) only."
            : !on ? "Brighter highlights on an HDR display. Turn on HDR for the display showing the game first (Windows: "
                    "Use HDR in the display settings; Steam Deck: HDR in the display settings, with an HDR TV or OLED screen)."
                  : "Lights, glows and bright sky go above the picture's white on your HDR display; the rest looks as "
                    "in SDR.";
        if (toggleRow("HDR", s.hdr, help)) s_changed = true;
        if (s.hdr && here && on) {
            int peak = hdrPeakNits(), paper = hdrPaperNits();
            if (percentRow("HDR highlights", peak,
                           "How bright the brightest lights and glows get, in nits. Default: the display's peak (up to 1000).",
                           400, 4000, 50, "%d NITS")) {
                s.hdrPeak = peak;
                s_changed = true;
            }
            if (percentRow("HDR paper white", paper,
                           "The picture's white and these menus, in nits. Default: the brightness Windows gives SDR content "
                           "on this display.",
                           80, 500, 10, "%d NITS")) {
                s.hdrPaper = paper;
                s_changed = true;
            }
            if (s.hdrPeak > 0 || s.hdrPaper > 0) {
                char resetHelp[200];
                snprintf(resetHelp, sizeof resetHelp,
                         "Back to the defaults: highlights at %d nits (the display's peak, up to 1000), paper white at "
                         "%d nits (Windows' SDR brightness).",
                         int(std::lround(s_hdrDisplay.peak)), int(std::lround(s_hdrDisplay.paper)));
                if (buttonRow("Reset HDR", "DEFAULTS", resetHelp)) {
                    s.hdrPeak = s.hdrPaper = 0;
                    s_changed = true;
                }
            }
        }
    }
    if (toggleRow("Dither pattern", s.gameDither,
                  "The game blends a dither pattern over the picture, made for the GameCube's 640x480. At higher "
                  "resolutions it shows as a grid over smooth gradients. Off, like Dolphin's \"Disable Dithering\" code."))
        s_changed = true;
#ifdef __ANDROID__
    heading("THIS PHONE");
    {
        const auto rec = settings::Resolution(recommendedResolution());
        const std::string gpu = gpuName();
        const std::string caption = s.resolution == rec ? std::string("IN USE: ") + settings::resolutionName(rec)
                                                        : std::string("USE ") + settings::resolutionName(rec);
        const std::string help = "The internal resolution that suits this phone's graphics (" + (gpu.empty() ? std::string("?") : gpu) +
                                 "): 480p for Mali and PowerVR GPUs and older Adrenos, 960p for others. Chosen at the first start.";
        if (buttonRow("Recommended for this phone", caption.c_str(), help.c_str()) && s.resolution != rec) {
            s.resolution = rec;
            s_changed = s_display = true;
        }
    }
    if (toggleRow("Match the screen's refresh rate", s.matchRefresh,
                  "Tells Android the game runs at 60 frames a second (50 for the European release), so a 120 Hz screen "
                  "switches to a rate that matches: steadier motion and less battery."))
        s_changed = s_display = true;
    if (toggleRow("Follow Android's Game Mode", s.followGameMode,
                  "When Android's Game Mode for this app is Battery (the Game Dashboard, Samsung's Game Booster), the "
                  "internal resolution drops to 480p while it is."))
        s_changed = true;
    if (toggleRow("Cool down when the phone heats up", s.coolDown,
                  "When Android reports the phone getting hot, the internal resolution steps down (960p, then 480p) "
                  "until it has been cool for a minute: fewer slowdowns from throttling. Your setting is kept."))
        s_changed = true;
#endif
    heading("PERFORMANCE");
    if (fpsRow("Frame rate", s.fps, "Above 60 the game runs more frames per second at its normal speed."))
        s_changed = s_display = true;
    if (toggleRow("Show frame rate", s.showFps, "Frames per second in the top-left corner.")) s_changed = true;
    {
        const bool sel = rowBegin("V-Sync", "On: each frame waits for the display's refresh. Off: each frame is shown as soon as it "
                                            "is ready, without tearing where the system allows it. Auto: on where a laptop shows "
                                            "its dedicated graphics chip's frames through its other chip (frames go out faster "
                                            "that way there), off elsewhere. The game keeps its own speed either way. If the "
                                            "frame rate drops in fullscreen, try another setting (and the graphics driver's own "
                                            "V-Sync on \"Use the 3D application setting\").");
        static const char* const kNames[] = {"AUTO (ON HERE)", "AUTO (OFF HERE)", "OFF", "ON"};
        const int cur = std::clamp(s.vsync, -1, 1) + 1;  // auto, off, on
        const char* label = cur == 0 ? kNames[sysinfo::vsyncOn() ? 0 : 1] : kNames[cur + 1];
        const int next = choiceStep(cur, 3, selector("vsync", label, cur > 0, cur < 2, sel), sel);
        if (next != cur) {
            s.vsync = next - 1;
            s_changed = s_display = true;
        }
    }
    if (toggleRow("Prepare shaders at start", s.precompileShaders,
                  s_launcher ? "Before the game starts, compiles every shader it has used on this device (PREPARING "
                               "SHADERS). Off: the game starts at once and objects may pop in while their shaders compile."
                             : "Before the game starts, compiles every shader it has used on this device (PREPARING "
                               "SHADERS). Off: the game starts at once and objects may pop in while their shaders "
                               "compile. From the next start."))
        s_changed = true;
    if (toggleRow("Ubershaders", s.ubershaders,
                  "A shader seen for the first time is drawn with a generic one while it compiles: no pop-in, but more "
                  "GPU work."))
        s_changed = s_display = true;
    if (cpuspeed::available()) {  // (SteamOS)
        const std::string help = "SteamOS keeps the CPU near its base clock unless a game asks for more; a Steam Deck then runs "
                                 "busy places at 30 fps. On: the CPU at full speed while the game runs, as it was when the game "
                                 "quits. Uses more battery. Now: " + cpuspeed::statusText() + ".";
        if (toggleRow("Full CPU speed", s.fullCpuSpeed, help.c_str())) {
            cpuspeed::apply(s.fullCpuSpeed);
            s_changed = true;
        }
    }
}

const char* speakersLabel(settings::Speakers sp) {
    switch (sp) {
    case settings::Speakers::Stereo: return "Stereo";
    case settings::Speakers::Surround51: return "5.1 surround";
    case settings::Speakers::Surround71: return "7.1 surround";
    default: {
        const int n = audio::outputChannels();
        return n == 8 ? "Automatic (7.1)" : n == 6 ? "Automatic (5.1)" : "Automatic (stereo)";
    }
    }
}

// Under Master volume while the game runs: its sound as it is heard now, after the volume - a bar for
// the left and one for the right channel to its loudness (up at once, down slowly), a mark at its
// loudest of the last 1.5 s, from -48 dB at the left to 0 at the right, red from -6 dB.
void volumeMeter() {
    static float level[2], hold[2], held[2];
    float peak[2], rms[2];
    audio::levels(peak, rms);
    const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.f, 0.1f);
    const auto scale = [](float v) { return v > 1e-5f ? std::clamp(1.f + 20.f * std::log10(v) / 48.f, 0.f, 1.f) : 0.f; };
    const float height = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float x0 = ImGui::GetWindowPos().x + s_valueX + 22.f * s_ui, x1 = p.x + ImGui::GetContentRegionAvail().x - 22.f * s_ui;
    const bool still = settings::get().pauseInMenu && !coop::session();
    meterPlate(height, still ? "The game is paused: nothing plays now" : "What you hear now");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float th = 8.f * s_ui, gap = 6.f * s_ui, w = x1 - x0, loud = 1.f - 6.f / 48.f;
    for (int c = 0; c < 2; c++) {
        const float r = scale(rms[c]), pk = scale(peak[c]);
        level[c] = r >= level[c] ? r : std::max(r, level[c] - dt * 1.5f);
        if (pk >= hold[c]) hold[c] = pk, held[c] = 1.5f;
        else if ((held[c] -= dt) <= 0.f) hold[c] = std::max(pk, hold[c] - dt * 0.8f);
        const float y = p.y + height * 0.5f + (c ? gap * 0.5f : -gap * 0.5f - th);
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + th), kTrack);
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + w * std::min(level[c], loud), y + th), kHolo);
        if (level[c] > loud) dl->AddRectFilled(ImVec2(x0 + w * loud, y), ImVec2(x0 + w * level[c], y + th), IM_COL32(236, 66, 60, 255));
        if (hold[c] > 0.f) {
            const float x = x0 + w * hold[c];
            dl->AddRectFilled(ImVec2(x - 1.5f * s_ui, y), ImVec2(x + 1.5f * s_ui, y + th), hold[c] > loud ? IM_COL32(255, 130, 120, 255) : kText);
        }
    }
}

void pageAudio(settings::Settings& s) {
    heading("VOLUME");
    if (percentRow("Master volume", s.volume,
                   s_launcher ? "Everything the game plays: music, effects and speech."
                              : "Everything the game plays: music, effects and speech. The bars show how loud the left and the right "
                                "side are as you hear them, up to 0 dB at the right (red from -6 dB)."))
        s_changed = true;
    if (!s_launcher) volumeMeter();
    heading("OUTPUT");
    if (enumRow("Speakers", s.speakers, speakersLabel,
                "Stereo plays the game's Pro Logic II surround matrix-encoded, for a receiver's decoder. 5.1 and "
                "7.1 play it on speakers of their own (the game's sound setting must be STEREO, not MONO).")) {
        s_changed = true;
        audio::setSpeakers(int(s.speakers));
    }
    if (toggleRow("Sound in background", s.backgroundAudio,
                  "Keep playing sound while another window has the focus. Off: silent until you come back."))
        s_changed = true;
}

void infoRow(const char* text, const std::string& value, const char* help, ImU32 col);  // (below)

// The game's own life, O2 and ammo kept at their most while in play (hle_game.cpp cheatsTick).
void pageCheats(settings::Settings& s) {
    heading("CHEATS");
    if (toggleRow("Infinite health", s.invincible,
                  "Snake's life is filled again right after every hit. A fall or a scripted death still ends the "
                  "game."))
        s_changed = true;
    if (toggleRow("Pass the torture", s.passTorture,
                  "Ocelot's torture: Snake's life stays full, so he holds out to the end of each round without a "
                  "button pressed (do not submit). It keeps his life full in every scene and fight while on."))
        s_changed = true;
    if (toggleRow("Infinite ammo", s.infiniteAmmo,
                  "Every weapon Snake has stays at the most ammo it can hold (reloading a magazine still takes "
                  "its time)."))
        s_changed = true;
    if (toggleRow("Infinite O2", s.infiniteO2, "The O2 gauge stays full underwater and in gas."))
        s_changed = true;
    if (toggleRow("Infinite grip", s.infiniteGrip, "Hanging from a ledge or a railing, Snake's grip never runs out."))
        s_changed = true;
    if (toggleRow("No reload", s.noReload, "The magazine of the weapon in hand stays full."))
        s_changed = true;
    if (toggleRow("Max grip level", s.maxGrip,
                  "Snake's grip is at its highest level (as after all the pull-ups): he hangs on the longest."))
        s_changed = true;
    if (toggleRow("Radar in alert mode", s.radarAlert,
                  "The radar keeps showing the map during an alert, evasion and caution. The alert itself runs "
                  "as usual (the enemies, the music, the alert count). A jammed radar stays jammed."))
        s_changed = true;
    // Dolphin's codes for this game, built in (cheat_list.h; hle_game.cpp cheatsTick)
    const auto bitRow = [](const char* label, auto& bits, size_t i, const char* help) {
        using T = std::remove_reference_t<decltype(bits)>;
        bool on = (bits >> i) & 1;
        if (toggleRow(label, on, help)) {
            bits = on ? T(bits | (T(1) << i)) : T(bits & ~(T(1) << i));
            s_changed = true;
        }
    };
    const auto allRow = [](const char* label, auto& bits, size_t n, const char* help) {
        using T = std::remove_reference_t<decltype(bits)>;
        const T all = n >= sizeof(T) * 8 ? T(~T(0)) : T((T(1) << n) - 1);
        const bool full = (bits & all) == all;
        if (buttonRow(label, full ? "ALL OFF" : "ALL ON", help)) {
            bits = full ? T(0) : all;
            s_changed = true;
        }
    };
    char help[320];
    heading("WEAPONS");
    // A weapon the story gives later can start its fight early and leave the game stuck: the PSG1
    // before Meryl is shot starts Sniper Wolf's fight at once, and the passage stays shut until she
    // is beaten (the user's game, 2026-11-27). Turning on the PSG1, the PSG1-T or every weapon takes
    // a second press, with the warning shown under the row meanwhile; moving off the row cancels.
    {
        static int s_softlockArmed = -1;  // the row waiting for its second press: a weapon's index, or -2 Every weapon
        static const char* const kSoftlockWarning =
            "THIS CAN LEAVE THE GAME STUCK. A weapon the story has not given Snake yet can start its fight early: "
            "with the PSG1, Sniper Wolf's fight starts at once and the passage stays shut until she is beaten. "
            "Press again to accept.";
        const auto warnLine = [] {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.42f, 0.42f, 1.f));
            ImGui::TextWrapped("%s", kSoftlockWarning);
            ImGui::PopStyleColor();
            // (the row at the list's bottom edge: the list scrolls so the whole warning shows)
            if (ImGui::GetItemRectMax().y > ImGui::GetWindowPos().y + ImGui::GetWindowHeight()) ImGui::SetScrollHereY(1.f);
        };
        using T = decltype(s.cheatWeapons);
        constexpr size_t n = std::size(cheats::kWeapons);
        const T all = n >= sizeof(T) * 8 ? T(~T(0)) : T((T(1) << n) - 1);
        T risky = 0;  // the PSG1 and the PSG1-T
        for (size_t i = 0; i < n; i++)
            if (!strcmp(cheats::kWeapons[i].key, "psg1") || !strcmp(cheats::kWeapons[i].key, "psg1t")) risky |= T(T(1) << i);
        {
            const bool full = (s.cheatWeapons & all) == all, armed = s_softlockArmed == -2;
            const int row = s_row;
            if (buttonRow("Every weapon", full ? "ALL OFF" : armed ? "PRESS AGAIN: OK" : "ALL ON",
                          armed ? kSoftlockWarning
                                : "Turns every weapon below on or off. A weapon the story has not given Snake yet can "
                                  "start a fight early and leave the game stuck: with the PSG1, Sniper Wolf's fight "
                                  "starts at once.",
                          armed ? kAmber : kText, armed)) {
                if (full || armed || !(all & ~s.cheatWeapons & risky)) {
                    if (!full && armed) logf("menu", "cheats: every weapon on (the softlock warning accepted)");
                    s.cheatWeapons = full ? T(0) : all;
                    s_changed = true;
                    s_softlockArmed = -1;
                } else {
                    s_softlockArmed = -2;
                }
            }
            if (s_softlockArmed == -2 && s_rowSel[s_section] != row) s_softlockArmed = -1;
            if (s_softlockArmed == -2) warnLine();
        }
        for (size_t i = 0; i < n; i++) {
            const auto& g = cheats::kWeapons[i];
            snprintf(help, sizeof help,
                     "Snake gets this weapon, its ammo kept at the most it holds (%d). Turning this off leaves it "
                     "with him. Before the story gives it, it can start a fight early and leave the game stuck.",
                     g.amount);
            if (!(risky >> i & 1) || (s.cheatWeapons >> i & 1)) {
                bitRow(g.label, s.cheatWeapons, i, help);
                continue;
            }
            const int row = s_row;
            const bool armed = s_softlockArmed == int(i);
            bool on = false;
            if (toggleRow(g.label, on, armed ? kSoftlockWarning : help)) {
                if (armed) {
                    s.cheatWeapons = T(s.cheatWeapons | (T(1) << i));
                    s_changed = true;
                    s_softlockArmed = -1;
                    logf("menu", "cheats: %s on (the softlock warning accepted)", g.label);
                } else {
                    s_softlockArmed = int(i);
                }
            }
            if (s_softlockArmed == int(i) && s_rowSel[s_section] != row) s_softlockArmed = -1;
            if (s_softlockArmed == int(i)) warnLine();
        }
    }
    heading("ITEMS");
    if (toggleRow("Stealth suit", s.stealthSuit,
                  "Snake gets the stealth suit, the game's reward for finishing it: guards cannot see him while it is "
                  "equipped. Turning this off leaves it with him (and in a save made meanwhile)."))
        s_changed = true;
    if (toggleRow("Bandana", s.bandana,
                  "Snake gets the bandana, the game's other reward for finishing it: infinite ammo while it is "
                  "equipped. Turning this off leaves it with him (and in a save made meanwhile)."))
        s_changed = true;
    allRow("Every item", s.cheatItems, std::size(cheats::kItems), "Turns every item below on or off.");
    for (size_t i = 0; i < std::size(cheats::kItems); i++) {
        const auto& g = cheats::kItems[i];
        if (g.amount > 1 && g.slot == 18)
            snprintf(help, sizeof help, "Snake gets a level 99 keycard: every locked door opens.");
        else if (g.amount > 1)
            snprintf(help, sizeof help, "Snake gets %d of these and never runs out.", g.amount);
        else
            snprintf(help, sizeof help, "Snake gets this item. Turning this off leaves it with him.");
        bitRow(g.label, s.cheatItems, i, help);
    }
    {
        const bool sel = rowBegin("PAL key", "The card key that changes with the temperature: held in the form chosen "
                                             "here (warm yellow, cold blue, hot red), or none. As the game has it: no "
                                             "change.");
        static const char* const kNames[] = {"AS THE GAME HAS IT", "NONE", "WARM (YELLOW)", "COLD (BLUE)", "HOT (RED)"};
        const int cur = std::clamp(s.palKey, -1, 3) + 1;
        const int next = choiceStep(cur, 5, selector("palkey", kNames[cur], cur > 0, cur < 4, sel), sel);
        if (next != cur) {
            s.palKey = next - 1;
            s_changed = true;
        }
    }
    heading("RANK");
    if (toggleRow("Low total game time", s.rankLowTime,
                  "The play time the game counts for its end-of-game rank (and shows on saves) stays at a few "
                  "seconds."))
        s_changed = true;
    if (toggleRow("Saved 0 times", s.rankNoSaves, "The rank's count of saves stays at 0."))
        s_changed = true;
    if (toggleRow("Continued 0 times", s.rankNoContinues, "The rank's count of continues stays at 0."))
        s_changed = true;
    if (toggleRow("999 kills", s.rank999Kills, "The rank's count of enemies killed is 999."))
        s_changed = true;
    if (toggleRow("0 rations used", s.rankNoRations, "The rank's count of rations used stays at 0."))
        s_changed = true;
    ImGui::Dummy(ImVec2(0, 6.f * s_ui));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(kDim));
    ImGui::TextWrapped("These are the codes Dolphin lists for this game. Other Gecko and Action Replay codes work "
                       "through the MODS page (import them from Dolphin), except ones that change the game's "
                       "instructions.");
    ImGui::PopStyleColor();
}

// --- achievements: RetroAchievements (achievements.cpp) ---------------------------------------
// A text value: A / Enter starts typing (a keyboard; Steam Deck's on-screen keyboard comes up
// with SDL's text input), Enter or the controller's A ends it, Esc or B cancels.
bool s_textEditing = false;
int s_textRow = -1, s_textSection = -1, s_textFrames = 0;
char s_textBuf[256] = {};

bool textRow(const char* text, std::string& value, bool password, const char* help) {
    const bool sel = rowBegin(text, help);
    const int idx = s_row - 1;
    const float w = s_valueW, h = ImGui::GetFrameHeight();
    const bool editing = s_textEditing && s_textRow == idx && s_textSection == s_section;
    ImGui::PushID(text);
    bool changed = false;
    if (editing) {
        ImGui::SetNextItemWidth(w);
        if (s_textFrames++ == 0) ImGui::SetKeyboardFocusHere();
        const ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll |
                                          (password ? ImGuiInputTextFlags_Password : 0);
        const bool enter = ImGui::InputText("##text", s_textBuf, sizeof s_textBuf, flags);
        const bool lost = s_textFrames > 2 && !ImGui::IsItemActive();
        if (enter || s_padPress[NavAccept]) {
            value = s_textBuf;
            changed = true;
            s_textEditing = false;
        } else if (lost || s_padPress[NavBack] || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            s_textEditing = false;
        }
        if (!s_textEditing) memset(s_textBuf, 0, sizeof s_textBuf);
    } else {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("##textbox", ImVec2(w, h));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        valueFrame(dl, p, ImVec2(p.x + w, p.y + h), sel, ImGui::IsItemHovered());
        std::string shown = value.empty() ? std::string(sel ? "PRESS A / ENTER TO TYPE" : "-")
                                          : password ? std::string(std::min<size_t>(value.size(), 24), '*') : value;
        // a long value (a path) shows its end: "...\The Twin Snakes (USA).rvz"
        const float room = w - 32.f * s_ui;
        if (ImGui::CalcTextSize(shown.c_str()).x > room) {
            size_t cut = 0;
            while (cut < shown.size() && ImGui::CalcTextSize(("..." + shown.substr(cut)).c_str()).x > room)
                do cut++;
                while (cut < shown.size() && (u8(shown[cut]) & 0xC0) == 0x80);  // (whole UTF-8 characters)
            shown = "..." + shown.substr(cut);
        }
        const ImVec2 ts = ImGui::CalcTextSize(shown.c_str());
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + 16.f * s_ui, p.y + (h - ts.y) * 0.5f),
                    value.empty() ? (sel ? alpha(kInk, 190) : kDim) : valueCol(sel), shown.c_str());
        if (clicked || (sel && s_in.accept)) {
            s_textEditing = true;
            s_textRow = idx;
            s_textSection = s_section;
            s_textFrames = 0;
            snprintf(s_textBuf, sizeof s_textBuf, "%s", value.c_str());
        }
    }
    ImGui::PopID();
    return changed;
}

// a row that only shows something: in the value column where it fits, else out to the left of it
std::string fitText(const std::string& text, float w);  // (below)
void infoRow(const char* text, const std::string& value, const char* help, ImU32 col = kText) {
    const bool fits = ImGui::CalcTextSize(value.c_str()).x <= s_valueW - 24.f * s_ui;
    const bool sel = rowBegin(text, help, fits);
    const float h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 c = sel && col == kText ? kGold : col == kAlert ? IM_COL32(244, 84, 80, 255) : col;  // (alert red as type: brighter)
    if (fits) {
        valueText(dl, p, ImVec2(p.x + s_valueW, p.y + h), value.c_str(), c, 8.f * s_ui);
    } else {
        const std::string shown = fitText(value, s_plateB.x - s_labelEnd - 48.f * s_ui);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                    ImVec2(s_plateB.x - 18.f * s_ui - ImGui::CalcTextSize(shown.c_str()).x, p.y + (h - ImGui::GetFontSize()) * 0.5f), c, shown.c_str());
    }
    ImGui::Dummy(ImVec2(1.f, h));
}

std::string s_raUser, s_raPassword;  // typed into the login rows (the password is never stored)
bool s_raUserInit = false;
std::string s_raNote;                // the menu's own message (Dolphin's login)
bool s_confirmLogout = false;
int s_raDolphin = -1;                // Dolphin has a login: -1 not looked yet

void pageAchievements(settings::Settings& s) {
    const ra::Status st = ra::status();
    heading("RETROACHIEVEMENTS");
    if (toggleRow("Achievements", s.achievements,
                  "Earn achievements from retroachievements.org as you play, with your account there. Softcore: save "
                  "states, cheats and the options stay allowed (hardcore is not offered).")) {
        s_changed = true;
        ra::setEnabled(s.achievements);
    }
    if (!st.loggedIn) {
        if (!s_raUserInit) {
            s_raUser = s.raUser;
            s_raUserInit = true;
        }
#ifndef __ANDROID__
        {
            // ra_web_login.cpp (Red Two's): the same login on a page in the browser, where a password
            // manager or the browser's own can fill it in (and offers it again: the page keeps its address)
            const bool web = ra::webLoginRunning();
            if (buttonRow("Log in in your browser", web ? "OPEN THE PAGE AGAIN" : "OPEN BROWSER",
                          web ? "Waiting for you to sign in on the page Twin Snakes Decomp opened in your browser (it "
                                "stays open for 10 minutes). This button opens it again."
                              : "Opens a sign-in page in your web browser: your password manager or browser can fill in "
                                "your retroachievements.org name and password there, and save them for next time. The "
                                "page comes from Twin Snakes Decomp on this computer; it keeps only the login token. (On "
                                "a Steam Deck in Game Mode, type them below instead.)",
                          kAmber)) {
                std::string url, err;
                if (ra::webLoginStart(url, err)) {
                    if (!s.achievements) {
                        s.achievements = true;  // (signing in means using them)
                        ra::setEnabled(true);
                        s_changed = true;
                    }
                    openUrl(url);
                    s_raNote = "Sign in on the page in your browser.";
                } else {
                    s_raNote = err;
                }
            }
        }
#endif
        textRow("Username", s_raUser, false, "Your retroachievements.org user name.");
        textRow("Password", s_raPassword, true,
                "Only sent to log in: Twin Snakes Decomp keeps the login token the server answers with, never the password.");
        if (buttonRow("Log in", st.busy ? "LOGGING IN..." : "LOG IN",
                      "Log in to retroachievements.org with the name and password above.") &&
            !st.busy) {
            if (s_raUser.empty() || s_raPassword.empty()) {
                s_raNote = "Type your user name and password first.";
            } else {
                if (!s.achievements) {
                    s.achievements = true;
                    s_changed = true;
                }
                s_raNote.clear();
                ra::login(s_raUser, s_raPassword);
                s_raPassword.clear();
            }
        }
        if (s_raDolphin < 0) s_raDolphin = ra::dolphinLoginAvailable() ? 1 : 0;
        if (s_raDolphin == 1 && buttonRow("Dolphin's login", "IMPORT",
                                          "Dolphin is logged in to RetroAchievements on this computer: use the same "
                                          "account (its login token from RetroAchievements.ini).")) {
            ra::importDolphinLogin(s_raNote);
            s_changed = false;  // (saved by the import)
        }
    } else {
        s_raNote.clear();  // (logged in: the Account row says it)
        char b[160];
        snprintf(b, sizeof b, "%s  (%u points)", st.user.c_str(), st.score);
        infoRow("Account", b, "The retroachievements.org account unlocks go to (softcore points).");
        if (confirmRow("Log out", "LOG OUT", "PRESS AGAIN: LOG OUT", s_confirmLogout,
                       "Forget this account's login on this computer."))
            ra::logout();
    }
    if (toggleRow("Notifications", s.raNotifications, "Pop-ups for unlocks, leaderboards and the game's start."))
        s_changed = true;
    if (toggleRow("Encore mode", s.raEncore,
                  "Achievements you already have can trigger (and pop up) again. Takes effect when the game's "
                  "achievements load: at the next start or login."))
        s_changed = true;
    const std::string note = !s_raNote.empty() ? s_raNote : st.message;
    if (!note.empty()) infoRow("Status", note, note.c_str(), kAmber);

    heading("THIS GAME");
    if (!st.enabled) {
        infoRow("Achievements", "Off", "Switch achievements on above.", kDim);
        return;
    }
    if (!st.gameLoaded) {
        infoRow("Achievements", st.busy ? "Loading..." : st.loggedIn ? "-" : "Log in to see them", nullptr, kDim);
        return;
    }
    char sum[160];
    snprintf(sum, sizeof sum, "%u of %u unlocked, %u of %u points", st.unlocked, st.total, st.points, st.pointsTotal);
    infoRow("Progress", sum, st.game.c_str());
    // The list's badge and points sit at the row's end: the names (some long) get most of
    // the width, and fitLabel cuts only what still does not fit.
    const float savedValueX = s_valueX;
    {
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        const float valueW = ImGui::GetFrameHeight() + ImGui::CalcTextSize("UNLOCKED  -  100 POINTS").x + 24.f * s_ui;
        s_valueX = std::max(savedValueX, right - valueW);
    }
    struct Restore {
        float v;
        ~Restore() { s_valueX = v; }
    } restore{savedValueX};
    for (const ra::Achievement& a : ra::achievements()) {
        const bool sel = rowBegin(a.title.c_str(), a.description.c_str(), false);
        const float h = ImGui::GetFrameHeight();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (void* tex = ra::image(a.badgeUrl))
            dl->AddImage(ImTextureID(uintptr_t(tex)), p, ImVec2(p.x + h, p.y + h), ImVec2(0, 0), ImVec2(1, 1),
                         a.unlocked ? IM_COL32_WHITE : IM_COL32(150, 150, 150, 200));
        ImGui::Dummy(ImVec2(h, h));
        ImGui::SameLine();
        char v[96];
        if (a.unlocked) snprintf(v, sizeof v, "UNLOCKED  -  %u POINTS", a.points);
        else if (!a.progress.empty()) snprintf(v, sizeof v, "%s  -  %u POINTS", a.progress.c_str(), a.points);
        else snprintf(v, sizeof v, "%u POINTS", a.points);
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, a.unlocked ? vec(kGold) : sel ? vec(kText) : vec(kDim));
        ImGui::TextUnformatted(v);
        ImGui::PopStyleColor();
    }
}

// --- mods: texture packs, codes, importing from Dolphin -------------------------------------
mods::DolphinScan s_dolphin;       // what Dolphin has for this game (the last scan's findings)
bool s_dolphinHave = false;        // a scan has finished
bool s_dolphinStale = true;        // scan again when the page shows next (menu opened, import done)
std::future<mods::DolphinScan> s_dolphinJob;
bool s_confirmSave = false;        // the save import asks for a second press

// Scanning Dolphin reads its folders, its texture packs file by file (and Twin Snakes Decomp's copy of
// them): 1.4 s for the user's 6 GB pack, and on the game thread the game showed no frame
// meanwhile whenever the menu opened on the MODS page. A thread of its own scans now; the page
// shows the last scan's findings, or "looking", until it is done.
void dolphinScanPoll() {
    if (s_dolphinJob.valid() && s_dolphinJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        s_dolphin = s_dolphinJob.get();
        s_dolphinHave = true;
    }
    if (s_dolphinStale && !s_dolphinJob.valid()) {
        s_dolphinStale = false;
        s_dolphinJob = std::async(std::launch::async, [] {
            const u64 t0 = tbNow();
            mods::DolphinScan s;
            try {
                s = mods::scanDolphin();
            } catch (const std::exception& e) {
                logf("menu", "Dolphin scan failed: %s", e.what());
            }
            logf("menu", "Dolphin scan: %.0f ms, %s, %zu saves, %zu texture packs, %zu codes", double(tbNow() - t0) * 1000.0 / double(kTbClock),
                 s.found ? "found" : "not found", s.saves.size(), s.packs.size(), s.codes.size());
            return s;
        });
    }
}
std::string s_modsStatus;          // the last import's outcome

std::string gigabytes(uint64_t b) {
    char t[32];
    // (binary units, as Explorer shows them)
    snprintf(t, sizeof t, b >= (1ull << 30) ? "%.1f GB" : "%.0f MB", b >= (1ull << 30) ? double(b) / double(1ull << 30) : double(b) / double(1ull << 20));
    return t;
}

// a folder in the system's file manager. Linux paths start with '/', so file:// + the path (it was
// "file:///" + "/home/...": four slashes); every byte but unreserved ones and separators is
// percent-encoded ("Twin Snakes Decomp", non-ASCII names, '#', '%').
void openFolder(const std::string& dir) {
#ifdef _WIN32
    std::string url = "file:///";
#else
    std::string url = "file://";
#endif
    static const char kHex[] = "0123456789ABCDEF";
    for (const unsigned char c : dir) {
        if (c == '\\') url += '/';
        else if (std::isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~' || c == ':') url += char(c);
        else {
            url += '%';
            url += kHex[c >> 4];
            url += kHex[c & 15];
        }
    }
    openUrl(url);
}

// text shortened with "..." to fit `w` pixels in the current font
std::string fitText(const std::string& text, float w) {
    if (ImGui::CalcTextSize(text.c_str()).x <= w) return text;
    std::string t = text;
    while (!t.empty() && ImGui::CalcTextSize((t + "...").c_str()).x > w) {
        t.pop_back();
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();  // (whole UTF-8 characters)
        if (!t.empty() && static_cast<unsigned char>(t.back()) >= 0xC0) t.pop_back();
    }
    return t + "...";
}

// --- choosing a texture pack folder ----------------------------------------------------------
// The MODS page's folder browser: a pack can stay where it was unpacked (~/Downloads, an SD card)
// instead of going into Twin Snakes Decomp's own folder. It is part of the menu, driven like every page: a
// system file dialog or file manager does not show in the Steam Deck's Game Mode.
// A opens a folder (or picks "Use this folder"), X / Backspace goes up, B / Esc goes back.
struct BrowseEntry {
    std::string name, path;
    bool pack = false;  // named GGSEA4 / GGSPA4 / GGSJA4 / GGS, or holding such a folder
    // the disc browser's image files: The Twin Snakes (a release this build runs) or not, and what it is / why not
    bool file = false, ok = false;
    int disc = -1;  // (ok: 0 disc 1, 1 disc 2)
    std::string help;
};
// what the browser picks: a texture pack folder (MODS), a game disc image (the disc page) or a copy of another game for its
// characters (CHARACTERS)
enum class BrowseMode { Textures, Disc, Cast };
cast::Game s_browseCast = cast::Game::kMgs2;
BrowseMode s_browseMode = BrowseMode::Textures;
int s_browseDisc = 0;  // the disc browser: opened from disc 1's rows (0) or disc 2's (1)
int s_browseSection = 0;                 // the page it is shown on (Mods / Display)
bool s_browsing = false;
std::string s_browseDir;                 // the folder shown
std::string s_browseParent;              // its parent ("" at a root)
std::vector<BrowseEntry> s_browseList;   // its folders
std::vector<BrowseEntry> s_browsePlaces; // home, Downloads, SD cards / drives
std::string s_browseNote;                // what choosing it loads
std::string s_browseError;               // why it could not be listed
int s_browseReturnRow = 0;               // the page's row to go back to
bool s_browseLeft = false;               // left this frame: the page's rows were the browser's

std::filesystem::path u8path(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }
std::string u8str(const std::filesystem::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
// without a trailing separator, but for a root ("/", "C:\")
std::filesystem::path tidyPath(const std::string& dir) {
    std::filesystem::path p = u8path(dir).lexically_normal();
    if (!p.has_filename() && p != p.root_path()) p = p.parent_path();
    return p;
}

std::vector<BrowseEntry> browsePlaces() {
    namespace fs = std::filesystem;
    std::vector<BrowseEntry> out;
    std::vector<std::string> seen;  // canonical paths (an SD card can be reached through a link too)
    const auto add = [&](const std::string& name, const char* dir) {
        std::error_code ec;
        if (!dir || !*dir || !fs::is_directory(u8path(dir), ec)) return;
        const fs::path p = tidyPath(dir);
        const std::string key = u8str(fs::weakly_canonical(p, ec));
        for (const auto& s : seen)
            if (s == key) return;
        seen.push_back(key);
        out.push_back({name, u8str(p), false});
    };
    add("Home", SDL_GetUserFolder(SDL_FOLDER_HOME));
    add("Downloads", SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS));
    add("Desktop", SDL_GetUserFolder(SDL_FOLDER_DESKTOP));
#ifdef _WIN32
    for (char d = 'C'; d <= 'Z'; d++) {
        const char root[4] = {d, ':', '\\', 0};
        add(std::string("Drive ") + d + ":", root);
    }
#else
    // SD cards and USB drives: SteamOS (udisks) mounts them in /run/media/<user>/<label>
    const char* user = getenv("USER");
    for (const std::string base : {std::string("/run/media/") + (user ? user : ""), std::string("/run/media")}) {
        std::error_code ec;
        for (fs::directory_iterator it(u8path(base), fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            std::error_code e2;
            const std::string name = u8str(it->path().filename());
            if (!it->is_directory(e2) || name == "root" || (user && name == user)) continue;  // (users' mount folders)
            add("SD card / drive: " + name, u8str(it->path()).c_str());
        }
    }
#endif
    add("Twin Snakes Decomp's folder", mods::userDir().c_str());
    return out;
}

void browseOpen(const std::string& dir) {
    namespace fs = std::filesystem;
    const fs::path p = tidyPath(dir);
    s_browseDir = u8str(p);
    s_browseParent = p.has_relative_path() ? u8str(p.parent_path()) : std::string();
    s_browseList.clear();
    s_browseError.clear();
    std::error_code ec;
    for (fs::directory_iterator it(p, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
        std::error_code e2;
        const std::string name = u8str(it->path().filename());
        if (name.empty() || name[0] == '.') continue;  // hidden
        const std::string path = u8str(it->path());
        if (!it->is_directory(e2)) {  // (links to folders count)
            // the disc browser: image files, each looked at (its header: which game it is)
            if (s_browseMode == BrowseMode::Textures || !it->is_regular_file(e2)) continue;
            std::string ext = u8str(it->path().extension());
            for (auto& ch : ext) ch = char(tolower(static_cast<unsigned char>(ch)));
            if (s_browseMode == BrowseMode::Cast) {
                if (ext != ".iso" && ext != ".bin") continue;
                BrowseEntry e{name, path};
                e.file = true;
                cast::Game g;
                chars::identify(path, g, e.help);
                e.ok = g == s_browseCast;
                e.disc = g == cast::Game::kMgs2 ? 2 : g == cast::Game::kMgs3 ? 3 : -1;
                s_browseList.push_back(std::move(e));
                continue;
            }
            if (ext != ".iso" && ext != ".gcm" && ext != ".rvz" && ext != ".wia" && ext != ".gcz") continue;
            BrowseEntry e{name, path};
            e.file = true;
            std::string what;
            const std::string problem = discProblem(path, &what, &e.disc);
            e.ok = e.disc >= 0;  // (either disc: each is taken as the disc it is)
            e.help = e.ok ? what : problem;
            s_browseList.push_back(std::move(e));
            continue;
        }
        if (s_browseMode != BrowseMode::Textures) {
            const bool collection = s_browseMode == BrowseMode::Cast && s_browseCast == cast::Game::kMgs2 && chars::isCollection(path);
            s_browseList.push_back({name, path, collection});
            continue;
        }
        const auto kind = mods::textureFolderKind(path);
        s_browseList.push_back({name, path, kind == mods::FolderKind::Pack || kind == mods::FolderKind::HoldsPack});
    }
    if (ec) s_browseError = "Cannot read this folder: " + ec.message();
    // (disc images first: Twin Snakes before the rest, the disc looked for first)
    std::sort(s_browseList.begin(), s_browseList.end(), [](const BrowseEntry& a, const BrowseEntry& b) {
        if (a.file != b.file) return a.file;
        if (a.ok != b.ok) return a.ok;
        if (a.ok && a.disc != b.disc) return a.disc == s_browseDisc;
        return SDL_strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    s_rowSel[s_browseSection] = 0;
    s_scrollToSel = true;
    if (s_browseMode != BrowseMode::Textures) return;
    std::string pack;
    switch (mods::textureFolderKind(s_browseDir, &pack)) {
    case mods::FolderKind::Pack: s_browseNote = "This is a texture pack folder: its textures load."; break;
    case mods::FolderKind::HoldsPack: s_browseNote = "Holds a texture pack: " + pack + " loads."; break;
    default:
        s_browseNote = "No GGSEA4 folder here (or GGSPA4, GGSJA4, GGS): open your pack's folder, or use this one only "
                       "if the pack's files are inside it.";
        break;
    }
}

// the browser on a page (the folder given, else Downloads, else home)
void browseBegin(BrowseMode mode, int section, std::string start) {
    std::error_code ec;
    s_browseMode = mode;
    s_browseSection = section;
    s_browseReturnRow = s_rowSel[section];
    s_browsePlaces = browsePlaces();
    if (start.empty() || !std::filesystem::is_directory(u8path(start), ec)) {
        const char* dl = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
        const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
        start = dl && std::filesystem::is_directory(u8path(dl), ec) ? dl : home ? home : "/";
    }
    s_browsing = true;
    browseOpen(start);
}

void browseStart(const settings::Settings& s) { browseBegin(BrowseMode::Textures, Mods, s.texturesFolder); }

void browseClose() {
    if (!s_browsing) return;
    s_browsing = false;
    s_browseLeft = true;
    s_rowSel[s_browseSection] = s_browseReturnRow;
    s_scrollToSel = true;
}

// a full-width row: a name (shortened to fit) and a tag at the right; true when picked
bool folderRow(const char* text, const char* tag, const char* help, ImU32 tagCol = kText) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float rowW = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    const bool sel = rowBegin("", help, false, text);
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(text);
    const bool clicked = ImGui::InvisibleButton("##folder", ImVec2(rowW, h));
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float tagW = ImGui::CalcTextSize(tag).x, pad = 20.f * s_ui;
    const float ty = p.y + (h - ImGui::GetFontSize()) * 0.5f;
    const std::string label = fitText(text, rowW - tagW - 3.f * pad);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + pad, ty), sel ? kGold : kText, label.c_str());
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + rowW - tagW - pad, ty), sel ? kGold : tagCol, tag);
    return clicked || (sel && s_in.accept);
}

void browseChoose(settings::Settings& s) {
    s.texturesFolder = s_browseDir;
    s.customTextures = true;  // (a folder chosen: textures wanted)
    s_changed = true;
    browseClose();
    mods::setTexturesEnabled(true);  // (loads Twin Snakes Decomp's folder and the chosen one again)
    size_t n = 0;
    for (const auto& p : mods::loadedPacks()) n += p.chosen ? p.textures : 0;
    s_modsStatus = n ? std::to_string(n) + " replacement textures loaded from " + s.texturesFolder
                     : "No replacement textures found in " + s.texturesFolder + ".";
    logf("menu", "texture folder chosen: %s (%zu textures)", s.texturesFolder.c_str(), n);
}

// --- the game discs (DISPLAY: the launcher's first page) -----------------------------------
// With both the game has them as one disc and never changes discs (boot.cpp discInsertBoth). With
// disc 1 alone it asks for disc 2 near the middle of the story. Disc 1: --disc, else the one chosen here
// before (setting disc_path), else one found next to the program or in the user folder (main.cpp).
// Disc 2: the one chosen here (setting disc2_path), else the image next to disc 1, else one in
// those folders (discFindSecondFor). The two can be in different folders.
// Without a usable disc 1 the launcher opens on the disc page and the game cannot start until one
// is chosen; without disc 2 it opens there too (Start game on top: one press still starts). Each
// disc has its rows: a path typed or pasted, the system's file dialog, or the browser (folders and
// disc images; it works with a controller and in the Steam Deck's Game Mode, where no system
// dialog shows). Either disc is taken as the disc it is, whichever rows picked it. In game a new
// disc 1 applies from the next start, a new disc 2 at once.
std::string s_discPath;     // disc 1 (the launcher: the one the game will start with)
std::string s_discWhat;     // what it is (discProblem)
std::string s_discProblem;  // why s_discPath cannot be used ("" if it can)
std::string s_discNote;     // why the launcher asks (main.cpp: a chosen disc that went away, ...)
std::string s_discError;    // the last choice that was refused, and why
std::string s_discInfo;     // what the last choice did when it was not the obvious ("that image is disc 2 ...")
std::string s_discEdit;     // disc 1's path row
std::string s_disc2Edit;    // disc 2's path row
bool s_discPage = false;    // the disc page instead of DISPLAY's rows
bool s_discChanged = false; // disc 1 chosen in game: for the next start
int s_discReturnRow = 0;

bool discReady() { return !s_discPath.empty() && s_discProblem.empty(); }

// disc 2 as it stands, looked for again when disc 1 or the choice changes
struct DiscSecond {
    std::string key, path, what, note;  // note: why the one chosen before is not used
};
DiscSecond s_disc2;
const DiscSecond& discSecond() {
    const std::string key = s_discPath + "|" + settings::get().disc2Path;
    if (s_disc2.key != key) {
        s_disc2 = {key};
        s_disc2.path = discFindSecondFor(s_discPath, &s_disc2.note);
        if (!s_disc2.path.empty()) discProblem(s_disc2.path, &s_disc2.what);
        s_disc2Edit = s_disc2.path;
    }
    return s_disc2;
}
bool discSecondFound() { return !discSecond().path.empty(); }

// the folder of a disc's image ("" if none): where its dialog and browser start
std::string discFolder(int slot) {
    const std::string& p = slot ? discSecond().path : s_discPath;
    return p.empty() || p.rfind("fd:", 0) == 0 ? std::string() : u8str(u8path(p).parent_path());
}

void discPageOpen() {
    if (s_discPage) return;
    s_discReturnRow = s_rowSel[Game];
    s_discPage = true;
    s_discError.clear();
    s_discInfo.clear();
    s_discEdit = s_discPath;
    s_disc2Edit = discSecond().path;
    s_rowSel[Game] = 0;
    s_scrollToSel = true;
    s_section = Game;
}

void discPageClose() {
    s_discPage = false;
    s_browseLeft = true;  // (DISPLAY's own rows again next frame)
    s_rowSel[Game] = s_discReturnRow;
    s_scrollToSel = true;
}

std::string trimPath(std::string p) {
    while (!p.empty() && (p.back() == ' ' || p.back() == '"')) p.pop_back();  // (a pasted "quoted path")
    while (!p.empty() && (p.front() == ' ' || p.front() == '"')) p.erase(p.begin());
    return p;
}

// disc 1 taken (checked): remembered for the next starts
void discTakeFirst(const std::string& p, const std::string& what) {
    const bool changed = p != s_discPath;
    s_discPath = p;
    s_discWhat = what;
    s_discProblem.clear();
    s_discNote.clear();
    settings::get().discPath = p;
    settings::save();
    if (changed && !s_launcher) s_discChanged = true;
    logf("menu", "disc 1 chosen: %s (%s)", p.c_str(), what.c_str());
}

// disc 2 taken (checked): remembered, and put in at once when the game is waiting for it
void discTakeSecond(const std::string& p) {
    settings::get().disc2Path = p;
    settings::save();
    logf("menu", "disc 2 chosen: %s", p.c_str());
    if (!s_launcher && discSetSecond(p)) diDiscChosen();
}

// An image the player pointed to on disc `slot`'s rows (0 = disc 1). Either disc of the set is
// taken as the disc it is; disc 2 with no disc 1 yet also takes disc 1 when it is next to it.
bool discPick(const std::string& path, int slot) {
    const std::string p = trimPath(path);
    std::string what;
    int number = -1;
    const std::string problem = discProblem(p, &what, &number);
    s_discInfo.clear();
    if (number < 0) {
        s_discError = p + ": " + problem;
        logf("menu", "disc %d refused: %s", slot + 1, s_discError.c_str());
        return false;
    }
    s_discError.clear();
    if (number == 0) {
        discTakeFirst(p, what);
    } else {
        discTakeSecond(p);
        if (!discReady())
            if (const std::string first = discFindPartner(p, 0); !first.empty()) {
                std::string w;
                if (discProblem(first, &w).empty()) {
                    discTakeFirst(first, w);
                    s_discInfo = "Disc 1 was found next to it.";
                }
            }
    }
    if (number != slot)
        s_discInfo = "That image is disc " + std::to_string(number + 1) + ", so it was taken as disc " +
                     std::to_string(number + 1) + "." + (s_discInfo.empty() ? "" : " " + s_discInfo);
    s_discEdit = s_discPath;
    s_disc2Edit = discSecond().path;
    if (s_launcher && discReady()) s_rowSel[Game] = 0;  // (Start game, at the top of the disc page)
    return true;
}
bool discChoose(const std::string& path) { return discPick(path, 0); }

// the system's file dialog (Windows' own, a desktop portal on Linux): its answer comes on another
// thread
std::mutex s_dialogMutex;
bool s_dialogOpen = false, s_dialogDone = false, s_dialogFailed = false;
int s_dialogDisc = 0;  // the disc whose rows opened it
std::string s_dialogFile, s_dialogErrorText;

bool castChoose(cast::Game g, const std::string& path);  // (below)

void discDialogOpen(int slot) {
    if (s_dialogOpen) return;
#ifdef __ANDROID__
    // Android: the app's own document picker (as for disc 1 at the first start), which keeps the
    // permission across starts; SDL's dialog gave a content:// address nothing here could read, so
    // disc 2 could not be chosen at all (issue #39). It waits for the choice: on a thread of its own.
    s_dialogOpen = true;
    s_dialogDisc = slot;
    logf("menu", "disc %d: Android's document picker", slot + 1);
    std::thread([] {
        const std::string uri = android::pickDocument();
        std::lock_guard lk(s_dialogMutex);
        s_dialogDone = true;
        s_dialogFailed = false;
        s_dialogFile = uri;
    }).detach();
    return;
#endif
    static const SDL_DialogFileFilter discs[] = {{"GameCube disc images (.iso, .gcm, .rvz, .wia, .gcz)", "iso;gcm;rvz;wia;gcz"},
                                                 {"All files", "*"}};
    static const SDL_DialogFileFilter ps2[] = {{"PlayStation 2 disc images (.iso, .bin)", "iso;bin"}, {"All files", "*"}};
    const SDL_DialogFileFilter* filters = slot < 2 ? discs : ps2;
    // (in that disc's folder, else the other disc's, else Downloads; slots 2 and 3: Metal Gear Solid 2 and 3)
    std::string start = slot < 2 ? discFolder(slot) : std::string();
    if (start.empty()) start = discFolder(slot ? 0 : 1);
    if (start.empty()) {
        const char* dl = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
        start = dl ? dl : "";
    }
    if (automatedRun()) {  // (a test opens no windows)
        logf("menu", "would open the file dialog");
        return;
    }
    s_dialogOpen = true;
    s_dialogDisc = slot;
    logf("menu", slot < 2 ? "disc %d: file dialog" : "characters: file dialog (%d)", slot + 1);
    const std::string title = slot < 2 ? "Choose disc " + std::to_string(slot + 1) + " of Metal Gear Solid: The Twin Snakes"
                                       : "Choose your disc image of Metal Gear Solid " + std::to_string(slot);
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, const_cast<SDL_DialogFileFilter*>(filters));
    SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 2);
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, aurora_get_window());
    if (!start.empty()) SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, start.c_str());
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
    SDL_ShowFileDialogWithProperties(
        SDL_FILEDIALOG_OPENFILE,
        [](void*, const char* const* files, int) {
            std::lock_guard lk(s_dialogMutex);
            s_dialogDone = true;
            s_dialogFailed = files == nullptr;
            if (!files) s_dialogErrorText = SDL_GetError();
            else s_dialogFile = files[0] ? files[0] : "";
        },
        nullptr, props);
    SDL_DestroyProperties(props);  // (read by the call: SDL_ShowOpenFileDialog does the same)
}

void discDialogPoll() {
    std::string file;
    {
        std::lock_guard lk(s_dialogMutex);
        if (!s_dialogDone) return;
        s_dialogDone = s_dialogOpen = false;
        if (s_dialogFailed) {
            s_discError = "No file dialog here (" + s_dialogErrorText + "): use Find it below.";
            logf("menu", "disc: file dialog failed: %s", s_dialogErrorText.c_str());
            return;
        }
        file = s_dialogFile;
    }
    if (file.empty()) return;  // (canceled)
    if (s_dialogDisc >= 2) {  // (another game's, for its characters)
        castChoose(s_dialogDisc == 3 ? cast::Game::kMgs3 : cast::Game::kMgs2, file);
        return;
    }
#ifdef __ANDROID__
    // a document: read through a descriptor ("fd:<n>"); kept as the disc it turned out to be
    const std::string path = android::openDocument(file);
    if (path.empty()) {
        s_discError = "Android could not open that file. Choose it again, or copy it to this device first.";
        logf("menu", "disc %d: cannot open the document %s", s_dialogDisc + 1, file.c_str());
        return;
    }
    int number = -1;
    discProblem(path, nullptr, &number);
    if (discPick(path, s_dialogDisc) && number >= 0) android::rememberDisc(number, file);
    else close(atoi(path.c_str() + 3));
#else
    discPick(file, s_dialogDisc);
#endif
}

// a disc drawn next to the status: gold when ready
void drawDiscIcon(ImDrawList* dl, ImVec2 c, float r, bool ready) {
    const ImU32 col = ready ? kGold : alpha(kDim, 160);
    dl->AddCircleFilled(c, r, ready ? IM_COL32(18, 46, 30, 255) : IM_COL32(16, 26, 20, 255), 48);
    for (int i = 1; i <= 3; i++) dl->AddCircle(c, r * (0.45f + 0.17f * float(i)), alpha(col, 40 + 25 * i), 48, 1.f);
    dl->PathArcTo(c, r * 0.82f, -2.4f, -1.3f, 16);
    dl->PathStroke(alpha(kText, ready ? 120 : 50), 0, 3.f * s_ui);  // (a highlight)
    dl->AddCircle(c, r, col, 48, 2.f * s_ui);
    dl->AddCircleFilled(c, r * 0.18f, IM_COL32(4, 12, 8, 255), 24);
    dl->AddCircle(c, r * 0.3f, alpha(col, 160), 24, 1.5f * s_ui);
}

// one disc's status: a disc drawn, DISC N and its state, what it is (or what is wrong), where
void discCard(int slot) {
    const DiscSecond& second = discSecond();
    const bool ready = slot ? !second.path.empty() : discReady();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x, h = 96.f * s_ui, r = 34.f * s_ui;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(8, 22, 14, 200), 6.f * s_ui);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), alpha(ready ? kGold : kAmber, ready ? 110 : 70), 6.f * s_ui, 0, 1.f);
    drawDiscIcon(dl, ImVec2(p.x + 20.f * s_ui + r, p.y + h * 0.5f), r, ready);
    const float tx = p.x + 40.f * s_ui + 2.f * r, tw = w - (tx - p.x) - 16.f * s_ui;
    std::string title = slot ? "DISC 2   " : "DISC 1   ";
    title += ready ? "READY" : slot ? "NOT FOUND YET" : s_discPath.empty() ? "NOT CHOSEN YET" : "NOT THIS DISC";
    drawText(dl, s_fontBig ? s_fontBig : s_font, 26.f * s_ui, ImVec2(tx, p.y + 12.f * s_ui), ready ? kGold : kAmber,
             title.c_str(), 3.f * s_ui);
    std::string line1, line2;
    if (slot == 0) {
        line1 = ready ? s_discWhat : s_discPath.empty() ? std::string("The game starts from it: choose it below.") : s_discProblem;
        line2 = s_discPath;
    } else if (ready) {
        line1 = second.what;
        line2 = second.path;
    } else {
        line1 = "Needed from the middle of the story on. It can be in another folder than disc 1.";
        line2 = second.note;
    }
    if (line2.rfind("fd:", 0) == 0) line2 = "Picked in Android's file picker";  // (a document's descriptor: no path)
    const float px1 = ImGui::GetFontSize() * 0.8f, px2 = ImGui::GetFontSize() * 0.7f;
    dl->AddText(ImGui::GetFont(), px1, ImVec2(tx, p.y + 46.f * s_ui), kText,
                fitText(line1.c_str(), tw * ImGui::GetFontSize() / px1).c_str());
    dl->AddText(ImGui::GetFont(), px2, ImVec2(tx, p.y + 70.f * s_ui), kDim,
                fitText(line2.c_str(), tw * ImGui::GetFontSize() / px2).c_str());
    ImGui::Dummy(ImVec2(w, h + 6.f * s_ui));
}

void pageDisc() {
    discDialogPoll();
    const bool ready = discReady();
    heading("GAME DISCS");
    discCard(0);
    discCard(1);
    const std::string message = !s_discError.empty() ? s_discError
                                : !s_discInfo.empty() ? s_discInfo
                                : s_discChanged      ? std::string("Twin Snakes Decomp starts with this disc 1 from the next "
                                                                   "start (Back to launcher restarts now).")
                                                     : s_discNote;
    if (!message.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, vec(!s_discError.empty() ? kAmber : kHolo));
        ImGui::TextWrapped("%s", message.c_str());
        ImGui::PopStyleColor();
    }
    if (s_launcher && ready &&
        buttonRow("Start game", "LAUNCH", "Start Twin Snakes with these discs. The controller's START button does this "
                                          "from any page.", kAmber)) {
        logf("menu", "launcher: start (disc page)");
        s_launch = true;
    }
    // each disc's rows (the same names: their own ImGui IDs)
    for (int slot = 0; slot < 2; slot++) {
        const std::string n = std::to_string(slot + 1);
        ImGui::PushID(slot);
        heading(slot ? "DISC 2" : "DISC 1");
        std::string& edit = slot ? s_disc2Edit : s_discEdit;
        const std::string pathHelp = "Type or paste the full path of your disc " + n +
                                     " image (Ctrl+V), then Enter. Quotes around it are fine." +
                                     (slot ? " It can be in another folder than disc 1." : "");
        if (textRow("Path", edit, false, pathHelp.c_str())) discPick(edit, slot);
#ifdef __ANDROID__
        const std::string dialogHelp = "Pick disc " + n + " in Android's file picker: any folder, a memory card, a USB stick "
                                       "or a cloud drive. Twin Snakes Decomp remembers it.";
#else
        const std::string dialogHelp = "Pick disc " + n + " in your system's file dialog. On a Steam Deck in Game Mode "
                                       "use Find it below.";
#endif
        if (buttonRow("Choose the file", s_dialogOpen && s_dialogDisc == slot ? "OPEN..." : "BROWSE", dialogHelp.c_str()))
            discDialogOpen(slot);
        const std::string findHelp = "Look through your folders here, with the controller or the keyboard: Twin Snakes "
                                     "images are marked with their disc number.";
        if (buttonRow("Find it", "OPEN", findHelp.c_str())) {
            s_browseDisc = slot;
            std::string start = discFolder(slot);
            if (start.empty()) start = discFolder(1 - slot);
            browseBegin(BrowseMode::Disc, Game, start);
        }
        ImGui::PopID();
    }
    if ((!s_launcher || ready) &&
        buttonRow(s_launcher ? "Other settings" : "Back", "DONE", "Back to the rest of this page (B / Esc too)."))
        discPageClose();
    ImGui::Dummy(ImVec2(0, 8.f * s_ui));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(kDim));
    const std::string about =
        "Twin Snakes Decomp plays from your own disc images of Metal Gear Solid: The Twin Snakes for the GameCube (" +
        regionList() +
        "; revision 0): .iso, .gcm, .rvz, .wia or .gcz files, as Dolphin uses them. The game uses both at once: no disc "
        "is ever changed. (With disc 1 alone it stops near the middle of the story, until disc 2 is chosen here.) The two can "
        "be in different folders, but must be of the same release. Choose them once; Twin Snakes Decomp remembers where they are.";
    ImGui::TextWrapped("%s", about.c_str());
    ImGui::PopStyleColor();
}

bool discPageShown() { return s_discPage; }
bool discBrowserShown() { return s_browsing && s_browseMode == BrowseMode::Disc; }

// --- the characters (character_list.h; characters.cpp, character_swap.cpp) ------------------
void switchSection(int i);
std::string s_castError;    // why the last file chosen is not one
int s_castShown = -1;       // the character in the picture
bool s_castToPlayed = true; // the page just opened: on the character played as
int s_castRow = 0;          // the row it chose for that
int s_castSettled = 0;      // frames since both games were looked for
float s_castYaw = 0.5f;     // how far the picture is turned

bool castChoose(cast::Game g, const std::string& path) {
    s_castError.clear();
    if (!chars::chooseGame(g, path, s_castError)) {
        logf("menu", "characters: %s: %s", path.c_str(), s_castError.c_str());
        return false;
    }
    settings::save();
    browseClose();
    return true;
}

// The list, a game after the other (the picture beside it: characterPicture)
void pageCharacters(settings::Settings& s) {
    chars::lookForGames();
    modstore::refresh();  // (a mod's model saved again: its picture at once)
    if (s_browsing && s_browseMode == BrowseMode::Cast) {
        pageBrowse(s);
        return;
    }
    const std::string later = s_launcher ? "" : " Snake changes at the next area (a door, an elevator, a cutscene) or loaded save.";
    struct From {
        cast::Game game;
        const char* title;
        const char* name;
    };
    bool more = false;  // (to the MODS page, once the rows are done)
    static const From kFrom[] = {{cast::Game::kNone, "THE TWIN SNAKES", ""},
                                 {cast::Game::kMod, "MODS", ""},
                                 {cast::Game::kMgs2, "METAL GEAR SOLID 2", "Metal Gear Solid 2"},
                                 {cast::Game::kMgs3, "METAL GEAR SOLID 3", "Metal Gear Solid 3"}};
    for (const From& from : kFrom) {
        const bool mod = from.game == cast::Game::kMod, own = from.game == cast::Game::kNone || mod;
        ImGui::PushID(from.title);
        heading(from.title);
        const chars::GameState state = own ? chars::GameState{} : chars::gameState(from.game);
        if (!own) {
            const bool second = from.game == cast::Game::kMgs2;
            const char* tag = state.looking ? "LOOKING..." : !state.found ? "CHOOSE" : state.collection ? "MASTER COLLECTION" : "DISC";
            const std::string help =
                state.found ? "Its characters are read from " + state.where + ". Press to choose another copy."
                            : std::string("Its characters are read from your own copy: ") +
                                  (second ? "the Master Collection's folder (found by itself in Steam), or a PlayStation 2 disc image (.iso)."
                                          : "a PlayStation 2 disc image (.iso).");
            if (folderRow((std::string("Your copy of ") + from.name).c_str(), tag, help.c_str(), state.found ? kHolo : kAmber) && !state.looking) {
                s_browseCast = from.game;
                s_castError.clear();
                std::error_code ec;
                const std::filesystem::path at = u8path(state.where);
                browseBegin(BrowseMode::Cast, Characters, state.where.empty() ? std::string() : u8str(at.parent_path()));
                ImGui::PopID();
                return;
            }
            if (!state.problem.empty() && !state.found) {
                ImGui::PushStyleColor(ImGuiCol_Text, vec(kAmber));
                ImGui::TextWrapped("%s", state.problem.c_str());
                ImGui::PopStyleColor();
            }
        }
        for (int i = mod ? chars::kCount : 0, n = mod ? chars::count() : chars::kCount; i < n; i++) {
            const chars::Character ch = chars::get(i);
            if (ch.from != from.game) continue;
            const bool played = std::clamp(s.playAs, 0, chars::count() - 1) == i;
            const bool there = chars::available(i);
            if (!played && (mod ? !there : !own && !state.found)) continue;
            if (played && s_castToPlayed && s_rowSel[Characters] == s_castRow) s_rowSel[Characters] = s_castRow = s_row, s_scrollToSel = i > 0;
            if (s_row == s_rowSel[Characters]) s_castShown = i;
            std::string by;
            if (mod) chars::modOf(i, &by);
            const std::string help = !there && mod ? "Its mod is not here any more, or switched off on the MODS page: Snake is played as himself."
                                     : !there ? (own || state.found ? "Not in this copy of the game" + std::string(from.game == cast::Game::kMgs2 && !state.collection ? " (the Master Collection has more of them)." : ".")
                                                                  : "Your copy of that game is not found: Snake is played as himself.")
                                     : i ? (by.empty() ? "" : "By " + by + ". ") + "Play as this character, with Snake's own moves and weapons. Cutscenes keep Snake." + later
                                         : "Snake as he is." + later;
            ImGui::PushID(i);
            if (folderRow(ch.label, played ? "PLAYED AS" : there ? "" : mod ? "NOT HERE" : "NOT IN THIS COPY", help.c_str(), played ? kAmber : kDim) && !played && there) {
                s.playAs = i;
                s_changed = true;
                logf("menu", "play as: %s", ch.label);
            }
            ImGui::PopID();
        }
        if (mod && folderRow("Get more", "MODS",
                             "Characters that other players made are on the MODS page. Your own works too: any model with a skeleton (a .glb or .vrm file) in a folder of the "
                             "mods folder; the mods website says how."))
            more = true;
        ImGui::PopID();
    }
    if (more) {
        switchSection(Mods);
        return;
    }
    // (the other games' rows come once their copies are found, a moment after the page opens)
    // (and a frame more: the list scrolls as far as it was long in the frame before)
    if (chars::gameState(cast::Game::kMgs2).looking || chars::gameState(cast::Game::kMgs3).looking) s_castSettled = 0;
    else if (++s_castSettled > 2) s_castToPlayed = false;
    if (s_rowSel[Characters] != s_castRow) s_castToPlayed = false;  // (the player moved on)
    ImGui::Dummy(ImVec2(0, 8.f * s_ui));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(kDim));
    ImGui::TextWrapped("Nothing of the other games comes with Twin Snakes Decomp: their characters are read from your own copies.");
    ImGui::PopStyleColor();
}

// The character of the selected row, turning (the mouse turns it too)
void characterPicture(const settings::Settings& s, ImVec2 a, ImVec2 b) {
    const int who = s_castShown >= 0 ? s_castShown : std::clamp(s.playAs, 0, chars::count() - 1);
    const chars::Character ch = chars::get(who);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    panel(dl, a, b, 18.f * s_ui, IM_COL32(6, 20, 13, 235), IM_COL32(2, 8, 5, 235), alpha(kGold, 90), 1.f * s_ui);
    brackets(dl, a, b, 24.f * s_ui, alpha(kAmber, 160), 1.5f * s_ui);
    // a floor under the feet
    const float cx = (a.x + b.x) * 0.5f, textH = 74.f * s_ui, floorY = b.y - textH - 14.f * s_ui, reach = (b.x - a.x) * 0.34f;
    for (int i = 1; i <= 3; i++) dl->AddEllipse(ImVec2(cx, floorY), ImVec2(reach * i / 3.f, reach * i / 3.f * 0.16f), alpha(kHolo, 90 - i * 20), 0.f, 64, 1.f * s_ui);

    ImGui::SetCursorScreenPos(a);
    ImGui::InvisibleButton("##turn", ImVec2(b.x - a.x, b.y - a.y));
    if (ImGui::IsItemActive()) s_castYaw += ImGui::GetIO().MouseDelta.x * 0.01f / s_ui;
    else s_castYaw += std::min(ImGui::GetIO().DeltaTime, 0.1f) * 0.55f;
    s_castYaw = std::fmod(s_castYaw, 6.2831853f);

    const ImVec2 pa(a.x + 10.f * s_ui, a.y + 12.f * s_ui), pb(b.x - 10.f * s_ui, floorY + 8.f * s_ui);
    const float pw = pb.x - pa.x, ph = pb.y - pa.y;
    if (pw < 32 || ph < 32) return;
    chars::previewDiscs(s_discPath, discSecond().path);
    const float small = std::min(1.f, 800.f / ph);
    const int w = std::max(32, int(pw * small) / 16 * 16), h = std::max(32, int(ph * small) / 16 * 16);
    const chars::Preview p = chars::preview(who, w, h, s_castYaw);
    if (p.texture) dl->AddImage(ImTextureID(uintptr_t(p.texture)), pa, pb);
    const char* note = !p.problem.empty() ? p.problem.c_str() : p.loading ? "READING..." : "";
    if (*note) {
        const float px = (p.problem.empty() ? 17.f : 23.f) * s_ui, wrap = pw - 40.f * s_ui;
        const ImVec2 ts = s_font->CalcTextSizeA(px, FLT_MAX, wrap, note);
        dl->AddText(s_font, px, ImVec2(cx - ts.x * 0.5f, (pa.y + pb.y - ts.y) * 0.5f), p.problem.empty() ? kDim : kAmber, note, nullptr, wrap);
    }
    // its name and the game it is from
    float px = 25.f * s_ui, tr = 2.f * s_ui;
    const float full = textWidth(s_font, px, ch.label, tr), fit = b.x - a.x - 30.f * s_ui;
    if (full > fit) px *= fit / full, tr *= fit / full;
    drawText(dl, s_font, px, ImVec2(cx - textWidth(s_font, px, ch.label, tr) * 0.5f, b.y - textH + 8.f * s_ui), kGold, ch.label, tr);
    const char* game = ch.from == cast::Game::kMgs2 ? "METAL GEAR SOLID 2" : ch.from == cast::Game::kMgs3 ? "METAL GEAR SOLID 3" : ch.from == cast::Game::kMod ? "FROM A MOD" : "THE TWIN SNAKES";
    drawText(dl, s_font, 15.f * s_ui, ImVec2(cx - textWidth(s_font, 15.f * s_ui, game, 3.f * s_ui) * 0.5f, b.y - 30.f * s_ui), kHolo, game, 3.f * s_ui);
}

// the Game discs row's value: which are ready (or what is wrong)
std::string discRowText() {
    if (s_discPath.empty()) return "CHOOSE";
    if (!s_discProblem.empty()) return "DISC 1 NOT USABLE: CHOOSE";
    return discSecondFound() ? "DISC 1 AND 2 READY" : "DISC 2 NOT FOUND";
}

// main.cpp (through gx_bridge.cpp): the disc the game starts with, and why the launcher asks for one
void discSet(const std::string& path, const std::string& note) {
    s_discPath = path;
    s_discNote = note;
    s_discWhat.clear();
    s_discProblem = path.empty() ? std::string() : discProblem(path, &s_discWhat);
    s_discEdit = path;
}

// B / Esc inside the menu: out of the folder browser, then off the disc page (true: handled)
bool menuStepBack() {
    if (s_browsing) {
        browseClose();
        return true;
    }
    if (s_discPage && (!s_launcher || discReady())) {
        discPageClose();
        return true;
    }
    return false;
}

void pageBrowse(settings::Settings& s) {
    const bool other = s_browseMode == BrowseMode::Cast, disc = s_browseMode == BrowseMode::Disc || other;
    const bool third = s_browseCast == cast::Game::kMgs3;
    heading(other ? (third ? "FIND METAL GEAR SOLID 3" : "FIND METAL GEAR SOLID 2")
            : !disc ? "CHOOSE A TEXTURE PACK FOLDER" : s_browseDisc ? "FIND DISC 2" : "FIND DISC 1");
    ImGui::PushStyleColor(ImGuiCol_Text, vec(kHolo));
    ImGui::TextWrapped("%s", s_browseDir.c_str());
    ImGui::PopStyleColor();
    std::string go;  // (opened after the rows: they read the list)
    if (!disc && folderRow("Use this folder", "SELECT", s_browseNote.c_str(), kAmber)) {
        browseChoose(s);
        return;
    }
#ifndef __ANDROID__
    if (other && folderRow("Choose it in your system's file dialog", s_dialogOpen ? "OPEN..." : "BROWSE",
                           "On a Steam Deck in Game Mode, find it in the folders below instead.", kAmber))
        discDialogOpen(third ? 3 : 2);
#endif
    if (other) {
        discDialogPoll();
        if (!s_browsing) return;  // (chosen there)
    }
    if (!s_browseParent.empty() && folderRow(".. (parent folder)", "UP", "Back up one folder (X / Backspace too).")) go = s_browseParent;
    size_t images = 0;
    for (const BrowseEntry& e : s_browseList) images += e.file;
    if (disc) {
        heading("DISC IMAGES");
        if (!images) ImGui::TextDisabled("%s", other ? "No .iso or .bin files here." : "No .iso, .gcm, .rvz, .wia or .gcz files here.");
        if (const std::string& error = other ? s_castError : s_discError; !error.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, vec(kAmber));
            ImGui::TextWrapped("%s", error.c_str());
            ImGui::PopStyleColor();
        }
    }
    for (size_t i = 0; i < s_browseList.size(); i++) {
        const BrowseEntry& e = s_browseList[i];
        if (!e.file) continue;
        ImGui::PushID(int(i));
        // (the disc looked for in amber, the other disc of the set in green: it is taken as itself)
        const bool picked = folderRow(e.name.c_str(), other ? (e.disc == 2 ? "METAL GEAR SOLID 2" : e.disc == 3 ? "METAL GEAR SOLID 3" : "NOT THIS ONE")
                                                      : !e.ok ? "NOT THIS ONE" : e.disc ? "DISC 2" : "DISC 1",
                                      e.help.c_str(), !e.ok ? kDim : other || e.disc == s_browseDisc ? kAmber : kHolo);
        ImGui::PopID();
        if (other) {
            if (picked && castChoose(s_browseCast, e.path)) return;
            continue;
        }
        if (picked && discPick(e.path, s_browseDisc)) {
            browseClose();
            return;
        }
    }
    heading("FOLDERS");
    if (s_browseList.size() == images)
        ImGui::TextDisabled("%s", s_browseError.empty() ? "No folders here." : s_browseError.c_str());
    for (size_t i = 0; i < s_browseList.size(); i++) {
        const BrowseEntry& e = s_browseList[i];
        if (e.file) continue;
        ImGui::PushID(int(i));
        if (other && e.pack) {
            if (folderRow(e.name.c_str(), "MASTER COLLECTION", "Metal Gear Solid 2 of the Master Collection: its characters are taken from this folder.",
                          kAmber) && castChoose(s_browseCast, e.path)) {
                ImGui::PopID();
                return;
            }
        } else if (folderRow(e.name.c_str(), e.pack ? "TEXTURE PACK" : "OPEN",
                      e.pack ? "A Twin Snakes texture pack (GGSEA4, GGSPA4, GGSJA4 or GGS): open it, then Use this folder." : "Open this folder.",
                      e.pack ? kAmber : kDim))
            go = e.path;
        ImGui::PopID();
    }
    heading("PLACES");
    for (size_t i = 0; i < s_browsePlaces.size(); i++) {
        const BrowseEntry& e = s_browsePlaces[i];
        ImGui::PushID(int(1000 + i));
        if (folderRow(e.name.c_str(), "GO", e.path.c_str(), kDim)) go = e.path;
        ImGui::PopID();
    }
    if (s_in.clear && !s_browseParent.empty()) go = s_browseParent;
    if (!go.empty()) browseOpen(go);
}

// a texture pack copy finished (the menu may be closed by then): load what it brought
void modsPoll() {
    modstore::poll();  // (a mod that was downloaded goes into its place)
    mods::CopyProgress& copy = mods::packCopy();
    if (!copy.done.exchange(false)) return;
    s_modsStatus = copy.message;
    if (!copy.failed) mods::reloadTextures();
    s_dolphinStale = true;  // (now up to date)
}

// Online co-op (coop.cpp): a game opened for a partner, or a partner's joined by its code or from the list
std::string s_coopCode;
bool s_coopLeave = false;
void pageCoop(settings::Settings& s) {
    heading("ONLINE CO-OP FOR TWO");
    {
        const std::string warn = "HIGHLY EXPERIMENTAL";
        infoRow("State", warn, "Two Snakes on Shadow Moses: each of you plays your own game, and you see each other, fight the same guards "
                               "and go through the story together. Highly experimental: expect things that go wrong, and save often.", kAlert);
    }
    if (!coopnet::available()) {
        infoRow("Co-op", "NOT IN THIS BUILD", "This build was made without the libraries that co-op connects with.", kDim);
        return;
    }
    if (coopnet::active()) {
        infoRow(coopnet::hosting() ? "Your game" : "Partner's game", coopnet::status(), "How it stands with the connection.");
        if (const std::string code = coopnet::code(); !code.empty()) {
            if (buttonRow("Code", code.c_str(), "Your partner joins with this code (CO-OP > Partner's code). Press to copy it.", kGold)) {
                ImGui::SetClipboardText(code.c_str());
                toast("CODE COPIED");
            }
        }
        if (confirmRow("Leave", "LEAVE CO-OP", "PRESS AGAIN: LEAVE", s_coopLeave, "Ends co-op: you play on by yourself from where you are.")) coop::leave();
        infoRow("Meanwhile", coopnet::linked() ? "PLAY" : s_launcher ? "START THE GAME" : "PLAY ON",
                "One who joins is taken to the host's last checkpoint. Doors, elevators and scenes take both of you along. If one of you falls, that player gets "
                "up again beside the other after ten seconds; if both fall, it is over. No save states meanwhile, and the menu does not stop the game.", kDim);
        return;
    }
    if (coopnet::failed()) infoRow("Last time", coopnet::status(), "Why co-op ended.", kAlert);
    std::string name = s.coopName;
    if (textRow("Your name", name, false, "The name your partner sees (up to 16 letters).")) {
        std::string clean;
        for (const char c : name)
            if (u8(c) >= 0x20 && u8(c) < 0x7F && clean.size() < 16) clean += c;
        s.coopName = clean.empty() ? "Snake" : clean;
        s_changed = true;
    }
    if (toggleRow("Direct connection", s.coopDirect,
                  "Off: everything goes through a relay, and neither of you learns the other's internet address. On: straight from one computer to the "
                  "other where that works, which is faster; each of you could then see the other's address."))
        s_changed = true;
    heading("HOST");
    if (toggleRow("In the list of open games", s.coopListed, "On: anyone can find and join your game below. Off: only who has its code.")) s_changed = true;
    if (buttonRow("Your game", "HOST", "Opens your game for a partner and shows its code. Then play: load a save or start a new game.")) {
        if (!coop::host()) toast("CO-OP CANNOT BE STARTED");
    }
    heading("JOIN");
    if (textRow("Partner's code", s_coopCode, false, "The six characters that the host sees on this page.")) {
        const std::string code = coopnet::cleanCode(s_coopCode);
        if (code.empty()) toast("THAT IS NOT A CODE: SIX LETTERS AND DIGITS");
        else if (coop::join(code)) s_coopCode.clear();
        else toast("CO-OP CANNOT BE STARTED");
    }
    const auto rooms = coopnet::rooms();
    if (rooms.empty()) infoRow("Open games", "NONE JUST NOW", "Games in the list, by players who are waiting for a partner.", kDim);
    for (const auto& r : rooms) {
        ImGui::PushID(r.code.c_str());
        const bool full = r.players >= r.max;
        const std::string help = !r.same ? "This game runs another version of the port, or another release of the game (USA, Europe, Japan): both need the same."
                                 : (r.about.empty() ? std::string() : r.about + ". ") + (full ? "Two are playing already." : "Join this game.");
        if (buttonRow(r.name.empty() ? "Snake" : r.name.c_str(), !r.same ? "OTHER VERSION" : full ? "FULL" : "JOIN", help.c_str(), r.same && !full ? kText : kDim) && r.same && !full)
            if (!coop::join(r.code)) toast("CO-OP CANNOT BE STARTED");
        ImGui::PopID();
    }
}

// Mods: those in the mods folder (mod_store.cpp, file_mods.cpp), and those of the mods site that are not here yet
std::string s_modPicture;    // the selected row's mod: its picture goes into the panel beside the list
bool s_modRemovable = false;  // X removes it
std::string s_modRemoving;   // X was pressed once on this one
std::string s_modAt;         // the mod that was selected, and its row: it stays selected where the list changes
int s_modAtRow = -1;

// what a mod is, for the description
std::string modHelp(const modstore::Mod& m) {
    std::string h = m.about;
    if (!h.empty() && !strchr(".!?", h.back())) h += '.';
    for (const std::string& p : m.text) h += (h.empty() ? "" : "\n\n") + p;
    std::string by = m.author.empty() ? std::string() : "By " + m.author + ". ";
    by += "Version " + m.version;
    if (!m.here && m.size) by += ", " + (m.size < 1000000 ? std::to_string(std::max<uint64_t>(m.size / 1024, 1)) + " KB" : gigabytes(m.size));
    if (!m.holds.empty()) by += ", " + m.holds;
    return h + (h.empty() ? "" : "\n\n") + by + ".";
}

void yourMods() {
    modstore::refresh();
    modstore::look();
    filemods::refresh();  // (before the game starts: folders added since)
    const std::vector<modstore::Mod> all = modstore::list();
    std::vector<modstore::Mod> here, there;
    for (const modstore::Mod& m : all) {
        if (m.here) here.push_back(m);
        if (!m.here || !m.newVersion.empty()) there.push_back(m);
    }
    std::vector<filemods::Mod> plain;  // (folders without a mod.ini)
    for (const filemods::Mod& m : filemods::list())
        if (!m.described) plain.push_back(m);
    // the selected mod went from one list to the other: the selection goes with it
    int& selRow = s_rowSel[s_section];
    const int first = s_row, folder = first + int(here.size() + plain.size()), firstThere = folder + 1;
    if (!s_modAt.empty() && selRow == s_modAtRow) {
        int now = -1;
        for (size_t i = 0; i < there.size(); i++)
            if (there[i].id == s_modAt) now = firstThere + int(i);
        for (size_t i = 0; i < here.size(); i++)
            if (here[i].id == s_modAt && !(now >= 0 && now == s_modAtRow)) now = first + int(i);
        if (now >= 0 && now != selRow) selRow = now, s_scrollToSel = true;
    }
    s_modPicture.clear();
    s_modRemovable = false;
    std::string at;
    const auto selected = [&](int row, const modstore::Mod& m) {
        if (selRow != row) return false;
        s_modPicture = m.id;
        at = m.id;
        s_modAtRow = row;
        return true;
    };

    heading("YOUR MODS");
    if (here.empty() && plain.empty()) ImGui::TextDisabled("None yet.");
    for (const modstore::Mod& m : here) {
        ImGui::PushID(m.id.c_str());
        const int row = s_row;
        std::string help = modHelp(m);
        if (m.discFiles) help += " Switching it takes effect the next time the game starts.";
        const bool removing = s_modRemoving == m.id;
        if (m.percent >= 0 && m.newVersion.empty()) {
            infoRow(m.name.c_str(), "ONE MOMENT", help.c_str(), kDim);
        } else if (removing) {
            if (buttonRow(m.name.c_str(), "PRESS AGAIN: REMOVE", help.c_str(), kAmber, true)) modstore::remove(m.id), s_modRemoving.clear();
        } else if (m.character) {
            const int who = chars::find("mod:" + m.id);
            settings::Settings& s = settings::get();
            const bool played = m.on && s.playAs == who;
            help += s_launcher ? "" : "\n\nSnake changes at the next area (a door, an elevator, a cutscene) or loaded save.";
            if (folderRow(m.name.c_str(), played ? "PLAYED AS" : "PLAY AS", help.c_str(), played ? kAmber : kText)) {
                if (!m.on) modstore::setOn(m.id, true);
                s.playAs = played ? 0 : who;
                s_changed = true;
                logf("menu", "play as: %s", chars::get(s.playAs).label);
            }
        } else {
            bool v = m.on;
            if (toggleRow(m.name.c_str(), v, help.c_str())) modstore::setOn(m.id, v);
        }
        if (selected(row, m)) {
            s_modRemovable = m.removable;
            if (s_in.clear && m.removable) {
                if (removing) modstore::remove(m.id), s_modRemoving.clear();
                else s_modRemoving = m.id;
            }
        } else if (removing) {
            s_modRemoving.clear();
        }
        ImGui::PopID();
    }
    for (size_t i = 0; i < plain.size(); i++) {
        const filemods::Mod& m = plain[i];
        ImGui::PushID(int(20000 + i));
        std::string help = std::to_string(m.files) + (m.files == 1 ? " file" : " files") + " (" + gigabytes(m.bytes) + ")";
        if (m.replacing) help += ", " + std::to_string(m.replacing) + " of them in place of the disc's";
        help += ". In the mods folder: " + m.name + ".";
        if (filemods::changedSinceStart() || !s_launcher) help += " Switching it takes effect the next time the game starts.";
        bool v = m.on;
        if (toggleRow(m.name.c_str(), v, help.c_str())) filemods::setOn(m.name, v);
        ImGui::PopID();
    }
    if (filemods::changedSinceStart())
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kAmber), "Restart the game to play with the mods as switched.");
    if (buttonRow("Mods folder", "OPEN",
                  "Opens the mods folder, for mods from elsewhere or of your own: each is a folder in it. One with files laid out "
                  "like the disc's (audio, shared, ...; or under files, as Dolphin extracts a disc) has the game load them in "
                  "place of the disc's; those earlier in the alphabet win when two have the same file.")) {
        const std::string dir = filemods::modsDir();
        std::error_code ec;
        std::filesystem::create_directories(u8path(dir), ec);
        if (ec) logf("menu", "cannot create %s: %s", dir.c_str(), ec.message().c_str());
        openFolder(dir);
    }

    heading("GET MODS");
    for (const modstore::Mod& m : there) {
        ImGui::PushID(m.id.c_str());
        ImGui::PushID("site");
        const int row = s_row;
        const std::string getting = m.percent >= 0 ? (m.percent < 100 ? "GETTING IT: " + std::to_string(m.percent) + "%" : "GETTING IT") : "";
        const std::string caption = !getting.empty() ? getting : m.here ? "UPDATE TO " + m.newVersion : "GET";
        if (buttonRow(m.name.c_str(), caption.c_str(), modHelp(m).c_str(), getting.empty() ? kText : kAmber) && getting.empty()) modstore::get(m.id);
        selected(row, m);
        ImGui::PopID();
        ImGui::PopID();
    }
    s_modAt = at;
    if (const std::string why = modstore::problem(); !why.empty()) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kAmber), "%s", why.c_str());
    else if (modstore::looking()) ImGui::TextDisabled("Looking for mods...");
    else if (there.empty() && modstore::looked()) ImGui::TextDisabled("You have them all.");
    if (buttonRow("Mods website", "OPEN", "The same mods in your web browser, and how to put up one of your own.")) openUrl(modstore::page());
}

void pageMods(settings::Settings& s) {
    dolphinScanPoll();
    modsPoll();
    if (s_browsing && s_browseMode == BrowseMode::Textures) {
        pageBrowse(s);
        return;
    }
    const mods::CopyProgress& copy = mods::packCopy();
    // the last import's / folder choice's outcome (also when Dolphin is not there: the page ends early then)
    const auto status = [] {
        if (s_modsStatus.empty()) return;
        ImGui::Dummy(ImVec2(0, 4.f * s_ui));
        ImGui::PushStyleColor(ImGuiCol_Text, vec(kHolo));
        ImGui::TextWrapped("%s", s_modsStatus.c_str());
        ImGui::PopStyleColor();
    };

    yourMods();

    heading("TEXTURE PACKS");
    {
        const bool packs = mods::packsLoaded();
        std::string help;
        if (!s.customTextures)
            help = "Replacement textures in Dolphin's format: from Twin Snakes Decomp's textures folder and the texture pack folder below.";
        else if (!packs) help = "No texture pack loaded: choose your pack's folder below (Texture pack folder).";
        else help = std::to_string(mods::loadedTextureCount()) + " replacement textures loaded (Dolphin's format).";
        if (s.customTextures && packs)
            help += mods::texturesHidden() ? " HIDDEN by the texture pack hotkey: press it again to show them."
                                           : " The texture pack hotkey (" + hotkeys::label(settings::HkToggleTextures, true) + " / " +
                                                 hotkeys::label(settings::HkToggleTextures, false) +
                                                 ", Controls page) hides and shows them.";
        if (toggleRow("Custom textures", s.customTextures, help.c_str())) {
            s_changed = true;
            mods::setTexturesEnabled(s.customTextures);
        }
    }
    if (toggleRow("Prefetch textures", s.prefetchTextures,
                  s_launcher ? "Loads the texture packs into memory before the game starts: textures appear sharp the first "
                               "time. A big pack takes several GB more (up to half the RAM): leave it off with 16 GB or less."
                             : "Loads the texture packs into memory before the game starts: textures appear sharp the first "
                               "time. A big pack takes several GB more (up to half the RAM): leave it off with 16 GB or less. Takes effect at the next start.")) {
        s_changed = true;
        if (s_launcher) mods::reloadTextures();  // (the game has not started: this start gets it)
    }
    {  // a pack wherever it was unpacked
        const int row = s_row;
        std::string caption = "CHOOSE", help;
        if (s.texturesFolder.empty()) {
            help = "Pick the folder of a texture pack you downloaded, e.g. in Downloads: the one holding GGSEA4 (or "
                   "GGSPA4, GGSJA4, GGS), or that folder itself. No need to copy it anywhere.";
        } else {
            caption = fitText(tidyPath(s.texturesFolder).filename().empty() ? s.texturesFolder
                                                                             : u8str(tidyPath(s.texturesFolder).filename()),
                              s_valueW - 70.f * s_ui);
            size_t n = 0;
            for (const auto& p : mods::loadedPacks()) n += p.chosen ? p.textures : 0;
            std::error_code ec;
            const bool there = std::filesystem::is_directory(u8path(s.texturesFolder), ec);
            help = s.texturesFolder + (!there ? ": NOT FOUND." : !s.customTextures ? "" : ": " + std::to_string(n) + " textures.") +
                   (s_usingPad ? " A: choose another, X: stop using it." : " Enter: choose another, Delete: stop using it.");
        }
        if (buttonRow("Texture pack folder", caption.c_str(), help.c_str(), s.texturesFolder.empty() ? kText : kAmber)) {
            browseStart(s);
            return;
        }
        if (s_rowSel[s_section] == row && s_in.clear && !s.texturesFolder.empty()) {
            logf("menu", "texture folder forgotten: %s", s.texturesFolder.c_str());
            s.texturesFolder.clear();
            s_changed = true;
            s_modsStatus.clear();
            mods::reloadTextures();
        }
    }
    if (buttonRow("Twin Snakes Decomp's textures folder", "OPEN",
                  "Opens Twin Snakes Decomp's own textures folder in the file manager (packs go in a folder named "
                  "after the game's ID inside, GGSEA4 for example, as in Dolphin). Not shown in the Steam Deck's Game Mode: use Texture pack folder there.")) {
        const std::string dir = mods::texturesDir();  // (one string: begin and end of the same one)
        std::error_code ec;
        std::filesystem::create_directories(u8path(dir), ec);
        if (ec) logf("menu", "cannot create %s: %s", dir.c_str(), ec.message().c_str());
        openFolder(dir);
    }

    heading("CODES");
    const auto list = mods::codesSnapshot();
    if (list.empty())
        ImGui::TextDisabled("None yet: import Dolphin's below, or add Gecko / Action Replay codes to codes.ini.");
    for (size_t i = 0; i < list.size(); i++) {
        const mods::Code& c = list[i];
        ImGui::PushID(int(i));
        static const char* kinds[] = {"Gecko code", "Action Replay code", "Patch"};
        std::string help = std::string(kinds[int(c.kind)]) + (c.creator.empty() ? "" : " by " + c.creator) +
                           (c.notes.empty() ? "." : ": " + c.notes);
        if (c.supported) {
            if (!c.why.empty()) {  // (it changes the game's code: interpreted)
                if (help.back() != '.' && help.back() != '!' && help.back() != '?') help += '.';
                help += " " + c.why;
            }
            bool v = c.enabled;
            if (toggleRow(c.name.c_str(), v, help.c_str())) mods::setCodeEnabled(i, v);
        } else {
            buttonRow(c.name.c_str(), "NOT SUPPORTED", c.why.c_str(), kDim);
        }
        ImGui::PopID();
    }

    heading("IMPORT FROM DOLPHIN");
    if (!s_dolphinHave) {
        ImGui::TextDisabled("Looking for Dolphin...");
        status();
        return;
    }
    if (!s_dolphin.found) {
        ImGui::TextDisabled("Dolphin was not found on this PC.");
        status();
        return;
    }
    {  // save
        const bool have = !s_dolphin.saves.empty();
        std::string help = "No Twin Snakes save in Dolphin's memory cards.";
        if (have) {
            const mods::DolphinSave& sv = s_dolphin.saves.front();
            help = "Saved " + sv.when + " in " + sv.where + ". Replaces Twin Snakes Decomp's save (old card kept in saves\\backup), restarts.";
        }
        const int row = s_row;
        const bool pressed = buttonRow("Save data", !have ? "NONE FOUND" : s_confirmSave ? "PRESS AGAIN: REPLACE" : "IMPORT",
                                       help.c_str(), have ? (s_confirmSave ? kAmber : kText) : kDim, have && s_confirmSave);
        if (s_rowSel[s_section] != row) s_confirmSave = false;
        if (pressed && have) {
            if (!s_confirmSave) {
                s_confirmSave = true;
            } else {
                s_confirmSave = false;
                std::string msg;
                if (mods::importSave(s_dolphin.saves.front(), msg)) {
                    restartGame(s_launcher);  // (returns only if it could not start the new instance)
                    msg += " Restart Twin Snakes Decomp to play with it.";
                }
                s_modsStatus = msg;
            }
        }
    }
    {  // texture packs
        const bool have = !s_dolphin.packs.empty();
        size_t files = 0;
        uint64_t bytes = 0;
        for (const auto& p : s_dolphin.packs) files += p.files, bytes += p.bytes;
        bool imported = have;
        for (const auto& p : s_dolphin.packs) imported &= p.imported;
        std::string caption = !have ? "NONE FOUND" : imported ? "UP TO DATE" : "IMPORT";
        if (copy.running) {
            const uint64_t t = copy.bytesTotal, d = copy.bytesDone;
            caption = "COPYING " + std::to_string(t ? int(d * 100 / t) : 0) + "%";
        }
        std::string help = "No Twin Snakes texture pack in Dolphin's Load\\Textures folder.";
        if (have)
            help = std::to_string(files) + " files (" + gigabytes(bytes) + ")" + (imported ? ", already copied from " : ", copied from ") +
                   s_dolphin.packs.front().path;
        if (buttonRow("Texture pack", caption.c_str(), help.c_str(), have ? (copy.running ? kAmber : kText) : kDim) && have &&
            !copy.running) {
            s_modsStatus.clear();
            mods::startPackImport(s_dolphin.packs);
        }
    }
    {  // codes
        const bool have = !s_dolphin.codes.empty();
        size_t on = 0;
        for (const auto& c : s_dolphin.codes) on += c.enabled;
        const size_t n = s_dolphin.codes.size();
        const std::string help = have ? std::to_string(n) + (n == 1 ? " code" : " codes") + " for this game in Dolphin (" +
                                            std::to_string(on) + " enabled there), kept on or off as they are there."
                                      : "Dolphin has no codes for Twin Snakes.";
        if (buttonRow("Codes", have ? "IMPORT" : "NONE FOUND", help.c_str(), have ? kText : kDim) && have) {
            std::string msg;
            mods::importCodes(s_dolphin, msg);
            s_modsStatus = msg;
        }
    }
    status();
}

// a touch screen to play on: a phone or tablet, a Windows touch screen (R2_TOUCH=1: any)
bool touchScreen() {
#ifdef __ANDROID__
    return true;
#else
    static const bool forced = envFlag("R2_TOUCH");
    int n = 0;
    SDL_TouchID* ids = SDL_GetTouchDevices(&n);
    SDL_free(ids);
    return forced || n > 0;
#endif
}

void setOpen(bool open);  // (below)

// CONTROLS: the on-screen touch controls (gfx/touch.cpp)
void pageTouch() {
    settings::Settings& st = settings::get();
    heading("TOUCH CONTROLS");
    if (toggleRow("On-screen controls", st.touchControls,
                  "Buttons over the picture for playing by touch. They show when the screen is touched and hide while a "
                  "controller or the keyboard is used."))
        s_changed = true;
    if (percentRow("Size", st.touchSize, "How big the on-screen controls are (each one can be sized on its own in Arrange controls).", 60, 160, 10))
        s_changed = true;
    if (percentRow("Opacity", st.touchOpacity, "How much of the picture shows through the on-screen controls.", 20, 100, 5))
        s_changed = true;
    if (toggleRow("Sticks on the screen's halves", st.touchHalves,
                  "On: a touch on no button in the left half of the screen is the control stick, in the right half the "
                  "C-stick (the corner view), each centered where the thumb lands. Off: the stick only near its place."))
        s_changed = true;
    if (toggleRow("Only the buttons that apply", st.touchContext,
                  "In a cutscene only START (skip), PAUSE and the save state buttons; in the codec and the menus the "
                  "d-pad, the stick, OK and BACK; in play all of them. Off: always every button."))
        s_changed = true;
    if (toggleRow("First person: tap to stay in", st.touchFpToggle,
                  "On: a tap on FIRST PERSON keeps the first-person view until the next tap, so one thumb aims with the "
                  "stick while the other holds WEAPON. It ends by itself in a cutscene or the codec. Off: hold it as on a "
                  "controller."))
        s_changed = true;
    if (toggleRow("Slide for items and weapons", st.touchSwipe,
                  "On: hold ITEMS or WEAPONS and slide the same thumb up or down to step through the window, then let "
                  "go to equip; the other thumb stays on the stick. A quick flick swaps once without stopping. A tap is "
                  "as before. Off: the d-pad steps through it."))
        s_changed = true;
    if (s_launcher) {
        infoRow("Arrange controls", "IN GAME", "Start the game, then open this page with the menu button: the controls are arranged over the picture.", kDim);
    } else if (buttonRow("Arrange controls", "ARRANGE",
                         "Move, size or hide each control over the picture: drag one to move it; tap one, then SMALLER, BIGGER or "
                         "HIDE. DONE (or Back) keeps the layout.")) {
        setOpen(false);
        touchEditStart();
    }
    if (buttonRow("Default layout", st.touchLayout.empty() ? "AS IS" : "RESET",
                  "Every on-screen control back where it started, at its first size, and shown.")) {
        if (!st.touchLayout.empty()) {
            touchLayoutReset();
            toast("TOUCH CONTROLS: THE DEFAULT LAYOUT");
        }
    }
}

void pageControls() {
    const auto rows = controlRows();
    finishCapture(rows);
    if (finishKbmCapture()) s_changed = true;
    if (finishPadCapture()) s_changed = true;
    if (s_padPending >= 0 && !acceptHeld() && !(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) {
        startPadCapture(s_padPending);
        s_padPending = -1;
    }
    if (s_pendingCapture >= 0 && !acceptHeld()) {
        startCapture(s_pendingCapture);
        s_pendingCapture = -1;
    }
    if (s_kbmPending >= 0 && !acceptHeld() && !(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) {
        startKbmCapture(s_kbmPending);
        s_kbmPending = -1;
    }
    if (s_pendingHotkey >= 0 && !acceptHeld()) {
        hotkeys::captureStart(s_pendingHotkey, s_padDevice);
        s_pendingHotkey = -1;
    } else if (hotkeys::capturing() &&
               (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))) {
        hotkeys::captureCancel();  // a click elsewhere
    }
    hotkeys::captureTick();
    if (s_hotkeyWasCapturing && !hotkeys::capturing()) s_navBackTb = tbNow() + kTbClock / 4;  // (its release is no menu press)
    s_hotkeyWasCapturing = hotkeys::capturing();
    if (touchScreen()) pageTouch();
    heading("BUTTON LAYOUT");
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("Controller layout",
                                  "MGS2: as in Metal Gear Solid 2 (Master Collection). In play A crouches and crawls, "
                                  "B punches, X uses the weapon (with LB held too Snake moves with it aimed), Y is the "
                                  "action button, RB first person view, LT / RT items / weapons, Menu pauses, a tap of View opens the codec (Back + Start opens this "
                                  "menu), and Menu closes the pause screen and the codec; in menus A confirms and B "
                                  "cancels. Each action's button can be changed below (on the controller's page). "
                                  "GameCube: the GameCube buttons as bound below.");
        static const char* const kNames[] = {"MGS2", "GAMECUBE"};
        const int cur = std::clamp(st.buttonLayout, 0, 1);
        const int next = choiceStep(cur, 2, selector("layout", kNames[cur], cur > 0, cur < 1, sel), sel);
        if (next != cur) {
            st.buttonLayout = next;
            s_changed = true;
        }
    }
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("Lower weapon",
                                  "A click of the stick while holding the weapon puts it down without firing, as L3 does in "
                                  "the Master Collection. It is the game's own move (Y while holding the weapon button, the "
                                  "weapon button let go first): the click does both for you. Keyboard: N (layout A) or the "
                                  "right click (layout B).");
        static const char* const kNames[] = {"OFF", "L3", "R3", "L3 OR R3"};
        const int cur = std::clamp(st.lowerWeapon, 0, 3);
        const int next = choiceStep(cur, 4, selector("lower", kNames[cur], cur > 0, cur < 3, sel), sel);
        if (next != cur) {
            st.lowerWeapon = next;
            s_changed = true;
        }
    }
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("Keyboard layout",
                                  "The keyboard and mouse as in Metal Gear Solid 2 (Master Collection). Layout B: Space "
                                  "crawl, F punch, E action, left click weapon, wheel click or C first person view, Q / R "
                                  "items / weapons (tap to switch, hold for the window), right click lowers the weapon, 2 pause, 1 or Tab codec. Layout A: "
                                  "Space crawl, H punch, E action, U weapon, N lowers it, F first person view, 1 / 2 items / weapons, Tab "
                                  "pause, Esc codec. Both: WASD move, Left Shift + WASD walk, I / J / K / L corner view, the "
                                  "mouse looks around in first person; in menus H or Enter confirms, Space or Backspace "
                                  "cancels. Each key can be changed below (on the keyboard's page). GameCube keys: the "
                                  "GameCube buttons as bound below. The game's prompts show the keys while you play "
                                  "with the keyboard.");
        static const char* const kNames[] = {"LAYOUT B (KEYS + MOUSE)", "LAYOUT A (KEYBOARD)", "GAMECUBE KEYS"};
        // (your own keys, set below, stay on top of either layout)
        const int cur = std::clamp(st.keyboardLayout, 0, 2);
        const int next = choiceStep(cur, 3, selector("kblayout", kNames[cur], cur > 0, cur < 2, sel), sel);
        if (next != cur) {
            st.keyboardLayout = next;
            s_changed = true;
        }
    }
    if (settings::get().keyboardLayout != 2) {
        settings::Settings& st = settings::get();
        if (percentRow("Mouse look speed", st.mouseSpeed,
                       st.mouseRaw ? "How far the view turns for a move of the mouse in first-person view. Invert Y axis "
                                     "below flips the mouse's up and down too."
                                   : "How far the view turns for a move of the mouse in first-person view (up to the game's "
                                     "own most, about 200 degrees a second; a faster move catches up over the next frames). "
                                     "Invert Y axis below flips the mouse's up and down too.",
                       25, 400, 5))
            s_changed = true;
        if (toggleRow("Raw mouse look", st.mouseRaw,
                      "On: in first-person view the mouse turns the view directly, as far and as fast as you move it. "
                      "Off: the mouse steers the game's stick, which turns at most about 200 degrees a second "
                      "and eases in, like a controller."))
            s_changed = true;
    }
    heading("CONTROL STICK");
    {
        settings::Settings& st = settings::get();
        if (percentRow("Sensitivity", st.stickSensitivity,
                       "How much the control stick (your left stick) steers: below 100% finer aiming (full "
                       "deflection is never reached), above it full deflection comes sooner. The meter below "
                       "shows the result.",
                       25, 200, 5))
            s_changed = true;
        if (enumRow("Response", st.stickCurve, stickCurveLabel,
                    "How fast the view turns for how far the stick goes when you aim in first person. GameCube "
                    "(default): the stick as the game reads it - in proportion up to 80% of the stick, then full "
                    "speed. Linear: in proportion over the whole stick. Smooth: gentle near the center, building up "
                    "to full speed. A full push is full in all three."))
            s_changed = true;
        if (percentRow("Deadzone", st.stickDeadzone,
                       "How far the control stick moves before anything happens (round, and the output grows from "
                       "zero at its edge). Raise it if Snake drifts with the stick let go.",
                       0, 50, 1))
            s_changed = true;
        if (toggleRow("Run on diagonals", st.diagonalRun,
                      "On: a full push of the stick runs in every direction, as on the PlayStation 2. Off: as on the "
                      "GameCube, where a full push straight to a diagonal walks (the stick reaches less far there; a "
                      "known bug of the original). Works for the keyboard's diagonals too."))
            s_changed = true;
        if (toggleRow("Invert Y axis", st.invertY,
                      "First-person view (RB held, or the GameCube Z button): stick up looks down and down looks up. "
                      "Walking, crawling and menus keep up = up. (Gyro aiming has its own Invert setting.)"))
            s_changed = true;
        stickMeter(true);
    }
    heading("C-STICK");
    {
        settings::Settings& st = settings::get();
        if (percentRow("C-stick sensitivity", st.cStickSensitivity,
                       "How much the C-stick (your right stick) moves: below 100% it never reaches the edge, above "
                       "it the edge comes sooner. The meter below shows the result.",
                       25, 200, 5))
            s_changed = true;
        if (percentRow("C-stick deadzone", st.cStickDeadzone,
                       "How far the C-stick moves before anything happens (round, and the output grows from zero at "
                       "its edge).",
                       0, 50, 1))
            s_changed = true;
        stickMeter(false);
    }
    heading("TRIGGERS");  // (LT items, RT weapons: the pull and the click; never the bumpers)
    if (toggleRow("Quick change on taps", settings::get().triggerQuick,
                  "On: a tap of LT / RT (under a fifth of a second) takes the item / weapon off or puts it back on, and "
                  "holding it longer opens the window, as in the Master Collection - also with digital triggers and "
                  "the keyboard. Off: as on "
                  "the GameCube, where only a light pull quick-changes and a full pull clicks, opening the window at "
                  "once."))
        s_changed = true;
    triggerMeter();
    heading("VIBRATION");
    if (percentRow("Vibration", settings::get().rumble,
                   "How hard the controller rumbles when the game shakes it: 100% is the strength it always had, 200% "
                   "the motors' full strength, 0% off. Each change gives a short rumble at the new strength.",
                   0, 200, 10, "%d%%", "OFF")) {
        s_changed = true;
        input::previewRumble();
    }
    if (const int where = input::vibrationDevice(); where >= 0) {  // (Android, both have motors)
        const bool sel = rowBegin("Vibrate", "What shakes: the controller, or the phone or tablet itself.");
        const int next = choiceStep(where, 2, selector("vibdev", where ? "THIS DEVICE" : "CONTROLLER", where > 0, where < 1, sel), sel);
        if (next != where) {
            input::setVibrationDevice(next);
            input::previewRumble();
        }
    }
    heading("ON-SCREEN BUTTONS");
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("Button prompts", "The buttons the game shows in its prompts (the button each GameCube "
                                                    "button is bound to; with the MGS2 layout an incoming call shows "
                                                    "View or Create): Automatic shows PlayStation symbols with a "
                                                    "PlayStation controller and Xbox buttons otherwise; or the original GameCube ones.");
        static const char* const kNames[] = {"AUTOMATIC", "XBOX", "PLAYSTATION", "GAMECUBE"};
        constexpr int n = int(settings::ButtonPrompts::Count);
        static_assert(std::size(kNames) == n);
        const int cur = int(st.buttonPrompts);
        const int next = choiceStep(cur, n, selector("prompts", kNames[cur], cur > 0, cur < n - 1, sel), sel);
        if (next != cur) {
            st.buttonPrompts = settings::ButtonPrompts(next);
            s_changed = true;
            buttonIconsUpdate();
        }
    }
    if (placeRow("Input display", settings::get().inputDisplay,
                 "The controls drawn over the game as it gets them, on a GameCube controller: both sticks, the "
                 "D-pad, the triggers and every button, whichever controller or keyboard you play with."))
        s_changed = true;
    heading("GYRO AIMING");
    {
        settings::Settings& st = settings::get();
        const std::string pad = gyro::controllerName();
        std::string help = "Turn and tilt the controller to look around and aim in first-person view (RB held, or the "
                           "GameCube Z button), on top of the stick. Walking, crawling, menus and cutscenes are left alone. ";
        help += pad.empty() ? "No controller with a gyro found (a Steam Deck, DualSense, DualShock 4 or Switch Pro "
                              "Controller has one; Xbox controllers do not). Steam Input hides it: turn Steam Input off "
                              "for Twin Snakes Decomp (Properties > Controller)."
                            : "Gyro: " + pad + ".";
        if (enumRow("Gyro aiming", st.gyroMode, settings::gyroModeName, help.c_str())) s_changed = true;
#ifdef __ANDROID__
        if (toggleRow("Aim with the phone's gyro", st.phoneGyro,
                      "In first-person view, tilt and turn the phone to aim, on top of the touch stick, when no controller "
                      "with a gyro is in use. Gyro speed and Invert Y below apply."))
            s_changed = true;
#endif
    }
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("Gyro button", "The button for While held, Button toggles and Off while held, from those "
                                                 "the gyro's controller has. Touches keep the gyro on while a finger rests: "
                                                 "the Steam Deck's left stick touch (the stick you look around with), a DualSense's "
                                                 "or DualShock 4's touchpad.");
        // the buttons the controller has (all of them while none is found), in kButtons' order
        const u32 avail = gyro::availableButtons();
        const int eff = gyro::effectiveButton();  // the setting's, or what stands in for it
        int list[gyro::kButtonCount], n = 0, shown = -1;
        for (int i = 0; i < gyro::kButtonCount; i++)
            if (avail >> i & 1) {
                if (i == eff) shown = n;
                list[n++] = i;
            }
        const char* label = eff >= 0 ? gyro::kButtons[eff].label : st.gyroButton.c_str();  // (one set in settings.ini)
        const int cur = std::max(shown, 0);
        const int next = n ? choiceStep(cur, n, selector("gyrobutton", label, cur > 0, cur < n - 1, sel), sel) : cur;
        if (n && (next != cur || (shown < 0 && sel && (s_in.dx || s_in.accept)))) {
            st.gyroButton = gyro::kButtons[list[next]].sdlName;
            s_changed = true;
        }
    }
    if (gyroSpeedRow("Gyro turning", settings::get().gyroSpeedX,
                     "How far the view turns left / right for a turn of the controller: 100% as far as the controller "
                     "(up to the game's own limit, about 200 degrees a second)."))
        s_changed = true;
    if (gyroSpeedRow("Gyro pitch", settings::get().gyroSpeedY,
                     "How far the view goes up / down for a tilt of the controller: 100% as far as the controller."))
        s_changed = true;
    if (toggleRow("Invert gyro pitch", settings::get().gyroInvertY,
                  "Off: tilting the top of the controller toward you looks up. On: it looks down."))
        s_changed = true;
    heading("SAVE STATES");
    {
        settings::Settings& st = settings::get();
        const bool sel = rowBegin("State slot", "The slot the save state hotkeys use (the next / previous slot hotkeys "
                                                "change it too). States are kept in the folder states, beside the settings.");
        const std::string info = state::slotInfo(st.stateSlot);
        char buf[64];
        snprintf(buf, sizeof buf, "SLOT %d   %s", st.stateSlot, info.empty() ? "EMPTY" : info.c_str());
        const int cur = st.stateSlot - 1;
        const int next = choiceStep(cur, state::kSlots, selector("slot", buf, cur > 0, cur < state::kSlots - 1, sel), sel);
        if (next != cur) {
            st.stateSlot = next + 1;
            s_changed = true;
        }
    }
    if (buttonRow("Save state now", "SAVE", "Saves the game as it is right now into the slot."))
        state::request(state::Op::Save, settings::get().stateSlot);
    if (buttonRow("Load state now", "LOAD", "Puts the game back the way it was saved in the slot."))
        state::request(state::Op::Load, settings::get().stateSlot);
    {  // both devices' hotkeys at a glance (the HOTKEYS rows below show and change one device's)
        const std::string padSave = hotkeys::label(settings::HkSaveState, true),
                          padLoad = hotkeys::label(settings::HkLoadState, true),
                          keySave = hotkeys::label(settings::HkSaveState, false),
                          keyLoad = hotkeys::label(settings::HkLoadState, false);
        wrappedText("Controller: " + padSave + " saves, " + padLoad + " loads.   Keyboard: " + keySave + " saves, " + keyLoad + " loads.", kHolo);
    }
    heading("INPUT DEVICE");
    {
        const bool sel = rowBegin("Remap", "Which device's bindings this page shows and changes.");
        const int step = selector("device", s_padDevice ? "CONTROLLER" : "KEYBOARD", s_padDevice, !s_padDevice, sel);
        if (step || (sel && (s_in.dx || s_in.accept)) ) {
            const bool want = step ? step > 0 : (s_in.dx ? s_in.dx > 0 : !s_padDevice);
            s_padDevice = want;
        }
    }
    const bool noPad = s_padDevice && !aurora::pad::port_controller(0);
    if (buttonRow("Reset to defaults", "RESET", "Puts back the original bindings and hotkeys of the device shown.") &&
        !noPad) {
        aurora::pad::reset_to_defaults(profileTarget());
        aurora::pad::save_profiles();
        hotkeys::resetDefaults(s_padDevice);
    }
    if (noPad) {
        ImGui::TextDisabled("No controller connected.");
        return;
    }
    if (s_padDevice) {
        SDL_Gamepad* pad = targetGamepad();
        const char* name = pad ? SDL_GetGamepadName(pad) : nullptr;
        ImGui::TextDisabled("%s", name ? name : "Controller");
    }
    heading("HOTKEYS");
    static const char* const kHotkeyNames[settings::HkCount] = {"Save state", "Load state", "Next slot", "Previous slot",
                                                                "Texture packs on / off", "Log marker", "Next camera"};
    for (int a = 0; a < settings::HkCount; a++) {
        ImGui::PushID(100 + a);
        const bool capturing = hotkeys::captureAction() == a || s_pendingHotkey == a;
        const std::string text = capturing ? std::string("HOLD, THEN LET GO...")
                                           : hotkeys::label(a, s_padDevice);
        const bool idle = !rebindingNow();
        const std::string padHelp = std::string("Press ") + padName("A", "Cross") +
                                    " (or click), then hold the buttons together - " + padBackName(false) + " + " + padName("RB", "R1") +
                                    " - and let go. " + padName("X", "Square") + " or a right-click clears it.";
        const bool pressed = buttonRow(kHotkeyNames[a], text.c_str(),
                                       s_padDevice ? padHelp.c_str()
                                                   : "Press Enter (or click), then hold the keys together and let go. Delete "
                                                     "or a right-click clears it. Esc cancels.",
                                       capturing ? kGold : kText);
        const bool sel = s_rowSel[s_section] == s_row - 1;
        if (pressed && idle) s_pendingHotkey = a;  // listens once the click / A / Enter is released
        if (idle && (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (sel && s_in.clear))) hotkeys::clear(a, s_padDevice);
        ImGui::PopID();
    }
    if (!s_padDevice && settings::get().keyboardLayout != 2) {
        // the Master Collection layouts (Konami's keys) with the player's own keys on top (input.cpp)
        settings::Settings& st = settings::get();
        const bool a = st.keyboardLayout == 1;
        heading(a ? "KEYBOARD: LAYOUT A" : "KEYBOARD AND MOUSE: LAYOUT B");
        if (toggleRow("Aim with the right mouse button", st.aimMouse,
                      "As in Metal Gear Solid V: hold the right mouse button to raise the weapon, click the left "
                      "one to fire; let go of the right button without firing to put the weapon down. The left "
                      "button alone punches. Off: the Weapon key below (hold to aim, let go to fire)."))
            s_changed = true;
        const int count = settings::kKbmActionCount;
        for (int i = 0; i < count; i++) {
            if (st.aimMouse && (i == settings::KbmWeapon || i == settings::KbmLower)) continue;  // (the mouse has them)
            ImGui::PushID(1000 + i);
            const bool capturing = s_kbmCaptureRow == i || s_kbmPending == i;
            std::string text;
            if (capturing) {
                text = "PRESS A KEY OR MOUSE BUTTON...";
            } else {
                for (int c : input::kbmInputs(i)) text += (text.empty() ? "" : " / ") + input::kbmInputLabel(c);
                if (text.empty()) text = "-";
            }
            const bool own = !st.kbmBinds[size_t(i)].empty();
            const bool idle = !rebindingNow();
            const bool pressed = buttonRow(input::kbmActionLabel(i), text.c_str(),
                                           "Enter or A (or a click), then the new key or mouse button. Delete or a "
                                           "right-click on the row: nothing. Esc cancels.",
                                           capturing ? kGold : own ? kAmber : kText);
            const bool sel = s_rowSel[s_section] == s_row - 1;
            if (pressed && idle) s_kbmPending = i;  // listens once the click / A / Enter is let go
            if (idle && (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (sel && s_in.clear))) {
                input::kbmBind(i, 0);
                s_changed = true;
            }
            ImGui::PopID();
        }
        infoRow("Menus: confirm / cancel", "H, ENTER / SPACE, BACKSPACE",
                "In menus, the title and the codec these keys always confirm and cancel; the pause and codec keys "
                "above close the codec.",
                kText);
        infoRow("Look around in first person", "MOUSE", "Mouse look speed and Raw mouse look above.", kText);
        if (input::kbmCustomized() &&
            buttonRow("Reset keys", a ? "LAYOUT A'S KEYS" : "LAYOUT B'S KEYS",
                      "Back to the Master Collection layout's own keys (the layout chosen above)."))
            input::kbmResetBindings(), s_changed = true;
        return;
    }
    // the controller in the MGS2 layout: a row per action (its A, B, X, Y, Z and Start rows below are
    // the layout's, so they are left out there)
    const bool mgs2Pad = s_padDevice && settings::get().buttonLayout == 0;
    if (mgs2Pad) {
        heading("CONTROLLER: MGS2 LAYOUT");
        for (int i = 0; i < settings::kPadActionCount; i++) {
            ImGui::PushID(2000 + i);
            const bool capturing = s_padCaptureRow == i || s_padPending == i;
            std::string text;
            if (capturing) {
                text = "PRESS A BUTTON...";
            } else {
                for (int b : input::padButtons(i)) text += (text.empty() ? "" : " / ") + padButtonLabel(b);
                if (text.empty()) text = "-";
            }
            const bool own = !settings::get().padBinds[size_t(i)].empty();
            const bool idle = !rebindingNow();
            const std::string help = std::string("Press ") + padName("A", "Cross") +
                                     " (or click), then the button for it - any button, the sticks and triggers aside. A "
                                     "button bound here leaves the action that had it. " + padName("X", "Square") +
                                     " or a right-click: nothing. Esc cancels.";
            const bool pressed = buttonRow(input::padActionLabel(i), text.c_str(), help.c_str(),
                                           capturing ? kGold : own ? kAmber : kText);
            const bool sel = s_rowSel[s_section] == s_row - 1;
            if (pressed && idle) s_padPending = i;  // listens once the click / A is let go
            if (idle && (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (sel && s_in.clear))) {
                input::padBind(i, -1);
                s_changed = true;
            }
            ImGui::PopID();
        }
        infoRow("Items / weapons", padName("LT / RT", "L2 / R2"),
                "The triggers: a tap switches the item / weapon, holding opens the window (Quick change on taps "
                "above); against a wall they peek around its corner. The trigger rows below bind them.",
                kText);
        infoRow("Lower the weapon", settings::get().lowerWeapon == 0 ? std::string("OFF") : std::string("STICK CLICK"),
                "Lower weapon above.", kText);
        infoRow("Menus: confirm / cancel", padName("A / B", "CROSS / CIRCLE"),
                "In menus, the title and the codec the face buttons confirm and cancel by position, whatever the "
                "actions above use.",
                kText);
        if (input::padCustomized() && buttonRow("Reset buttons", "MGS2 LAYOUT'S",
                                                "Back to the Master Collection layout's own buttons."))
            input::padResetBindings(), s_changed = true;
    }
    heading(mgs2Pad ? "GAMECUBE CONTROLLER: STICKS, D-PAD, TRIGGERS" : "GAMECUBE CONTROLLER");
    // what each GameCube button does in play (the GameCube layout and the keyboard's GameCube keys)
    static const char* const kRowActions[] = {"WEAPON", "PUNCH", "CRAWL", "ACTION", "FIRST PERSON", "+ B PAUSE, + A CODEC",
                                              "ITEMS", "WEAPONS"};
    for (int i = 0; i < int(rows.size()); i++) {
        const ControlRow& row = rows[size_t(i)];
        if (mgs2Pad && i < 6) continue;  // (A, B, X, Y, Z, Start: the actions above)
        ImGui::PushID(i);
        const std::string rowName = i < int(std::size(kRowActions)) ? std::string(row.name) + "  (" + kRowActions[i] + ")"
                                                                       : std::string(row.name);
        const bool capturing = s_captureRow == i || s_pendingCapture == i;
        const std::string text = capturing ? std::string("PRESS A KEY OR BUTTON...") : bindingText(row);
        const bool idle = s_captureRow < 0 && s_pendingCapture < 0 && s_pendingHotkey < 0 && !hotkeys::capturing();
        const std::string help = std::string("Press ") + padName("A", "Cross") +
                                 " / Enter (or click), then the new key or button. " + padName("X", "Square") +
                                 " / Delete or a right-click clears it. " + padBackName(false) + " / Esc cancels.";
        const bool pressed = buttonRow(rowName.c_str(), text.c_str(), help.c_str(), capturing ? kGold : kText);
        const bool sel = s_rowSel[s_section] == s_row - 1;
        if (pressed && idle) s_pendingCapture = i;  // listens once the click / A / Enter is released
        if (idle && (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (sel && s_in.clear))) clearRow(row);
        ImGui::PopID();
    }
}

// ---------------------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------------------
void switchSection(int i) {
    if (i == s_section) return;
    browseClose();
    s_section = i;
    s_castToPlayed = i == Characters, s_castRow = s_rowSel[Characters], s_castSettled = 0;
    s_scrollToSel = true;
    s_confirmQuit = false;
    s_confirmReset = false;
    s_confirmLauncher = false;
    s_textEditing = false;
    s_pendingCapture = -1;
    s_pendingHotkey = -1;
    hotkeys::captureCancel();
}

// the controller's Back: down now, and whether another button went down meanwhile (menuEvent)
bool s_backDown = false, s_backChord = false;
// a short message at the top of the screen (save states)
std::string s_toast;
u64 s_toastTb = 0;
double s_toastSecs = 2.5;

// a small key cap: the button that does something here
constexpr float kCapPx = 17.f;
float keyCapWidth(const char* text) { return std::max(textWidth(s_font, kCapPx * s_ui, text, 1.f * s_ui) + 20.f * s_ui, 40.f * s_ui); }
void keyCap(ImDrawList* dl, ImVec2 c, const char* text, bool lit) {
    const float px = kCapPx * s_ui;
    const float tw = textWidth(s_font, px, text, 1.f * s_ui);
    const ImVec2 half(keyCapWidth(text) * 0.5f, 15.f * s_ui);
    const ImVec2 a(c.x - half.x, c.y - half.y), b(c.x + half.x, c.y + half.y);
    dl->AddRectFilled(a, b, lit ? alpha(kAmber, 200) : IM_COL32(8, 24, 14, 220), 6.f * s_ui);
    dl->AddRect(a, b, lit ? kGold : alpha(kGold, 140), 6.f * s_ui, 0, 1.5f * s_ui);
    drawText(dl, s_font, px, ImVec2(c.x - tw * 0.5f, c.y - px * 0.55f), lit ? IM_COL32(0, 20, 12, 255) : kGold, text, 1.f * s_ui);
}

// The screen's parts. Very wide ones (32:9, three screens) keep the page in the middle 21:9: the bars
// run on to the edges.
struct Layout {
    float x0, x1;             // the page's left and right
    float barH, footY;        // the tab bar's height; where the bottom bar starts
    float top, bottom;        // the page's
    bool wide;                // room for the panel beside the list
    float listW;              // the list's width
    ImVec2 sideA, sideB;      // the panel's place (wide: beside the list; else the box under it)
};
Layout layout(ImVec2 disp) {
    Layout l{};
    const float w = std::min(disp.x, disp.y * 2.42f);
    l.wide = w / s_ui >= 1500.f;
    const float margin = (l.wide ? 56.f : 30.f) * s_ui;
    l.x0 = (disp.x - w) * 0.5f + margin;
    l.x1 = (disp.x + w) * 0.5f - margin;
    l.barH = 72.f * s_ui;
    l.footY = disp.y - 54.f * s_ui;
    l.top = l.barH + 22.f * s_ui;
    l.bottom = l.footY - 16.f * s_ui;
    if (l.wide) {
        const float side = std::clamp((l.x1 - l.x0) * 0.33f, 460.f * s_ui, 860.f * s_ui);
        l.listW = l.x1 - l.x0 - side - 30.f * s_ui;
        l.sideA = ImVec2(l.x1 - side, l.top + 6.f * s_ui);
        l.sideB = ImVec2(l.x1, l.bottom);
    } else {
        l.listW = l.x1 - l.x0;
        l.sideA = ImVec2(l.x0, l.bottom - 132.f * s_ui);
        l.sideB = ImVec2(l.x1, l.bottom);
        l.bottom = l.sideA.y - 14.f * s_ui;
    }
    return l;
}

// The tabs: the bar across the screen's top, LB / RB (Q / E) caps at its ends. Each tab is as wide as
// its name asks for, all of them together as wide as the page; the red of the active one slides over.
void tabBar(ImVec2 disp, const Layout& l) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = l.barH;
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, h), IM_COL32(12, 42, 26, 250), IM_COL32(12, 42, 26, 250), IM_COL32(4, 15, 9, 250), IM_COL32(4, 15, 9, 250));
    dl->AddRectFilledMultiColor(ImVec2(0, h), ImVec2(disp.x, h + 14.f * s_ui), IM_COL32(0, 0, 0, 130), IM_COL32(0, 0, 0, 130), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));
    dl->AddRectFilled(ImVec2(0, h - 2.f * s_ui), ImVec2(disp.x, h), alpha(kGold, 210));
    const char* const prev = s_usingPad ? padName("LB", "L1") : "Q";
    const char* const next = s_usingPad ? padName("RB", "R1") : "E";
    const float capW = std::max(keyCapWidth(prev), keyCapWidth(next)), gap = 14.f * s_ui;
    const float x0 = l.x0 + capW + gap, x1 = l.x1 - capW - gap;
    float px = 23.f * s_ui, tr = 3.f * s_ui, padX = 16.f * s_ui, name[SectionCount], total = 0.f;
    for (int i = 0; i < SectionCount; i++) total += name[i] = textWidth(s_font, px, kSectionNames[i], tr);
    const float room = x1 - x0 - 2.f * padX * float(SectionCount);
    if (total > room) {  // (a narrow window: all of them smaller together)
        const float k = std::max(room, 1.f) / total;
        px *= k, tr *= k, total *= k;
        for (float& n : name) n *= k;
    }
    const float spare = std::max(0.f, room - total) / float(SectionCount);
    float tabX[SectionCount + 1] = {x0};
    for (int i = 0; i < SectionCount; i++) tabX[i + 1] = tabX[i] + name[i] + 2.f * padX + spare;

    static float at0 = 0.f, at1 = 0.f, forX0 = -1.f, forX1 = -1.f;
    const float to0 = tabX[s_section], to1 = tabX[s_section + 1];
    if (s_focus || forX0 != x0 || forX1 != x1) at0 = to0, at1 = to1, forX0 = x0, forX1 = x1;  // (just opened, resized: there at once)
    const float k = 1.f - std::exp(-std::min(ImGui::GetIO().DeltaTime, 0.1f) * 20.f);
    at0 += (to0 - at0) * k;
    at1 += (to1 - at1) * k;

    int hot = -1;
    for (int i = 0; i < SectionCount; i++) {
        ImGui::SetCursorScreenPos(ImVec2(tabX[i], 0.f));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##tab", ImVec2(tabX[i + 1] - tabX[i], h)) && s_captureRow < 0) switchSection(i);
        if (ImGui::IsItemHovered()) hot = i;
        ImGui::PopID();
    }
    for (int i = 1; i < SectionCount; i++) dl->AddLine(ImVec2(tabX[i], h * 0.32f), ImVec2(tabX[i], h * 0.68f), alpha(kGold, 70), std::max(1.f, 1.5f * s_ui));
    if (hot >= 0 && hot != s_section)
        dl->AddRectFilled(ImVec2(tabX[hot] + 3.f * s_ui, 9.f * s_ui), ImVec2(tabX[hot + 1] - 3.f * s_ui, h - 11.f * s_ui), alpha(kHolo, 45));
    panel(dl, ImVec2(at0 + 2.f * s_ui, 9.f * s_ui), ImVec2(at1 - 2.f * s_ui, h - 11.f * s_ui), 11.f * s_ui, IM_COL32(178, 28, 34, 255), IM_COL32(104, 12, 17, 255),
          IM_COL32(255, 112, 108, 255), 1.f * s_ui);
    for (int i = 0; i < SectionCount; i++) {
        const float mid = (tabX[i] + tabX[i + 1]) * 0.5f;
        const bool on = i == s_section;
        drawText(dl, s_font, px, ImVec2(mid - name[i] * 0.5f, h * 0.5f - px * 0.56f), on ? IM_COL32(255, 246, 246, 255) : hot == i ? kGold : IM_COL32(158, 204, 174, 255),
                 kSectionNames[i], tr);
    }
    const auto end = [&](float cx, const char* text, bool lit, int step) {
        ImGui::SetCursorScreenPos(ImVec2(cx - capW * 0.5f, 0.f));
        ImGui::PushID(step);
        if (ImGui::InvisibleButton("##step", ImVec2(capW, h)) && s_captureRow < 0) switchSection((s_section + SectionCount + step) % SectionCount);
        lit |= ImGui::IsItemHovered();
        ImGui::PopID();
        keyCap(dl, ImVec2(cx, h * 0.5f - 1.f * s_ui), text, lit);
    };
    end(l.x0 + capW * 0.5f, prev, s_navKey[NavPrevTab].held || ImGui::IsKeyDown(ImGuiKey_Q), -1);
    end(l.x1 - capW * 0.5f, next, s_navKey[NavNextTab].held || ImGui::IsKeyDown(ImGuiKey_E), 1);
}

// The bar at the bottom: the buttons and what they do here (the mouse can press the last ones), and at
// the right the version, or the newer one there is. close / launch: that one was pressed.
void footer(ImVec2 disp, const Layout& l, bool& close, bool& launch) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float y = l.footY, cy = (y + disp.y) * 0.5f + 1.f * s_ui;
    dl->AddRectFilledMultiColor(ImVec2(0, y), disp, IM_COL32(8, 28, 17, 245), IM_COL32(8, 28, 17, 245), IM_COL32(3, 11, 7, 250), IM_COL32(3, 11, 7, 250));
    dl->AddRectFilled(ImVec2(0, y), ImVec2(disp.x, y + std::max(1.f, 1.5f * s_ui)), alpha(kGold, 110));
    const float px = 17.f * s_ui, tr = 2.f * s_ui;
    // the right end first: the hints get what it leaves
    const update::Status us = update::status();
    const bool news = us.phase == update::Phase::Available || us.phase == update::Phase::Ready;
    const std::string ver = news ? "UPDATE " + us.latest + " AVAILABLE" : std::string("TWIN SNAKES DECOMP  ") + update::version();
    const float verX = l.x1 - textWidth(s_font, px, ver.c_str(), tr);
    drawText(dl, s_font, px, ImVec2(verX, cy - px * 0.56f), news ? kAmber : alpha(kDim, 210), ver.c_str(), tr);

    enum Press { None, Close, Launch, Clear };
    struct Hint {
        const char* cap;
        const char* what;
        Press press = None;
    };
    std::vector<Hint> hints;
    // (a PlayStation controller's buttons by their names: cross, circle, square, L1 / R1, ...)
    const char* const accept = padName("A", "CROSS");
    const char* const back = padName("B", "CIRCLE");
    const char* const clear = padName("X", "SQUARE");
    if (s_browsing && s_section == s_browseSection) {
        if (s_usingPad) hints = {{"D-PAD", "MOVE"}, {accept, "OPEN, SELECT"}, {clear, "PARENT FOLDER"}, {back, "BACK"}};
        else hints = {{"ARROWS", "MOVE"}, {"ENTER", "OPEN, SELECT"}, {"BACKSPACE", "PARENT FOLDER"}, {"ESC", "BACK"}};
    } else {
        if (s_usingPad) hints = {{"D-PAD", "MOVE, CHANGE"}, {accept, "SELECT"}};
        else hints = {{"ARROWS", "MOVE, CHANGE"}, {"ENTER", "SELECT"}};
        if (s_section == Controls) hints.push_back({s_usingPad ? clear : "DEL", "CLEAR"});
        if (s_section == Mods && s_modRemovable) hints.push_back({s_usingPad ? clear : "DEL", "REMOVE", Clear});
        if (!s_launcher) hints.push_back({s_usingPad ? back : "ESC", "CLOSE", Close});
        else if (s_usingPad) hints.push_back({padStartName(), "LAUNCH", Launch});
    }
    float x = l.x0;
    for (const Hint& hint : hints) {
        const float cw = keyCapWidth(hint.cap), tw = textWidth(s_font, px, hint.what, tr);
        if (x + cw + 10.f * s_ui + tw > verX - 20.f * s_ui) break;
        bool lit = false;
        if (hint.press != None) {
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            ImGui::PushID(hint.what);
            if (ImGui::InvisibleButton("##hint", ImVec2(cw + 10.f * s_ui + tw, disp.y - y)))
                (hint.press == Close ? close : hint.press == Launch ? launch : s_in.clear) = true;
            lit = ImGui::IsItemHovered();
            ImGui::PopID();
        }
        keyCap(dl, ImVec2(x + cw * 0.5f, cy), hint.cap, lit);
        drawText(dl, s_font, px, ImVec2(x + cw + 10.f * s_ui, cy - px * 0.56f), lit ? kGold : alpha(kText, 200), hint.what, tr);
        x += cw + 10.f * s_ui + tw + 34.f * s_ui;
    }
}

// The selected row's name and what it does, wrapped into a box, smaller where there is much to say;
// returns where it ended
float description(ImDrawList* dl, ImVec2 a, ImVec2 b, float titlePx, float px) {
    if (!s_font) return a.y;
    const float w = b.x - a.x, room = b.y - a.y;
    const char* const help = s_help ? s_help : "";
    const float least = 0.62f;
    float k = 1.f;
    ImVec2 title{}, text{};
    for (;; k -= 0.04f) {
        title = titlePx > 0.f ? s_font->CalcTextSizeA(titlePx * k, FLT_MAX, w, s_helpTitle.c_str()) : ImVec2(0, 0);
        text = s_font->CalcTextSizeA(px * k, FLT_MAX, w, help);
        if (title.y + (titlePx > 0.f ? 10.f * s_ui : 0.f) + text.y <= room || k <= least) break;
    }
    dl->PushClipRect(a, ImVec2(b.x + 2.f, b.y + 2.f), true);
    float y = a.y;
    if (titlePx > 0.f) {
        dl->AddText(s_font, titlePx * k, ImVec2(a.x, y), kGold, s_helpTitle.c_str(), nullptr, w);
        y += title.y + 10.f * s_ui;
    }
    dl->AddText(s_font, px * k, ImVec2(a.x, y), IM_COL32(190, 218, 200, 255), help, nullptr, w);
    dl->PopClipRect();
    return y + text.y;
}

// A radar scope in the panel's free space, for the look only: rings, a slow sweep, and guards with
// their fields of view that light up as it passes them
void radarScope(ImDrawList* dl, ImVec2 c, float r, float t) {
    constexpr float kTurn = 6.2831853f;
    const float line = std::max(1.f, 1.2f * s_ui);
    dl->AddCircleFilled(c, r, IM_COL32(3, 22, 13, 150), 72);
    for (int i = 1; i <= 3; i++) dl->AddCircle(c, r * float(i) / 3.f, alpha(kHolo, i == 3 ? 150 : 60), 72, i == 3 ? 1.6f * line : line);
    dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), alpha(kHolo, 50), line);
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), alpha(kHolo, 50), line);
    for (int i = 0; i < 36; i++) {
        const float a = float(i) / 36.f * kTurn, in = i % 9 ? 0.96f : 0.91f;
        dl->AddLine(ImVec2(c.x + std::cos(a) * r * in, c.y + std::sin(a) * r * in), ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r), alpha(kGold, 110), line);
    }
    const float sweep = std::fmod(t * 0.9f, kTurn);
    sweepWedge(dl, c, r, sweep, 0.03f, 40, 70);
    dl->AddLine(c, ImVec2(c.x + std::cos(sweep) * r, c.y + std::sin(sweep) * r), alpha(kGold, 200), 1.5f * line);
    // (angle and distance from the middle, the way it looks, how far it turns its head)
    static constexpr float kGuards[][4] = {{0.7f, 0.62f, 2.4f, 0.5f}, {2.5f, 0.78f, 5.6f, 0.35f}, {4.1f, 0.5f, 1.0f, 0.6f}, {5.5f, 0.82f, 3.4f, 0.4f}};
    for (const auto& g : kGuards) {
        float since = std::fmod(sweep - g[0] + 2.f * kTurn, kTurn);  // (how far the sweep is past it)
        const float lit = std::exp(-since * 0.55f);
        const ImVec2 p(c.x + std::cos(g[0]) * r * g[1], c.y + std::sin(g[0]) * r * g[1]);
        const float look = g[2] + std::sin(t * 0.7f + g[0]) * g[3], far_ = r * 0.27f;
        dl->PathLineTo(p);
        dl->PathArcTo(p, far_, look - 0.42f, look + 0.42f, 10);
        dl->PathFillConvex(alpha(kAmber, int(14.f + 62.f * lit)));
        dl->AddCircleFilled(p, 4.5f * s_ui, alpha(kAlert, int(70.f + 185.f * lit)), 16);
    }
    dl->AddCircleFilled(c, 5.f * s_ui, kText, 16);
    dl->AddCircle(c, 9.f * s_ui, alpha(kText, 90), 20, line);
}

// The selected mod's picture (16:9), if it has one
uint64_t modPicture() { return s_section == Mods && !s_browsing && !s_modPicture.empty() ? modstore::picture(s_modPicture) : 0; }
void drawModPicture(ImDrawList* dl, uint64_t texture, ImVec2 a, ImVec2 b) {
    dl->AddImage(ImTextureID(texture), a, b);
    dl->AddRect(a, b, alpha(kGold, 120), 0.f, 0, std::max(1.f, 1.2f * s_ui));
    brackets(dl, a, b, 20.f * s_ui, kAmber, 2.f * s_ui);
}

// The panel beside the list: the port's name, what the selected row does, how things stand
void sidePanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float t) {
    panel(dl, a, b, 28.f * s_ui, IM_COL32(8, 26, 16, 232), IM_COL32(2, 9, 5, 240), alpha(kGold, 150), 1.2f * s_ui);
    brackets(dl, a, b, 42.f * s_ui, kAmber, 2.f * s_ui);
    const float pad = 34.f * s_ui, x0 = a.x + pad, x1 = b.x - pad;
    float y = a.y + 26.f * s_ui;
    {
        float px = 66.f * s_ui, tr = 9.f * s_ui;
        const float full = textWidth(s_fontBig, px, "TWIN SNAKES", tr);
        if (full > x1 - x0) px *= (x1 - x0) / full, tr *= (x1 - x0) / full;
        drawText(dl, s_fontBig, px, ImVec2(x0, y), kGold, "TWIN SNAKES", tr, alpha(kAmber, 50));
        y += px * 1.06f;
        // a red tag (like the game's alert bars), and the rest of the name
        const float spx = 18.f * s_ui, str = 3.f * s_ui;
        const char* const tag = s_launcher ? "MISSION BRIEFING" : "EQUIPMENT";
        const float tw = textWidth(s_font, spx, tag, str);
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + tw + 20.f * s_ui, y + spx + 8.f * s_ui), kAlert);
        drawText(dl, s_font, spx, ImVec2(x0 + 10.f * s_ui, y + 3.f * s_ui), IM_COL32(245, 236, 236, 255), tag, str);
        const float dtr = 9.f * s_ui;
        drawText(dl, s_font, spx * 1.15f, ImVec2(std::max(x0 + tw + 36.f * s_ui, x1 - textWidth(s_font, spx * 1.15f, "DECOMP", dtr)), y + 2.f * s_ui), kHolo, "DECOMP", dtr);
        y += spx + 26.f * s_ui;
    }
    dl->AddLine(ImVec2(x0, y), ImVec2(x1, y), alpha(kGold, 80), 1.f);
    y += 22.f * s_ui;

    // at the bottom: the lamp, and in play the game's own time
    float low = b.y - 26.f * s_ui;
    {
        const float px = 17.f * s_ui, tr = 2.f * s_ui, cy = low - px * 0.5f;
        const float blink = 0.5f + 0.5f * std::sin(t * 3.f);
        const ImVec2 lamp(x0 + 11.f * s_ui, cy);
        dl->AddCircleFilled(lamp, 6.f * s_ui, alpha(kAlert, int(120 + 135 * blink)), 20);
        dl->AddCircle(lamp, 11.f * s_ui, alpha(kAlert, 130), 24, 1.f);
        const char* const status = s_launcher ? "STANDING BY" : "INFILTRATION IN PROGRESS";
        drawText(dl, s_font, px, ImVec2(x0 + 32.f * s_ui, cy - px * 0.56f), kDim, status, tr);
        if (const int secs = s_launcher ? -1 : gamePlaySeconds(); secs >= 0) {
            char buf[32];
            snprintf(buf, sizeof buf, "%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60);
            const float tw = textWidth(s_font, px, buf, tr);
            if (x0 + 32.f * s_ui + textWidth(s_font, px, status, tr) + 20.f * s_ui + tw < x1) drawText(dl, s_font, px, ImVec2(x1 - tw, cy - px * 0.56f), kHolo, buf, tr);
        }
        low = cy - 26.f * s_ui;
    }
    dl->AddLine(ImVec2(x0, low), ImVec2(x1, low), alpha(kGold, 50), 1.f);
    if (const uint64_t picture = modPicture()) {
        const float h = std::min((x1 - x0) * 9.f / 16.f, (low - y) * 0.5f), w = h * 16.f / 9.f, mid = (x0 + x1) * 0.5f;
        drawModPicture(dl, picture, ImVec2(mid - w * 0.5f, y), ImVec2(mid + w * 0.5f, y + h));
        y += h + 20.f * s_ui;
    }
    if (s_help || !s_helpTitle.empty()) y = description(dl, ImVec2(x0, y), ImVec2(x1, low - 16.f * s_ui), 31.f * s_ui, 25.f * s_ui);
    // the rest of it: the radar (where there is room for one worth looking at)
    const float r = std::min((x1 - x0) * 0.36f, (low - y) * 0.5f - 26.f * s_ui);
    if (r >= 90.f * s_ui) radarScope(dl, ImVec2((x0 + x1) * 0.5f, low - 26.f * s_ui - r), r, t);
}

// The same words in a box of their own (a narrow window; under CHARACTERS' picture)
void helpBox(ImDrawList* dl, ImVec2 a, ImVec2 b, bool title) {
    panel(dl, a, b, 16.f * s_ui, IM_COL32(8, 26, 16, 232), IM_COL32(2, 9, 5, 240), alpha(kGold, 110), 1.f * s_ui);
    const float pad = 18.f * s_ui;
    if (const uint64_t picture = title ? modPicture() : 0) {
        const float h = b.y - a.y - 20.f * s_ui, w = h * 16.f / 9.f;
        drawModPicture(dl, picture, ImVec2(a.x + 10.f * s_ui, a.y + 10.f * s_ui), ImVec2(a.x + 10.f * s_ui + w, b.y - 10.f * s_ui));
        a.x += w + 10.f * s_ui;
    }
    description(dl, ImVec2(a.x + pad, a.y + pad * 0.7f), ImVec2(b.x - pad, b.y - pad * 0.6f), title ? 24.f * s_ui : 0.f, 21.f * s_ui);
}

// R2_MENU_PAD=1 (pictures): the menu as with a controller in use, =ps with a PlayStation one (automated
// runs read no controllers in the menu)
void testPadHints() {
    const char* v = getenv("R2_MENU_PAD");
    if (!v || !*v || *v == '0') return;
    s_usingPad = s_padDevice = true;
    if (!strcmp(v, "ps")) s_padType = SDL_GAMEPAD_TYPE_PS5, s_padPsPressed = true;
}

// R2_MENU_CLICKS="<s>:<x>,<y>[;...]" (tests): a mouse click that many seconds after the menu's first frame,
// at that place of the screen (0 to 1); the real mouse is not touched. <s>:up, down, left, right, enter or delete: that key
void testClicks() {
    static const char* const script = getenv("R2_MENU_CLICKS");
    if (!script) return;
    struct Click {
        double at;
        float x, y;
        int step = 0;
        ImGuiKey key = ImGuiKey_None;
    };
    static std::vector<Click> clicks;
    static u64 t0 = 0;
    if (!t0) {
        t0 = tbNow();
        for (const char* p = script; p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr)
            if (Click c{}; sscanf(p, "%lf:%f,%f", &c.at, &c.x, &c.y) == 3) {
                clicks.push_back(c);
            } else if (char name[16] = ""; sscanf(p, "%lf:%15[a-z]", &c.at, name) == 2) {
                static constexpr struct { const char* name; ImGuiKey key; } kKeys[] = {
                    {"up", ImGuiKey_UpArrow},       {"down", ImGuiKey_DownArrow}, {"left", ImGuiKey_LeftArrow},
                    {"right", ImGuiKey_RightArrow}, {"enter", ImGuiKey_Enter},    {"delete", ImGuiKey_Delete}};
                for (const auto& k : kKeys)
                    if (!strcmp(name, k.name)) c.key = k.key, clicks.push_back(c);
            }
    }
    ImGuiIO& io = ImGui::GetIO();
    const double t = double(tbNow() - t0) / double(kTbClock);
    for (Click& c : clicks) {
        if (c.step < 3 && t >= c.at + 0.1 * c.step) {  // (there, down, up)
            if (c.key != ImGuiKey_None) io.AddKeyEvent(c.key, c.step == 0);
            else if (c.step == 0) io.AddMousePosEvent(c.x * io.DisplaySize.x, c.y * io.DisplaySize.y);
            else io.AddMouseButtonEvent(0, c.step == 1);
            c.step++;
        }
    }
}

// returns false when the menu closed
bool drawMenu(settings::Settings& s, float t) {
    testClicks();
    // input first: B closes, LB / RB switch tabs, up / down move the selection
    const bool rebinding = rebindingNow();
    pollNav(!rebinding && !s_textEditing);  // (typing: the text field takes the keys)
    if (s_nav[NavBack]) {
        // (the folder browser, then the disc page: back a step; the in-game menu otherwise closes)
        if (!menuStepBack() && !s_launcher) return false;
        s_nav[NavBack] = false;
    }
    if (s_launcher && s_nav[NavStart] && !s_textEditing) {
        logf("menu", "launcher: controller START");
        if (discReady()) s_launch = true;
        else discPageOpen();
    }
    if (s_nav[NavPrevTab]) switchSection((s_section + SectionCount - 1) % SectionCount);
    if (s_nav[NavNextTab]) switchSection((s_section + 1) % SectionCount);
    {
        const int count = s_rowCount[s_section];
        int& sel = s_rowSel[s_section];
        if (count > 0 && (s_nav[NavUp] || s_nav[NavDown])) {
            sel = (sel + (s_nav[NavUp] ? count - 1 : 1)) % count;
            s_scrollToSel = true;
        }
    }
    s_in = {};
    s_in.dx = (s_nav[NavRight] ? 1 : 0) - (s_nav[NavLeft] ? 1 : 0);
    s_in.dxFirst = (s_navFirst[NavRight] ? 1 : 0) - (s_navFirst[NavLeft] ? 1 : 0);
    s_in.accept = s_nav[NavAccept];
    s_in.clear = s_nav[NavClear];

    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    s_ui = uiScale(disp);
    s_time = t;
    const Layout l = layout(disp);
    ImDrawList* bg = ImGui::GetBackgroundDrawList();

    // the game behind: dimmed, less so toward the right (the launcher: nothing behind yet), the radar over it
    const ImU32 left = s_launcher ? IM_COL32(3, 14, 9, 255) : IM_COL32(1, 9, 5, 190), right = s_launcher ? IM_COL32(1, 6, 4, 255) : IM_COL32(1, 9, 5, 110);
    bg->AddRectFilledMultiColor(ImVec2(0, 0), disp, left, right, right, left);
    radarBackdrop(bg, disp, t, !l.wide || s_section == Characters);
    for (float y = 2.f; y < disp.y; y += 4.f * s_ui) bg->AddLine(ImVec2(0, y), ImVec2(disp.x, y), IM_COL32(120, 255, 170, 9), 1.f);
    const float scanY = std::fmod(t * 0.1f, 1.f) * disp.y;  // a slow scan line
    bg->AddRectFilledMultiColor(ImVec2(0, scanY - 20.f * s_ui), ImVec2(disp.x, scanY), IM_COL32(120, 255, 170, 0), IM_COL32(120, 255, 170, 0),
                                IM_COL32(120, 255, 170, 20), IM_COL32(120, 255, 170, 20));

    // the interactive part: an invisible window over the whole screen
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(disp, ImGuiCond_Always);
    if (s_focus) ImGui::SetNextWindowFocus();
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoScrollWithMouse;
    s_help = nullptr;
    s_helpTitle.clear();
    bool close = false, launch = false;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##mgssnakes_menu", nullptr, flags)) {
        // (a child's font scale multiplies its parent's: this window keeps 1, the page sets it)
        if (s_font) ImGui::PushFont(s_font);
        tabBar(disp, l);  // (first: a tab pressed shows its page in the same frame)
        footer(disp, l, close, launch);

        // a page comes in from the right as its tab is chosen
        static int shown = -1;
        static u64 shownTb = 0;
        if (shown != s_section || s_focus) shown = s_section, shownTb = tbNow();
        const float in = std::clamp(float(double(tbNow() - shownTb) / double(kTbClock)) / 0.18f, 0.f, 1.f);
        const float slide = (1.f - in) * (1.f - in) * 70.f * s_ui;

        // (CHARACTERS: the list, and beside it the picture, which stays as the list scrolls)
        const bool pictured = s_section == Characters && !s_browsing;
        const float edge = 12.f * s_ui;  // (the list's own margin: the selected row's glow)
        const float pictureW = l.wide ? l.sideB.x - l.sideA.x : std::min(l.listW * 0.42f, (l.bottom - l.top) * 0.78f);
        const float listW = pictured && !l.wide ? l.listW - pictureW - 20.f * s_ui : l.listW;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14.f * s_ui, 7.f * s_ui));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12.f * s_ui, 11.f * s_ui));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(edge, 6.f * s_ui));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 8.f * s_ui);
        ImGui::SetCursorScreenPos(ImVec2(l.x0 - edge + slide, l.top));
        ImGui::BeginChild("##page", ImVec2(listW + 2.f * edge, l.bottom - l.top), ImGuiChildFlags_AlwaysUseWindowPadding);
        bodyFont(23.f * s_ui);
        {
            const float rowW = ImGui::GetContentRegionAvail().x;
            s_valueW = std::floor(std::clamp(rowW * 0.38f, std::min(330.f * s_ui, rowW * 0.5f), 640.f * s_ui));
            s_valueX = ImGui::GetCursorPosX() + rowW - s_valueW;
        }
        s_changed = s_display = false;
        s_row = 0;
        switch (s_section) {
        case Game: pageGame(s); break;
        case Gameplay: pageGameplay(s); break;
        case Display: pageDisplay(s); break;
        case Audio: pageAudio(s); break;
        case Controls: pageControls(); break;
        case Cheats: pageCheats(s); break;
        case Achievements: pageAchievements(s); break;
        case Characters: pageCharacters(s); break;
        case Coop: pageCoop(s); break;
        case Mods: pageMods(s); break;
        }
        ImGui::Dummy(ImVec2(0, 8.f * s_ui));
        if (!s_browseLeft) {  // (left the folder browser mid-page: keep the MODS row to return to)
            s_rowCount[s_section] = s_row;
            if (s_row > 0) s_rowSel[s_section] = std::clamp(s_rowSel[s_section], 0, s_row - 1);
        }
        s_browseLeft = false;
        if (s_touchScroll != 0.f) {  // a finger dragging the page (touch.cpp): it follows the finger
            ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() - s_touchScroll, 0.f, ImGui::GetScrollMaxY()));
            s_touchScroll = 0.f;
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(4);

        // beside the list (or under it)
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (pictured && !s_browsing) {
            const float helpH = 150.f * s_ui;
            if (l.wide) {
                characterPicture(s, l.sideA, ImVec2(l.sideB.x, l.sideB.y - helpH - 16.f * s_ui));
                helpBox(dl, ImVec2(l.sideA.x, l.sideB.y - helpH), l.sideB, false);
            } else {
                characterPicture(s, ImVec2(l.x1 - pictureW, l.top + 6.f * s_ui), ImVec2(l.x1, l.bottom));
                helpBox(dl, l.sideA, l.sideB, true);
            }
        } else if (l.wide) {
            sidePanel(dl, l.sideA, l.sideB, t);
        } else {
            helpBox(dl, l.sideA, l.sideB, true);
        }
        if (s_font) ImGui::PopFont();
        if (s_changed) settings::save();
        if (s_display) applyDisplaySettings();
    }
    ImGui::End();
    ImGui::PopStyleVar();
    s_focus = false;
    if (s_captureRow < 0 && s_navBackTb && tbNow() >= s_navBackTb) s_navBackTb = 0;
    if (launch) {
        logf("menu", "launcher: LAUNCH pressed");
        if (discReady()) s_launch = true;
        else discPageOpen();
    }
    return !close;
}

// a short message at the top (save states ...): 2.5 s, or as long as asked, fading out over the last half second
void drawToast(ImDrawList* fg, ImVec2 size) {
    if (s_toast.empty()) return;
    const float ui = std::clamp(size.y / 1080.f, 0.6f, 3.f);
    const double age = double(tbNow() - s_toastTb) / double(kTbClock);
    if (age >= s_toastSecs) {
        s_toast.clear();
        return;
    }
    const float a = age < s_toastSecs - 0.5 ? 1.f : float((s_toastSecs - age) / 0.5);
    const float px = 24.f * ui;
    const float tw = textWidth(s_font, px, s_toast.c_str(), 3.f * ui);
    // (under the touch controls' top row while they show, under this menu's tabs while it is open)
    const float y = touchShown() ? 0.24f * std::min(size.x, size.y) : s_open ? layout(size).barH + 44.f * ui : 64.f * ui;
    const ImVec2 c(size.x * 0.5f, y);
    const ImVec2 pa(c.x - tw * 0.5f - 22.f * ui, c.y - px * 0.5f - 12.f * ui), pb(c.x + tw * 0.5f + 22.f * ui, c.y + px * 0.5f + 12.f * ui);
    panel(fg, pa, pb, 10.f * ui, alpha(IM_COL32(6, 20, 12, 255), int(225 * a)), alpha(IM_COL32(2, 7, 4, 255), int(235 * a)),
          alpha(kGold, int(200 * a)), 1.5f * ui);
    drawText(fg, s_font, px, ImVec2(c.x - tw * 0.5f, c.y - px * 0.55f), alpha(kGold, int(255 * a)), s_toast.c_str(), 3.f * ui);
}

// R2_MENU_BIND_TEST=1 (with R2_MENU=1 R2_MENU_SECTION=4, automated runs only: their bindings
// live in build/test_cache): rebinds A and STICK UP on the keyboard through synthetic key
// presses, logs the results, then resets the keyboard profile.
void pushKey(SDL_Scancode sc) {
    for (int down = 1; down >= 0; down--) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.timestamp = SDL_GetTicksNS();
        e.key.windowID = aurora_get_window() ? SDL_GetWindowID(aurora_get_window()) : 0;
        e.key.scancode = sc;
        e.key.key = SDL_GetKeyFromScancode(sc, SDL_KMOD_NONE, false);
        e.key.down = down != 0;
        SDL_PushEvent(&e);
    }
}
// R2_MENU_TEXT_TEST=1 (with R2_MENU=1 R2_MENU_SECTION=6 R2_MENU_ROW=1 and R2_INPUT set): types
// into the achievements page's user name row through synthetic key and text events
void pushText(const char* text) {
    SDL_Event e{};
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.timestamp = SDL_GetTicksNS();
    e.text.windowID = aurora_get_window() ? SDL_GetWindowID(aurora_get_window()) : 0;
    e.text.text = SDL_strdup(text);  // (SDL keeps it for the event's lifetime; a test, leaked)
    SDL_PushEvent(&e);
}
void textSelfTest() {
    static const bool on = envFlag("R2_MENU_TEXT_TEST") && getenv("R2_INPUT");
    if (!on) return;
    static int k = 0;
    switch (++k) {
    case 30: logf("menu", "text test: user '%s', editing %d", s_raUser.c_str(), s_textEditing); pushKey(SDL_SCANCODE_RETURN); break;
    case 40: logf("menu", "text test: editing %d after Enter", s_textEditing); pushText("Wedge"); break;
    case 50: pushText("Antilles"); break;
    case 60: pushKey(SDL_SCANCODE_RETURN); break;
    case 70: logf("menu", "text test: user '%s', editing %d", s_raUser.c_str(), s_textEditing); pushKey(SDL_SCANCODE_RETURN); break;
    case 80: pushText("x"); break;
    case 90: pushKey(SDL_SCANCODE_ESCAPE); break;
    case 100: logf("menu", "text test: after Esc: user '%s', editing %d, menu open %d", s_raUser.c_str(), s_textEditing, s_open); break;
    }
}

// R2_MENU_CHEAT_TEST=1 (with R2_MENU=1 R2_MENU_SECTION=5 R2_MENU_ROW=11, the PSG1, and R2_INPUT set):
// the softlock warning's second press - Enter once (warned, not given), again (given), again (off);
// then Every weapon: Enter (warned), down and back up (canceled), Enter (warned), Enter (all given)
void cheatSelfTest() {
    static const bool on = envFlag("R2_MENU_CHEAT_TEST") && getenv("R2_INPUT");
    if (!on) return;
    static int k = 0;
    const unsigned w = settings::get().cheatWeapons;
    switch (++k) {
    case 30: pushKey(SDL_SCANCODE_RETURN); break;
    case 60: logf("menu", "cheat test: PSG1 pressed once: weapons %X", w); break;
    case 120: pushKey(SDL_SCANCODE_RETURN); break;
    case 150: logf("menu", "cheat test: PSG1 pressed again: weapons %X", w); pushKey(SDL_SCANCODE_RETURN); break;
    case 180: logf("menu", "cheat test: PSG1 pressed a third time: weapons %X", w); break;
    case 200: case 205: case 210: pushKey(SDL_SCANCODE_UP); break;
    case 240: logf("menu", "cheat test: on row %d", s_rowSel[s_section]); pushKey(SDL_SCANCODE_RETURN); break;
    case 270: logf("menu", "cheat test: Every weapon pressed once: weapons %X", w); pushKey(SDL_SCANCODE_DOWN); break;
    case 290: pushKey(SDL_SCANCODE_UP); break;
    case 310: pushKey(SDL_SCANCODE_RETURN); break;
    case 340: logf("menu", "cheat test: after moving off and back, pressed once: weapons %X", w); pushKey(SDL_SCANCODE_RETURN); break;
    case 370: logf("menu", "cheat test: pressed again: weapons %X", w); break;
    }
}

void bindSelfTest() {
    textSelfTest();
    cheatSelfTest();
    static const bool on = envFlag("R2_MENU_BIND_TEST") && getenv("R2_INPUT");
    if (!on) return;
    static int k = 0;
    const auto rows = controlRows();
    auto show = [&](const char* when) {
        logf("menu", "bind test %s: A = %s, STICK UP = %s, STICK DOWN = %s", when, bindingText(rows[0]).c_str(),
             bindingText(rows[12]).c_str(), bindingText(rows[13]).c_str());
    };
    switch (++k) {
    case 30: s_padDevice = false; show("before"); startCapture(0); break;
    case 40: pushKey(SDL_SCANCODE_K); break;
    case 60: show("after A=K"); startCapture(12); break;
    case 70: pushKey(SDL_SCANCODE_I); break;
    case 90: show("after STICK UP=I"); startCapture(1); break;
    case 100: pushKey(SDL_SCANCODE_ESCAPE); break;
    case 120: show("after Esc (B unchanged)"); logf("menu", "bind test: B = %s, menu open %d", bindingText(rows[1]).c_str(), s_open); break;
    case 130:
        aurora::pad::reset_to_defaults(profileTarget());
        aurora::pad::save_profiles();
        show("after reset");
        break;
    default: break;
    }
}

// R2_MENU_PADBIND_TEST=1 (with R2_MENU=1 R2_MENU_SECTION=4 R2_MENU_PAD=1 R2_BG_PADS=1, automated runs): a virtual
// gamepad as port 1's controller; at 2 s the MGS2 layout's Weapon row listens (as after A on it), at
// 2.5 s LB goes down: Weapon takes LB and "Move with the weapon up" loses it; the log says so
void padBindSelfTest() {
    static const bool on = envFlag("R2_MENU_PADBIND_TEST") && automatedRun();
    if (!on) return;
    static SDL_Joystick* joy = nullptr;
    static const u64 t0 = tbNow();
    static int stage = 0;
    if (!joy && stage == 0) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Twin Snakes Decomp bind test pad";
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
        logf("menu", "padbind test: virtual gamepad %s", joy ? "attached" : SDL_GetError());
        stage = joy ? 1 : 9;
        return;
    }
    const double t = double(tbNow() - t0) / double(kTbClock);
    static double stageAt = 0.0;  // (each step a while after the last: the first calls come late, at boot)
    const auto binds = [] {
        std::string s;
        for (int i = 0; i < settings::kPadActionCount; i++)
            s += std::string(settings::kPadActionKeys[i]) + "=" + (settings::get().padBinds[size_t(i)].empty() ? "-" : settings::get().padBinds[size_t(i)]) + " ";
        return s;
    };
    if (stage == 1 && t >= 2.0) {
        s_padPending = settings::PadWeapon;
        logf("menu", "padbind test: Weapon row asked to listen; %s", binds().c_str());
        stage = 2, stageAt = t;
    } else if (stage == 2 && s_padCaptureRow == settings::PadWeapon && t >= stageAt + 0.3) {
        logf("menu", "padbind test: capturing row %d; LB down", s_padCaptureRow);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true);
        stage = 3, stageAt = t;
    } else if (stage == 3 && t >= stageAt + 1.0) {
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false);
        stage = 4, stageAt = t;
    } else if (stage == 4 && t >= stageAt + 0.5) {
        logf("menu", "padbind test: capturing row %d; %s", s_padCaptureRow, binds().c_str());
        // (down to the controller's rows, for a screenshot: R2_MENU_PADBIND_ROW)
        s_rowSel[s_section] = getenv("R2_MENU_PADBIND_ROW") ? atoi(getenv("R2_MENU_PADBIND_ROW")) : 46;
        s_scrollToSel = true;
        stage = 5;
    }
}

// R2_MENU_PAD_TEST=1 (with R2_MENU=1, automated runs): an SDL virtual gamepad - the same path
// as a real controller - switches tabs, moves, changes the volume, toggles, then closes the
// menu with B; the log shows where each step got to.
void padSelfTest() {
    if (!padTest()) return;
    static SDL_Joystick* joy = nullptr;
    static int k = 0;
    if (!joy) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Twin Snakes Decomp test pad";
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
        logf("menu", "pad test: virtual gamepad %u %s", unsigned(id), joy ? "attached" : SDL_GetError());
        if (!joy) return;
    }
    const settings::Settings& s = settings::get();
    auto show = [&](const char* step) {
        logf("menu", "pad test %-22s: open %d tab %s row %d volume %d background %d", step, s_open, kSectionNames[s_section],
             s_rowSel[s_section], s.volume, s.backgroundAudio);
    };
    auto press = [&](int at, SDL_GamepadButton b) {
        if (k == at) SDL_SetJoystickVirtualButton(joy, b, true);
        if (k == at + 4) SDL_SetJoystickVirtualButton(joy, b, false);
    };
    auto stick = [&](int at, SDL_GamepadAxis a, Sint16 v) {
        if (k == at) SDL_SetJoystickVirtualAxis(joy, a, v);
        if (k == at + 4) SDL_SetJoystickVirtualAxis(joy, a, 0);
    };
    k++;
    press(20, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);   // Game -> Gameplay
    press(40, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);   // -> Display
    press(60, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);   // -> Audio
    press(80, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);    // -> Display
    press(100, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);  // -> Audio
    stick(120, SDL_GAMEPAD_AXIS_LEFTY, 32767);      // stick down: row 1
    press(140, SDL_GAMEPAD_BUTTON_DPAD_UP);         // row 0, master volume
    press(160, SDL_GAMEPAD_BUTTON_DPAD_LEFT);       // 95
    stick(180, SDL_GAMEPAD_AXIS_LEFTX, -32768);     // 90
    press(200, SDL_GAMEPAD_BUTTON_DPAD_DOWN);       // row 1
    press(220, SDL_GAMEPAD_BUTTON_SOUTH);           // A: sound in background off
    press(260, SDL_GAMEPAD_BUTTON_EAST);            // B: close (the launcher stays)
    static bool launcherStart = false;               // the launcher (R2_LAUNCHER=1): START starts the game
    if (k == 300 && s_launcher) SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_START, launcherStart = true);
    if (k == 304 && launcherStart) SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_START, false);
    switch (k) {
    case 30: show("start"); break;
    case 55: show("RB"); break;
    case 75: show("RB"); break;
    case 95: show("LB"); break;
    case 115: show("RB"); break;
    case 135: show("stick down"); break;
    case 155: show("d-pad up"); break;
    case 175: show("d-pad left"); break;
    case 195: show("stick left"); break;
    case 215: show("d-pad down"); break;
    case 235: show("A"); break;
    case 275: show("B"); break;
    case 310: if (launcherStart) logf("menu", "pad test START: launcher %s", s_launcher ? "still open" : "closed, game started"); break;
    default: break;
    }
}

void setOpen(bool open) {
    if (!open) cancelCapture();
    if (!open) browseClose();
    if (!open && s_discPage) discPageClose();
    if (open) s_dolphinStale = true;  // Dolphin's files may have changed meanwhile
    s_confirmSave = false;
    s_confirmQuit = false;
    s_confirmReset = false;
    s_confirmLauncher = false;
    s_confirmLogout = false;
    s_confirmImportSaves = false;
    s_textEditing = false;
    if (open) s_raDolphin = -1;  // (Dolphin may have logged in meanwhile)
    if (open) s_padPsPressed = false;  // (the hints name port 1's controller's buttons until a press)
    s_open = open;
    s_focus = open;
    s_navFresh = true;
    s_scrollToSel = open;
}

}  // namespace

// Android: the title screen of a start after the app was left in play: the menu opens on QUICK, its
// first row "Where you left off" (hle_game.cpp)
void offerResume() {
#ifdef __ANDROID__
    if (static bool acted = false; !acted) {  // a home screen shortcut started this run: done at once
        acted = true;
        const std::string a = launchAction();
        if (a == "resume" && state::hasSuspend()) {
            logf("menu", "shortcut: resuming where the player left off");
            state::resumeSuspend();
            return;
        }
        if (a == "state") {
            int newest = 0;
            std::string best;
            for (int slot = 1; slot <= state::kSlots; slot++) {
                const std::string info = state::slotInfo(slot);  // "12-19 14:57": sorts by time within a year
                if (!info.empty() && info > best) best = info, newest = slot;
            }
            if (newest) {
                logf("menu", "shortcut: the newest save state, slot %d (%s)", newest, best.c_str());
                state::request(state::Op::Load, newest);
                return;
            }
        }
    }
    if (s_open || !state::hasSuspend()) return;
    if (getenv("R2_PAD_SCRIPT") || getenv("R2_TOUCH_SCRIPT") || getenv("R2_INPUT") || getenv("R2_KEY_SCRIPT")) {
        logf("menu", "a suspend state to resume (not offered: a scripted run)");
        return;
    }
    logf("menu", "offering to resume where the player left off");
    setOpen(true);
#endif
}

// ---------------------------------------------------------------------------------------
// interface
// ---------------------------------------------------------------------------------------
bool menuOpen() { return s_open; }
void menuTouchScroll(float dy) { s_touchScroll += dy; }
void* menuFontHandle() { return s_font; }
bool launcherShowing() { return s_launcher; }

void launcherOpen() {
    s_launcher = true;
    s_launch = false;
    s_section = Game;
    s_rowSel[Game] = 0;  // Start game: Enter / A right away
    s_usingPad = SDL_HasGamepad();  // (button hints; the first input decides after that)
    s_padDevice = s_usingPad && aurora::pad::port_controller(0) != 0;  // (the Controls page's device)
    setOpen(true);
    if (!discReady() || !discSecondFound()) discPageOpen();  // (a disc missing: that first; Start game on top)
    testPadHints();
    if (const char* sec = getenv("R2_MENU_SECTION")) switchSection(std::clamp(atoi(sec), 0, int(SectionCount) - 1));
    if (const char* row = getenv("R2_MENU_ROW")) s_rowSel[s_section] = std::max(0, atoi(row)), s_castToPlayed = false;
}

void launcherSetDisc(const std::string& path, const std::string& note) { discSet(path, note); }
std::string launcherDisc() { return s_discPath; }

// one frame of the launcher, inside an ImGui frame; true: the player started the game
bool launcherFrame() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx || !ctx->WithinFrameScope) return false;
    modsPoll();
    updatePoll();
    hdrTick();  // (the launcher in HDR too)
    input::menuFrame();
    const float t = float(double(SDL_GetTicks()) / 1000.0);
    drawMenu(settings::get(), t);
    drawToast(ImGui::GetForegroundDrawList(), ImGui::GetIO().DisplaySize);
    if (s_open) bindSelfTest();
    padSelfTest();
    // R2_LAUNCHER_AUTO=<seconds> (tests): start the game that long after the launcher opened
    static const char* autoEnv = getenv("R2_LAUNCHER_AUTO");
    static const u64 openedTb = tbNow();
    // R2_LAUNCHER_DISC=<path>[|<path>] (tests): those paths entered on disc 1's path row 1 s after
    // the launcher opened (R2_LAUNCHER_DISC2: on disc 2's, those first), each a second after the last
    static const char* discEnv[2] = {getenv("R2_LAUNCHER_DISC"), getenv("R2_LAUNCHER_DISC2")};
    static size_t discAt[2] = {0, 0};
    static int discNext = 1;
    if (double(tbNow() - openedTb) / double(kTbClock) >= double(discNext))
        for (int slot = 1; slot >= 0; slot--) {
            const std::string list = discEnv[slot] ? discEnv[slot] : "";
            if (discAt[slot] >= list.size()) continue;
            const size_t end = std::min(list.find('|', discAt[slot]), list.size());
            const std::string one = list.substr(discAt[slot], end - discAt[slot]);
            discAt[slot] = end + 1;
            discNext++;
            if (!discPageShown()) discPageOpen();
            logf("menu", "launcher: R2_LAUNCHER_DISC%s %s: %s", slot ? "2" : "", one.c_str(),
                 discPick(one, slot) ? "taken" : "refused");
            break;
        }
    // R2_LAUNCHER_BROWSE=<folder> (screenshots): the disc browser on that folder
    static const char* browseEnv = getenv("R2_LAUNCHER_BROWSE");
    static bool browseDone = false;
    if (browseEnv && !browseDone) {
        browseDone = true;
        discPageOpen();
        browseBegin(BrowseMode::Disc, Game, browseEnv);
    }
    if (autoEnv && double(tbNow() - openedTb) / double(kTbClock) >= atof(autoEnv)) {
        logf("menu", "launcher: R2_LAUNCHER_AUTO start");
        s_launch = true;
    }
    if (s_launch && !discReady()) {  // (no game without its disc)
        s_launch = false;
        discPageOpen();
    }
    if (!s_launch) return false;
    s_launcher = s_launch = false;
    setOpen(false);
    return true;
}

// HUD anchoring: wanted by the game's state (hle_game.cpp: in play, the setting on), and applied
// while the frames shown draw the 3D scene (hudFrameEnd, from the bridge's end of frame). The
// codec opens in play but is all 2D: its portraits sit at the sides of the 4:3 frame and moved to
// the screen edges while the lines joining them to the frequency panel stayed - it keeps its 4:3
// layout. (The frame after the codec opens or closes follows one frame late.)
static bool s_hudWanted = false, s_frameWorld = false;
void setHudAnchoring(bool on) { s_hudWanted = on; }
bool frameHadWorld() { return s_frameWorld; }
void hudFrameEnd(bool world) {
    s_frameWorld = world;
    static bool last = false;
    const bool on = s_hudWanted && world;
    if (on != last) AuroraSetHudAnchoring(last = on);
    // The item window and the weapon window in play (the game's flags): laid out in the 4:3 frame
    // from its left / right edge - the list there, the description panel, LIFE and EQUIP next to
    // it - so in widescreen the whole window goes to that edge (Aurora's HUD window side), not just
    // the list.
    static int lastSide = 0;
    static bool lastOpening = false;
    bool opening = false;
    const int side = on ? hudWindowSide(&opening) : 0;
    if (side != lastSide) AuroraSetHudWindowSide(lastSide = side);
    if (opening != lastOpening) AuroraSetHudWindowOpening(lastOpening = opening);
    // Aiming in first person (the Stinger's sight): markers that follow a target go where the game
    // put them; not behind the pause screen (its map's rails are slanted lines too)
    static bool lastAim = false;
    const bool aim = on && firstPersonAim() && !gamePaused();
    if (aim != lastAim) AuroraSetHudAimView(lastAim = aim);
    // Letterbox (the setting): the bars of cutscenes and event cameras kept, left out or filled (Aurora)
    static int lastBars = -1;
    const int bars = std::clamp(settings::get().noLetterbox, 0, 2);
    if (bars != lastBars) AuroraSetLetterboxMode(lastBars = bars);
}

// Perspective aspects the game's cameras were widened to (hle_CameraSetup): Aurora shows those
// projections as they are. The latest 8; Aurora hears of each new one once.
void noteWidenedAspect(float aspect) {
    static float list[8] = {};
    static u32 count = 0, next = 0;
    for (u32 i = 0; i < count; i++)
        if (std::abs(list[i] - aspect) < 0.0005f) return;
    list[next] = aspect;
    next = (next + 1) % 8;
    count = std::min<u32>(count + 1, 8);
    AuroraSetWidenedAspects(list, count);
    logf("wide", "widened camera aspect %.4f", aspect);
}

void menuImGuiInit(const void*) {
    ImGuiIO& io = ImGui::GetIO();
    // the menu does its own navigation (above); ImGui's would move a second cursor
    io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard);
    // Windows' Bahnschrift; on Linux one shipped next to the program (the AppImage's
    // share/mgs-snakes/font.ttf, a condensed DejaVu) or the system's DejaVu / Noto
    std::vector<std::string> fonts;
    if (const char* f = getenv("R2_FONT")) fonts.push_back(f);
#if defined(_WIN32)
    fonts.push_back("C:\\Windows\\Fonts\\bahnschrift.ttf");
#elif defined(__ANDROID__)
    for (const char* f : {"/system/fonts/RobotoCondensed-Regular.ttf", "/system/fonts/Roboto-Regular.ttf",
                          "/system/fonts/NotoSans-Regular.ttf", "/system/fonts/DroidSans.ttf"})
        fonts.push_back(f);
#elif defined(__APPLE__)
    // one shipped in the app (Contents/Resources/font.ttf, the base path), else the system's
    if (const char* base = SDL_GetBasePath()) fonts.push_back(std::string(base) + "font.ttf");
    for (const char* f : {"/System/Library/Fonts/Supplemental/Arial Narrow.ttf", "/System/Library/Fonts/SFCompact.ttf",
                          "/System/Library/Fonts/SFNS.ttf"})
        fonts.push_back(f);
#else
    if (const char* base = SDL_GetBasePath()) {
        fonts.push_back(std::string(base) + "../share/mgs-snakes/font.ttf");
        fonts.push_back(std::string(base) + "font.ttf");
    }
    for (const char* f : {"/usr/share/fonts/TTF/DejaVuSansCondensed.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed.ttf",
                          "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                          "/usr/share/fonts/noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"})
        fonts.push_back(f);
#endif
    for (const std::string& path : fonts) {
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) continue;
        fclose(f);
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        s_font = io.Fonts->AddFontFromFileTTF(path.c_str(), kFontPx, &cfg);
        s_fontBig = io.Fonts->AddFontFromFileTTF(path.c_str(), kBigPx, &cfg);
        if (s_font && s_fontBig) break;
    }
    if (!s_font) s_font = s_fontBig = io.Fonts->AddFontDefault();
    applyStyle();
}

void menuEvent(const void* p) {
    const SDL_Event& e = *static_cast<const SDL_Event*>(p);
    if (touchEditing()) return;  // Arrange controls takes the back key (gfx/touch.cpp)
    if (rebindingNow()) return;  // rebinding takes these
    if (s_launcher) {  // no opening or closing: Esc only leaves the folder browser / the disc page
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key == SDLK_ESCAPE && !s_textEditing) menuStepBack();
        return;
    }
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        if (e.key.key == SDLK_F1 || e.key.key == SDLK_AC_BACK) {  // (AC_BACK: Android's back button / gesture)
            logf("menu", "F1: %s", s_open ? "close" : "open");
            s_usingPad = false;
            if (!s_open) s_padDevice = false;  // Controls shows the keyboard's
            setOpen(!s_open);
        } else if (e.key.key == SDLK_ESCAPE && s_open && !s_textEditing) {
            if (!menuStepBack()) {  // (the folder browser / the disc page: back a step)
                logf("menu", "Esc: close");
                setOpen(false);
            }
        }
    } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        // Back toggles the menu when it is let go with nothing else pressed meanwhile: Back + RB
        // and the other hotkeys hold it too
        if (e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK) {
            s_backDown = true;
            s_backChord = false;
        } else if (s_backDown) {
            s_backChord = true;
            // Back + Start: this menu (in the MGS2 button layout a tap of Back is the codec)
            if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START && (!automatedRun() || getenv("R2_HOTKEY_TEST"))) {
                logf("menu", "controller Back + Start: %s", s_open ? "close" : "open");
                s_usingPad = true;
                if (!s_open) s_padDevice = aurora::pad::port_controller(0) != 0;
                setOpen(!s_open);
            }
        }
    } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && s_backDown && e.gaxis.value > 16000 &&
               (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        s_backChord = true;
    } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK) {
        const bool toggle = s_backDown && !s_backChord && (!automatedRun() || getenv("R2_HOTKEY_TEST"));
        s_backDown = false;
        // the MGS2 button layout in play: View is the codec, as in Metal Gear Solid 2 (input.cpp)
        if (toggle && !s_open && !s_launcher && input::padCodecOnView() && gameInPlay()) {
            logf("menu", "controller Back: the codec");
            input::codecPress();
        } else if (toggle && !s_open && !s_launcher && (input::padActionButtons() & (1u << SDL_GAMEPAD_BUTTON_BACK)) &&
                   gameInPlay()) {
            // (View bound to another of the layout's actions: input.cpp plays it; Back + Start opens this menu)
        } else if (toggle) {
            logf("menu", "controller Back: %s", s_open ? "close" : "open");
            s_usingPad = true;
            if (!s_open) s_padDevice = aurora::pad::port_controller(0) != 0;  // Controls shows the controller's
            setOpen(!s_open);
        }
    }
}

void toast(const std::string& text, double seconds) {
    s_toast = text;
    s_toastTb = tbNow();
    s_toastSecs = std::max(seconds, 1.0);
}

// The aspect Aurora renders at: the setting's, or the window's (-1) up to settings::kMaxAspect -
// a wider window gets a fixed 48:9 frame with bars at the sides.
static float s_appliedAspect = 0.f;

static float displayAspect() {
    const float a = settings::aspectValue(settings::get().aspect);
    if (a > 0.f) return std::min(a, settings::kMaxAspect);
    int w = 0, h = 0;
    if (SDL_Window* win = aurora_get_window()) SDL_GetWindowSizeInPixels(win, &w, &h);
    return w > 0 && h > 0 && float(w) / float(h) > settings::kMaxAspect ? settings::kMaxAspect : -1.f;
}

static void applyDisplayAspect() {
    const float a = displayAspect();
    if (a == s_appliedAspect) return;  // (AuroraSetDisplayAspect drains the GX worker)
    s_appliedAspect = a;
    AuroraSetDisplayAspect(a);
}

// Online co-op (coop.cpp): the partner's name over his head, what goes on at the top, and the seconds until one who fell
// gets up again
void coopOverlay(ImDrawList* fg, float ui, ImVec2 size) {
    const coop::Overlay o = coop::overlay();
    auto label = [&](const std::string& text, ImVec2 mid, float px, ImU32 col) {
        const float tw = textWidth(s_font, px, text.c_str(), 2.f * ui);
        const ImVec2 at(mid.x - tw * 0.5f, mid.y - px * 0.5f);
        fg->AddRectFilled(ImVec2(at.x - 8.f * ui, at.y - 4.f * ui), ImVec2(at.x + tw + 8.f * ui, at.y + px + 4.f * ui), IM_COL32(2, 10, 6, 150), 4.f * ui);
        drawText(fg, s_font, px, at, col, text.c_str(), 2.f * ui);
    };
    if (!o.name.empty()) {
        // (the picture: the window, or the part of it that the aspect ratio leaves)
        const float want = displayAspect();
        float w = size.x, h = size.y;
        if (want > 0.f) w = std::min(size.x, size.y * want), h = std::min(size.y, size.x / want);
        const ImVec2 at((size.x - w) * 0.5f + o.x * w, (size.y - h) * 0.5f + o.y * h);
        char text[48];
        snprintf(text, sizeof text, "%s %.0f m", o.name.c_str(), o.distance);
        label(text, at, 20.f * ui, kAmber);
    }
    if (o.down > 0.f) {
        char text[64];
        snprintf(text, sizeof text, "YOU ARE DOWN  %.0f", std::ceil(o.down));
        label(text, ImVec2(size.x * 0.5f, size.y * 0.42f), 34.f * ui, kAlert);
    }
    if (!o.line.empty()) label(o.line, ImVec2(size.x * 0.5f, 24.f * ui), 20.f * ui, kText);
}

// ubershaders (Aurora patch 0021): R2_UBER=0/1/2 (off, hybrid, every draw: testing) overrides
int uberShaderMode() {
    static const char* uberEnv = getenv("R2_UBER");
    return uberEnv ? atoi(uberEnv) : settings::get().ubershaders ? 1 : 0;
}

// Aurora's letterbox fill: an XFB shorter than the frame is shown at the frame's full height.
// Widescreen: always (letterboxed cinematics fill the screen). 4:3: only slightly short ones.
// The Twin Snakes shows 448 of 480 lines, drawn with a 4:3 projection (on a TV they filled the
// visible height); with bars above and below its 4:3 picture was squashed by 448/480 (the dock's
// CALL box 39 px tall in 4:3, 41 in widescreen; the Konami logo 145 against 154). Clearly
// letterboxed frames keep their bars at 4:3.
void applyLetterboxFill() {
    const u32 lines = xfbLines();
    const bool fill = settings::get().aspect != settings::Aspect::R4_3 || (lines != 0 && lines * 100 >= 480 * 85);
    static int last = -1;
    if (int(fill) == last) return;
    last = fill;
    AuroraSetLetterboxFill(fill);
}

// The touch controls' PAUSE holds the whole game (gx_bridge.cpp pauseLoop): the picture dimmed and a card
// in the menus' look. Its first page: RESUME, SAVE STATE, LOAD STATE. SAVE and LOAD open the 8 slots, each
// with the time of its state: saving into an empty slot is one tap, a slot that holds a state asks for a
// second tap (it is replaced); loading lists only the slots that hold one, the newest chosen first.
// Saving keeps the game paused (gx_bridge.cpp pauseAfterSave), back on the first page; loading goes on
// from the state. Touch, mouse, a controller (d-pad or stick, A choose, B back) or the keys (arrows or
// WASD, Enter, Esc).
namespace {
enum PausePage { PageMain, PageSave, PageLoad };
constexpr int kPauseMain = 3, kPauseBack = kPauseMain + state::kSlots, kPauseRects = kPauseBack + 1;
// rects: 0 RESUME, 1 SAVE STATE, 2 LOAD STATE; 3.. slot 1..8; then BACK
struct PauseRect { ImVec2 a, b; };
PauseRect s_pauseRect[kPauseRects];
bool s_pauseDrawn = false;
PausePage s_pausePage = PageMain;
int s_pauseSel = 0;        // the selected item (a rect index)
int s_pauseFinger = -1;    // the item a finger went down on (-1: none)
int s_pauseArmed = -1;     // SAVE: the slot (1..8) a first tap chose, to replace on the second
bool s_pauseKeys = false;  // the last input came from a controller or the keys: show the selection
bool s_pauseAxis[4] = {};  // the left stick past half way: left, right, up, down (one step each)

bool inRect(const PauseRect& r, float x, float y) { return x >= r.a.x && x <= r.b.x && y >= r.a.y && y <= r.b.y; }
bool slotFull(int slot) { return !state::slotInfo(slot).empty(); }

int newestSlot() {
    int best = 0;
    std::filesystem::file_time_type t{};
    for (int i = 1; i <= state::kSlots; ++i) {
        std::error_code ec;
        if (!slotFull(i)) continue;
        const auto m = std::filesystem::last_write_time(state::slotPath(i), ec);
        if (!ec && (!best || m > t)) best = i, t = m;
    }
    return best;
}

bool pauseUsable(int item) {
    if (s_pausePage == PageMain) return item < kPauseMain && (item != 2 || newestSlot());
    if (item == kPauseBack) return true;
    if (item < kPauseMain || item >= kPauseBack) return false;
    return s_pausePage == PageSave || slotFull(item - kPauseMain + 1);
}

void pauseOpenPage(PausePage page) {
    s_pausePage = page;
    s_pauseArmed = -1;
    if (page == PageMain) return;
    const int pick = page == PageLoad ? newestSlot() : std::clamp(settings::get().stateSlot, 1, state::kSlots);
    s_pauseSel = kPauseMain + std::max(pick, 1) - 1;
}

void pauseBack();

void pausePress(int item) {
    if (!pauseUsable(item)) return;
    if (s_pausePage == PageMain) {
        if (item == 0) {
            logf("input", "pause: RESUME");
            pauseResume();
        } else {
            logf("input", "pause: %s", item == 1 ? "SAVE STATE" : "LOAD STATE");
            pauseOpenPage(item == 1 ? PageSave : PageLoad);
        }
        return;
    }
    if (item == kPauseBack) {
        pauseBack();
        return;
    }
    const int slot = item - kPauseMain + 1;
    settings::get().stateSlot = slot;  // (the slot the hotkeys and the touch SAVE/LOAD use from now on)
    settings::save();
    if (s_pausePage == PageSave) {
        if (slotFull(slot) && s_pauseArmed != slot) {
            s_pauseArmed = slot;
            return;
        }
        logf("input", "pause: saved into slot %d", slot);
        pauseOpenPage(PageMain);
        s_pauseSel = 1;
        pauseAfterSave();
        state::request(state::Op::Save, slot);
    } else {
        logf("input", "pause: loading slot %d", slot);
        pauseOpenPage(PageMain);
        s_pauseSel = 0;
        state::request(state::Op::Load, slot);
    }
}

int pauseHit(float x, float y) {
    if (!s_pauseDrawn) return -1;
    const int lo = s_pausePage == PageMain ? 0 : kPauseMain, hi = s_pausePage == PageMain ? kPauseMain : kPauseRects;
    for (int i = lo; i < hi; ++i)
        if (inRect(s_pauseRect[i], x, y)) return i;
    return -1;
}

// slots in 2 rows of 4, BACK below them
void pauseNav(int dx, int dy) {
    s_pauseKeys = true;
    s_pauseArmed = -1;
    if (s_pausePage == PageMain) {
        if (dx) s_pauseSel = std::clamp(s_pauseSel + dx, 0, kPauseMain - 1);
        return;
    }
    if (s_pauseSel == kPauseBack) {
        if (dy < 0) s_pauseSel = kPauseMain + 4;
        return;
    }
    int i = s_pauseSel - kPauseMain;
    const int col = i % 4, row = i / 4;
    if (dx) i = row * 4 + std::clamp(col + dx, 0, 3);
    if (dy < 0 && row == 1) i -= 4;
    if (dy > 0 && row == 0) i += 4;
    else if (dy > 0 && row == 1) {
        s_pauseSel = kPauseBack;
        return;
    }
    s_pauseSel = kPauseMain + i;
}

void pauseBack() {
    if (s_pausePage == PageMain) pausePress(0);
    else {
        const int was = s_pausePage == PageSave ? 1 : 2;
        pauseOpenPage(PageMain);
        s_pauseSel = was;
    }
}
}  // namespace

bool pausedCardEvent(const void* sdlEvent) {
    const SDL_Event& e = *static_cast<const SDL_Event*>(sdlEvent);
    const ImVec2 disp = ImGui::GetCurrentContext() ? ImGui::GetIO().DisplaySize : ImVec2(0, 0);
    auto release = [&](float x, float y) {
        const int was = s_pauseFinger, now = pauseHit(x, y);
        s_pauseFinger = -1;
        if (was < 0 || now != was) return;
        s_pauseKeys = false;
        if (s_pauseSel != now) s_pauseArmed = -1;
        s_pauseSel = now;
        pausePress(now);
    };
    switch (e.type) {
    case SDL_EVENT_FINGER_DOWN: s_pauseFinger = pauseHit(e.tfinger.x * disp.x, e.tfinger.y * disp.y); return true;
    case SDL_EVENT_FINGER_UP: release(e.tfinger.x * disp.x, e.tfinger.y * disp.y); return true;
    case SDL_EVENT_FINGER_MOTION: return true;
    case SDL_EVENT_FINGER_CANCELED: s_pauseFinger = -1; return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e.button.which == SDL_TOUCH_MOUSEID) return true;  // (the same touch, already seen as a finger)
        float sx = 1.f, sy = 1.f;
        int ww = 0, wh = 0;
        if (SDL_Window* w = aurora_get_window(); w && SDL_GetWindowSize(w, &ww, &wh) && ww > 0 && wh > 0)
            sx = disp.x / float(ww), sy = disp.y / float(wh);
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) s_pauseFinger = pauseHit(e.button.x * sx, e.button.y * sy);
        else release(e.button.x * sx, e.button.y * sy);
        return true;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: pauseNav(-1, 0); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: pauseNav(1, 0); break;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: pauseNav(0, -1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: pauseNav(0, 1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: s_pauseKeys = true; pausePress(s_pauseSel); break;
        case SDL_GAMEPAD_BUTTON_EAST: s_pauseKeys = true; pauseBack(); break;
        case SDL_GAMEPAD_BUTTON_START: pauseResume(); break;
        case SDL_GAMEPAD_BUTTON_BACK: return false;  // (the settings menu, as in play)
        default: break;
        }
        return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        if (e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY) return true;
        const bool xAxis = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
        const int v = e.gaxis.value;
        bool& neg = s_pauseAxis[xAxis ? 0 : 2];
        bool& pos = s_pauseAxis[xAxis ? 1 : 3];
        if (v < -16000 && !neg) neg = true, xAxis ? pauseNav(-1, 0) : pauseNav(0, -1);
        if (v > 16000 && !pos) pos = true, xAxis ? pauseNav(1, 0) : pauseNav(0, 1);
        if (v > -8000) neg = false;
        if (v < 8000) pos = false;
        return true;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_UP: return true;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.key == SDLK_F1) return false;  // (the settings menu)
        if (e.key.repeat) return true;
        switch (e.key.key) {
        case SDLK_LEFT: case SDLK_A: pauseNav(-1, 0); break;
        case SDLK_RIGHT: case SDLK_D: pauseNav(1, 0); break;
        case SDLK_UP: case SDLK_W: pauseNav(0, -1); break;
        case SDLK_DOWN: case SDLK_S: pauseNav(0, 1); break;
        case SDLK_RETURN: case SDLK_SPACE: case SDLK_KP_ENTER: s_pauseKeys = true; pausePress(s_pauseSel); break;
        case SDLK_ESCAPE: case SDLK_AC_BACK: case SDLK_BACKSPACE: pauseBack(); break;
        case SDLK_P: pauseResume(); break;
        default: break;
        }
        return true;
    case SDL_EVENT_KEY_UP: return true;
    default: return false;
    }
}

void pausedCardReset() {
    s_pausePage = PageMain;
    s_pauseSel = 0;
    s_pauseFinger = s_pauseArmed = -1;
    s_pauseKeys = false;
    for (bool& a : s_pauseAxis) a = false;
}

void pausedCard() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx || !ctx->WithinFrameScope) return;
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    const float ui = std::clamp(disp.y / 1080.f, 0.6f, 3.f) * touchUiBoost(disp);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), disp, IM_COL32(0, 6, 3, 150));
    const bool main = s_pausePage == PageMain;
    const float w = std::min(disp.x * 0.9f, (main ? 900.f : 1100.f) * ui);
    const float h = std::min(disp.y * 0.92f, (main ? 330.f : 560.f) * ui);
    const ImVec2 a((disp.x - w) * 0.5f, (disp.y - h) * 0.5f), b(a.x + w, a.y + h);
    panel(dl, a, b, 24.f * ui, kPanelTop, kPanelBottom, alpha(kGold, 200), 1.5f * ui);
    brackets(dl, a, b, 30.f * ui, kAmber, 2.f * ui);
    const char* title = main ? "PAUSED" : s_pausePage == PageSave ? "SAVE STATE" : "LOAD STATE";
    const float px = (main ? 52.f : 40.f) * ui, tr = (main ? 12.f : 8.f) * ui;
    drawText(dl, s_fontBig, px, ImVec2(disp.x * 0.5f - textWidth(s_fontBig, px, title, tr) * 0.5f, a.y + 24.f * ui), kGold, title, tr);
    auto button = [&](int item, ImVec2 ba, ImVec2 bb, const char* top, const char* bottom, bool accent) {
        s_pauseRect[item] = {ba, bb};
        const bool usable = pauseUsable(item);
        const bool sel = s_pauseKeys && s_pauseSel == item, down = s_pauseFinger == item, armed = accent;
        dl->AddRectFilled(ba, bb, down ? alpha(kAmber, 90) : armed ? alpha(kAlert, 70) : kFrame, 6.f * ui);
        dl->AddRect(ba, bb, armed ? kAlert : sel || down ? kAmber : alpha(kGold, usable ? 160 : 60), 6.f * ui, 0,
                    (sel || armed ? 3.f : 1.5f) * ui);
        const ImU32 col = !usable ? kDim : sel || down ? kAmber : kText;
        const float tpx = (bottom ? 24.f : 26.f) * ui, ttr = 3.f * ui, cx = (ba.x + bb.x) * 0.5f;
        const float cy = (ba.y + bb.y) * 0.5f - (bottom ? tpx * 1.1f : tpx * 0.6f);
        drawText(dl, s_font, tpx, ImVec2(cx - textWidth(s_font, tpx, top, ttr) * 0.5f, cy), col, top, ttr);
        if (bottom) {
            const float bpx = 20.f * ui, btr = 1.5f * ui;
            drawText(dl, s_font, bpx, ImVec2(cx - textWidth(s_font, bpx, bottom, btr) * 0.5f, cy + tpx * 1.35f),
                     armed ? kAlert : usable ? kHolo : kDim, bottom, btr);
        }
    };
    const float pad = 34.f * ui, gap = 20.f * ui;
    const char* sub;
    if (main) {
        const float bh = 100.f * ui, by = a.y + 110.f * ui, bw = (w - 2.f * pad - 2.f * gap) / 3.f;
        static const char* const kNames[3] = {"RESUME", "SAVE STATE", "LOAD STATE"};
        for (int i = 0; i < 3; ++i) {
            const ImVec2 ba(a.x + pad + float(i) * (bw + gap), by);
            button(i, ba, ImVec2(ba.x + bw, by + bh), kNames[i], nullptr, false);
        }
        sub = s_pauseKeys ? "A: CHOOSE    B: GO ON" : "SAVE UP TO 8 STATES, LOAD ANY OF THEM";
    } else {
        const int newest = newestSlot();
        const float top = a.y + 92.f * ui, backH = 64.f * ui;
        const float bw = (w - 2.f * pad - 3.f * gap) / 4.f, bh = (b.y - top - pad - backH - 2.f * gap - 40.f * ui) / 2.f;
        for (int i = 0; i < state::kSlots; ++i) {
            const int slot = i + 1, col = i % 4, row = i / 4;
            const ImVec2 ba(a.x + pad + float(col) * (bw + gap), top + float(row) * (bh + gap));
            const std::string info = state::slotInfo(slot);
            char name[24], when[48];
            snprintf(name, sizeof name, "SLOT %d", slot);
            if (s_pauseArmed == slot) snprintf(when, sizeof when, "TAP TO REPLACE");
            else if (info.empty()) snprintf(when, sizeof when, "EMPTY");
            else snprintf(when, sizeof when, "%s%s", info.c_str(), slot == newest ? "  NEW" : "");
            button(kPauseMain + i, ba, ImVec2(ba.x + bw, ba.y + bh), name, when, s_pauseArmed == slot);
        }
        const float bkw = std::min(320.f * ui, w * 0.4f), by = top + 2.f * bh + 2.f * gap;
        button(kPauseBack, ImVec2(disp.x * 0.5f - bkw * 0.5f, by), ImVec2(disp.x * 0.5f + bkw * 0.5f, by + backH), "BACK", nullptr, false);
        sub = s_pausePage == PageSave ? (s_pauseArmed > 0 ? "THAT SLOT HOLDS A STATE: CHOOSE IT AGAIN TO REPLACE IT"
                                                          : "CHOOSE A SLOT TO SAVE INTO")
                                      : "CHOOSE A STATE TO LOAD";
    }
    const float spx = 18.f * ui, str = 2.f * ui;
    drawText(dl, s_font, spx, ImVec2(disp.x * 0.5f - textWidth(s_font, spx, sub, str) * 0.5f, b.y - 38.f * ui), kHolo, sub, str);
    s_pauseDrawn = true;
    // (the session log: where its buttons are, as fractions of the screen - for test runs)
    static int loggedPage = -1;
    static ImVec2 loggedSize{};
    if (loggedPage != int(s_pausePage) || loggedSize.x != disp.x || loggedSize.y != disp.y) {
        loggedPage = int(s_pausePage), loggedSize = disp;
        std::string at;
        const int lo = main ? 0 : kPauseMain, hi = main ? kPauseMain : kPauseRects;
        for (int i = lo; i < hi; ++i) {
            char one[40];
            const PauseRect& r = s_pauseRect[i];
            snprintf(one, sizeof one, " %d@%.3f,%.3f", i, (r.a.x + r.b.x) * 0.5f / disp.x, (r.a.y + r.b.y) * 0.5f / disp.y);
            at += one;
        }
        logf("gfx", "pause card: %s,%s", main ? "main" : s_pausePage == PageSave ? "save" : "load", at.c_str());
    }
}

void applyDisplaySettings() {
    const settings::Settings& s = settings::get();
    applyVsync();
    {
        // (Android: Game Mode Battery or a hot phone caps it for now: gx_bridge.cpp powerTick)
        const float scale = settings::resolutionScale(s.resolution), cap = resolutionCapScale();
        VISetFrameBufferScale(cap > 0.f && (scale == 0.f || scale > cap) ? cap : scale);
    }
#ifdef __ANDROID__
    {
        // the game's frame rate told to Android (a 120 Hz screen runs at a rate it divides)
        const int fps = settings::appliedFps(s.fps);
        char rate[16];
        snprintf(rate, sizeof rate, "%.3f", s.matchRefresh ? (fps == 60 ? 60000.0 / 1001.0 : double(fps)) : 0.0);
        android::callVoidWithString("setFrameRate", rate);
    }
#endif
    applyDisplayAspect();
    AuroraSetUberShaders(uberShaderMode());
    AuroraSetForcedAnisotropy(u16(s.anisotropy));  // (Aurora patch 0030)
    AuroraSetColorCorrection(float(s.crtGamma) / 100.f);  // (Aurora patches 0054, 0057)
    modstore::applyLook();  // (a mod's: Aurora patch 0076)
    applyLetterboxFill();
    if (SDL_Window* w = aurora_get_window()) {
        const bool full = (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) != 0;
        if (full != settings::fullscreenNow()) onThreadStack([&] { SDL_SetWindowFullscreen(w, settings::fullscreenNow()); });
    }
    if (!cinematicSkip()) viSetRate(settings::appliedFps(s.fps));  // (a skip sets it back when it ends)
}

// Before the game starts, every pipeline in the cache is built (gx_bridge.cpp precompileShaders);
// frames of its own show how far it got.
void drawShaderProgress(u32 done, u32 total, u64 texDone, u64 texTotal, u64 texBytes) {
    if (!GImGui || !GImGui->WithinFrameScope) return;  // (no UI frame before the first XFB exists)
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    const float ui = std::clamp(disp.y / 1080.f, 0.6f, 3.f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), disp, IM_COL32(0, 0, 0, 255));
    const float cx = disp.x * 0.5f, cy = disp.y * 0.5f;
    const bool textures = texTotal != 0;
    const char* title = textures ? "PREPARING SHADERS AND TEXTURES" : "PREPARING SHADERS";
    const float tpx = 38.f * ui, track = 5.f * ui;
    const float top = textures ? cy - 120.f * ui : cy - 80.f * ui;
    drawText(dl, s_fontBig, tpx, ImVec2(cx - textWidth(s_fontBig, tpx, title, track) * 0.5f, top), kGold, title, track);
    const float w = std::min(disp.x * 0.5f, 720.f * ui), h = 8.f * ui;
    const float px = 22.f * ui;
    // one bar with its caption under it
    const auto bar = [&](float y, float f, const char* caption) {
        const ImVec2 a(cx - w * 0.5f, y - h * 0.5f), b(cx + w * 0.5f, y + h * 0.5f);
        dl->AddRectFilled(a, b, IM_COL32(24, 60, 40, 255), h * 0.5f);
        f = std::clamp(f, 0.f, 1.f);
        if (f > 0.f) dl->AddRectFilled(a, ImVec2(a.x + w * f, b.y), kAmber, h * 0.5f);
        drawText(dl, s_font, px, ImVec2(cx - textWidth(s_font, px, caption) * 0.5f, b.y + 14.f * ui), kText, caption);
        return b.y;
    };
    char line[96];
    snprintf(line, sizeof line, "Shaders  %u / %u", done, total);
    float y = textures ? cy - 40.f * ui : cy;
    float below = bar(y, total ? float(done) / float(total) : 1.f, line);
    if (textures) {
        snprintf(line, sizeof line, "Textures  %llu / %llu  (%.1f GiB)", (unsigned long long)texDone,
                 (unsigned long long)texTotal, double(texBytes) / double(1ull << 30));
        below = bar(cy + 50.f * ui, float(texDone) / float(texTotal), line);
    }
    const char* note = textures ? "Shaders the game has used on this PC compile and the texture pack loads into memory."
                                : "Every shader the game has used on this PC is compiled before it starts.";
    const char* note2 = "Shaders take long only after a graphics driver update.";
    const float npx = 19.f * ui;
    drawText(dl, s_font, npx, ImVec2(cx - textWidth(s_font, npx, note) * 0.5f, below + 66.f * ui), kDim, note);
    drawText(dl, s_font, npx, ImVec2(cx - textWidth(s_font, npx, note2) * 0.5f, below + 92.f * ui), kDim, note2);
}

void menuDraw() {
    // widescreen: the game's cameras take the aspect the frame is rendered at (so they also cull
    // for it); 4:3 restores the original
    applyDisplayAspect();  // match window: a resize may cross the 48:9 limit
    {
        u32 w = 0, h = 0;
        AuroraGetRenderSize(&w, &h);
        if (s_appliedAspect > 0.f) setGameAspect(s_appliedAspect);
        else if (w && h) setGameAspect(std::min(double(w) / double(h), double(settings::kMaxAspect)));
    }
    settings::Settings& s = settings::get();
    modsPoll();
    updatePoll();
    hdrTick();
    if (menuOpen()) input::menuFrame();  // (the Vibration row's short rumble ends; the mouse may leave the window)
    // button prompts follow the bindings (a controller connected, a rebind): checked twice a second
    {
        static u64 lastIconsTb = 0;
        const u64 now = tbNow();
        if (now - lastIconsTb >= kTbClock / 2) {
            // (reads controller names from SDL: not while the input thread updates the controllers)
            if (input::JoystickAccess joy; joy) {
                lastIconsTb = now;
                buttonIconsUpdate();
                promptTextUpdate();  // (the MGS2 layout's "PRESS START BUTTON TO EXIT")
            }
        }
    }
    // volume: (volume / 100)^2 roughly follows loudness; silent in the background if asked
    {
        SDL_Window* win = aurora_get_window();
        const bool focused = !win || (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0;
        const float v = float(std::clamp(s.volume, 0, 100)) / 100.f;
        audio::setGain(!s.backgroundAudio && !focused ? 0.f : v * v);
    }
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx || !ctx->WithinFrameScope) return;
    // (tests) the menu opened: on R2_MENU_SECTION's page and R2_MENU_ROW's row
    const auto openForTest = [] {
        setOpen(true);
        if (const char* sec = getenv("R2_MENU_SECTION")) switchSection(std::clamp(atoi(sec), 0, int(SectionCount) - 1));
        if (const char* row = getenv("R2_MENU_ROW")) s_rowSel[s_section] = std::max(0, atoi(row)), s_castToPlayed = false;
        testPadHints();
    };
    // R2_MENU_AT=<seconds> / R2_MENU_CLOSE_AT=<seconds> (tests): the menu opened, then closed, at those times
    {
        static const double openAt = getenv("R2_MENU_AT") ? atof(getenv("R2_MENU_AT")) : -1.0;
        static const double closeAt = getenv("R2_MENU_CLOSE_AT") ? atof(getenv("R2_MENU_CLOSE_AT")) : -1.0;
        static const u64 t0 = tbNow();
        static bool opened = false, closed = false;
        const double t = double(tbNow() - t0) / double(kTbClock);
        if (openAt >= 0.0 && !opened && t >= openAt) {
            opened = true;
            logf("menu", "test: menu opened");
            openForTest();
        }
        if (closeAt >= 0.0 && opened && !closed && t >= closeAt) {
            closed = true;
            logf("menu", "test: menu closed");
            setOpen(false);
        }
    }
    static bool testOpen = envFlag("R2_MENU");  // screenshots of the menu in automated runs
    if (testOpen) {
        testOpen = false;
        openForTest();
    }

    // presented frames per second (half-second window)
    s_fpsFrames++;
    const u64 now = tbNow();
    if (now - s_fpsTb >= kTbClock / 2) {
        s_fps = s_fpsTb ? float(double(s_fpsFrames) * double(kTbClock) / double(now - s_fpsTb)) : 0.f;
        s_fpsFrames = 0;
        s_fpsTb = now;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float ui = std::clamp(io.DisplaySize.y / 1080.f, 0.6f, 3.f);
    const float t = float(double(SDL_GetTicks()) / 1000.0);
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    if (s.showFps && !s_open) {
        char buf[32];
        snprintf(buf, sizeof buf, "%.0f FPS", s_fps);
        const float px = 20.f * ui;
        const ImVec2 at(14.f * ui, 12.f * ui);
        const float tw = textWidth(s_font, px, buf, 2.f * ui);
        panel(fg, ImVec2(at.x - 8.f * ui, at.y - 5.f * ui), ImVec2(at.x + tw + 10.f * ui, at.y + px + 5.f * ui), 6.f * ui,
              IM_COL32(5, 16, 10, 170), IM_COL32(2, 7, 4, 190), alpha(kGold, 140), 1.f);
        drawText(fg, s_font, px, at, kGold, buf, 2.f * ui);
    }
    const float popupTop = speedrunOverlays(fg, s, ui, io.DisplaySize);
    if (!s_open && !s_launcher) coopOverlay(fg, ui, io.DisplaySize);
    // First-person mode (fps_mode.cpp): a small dot where Snake looks, in the screen's middle
    // ... or aims; not where the game draws a sight of its own (its first-person view, the scopes)
    const bool aimed = fps::aims() || (fps::active() && input::shooterAimHeld());
    if (!s_open && (s.fpsReticle == 0 ? fps::active() || aimed : s.fpsReticle == 1 && aimed)) {
        const ImVec2 c(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
        const float r = std::max(1.5f, 2.5f * ui);
        fg->AddCircleFilled(c, r + std::max(1.f, ui), IM_COL32(0, 0, 0, 140), 12);
        fg->AddCircleFilled(c, r, alpha(kGold, 220), 12);
    }
    drawToast(fg, io.DisplaySize);
    // RetroAchievements pop-ups: top right, stacked, 5 s each (only the first few at a time)
    {
        auto& list = ra::popups();
        const double secs = double(now) / double(kTbClock);
        constexpr double kShow = 5.0;
        float y = 18.f * ui + popupTop;
        int shown = 0;
        for (auto it = list.begin(); it != list.end() && shown < 3; shown++) {
            if (it->shownAt < 0) it->shownAt = secs;
            const double age = secs - it->shownAt;
            if (age > kShow) {
                it = list.erase(it);
                continue;
            }
            const float a = float(std::min({1.0, age / 0.25, (kShow - age) / 0.5}));
            const float px = 19.f * ui, tpx = 16.f * ui, badge = 64.f * ui, padIn = 12.f * ui;
            // the text: a title line, then the text's lines (split at '\n')
            std::vector<std::string> lines;
            for (size_t p0 = 0; p0 <= it->text.size();) {
                const size_t nl = it->text.find('\n', p0);
                lines.push_back(it->text.substr(p0, nl == std::string::npos ? std::string::npos : nl - p0));
                if (nl == std::string::npos) break;
                p0 = nl + 1;
            }
            float tw = textWidth(s_font, tpx, it->title.c_str(), 2.f * ui);
            for (const auto& l : lines) tw = std::max(tw, textWidth(s_font, px, l.c_str(), 0.f));
            void* tex = ra::image(it->badgeUrl);
            const float textX = it->badgeUrl.empty() ? padIn : padIn * 2.f + badge;
            const float w = std::min(textX + tw + padIn * 1.5f, io.DisplaySize.x * 0.6f);
            const float h = std::max(badge, tpx + 6.f * ui + float(lines.size()) * (px + 4.f * ui)) + padIn * 2.f;
            const float slide = (1.f - std::min(1.f, float(age / 0.25))) * 40.f * ui;
            const ImVec2 pa(io.DisplaySize.x - w - 18.f * ui + slide, y), pb(pa.x + w, y + h);
            panel(fg, pa, pb, 10.f * ui, alpha(IM_COL32(6, 20, 12, 255), int(230 * a)), alpha(IM_COL32(2, 7, 4, 255), int(240 * a)),
                  alpha(kGold, int(200 * a)), 1.5f * ui);
            if (tex)
                fg->AddImage(ImTextureID(uintptr_t(tex)), ImVec2(pa.x + padIn, pa.y + padIn),
                             ImVec2(pa.x + padIn + badge, pa.y + padIn + badge), ImVec2(0, 0), ImVec2(1, 1), alpha(IM_COL32_WHITE, int(255 * a)));
            float ty = pa.y + padIn;
            drawText(fg, s_font, tpx, ImVec2(pa.x + textX, ty), alpha(kAmber, int(255 * a)), it->title.c_str(), 2.f * ui);
            ty += tpx + 6.f * ui;
            for (size_t i = 0; i < lines.size(); i++) {
                drawText(fg, s_font, px, ImVec2(pa.x + textX, ty), alpha(i == 0 ? kGold : kText, int(255 * a)), lines[i].c_str(), 0.f);
                ty += px + 4.f * ui;
            }
            y = pb.y + 10.f * ui;
            ++it;
        }
    }
    if (s_open && !drawMenu(s, t)) {
        logf("menu", "controller B: close");
        setOpen(false);
    }
    if (s_open) bindSelfTest();
    padSelfTest();
    padBindSelfTest();
}

}  // namespace rt::gfx
