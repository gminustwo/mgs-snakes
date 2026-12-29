// The converted functions' view of the test engine (tools/decomp_test.py) in place of src/runtime/gen.h.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#define R2_AI [[clang::always_inline]] inline

namespace rt {
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t;
using s8 = int8_t; using s16 = int16_t; using s32 = int32_t; using s64 = int64_t;

struct Ctx {  // the engine's own
    u32 r[32];
    double f[32], ps1[32];
    u8 cr[8];
    u32 lr, ctr, so, ov, ca, xerBytes, fpscr, gqr[8], msr;
};
using GuestFn = void (*)(Ctx&);
extern u8* g_base;
constexpr u8 g_fnFlags[0x8000] = {};
inline bool fnEntry(Ctx&, u32, u32) { return false; }

u32 tLd(u32 a, int n);
void tSt(u32 a, u32 v, int n);
#define R2_MEM(K)                                                                                    \
    inline u32 ld##K##8(const u8*, u64 a) { return tLd(u32(a), 1); }                                 \
    inline u32 ld##K##16(const u8*, u64 a) { return tLd(u32(a), 2); }                                \
    inline u32 ld##K##32(const u8*, u64 a) { return tLd(u32(a), 4); }                                \
    inline u64 ld##K##64(const u8*, u64 a) { const u64 h = tLd(u32(a), 4); return h << 32 | tLd(u32(a) + 4, 4); } \
    inline void st##K##8(u8*, u64 a, u32 v) { tSt(u32(a), v, 1); }                                   \
    inline void st##K##16(u8*, u64 a, u32 v) { tSt(u32(a), v, 2); }                                  \
    inline void st##K##32(u8*, u64 a, u32 v) { tSt(u32(a), v, 4); }                                  \
    inline void st##K##64(u8*, u64 a, u64 v) { tSt(u32(a), u32(v >> 32), 4); tSt(u32(a) + 4, u32(v), 4); }
R2_MEM(D) R2_MEM(V) R2_MEM(A) R2_MEM(C)
#undef R2_MEM
inline void gp8(u32 v) { tSt(0xCC008000u, v, 1); }
inline void gp16(u32 v) { tSt(0xCC008000u, v, 2); }
inline void gp32(u32 v) { tSt(0xCC008000u, v, 4); }
inline void gp64(u64 v) { stA64(nullptr, 0xCC008000u, v); }
inline void zero32A(u8*, u32 a) { for (int i = 0; i < 32; i += 4) tSt((a & ~31u) + i, 0, 4); }

inline u64 dbits(double d) { return __builtin_bit_cast(u64, d); }
inline double bdbl(u64 v) { return __builtin_bit_cast(double, v); }
inline u32 fbits(float f) { return __builtin_bit_cast(u32, f); }
inline float bflt(u32 v) { return __builtin_bit_cast(float, v); }
inline double ctiwBits(u32 v) { return bdbl(0xFFF8000000000000ull | v); }
inline u32 divw(s32 a, s32 b) { return b == 0 || (u32(a) == 0x80000000u && b == -1) ? (a < 0 ? 0xFFFFFFFFu : 0) : u32(a / b); }
inline u32 divwu(u32 a, u32 b) { return b ? a / b : 0; }
inline u32 slw(u32 s, u32 n) { return (n & 0x20) ? 0 : s << (n & 31); }
inline u32 srw(u32 s, u32 n) { return (n & 0x20) ? 0 : s >> (n & 31); }
inline u32 srawV(u32 s, u32 n) { return u32(s32(s) >> (n > 31 ? 31 : n)); }
double fres(double v);
double frsqrte(double v);
u32 fctiw(Ctx& c, double v, bool truncate);
u32 mfspr(Ctx& c, u32 s);
void mtspr(Ctx& c, u32 s, u32 v);
u32 mftb(Ctx& c, u32 which);
inline void mtmsr(Ctx& c, u32 v, u32) { c.msr = v; }
inline void tlbie(Ctx&, u32) {}
inline void setGqr0(Ctx& c, u32 v) { c.gqr[0] = v; }
void illegal(Ctx& c, u32 pc, u32 w);
void poll(Ctx& c, u32 pc);
void callGame(Ctx& c, u32 a);
inline void callPtr(Ctx& c, u32 a) { callGame(c, a); }
inline void dispatch(Ctx& c, u32 a) { callGame(c, a); }

struct Native { u32 at; GuestFn fn; };
extern const Native g_native[];
extern const u8 g_decompData[];
extern const u32 g_decompDataSize, g_decompFunctions;
}  // namespace rt
