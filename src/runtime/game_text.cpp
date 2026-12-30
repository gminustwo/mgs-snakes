// The game's English texts name the GameCube's buttons: the item and weapon help ("Ration ... Press A
// Button to use."), and any other text laid out the same way. With another controller, or the
// keyboard and mouse, they now name the player's own button or key (issue #60): "Press X Button to
// use." with the MGS2 layout on an Xbox controller, "Press Square Button" on a PlayStation one, "Press
// Left Click to use." with the Master Collection's layout B - as the game's prompt pictures already do
// (gfx/prompt_text.cpp).
//
// TextLayout (7F0218D4; text object r3, string r4) lays a string out into a text object, byte by
// byte, when it is shown (the item window: each time its selection changes; found with R2_READ_TRAP
// on the help texts' page). The help texts are one loaded resource of zero-terminated strings, packed,
// with "\n" between lines and no index to them, so they cannot grow where they are: a text that names
// a GameCube button is given to TextLayout as a rewritten copy in memory the port keeps for it (16 KB
// below arena high, main.cpp), its lines wrapped again where a name made them longer.
//
// PlayStation buttons are their symbols (cross, circle, square, triangle), so "Press [square] to use."
// is no longer than the original and fits its panel: drawn into the game's own font for the moment
// TextLayout draws such a text, in the bitmap space of { | } ~ [ \ ] ^ _ ` (codes ^ _ ` ~; { | } are the
// game's ruby markup), which is put back as it returns. The font (FontGlyphTable,
// FontBitmaps): one u32 per character from 32 - y offset << 26 | (width - 1) << 20 | bitmap offset -
// and bitmaps of 24 rows x width, 2 bits a pixel, packed (the game's own glyph drawing, 7F020EE0..).
//
// The item window shows a text as a 384x192 I4 picture the game draws from the font. A texture pack
// (Dolphin's GGSEA4) replaces each original text's picture with an HD one; a rewritten text is a new
// picture the pack does not have. With a pack loaded, such a picture gets an HD version made here
// (noteTexture: 4x - Scale2x twice and a soft threshold, not an AI upscale; registered like a pack's).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include <aurora/pad.hpp>
#include <dolphin/gx/GXEnum.h>
#include <dolphin/gx/GXStruct.h>
#include <aurora/texture.hpp>
#include <SDL3/SDL_gamepad.h>
#include <xxhash.h>

#include "ctx.h"
#include "mods.h"
#include "runtime.h"
#include "settings.h"

namespace rt {

u32 g_textScratch = 0;  // main.cpp: the port's text copies (kTextScratchSize bytes at this guest address)

namespace {

struct Name {
    std::string first, second;  // "Square" + "Button", "F" + "Key", "Left" + "Click", "LT" + ""
};

// --- the PlayStation symbols in the game's font -------------------------------------------------
// cross, circle, square, triangle: characters no English text uses ({ | } are the game's ruby markup -
// "{text|reading}" - and take what stands between them away)
constexpr char kSymbolCode[4] = {'^', '_', '`', '~'};
constexpr int kSymbolW = 20;  // columns (the advance too): 120 bytes each
constexpr u32 kSymbolBytes = 24 * kSymbolW / 4;

// A symbol as a glyph bitmap: an outline 2 pixels thick in a 15x15 box at columns 3-17, rows 5-19
// (the capitals' height: rows 3-20), 4x4 samples a pixel.
std::vector<u8> symbolBitmap(int which) {
    const auto segDist = [](float px, float py, float ax, float ay, float bx, float by) {
        const float dx = bx - ax, dy = by - ay;
        const float t = std::clamp(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
        const float qx = ax + t * dx - px, qy = ay + t * dy - py;
        return std::sqrt(qx * qx + qy * qy);
    };
    const auto inside = [&](float x, float y) {
        switch (which) {
        case 0:  // cross
            return segDist(x, y, 3.2f, 4.6f, 17.3f, 19.6f) <= 1.2f || segDist(x, y, 17.3f, 4.6f, 3.2f, 19.6f) <= 1.2f;
        case 1: {  // circle
            const float d = std::sqrt((x - 10.25f) * (x - 10.25f) + (y - 12.1f) * (y - 12.1f));
            return std::fabs(d - 7.5f) <= 1.15f;
        }
        case 2:  // square
            return x >= 2.8f && x <= 17.7f && y >= 4.6f && y <= 19.6f && !(x > 5.1f && x < 15.4f && y > 6.9f && y < 17.3f);
        default:  // triangle, its point up
            return segDist(x, y, 10.25f, 4.2f, 2.6f, 19.2f) <= 1.15f || segDist(x, y, 10.25f, 4.2f, 17.9f, 19.2f) <= 1.15f ||
                   segDist(x, y, 2.6f, 19.2f, 17.9f, 19.2f) <= 1.15f;
        }
    };
    std::vector<u8> out(kSymbolBytes, 0);
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < kSymbolW; x++) {
            int n = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) n += inside(float(x) + (float(sx) + 0.5f) / 4.f, float(y) + (float(sy) + 0.5f) / 4.f);
            const u32 v = u32(std::lround(float(n) / 16.f * 3.f));
            const u32 i = u32(y * kSymbolW + x);  // (the pixel stream: 4 a byte, the first in the top bits)
            out[i / 4] |= u8(v << (6 - 2 * (i % 4)));
        }
    return out;
}

struct Font {
    u32 table = 0, base = 0;
    u32 entry(int code) const { return rd32(table + 4 * u32(code - 32)); }
};

Font font() {
    static const u32 tableSym = gameSym("FontGlyphTable"), baseSym = gameSym("FontBitmaps");
    Font f;
    if (!tableSym || !baseSym) return f;
    const u32 t = rd32(tableSym), b = rd32(baseSym);
    if (t >= 0x80000000u && t < 0x81800000u && b >= 0x80000000u && b < 0x81800000u) f = {t, b};
    return f;
}

// A run of glyphs whose bitmaps follow each other: its first offset and size (0: not one run)
u32 runBytes(const Font& f, const char* codes, u32& start) {
    u32 at = 0, total = 0;
    for (const char* c = codes; *c; c++) {
        const u32 e = f.entry(*c), off = e & 0xFFFFF, bytes = 6 * (((e >> 20) & 63) + 1);
        if (c == codes) start = at = off;
        if (off != at) return 0;
        at += bytes;
        total += bytes;
    }
    return total;
}

// Where the symbols go: the bitmap space of { | } ~ and of [ \ ] ^ _ ` (two symbols each). False: the
// font is not as expected (names in words).
struct SymbolPlace {
    Font f;
    u32 offs[4] = {};
};
bool symbolPlace(SymbolPlace& sp) {
    static int failed = 0;
    sp.f = font();
    if (!sp.f.table) return false;
    u32 run1 = 0, run2 = 0;
    const u32 bytes1 = runBytes(sp.f, "{|}~", run1), bytes2 = runBytes(sp.f, "[\\]^_`", run2);
    if (bytes1 < 2 * kSymbolBytes || bytes2 < 2 * kSymbolBytes) {
        if (failed++ == 0) logf("text", "the font's { | } ~ [ \\ ] ^ _ ` are not where expected: PlayStation buttons named in words");
        return false;
    }
    sp.offs[0] = run1, sp.offs[1] = run1 + kSymbolBytes, sp.offs[2] = run2, sp.offs[3] = run2 + kSymbolBytes;
    return true;
}
bool symbolsAvailable() {
    SymbolPlace sp;
    return symbolPlace(sp);
}

// The symbols in the font while the game draws one text (TextLayout draws its glyphs before it
// returns: R2_LOGFN of the glyph drawing, 7F020EBC, showed every call inside it); the characters whose
// space they take are put back after, so every other text sees the font unchanged.
class SymbolsInFont {
public:
    SymbolsInFont() {
        if (!symbolPlace(sp_)) return;
        for (int i = 0; i < 4; i++) {
            bmp_[i] = physPtr((sp_.f.base + sp_.offs[i]) & 0x1FFFFFFF, kSymbolBytes);
            if (!bmp_[i] || !physPtr((sp_.f.table + 4 * u32(kSymbolCode[i] - 32)) & 0x1FFFFFFF, 4)) return;
        }
        for (int i = 0; i < 4; i++) {
            saved_[i].assign(bmp_[i], bmp_[i] + kSymbolBytes);
            entry_[i] = sp_.f.entry(kSymbolCode[i]);
            const std::vector<u8> bmp = symbolBitmap(i);
            memcpy(bmp_[i], bmp.data(), kSymbolBytes);
            wr32(sp_.f.table + 4 * u32(kSymbolCode[i] - 32), u32(kSymbolW - 1) << 20 | sp_.offs[i]);
        }
        on_ = true;
        static int lines = 0;
        if (lines++ < 3) logf("text", "PlayStation button symbols drawn into the game's font for this text (codes ^ _ ` ~)");
    }
    ~SymbolsInFont() {
        if (!on_) return;
        for (int i = 3; i >= 0; i--) {  // (reverse: the runs' saved bytes overlap nothing, but entries last)
            memcpy(bmp_[i], saved_[i].data(), kSymbolBytes);
            wr32(sp_.f.table + 4 * u32(kSymbolCode[i] - 32), entry_[i]);
        }
    }
    SymbolsInFont(const SymbolsInFont&) = delete;
    SymbolsInFont& operator=(const SymbolsInFont&) = delete;

private:
    SymbolPlace sp_;
    u8* bmp_[4] = {};
    std::vector<u8> saved_[4];
    u32 entry_[4] = {};
    bool on_ = false;
};

bool hasSymbol(const std::string& s) {
    return std::any_of(s.begin(), s.end(), [](char ch) { return std::find(std::begin(kSymbolCode), std::end(kSymbolCode), ch) != std::end(kSymbolCode); });
}

// A line's width in the game's font (pixels; 0 without the font)
u32 lineWidth(const Font& f, const std::string& line) {
    if (!f.table) return 0;
    u32 w = 0;
    for (unsigned char ch : line)
        if (std::find(std::begin(kSymbolCode), std::end(kSymbolCode), char(ch)) != std::end(kSymbolCode))
            w += kSymbolW;  // (the font holds the symbols only while the text is drawn)
        else if (ch >= 32 && ch < 127)
            w += ((f.entry(ch) >> 20) & 63) + 1;
    return w;
}

// a controller button by its SDL number, in the controller's own words
Name padName(int b, bool ps) {
    static const char* const kXbox[] = {"A", "B", "X", "Y", "View", "Guide", "Menu", "L3", "R3", "LB", "RB",
                                        "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right"};
    static const char* const kPs[] = {"Cross", "Circle", "Square", "Triangle", "Create", "PS", "Options", "L3", "R3", "L1", "R1",
                                      "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right"};
    if (b < 0 || b >= int(std::size(kXbox))) return {};
    if (ps && b <= 3 && symbolsAvailable()) return {std::string(1, kSymbolCode[b]), ""};  // (the symbol alone)
    const char* n = ps ? kPs[b] : kXbox[b];
    // face buttons and the two in the middle are "... Button", the rest go by their names alone
    return {n, b <= 6 ? "Button" : ""};
}

// a keyboard key or mouse button (input.cpp codes: scancodes > 0, mouse buttons < 0)
Name keyName(int code) {
    switch (code) {
    case 0: return {};
    case -1: return {"Left", "Click"};
    case -2: return {"Right", "Click"};
    case -3: return {"Wheel", "Click"};
    case -6: return {"Mouse 4", ""};
    case -7: return {"Mouse 5", ""};
    }
    return {input::kbmInputName(code), "Key"};
}

int firstKey(int action) {
    const auto v = input::kbmInputs(action);
    return v.empty() ? 0 : v[0];
}

// four keys as one word when each is one letter ("WASD"), else the first's name
Name keysName(int up, int left, int down, int right) {
    std::string w;
    for (int a : {up, left, down, right}) {
        const std::string n = input::kbmInputName(firstKey(a));
        if (n.size() != 1) return {"Movement", "Keys"};
        w += n;
    }
    return {w, "Keys"};
}

// The name the text should use for a GameCube control: 'A' 'B' 'X' 'Y' 'Z' 'L' 'R' 'S' (START),
// 'c' (Control Stick), 'C' (C Stick). menu: a menu's legend ("A Button =OK"), where the MGS2 layout
// confirms with the bottom face button and the keyboard with Enter (input.cpp: outside play) - help
// and codec texts are about play. Empty: the GameCube's own name stays.
Name controlName(char gc, bool menu) {
    using namespace settings;
    if (input::kbmPromptsInUse()) {
        if (menu) {
            switch (gc) {
            case 'A': return {"Enter", "Key"};
            case 'B': return {"Backspace", "Key"};
            case 'S': return keyName(firstKey(KbmPause));
            }
            return {};
        }
        switch (gc) {
        case 'A': return keyName(get().aimMouse ? -2 : firstKey(KbmWeapon));
        case 'B': return keyName(firstKey(KbmPunch));
        case 'X': return keyName(firstKey(KbmCrawl));
        case 'Y': return keyName(firstKey(KbmUse));
        case 'Z': return keyName(firstKey(KbmFirst));
        case 'L': return keyName(firstKey(KbmItems));
        case 'R': return keyName(firstKey(KbmWeapons));
        case 'S': return keyName(firstKey(KbmPause));
        case 'c': return keysName(KbmUp, KbmLeft, KbmDown, KbmRight);
        case 'C': return keysName(KbmCamUp, KbmCamLeft, KbmCamDown, KbmCamRight);
        }
        return {};
    }
    // a controller: the MGS2 layout's (it reads port 1's buttons itself) or, in the GameCube layout, Aurora's
    // port 1 - not with the GameCube's own prompts (the setting, or a GameCube controller)
    if ((!input::mgs2LayoutInUse() && !aurora::pad::port_controller(0)) || gfx::buttonPromptStyle() < 0) return {};
    const bool ps = gfx::buttonPromptStyle() == 1;
    switch (gc) {
    case 'L': return {ps ? "L2" : "LT", ""};
    case 'R': return {ps ? "R2" : "RT", ""};
    case 'c': return {"Left", "Stick"};
    case 'C': return {"Right", "Stick"};
    }
    if (input::mgs2LayoutInUse()) {
        if (menu && strchr("ABXY", gc))  // (by position: A the bottom face button, B the right one, ...)
            return padName(gc == 'A' ? SDL_GAMEPAD_BUTTON_SOUTH : gc == 'B' ? SDL_GAMEPAD_BUTTON_EAST
                           : gc == 'X' ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_NORTH, ps);
        const int action = gc == 'A' ? PadWeapon : gc == 'B' ? PadPunch : gc == 'X' ? PadCrawl : gc == 'Y' ? PadAction
                         : gc == 'Z' ? PadFirst : gc == 'S' ? PadPause : -1;
        if (action < 0) return {};
        const auto v = input::padButtons(action);
        return v.empty() ? Name{} : padName(v[0], ps);
    }
    // the GameCube layout: the buttons as bound (A, B, X, Y), Z on RB and START on Menu as Aurora sets them
    if (gc == 'Z') return {ps ? "R1" : "RB", ""};
    if (gc == 'S') return padName(SDL_GAMEPAD_BUTTON_START, ps);
    const int which = gc == 'A' ? 0 : gc == 'B' ? 1 : gc == 'X' ? 2 : gc == 'Y' ? 3 : -1;
    return which < 0 ? Name{} : padName(gfx::gameButtonFace(which), ps);
}

bool isWordChar(char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'); }

// The text with its GameCube control names replaced; false when it names none (or none changes).
bool rewrite(const std::string& in, std::string& out) {
    for (unsigned char ch : in)
        if (ch < 0x20 && ch != '\n') return false;  // (another language's escapes, colors: left alone)
    out.clear();
    bool changed = false;
    size_t longest = 0;
    for (size_t at = 0, line = 0; at <= in.size(); at++)
        if (at == in.size() || in[at] == '\n') {
            longest = std::max(longest, at - line);
            line = at + 1;
        }
    for (size_t i = 0; i < in.size();) {
        // "<A|B|X|Y|Z|L|R|START> Button", "Control Stick", "C Stick" (a line break may stand for the space)
        char gc = 0;
        size_t len = 0, ws = 0;
        const bool start = i == 0 || !isWordChar(in[i - 1]);
        const auto followed = [&](size_t at, const char* word) {
            const size_t n = strlen(word);
            return at + 1 + n <= in.size() && (in[at] == ' ' || in[at] == '\n') && in.compare(at + 1, n, word) == 0 &&
                   (at + 1 + n == in.size() || !isWordChar(in[at + 1 + n]));
        };
        if (start && strchr("ABXYZLR", in[i]) && i + 1 < in.size() && followed(i + 1, "Button")) {
            gc = in[i], ws = i + 1, len = 1 + 1 + 6;
        } else if (start && in.compare(i, 5, "START") == 0 && followed(i + 5, "Button")) {
            gc = 'S', ws = i + 5, len = 5 + 1 + 6;
        } else if (start && in.compare(i, 7, "Control") == 0 && followed(i + 7, "Stick")) {
            gc = 'c', ws = i + 7, len = 7 + 1 + 5;
        } else if (start && in[i] == 'C' && followed(i + 1, "Stick")) {
            gc = 'C', ws = i + 1, len = 1 + 1 + 5;
        }
        if (gc) {
            size_t after = i + len;  // (a menu's legend: "A Button =OK")
            while (after < in.size() && in[after] == ' ') after++;
            const Name n = controlName(gc, after < in.size() && in[after] == '=');
            if (!n.first.empty()) {
                out += n.first;
                if (!n.second.empty()) out += in[ws] + n.second;
                else if (in[ws] == '\n') out += '\n';
                changed = true;
                i += len;
                continue;
            }
        }
        out += in[i++];
    }
    if (!changed || out == in) return false;
    // lines made wider than the picture's 384 pixels (measured in the game's font; without it, longer
    // than the text's longest line) push their last words onto the next line
    const Font f = font();
    const auto tooLong = [&](const std::string& line) {
        return f.table ? lineWidth(f, line) > 376 : line.size() > std::max<size_t>(longest, 30);
    };
    std::vector<std::string> lines;
    for (size_t at = 0, from = 0; at <= out.size(); at++)
        if (at == out.size() || out[at] == '\n') {
            lines.push_back(out.substr(from, at - from));
            from = at + 1;
        }
    for (size_t l = 0; l < lines.size(); l++) {
        if (!tooLong(lines[l])) continue;
        size_t cut = lines[l].size();
        while (cut != std::string::npos && cut > 0) {  // (the last space that leaves a line short enough)
            cut = lines[l].rfind(' ', cut - 1);
            if (cut != std::string::npos && !tooLong(lines[l].substr(0, cut))) break;
        }
        if (cut == std::string::npos || cut == 0) continue;  // (one long word: left as it is)
        const std::string rest = lines[l].substr(cut + 1);
        lines[l].resize(cut);
        if (l + 1 < lines.size()) lines[l + 1] = rest + " " + lines[l + 1];
        else lines.push_back(rest);
    }
    out.clear();
    for (size_t l = 0; l < lines.size(); l++) out += (l ? "\n" : "") + lines[l];
    return true;
}

// The rewritten copies in guest memory: slots of 512 bytes, one per text (a text shown again with the
// same names gets the same copy back: a typed-out codec line may read it again later)
constexpr u32 kSlot = 512;
struct Slot {
    u32 from = 0;  // the game's string
    std::string original, rewritten;
};
std::array<Slot, kTextScratchSize / kSlot> s_slots;
size_t s_next = 0;

u32 copyFor(u32 from, const std::string& original, const std::string& rewritten) {
    for (size_t i = 0; i < s_slots.size(); i++)
        if (s_slots[i].from == from && s_slots[i].original == original && s_slots[i].rewritten == rewritten)
            return g_textScratch + u32(i) * kSlot;
    if (rewritten.size() + 1 > kSlot) return 0;
    const size_t i = s_next++ % s_slots.size();
    s_slots[i] = {from, original, rewritten};
    const u32 at = g_textScratch + u32(i) * kSlot;
    u8* p = physPtr(at & 0x1FFFFFFF, kSlot);
    if (!p) return 0;
    memcpy(p, rewritten.c_str(), rewritten.size() + 1);
    return at;
}

// --- HD versions of the help pictures the pack does not have ------------------------------------
struct HdText {
    u64 hash = 0;
    std::vector<u8> rgba;  // (kept while registered)
    aurora::texture::ReplacementRegistration reg;
};
std::vector<HdText> s_hd;    // newest last, at most kHdKept
std::vector<u64> s_packHas;  // pictures the pack answers (not looked up again)
constexpr size_t kHdKept = 24;
constexpr u32 kHdScale = 4;  // (the pack's: 1536x768)

// I4 (8x8 tiles of 32 bytes, two pixels a byte, the left one in the top bits) to 0..1
std::vector<float> decodeI4(const u8* src, u32 w, u32 h) {
    std::vector<float> out(size_t(w) * h);
    const u32 tilesX = w / 8;
    for (u32 y = 0; y < h; y++)
        for (u32 x = 0; x < w; x++) {
            const u8 b = src[(size_t(y / 8) * tilesX + x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2];
            out[size_t(y) * w + x] = float(x % 2 ? b & 15 : b >> 4) / 15.f;
        }
    return out;
}

// Scale2x (EPX): a two-level picture twice as large, its 45-degree steps made straight lines
std::vector<u8> scale2x(const std::vector<u8>& b, u32 w, u32 h) {
    std::vector<u8> out(size_t(w) * h * 4);
    const auto at = [&](int x, int y) { return b[size_t(std::clamp(y, 0, int(h) - 1)) * w + u32(std::clamp(x, 0, int(w) - 1))]; };
    for (int y = 0; y < int(h); y++)
        for (int x = 0; x < int(w); x++) {
            const u8 e = at(x, y), up = at(x, y - 1), l = at(x - 1, y), r = at(x + 1, y), dn = at(x, y + 1);
            u8* o = &out[size_t(y) * 2 * w * 2 + size_t(x) * 2];
            o[0] = l == up && up != r && l != dn ? l : e;
            o[1] = up == r && up != l && r != dn ? r : e;
            o[w * 2] = l == dn && l != up && dn != r ? l : e;
            o[w * 2 + 1] = dn == r && l != dn && up != r ? r : e;
        }
    return out;
}

// kHdScale (4) times larger, smooth like a vector font: the font is two-level, so its pixels are taken
// on / off, Scale2x twice straightens its diagonals, and a little blur with a soft threshold gives
// anti-aliased edges (tried against bicubic with a threshold, which kept the staircases). The picture is
// I4: each pixel's intensity in all four channels, as the game uses it.
std::vector<u8> upscale(const std::vector<float>& src, u32 w, u32 h) {
    std::vector<u8> bin(size_t(w) * h);
    for (size_t i = 0; i < bin.size(); i++) bin[i] = src[i] > 0.5f;
    const std::vector<u8> x4 = scale2x(scale2x(bin, w, h), w * 2, h * 2);
    const u32 W = w * kHdScale, H = h * kHdScale;
    constexpr int kR = 4;  // a Gaussian of sigma 1.1 (4x pixels)
    float k[2 * kR + 1], sum = 0.f;
    for (int i = -kR; i <= kR; i++) sum += k[i + kR] = std::exp(-float(i * i) / (2.f * 1.1f * 1.1f));
    for (float& v : k) v /= sum;
    std::vector<float> tmp(size_t(W) * H);
    for (u32 y = 0; y < H; y++)
        for (u32 x = 0; x < W; x++) {
            float v = 0.f;
            for (int i = -kR; i <= kR; i++) v += k[i + kR] * float(x4[size_t(y) * W + u32(std::clamp(int(x) + i, 0, int(W) - 1))]);
            tmp[size_t(y) * W + x] = v;
        }
    std::vector<u8> out(size_t(W) * H * 4);
    for (u32 y = 0; y < H; y++)
        for (u32 x = 0; x < W; x++) {
            float v = 0.f;
            for (int i = -kR; i <= kR; i++) v += k[i + kR] * tmp[size_t(std::clamp(int(y) + i, 0, int(H) - 1)) * W + x];
            const float e = std::clamp((v - 0.35f) / 0.3f, 0.f, 1.f);
            const u8 q = u8(std::lround(e * e * (3.f - 2.f * e) * 255.f));
            u8* o = &out[(size_t(y) * W + x) * 4];
            o[0] = o[1] = o[2] = o[3] = q;
        }
    return out;
}

}  // namespace

// gfx/gx_bridge.cpp, for each texture bound: a help picture (384x192 I4) the loaded pack has no HD
// version of - a text rewritten here, or one the pack misses - gets one
void gameTextNoteTexture(u32 fmt, u32 w, u32 h, const u8* data, u32 bytes) {
    if (fmt != 0 || w != 384 || h != 192 || !data || bytes < w * h / 2) return;
    if (!mods::loadedTextureCount() || mods::texturesHidden()) return;  // (only beside a pack's HD texts)
    const u64 hash = XXH64(data, bytes, 0);
    for (const HdText& e : s_hd)
        if (e.hash == hash) return;
    if (std::find(s_packHas.begin(), s_packHas.end(), hash) != s_packHas.end()) return;
    const aurora::texture::TextureSourceKey key{.textureHash = hash, .width = w, .height = h, .format = 0};
    if (aurora::texture::has_replacement(key)) {
        if (s_packHas.size() >= 256) s_packHas.erase(s_packHas.begin());
        s_packHas.push_back(hash);
        return;
    }
    if (std::all_of(data, data + bytes, [](u8 b) { return b == 0; })) return;  // (an empty picture)
    const u64 t0 = tbNow();
    HdText t;
    t.hash = hash;
    t.rgba = upscale(decodeI4(data, w, h), w, h);
    t.reg = aurora::texture::register_replacement(key,
                                                  aurora::texture::RawTextureReplacement{.bytes = {t.rgba.data(), t.rgba.size()},
                                                                                         .width = w * kHdScale,
                                                                                         .height = h * kHdScale,
                                                                                         .mipCount = 1,
                                                                                         .gxFormat = GX_TF_RGBA8_PC,
                                                                                         .label = "HD help text"},
                                                  {.priority = 1000});
    static int lines = 0;
    if (lines++ < 10)
        logf("text", "help picture %016llx: no HD version in the pack, made one (%ux%u, %.1f ms)", (unsigned long long)hash,
             w * kHdScale, h * kHdScale, double(tbNow() - t0) * 1000.0 / double(kTbClock));
    s_hd.push_back(std::move(t));
    if (s_hd.size() > kHdKept) {
        if (s_hd.front().reg.id) aurora::texture::unregister_replacement(s_hd.front().reg);
        s_hd.erase(s_hd.begin());
    }
}

void hle_TextLayout(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("TextLayout"));
    if (!orig) fatal("hle_TextLayout: TextLayout is not hooked at its symbols.txt address");
    static const u32 language = gameSym("GameLanguage");
    const u32 str = c.r[4];
    // English only (the language byte: 1); the string in main memory
    if (g_textScratch && language && rd8(language) == 1 && str >= 0x80000000u && str < 0x817FFE00u) {
        const u8* p = physPtr(str & 0x1FFFFFFF, kSlot);
        std::string in;
        for (u32 i = 0; p && i < kSlot && p[i]; i++) in += char(p[i]);
        std::string out;
        bool symbols = false;
        if (static const bool textLog = envFlag("R2_TEXT_LOG"); textLog) {  // (tests: every string laid out)
            std::string shown = in.substr(0, 80);
            std::replace(shown.begin(), shown.end(), '\n', '/');
            logf("text", "layout %08X from lr %08X: \"%s\"", str, c.lr, shown.c_str());
        }
        if (in.find("Button") != std::string::npos || in.find("Stick") != std::string::npos) {
            if (rewrite(in, out)) {
                if (const u32 copy = copyFor(str, in, out)) {
                    static int lines = 0;
                    if (lines++ < 10) {
                        std::string shown = out;
                        std::replace(shown.begin(), shown.end(), '\n', '/');
                        logf("text", "the game's button names for the player's controls: \"%s\"", shown.c_str());
                    }
                    c.r[4] = copy;
                    symbols = hasSymbol(out);
                }
            }
        }
        if (symbols) {
            const SymbolsInFont scoped;
            orig(c);
            return;
        }
    }
    orig(c);
}

// Japanese text: characters of 24 x 24 pixels (kanji, kana), drawn into a picture that keeps the left one of two pixels in
// the byte's low half (the PlayStation 2's order; TextPictureTile turns them over at the end, for the GameCube). The game
// draws a character at an odd column pixel by pixel, and right; at an even column it writes whole bytes, with the left
// pixel in the high half: each pair comes out the wrong way round, and the character looks combed. Subtitles are centered,
// so that was half of their lines, and all of the codec's text (discussion 84; it is the game's own code that does it).
// Here the game draws each such character into a picture of its own on the stack, and its pixels go from there where they
// belong.
void hle_TextDrawWide(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("TextDrawWide"));
    if (!orig) fatal("hle_TextDrawWide: TextDrawWide is not hooked at its symbols.txt address");
    constexpr u32 kSize = 24, kPitch = kSize / 2, kPictureSize = 0x44;
    constexpr u32 kSpaceY = 0x03, kPitchAt = 0x08, kPixels = 0x10;
    const u32 picture = c.r[3], sp = c.r[1];
    const s32 x = s32(c.r[4]), y = s32(c.r[5]);
    if (x < 0) {
        orig(c);
        return;
    }
    const u32 cell = (sp - 0x100 - kSize * kPitch) & ~31u, own = (cell - kPictureSize) & ~31u;
    const u32 pixels = rd32(picture + kPixels), underlined = c.r[7];
    const s32 pitch = s16(rd16(picture + kPitchAt));
    for (u32 i = 0; i < kPictureSize; i += 4) wr32(own + i, rd32(picture + i));
    for (u32 i = 0; i < kSize * kPitch; i += 4) wr32(cell + i, 0);
    wr32(own + kPixels, cell);
    wr16(own + kPitchAt, u16(kPitch));
    c.r[1] = (own - 0x40) & ~31u;
    c.r[3] = own, c.r[4] = 0, c.r[5] = 0, c.r[7] = 0;
    orig(c);
    c.r[1] = sp;
    const auto put = [&](s32 px, s32 py, u8 v) {  // (px: the column; its half of the byte)
        const u32 at = pixels + u32(py * pitch + px / 2);
        const u8 old = rd8(at);
        wr8(at, px & 1 ? u8((old & 0x0F) | v << 4) : u8((old & 0xF0) | v));
    };
    for (u32 row = 0; row < kSize; row++)
        for (u32 i = 0; i < kPitch; i++) {
            const u8 two = rd8(cell + row * kPitch + i);
            put(x + s32(i * 2), y + s32(row), two >> 4);
            put(x + s32(i * 2) + 1, y + s32(row), two & 15);
        }
    // (the dot over an emphasized character, 4 x 4, as the game draws it)
    if (const s32 up = rd8(picture + kSpaceY) / 2 + 2; underlined && up > 4)
        for (s32 i = 0; i < 4; i++)
            for (s32 k = 0; k < 4; k++) put(x + 10 + k, y - up + i, 15);
    c.r[3] = kSize;
}

}  // namespace rt
