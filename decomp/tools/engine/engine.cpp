// The test engine: runs GameCube code (the game's or ours) on a private 4 GiB address space, with undo, a list of what
// changed, coverage and stops at chosen addresses. The interpreter comes from Red Two (MIT, src/runtime/interp.cpp).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#ifdef _WIN32
#include <windows.h>
#define API extern "C" __declspec(dllexport)
static void* reserve(size_t n) { return VirtualAlloc(nullptr, n, MEM_RESERVE, PAGE_NOACCESS); }
static bool commit(void* p, size_t n) { return VirtualAlloc(p, n, MEM_COMMIT, PAGE_READWRITE) != nullptr; }
static void release(void* p, size_t) { VirtualFree(p, 0, MEM_RELEASE); }
#else
#include <sys/mman.h>
#define API extern "C" __attribute__((visibility("default")))
static void* reserve(size_t n) {
    void* p = mmap(nullptr, n, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
}
static bool commit(void* p, size_t n) { return mprotect(p, (n + 0x3FFF) & ~size_t(0x3FFF), PROT_READ | PROT_WRITE) == 0; }
static void release(void* p, size_t n) { munmap(p, n); }
#endif

namespace {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s8 = int8_t;
using s16 = int16_t;
using s32 = int32_t;
using s64 = int64_t;


enum Status { DONE, STOPPED, BAD_ADDRESS, BAD_CODE, TOO_LONG };
constexpr u32 kPage = 0x1000;
u8* g_base;
u8 g_ok[1 << 20];                    // committed pages
u8 g_flag[1 << 20];                  // pages holding stop addresses
u8* g_stopMap;                       // one bit per word
int g_status;
u32 g_bad;
struct Saved { u32 page; u8 data[kPage]; };
std::vector<Saved> g_saved[2];       // [0] pages the world was built on, [1] pages a run wrote
u8 g_isSaved[2][1 << 20];
int g_level;
u32 g_covLo, g_covHi;
std::vector<u8> g_cov, g_covMark;
u64 g_steps;
std::vector<u32> g_io;                // writes to the hardware registers, in order: address, size, value
inline void io(u32 a, u32 n, u32 v) { if (a >> 16 == 0xCC00) { g_io.push_back(a); g_io.push_back(n); g_io.push_back(v); } }

u32 fail(u32 a, int why) { if (!g_status) { g_status = why; g_bad = a; } return 0; }
inline bool ok(u32 a, u32 n) { return g_ok[a >> 12] && g_ok[(a + n - 1) >> 12]; }
void save(u32 page) {
    if (g_isSaved[g_level][page]) return;
    g_isSaved[g_level][page] = 1;
    g_saved[g_level].emplace_back();
    Saved& s = g_saved[g_level].back();
    s.page = page;
    memcpy(s.data, g_base + (u64(page) << 12), kPage);
}
constexpr u32 STACK = 0x74000000, STACK_SIZE = 0x40000;       // as in tools/bench.py
u8 g_set[STACK_SIZE];                 // the bytes of the stack that were written since engReset
inline void note(u32 a, u32 n) { for (; n; a++, n--) if (a - STACK < STACK_SIZE) g_set[a - STACK] = 1; }
inline void touch(u32 a, u32 n) { if (a - STACK < STACK_SIZE) note(a, n); save(a >> 12); if ((a & 0xFFF) + n > kPage) save((a + n - 1) >> 12); }
inline u32 rd8(u32 a) { return ok(a, 1) ? g_base[a] : fail(a, BAD_ADDRESS); }
inline u32 rd16(u32 a) { if (!ok(a, 2)) return fail(a, BAD_ADDRESS); u16 v; memcpy(&v, g_base + a, 2); return __builtin_bswap16(v); }
inline u32 rd32(u32 a) { if (!ok(a, 4)) return fail(a, BAD_ADDRESS); u32 v; memcpy(&v, g_base + a, 4); return __builtin_bswap32(v); }
inline u64 rd64(u32 a) { return (u64(rd32(a)) << 32) | rd32(a + 4); }
inline void wr8(u32 a, u32 v) { if (!ok(a, 1)) { fail(a, BAD_ADDRESS); return; } touch(a, 1); io(a, 1, v & 0xFF); g_base[a] = u8(v); }
inline void wr16(u32 a, u32 v) { if (!ok(a, 2)) { fail(a, BAD_ADDRESS); return; } touch(a, 2); io(a, 2, v & 0xFFFF); u16 s = __builtin_bswap16(u16(v)); memcpy(g_base + a, &s, 2); }
inline void wr32(u32 a, u32 v) { if (!ok(a, 4)) { fail(a, BAD_ADDRESS); return; } touch(a, 4); io(a, 4, v); v = __builtin_bswap32(v); memcpy(g_base + a, &v, 4); }
inline void wr64(u32 a, u64 v) { wr32(a, u32(v >> 32)); wr32(a + 4, u32(v)); }
// Byte-reversed forms (lwbrx & co): little-endian in guest memory.
inline u32 rd16r(u32 a) { return __builtin_bswap16(u16(rd16(a))); }
inline u32 rd32r(u32 a) { return __builtin_bswap32(rd32(a)); }
inline void wr16r(u32 a, u32 v) { wr16(a, __builtin_bswap16(u16(v))); }
inline void wr32r(u32 a, u32 v) { wr32(a, __builtin_bswap32(v)); }

inline u64 dbits(double d) { return __builtin_bit_cast(u64, d); }
inline double bdbl(u64 v) { return __builtin_bit_cast(double, v); }
inline u32 fbits(float f) { return __builtin_bit_cast(u32, f); }
inline float bflt(u32 v) { return __builtin_bit_cast(float, v); }

// Exact single->double conversion as the PowerPC load path does it (keeps SNaN payloads:
// compilers copy integer data through lfs/stfs).
inline double s2d(u32 x) {
    // Normal numbers and zeros: the hardware conversion is exact and gives the same bits (the
    // careful path below was ~20% of the game code's time on a Steam Deck: every lfs / psq_l).
    // NaNs (payloads kept, signaling ones not quieted), infinities and denormals take that path.
    const u32 e = x & 0x7F800000u;
    if (e != 0x7F800000u && (e != 0 || (x & 0x7FFFFFu) == 0)) [[likely]]
        return double(bflt(x));
    const u64 v = x;
    const u32 exp = (x >> 23) & 0xFF;
    const u32 frac = x & 0x7FFFFF;
    if (exp == 0 && frac != 0) {  // denormal single -> normal double
        u64 e = 1023 - 126;
        u64 f = frac;
        do {
            f <<= 1;
            e -= 1;
        } while ((f & 0x800000) == 0);
        return bdbl(((v & 0x80000000u) << 32) | (e << 52) | ((f & 0x7FFFFF) << 29));
    }
    const u64 y = (exp > 0 && exp < 255) ? u64(!(exp >> 7)) : u64(exp >> 7);
    const u64 z = (y << 61) | (y << 60) | (y << 59);
    return bdbl(((v & 0xC0000000u) << 32) | z | ((v & 0x3FFFFFFFu) << 29));
}
// Double->single as stfs stores it (no rounding; operands are already single-rounded).
inline u32 d2s(double d) {
    const u64 x = dbits(d);
    const u32 exp = u32(x >> 52) & 0x7FF;
    if (exp > 896 || (x & 0x7FFFFFFFFFFFFFFFull) == 0)
        return u32(((x >> 32) & 0xC0000000u) | ((x >> 29) & 0x3FFFFFFFu));
    if (exp >= 874) {
        u32 t = u32(0x80000000u | ((x & 0x000FFFFFFFFFFFFFull) >> 21));
        t >>= (905 - exp);
        t |= u32(x >> 32) & 0x80000000u;
        return t;
    }
    return u32(((x >> 32) & 0xC0000000u) | ((x >> 29) & 0x3FFFFFFFu));
}
inline double rsingle(double v) { return double(float(v)); }


struct Ctx {
    u32 r[32];
    double f[32];
    double ps1[32];
    u8 cr[8];  // each field: LT=8 GT=4 EQ=2 SO=1
    u32 lr, ctr;
    u32 so, ov, ca;  // XER bits
    u32 xerBytes;    // XER[25:31] (lswx/stswx byte count)
    u32 fpscr;
    u32 gqr[8];
    u32 msr;
    u32 srr0, srr1;
    u32 sprg[4];
    u32 dar, dsisr, hid0, hid1, hid2, wpar, dmaU, dmaL, l2cr, sdr1, ear;
    u32 resvAddr;  // lwarx reservation

    // --- condition register ---
    inline bool crbit(u32 b) const { return (cr[b >> 2] >> (3 - (b & 3))) & 1; }
    inline void setcrbit(u32 b, bool v) {
        const u8 m = u8(1u << (3 - (b & 3)));
        cr[b >> 2] = v ? u8(cr[b >> 2] | m) : u8(cr[b >> 2] & ~m);
    }
    inline void cmps(u32 f, s32 a, s32 b) { cr[f] = u8((a < b ? 8 : a > b ? 4 : 2) | so); }
    inline void cmpu(u32 f, u32 a, u32 b) { cr[f] = u8((a < b ? 8 : a > b ? 4 : 2) | so); }
    inline void rec(u32 v) { cmps(0, s32(v), 0); }
    inline u32 getcr() const {
        u32 v = 0;
        for (int i = 0; i < 8; i++) v |= u32(cr[i] & 15) << (28 - 4 * i);
        return v;
    }
    inline void mtcrf(u32 mask, u32 v) {
        for (int i = 0; i < 8; i++)
            if (mask & (0x80u >> i)) cr[i] = u8((v >> (28 - 4 * i)) & 15);
    }
    inline u32 getxer() const { return (so << 31) | (ov << 30) | (ca << 29) | xerBytes; }
    inline void setxer(u32 v) {
        so = v >> 31;
        ov = (v >> 30) & 1;
        ca = (v >> 29) & 1;
        xerBytes = v & 0x7F;
    }
    // floating compare: sets CR field f and FPSCR[FPCC]
    inline void fcmp(u32 f, double a, double b) {
        u8 v = (a != a || b != b) ? 1 : a < b ? 8 : a > b ? 4 : 2;
        cr[f] = v;
        fpscr = (fpscr & ~0xF000u) | (u32(v) << 12);
    }
    inline void setcr1() { cr[1] = u8(fpscr >> 28); }
};

// --- integer helpers --------------------------------------------------------------------
inline u32 rotl(u32 v, u32 n) { return __builtin_rotateleft32(v, n & 31); }
inline u32 addCarry(Ctx& c, u32 a, u32 b) {
    const u32 r = a + b;
    c.ca = r < a;
    return r;
}
inline u32 addeCarry(Ctx& c, u32 a, u32 b) {
    const u64 r = u64(a) + b + c.ca;
    c.ca = u32(r >> 32);
    return u32(r);
}
inline u32 divw(s32 a, s32 b) {
    if (b == 0 || (u32(a) == 0x80000000u && b == -1)) return a < 0 ? 0xFFFFFFFFu : 0;
    return u32(a / b);
}
inline u32 divwu(u32 a, u32 b) { return b ? a / b : 0; }
inline u32 sraw(Ctx& c, u32 s, u32 n) {
    n &= 0x3F;
    if (n >= 32) {
        c.ca = s >> 31;
        return s32(s) >> 31;
    }
    c.ca = (s >> 31) && n && (s & ((1u << n) - 1));
    return u32(s32(s) >> n);
}
inline u32 srawi(Ctx& c, u32 s, u32 n) {
    c.ca = (s >> 31) && n && (s & ((1u << n) - 1));
    return u32(s32(s) >> n);
}
inline u32 slw(u32 s, u32 n) { return (n & 0x20) ? 0 : s << (n & 31); }
inline u32 srw(u32 s, u32 n) { return (n & 0x20) ? 0 : s >> (n & 31); }
inline u32 cntlzw(u32 v) { return v ? __builtin_clz(v) : 32; }

inline double fsel(double a, double c, double b) { return a >= 0.0 ? c : b; }
inline double fabs_(double v) { return bdbl(dbits(v) & ~0x8000000000000000ull); }
inline double fnabs_(double v) { return bdbl(dbits(v) | 0x8000000000000000ull); }
inline double fneg_(double v) { return bdbl(dbits(v) ^ 0x8000000000000000ull); }
inline double fma_(double a, double b, double c) { return __builtin_fma(a, b, c); }

inline double ctiwBits(u32 v) { return bdbl(0xFFF8000000000000ull | v); }
// The chip only guesses these two. Much rougher here than there, so that a missing or an extra refining step shows.
double rough(double v) {
    unsigned long long u;
    __builtin_memcpy(&u, &v, 8);
    u &= ~((1ull << 51) - 1);
    __builtin_memcpy(&v, &u, 8);
    return v;
}
double fres(double v) { return rough(1.0 / v); }
double frsqrte(double v) { return rough(1.0 / std::sqrt(v)); }

u32 fctiw(Ctx& c, double v, bool truncate) {
    if (v != v) return 0x80000000u;
    double r;
    if (truncate) r = std::trunc(v);
    else {
        switch (c.fpscr & 3) {
        case 0: r = std::nearbyint(v); break;  // host default: round to nearest even
        case 1: r = std::trunc(v); break;
        case 2: r = std::ceil(v); break;
        default: r = std::floor(v); break;
        }
    }
    if (r >= 2147483648.0) return 0x7FFFFFFFu;
    if (r < -2147483648.0) return 0x80000000u;
    return u32(s32(r));
}

static inline s32 sext6(u32 v) { return (v & 0x20) ? s32(v | ~0x3Fu) : s32(v); }


struct Quant { float load[64], store[64]; Quant() { for (u32 i = 0; i < 64; i++) { load[i] = std::ldexp(1.0f, -sext6(i)); store[i] = std::ldexp(1.0f, sext6(i)); } } };
const Quant g_quant;
void psqLoadQ(Ctx& c, u32 fd, u32 a, bool w, u32 gqr) {
    const u32 type = (gqr >> 16) & 7;
    double p0, p1 = 1.0;
    const float scale = g_quant.load[(gqr >> 24) & 0x3F];
    switch (type) {
    case 4:
        p0 = float(rd8(a)) * scale;
        if (!w) p1 = float(rd8(a + 1)) * scale;
        break;
    case 5:
        p0 = float(rd16(a)) * scale;
        if (!w) p1 = float(rd16(a + 2)) * scale;
        break;
    case 6:
        p0 = float(s8(rd8(a))) * scale;
        if (!w) p1 = float(s8(rd8(a + 1))) * scale;
        break;
    case 7:
        p0 = float(s16(rd16(a))) * scale;
        if (!w) p1 = float(s16(rd16(a + 2))) * scale;
        break;
    default:
        p0 = s2d(rd32(a));
        if (!w) p1 = s2d(rd32(a + 4));
        break;
    }
    c.f[fd] = p0;
    c.ps1[fd] = p1;
}

template <typename T>
static T quantize(double v, float scale) {
    float f = float(v) * scale;
    const float lo = float(std::numeric_limits<T>::min()), hi = float(std::numeric_limits<T>::max());
    if (!(f >= lo)) f = lo;  // also NaN
    if (f > hi) f = hi;
    return T(f);
}

void psqStoreQ(Ctx& c, u32 fs, u32 a, bool w, u32 gqr) {
    const u32 type = gqr & 7;
    const float scale = g_quant.store[(gqr >> 8) & 0x3F];
    const double p0 = c.f[fs], p1 = c.ps1[fs];
    switch (type) {
    case 4:
        wr8(a, quantize<u8>(p0, scale));
        if (!w) wr8(a + 1, quantize<u8>(p1, scale));
        break;
    case 5:
        wr16(a, quantize<u16>(p0, scale));
        if (!w) wr16(a + 2, quantize<u16>(p1, scale));
        break;
    case 6:
        wr8(a, u8(quantize<s8>(p0, scale)));
        if (!w) wr8(a + 1, u8(quantize<s8>(p1, scale)));
        break;
    case 7:
        wr16(a, u16(quantize<s16>(p0, scale)));
        if (!w) wr16(a + 2, u16(quantize<s16>(p1, scale)));
        break;
    default:
        wr32(a, d2s(p0));
        if (!w) wr32(a + 4, d2s(p1));
        break;
    }
}


#define psqLoad psqLoadQ
#define psqStore psqStoreQ
u32 g_spr[1024], g_sr[16], g_tb;
u32 mfspr(Ctx&, u32 s) { return g_spr[s & 1023]; }
void mtspr(Ctx&, u32 s, u32 v) { g_spr[s & 1023] = v; }
u32 mftb(Ctx&, u32 which) { return which == 269 ? 0 : (g_tb += 100); }
void mtmsr(Ctx& c, u32 v, u32) { c.msr = v; }
u32 mfsr(Ctx&, u32 n) { return g_sr[n & 15]; }
void mtsr(Ctx&, u32 n, u32 v) { g_sr[n & 15] = v; }
void tlbie(Ctx&, u32) {}
void dcbi(Ctx&, u32) {}
void icbi(Ctx&, u32) {}
void sc(Ctx&, u32) {}
void trap(Ctx&, u32 pc) { fail(pc, BAD_CODE); }
void illegal(Ctx&, u32 pc, u32) { fail(pc, BAD_CODE); }
void dcbz(Ctx&, u32 a) { a &= ~31u; for (int i = 0; i < 32; i += 4) wr32(a + i, 0); }
void dcbzl(Ctx& c, u32 a) { dcbz(c, a); }
void lswi(Ctx& c, u32 rd, u32 ea, u32 n) {
    u32 r = rd - 1, sh = 0;
    for (u32 i = 0; i < n; i++) {
        if (sh == 0) {
            r = (r + 1) & 31;
            c.r[r] = 0;
            sh = 32;
        }
        sh -= 8;
        c.r[r] |= rd8(ea + i) << sh;
    }
}
void stswi(Ctx& c, u32 rs, u32 ea, u32 n) {
    u32 r = rs - 1, sh = 0;
    for (u32 i = 0; i < n; i++) {
        if (sh == 0) {
            r = (r + 1) & 31;
            sh = 32;
        }
        sh -= 8;
        wr8(ea + i, (c.r[r] >> sh) & 0xFF);
    }
}


inline u32 op(u32 w) { return w >> 26; }
inline u32 fD(u32 w) { return (w >> 21) & 31; }
inline u32 fA(u32 w) { return (w >> 16) & 31; }
inline u32 fB(u32 w) { return (w >> 11) & 31; }
inline u32 fC(u32 w) { return (w >> 6) & 31; }
inline s32 simm(u32 w) { return int16_t(w & 0xFFFF); }
inline u32 uimm(u32 w) { return w & 0xFFFF; }
inline u32 xo10(u32 w) { return (w >> 1) & 0x3FF; }
inline u32 xo9(u32 w) { return (w >> 1) & 0x1FF; }
inline u32 xo5(u32 w) { return (w >> 1) & 0x1F; }

u32 rotMask(u32 mb, u32 me) {
    const u32 begin = 0xFFFFFFFFu >> mb;
    const u32 end = me < 31 ? (0xFFFFFFFFu >> (me + 1)) : 0;
    const u32 m = begin ^ end;
    return mb <= me ? m : ~m;
}

bool condOk(Ctx& c, u32 bo, u32 bi) {
    if (!(bo & 4)) c.ctr--;
    const bool ctrOk = (bo & 4) || ((c.ctr != 0) != ((bo & 2) != 0));
    const bool crOk = (bo & 0x10) || (c.crbit(bi) == ((bo & 8) != 0));
    return ctrOk && crOk;
}

bool trapCond(u32 to, u32 a, u32 b) {
    return ((to & 16) && s32(a) < s32(b)) || ((to & 8) && s32(a) > s32(b)) || ((to & 4) && a == b) ||
           ((to & 2) && a < b) || ((to & 1) && a > b);
}


// Functions the run entered, with the registers arguments come in.
struct Entry { u32 at, r[8]; float f[8]; };
constexpr u32 CODE = 0x7F000000, CODE_SIZE = 0x1100000;       // the module and main.dol are in here
std::vector<u32> g_starts(CODE_SIZE / 4 / 32);                // one bit per instruction
std::vector<Entry> g_entries;
constexpr size_t MAX_ENTRIES = 4096;

inline void entered(const Ctx& c, u32 a) {
    const u32 k = (a - CODE) / 4;
    if (a - CODE >= CODE_SIZE || !(g_starts[k >> 5] >> (k & 31) & 1) || g_entries.size() > MAX_ENTRIES) return;
    Entry e{a, {}, {}};
    for (int i = 0; i < 8; i++) { e.r[i] = c.r[3 + i]; e.f[i] = float(c.f[1 + i]); }
    g_entries.push_back(e);
}

inline bool stopAt(u32 a) { return g_flag[a >> 12] && (g_stopMap[a >> 5] >> ((a >> 2) & 7) & 1); }

// Runs from pc until an address marked as a stop is reached by a jump, or something goes wrong.
void run(Ctx& c, u32& pcRef, u64 limit) {
    u32 pc = pcRef;
    for (;; ) {
        if (++g_steps > limit) { fail(pc, TOO_LONG); break; }
        if (pc - g_covLo < g_covHi - g_covLo) g_cov[(pc - g_covLo) >> 2] = 1;
        const u32 w = rd32(pc);
        const u32 D = fD(w), A = fA(w), B = fB(w), C = fC(w);
        auto& r = c.r;
        auto& f = c.f;
        auto& p1 = c.ps1;
        u32 next = pc + 4;
        auto eaD = [&]() { return (A ? r[A] : 0) + u32(simm(w)); };
        auto eaX = [&]() { return (A ? r[A] : 0) + r[B]; };
        auto rec = [&](u32 v) {
            if (w & 1) c.rec(v);
        };
        switch (op(w)) {
        case 3: if (trapCond(D, r[A], u32(simm(w)))) trap(c, pc); break;
        case 7: r[D] = u32(s32(r[A]) * simm(w)); break;
        case 8: { u64 t = u64(~r[A]) + u32(simm(w)) + 1; r[D] = u32(t); c.ca = u32(t >> 32); break; }
        case 10: c.cmpu((w >> 23) & 7, r[A], uimm(w)); break;
        case 11: c.cmps((w >> 23) & 7, s32(r[A]), simm(w)); break;
        case 12: r[D] = addCarry(c, r[A], u32(simm(w))); break;
        case 13: r[D] = addCarry(c, r[A], u32(simm(w))); c.rec(r[D]); break;
        case 14: r[D] = (A ? r[A] : 0) + u32(simm(w)); break;
        case 15: r[D] = (A ? r[A] : 0) + (uimm(w) << 16); break;
        case 16: {
            s32 bd = int16_t(w & 0xFFFC);
            const u32 t = (w & 2) ? u32(bd) : pc + u32(bd);
            const bool lk = w & 1;
            const bool ok = condOk(c, (w >> 21) & 31, (w >> 16) & 31);
            if (lk) {
                c.lr = pc + 4;
                if (ok && t != pc + 4) next = t;
            } else if (ok) {
                next = t;
            }
            break;
        }
        case 17: sc(c, pc); break;
        case 18: {
            s32 li = s32(w & 0x03FFFFFC);
            if (li & 0x02000000) li -= 0x04000000;
            const u32 t = (w & 2) ? u32(li) : pc + u32(li);
            if (w & 1) {
                c.lr = pc + 4;
                next = t;
            } else {
                next = t;
            }
            break;
        }
        case 19:
            switch (xo10(w)) {
            case 0: c.cr[(w >> 23) & 7] = c.cr[(w >> 18) & 7]; break;
            case 16: {  // bclr
                const u32 target = c.lr;
                const bool ok = condOk(c, (w >> 21) & 31, (w >> 16) & 31);
                if (w & 1) {
                    c.lr = pc + 4;
                    if (ok) next = target & ~3u;
                } else if (ok) {
                    next = target & ~3u;
                }
                break;
            }
            case 528: {  // bcctr
                const bool ok = condOk(c, ((w >> 21) & 31) | 4, (w >> 16) & 31);
                if (w & 1) {
                    c.lr = pc + 4;
                    if (ok) next = c.ctr & ~3u;
                } else if (ok) {
                    next = c.ctr & ~3u;
                }
                break;
            }
            case 50: illegal(c, pc, w); break;
            case 150: break;
            case 33: c.setcrbit(D, !(c.crbit(A) | c.crbit(B))); break;
            case 129: c.setcrbit(D, c.crbit(A) & !c.crbit(B)); break;
            case 193: c.setcrbit(D, c.crbit(A) ^ c.crbit(B)); break;
            case 225: c.setcrbit(D, !(c.crbit(A) & c.crbit(B))); break;
            case 257: c.setcrbit(D, c.crbit(A) & c.crbit(B)); break;
            case 289: c.setcrbit(D, c.crbit(A) == c.crbit(B)); break;
            case 417: c.setcrbit(D, c.crbit(A) | !c.crbit(B)); break;
            case 449: c.setcrbit(D, c.crbit(A) | c.crbit(B)); break;
            default: illegal(c, pc, w);
            }
            break;
        case 20: { const u32 m = rotMask(C, (w >> 1) & 31); r[A] = (rotl(r[D], B) & m) | (r[A] & ~m); rec(r[A]); break; }
        case 21: { const u32 m = rotMask(C, (w >> 1) & 31); r[A] = rotl(r[D], B) & m; rec(r[A]); break; }
        case 23: { const u32 m = rotMask(C, (w >> 1) & 31); r[A] = rotl(r[D], r[B]) & m; rec(r[A]); break; }
        case 24: r[A] = r[D] | uimm(w); break;
        case 25: r[A] = r[D] | (uimm(w) << 16); break;
        case 26: r[A] = r[D] ^ uimm(w); break;
        case 27: r[A] = r[D] ^ (uimm(w) << 16); break;
        case 28: r[A] = r[D] & uimm(w); c.rec(r[A]); break;
        case 29: r[A] = r[D] & (uimm(w) << 16); c.rec(r[A]); break;
        case 31: {
            const u32 x = xo10(w);
            switch (xo9(w)) {
            case 266: r[D] = r[A] + r[B]; rec(r[D]); goto done31;
            case 10: r[D] = addCarry(c, r[A], r[B]); rec(r[D]); goto done31;
            case 138: r[D] = addeCarry(c, r[A], r[B]); rec(r[D]); goto done31;
            case 234: r[D] = addeCarry(c, r[A], 0xFFFFFFFFu); rec(r[D]); goto done31;
            case 202: r[D] = addeCarry(c, r[A], 0); rec(r[D]); goto done31;
            case 40: r[D] = r[B] - r[A]; rec(r[D]); goto done31;
            case 8: { u64 t = u64(~r[A]) + r[B] + 1; r[D] = u32(t); c.ca = u32(t >> 32); rec(r[D]); goto done31; }
            case 136: r[D] = addeCarry(c, ~r[A], r[B]); rec(r[D]); goto done31;
            case 232: r[D] = addeCarry(c, ~r[A], 0xFFFFFFFFu); rec(r[D]); goto done31;
            case 200: r[D] = addeCarry(c, ~r[A], 0); rec(r[D]); goto done31;
            case 104: r[D] = 0u - r[A]; rec(r[D]); goto done31;
            case 235: r[D] = u32(s32(r[A]) * s32(r[B])); rec(r[D]); goto done31;
            case 75: r[D] = u32((s64(s32(r[A])) * s32(r[B])) >> 32); rec(r[D]); goto done31;
            case 11: r[D] = u32((u64(r[A]) * r[B]) >> 32); rec(r[D]); goto done31;
            case 491: r[D] = divw(s32(r[A]), s32(r[B])); rec(r[D]); goto done31;
            case 459: r[D] = divwu(r[A], r[B]); rec(r[D]); goto done31;
            }
            switch (x) {
            case 0: c.cmps((w >> 23) & 7, s32(r[A]), s32(r[B])); break;
            case 32: c.cmpu((w >> 23) & 7, r[A], r[B]); break;
            case 4: if (D == 31 || trapCond(D, r[A], r[B])) trap(c, pc); break;
            case 19: r[D] = c.getcr(); break;
            case 144: c.mtcrf((w >> 12) & 0xFF, r[D]); break;
            case 512: c.cr[(w >> 23) & 7] = u8((c.getxer() >> 28) & 15); c.so = c.ov = c.ca = 0; break;
            case 20: { const u32 ea = eaX(); c.resvAddr = ea; r[D] = rd32(ea); break; }
            case 150: wr32(eaX(), r[D]); c.cr[0] = u8(2 | c.so); break;
            case 23: r[D] = rd32(eaX()); break;
            case 87: r[D] = rd8(eaX()); break;
            case 279: r[D] = rd16(eaX()); break;
            case 343: r[D] = u32(s32(s16(rd16(eaX())))); break;
            case 534: r[D] = rd32r(eaX()); break;
            case 790: r[D] = rd16r(eaX()); break;
            case 55: { const u32 ea = r[A] + r[B]; r[D] = rd32(ea); r[A] = ea; break; }
            case 119: { const u32 ea = r[A] + r[B]; r[D] = rd8(ea); r[A] = ea; break; }
            case 311: { const u32 ea = r[A] + r[B]; r[D] = rd16(ea); r[A] = ea; break; }
            case 375: { const u32 ea = r[A] + r[B]; r[D] = u32(s32(s16(rd16(ea)))); r[A] = ea; break; }
            case 151: wr32(eaX(), r[D]); break;
            case 215: wr8(eaX(), r[D]); break;
            case 407: wr16(eaX(), r[D]); break;
            case 662: wr32r(eaX(), r[D]); break;
            case 918: wr16r(eaX(), r[D]); break;
            case 183: { const u32 ea = r[A] + r[B]; wr32(ea, r[D]); r[A] = ea; break; }
            case 247: { const u32 ea = r[A] + r[B]; wr8(ea, r[D]); r[A] = ea; break; }
            case 439: { const u32 ea = r[A] + r[B]; wr16(ea, r[D]); r[A] = ea; break; }
            case 535: f[D] = p1[D] = s2d(rd32(eaX())); break;
            case 567: { const u32 ea = r[A] + r[B]; f[D] = p1[D] = s2d(rd32(ea)); r[A] = ea; break; }
            case 599: f[D] = bdbl(rd64(eaX())); break;
            case 631: { const u32 ea = r[A] + r[B]; f[D] = bdbl(rd64(ea)); r[A] = ea; break; }
            case 663: wr32(eaX(), d2s(f[D])); break;
            case 695: { const u32 ea = r[A] + r[B]; wr32(ea, d2s(f[D])); r[A] = ea; break; }
            case 727: wr64(eaX(), dbits(f[D])); break;
            case 759: { const u32 ea = r[A] + r[B]; wr64(ea, dbits(f[D])); r[A] = ea; break; }
            case 983: wr32(eaX(), u32(dbits(f[D]))); break;
            case 597: lswi(c, D, A ? r[A] : 0, B ? B : 32); break;
            case 725: stswi(c, D, A ? r[A] : 0, B ? B : 32); break;
            case 533: lswi(c, D, eaX(), c.xerBytes); break;
            case 661: stswi(c, D, eaX(), c.xerBytes); break;
            case 28: r[A] = r[D] & r[B]; rec(r[A]); break;
            case 60: r[A] = r[D] & ~r[B]; rec(r[A]); break;
            case 444: r[A] = r[D] | r[B]; rec(r[A]); break;
            case 412: r[A] = r[D] | ~r[B]; rec(r[A]); break;
            case 316: r[A] = r[D] ^ r[B]; rec(r[A]); break;
            case 476: r[A] = ~(r[D] & r[B]); rec(r[A]); break;
            case 124: r[A] = ~(r[D] | r[B]); rec(r[A]); break;
            case 284: r[A] = ~(r[D] ^ r[B]); rec(r[A]); break;
            case 24: r[A] = slw(r[D], r[B]); rec(r[A]); break;
            case 536: r[A] = srw(r[D], r[B]); rec(r[A]); break;
            case 792: r[A] = sraw(c, r[D], r[B]); rec(r[A]); break;
            case 824: r[A] = srawi(c, r[D], B); rec(r[A]); break;
            case 26: r[A] = cntlzw(r[D]); rec(r[A]); break;
            case 954: r[A] = u32(s32(s8(r[D]))); rec(r[A]); break;
            case 922: r[A] = u32(s32(s16(r[D]))); rec(r[A]); break;
            case 83: r[D] = c.msr; break;
            case 146: mtmsr(c, r[D], pc); break;
            case 210: mtsr(c, A & 15, r[D]); break;
            case 242: mtsr(c, r[B] >> 28, r[D]); break;
            case 595: r[D] = mfsr(c, A & 15); break;
            case 659: r[D] = mfsr(c, r[B] >> 28); break;
            case 339: {
                const u32 s = ((w >> 16) & 31) | (((w >> 11) & 31) << 5);
                r[D] = s == 8 ? c.lr : s == 9 ? c.ctr : s == 1 ? c.getxer() : (s >= 912 && s <= 919) ? c.gqr[s - 912] : mfspr(c, s);
                break;
            }
            case 467: {
                const u32 s = ((w >> 16) & 31) | (((w >> 11) & 31) << 5);
                if (s == 8) c.lr = r[D];
                else if (s == 9) c.ctr = r[D];
                else if (s == 1) c.setxer(r[D]);
                else if (s >= 912 && s <= 919) c.gqr[s - 912] = r[D];
                else mtspr(c, s, r[D]);
                break;
            }
            case 371: r[D] = mftb(c, ((w >> 16) & 31) | (((w >> 11) & 31) << 5)); break;
            case 54: case 86: case 278: case 246: case 566: case 598: case 854: break;
            case 306: tlbie(c, r[B]); break;
            case 470: dcbi(c, eaX()); break;
            case 982: icbi(c, eaX()); break;
            case 1014: dcbz(c, eaX()); break;
            default: illegal(c, pc, w);
            }
        done31:
            break;
        }
        case 32: r[D] = rd32(eaD()); break;
        case 34: r[D] = rd8(eaD()); break;
        case 40: r[D] = rd16(eaD()); break;
        case 42: r[D] = u32(s32(s16(rd16(eaD())))); break;
        case 33: { const u32 ea = r[A] + u32(simm(w)); r[D] = rd32(ea); r[A] = ea; break; }
        case 35: { const u32 ea = r[A] + u32(simm(w)); r[D] = rd8(ea); r[A] = ea; break; }
        case 41: { const u32 ea = r[A] + u32(simm(w)); r[D] = rd16(ea); r[A] = ea; break; }
        case 43: { const u32 ea = r[A] + u32(simm(w)); r[D] = u32(s32(s16(rd16(ea)))); r[A] = ea; break; }
        case 36: wr32(eaD(), r[D]); break;
        case 38: wr8(eaD(), r[D]); break;
        case 44: wr16(eaD(), r[D]); break;
        case 37: { const u32 ea = r[A] + u32(simm(w)); wr32(ea, r[D]); r[A] = ea; break; }
        case 39: { const u32 ea = r[A] + u32(simm(w)); wr8(ea, r[D]); r[A] = ea; break; }
        case 45: { const u32 ea = r[A] + u32(simm(w)); wr16(ea, r[D]); r[A] = ea; break; }
        case 46: { const u32 ea = eaD(); for (u32 i = D; i < 32; i++) r[i] = rd32(ea + (i - D) * 4); break; }
        case 47: { const u32 ea = eaD(); for (u32 i = D; i < 32; i++) wr32(ea + (i - D) * 4, r[i]); break; }
        case 48: f[D] = p1[D] = s2d(rd32(eaD())); break;
        case 49: { const u32 ea = r[A] + u32(simm(w)); f[D] = p1[D] = s2d(rd32(ea)); r[A] = ea; break; }
        case 50: f[D] = bdbl(rd64(eaD())); break;
        case 51: { const u32 ea = r[A] + u32(simm(w)); f[D] = bdbl(rd64(ea)); r[A] = ea; break; }
        case 52: wr32(eaD(), d2s(f[D])); break;
        case 53: { const u32 ea = r[A] + u32(simm(w)); wr32(ea, d2s(f[D])); r[A] = ea; break; }
        case 54: wr64(eaD(), dbits(f[D])); break;
        case 55: { const u32 ea = r[A] + u32(simm(w)); wr64(ea, dbits(f[D])); r[A] = ea; break; }
        case 56: case 57: case 60: case 61: {
            s32 d = s32(w & 0xFFF);
            if (d & 0x800) d -= 0x1000;
            const bool upd = op(w) == 57 || op(w) == 61;
            const u32 ea = (A || upd ? r[A] : 0) + u32(d);
            if (op(w) >= 60) psqStore(c, D, ea, (w >> 15) & 1, c.gqr[(w >> 12) & 7]);
            else psqLoad(c, D, ea, (w >> 15) & 1, c.gqr[(w >> 12) & 7]);
            if (upd) r[A] = ea;
            break;
        }
        case 59: {
            double v;
            switch (xo5(w)) {
            case 18: v = f[A] / f[B]; break;
            case 20: v = f[A] - f[B]; break;
            case 21: v = f[A] + f[B]; break;
            case 22: v = std::sqrt(f[B]); break;
            case 24: f[D] = p1[D] = fres(f[B]); goto fp59done;
            case 25: v = f[A] * f[C]; break;
            case 28: v = fma_(f[A], f[C], -f[B]); break;
            case 29: v = fma_(f[A], f[C], f[B]); break;
            case 30: v = -fma_(f[A], f[C], -f[B]); break;
            case 31: v = -fma_(f[A], f[C], f[B]); break;
            default: illegal(c, pc, w);
            }
            f[D] = p1[D] = rsingle(v);
        fp59done:
            if (w & 1) c.setcr1();
            break;
        }
        case 63: {
            switch (xo5(w)) {
            case 18: f[D] = f[A] / f[B]; goto fp63done;
            case 20: f[D] = f[A] - f[B]; goto fp63done;
            case 21: f[D] = f[A] + f[B]; goto fp63done;
            case 22: f[D] = std::sqrt(f[B]); goto fp63done;
            case 23: f[D] = fsel(f[A], f[C], f[B]); goto fp63done;
            case 25: f[D] = f[A] * f[C]; goto fp63done;
            case 26: f[D] = frsqrte(f[B]); goto fp63done;
            case 28: f[D] = fma_(f[A], f[C], -f[B]); goto fp63done;
            case 29: f[D] = fma_(f[A], f[C], f[B]); goto fp63done;
            case 30: f[D] = -fma_(f[A], f[C], -f[B]); goto fp63done;
            case 31: f[D] = -fma_(f[A], f[C], f[B]); goto fp63done;
            }
            switch (xo10(w)) {
            case 0: case 32: c.fcmp((w >> 23) & 7, f[A], f[B]); break;
            case 12: f[D] = p1[D] = rsingle(f[B]); break;
            case 14: f[D] = ctiwBits(fctiw(c, f[B], false)); break;
            case 15: f[D] = ctiwBits(fctiw(c, f[B], true)); break;
            case 38: c.fpscr |= 0x80000000u >> D; break;
            case 70: c.fpscr &= ~(0x80000000u >> D); break;
            case 134: { const u32 sh = 28 - 4 * ((w >> 23) & 7); c.fpscr = (c.fpscr & ~(0xFu << sh)) | (((w >> 12) & 0xF) << sh); break; }
            case 711: {
                const u32 fm = (w >> 17) & 0xFF;
                u32 m = 0;
                for (int i = 0; i < 8; i++)
                    if (fm & (0x80u >> i)) m |= 0xF0000000u >> (4 * i);
                c.fpscr = (c.fpscr & ~m) | (u32(dbits(f[B])) & m);
                break;
            }
            case 583: f[D] = bdbl(0xFFF8000000000000ull | c.fpscr); break;
            case 64: c.cr[(w >> 23) & 7] = u8((c.fpscr >> (28 - 4 * ((w >> 18) & 7))) & 15); break;
            case 40: f[D] = fneg_(f[B]); break;
            case 72: f[D] = f[B]; break;
            case 136: f[D] = fnabs_(f[B]); break;
            case 264: f[D] = fabs_(f[B]); break;
            default: illegal(c, pc, w);
            }
        fp63done:
            if ((w & 1) && op(w) == 63) c.setcr1();
            break;
        }
        case 4: {
            const double a0 = f[A], a1 = p1[A], b0 = f[B], b1 = p1[B], c0 = f[C], c1 = p1[C];
            auto set = [&](double x, double y) { f[D] = x; p1[D] = y; };
            auto rs = [](double v) { return rsingle(v); };
            switch (xo10(w)) {
            case 0: case 32: c.fcmp((w >> 23) & 7, a0, b0); goto psdone;
            case 64: case 96: c.fcmp((w >> 23) & 7, a1, b1); goto psdone;
            case 40: set(fneg_(b0), fneg_(b1)); goto psdone;
            case 72: set(b0, b1); goto psdone;
            case 136: set(fnabs_(b0), fnabs_(b1)); goto psdone;
            case 264: set(fabs_(b0), fabs_(b1)); goto psdone;
            case 528: set(a0, b0); goto psdone;
            case 560: set(a0, b1); goto psdone;
            case 592: set(a1, b0); goto psdone;
            case 624: set(a1, b1); goto psdone;
            case 1014: dcbzl(c, eaX()); goto psdone;
            }
            switch (xo5(w)) {
            case 10: set(rs(a0 + b1), c1); goto psdone;
            case 11: set(c0, rs(a0 + b1)); goto psdone;
            case 12: set(rs(a0 * c0), rs(a1 * c0)); goto psdone;
            case 13: set(rs(a0 * c1), rs(a1 * c1)); goto psdone;
            case 14: set(rs(fma_(a0, c0, b0)), rs(fma_(a1, c0, b1))); goto psdone;
            case 15: set(rs(fma_(a0, c1, b0)), rs(fma_(a1, c1, b1))); goto psdone;
            case 18: set(rs(a0 / b0), rs(a1 / b1)); goto psdone;
            case 20: set(rs(a0 - b0), rs(a1 - b1)); goto psdone;
            case 21: set(rs(a0 + b0), rs(a1 + b1)); goto psdone;
            case 23: set(fsel(a0, c0, b0), fsel(a1, c1, b1)); goto psdone;
            case 24: set(fres(b0), fres(b1)); goto psdone;
            case 25: set(rs(a0 * c0), rs(a1 * c1)); goto psdone;
            case 26: set(rs(frsqrte(b0)), rs(frsqrte(b1))); goto psdone;
            case 28: set(rs(fma_(a0, c0, -b0)), rs(fma_(a1, c1, -b1))); goto psdone;
            case 29: set(rs(fma_(a0, c0, b0)), rs(fma_(a1, c1, b1))); goto psdone;
            case 30: set(rs(-fma_(a0, c0, -b0)), rs(-fma_(a1, c1, -b1))); goto psdone;
            case 31: set(rs(-fma_(a0, c0, b0)), rs(-fma_(a1, c1, b1))); goto psdone;
            }
            {
                const u32 x6 = (w >> 1) & 0x3F;
                if (x6 == 6 || x6 == 7 || x6 == 38 || x6 == 39) {
                    const bool st = x6 & 1, upd = x6 >= 38;
                    const u32 ea = upd ? r[A] + r[B] : eaX();
                    if (st) psqStore(c, D, ea, (w >> 10) & 1, c.gqr[(w >> 7) & 7]);
                    else psqLoad(c, D, ea, (w >> 10) & 1, c.gqr[(w >> 7) & 7]);
                    if (upd) r[A] = ea;
                    goto psdone;
                }
            }
            illegal(c, pc, w);
        psdone:
            if ((w & 1) && xo5(w) >= 10) c.setcr1();
            break;
        }
        default:
            illegal(c, pc, w);
        }

        if (g_status) break;
        if (next != pc + 4) entered(c, next);
        if (next != pc + 4 && stopAt(next)) { pc = next; g_status = STOPPED; break; }
        pc = next;
    }
    pcRef = pc;
}

Ctx g_ctx;
void restore(int level) {
    for (Saved& s : g_saved[level]) {
        memcpy(g_base + (u64(s.page) << 12), s.data, kPage);
        g_isSaved[level][s.page] = 0;
    }
    g_saved[level].clear();
}

}  // namespace

constexpr size_t kSpace = 0x100000000ull, kStops = 0x8000000ull;
API u8* engInit() {       // again for each unit a process checks: nothing of the last one may stay
    if (g_base) release(g_base, kSpace);
    if (g_stopMap) release(g_stopMap, kStops);
    memset(g_ok, 0, sizeof g_ok);
    memset(g_flag, 0, sizeof g_flag);
    memset(g_isSaved, 0, sizeof g_isSaved);
    for (auto& s : g_saved) s.clear();
    std::fill(g_starts.begin(), g_starts.end(), 0);
    g_level = 0;
    g_base = (u8*)reserve(kSpace);
    g_stopMap = (u8*)reserve(kStops);
    return g_base && g_stopMap && commit(g_stopMap, kStops) ? g_base : nullptr;
}
API int engMap(u32 a, u32 n) {
    if (!commit(g_base + a, n)) return 0;
    memset(g_ok + (a >> 12), 1, n >> 12);
    return 1;
}
API void engStop(u32 a, int on) {
    const u8 m = u8(1 << ((a >> 2) & 7));
    if (on) g_stopMap[a >> 5] |= m, g_flag[a >> 12] = 1;
    else g_stopMap[a >> 5] &= u8(~m);
}
API void engLevel(int level) { g_level = level; }
API void engRestore(int level) { restore(level); }
API int engWrite(u32 a, const u8* d, u32 n) {       // undone with the current level
    if (!n) return 1;
    for (u32 p = a >> 12; p <= (a + n - 1) >> 12; p++) { if (!g_ok[p]) return 0; save(p); }
    if (a - STACK < STACK_SIZE) note(a, n);
    memcpy(g_base + a, d, n);
    return 1;
}
API u32 engIo(u32* out, u32 max) { u32 n = u32(g_io.size()); memcpy(out, g_io.data(), 4 * (n < max ? n : max)); return n; }
API int engIsSet(u32 a, u32 n) { for (; n; a++, n--) if (a - STACK < STACK_SIZE && !g_set[a - STACK]) return 0; return 1; }
API int engReadable(u32 a, u32 n) { return ok(a, n ? n : 1); }
API void engCover(u32 lo, u32 hi, int clear) {
    g_covLo = lo; g_covHi = hi;
    if (clear) g_cov.assign((hi - lo) >> 2, 0);
}
API void engMark() { g_covMark = g_cov; }        // what engUnmark goes back to
API void engUnmark() { g_cov = g_covMark; }
API u32 engCovered(u8* out) { u32 n = 0; for (size_t i = 0; i < g_cov.size(); i++) { n += g_cov[i]; if (out) out[i] = g_cov[i]; } return n; }
API Ctx* engCtx() { return &g_ctx; }
API void engStart(u32 at) { if (at - CODE < CODE_SIZE) g_starts[(at - CODE) / 4 >> 5] |= 1u << ((at - CODE) / 4 & 31); }
API u32 engEntries(const u32** out) { *out = reinterpret_cast<const u32*>(g_entries.data()); return u32(g_entries.size()); }
API void engSetF(int i, double v) { g_ctx.f[i] = g_ctx.ps1[i] = v; }
API double engGetF(int i) { return g_ctx.f[i]; }
API void engSetR(int i, u32 v) { (i < 32 ? g_ctx.r[i] : g_ctx.gqr[i & 7]) = v; }      // 32 and up: the quantizers
API u32 engGetR(int i) { return g_ctx.r[i]; }
API u32 engLr() { return g_ctx.lr; }
API void engReset(u32 lr, u32 sp, u32 r2, u32 r13) {
    memset(&g_ctx, 0, sizeof g_ctx);
    memset(g_set, 0, sizeof g_set);
    for (int i = 0; i < 32; i++) g_ctx.r[i] = 0xDEAD0000u + i;
    g_ctx.r[1] = sp; g_ctx.r[2] = r2; g_ctx.r[13] = r13; g_ctx.lr = lr;
    g_steps = 0; g_tb = 1000; g_io.clear(); g_entries.clear();
    memset(g_spr, 0, sizeof g_spr); memset(g_sr, 0, sizeof g_sr);
}
API int engRun(u32* pc, u32* bad, u64 limit) {
    g_status = 0; g_bad = 0;
    run(g_ctx, *pc, limit);
    *bad = g_bad;
    return g_status;
}
// What a run changed, outside [skipLo, skipHi): triples of address, old, new word. Returns how many there were.
API u32 engChanges(u32 skipLo, u32 skipHi, u32* out, u32 max) {
    u32 n = 0;
    for (const Saved& s : g_saved[1]) {
        const u32 at = s.page << 12;
        if (at - skipLo < skipHi - skipLo) continue;
        const u8* now = g_base + at;
        if (!memcmp(now, s.data, kPage)) continue;
        for (u32 o = 0; o < kPage; o += 4) {
            u32 a, b;
            memcpy(&a, s.data + o, 4);
            memcpy(&b, now + o, 4);
            if (a == b) continue;
            if (n < max) { out[3 * n] = at + o; out[3 * n + 1] = __builtin_bswap32(a); out[3 * n + 2] = __builtin_bswap32(b); }
            n++;
        }
    }
    return n;
}
