// Game code that differs from what this build recompiled (see code_patch.h).
//
// The build records each function's code (gen/table.cpp g_funcRange: its first and last word and
// an FNV-1a 64 of the words between, as the recompiler linked them). Here the code the disc holds
// is rebuilt the same way - main.dol's text sections, and each module linked with the relocations
// the game's OSLink applies (src/common/rel_link.h), at the addresses the game gave it - and
// compared:
//  - at boot, when the disc's main.dol or modules are not the files the build was made from (a
//    patched image): every function whose words differ is marked;
//  - while mods run codes (or R2_CODE_SCAN=1): guest memory against the disc's code, a slice of
//    4 KiB chunks every retrace (MEM1 directly; the module's virtual memory only for pages in
//    memory - the game's pager never runs for it), and at once where the codes engine writes
//    into code or the game invalidates instruction cache lines (icbi), which code-installing mods
//    do after patching. A word that differs marks the functions containing it.
// A marked function (g_fnFlags kFnChanged) runs in the interpreter from its entry, fetching the
// code in guest memory: the mod's version, or the original again after the game's pager reloaded
// a clean page (the same result as the recompiled code, only slower). Marks stay until the next
// boot. Calls out of interpreted code go to recompiled functions (or interpreted ones, if those
// are marked too); returns go back to the recompiled caller. Where a small function was expanded at
// a call (src/recompiler/flow.cpp), its flag is tested first: marked, it is called after all.
//
// Functions from the decompilation have numbers, texts and tables in their own code that the game's
// function reads from its data. The build lists them (g_decompCopies): where the disc or a mod has
// something else there, the functions that use it are marked, too, and read it as the game does.
#include "code_patch.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>

#include "../common/rel_link.h"
#include "runtime.h"
#include "table.h"

namespace rt {
void interpretFunction(Ctx& c, u32 addr);  // interp.cpp
bool g_codeWatch = false;                  // icbi checks the line (cpu.cpp, interp.cpp)
}  // namespace rt

namespace rt::codepatch {
namespace {

struct Range {
    u32 lo = 0, hi = 0;
    std::vector<u8> code;  // as on the disc (a module linked where the game put it)
    bool vm = false;
    u32 module = 0;        // a module's address (0: main.dol)
    bool live = false;     // in guest memory: main.dol from boot, a module once the game linked it
};
struct Chunk {
    u32 range, lo, hi;  // within one 4 KiB page
    u64 seen;           // FNV of the content last looked at when it differed (0: as on the disc)
};

std::vector<Range> s_ranges;
struct Data {
    u32 lo = 0, module = 0;
    std::vector<u8> bytes;  // initialized data as on the disc
};
std::vector<Data> s_data;
size_t s_copyPos = 0;
// code the game changes itself, left out of the comparison: the SDK's VM library writes the
// pager's addresses into its DSI / ISI stubs at boot (VMInstallVectors); the port takes page
// faults natively (vm.cpp), so the stubs never run
std::vector<std::pair<u32, u32>> s_ignore;
std::vector<u32> s_linked;  // modules the game has linked this boot (their code is in memory)

std::vector<Chunk> s_chunks;
bool s_imageTried = false, s_imageOk = false;
u32 s_moduleBss = 0;  // the bss the modules are linked for (0: the build's)
std::atomic<bool> s_watchWanted{false};
bool s_watch = false;
bool s_forced = false;
std::vector<u32> s_byLo;     // function indices by the start of their code
std::vector<u32> s_calls;    // per function: calls interpreted since the last report
std::vector<u32> s_changed;  // the marked functions
u32 s_byMods = 0, s_onDisc = 0, s_logged = 0;
size_t s_scanPos = 0;
u64 s_retraces = 0, s_lastReport = 0;
int s_depth = 0;
u64 s_outer = 0, s_ticks = 0;  // outermost interpreted calls; sampled time in them (x16)

constexpr size_t kChunksPerRetrace = 96;    // ~384 KiB compared per retrace
constexpr size_t kCopiesPerRetrace = 1024;  // constants compared per retrace
constexpr u32 kLogMax = 100;                // lines about single functions
constexpr u64 kReportRetraces = 1800;       // 30 s

u32 be32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }
u64 fnv(const u8* p, size_t n, u64 h = 0xCBF29CE484222325ull) {
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
}

void buildIndex() {
    if (!s_byLo.empty()) return;
    s_byLo.resize(g_funcCount);
    for (u32 i = 0; i < g_funcCount; i++) s_byLo[i] = i;
    std::sort(s_byLo.begin(), s_byLo.end(), [](u32 a, u32 b) { return g_funcRange[a].lo < g_funcRange[b].lo; });
    s_calls.assign(g_funcCount, 0);
}

// every function whose code contains addr
template <class F>
void functionsAt(u32 addr, F&& f) {
    buildIndex();
    auto it = std::upper_bound(s_byLo.begin(), s_byLo.end(), addr, [](u32 a, u32 i) { return a < g_funcRange[i].lo; });
    for (int n = 0; it != s_byLo.begin() && n < 16; n++) {
        --it;
        const FuncRange& r = g_funcRange[*it];
        if (addr >= r.lo && addr < r.hi) f(*it);
    }
}

void mark(u32 i, bool byMod, u32 where, bool data = false) {
    if (g_fnFlags[i] & kFnChanged) return;
    for (const auto& [lo, hi] : s_ignore)
        if (g_funcTable[i].addr >= lo && g_funcTable[i].addr < hi) return;  // (code that never runs here)
    g_fnFlags[i] |= kFnChanged;
    s_changed.push_back(i);
    (byMod ? s_byMods : s_onDisc)++;
    if (s_logged < kLogMax) {
        s_logged++;
        if (data)
            logf("mods", "%s a constant of the game at %08X, which %s uses: that function runs in the interpreter%s",
                 byMod ? "a mod changed" : "the disc has another value for", where, describeAddr(g_funcTable[i].addr).c_str(),
                 byMod ? " from now on" : "");
        else if (byMod)
            logf("mods", "a mod changed the game's code at %08X, in %s: that function runs in the interpreter from now on", where,
                 describeAddr(g_funcTable[i].addr).c_str());
        else
            logf("mods", "the disc's code differs from this build's in %s: that function runs in the interpreter",
                 describeAddr(g_funcTable[i].addr).c_str());
        if (s_logged == kLogMax) logf("mods", "(no more lines about single functions; the count is in the [mods] summary lines)");
    }
}

#ifdef R2_DECOMP
bool haveCopies() { return g_decompCopyCount && !memcmp(regionId(), "GGSEA4", 6); }  // (only that release is decompiled)

// what is in guest memory now (false: not there, or not all of it: a page the game's pager has put away)
bool guestBytes(u32 a, u32 n, std::vector<u8>& out) {
    out.resize(n);
    for (u32 k = 0; k < n;) {
        const u32 len = std::min(n - k, 0x1000 - ((a + k) & 0xFFF));
        const u8* p = isVm(a + k) ? (s_linked.empty() ? nullptr : vmPeek(a + k, false)) : isMem1(a + k) ? hp(a + k) : nullptr;
        if (!p) return false;
        memcpy(out.data() + k, p, len);
        k += len;
    }
    return true;
}

void checkCopy(const DecompCopy& c, const u8* now, bool byMod) {
    u32 h = 0x811C9DC5u;
    for (u32 k = 0; k < c.size; k++) h = (h ^ now[k]) * 0x01000193u;
    if (h == c.hash) return;
    for (u32 k = 0; k < c.users; k++) mark(g_decompCopyUsers[c.first + k], byMod, c.addr, true);
}

// constants [first, last) of the list, as they are in guest memory
void checkCopies(size_t first, size_t last) {
    static std::vector<u8> now;
    for (size_t k = first; k < last && k < g_decompCopyCount; k++)
        if (guestBytes(g_decompCopies[k].addr, g_decompCopies[k].size, now)) checkCopy(g_decompCopies[k], now.data(), true);
}

// the list's first constant that ends after a
size_t copyAt(u32 a) {
    const DecompCopy* end = g_decompCopies + g_decompCopyCount;
    return size_t(std::partition_point(g_decompCopies, end, [&](const DecompCopy& c) { return c.addr + c.size <= a; }) - g_decompCopies);
}

// the disc's constants against the build's
void compareCopies() {
    if (!haveCopies()) return;
    const u32 before = u32(s_changed.size());
    for (u32 k = 0; k < g_decompCopyCount; k++) {
        const DecompCopy& c = g_decompCopies[k];
        for (const Data& d : s_data)
            if (c.addr >= d.lo && c.addr + c.size <= d.lo + d.bytes.size()) checkCopy(c, d.bytes.data() + (c.addr - d.lo), false);
    }
    if (s_changed.size() != before) logf("mods", "%u more functions use constants the disc has other values for", u32(s_changed.size()) - before);
}
#else
bool haveCopies() { return false; }
void checkCopies(size_t, size_t) {}
void compareCopies() {}
constexpr u32 g_decompCopyCount = 0;
#endif

const Range* rangeAt(u32 a) {
    for (const auto& r : s_ranges)
        if (a >= r.lo && a < r.hi) return &r;
    return nullptr;
}

void setLive(u32 module) {
    if (std::find(s_linked.begin(), s_linked.end(), module) == s_linked.end()) s_linked.push_back(module);
    for (auto& r : s_ranges)
        if (r.module == module) r.live = true;
}

// the disc's code of function i, hashed as the build hashed its own (false: not all there)
bool discHash(u32 i, u64& h) {
    const FuncRange& f = g_funcRange[i];
    const Range* r = rangeAt(f.lo);
    if (!r || f.hi > r->hi) return false;
    h = fnv(r->code.data() + (f.lo - r->lo), f.hi - f.lo);
    return true;
}

bool addModule(const RelModule& m, u32 bss) {
    std::string data, err;
    if (!discReadFileData(m.path, data, err)) {
        logf("mods", "cannot read %s to check the game's code: %s", m.path, err.c_str());
        return false;
    }
    std::vector<u8> file(data.begin(), data.end());
    rel::Linked linked;
    if (!rel::link(file, m.addr, bss, linked, err, m.path)) {
        logf("mods", "cannot link %s to check the game's code: %s", m.path, err.c_str());
        return false;
    }
    for (const auto& s : linked.sections) {
        if (!s.fileOff) continue;
        if (!s.exec) {
            s_data.push_back({s.addr, m.addr, {file.begin() + s.fileOff, file.begin() + s.fileOff + s.size}});
            continue;
        }
        Range r;
        r.lo = s.addr;
        r.hi = s.addr + s.size;
        r.code.assign(file.begin() + s.fileOff, file.begin() + s.fileOff + s.size);
        r.vm = isVm(s.addr);
        r.module = m.addr;
        r.live = std::find(s_linked.begin(), s_linked.end(), m.addr) != s_linked.end();
        s_ranges.push_back(std::move(r));
    }
    return true;
}

void buildChunks() {
    s_chunks.clear();
    for (u32 k = 0; k < s_ranges.size(); k++)
        for (u32 a = s_ranges[k].lo; a < s_ranges[k].hi;) {
            const u32 end = std::min(s_ranges[k].hi, (a & ~0xFFFu) + 0x1000);
            s_chunks.push_back({k, a, end, 0});
            a = end;
        }
    s_scanPos = 0;
}

bool buildImage() {
    if (s_imageTried) return s_imageOk;
    s_imageTried = true;
    const u64 t0 = tbNow();
    s_ranges.clear();
    s_data.clear();
    std::string dol, err;
    if (!discReadDolData(dol, err) || dol.size() < 0x100) {
        logf("mods", "cannot read main.dol to check the game's code: %s", err.c_str());
        return false;
    }
    const u8* d = reinterpret_cast<const u8*>(dol.data());
    for (int i = 0; i < 18; i++) {  // 7 text sections, 11 of data
        const u32 off = be32(d + i * 4), addr = be32(d + 0x48 + i * 4), size = be32(d + 0x90 + i * 4);
        if (!size || u64(off) + size > dol.size()) continue;
        if (i >= 7) {
            s_data.push_back({addr, 0, {d + off, d + off + size}});
            continue;
        }
        Range r;
        r.lo = addr;
        r.hi = addr + size;
        r.code.assign(d + off, d + off + size);
        r.live = true;
        s_ranges.push_back(std::move(r));
    }
    for (const RelModule* m = g_relModules; m->path; m++)
        if (!addModule(*m, s_moduleBss ? s_moduleBss : m->bss)) return false;
    buildChunks();
    s_imageOk = true;
    size_t bytes = 0;
    for (const auto& r : s_ranges) bytes += r.code.size();
    logf("mods", "the disc's game code read for comparison: %zu ranges, %zu KiB, %.0f ms", s_ranges.size(), bytes >> 10,
         double(tbNow() - t0) * 1000.0 / double(kTbClock));
    return true;
}

// the disc's code against the build's, function by function (onlyModules: the code in virtual
// memory, after a module was linked for another bss)
void compareWithBuild(bool onlyModules) {
    u32 differ = 0, missing = 0;
    for (u32 i = 0; i < g_funcCount; i++) {
        const u32 lo = g_funcRange[i].lo;
        if (onlyModules && !isVm(lo)) continue;
        u64 h;
        if (!discHash(i, h)) {
            missing++;
            mark(i, false, lo);
        } else if (h != g_funcRange[i].hash) {
            differ++;
            mark(i, false, lo);
        }
    }
    logf("mods", "the disc's game code%s: %u of this build's functions differ, %u are not in it", onlyModules ? " (modules)" : "",
         differ, missing);
    compareCopies();
    if (differ + missing > 2000)
        logf("mods", "warning: that much of the game runs in the interpreter, which is much slower than the recompiled code");
}

// guest memory [lo, hi) against the disc's code: differing words mark their functions
void checkWords(u32 lo, u32 hi) {
    lo &= ~3u;
    for (u32 a = lo; a < hi;) {
        const Range* r = rangeAt(a);
        if (!r || !r->live) {
            a = r ? r->hi : (a & ~0xFFFu) + 0x1000;
            continue;
        }
        const u32 end = std::min({hi, r->hi, (a & ~0xFFFu) + 0x1000});
        const u8* host = r->vm ? vmPeek(a, false) : (isMem1(a) ? hp(a) : nullptr);
        if (host)
            for (u32 x = a; x < end; x += 4) {
                if (!memcmp(host + (x - a), r->code.data() + (x - r->lo), 4)) continue;
                bool ignored = false;
                for (const auto& [lo2, hi2] : s_ignore) ignored |= x >= lo2 && x < hi2;
                if (!ignored) functionsAt(x, [&](u32 i) { mark(i, true, x); });
            }
        a = end;
    }
}

void report() {
    u64 total = 0;
    std::vector<std::pair<u32, u32>> top;
    for (u32 i : s_changed)
        if (s_calls[i]) {
            total += s_calls[i];
            top.push_back({s_calls[i], i});
        }
    if (!total) return;
    std::sort(top.rbegin(), top.rend());
    std::string list;
    for (size_t k = 0; k < top.size() && k < 4; k++) {
        if (k) list += ", ";
        char b[96];
        snprintf(b, sizeof b, "%08X x%u", g_funcTable[top[k].second].addr, top[k].first);
        list += b;
    }
    const double secs = double(s_retraces - s_lastReport) / 59.94;
    logf("mods", "the interpreter ran %llu calls of changed game code in %.0f s (about %.1f ms a frame): %s",
         (unsigned long long)total, secs, double(s_ticks) * 1000.0 / double(kTbClock) / (secs * 59.94), list.c_str());
    for (u32 i : s_changed) s_calls[i] = 0;
    s_ticks = 0;
}

// R2_INTERPRET=<lo>-<hi>[,...] (tests): the functions there run in the interpreter, from the game's own code. A wrong
// one among the converted functions is found by halving the range.
void markForTest() {
    static const char* spec = getenv("R2_INTERPRET");
    if (!spec) return;
    u32 n = 0;
    for (const char* s = spec; *s;) {
        char* end;
        const u32 lo = u32(strtoul(s, &end, 16)), hi = *end == '-' ? u32(strtoul(end + 1, &end, 16)) : lo + 4;
        for (u32 i = 0; i < g_funcCount; i++) {
            const u32 a = g_funcTable[i].addr;
            if (a < lo || a >= hi || (g_fnFlags[i] & kFnChanged)) continue;
            g_fnFlags[i] |= kFnChanged;
            s_changed.push_back(i);
            n++;
        }
        if (end == s) break;
        s = *end ? end + 1 : end;
    }
    if (n) logf("mods", "test: %u functions run in the interpreter (R2_INTERPRET=%s)", n, spec);
}
}  // namespace

void boot(bool discMatchesBuild) {
    for (u32 i : s_changed) g_fnFlags[i] &= u8(~kFnChanged);
    s_changed.clear();
    s_byMods = s_onDisc = s_logged = 0;
    s_imageTried = s_imageOk = false;
    s_moduleBss = 0;
    s_linked.clear();
    s_forced = envFlag("R2_CODE_SCAN");
    buildIndex();
    s_ignore.clear();
    if (const u32 dsi = gameSym("VMDsiVector"), isi = gameSym("VMIsiVector"), handler = gameSym("VMDsiHandler");
        dsi && isi && handler > dsi) {
        s_ignore.push_back({dsi, handler});
        s_ignore.push_back({isi, isi + (handler - dsi)});
    }
    if (!discMatchesBuild && buildImage()) compareWithBuild(false);
    if ((s_watchWanted || s_forced) && !s_imageTried) buildImage();
}

void moduleLinked(u32 module, u32 bss) {
    setLive(module);
    markForTest();
    for (const RelModule* m = g_relModules; m->path; m++) {
        if (m->addr != module) continue;
        const bool sameBss = m->bss == bss;
        if (sameBss && (!s_imageTried || !s_imageOk)) return;  // (checked at boot if the disc differs)
        if (!sameBss) {
            logf("mods", "the module at %08X got its bss at %08X, but this build linked it for %08X: its functions that "
                         "use the bss run in the interpreter",
                 module, bss, m->bss);
            s_moduleBss = bss;
            if (!s_imageTried) {
                if (!buildImage()) return;
            } else {
                s_ranges.erase(std::remove_if(s_ranges.begin(), s_ranges.end(), [&](const Range& r) { return r.module == module; }),
                               s_ranges.end());
                s_data.erase(std::remove_if(s_data.begin(), s_data.end(), [&](const Data& r) { return r.module == module; }), s_data.end());
                if (!addModule(*m, bss)) return;
                buildChunks();
            }
            compareWithBuild(true);
        }
    }
}

void setWatching(bool on) { s_watchWanted = on; }

bool moduleLive() { return !s_linked.empty(); }

void stateLoaded() {
    for (const RelModule* m = g_relModules; m->path; m++) setLive(m->addr);  // (a state of a game in progress)
    for (auto& ch : s_chunks) ch.seen = 0;
}

void retrace() {
    s_retraces++;
    const bool want = s_watchWanted || s_forced;
    if (want != s_watch) {
        s_watch = want;
        if (s_watch) logf("mods", "comparing the game's code in memory with the disc's (mods may change it)");
    }
    if (s_watch && !s_imageTried) buildImage();
    g_codeWatch = s_watch && s_imageOk;
    if (g_codeWatch && !s_chunks.empty()) {
        for (size_t n = 0; n < kChunksPerRetrace && n < s_chunks.size(); n++) {
            Chunk& ch = s_chunks[s_scanPos];
            s_scanPos = (s_scanPos + 1) % s_chunks.size();
            const Range& r = s_ranges[ch.range];
            if (!r.live) continue;
            const u8* host = r.vm ? vmPeek(ch.lo, false) : (isMem1(ch.lo) ? hp(ch.lo) : nullptr);
            if (!host) continue;
            const u8* orig = r.code.data() + (ch.lo - r.lo);
            const u32 len = ch.hi - ch.lo;
            if (!memcmp(host, orig, len)) {
                ch.seen = 0;
                continue;
            }
            const u64 h = fnv(host, len);
            if (h == ch.seen) continue;  // (looked at already)
            ch.seen = h;
            checkWords(ch.lo, ch.hi);
        }
        if (haveCopies()) {
            checkCopies(s_copyPos, s_copyPos + kCopiesPerRetrace);
            s_copyPos = s_copyPos + kCopiesPerRetrace < g_decompCopyCount ? s_copyPos + kCopiesPerRetrace : 0;
        }
    }
    if (s_retraces - s_lastReport >= kReportRetraces) {
        if (!s_changed.empty()) report();
        s_lastReport = s_retraces;
    }
}

void checkNow() {
    s_watch = s_watchWanted || s_forced;
    if (!s_watch) return;
    if (!s_imageTried) buildImage();
    g_codeWatch = s_imageOk;
    if (!s_imageOk) return;
    for (const auto& r : s_ranges)
        if (r.live) checkWords(r.lo, r.hi);
    if (haveCopies()) checkCopies(0, g_decompCopyCount);
}

void touched(u32 addr, u32 len) {
    if (!g_codeWatch) return;
    checkWords(addr, addr + len);
#ifdef R2_DECOMP
    if (haveCopies())
        for (size_t k = copyAt(addr); k < g_decompCopyCount && g_decompCopies[k].addr < addr + len; k++) checkCopies(k, k + 1);
#endif
}

bool runChanged(Ctx& c, u32 addr, u32 index) {
    s_calls[index]++;
    if (s_depth == 0 && (++s_outer & 15) == 0) {  // the time of one call in 16, outermost only
        const u64 t0 = tbNow();
        s_depth++;
        interpretFunction(c, addr);
        s_depth--;
        s_ticks += (tbNow() - t0) * 16;
    } else {
        s_depth++;
        interpretFunction(c, addr);
        s_depth--;
    }
    return true;
}

std::string summary() {
    if (s_changed.empty()) return {};
    std::string s = std::to_string(s_changed.size()) + (s_changed.size() == 1 ? " function" : " functions") + " of the game's code changed (";
    if (s_byMods) s += std::to_string(s_byMods) + " by mods";
    if (s_byMods && s_onDisc) s += ", ";
    if (s_onDisc) s += std::to_string(s_onDisc) + " on the disc";
    return s + "): they run in the interpreter";
}

}  // namespace rt::codepatch
