// Characters of Metal Gear Solid 2 and 3, and the menu's pictures of every character (characters.h).
//
// The three games are of one family: their bodies have the same 21 bones in the same order, stand the same way and are
// measured in millimeters, so a body of the others moves with Snake's own moves once it is written as this game's kind of
// file (src/common/cast_*). Nothing of those games is in the port: they are read from the player's own copy, a disc image
// of the PlayStation 2 game or the Master Collection's folder, each time (some hundredths of a second a character).
#include "characters.h"

#include "../common/cast_mgs3.h"

#include <aurora/imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include "mods.h"
#include "runtime.h"
#include "settings.h"

namespace fs = std::filesystem;

namespace rt::chars {

namespace {
fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

// ---- the other games ----
struct Source {
    std::shared_ptr<cast::Files> files;
    GameState state;
};
std::mutex s_mutex;  // the two sources
std::condition_variable s_looked;
Source s_games[2];  // Metal Gear Solid 2, 3
bool s_started = false;
std::atomic<uint32_t> s_generation{1};
std::mutex s_reading;  // one reader of a game's files at a time

int slot(cast::Game g) { return g == cast::Game::kMgs3 ? 1 : 0; }
cast::Game gameOf(int i) { return i ? cast::Game::kMgs3 : cast::Game::kMgs2; }
const char* title(int i) { return i ? "Metal Gear Solid 3" : "Metal Gear Solid 2"; }
std::string& setting(int i) { return i ? settings::get().mgs3Path : settings::get().mgs2Path; }

// The folder of the Master Collection that this file or folder is in, "" if in none
std::string collectionOf(const std::string& path) {
    std::error_code ec;
    fs::path p = u8(path);
    for (int up = 0; up < 6 && !p.empty(); up++) {
        if (fs::is_directory(p / "assets" / "kms", ec)) return str(p);
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return fs::is_directory(u8(path) / "MGS2" / "assets" / "kms", ec) ? str(u8(path) / "MGS2") : std::string();
}

std::shared_ptr<cast::Files> openGame(int want, const std::string& path, std::string& err) {
    if (const std::string folder = collectionOf(path); !folder.empty()) {
        if (want) return (err = "That is Metal Gear Solid 2, not 3."), nullptr;
        return std::shared_ptr<cast::Files>(cast::openMasterCollection(folder, err));
    }
    std::error_code ec;
    if (fs::is_directory(u8(path), ec)) return (err = "Not the Master Collection's folder of Metal Gear Solid 2."), nullptr;
    std::string e;
    std::shared_ptr<cast::Files> f(cast::openDisc(path, e));
    if (!f) return (err = std::string("Not a disc of ") + title(want) + ": " + e + "."), nullptr;
    if (f->game() != gameOf(want)) return (err = std::string("That is ") + title(!want) + ", not " + (want ? "3." : "2.")), nullptr;
    return f;
}

// Steam's libraries, from the list it keeps of them
std::vector<fs::path> steamLibraries() {
    std::vector<fs::path> roots, out;
#ifdef _WIN32
    wchar_t w[1024];
    DWORD n = sizeof w;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, w, &n) == ERROR_SUCCESS) roots.push_back(w);
    roots.push_back(L"C:\\Program Files (x86)\\Steam");
#elif !defined(__ANDROID__)
    if (const char* home = getenv("HOME"))
        for (const char* p : {".local/share/Steam", ".steam/steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam", "Library/Application Support/Steam"})
            roots.push_back(fs::path(home) / p);
#endif
    for (const fs::path& r : roots) {
        out.push_back(r);
        std::ifstream f(r / "steamapps" / "libraryfolders.vdf");
        for (std::string line; std::getline(f, line);) {
            const size_t k = line.find("\"path\"");
            if (k == std::string::npos) continue;
            const size_t a = line.find('"', k + 6), b = line.rfind('"');
            if (a == std::string::npos || b <= a) continue;
            std::string p;
            for (size_t i = a + 1; i < b; i++) {
                if (line[i] == '\\' && i + 1 < b) i++;
                p += line[i];
            }
            out.push_back(u8(p));
        }
    }
    return out;
}

void look() {
    std::shared_ptr<cast::Files> found[2];
    std::string problem[2];
    for (int i = 0; i < 2; i++) {
        const std::string chosen = setting(i);
        if (chosen.empty()) continue;
        std::string e;
        if (!(found[i] = openGame(i, chosen, e))) problem[i] = e, logf("game", "%s: %s cannot be used (%s)", title(i), chosen.c_str(), e.c_str());
    }
    if (!found[0])
        for (const fs::path& lib : steamLibraries()) {
            std::error_code ec;
            std::string e;
            const fs::path p = lib / "steamapps" / "common" / "MGS2";
            if (fs::is_directory(p / "assets" / "kms", ec) && (found[0] = std::shared_ptr<cast::Files>(cast::openMasterCollection(str(p), e)))) break;
        }
    if (!found[0] || !found[1]) {
        std::vector<fs::path> folders{u8(mods::userDir()) / "characters"};
        const std::string first = !discPath(0).empty() ? discPath(0) : settings::get().discPath;
        if (!first.empty() && first.rfind("fd:", 0) != 0) folders.push_back(u8(first).parent_path());
        for (const fs::path& d : folders) {
            std::error_code ec;
            for (fs::directory_iterator it(d, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
                std::string ext = str(it->path().extension());
                for (char& c : ext) c = char(tolower(static_cast<unsigned char>(c)));
                if (ext != ".iso" && ext != ".bin") continue;
                std::string e;
                std::shared_ptr<cast::Files> f(cast::openDisc(str(it->path()), e));
                if (!f || f->game() == cast::Game::kNone) continue;
                if (auto& at = found[slot(f->game())]; !at) at = std::move(f);
            }
        }
    }
    std::lock_guard lk(s_mutex);
    for (int i = 0; i < 2; i++) {
        s_games[i].files = found[i];
        s_games[i].state = {false, found[i] != nullptr, found[i] && found[i]->wide(), found[i] ? found[i]->where() : std::string(), problem[i]};
        if (found[i]) logf("game", "characters of %s: %s", title(i), found[i]->where().c_str());
    }
    s_generation++;
    s_looked.notify_all();
}

std::shared_ptr<cast::Files> filesOf(cast::Game g, bool wait) {
    if (wait) lookForGames();
    std::unique_lock lk(s_mutex);
    if (wait) s_looked.wait(lk, [&] { return !s_games[slot(g)].state.looking; });
    return s_games[slot(g)].files;
}

// ---- of mods ----
struct Slot {
    const char *key, *label;
    ModCharacter m;
    bool here = false;
};
std::mutex s_modMutex;
std::vector<Slot> s_slots;  // (number: kCount + its place)

const char* kept(const std::string& s) {  // (for good: other threads may be showing it)
    static std::set<std::string> all;
    return all.insert(s).first->c_str();
}
std::string loud(std::string s) {
    for (char& c : s) c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
    return s;
}
size_t slotOf(const std::string& id) {  // (s_modMutex held)
    for (size_t i = 0; i < s_slots.size(); i++)
        if (s_slots[i].m.id == id) return i;
    s_slots.push_back({kept("mod:" + id), kept(loud(id)), {}, false});
    s_slots.back().m.id = id;
    return s_slots.size() - 1;
}

bool readMod(int who, cast::Body& out, std::string& where, std::string& err) {
    ModCharacter m;
    {
        std::lock_guard lk(s_modMutex);
        const Slot& s = s_slots[size_t(who - kCount)];
        if (!s.here) return (err = "its mod is not here, or switched off"), false;
        m = s.m;
    }
    // (the last ones read are kept: the menu's picture and the game want the same)
    struct Kept {
        std::string of, note;
        cast::Body body;
    };
    static std::mutex reading;
    static std::vector<std::unique_ptr<Kept>> last;
    const std::string of = m.file + "|" + std::to_string(m.stamp) + "|" + m.look;
    std::lock_guard lk(reading);
    where = m.file;
    for (const auto& k : last)
        if (k->of == of) return out = k->body, true;
    cast::Bytes file;
    std::error_code ec;
    const auto size = fs::file_size(u8(m.file), ec);
    if (ec || size > 300u << 20) return (err = ec ? "its model file cannot be read" : "its model file is too big"), false;
    std::ifstream f(u8(m.file), std::ios::binary);
    file.resize(size_t(size));
    if (!f.read(reinterpret_cast<char*>(file.data()), std::streamsize(size))) return (err = "its model file cannot be read"), false;
    auto k = std::make_unique<Kept>();
    const auto t = std::chrono::steady_clock::now();
    if (!cast::readGltf(file, m.how, k->body, k->note, err)) return false;
    logf("mods", "the character of mod %s read in %d ms: %s", m.id.c_str(), int(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count()), k->note.c_str());
    k->of = of, out = k->body;
    if (last.size() >= 2) last.erase(last.begin());
    last.push_back(std::move(k));
    return true;
}

bool readGuest(int who, cast::Body& out, std::string& where, std::string& err) {
    if (who >= kCount) return readMod(who, out, where, err);
    const Character& ch = kList[who];
    const auto files = filesOf(ch.from, true);
    if (!files) return (err = std::string("no copy of ") + title(slot(ch.from)) + " found: choose it in the menu's CHARACTERS page"), false;
    std::vector<cast::Wear> parts;
    for (const cast::Wear& w : ch.wear)
        if (w.name) parts.push_back(w);
    std::lock_guard lk(s_reading);
    where = files->where();
    return ch.from == kMgs3 ? cast::readMgs3(*files, parts, out, err) : cast::readMgs2(*files, parts, out, err);
}
}  // namespace

int count() {
    std::lock_guard lk(s_modMutex);
    return kCount + int(s_slots.size());
}
Character get(int who) {
    if (who >= 0 && who < kCount) return kList[who];
    std::lock_guard lk(s_modMutex);
    if (who < 0 || size_t(who - kCount) >= s_slots.size()) return kList[0];
    const Slot& s = s_slots[size_t(who - kCount)];
    Character ch{};
    ch.key = s.key, ch.label = s.label, ch.from = cast::Game::kMod;
    return ch;
}
int find(const std::string& key) {
    for (int i = 0; i < kCount; i++)
        if (key == kList[i].key) return i;
    if (key.rfind("mod:", 0) != 0 || key.size() < 5 || key.size() > 44) return -1;
    std::lock_guard lk(s_modMutex);
    return kCount + int(slotOf(key.substr(4)));
}

void setMods(std::vector<ModCharacter> mods) {
    bool changed = false;
    {
        std::lock_guard lk(s_modMutex);
        std::vector<bool> here(s_slots.size());
        for (ModCharacter& m : mods) {
            const size_t i = slotOf(m.id);
            here.resize(s_slots.size());
            Slot& s = s_slots[i];
            here[i] = true;
            if (s.here && s.m.file == m.file && s.m.stamp == m.stamp && s.m.look == m.look && s.m.name == m.name) continue;
            s.label = kept(loud(m.name)), s.m = std::move(m), s.here = changed = true;
        }
        for (size_t i = 0; i < s_slots.size(); i++)
            if (s_slots[i].here && !here[i]) s_slots[i].here = false, changed = true;
    }
    if (changed) s_generation++;
}
std::string modOf(int who, std::string* by) {
    std::lock_guard lk(s_modMutex);
    if (who < kCount || size_t(who - kCount) >= s_slots.size()) return {};
    if (by) *by = s_slots[size_t(who - kCount)].m.by;
    return s_slots[size_t(who - kCount)].m.name;
}
std::string madeOf(int who) {
    std::lock_guard lk(s_modMutex);
    if (who < kCount || size_t(who - kCount) >= s_slots.size()) return {};
    const Slot& s = s_slots[size_t(who - kCount)];
    return "mod " + s.m.id + " " + std::to_string(s.m.stamp) + " " + s.m.look;
}

GameState gameState(cast::Game g) {
    std::lock_guard lk(s_mutex);
    return s_games[slot(g)].state;
}

void lookForGames() {
    {
        std::lock_guard lk(s_mutex);
        if (s_started) return;
        s_started = true;
        for (Source& s : s_games) s.state.looking = true;
    }
    std::thread(look).detach();
}

bool isCollection(const std::string& folder) {
    std::error_code ec;
    return fs::is_directory(u8(folder) / "assets" / "kms", ec);
}

void identify(const std::string& path, cast::Game& g, std::string& what) {
    const auto f = cast::openDisc(path, what);
    g = f ? f->game() : cast::Game::kNone;
    if (f) what = std::string(title(slot(g))) + " for the PlayStation 2.";
    else what = "Not a disc of Metal Gear Solid 2 or 3: " + what + ".";
}

bool chooseGame(cast::Game g, const std::string& path, std::string& err) {
    const int i = slot(g);
    const auto f = openGame(i, path, err);
    if (!f) return false;
    setting(i) = f->wide() ? collectionOf(path) : path;
    std::lock_guard lk(s_mutex);
    s_games[i].files = f;
    s_games[i].state = {false, true, f->wide(), f->where(), ""};
    s_generation++;
    logf("game", "characters of %s: %s (chosen)", title(i), f->where().c_str());
    return true;
}

void forgetGame(cast::Game g) {
    setting(slot(g)).clear();
    {
        std::lock_guard lk(s_mutex);
        if (s_games[slot(g)].state.looking) return;
        s_started = false;
    }
    lookForGames();
}

uint32_t generation() { return s_generation; }

bool available(int who) {
    if (who >= kCount) {
        std::lock_guard lk(s_modMutex);
        return size_t(who - kCount) < s_slots.size() && s_slots[size_t(who - kCount)].here;
    }
    if (who < 0) return false;
    const Character& ch = kList[who];
    if (ch.from == cast::Game::kNone) return true;
    // (asked for every row, every frame: kept until another copy is chosen)
    static std::mutex m;
    static uint32_t s_of = 0;
    static std::vector<int8_t> s_has(kCount, -1);
    const auto files = filesOf(ch.from, false);
    if (!files) return false;
    std::lock_guard lk(m);
    if (s_of != s_generation) s_of = s_generation, std::fill(s_has.begin(), s_has.end(), int8_t(-1));
    if (s_has[who] < 0) {
        std::unique_lock reading(s_reading, std::try_to_lock);
        if (!reading) return true;
        // (Metal Gear Solid 3's are named by stage and number: "s004a_0:13CEC9")
        const char* name = ch.wear[0].name;
        const char* number = strchr(name, ':');
        s_has[who] = files->has(ch.wear[0].kind, number ? uint32_t(strtoul(number + 1, nullptr, 16)) : cast::nameHash(name));
    }
    return s_has[who] != 0;
}

uint32_t modelId(int who) {
    static const std::vector<uint32_t> ids = [] {
        std::vector<uint32_t> v;
        for (const Character& ch : kList) v.push_back(ch.from == cast::Game::kNone ? ch.model : cast::modelIdOf(ch.key));
        return v;
    }();
    return who >= kCount ? cast::modelIdOf(get(who).key) : who >= 0 ? ids[who] : 0;
}

bool guestFiles(int who, cast::GameFiles& out, std::string& where, std::string& err) {
    // (on a thread of its own: the game's threads are fibers, whose stacks the system's file functions need not like)
    bool ok = false;
    std::thread([&] {
        cast::Body body;
        ok = readGuest(who, body, where, err) && cast::writeGameFiles(body, get(who).key, out, err);
    }).join();
    return ok;
}

// ---- the menu's pictures ----
namespace {
struct Wish {
    int who = -1, w = 0, h = 0;
    float yaw = 0;
};
struct Drawn {
    int who = -1, w = 0, h = 0;
    std::vector<uint32_t> pixels;
    bool fresh = false;
    std::string problem;
};
std::mutex s_drawMutex;
std::condition_variable s_wished;
Wish s_wish;
bool s_haveWish = false;
Drawn s_drawn;
std::string s_discs[2];

std::shared_ptr<const cast::Body> bodyOf(int who, std::string& err) {
    struct Kept {
        uint32_t generation;
        uint64_t used;
        std::shared_ptr<const cast::Body> body;
        std::string problem;
    };
    static std::map<std::string, Kept> s_kept;  // (this thread's alone)
    static uint64_t s_clock = 0;
    std::string discs[2];
    {
        std::lock_guard lk(s_drawMutex);
        discs[0] = s_discs[0], discs[1] = s_discs[1];
    }
    const Character ch = get(who);
    const bool own = ch.from == cast::Game::kNone;
    const std::string key = ch.key + madeOf(who) + (own ? discs[0] + "|" + discs[1] : std::string());
    if (auto it = s_kept.find(key); it != s_kept.end() && (own || it->second.generation == s_generation)) {
        it->second.used = ++s_clock, err = it->second.problem;
        return it->second.body;
    }
    if (s_kept.size() >= 8)
        s_kept.erase(std::min_element(s_kept.begin(), s_kept.end(), [](auto& a, auto& b) { return a.second.used < b.second.used; }));
    auto body = std::make_shared<cast::Body>();
    bool ok = false;
    const uint32_t generation = s_generation;
    if (own) {
        err = "Choose your disc of The Twin Snakes first.";
        for (const std::string& path : discs) {
            std::string e;
            if (ok || path.empty()) continue;
            const auto img = disc::open(path, e);
            ok = img && readOwn(*img, who, *body, e);
            if (!ok) err = "It cannot be read from your disc (" + e + ").";
        }
    } else {
        std::string where, e;
        ok = readGuest(who, *body, where, e);
        if (!ok) err = "It cannot be read (" + e + ").";
    }
    if (ok) err.clear();
    else logf("menu", "no picture of %s: %s", ch.label, err.c_str()), body.reset();
    s_kept[key] = {own ? generation : uint32_t(s_generation), ++s_clock, body, err};
    return body;
}

void drawLoop() {
    std::vector<uint32_t> pixels;
    for (;;) {
        Wish w;
        {
            std::unique_lock lk(s_drawMutex);
            s_wished.wait(lk, [] { return s_haveWish; });
            w = s_wish, s_haveWish = false;
        }
        std::string err;
        const auto body = bodyOf(w.who, err);
        if (body) cast::draw(*body, {w.w, w.h, w.yaw}, pixels);
        else pixels.clear();
        std::lock_guard lk(s_drawMutex);
        s_drawn.who = w.who, s_drawn.w = w.w, s_drawn.h = w.h, s_drawn.fresh = true, s_drawn.problem = err;
        std::swap(s_drawn.pixels, pixels);
    }
}
}  // namespace

void previewDiscs(const std::string& first, const std::string& second) {
    std::lock_guard lk(s_drawMutex);
    s_discs[0] = first, s_discs[1] = second;
}

Preview preview(int who, int w, int h, float yaw) {
    static ImTextureID s_texture = 0;
    static int s_w = 0, s_h = 0, s_shown = -1;
    static std::string s_problem;
    static std::vector<uint32_t> s_pixels;
    static const bool started = (std::thread(drawLoop).detach(), true);
    (void)started;
    bool fresh = false;
    int pw = 0, ph = 0;
    {
        std::lock_guard lk(s_drawMutex);
        if (s_drawn.fresh) {
            s_drawn.fresh = false, fresh = true;
            std::swap(s_pixels, s_drawn.pixels);
            pw = s_drawn.w, ph = s_drawn.h, s_shown = s_drawn.who, s_problem = s_drawn.problem;
        }
        s_wish = {who, w, h, yaw}, s_haveWish = true;
    }
    s_wished.notify_one();
    if (fresh && !s_pixels.empty()) {
        // (a new size: a new texture; they are never given back, so sizes are few: the caller rounds them)
        if (!s_texture || pw != s_w || ph != s_h) {
            static std::map<std::pair<int, int>, ImTextureID> s_all;
            auto [it, isNew] = s_all.try_emplace({pw, ph}, ImTextureID{});
            if (isNew) it->second = aurora_imgui_add_texture(uint32_t(pw), uint32_t(ph), s_pixels.data());
            else aurora_imgui_update_texture(it->second, uint32_t(pw), uint32_t(ph), s_pixels.data());
            s_texture = it->second, s_w = pw, s_h = ph;
        } else {
            aurora_imgui_update_texture(s_texture, uint32_t(pw), uint32_t(ph), s_pixels.data());
        }
    }
    Preview p;
    p.loading = s_shown != who;
    if (!p.loading) p.problem = s_problem;
    if (s_shown == who && s_problem.empty()) p.texture = reinterpret_cast<void*>(uintptr_t(s_texture));
    return p;
}

}  // namespace rt::chars
