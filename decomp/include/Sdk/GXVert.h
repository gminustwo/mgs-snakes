#ifndef SDK_GXVERT_H
#define SDK_GXVERT_H

#include "types.h"

/* Writing vertices straight to the graphics chip: whatever is stored at this address goes down its pipe. The library has these as
   inline functions, one per kind of value; the compiler makes one of all that do the same. */
typedef union GXPipe {
    u8 u8;
    u16 u16;
    u32 u32;
    s8 s8;
    s16 s16;
    s32 s32;
    f32 f32;
} GXPipe;

#define gxPipe (*(volatile GXPipe*)0xCC008000)

INLINE void GXPosition3f32(f32 x, f32 y, f32 z) {
    gxPipe.f32 = x;
    gxPipe.f32 = y;
    gxPipe.f32 = z;
}

/* which matrices: a number the library's GXLoadPosMtxImm and GXLoadTexMtxImm take */
INLINE void GXMatrixIndex1x8(u8 index) {
    gxPipe.u8 = index;
}

INLINE void GXPosition2s16(s16 x, s16 y) {
    gxPipe.s16 = x;
    gxPipe.s16 = y;
}

INLINE void GXPosition1x16(u16 index) {
    gxPipe.u16 = index;
}

INLINE void GXPosition1x8(u8 index) {
    gxPipe.u8 = index;
}

INLINE void GXPosition3s16(s16 x, s16 y, s16 z) {
    gxPipe.s16 = x;
    gxPipe.s16 = y;
    gxPipe.s16 = z;
}

INLINE void GXNormal3f32(f32 x, f32 y, f32 z) {
    gxPipe.f32 = x;
    gxPipe.f32 = y;
    gxPipe.f32 = z;
}

INLINE void GXNormal1x16(u16 index) {
    gxPipe.u16 = index;
}

INLINE void GXColor1u32(u32 color) {
    gxPipe.u32 = color;
}

INLINE void GXColor4u8(u8 r, u8 g, u8 b, u8 a) {
    gxPipe.u8 = r;
    gxPipe.u8 = g;
    gxPipe.u8 = b;
    gxPipe.u8 = a;
}

INLINE void GXColor1x8(u8 index) {
    gxPipe.u8 = index;
}

INLINE void GXColor1x16(u16 index) {
    gxPipe.u16 = index;
}

INLINE void GXTexCoord2f32(f32 u, f32 v) {
    gxPipe.f32 = u;
    gxPipe.f32 = v;
}

INLINE void GXTexCoord2u16(u16 u, u16 v) {
    gxPipe.u16 = u;
    gxPipe.u16 = v;
}

INLINE void GXTexCoord2s16(s16 u, s16 v) {
    gxPipe.s16 = u;
    gxPipe.s16 = v;
}

INLINE void GXTexCoord1x8(u8 index) {
    gxPipe.u8 = index;
}

INLINE void GXTexCoord1x16(u16 index) {
    gxPipe.u16 = index;
}

/* after the last vertex; it does nothing */
INLINE void GXEnd(void) {
}

#endif
