// File mods (see file_mods.h).
//
// The game finds its files through the disc's FST (file system table: each file's offset on the
// disc and its length), which it reads from the disc like any other data - at boot, and again
// when the disc changes. A replaced file's FST entry is rewritten as the FST is read: its offset
// moves past the end of the disc (from Overlay::base, where the disc has no data) and its length becomes
// the replacement's, and reads there are served from the mod's file. The rest of the disc is read
// as it is. So the game, the SDK's DVD library and the port's fast loading all see one disc with
// the mods' files in it, of any size. With both discs as one (src/common/disc_merge.h) the mods' stage.dat
// and demo.dat are in that already (fileOfMods): the discs have files of their own there.
#include "file_mods.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>

#include "../common/disc_image.h"
#include "mods.h"
#include "runtime.h"
#include "settings.h"

namespace rt::filemods {
namespace {

namespace fs = std::filesystem;

constexpr u64 kVirtualBase = 0x60000000ull;  // 1.5 GiB: past the end of any GameCube disc (1.36 GiB); both as one end later
constexpr u32 kAlign = 0x8000;

struct ModFolder {
    std::string name;
    fs::path root;  // where the disc's layout starts (the folder, or its files/)
    bool on = true;
    // lower-case disc path -> the file
    std::map<std::string, fs::path> files;
    unsigned long long bytes = 0;
};

struct Replaced {
    u64 voff = 0;  // where it is on the virtual disc
    u64 size = 0;
    fs::path file;
    std::string path;  // as on the disc
    int mod = 0;
};

struct Overlay {
    const disc::Image* img = nullptr;  // the image it was built for
    u64 imgSize = 0;
    u64 base = kVirtualBase;          // where the mods' files start
    bool built = false;
    u32 fstOff = 0;
    std::vector<u8> fst;              // the FST as the game gets it
    std::vector<Replaced> files;      // by voff
    std::map<std::string, size_t> byPath;  // lower-case path -> files index
};

std::mutex s_mutex;  // the list (menu) against the drive's reads
std::vector<ModFolder> s_mods;
Overlay s_overlay[2];
bool s_started = false, s_changed = false;
std::vector<size_t> s_replacing;  // per mod: files replaced on the disc last built

// open replacement files (the drive reads one file in many pieces)
struct Open {
    fs::path path;
    std::ifstream in;
    u64 used = 0;
};
std::vector<std::unique_ptr<Open>> s_open;
u64 s_useClock = 0;

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string u8str(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
fs::path pathOf(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
u32 be32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }
void put32(u8* p, u32 v) { p[0] = u8(v >> 24), p[1] = u8(v >> 16), p[2] = u8(v >> 8), p[3] = u8(v); }

std::vector<std::string> offList() {
    std::vector<std::string> out;
    const std::string& s = settings::get().modsOff;
    size_t a = 0;
    while (a <= s.size()) {
        const size_t b = s.find('|', a);
        const std::string n = s.substr(a, b == std::string::npos ? std::string::npos : b - a);
        if (!n.empty()) out.push_back(n);
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return out;
}

void scan() {
    s_mods.clear();
    const fs::path dir = pathOf(modsDir());
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return;
    const auto off = offList();
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (!e.is_directory(ec)) continue;
        ModFolder m;
        m.name = u8str(e.path().filename());
        if (m.name.empty() || m.name[0] == '.') continue;
        m.on = std::find(off.begin(), off.end(), m.name) == off.end();
        m.root = e.path();
        if (fs::is_directory(m.root / "files", ec)) m.root /= "files";  // (an extracted disc's layout)
        for (auto it = fs::recursive_directory_iterator(m.root, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            const std::string rel = lower(u8str(fs::relative(it->path(), m.root, ec).generic_u8string()));
            if (rel.empty()) continue;
            m.files[rel] = it->path();
            m.bytes += it->file_size(ec);
        }
        s_mods.push_back(std::move(m));
    }
    std::sort(s_mods.begin(), s_mods.end(), [](const ModFolder& a, const ModFolder& b) { return lower(a.name) < lower(b.name); });
    s_replacing.assign(s_mods.size(), 0);
}

bool anyOn() {
    for (const auto& m : s_mods)
        if (m.on && !m.files.empty()) return true;
    return false;
}

// the disc's FST with the mods' files in it (the drive's lock is held)
void build(Overlay& o, disc::Image& img, int number) {
    std::lock_guard lk(s_mutex);
    o = {};
    o.img = &img;
    o.imgSize = img.size();
    o.base = std::max(kVirtualBase, (o.imgSize + kAlign - 1) / kAlign * kAlign);
    o.built = true;
    if (!anyOn()) return;
    u8 hdr[0x440];
    if (!img.read(0, hdr, sizeof hdr)) return;
    o.fstOff = be32(hdr + 0x424);
    const u32 fstSize = be32(hdr + 0x428);
    if (fstSize < 12 || fstSize > 0x200000) return;
    o.fst.resize(fstSize);
    if (!img.read(o.fstOff, o.fst.data(), fstSize)) {
        o.fst.clear();
        return;
    }
    // the disc's files: lower-case path -> entry
    std::vector<u8>& fst = o.fst;
    const u32 n = be32(&fst[8]);
    if (u64(n) * 12 > fst.size()) {
        o.fst.clear();
        return;
    }
    const char* names = reinterpret_cast<const char*>(&fst[n * 12]);
    const size_t namesLen = fst.size() - n * 12;
    std::map<std::string, u32> entries;
    std::map<u32, std::string> paths;
    std::vector<std::pair<std::string, u32>> dirs{{"", n}};
    for (u32 i = 1; i < n; i++) {
        while (dirs.size() > 1 && i >= dirs.back().second) dirs.pop_back();
        const u8* e = &fst[i * 12];
        const u32 no = be32(e) & 0xFFFFFF;
        if (no >= namesLen) continue;
        const std::string name(names + no, strnlen(names + no, namesLen - no));
        const std::string path = dirs.back().first + name;
        if (e[0]) dirs.push_back({path + "/", be32(e + 8)});
        else entries[lower(path)] = i, paths[i] = path;
    }
    // each disc file the first mod (by name) has
    u64 voff = o.base;
    size_t joined = 0;
    std::set<std::string> taken;
    size_t left = 0;
    std::vector<std::string> leftNames;
    std::vector<size_t> perMod(s_mods.size(), 0);
    for (size_t k = 0; k < s_mods.size(); k++) {
        const ModFolder& m = s_mods[k];
        if (!m.on) continue;
        for (const auto& [rel, file] : m.files) {
            const auto it = entries.find(rel);
            if (it == entries.end()) {
                left++;
                if (leftNames.size() < 4) leftNames.push_back(m.name + "/" + rel);
                continue;
            }
            if (o.byPath.count(rel)) {
                logf("mods", "%s in %s is also in %s: %s's is used", rel.c_str(), m.name.c_str(),
                     s_mods[o.files[o.byPath[rel]].mod].name.c_str(), s_mods[o.files[o.byPath[rel]].mod].name.c_str());
                continue;
            }
            if (img.both() && (rel == "stage.dat" || rel == "demo.dat")) {
                if (!taken.insert(rel).second) logf("mods", "%s in %s is also in another mod, whose file is used", rel.c_str(), m.name.c_str());
                else joined++, perMod[k]++;
                continue;
            }
            std::error_code ec;
            const u64 size = fs::file_size(file, ec);
            if (ec || size > 0xFFFFFFFFull || voff + size > 0xFFFFFFFFull) {
                logf("mods", "%s in %s cannot be used (%s)", rel.c_str(), m.name.c_str(), ec ? ec.message().c_str() : "too big");
                continue;
            }
            u8* e = &fst[it->second * 12];
            put32(e + 4, u32(voff));
            put32(e + 8, u32(size));
            o.byPath[rel] = o.files.size();
            o.files.push_back({voff, size, file, paths[it->second], int(k)});
            perMod[k]++;
            voff += (size + kAlign - 1) / kAlign * kAlign;
        }
    }
    std::string per;
    for (size_t k = 0; k < s_mods.size(); k++)
        if (perMod[k]) per += (per.empty() ? "" : ", ") + s_mods[k].name + " " + std::to_string(perMod[k]);
    const std::string disc = img.both() ? std::string("both discs") : "disc " + std::to_string(number + 1);
    logf("mods", "%s: %zu files replaced by mods%s%s%s", disc.c_str(), o.files.size() + joined, per.empty() ? "" : " (",
         per.c_str(), per.empty() ? "" : ")");
    if (left) {
        std::string l;
        for (const auto& s : leftNames) l += (l.empty() ? "" : ", ") + s;
        logf("mods", "%s: %zu files in mods are not there and were left out (%s%s)", disc.c_str(), left, l.c_str(),
             left > leftNames.size() ? ", ..." : "");
    }
    s_replacing = perMod;
}

bool readReplaced(const Replaced& r, u64 at, u8* dst, u32 len) {
    Open* o = nullptr;
    for (auto& p : s_open)
        if (p->path == r.file) o = p.get();
    if (!o) {
        if (s_open.size() >= 8) {
            auto oldest = std::min_element(s_open.begin(), s_open.end(), [](auto& a, auto& b) { return a->used < b->used; });
            s_open.erase(oldest);
        }
        auto n = std::make_unique<Open>();
        n->path = r.file;
        n->in.open(r.file, std::ios::binary);
        if (!n->in) {
            logf("mods", "cannot open %s", u8str(r.file).c_str());
            return false;
        }
        o = n.get();
        s_open.push_back(std::move(n));
    }
    o->used = ++s_useClock;
    o->in.clear();
    o->in.seekg(std::streamoff(at));
    o->in.read(reinterpret_cast<char*>(dst), len);
    const std::streamsize got = o->in.gcount();
    if (got < std::streamsize(len)) memset(dst + got, 0, len - size_t(got));
    return got == std::streamsize(len);
}

}  // namespace

std::string modsDir() {
    if (const char* d = getenv("R2_MODS_DIR"); d && *d) {  // (tests)
        std::string s = d;
        if (s.back() != '/' && s.back() != '\\') s += '/';
        return s;
    }
    const std::string u = mods::userDir();
    return u.empty() ? std::string() : u + "mods/";
}

void init() {
    std::lock_guard lk(s_mutex);
    scan();
    if (s_mods.empty()) return;
    std::string l;
    for (const auto& m : s_mods)
        l += (l.empty() ? "" : ", ") + m.name + " (" + (m.on ? "on, " : "off, ") + std::to_string(m.files.size()) + " files)";
    logf("mods", "file mods in %s: %s", modsDir().c_str(), l.c_str());
}

std::vector<Mod> list() {
    std::lock_guard lk(s_mutex);
    std::vector<Mod> out;
    for (size_t k = 0; k < s_mods.size(); k++) {
        Mod m;
        m.name = s_mods[k].name;
        m.on = s_mods[k].on;
        m.files = s_mods[k].files.size();
        m.replacing = k < s_replacing.size() ? s_replacing[k] : 0;
        m.bytes = s_mods[k].bytes;
        out.push_back(m);
    }
    return out;
}

void setOn(const std::string& name, bool on) {
    {
        std::lock_guard lk(s_mutex);
        for (auto& m : s_mods)
            if (m.name == name) m.on = on;
        std::string off;
        for (const auto& m : s_mods)
            if (!m.on) off += (off.empty() ? "" : "|") + m.name;
        settings::get().modsOff = off;
    }
    settings::save();
    logf("mods", "file mod %s switched %s%s", name.c_str(), on ? "on" : "off", s_started ? " (from the next start)" : "");
    if (s_started) s_changed = true;
    else s_overlay[0].built = s_overlay[1].built = false;  // (the launcher: the game reads the disc after this)
}

bool changedSinceStart() { return s_changed; }

void refresh() {
    static u64 last = 0;
    const u64 now = tbNow();
    if (s_started || (last && now - last < 2 * kTbClock)) return;
    last = now;
    std::lock_guard lk(s_mutex);
    auto signature = [] {
        std::string sig;
        for (const auto& m : s_mods) sig += m.name + "/" + std::to_string(m.files.size()) + "/" + std::to_string(m.bytes) + ";";
        return sig;
    };
    const std::string before = signature();
    scan();
    if (signature() != before) s_overlay[0].built = s_overlay[1].built = false;
}
void gameStarted() { s_started = true; }

bool read(disc::Image& img, int number, u64 off, void* dst, u32 len) {
    Overlay& o = s_overlay[number & 1];
    if (!o.built || o.img != &img || o.imgSize != img.size()) build(o, img, number);
    if (o.files.empty()) return img.read(off, dst, len);
    u8* d = static_cast<u8*>(dst);
    const u64 end = off + len;
    bool ok = true;
    while (off < end) {
        u32 n;
        if (off >= o.base) {
            // the replaced file there (by offset), or zeros up to the next one
            auto it = std::upper_bound(o.files.begin(), o.files.end(), off, [](u64 a, const Replaced& r) { return a < r.voff; });
            const Replaced* r = it == o.files.begin() ? nullptr : &*(it - 1);
            if (r && off < r->voff + r->size) {
                n = u32(std::min<u64>(end, r->voff + r->size) - off);
                ok &= readReplaced(*r, off - r->voff, d, n);
            } else {
                const u64 next = it == o.files.end() ? end : std::min<u64>(end, it->voff);
                n = u32(next - off);
                memset(d, 0, n);
            }
        } else if (off >= o.fstOff && off < o.fstOff + o.fst.size()) {
            n = u32(std::min<u64>(end, o.fstOff + o.fst.size()) - off);
            memcpy(d, o.fst.data() + (off - o.fstOff), n);
        } else {
            u64 stop = std::min<u64>(end, o.base);
            if (off < o.fstOff) stop = std::min<u64>(stop, o.fstOff);
            n = u32(stop - off);
            ok &= img.read(off, d, n);
        }
        off += n;
        d += n;
    }
    return ok;
}

std::string fileOfMods(const std::string& path) {
    std::lock_guard lk(s_mutex);
    for (const ModFolder& m : s_mods)
        if (m.on)
            if (const auto it = m.files.find(lower(path)); it != m.files.end()) return u8str(it->second);
    return {};
}

bool replacement(int number, const std::string& path, std::string& out) {
    Overlay& o = s_overlay[number & 1];
    if (!o.built) return false;
    std::string p = lower(path);
    while (!p.empty() && p[0] == '/') p.erase(0, 1);
    const auto it = o.byPath.find(p);
    if (it == o.byPath.end()) return false;
    const Replaced& r = o.files[it->second];
    out.resize(size_t(r.size));
    return readReplaced(r, 0, reinterpret_cast<u8*>(out.data()), u32(r.size));
}

}  // namespace rt::filemods
