#ifndef GAME_TARGET_H
#define GAME_TARGET_H

#include "Engine/Math.h"

/* Boxes that hit and boxes that can be hit. Every frame each attack is compared with all targets: boxes that touch, or a line that goes
 * through a target. Whoever is hit has a function called, and finds in its box what hit it, where, and how hard. */

enum {                              /* Target.mFlags */
    kTargetTouches = 0x4,           /* a kind of contact as well: the two push each other apart */
    kTargetKinds = 0x9F,            /* attack and target need one of these in common; 1: mDamage is set, 2: mTouch, 4: mPush */
    kTargetWantsNormal = 0x400,     /* a line that wants to know which side it hits */
    kTargetNamed = 0x800,           /* mName counts: never hits one with the same name */
    kTargetPasses = 0x1000,         /* takes part without an effect on the other one (a guess) */
    kTargetTurned = 0x4000,         /* the box is turned by its matrix */
    kTargetLine = 0x10000,          /* from mPosition to mOffset */
    kTargetPartsAlways = 0x20000,   /* a line hits its parts, never the whole */
    kTargetHasParts = 0x40000,
    kTargetOff = 0x80000,
    kTargetOnlyName = 0x400000,     /* with kTargetNamed: hits only those with the same name */
    kTargetAttacks = 0x1000000,     /* on the list of attacks */
    kTargetNearest = 0x4000000,     /* a line that ends at the first thing in its way */
    kTargetTakesPassing = 0x8000000,        /* attacks with kTargetPasses have their effect on it */
    kTargetOnce = 0x10000000,       /* hits one target only */
    kTargetWhole = 0x20000000,      /* doesn't look at parts */
    kTargetAimed = 0x40000000       /* hits mOnly, wherever that is */
};


typedef struct TargetDamage {
    Vec4 x00_;                      /* 0x00  the push; of an attack with x10_ & 4 x is how much, away from its middle */
    u16 x10_;                       /* 0x10  low two bits, what a hit does to mLife: 0: gone, 1: less by mForce, 2: gone if that is enough */
    s16 mLife;                      /* 0x12 */
    s16 mForce;                     /* 0x14  the damage; a target's adds up until TargetForget */
    s16 x16_;                       /* 0x16  adds up as well */
    u8 x18_[8];
} TargetDamage;
CHECK_SIZEOF(TargetDamage, 0x20);

typedef struct TargetTouch {
    s32 x0_, x4_;
    struct TargetTouch* mOther;     /* 0x8  of what touches it */
    s32 xc_;
} TargetTouch;
CHECK_SIZEOF(TargetTouch, 0x10);

typedef struct TargetPush {
    Vec4 mStep;                     /* 0x00  out of the other box */
    f32 mShare;                     /* 0x10  how much of the way the other one goes, 0 to 1 */
} TargetPush;
CHECK_SIZEOF(TargetPush, 0x14);

struct Target;
typedef void (*TargetFunc)(struct Target* attack, struct Target* target, void* data);

typedef struct TargetParts {
    s32 mFlags;                     /* 0x00  kTargetOff */
    s32 mCount;                     /* 0x04 */
    struct Target* mTargets;        /* 0x08  an array */
    s32 mOrder;                     /* 0x0C  the lowest first */
    struct TargetParts* mNext;      /* 0x10 */
} TargetParts;
CHECK_SIZEOF(TargetParts, 0x14);

typedef struct Target {
    struct Target* mNext;           /* 0x00 */
    u32 mFlags;                     /* 0x04 */
    u32 mMap;                       /* 0x08  bits of the maps it is in */
    s32 mSide;                      /* 0x0C  attack and target need a bit in common */
    Matrix mMatrix;                 /* 0x10  the last row is the place */
    Vec4 mPosition;                 /* 0x50  the last row again */
    Vec4 mOffset;                   /* 0x60  from there to the middle, or a line's end */
    Vec4 mSize;                     /* 0x70  from the middle to the sides, w: to a corner. A line's: the normal of what it hit */
    Vec4 x80_;                      /* 0x80  where a line hit it, or it hit */
    u64 mKind;                      /* 0x90  bits of the weapons that hit */
    u64 mHit;                       /* 0x98  kTargetKinds of what hit it; 1: something did damage */
    union {
        TargetParts* mParts;        /* 0xA0 */
        struct Target* mOnly;       /*       with kTargetAimed */
    };
    TargetDamage* mDamage;          /* 0xA4 */
    TargetTouch* mTouch;            /* 0xA8 */
    TargetPush* mPush;          /* 0xAC */
    s32 xb0_;
    TargetFunc mFunc;               /* 0xB4  called when it is hit */
    void* mData;                    /* 0xB8 */
    union {
        u32 mName;                  /* 0xBC */
        s32 xbc_;
    };
} Target;
CHECK_SIZEOF(Target, 0xC0);

void TargetEnd(Target* target);                                             /* 7F0146B0 */
void TargetInit(Target* target, s32 flags, u32 map, s32 side, Vec4* size, Vec4* offset);   /* 7F014788  map 0: the current one */
void TargetSetName(Target* target, u32 name);                               /* 7F01488C */
void TargetAdd(Target* target);                                             /* 7F0148A0  puts it on its list */
void TargetSetSize(Target* target, Vec4* size);                             /* 7F0148D4 */
void TargetSetPlace(Target* target, const Vec4* place, s32 map);            /* 7F014944 */
void TargetSetMatrix(Target* target, void* matrix, s32 map);                /* 7F014964 */
void TargetSetMatrixPlace(Target* target, const Matrix* matrix, s32 map);   /* 7F0149BC  not turned */
void TargetSetLine(Target* target, Vec4* from, Vec4* to, s32 map);          /* 7F014A08 */
void TargetAddParts(Target* target, Target* parts, s32 count, s32 order);   /* 7F014A50 */
void TargetRemoveParts(Target* target, Target* parts);                      /* 7F014AF8  they have to be there */
void TargetAddFlags(Target* target, s32 flags);                             /* 7F02A738  Game/Tank.c */
INLINE void TargetClearFlags(Target* target, s32 flags) {
    target->mFlags &= ~flags;
}

void TargetSetKind(Target* target, u64 kind);                               /* 7F014B60 */
void TargetSetFunc(Target* target, TargetFunc fn, void* data);              /* 7F014B6C */
void TargetSetDamage(Target* target, TargetDamage* damage, s32 x10, u16 life, u16 x16, u16 force, const Vec4* x00);    /* 7F014B78 */
void TargetSetTouch(Target* target, TargetTouch* touch, s32 x0, s32 x4);    /* 7F014BBC */
void TargetSetPush(Target* target, TargetPush* push, f32 share);            /* 7F014BE4 */
s32 TargetHurt(Target* attack, Target* target);                             /* 7F014DF8  returns the target's life */
s32 TargetsPushApart(Target* a, Target* b);                                 /* 7F014ED0  0: they don't meet */
void TargetsTouch(Target* a, Target* b);                                    /* 7F0150A4 */
void TargetForget(Target* target);                                          /* 7F0150C0  forgets what hit it */
void fn_7F33B7CC(Target* attack, Target* target);                           /* the attack has hit it: calls the attack's function */
Vec4* fn_7F33C2D4(Vec4* at, Target* attack);                                /* a thing near a blast: the way there from it, 1000 long; NULL: too far or no blast */
void fn_7F33C404(Vec4* at, Target* attack);                                 /* the pad shakes, once in two frames; at isn't used */
void TargetForgetPush(Target* target);                                      /* 7F015128 */
void TargetHide(Target* target);                                            /* 7F015180 */
void TargetShow(Target* target);                                            /* 7F015190 */
void TargetMiddle(Vec4* to, Target* target);                                /* 7F0151A0 */
void TargetForgetKind(Target* attack, Target* target);                      /* 7F01521C  what one attack did */
s32 TargetsAreApart(Target* a, Target* b, s32 r5, s32 r6, s32 r7);          /* 7F015298  1: something of the map is between them */
void* NewTargets(void);                                                     /* 7F017130  the actor that compares them */
Target* TargetsFirst(void);                                                 /* 7F0171A0  NULL: none */
void TargetAimAt(Target* attack, Target* target);                           /* 7F0171C8 */
void TargetSetSide(Target* target, s32 side, s32 r5);                   /* 7F0171DC */
extern Target* lbl_80580B44;                                                /* Snake's own (a guess) */
struct TargetHolder;
void TargetAimAtHeld(struct TargetHolder* holder, Target* attack, s32 r5);      /* 7F0171F4  adds it as well */


#endif
