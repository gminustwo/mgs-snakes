#ifndef ENGINE_SHADOW_H
#define ENGINE_SHADOW_H

#include "Engine/Channel.h"
#include "Sdk/GX.h"

/* Shadows of moving things. What casts one is drawn as its light sees it into a picture of its own, then the ground around it is drawn
   again with that picture on it. */

enum { kShadowGroups = 20, kShadowMore = 20 };

/* What ShadowShow takes (Engine/Channel.h). */
typedef struct Shadow {
    Matrix mMatrix;                 /* 0x000  world to light. With gShadowKind 2 its inverse: where the light is */
    u8 x40_[0x44];
    s32 mFlags;                     /* 0x084  0x3000: not now */
    u32 mColor;                     /* 0x088  only the highest byte is used: how dark it is, 0x80 at first */
    f32 mZoom;                      /* 0x08C */
    f32 mReach;                     /* 0x090 */
    s32 mGroups[kShadowGroups];     /* 0x094  it falls on objects with such an mShadowGroup, 0: none */
    Object* mObject;                /* 0x0E4  what casts it, with those that are chained to it */
    Object* mMore[kShadowMore];     /* 0x0E8  and what else does */
    s32 mNumber;                    /* 0x138  of its picture in this frame, -1: it has none */
    Vec4 mDirection;                /* 0x13C  of the light. With lamps the place it comes from (Game/CastShadows.c) */
} Shadow;
CHECK_OFFSETOF(Shadow, mGroups, 0x94);
CHECK_OFFSETOF(Shadow, mDirection, 0x13C);

enum {                              /* Object.mFlags */
    kObjectCastsShadow = 0x1000000,
    kObjectShadowOnly = 0x2000000,  /* there only to have shadows on it */
    kObjectShadowToo = 0x8000000    /* it is drawn, and has shadows on it */
};

enum { kShadowPictures = 4, kShadowPictureSize = 0x1C000 };

extern s32 gShadowKind;             /* 1: shadows with pictures, 2: ShadowPassOld draws them */

/* passes of a channel */
void ShadowPassOld(Channel* channel, s32 buffer);
void ShadowPassPictures(Channel* channel, s32 buffer);          /* early: makes the pictures, where the screen will be */
void ShadowPassGround(Channel* channel, s32 buffer);            /* draws the ground with them */

#endif
