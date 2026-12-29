#ifndef GAME_GEAR_H
#define GAME_GEAR_H

#include "Game/Body.h"

/* Loose pieces that hang on a figure's clothes and swing: pouches, grenades, straps. */

/* swings on the point it hangs on */
typedef struct GearSwinging {
    s32 mModel;                     /* 0x00  a hash */
    const Vec4* mAxis;              /* 0x04  or NULL: the model's longest one */
    const Angles* mAngles;          /* 0x08 */
    s32 mPart;                      /* 0x0C  of the body */
    const Vec4* mPlace;             /* 0x10  on that part */
    const s32* mWays;               /* 0x14  for x, y, z whether it swings that way (a guess) */
    s32 mAngle;                     /* 0x18  4096: a full turn */
    f32 x1c_;
} GearSwinging;
CHECK_SIZEOF(GearSwinging, 0x20);

/* hangs on one part and points to a place on another */
typedef struct GearFixed {
    s32 mModel;                     /* 0x00  a hash */
    const Vec4* mAxis;              /* 0x04  or NULL */
    const Angles* mAngles;          /* 0x08 */
    s32 mPart;                      /* 0x0C  of the body */
    const Vec4* mPlace;             /* 0x10  on that part */
    s32 mEndPart;                   /* 0x14 */
    const Vec4* mEnd;               /* 0x18  what it points to, on mEndPart */
} GearFixed;
CHECK_SIZEOF(GearFixed, 0x1C);

/* follows its part some frames late */
typedef struct GearMore {
    s32 mModel;                     /* 0x00 */
    const Angles* mAngles;          /* 0x04 */
    s32 mPart;                      /* 0x08 */
    const Vec4* mPlace;             /* 0x0C */
    s32 mDelay;                     /* 0x10  frames */
} GearMore;
CHECK_SIZEOF(GearMore, 0x14);

/* The actor of them (Game/GearPieces.c). The models have to be loaded. */
void* fn_7F2F8060(Body* body, const GearSwinging* swinging, s32 swingingCount, const GearFixed* fixed, s32 fixedCount, const GearMore* more,
                  s32 moreCount);

/* What hangs on the guards (Game/WatcherGear.c): an actor that is linked to the owner. */
void* HazmatGear(void* owner, Body* body);          /* 7F130F3C */
void* fn_7F130FA0(void* owner, Body* body);         /* indoors */
void* fn_7F131004(void* owner, Body* body);         /* Meryl in a guard's clothes */
void* ArmorGear(void* owner, Body* body);           /* 7F131068 */
void* ArcticGear(void* owner, Body* body);          /* 7F1310CC */
/* and their guns' slings: the usual one, and those of other models */
void fn_7F13062C(void* owner, Body* body, Body* gun, Lighting* lighting);
void fn_7F13089C(void* owner, Body* body, Body* gun, Lighting* lighting, s32 model);

#endif
