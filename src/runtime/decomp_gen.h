// What the functions that tools/decomp.py makes from a decompilation use on top of gen.h.
#pragma once
#include "gen.h"

namespace rt {

typedef float V3F __attribute__((ext_vector_type(3)));
typedef u32 V3I __attribute__((ext_vector_type(3)));
typedef float V4F __attribute__((ext_vector_type(4)));
typedef u32 V4I __attribute__((ext_vector_type(4)));

// float to integer as the processor does it: out of range stops at the ends
R2_AI u32 toS32(double v) {
    if (v > -2147483649.0 && v < 2147483648.0) [[likely]] return u32(s32(v));
    return v > 0 ? 0x7FFFFFFFu : 0x80000000u;
}
// The console's __cvt_fp2unsigned, which the game's compiler calls for this
R2_AI u32 toU32(double v) { return v < 0.0 ? 0u : v < 4294967296.0 ? u32(u64(v)) : 0xFFFFFFFFu; }

R2_AI u32 fshl32(u32 a, u32 b, u32 n) { return n & 31 ? a << (n & 31) | b >> (32 - (n & 31)) : a; }
R2_AI u32 fshr32(u32 a, u32 b, u32 n) { return n & 31 ? a << (32 - (n & 31)) | b >> (n & 31) : b; }
R2_AI u64 fshl64(u64 a, u64 b, u64 n) { return n & 63 ? a << (n & 63) | b >> (64 - (n & 63)) : a; }
R2_AI u64 fshr64(u64 a, u64 b, u64 n) { return n & 63 ? a << (64 - (n & 63)) | b >> (n & 63) : b; }

// 64-bit shifts by any amount as the console's helpers (__shl2i, __shr2u, __shr2i) do them: the game shifts by -1 for "no
// item", and by less than 0 on purpose where only the lower half is used. (The word shifts take six bits of the amount.)
R2_AI u64 shl64(u64 v, u32 n) {
    const u32 hi = u32(v >> 32), lo = u32(v);
    return u64(slw(hi, n) | srw(lo, 32 - n) | slw(lo, n - 32)) << 32 | slw(lo, n);
}
R2_AI u64 shr64(u64 v, u32 n) {
    const u32 hi = u32(v >> 32), lo = u32(v);
    return u64(srw(hi, n)) << 32 | (srw(lo, n) | slw(hi, 32 - n) | srw(hi, n - 32));
}
R2_AI u64 sar64(u64 v, u32 n) {
    const u32 hi = u32(v >> 32), lo = u32(v);
    const u32 low = srw(lo, n) | slw(hi, 32 - n);
    return u64(srawV(hi, n & 63)) << 32 | (s32(n - 32) > 0 ? low | srawV(hi, (n - 32) & 63) : low);
}

// a structure copied (everything is read before anything is written)
template <u32 N> R2_AI void copyTo(u8* m, u32 to, u32 from) {
    u32 w[N / 4 + 1];
    u8 b[4];
    for (u32 i = 0; i < N / 4; i++) w[i] = ldA32(m, u32(from + i * 4));
    for (u32 i = N & ~3u; i < N; i++) b[i & 3] = u8(ldA8(m, u32(from + i)));
    for (u32 i = 0; i < N / 4; i++) stA32(m, u32(to + i * 4), w[i]);
    for (u32 i = N & ~3u; i < N; i++) stA8(m, u32(to + i), b[i & 3]);
}
inline void copyMem(u8* m, u32 to, u32 from, u32 n) {
    u32 i = 0;
    if (!((to | from) & 3))
        for (; i + 4 <= n; i += 4) stA32(m, u32(to + i), ldA32(m, u32(from + i)));
    for (; i < n; i++) stA8(m, u32(to + i), ldA8(m, u32(from + i)));
}
inline void moveMem(u8* m, u32 to, u32 from, u32 n) {
    if (u32(to - from) >= n) return copyMem(m, to, from, n);
    while (n--) stA8(m, u32(to + n), ldA8(m, u32(from + n)));
}
inline void setMem(u8* m, u32 to, u32 v, u32 n) {
    for (; n && (to & 3); n--) stA8(m, to++, v);
    for (; n >= 4; n -= 4, to += 4) stA32(m, to, (v & 0xFF) * 0x01010101u);
    for (; n; n--) stA8(m, to++, v);
}

}  // namespace rt
