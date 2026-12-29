// The disc and the boot, as every platform's start-up uses them: the disc image in the drive and the
// other disc of the set, the disc's file table, loading main.dol and setting up low memory the way
// the IPL and apploader leave it, and the hook the game's every frame passes through. (Moved out of
// main.cpp, which keeps the PC start-up; Snakes 360, the Xbox 360 version, has a start-up of its own.)
#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../common/disc_image.h"
#include "../common/disc_merge.h"
#include "boot.h"
#include "code_patch.h"
#include "file_mods.h"
#include "gfx/gx_bridge.h"
#include "hw/ax_dsp.h"
#include "hw/gx_fifo.h"
#include "hw/musyx_dsp.h"
#include "runtime.h"
#include "savestate.h"
#include "settings.h"
#include "table.h"

namespace rt {

bool envFlag(const char* name) {
    const char* v = getenv(name);
    return v && *v && strcmp(v, "0") != 0;
}

const char* symName(u32 addr) {
    for (const SymName* s = g_symNames; s->name; s++)
        if (s->addr == addr) return s->name;
    return nullptr;
}

std::string describeAddr(u32 addr) {
    char buf[96];
    if (const char* n = symName(addr)) snprintf(buf, sizeof buf, "%08X (%s)", addr, n);
    else snprintf(buf, sizeof buf, "%08X", addr);
    return buf;
}

// --- disc -----------------------------------------------------------------------------

// The disc: an ISO/GCM, RVZ/WIA or GCZ image (src/common/disc_image.cpp).
static std::unique_ptr<disc::Image> s_image;
static std::mutex s_imageMutex;  // (the drive reads on the game thread; a swap may come from the menu's)

// The two discs: the game starts from disc 1 and asks for disc 2 near the middle of the story
// (and for disc 1 again when a disc-1 save is loaded from disc 2). Both images are found without
// the player: disc 2 is the image next to disc 1 named like it with 2 for 1, else any Twin Snakes
// disc 2 image in that folder; the setting disc2_path wins when it names one.
static std::string s_discPaths[2];  // "" until known
static int s_discNow = 0;           // the disc in the drive (0 = disc 1)

// With both images found the drive holds both discs as one (src/common/disc_merge.h) and the game
// never changes discs. (One image alone: it asks for the other disc, as on the console.)
static disc::OneDisc* s_both = nullptr;  // s_image, when it is that

bool discOpen(const std::string& path) {
    std::string err;
    auto img = disc::open(path, err);
    if (!img) {
        logf("disc", "%s", err.c_str());
        return false;
    }
    logf("disc", "%s image %s (%llu MiB)", img->kind(), path.c_str(), (unsigned long long)(img->size() >> 20));
    const bool ok = img->size() > 0x440;
    std::lock_guard lk(s_imageMutex);
    s_image = std::move(img);
    s_both = nullptr;
    return ok;
}

bool discBoth() { return s_both != nullptr; }
u32 discDemoShift() { return s_both ? s_both->demoShift() : 0; }
const std::vector<std::string>& discSecondStages() {
    static const std::vector<std::string> none;
    return s_both ? s_both->secondStages() : none;
}

// Both discs as one into the drive: false if one of the images is not known or something is wrong
// with them (logged; the game then changes discs as before). A mod's stage.dat and demo.dat, which
// are other files on each disc, become part of it here; the other files' mods work as on one disc.
bool discInsertBoth() {
    if (s_both) return true;
    if (s_discPaths[0].empty() || s_discPaths[1].empty()) return false;
    std::string err;
    std::unique_ptr<disc::Image> image[4];
    for (int i = 0; i < 2; i++)
        if (!(image[i] = disc::open(s_discPaths[i], err))) {
            logf("disc", "error: disc %d: %s", i + 1, err.c_str());
            return false;
        }
    for (int i = 0; i < 2; i++)
        if (const std::string file = filemods::fileOfMods(i ? "demo.dat" : "stage.dat"); !file.empty())
            if (!(image[2 + i] = disc::openPlain(file, err))) logf("mods", "%s", err.c_str());
    auto both = disc::joinDiscs(std::move(image[0]), std::move(image[1]), std::move(image[2]), std::move(image[3]), err);
    if (!both) {
        logf("disc", "error: the two discs could not be put together (%s): the game changes discs", err.c_str());
        return false;
    }
    logf("disc", "both discs as one, the game never changes discs: %s", both->summary().c_str());
    {
        std::lock_guard lk(s_imageMutex);
        s_both = both.get();
        s_image = std::move(both);
        s_discNow = 0;
    }
    loadFst();
    return true;
}

bool discRead(u64 off, void* dst, u32 len) {
    std::lock_guard lk(s_imageMutex);
    return s_image && filemods::read(*s_image, s_discNow, off, dst, len);  // (the disc with the file mods' files)
}

// The disc number (0 = disc 1) of a Twin Snakes image this program runs (a release built into it,
// region.cpp; revision 0), or -1 for anything else. *idOut: its game ID (GGSEA4, GGSPA4, GGSJA4).
int imageDiscNumber(const std::string& path, std::string* idOut) {
    std::string err;
    const auto img = disc::open(path, err);
    u8 hdr[8] = {};
    if (!img || !img->read(0, hdr, sizeof hdr)) return -1;
    const std::string id(reinterpret_cast<const char*>(hdr), 6);
    if (!findRegion(id) || hdr[7] != 0 || hdr[6] > 1) return -1;
    if (idOut) *idOut = id;
    return hdr[6];
}

// The game ID of disc 1 (the one booted, else the one chosen on the launcher's disc page; "" if
// none yet): disc 2 has to be of the same release.
static std::string firstDiscPath() { return !s_discPaths[0].empty() ? s_discPaths[0] : settings::get().discPath; }
static bool s_booted = false;  // (bootDisc: the release is the running one from then on)
std::string firstDiscId() {
    static std::string lastPath, lastId;
    const std::string path = firstDiscPath();
    if (path != lastPath) {
        lastPath = path;
        lastId.clear();
        if (!path.empty()) imageDiscNumber(path, &lastId);
    }
    return lastId;
}

std::string currentGameId() {
    if (s_booted) return regionId();
    const std::string id = firstDiscId();
    return id.empty() ? std::string("GGSEA4") : id;
}

// The other disc of the set: the same name with the disc's digit changed ("(Disc 1)" -> "(Disc 2)",
// "disc1" -> "disc2", ...), else any image in the same folder that is that disc.
std::string discFindPartner(const std::string& path, int want) {
    namespace fs = std::filesystem;
    if (path.empty() || path.rfind("fd:", 0) == 0) return {};  // (Android: a picked document, no folder)
    const fs::path p = fs::path(std::u8string(path.begin(), path.end()));
    const std::u8string u8name = p.filename().u8string();
    const std::string name(u8name.begin(), u8name.end());
    std::string lower = name;
    for (char& c : lower) c = char(tolower(static_cast<unsigned char>(c)));
    std::string id;  // (the other disc of the same release)
    imageDiscNumber(path, &id);
    const auto tryPath = [&](const fs::path& cand) -> std::string {
        std::error_code ec;
        if (!fs::is_regular_file(cand, ec)) return {};
        const std::u8string u = cand.u8string();
        const std::string s(u.begin(), u.end());
        std::string cid;
        return imageDiscNumber(s, &cid) == want && (id.empty() || cid == id) ? s : std::string();
    };
    for (size_t at = lower.find("disc"); at != std::string::npos; at = lower.find("disc", at + 4)) {
        size_t d = at + 4;
        while (d < name.size() && (name[d] == ' ' || name[d] == '_' || name[d] == '-' || name[d] == '.')) d++;
        if (d >= name.size() || !isdigit(static_cast<unsigned char>(name[d]))) continue;
        std::string other = name;
        other[d] = char('1' + want);
        if (other == name) continue;
        if (std::string s = tryPath(p.parent_path() / fs::path(std::u8string(other.begin(), other.end()))); !s.empty()) return s;
    }
    std::error_code ec;
    for (fs::directory_iterator it(p.parent_path(), fs::directory_options::skip_permission_denied, ec), end; it != end;
         it.increment(ec)) {
        if (ec) break;
        std::string ext = it->path().extension().string();
        for (auto& c : ext) c = char(tolower(static_cast<unsigned char>(c)));
        if (ext != ".iso" && ext != ".gcm" && ext != ".rvz" && ext != ".wia" && ext != ".gcz") continue;
        if (std::string s = tryPath(it->path()); !s.empty()) return s;
    }
    return {};
}

int discNumber() { return s_discNow; }
std::string discPath(int number) { return number == 0 || number == 1 ? s_discPaths[number] : std::string(); }

// Disc 2 as the player chose it (the launcher's disc page; setting disc2_path): "" if it is disc 2
// (firstId: disc 1's game ID, "" if not known: disc 2 has to be of the same release)
std::string secondProblem(const std::string& path, const std::string& first) {
    if (path.empty()) return "No disc image chosen.";
    std::string id;
    const int n = imageDiscNumber(path, &id);
    if (n == 1) {
        if (!first.empty() && id != first)
            return std::string("This is disc 2 of the ") + regionName(id) + " release (" + id + "), but disc 1 is of the " +
                   regionName(first) + " release (" + first + "): choose disc 2 of the same release.";
        return {};
    }
    if (n == 0) return "This is disc 1. Choose disc 2 here.";
    return discProblem(path).empty() ? "This is not disc 2." : discProblem(path);
}

std::string discSecondProblem(const std::string& path) { return secondProblem(path, firstDiscId()); }
bool discSetSecond(const std::string& path) {
    if (!discSecondProblem(path).empty()) return false;
    s_discPaths[1] = path;
    logf("disc", "disc 2: %s (chosen)", path.c_str());
    return true;
}

static bool logDiscIdentity(const u8* hdr);

// Put disc number (0 = disc 1) in the drive: false if that image is not known or cannot be opened.
bool discInsert(int number) {
    if (number < 0 || number > 1 || s_discPaths[number].empty()) return false;
    if (number == s_discNow && !s_both) return true;
    if (!discOpen(s_discPaths[number])) return false;
    s_discNow = number;
    loadFst();  // (the debug listing of files: the other disc's)
    u8 hdr[0x60] = {};
    if (discRead(0, hdr, sizeof hdr)) logDiscIdentity(hdr);
    return true;
}

// --disc2 <path>: disc 2 for this start (RecompLauncher's Disc 2), before the one chosen before.
static std::string s_disc2Given;
std::string& discSecondGiven() { return s_disc2Given; }
void discSetPath(int number, const std::string& path) { s_discPaths[number] = path; }

// Disc 2 for this disc 1: the one given with --disc2, else the one the player chose (setting
// disc2_path, any folder), else the image next to disc 1, else one in the usual folders (findDisc).
// *note: why the one given or chosen before is not used.
std::string discFindSecondFor(const std::string& first, std::string* note) {
    std::string firstId;
    imageDiscNumber(first, &firstId);
    const auto discSecondProblem = [&](const std::string& path) { return secondProblem(path, firstId); };
    if (!s_disc2Given.empty()) {
        const std::string problem = discSecondProblem(s_disc2Given);
        if (problem.empty()) return s_disc2Given;
        if (note) *note = "The disc 2 given with --disc2 (" + s_disc2Given + ") cannot be used: " + problem;
    }
    const std::string& chosen = settings::get().disc2Path;
    if (!chosen.empty()) {
        const std::string problem = discSecondProblem(chosen);
        if (problem.empty()) return chosen;
        if (note && note->empty()) *note = "The disc 2 chosen before (" + chosen + ") cannot be used now: " + problem;
    }
#ifdef __ANDROID__
    // the document picked as disc 2 before (the launcher's disc page): opened once per run
    {
        static std::string uri, path;
        const std::string saved = android::callString("savedDisc2Uri");
        if (!saved.empty() && saved != uri) {
            if (path.rfind("fd:", 0) == 0) close(atoi(path.c_str() + 3));
            uri = saved;
            path = android::openDocument(saved);
            if (path.empty()) logf("disc", "cannot open disc 2's document %s (moved or deleted?)", saved.c_str());
        }
        if (!path.empty()) {
            const std::string problem = discSecondProblem(path);
            if (problem.empty()) return path;
            if (note && note->empty()) *note = "The disc 2 picked before cannot be used now: " + problem;
        }
    }
#endif
    if (std::string s = discFindPartner(first, 1); !s.empty()) return s;
    return findDisc(1, firstId);
}

// The discs as given on the command line (RecompLauncher passes Disc 1 and Disc 2 as the player
// picked them): an image is taken as the disc it is, so swapped picks, or disc 2 alone, still work.
void sortGivenDiscs(std::string& d1, std::string& d2) {
    const int n1 = d1.empty() ? -2 : imageDiscNumber(d1), n2 = d2.empty() ? -2 : imageDiscNumber(d2);
    if ((n1 == 1 && (n2 == 0 || n2 == -2)) || (n2 == 0 && n1 == -2)) {
        std::swap(d1, d2);
        logf("disc", "the image given as disc %d is disc %d: taken as that disc", n1 == 1 ? 1 : 2, n1 == 1 ? 2 : 1);
    }
}

// At boot: disc 2 (discFindSecondFor), logged.
void discFindSecond() {
    std::string note;
    s_discPaths[1] = discFindSecondFor(s_discPaths[0], &note);
    if (!note.empty()) logf("disc", "%s", note.c_str());
    if (!s_discPaths[1].empty()) logf("disc", "disc 2: %s", s_discPaths[1].c_str());
    else logf("disc", "disc 2 not found: the game asks for it near the middle of the story (choose it on the launcher's disc page; any folder)");
}

std::string discProblem(const std::string& path, std::string* what, int* number) {
    if (number) *number = -1;
    if (path.empty()) return "No disc image chosen.";
    std::string err;
    const auto img = disc::open(path, err);
    if (!img) return "Cannot read it as a disc image (.iso, .gcm, .rvz, .wia or .gcz): " + err;
    u8 hdr[0x60] = {};
    if (!img->read(0, hdr, sizeof hdr)) return "Cannot read it: the file is too short or damaged.";
    // (the GameCube disc magic word at 0x1C)
    if (hdr[0x1C] != 0xC2 || hdr[0x1D] != 0x33 || hdr[0x1E] != 0x9F || hdr[0x1F] != 0x3D)
        return "This is not a GameCube disc image.";
    const std::string id(reinterpret_cast<const char*>(hdr), 6);
    std::string name(reinterpret_cast<const char*>(hdr + 0x20), strnlen(reinterpret_cast<const char*>(hdr + 0x20), 0x40));
    while (!name.empty() && (name.back() == ' ' || u8(name.back()) < 0x20)) name.pop_back();
    for (char& ch : name)
        if (u8(ch) < 0x20 || u8(ch) > 0x7E) ch = '?';
    if (what) {
        char size[32];
        snprintf(size, sizeof size, "%.2f GiB", double(img->size()) / double(1ull << 30));
        *what = (name.empty() ? std::string("a disc") : name) + " (" + id + (hdr[7] ? ", revision " + std::to_string(hdr[7]) : "") +
                "), " + img->kind() + " image, " + size;
    }
    if (findRegion(id)) {  // (a release built into this program: region.cpp)
        if (hdr[7] != 0) return "This is revision " + std::to_string(hdr[7]) + " of the disc; Twin Snakes Recomp was made from revision 0.";
        // (header byte 6: the disc number; the game starts from disc 1 and asks for disc 2 later)
        if (number && hdr[6] <= 1) *number = hdr[6];
        if (hdr[6] != 0) return "This is disc " + std::to_string(hdr[6] + 1) + ". Choose disc 1: the game starts from it.";
        return std::string();
    }
    if (id.compare(0, 3, "GGS") == 0)
        return "This is Twin Snakes for a region this build of Twin Snakes Recomp was not made with (" + id + "); it runs " +
               regionList() + ".";
    return "This is " + (name.empty() ? std::string("another game") : name) + " (" + id + "), not Metal Gear Solid: The Twin Snakes.";
}

static u32 be32(const u8* p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; }

struct DiscFile {
    std::string path;
    u32 off, size;
};
static std::vector<DiscFile> s_files;

void loadFst() {
    s_files.clear();
    u8 hdr[0x440];
    if (!discRead(0, hdr, sizeof hdr)) return;
    const u32 fstOff = be32(hdr + 0x424), fstSize = be32(hdr + 0x428);
    std::vector<u8> fst(fstSize);
    if (!discRead(fstOff, fst.data(), fstSize)) return;
    const u32 n = be32(&fst[8]);
    const char* names = reinterpret_cast<const char*>(&fst[n * 12]);
    std::vector<std::pair<std::string, u32>> dirs{{"", n}};
    for (u32 i = 1; i < n; i++) {
        while (dirs.size() > 1 && i >= dirs.back().second) dirs.pop_back();
        const u8* e = &fst[i * 12];
        const std::string name = names + (be32(e) & 0xFFFFFF);
        const std::string path = dirs.back().first + name;
        if (e[0]) dirs.push_back({path + "/", be32(e + 8)});
        else s_files.push_back({path, be32(e + 4), be32(e + 8)});
    }
}

bool discReadDolData(std::string& out, std::string& err) {
    if (!s_image) {
        err = "no disc";
        return false;
    }
    return disc::readDol(*s_image, out, err);
}
bool discReadFileData(const std::string& path, std::string& out, std::string& err) {
    if (!s_image) {
        err = "no disc";
        return false;
    }
    if (filemods::replacement(s_discNow, path, out)) return true;  // (the game loads a mod's file)
    return disc::readFile(*s_image, path, out, err);
}

std::string discFileAt(u64 off) {
    for (auto& f : s_files)
        if (off >= f.off && off < u64(f.off) + f.size) {
            char b[32];
            snprintf(b, sizeof b, "+0x%llX", (unsigned long long)(off - f.off));
            return f.path + b;
        }
    return "";
}

// --- guest thread dump (debugging; races with the guest, reads memory without faulting) ---
u32 peekGuest32(u32 a) {
    u8* p;
    if (isVm(a)) {
        p = g_vmRead[(a - kVmStart) >> 12];
        if (!p) return 0;
        p += a & 0xFFF;
    } else if (isMem1(a)) {
        p = hp(a);
    } else {
        return 0;
    }
    return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3];
}

void dumpThreads() {
    // OSThread: context 0x000, state u16 0x2C8, priority 0x2D0, queue 0x2DC, linkActive 0x2FC
    static const char* states[] = {"?", "ready", "running", "?", "waiting", "?", "?", "?", "moribund"};
    u32 t = peekGuest32(0x800000DC);
    for (int n = 0; t && n < 32; n++) {
        const u32 state = peekGuest32(t + 0x2C8) >> 16;
        std::string chain;
        u32 sp = peekGuest32(t + 4);
        for (int d = 0; d < 10 && sp; d++) {
            sp = peekGuest32(sp);
            const u32 lr = sp ? peekGuest32(sp + 4) : 0;
            if (!lr) break;
            char b[16];
            snprintf(b, sizeof b, " %08X", lr);
            chain += b;
        }
        logf("thread", "%08X %-8s prio %2u waits on %08X ctx lr %08X srr0 %08X | stack:%s", t,
             state < 9 ? states[state] : "?", peekGuest32(t + 0x2D0), peekGuest32(t + 0x2DC), peekGuest32(t + 0x84), peekGuest32(t + 0x198),
             chain.c_str());
        t = peekGuest32(t + 0x2FC);
    }
}

// --- frame hook -------------------------------------------------------------------------
static u32 s_frames = 0;
void viFrameHook() {
    static const bool noGfx = envFlag("R2_NO_GFX"), gxLog = envFlag("R2_GX_LOG");
    s_frames++;
    if (noGfx) input::poll();  // otherwise the renderer polls (Aurora pads)
    else gfx::vblank();
    state::scriptTick();  // R2_STATE_SCRIPT (tests)
    if (s_frames % 120 == 0) vmAramReport();
    // R2_WATCH_PTR=<addr>[,<offset>,<len>[,<from seconds>]] (hex): R2_WATCH on what the pointer at addr points to,
    // offset -0x20 len 0x20 by default (the game's heap block header: who corrupts it?)
    if (static const char* wp = getenv("R2_WATCH_PTR"); wp) {
        static u32 at = 0, last = 0;
        static s32 off = -0x20;
        static u32 len = 0x20;
        static double from = 0;  // ,<seconds>: start following then
        if (!at) {
            char* end;
            at = u32(strtoul(wp, &end, 16));
            if (*end == ',') off = s32(strtol(end + 1, &end, 16));
            if (*end == ',') len = u32(strtoul(end + 1, &end, 16));
            if (*end == ',') from = strtod(end + 1, &end);
        }
        const u32 p = double(tbNow() - startTb()) / double(kTbClock) >= from ? peekGuest32(at) : 0;
        if (p != last) {
            last = p;
            extern void watchSet(u32 lo, u32 len);
            watchSet(p ? p + u32(off) : 0, p ? len : 0);
            logf("watch", "%08X now points to %08X: watching %08X+%X (header %08X %08X %08X %08X %08X %08X %08X %08X)", at, p,
                 p + u32(off), len, peekGuest32(p - 32), peekGuest32(p - 28), peekGuest32(p - 24), peekGuest32(p - 20),
                 peekGuest32(p - 16), peekGuest32(p - 12), peekGuest32(p - 8), peekGuest32(p - 4));
        }
    }
    extern void readTrapTick();
    readTrapTick();  // (R2_READ_TRAP: profiler.cpp)
    // R2_MEM_DUMP=<vblank>,<phys addr>,<len>[;...]: guest memory -> build/mem_<vblank>_<addr>.bin.
    static const char* memDump = getenv("R2_MEM_DUMP");
    for (const char* s = memDump; s && *s;) {
        char* end;
        const u32 at = u32(strtoul(s, &end, 10)), raw = u32(strtoul(end + 1, &end, 16)),
                  addr = isVm(raw) ? raw : raw & 0x1FFFFFFF, len = u32(strtoul(end + 1, &end, 16));
        if (at == s_frames && isVm(addr)) {
            // VM addresses: the pages mapped right now (others read as zero)
            std::vector<u8> buf(len & ~3u);
            for (u32 o = 0; o < buf.size(); o += 4) {
                const u32 w = peekGuest32(addr + o);
                buf[o] = u8(w >> 24), buf[o + 1] = u8(w >> 16), buf[o + 2] = u8(w >> 8), buf[o + 3] = u8(w);
            }
            char name[64];
            snprintf(name, sizeof name, "build/mem_%u_%08X.bin", at, addr);
            if (FILE* f = fopen(name, "wb")) {
                fwrite(buf.data(), 1, buf.size(), f);
                fclose(f);
                logf("dump", "wrote %s", name);
            }
        } else if (at == s_frames)
            if (const u8* p = physPtr(addr, len)) {
                char name[64];
                snprintf(name, sizeof name, "build/mem_%u_%08X.bin", at, addr);
                if (FILE* f = fopen(name, "wb")) {
                    fwrite(p, 1, len, f);
                    fclose(f);
                    logf("dump", "wrote %s", name);
                }
            }
        s = *end ? end + 1 : end;
    }
    // R2_PEEK=<addr>:<len>[,...] (hex; virtual VM addresses work while their page is mapped):
    // log those guest words every R2_PEEK_EVERY vblanks (default 30).
    static const char* peekSpec = getenv("R2_PEEK");
    static const u32 peekEvery = getenv("R2_PEEK_EVERY") ? u32(atoi(getenv("R2_PEEK_EVERY"))) : 30;
    if (peekSpec && peekEvery && s_frames % peekEvery == 0) {
        for (const char* s = peekSpec; *s;) {
            char* end;
            const u32 addr = u32(strtoul(s, &end, 16)), len = *end == ':' ? u32(strtoul(end + 1, &end, 16)) : 4;
            std::string line;
            for (u32 o = 0; o < len; o += 4) {
                char b[12];
                snprintf(b, sizeof b, "%s%08X", o % 32 ? " " : (o ? " | " : ""), peekGuest32(addr + o));
                line += b;
            }
            logf("peek", "v%u %08X: %s", s_frames, addr, line.c_str());
            s = *end ? end + 1 : end;
        }
    }
    if (gxLog && s_frames % 60 == 0) {
        const GxStats& g = gxStats();
        logf("gx", "vblank %u, presented %llu: fifo %llu bytes, %llu draws, %llu verts, %llu BP, %llu XF, %llu CP, %llu DL", s_frames,
             (unsigned long long)gfx::frames(),
             (unsigned long long)g.bytes, (unsigned long long)g.draws, (unsigned long long)g.vertices,
             (unsigned long long)g.bp, (unsigned long long)g.xf, (unsigned long long)g.cp, (unsigned long long)g.dl);
        logf("gx", "%s", gfx::stats().c_str());
        extern u64 g_viLateMaxTb, g_viLateSumTb;
        logf("gx", "retrace lateness: avg %.2f ms, max %.2f ms", double(g_viLateSumTb) * 1000.0 / 60.0 / double(kTbClock),
             double(g_viLateMaxTb) * 1000.0 / double(kTbClock));
        g_viLateMaxTb = g_viLateSumTb = 0;
        extern u64 g_safepoints, g_timerFlags, g_idleWaits;
        logf("gx", "safepoints %llu, timer flags %llu, idle waits %llu", (unsigned long long)g_safepoints,
             (unsigned long long)g_timerFlags, (unsigned long long)g_idleWaits);
        g_safepoints = g_timerFlags = g_idleWaits = 0;
        logf("gx", "dsp: %s", axDspActive() ? axDspStats().c_str() : musyxDspStats().c_str());
#ifdef _WIN32
        static const bool memLog = envFlag("R2_MEM_LOG");
        if (memLog) {  // large committed regions of this process
            MEMORY_BASIC_INFORMATION mbi;
            u64 privTotal = 0;
            for (u8* p = nullptr; VirtualQuery(p, &mbi, sizeof mbi) == sizeof mbi; p = static_cast<u8*>(mbi.BaseAddress) + mbi.RegionSize) {
                if (mbi.State != MEM_COMMIT) continue;
                if (mbi.Type == MEM_PRIVATE) privTotal += mbi.RegionSize;
                if (mbi.RegionSize >= (64u << 20))
                    logf("mem", "  %p %6llu MiB %s %s prot %lX", mbi.BaseAddress, (unsigned long long)(mbi.RegionSize >> 20),
                         mbi.Type == MEM_PRIVATE ? "private" : mbi.Type == MEM_MAPPED ? "mapped" : "image",
                         mbi.AllocationBase == mbi.BaseAddress ? "(alloc base)" : "", mbi.Protect);
            }
            logf("mem", "committed private total %llu MiB", (unsigned long long)(privTotal >> 20));
        }
#endif
    }
}

// --- boot -------------------------------------------------------------------------------
// The session log: which disc this is, and whether the recompiled code was made from it - the
// build records FNV-1a 64 hashes of main.dol and of each module it linked (gen/table.cpp).
static u64 fnv1a64(const u8* p, size_t n) {
    u64 h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
}
static bool logDiscIdentity(const u8* hdr) {
    const char region = char(hdr[3]);
    const char* rname = region == 'E' ? "USA" : region == 'P' ? "Europe" : region == 'J' ? "Japan" : region == 'K' ? "Korea" : "?";
    char title[0x41] = {};
    memcpy(title, hdr + 0x20, 0x40);
    logf("disc", "%.6s \"%s\", %s, disc %u, revision %u", reinterpret_cast<const char*>(hdr), title, rname, hdr[6] + 1u, hdr[7]);
    if (!s_image) return true;
    // (with file mods: the files the game loads, a mod's module included)
    std::string data, err, all = "main.dol", differ;
    if (!discReadDolData(data, err) || fnv1a64(reinterpret_cast<const u8*>(data.data()), data.size()) != g_dolHash)
        differ = "main.dol";
    for (const RelModule* m = g_relModules; m->path; m++) {
        all += std::string(", ") + m->path;
        if (!discReadFileData(m->path, data, err) || fnv1a64(reinterpret_cast<const u8*>(data.data()), data.size()) != m->hash)
            differ += (differ.empty() ? "" : ", ") + std::string(m->path);
    }
    if (differ.empty()) logf("disc", "the recompiled code was made from this disc (%s match)", all.c_str());
    else logf("disc", "this disc's %s %s not the one%s this build was made from%s%s: the functions that differ run in the "
                      "interpreter (a patched disc or a file mod?)",
              differ.c_str(), differ.find(',') == std::string::npos ? "is" : "are", differ.find(',') == std::string::npos ? "" : "s",
              err.empty() ? "" : ": ", err.c_str());
    return differ.empty();
}

// Load main.dol and set up low memory the way the IPL and apploader leave it.
u32 bootDisc() {
    u8 hdr[0x440];
    if (!discRead(0, hdr, sizeof hdr)) fatal("cannot read the disc header");
    if (memcmp(hdr, regionId(), 6) != 0)
        fatal("this disc (game ID %.6s) is not the release selected for it (%s)", (const char*)hdr, regionId());
    if (hdr[7] != 0) fatal("unsupported disc revision %u (rev 0 is supported)", hdr[7]);
    // (R2_BOOT_DISC2: a test of the disc change the other way round - booted from disc 2, the game
    // asks for disc 1 when a new game starts at the dock)
    if (hdr[6] != s_discNow) fatal("this is disc %u of The Twin Snakes: the game starts from disc 1", hdr[6] + 1u);
    filemods::gameStarted();
    s_booted = true;
    codepatch::boot(logDiscIdentity(hdr));
    const u32 dolOff = be32(hdr + 0x420), fstOff = be32(hdr + 0x424), fstSize = be32(hdr + 0x428),
              fstMax = be32(hdr + 0x42C);

    u8 dh[0x100];
    discRead(dolOff, dh, sizeof dh);
    for (int i = 0; i < 18; i++) {
        const u32 off = be32(dh + 4 * i), addr = be32(dh + 0x48 + 4 * i), size = be32(dh + 0x90 + 4 * i);
        if (!size) continue;
        if (!discRead(dolOff + off, hp(addr), size)) fatal("cannot read DOL section %d", i);
    }
    const u32 bss = be32(dh + 0xD8), bssSize = be32(dh + 0xDC), entry = be32(dh + 0xE0);
    // bss is cleared by __init_data, but the sdata sections inside it were just loaded
    (void)bss;
    (void)bssSize;

    // FST at the top of MEM1, as the apploader puts it
    const u32 fstAddr = (0x81800000u - fstMax) & ~0x1Fu;
    if (!discRead(fstOff, hp(fstAddr), fstSize)) fatal("cannot read the FST");
    const u32 bi2Addr = (fstAddr - 0x2000) & ~0x1Fu;
    discRead(0x440, hp(bi2Addr), 0x2000);

    memcpy(hp(0x80000000), hdr, 0x20);  // disc ID
    wr32(0x80000020, 0x0D15EA5E);       // boot magic
    wr32(0x80000024, 1);
    wr32(0x80000028, kMem1Size);        // physical memory size
    wr32(0x8000002C, 3);                // console type: retail
    wr32(0x80000030, 0);                // arena low: from the linker symbol
    // arena high: below bi2/FST, less 16 KB the port keeps for its copies of game texts (game_text.cpp)
    g_textScratch = (bi2Addr - kTextScratchSize) & ~0x1Fu;
    wr32(0x80000034, g_textScratch);
    wr32(0x80000038, fstAddr);
    wr32(0x8000003C, fstMax);
    wr32(0x800000CC, 0);                // video mode: NTSC
    wr32(0x800000D0, 0x01000000);       // ARAM size
    wr32(0x800000EC, 0x81800000);       // debug monitor top (none)
    wr32(0x800000F0, kMem1Size);        // simulated memory size
    wr32(0x800000F4, bi2Addr);
    wr32(0x800000F8, u32(kBusClock));
    wr32(0x800000FC, u32(kCpuClock));
    logf("boot", "DOL entry %08X, FST at %08X, arena high %08X (the port's text copies above it)", entry, fstAddr, g_textScratch);
    return entry;
}

}  // namespace rt
