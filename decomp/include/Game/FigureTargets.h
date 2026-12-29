#ifndef GAME_FIGURETARGETS_H
#define GAME_FIGURETARGETS_H

#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Target.h"

/* The targets of a figure: one for each part of the body that can be hit, and one that is touched. */

enum { kFigureTargets = 13 };

typedef struct FigureTargetsSetup {
    void* mData;                    /* 0x00  for mFunc */
    TargetDamage* mDamage;          /* 0x04 */
    TargetFunc mFunc;               /* 0x08  a part was hit */
    const Vec4* mSize;              /* 0x0C  of the target for touches, NULL: the usual */
    s32 mLife;                      /* 0x10 */
    s32 mStamina;                   /* 0x14 */
    s32 mSide;                      /* 0x18 */
    Target* mTargets;               /* 0x1C  kFigureTargets of them */
    Vec4* x20_;
    Control* mControl;              /* 0x24 */
    Body* mBody;                    /* 0x28 */
    Target* mTouch;                 /* 0x2C  or NULL */
    s32 mTouchSide;                 /* 0x30 */
    TargetFunc mTouchFunc;          /* 0x34 */
} FigureTargetsSetup;
CHECK_SIZEOF(FigureTargetsSetup, 0x38);

void fn_7F0B1A5C(FigureTargetsSetup* setup, s32 r4);
void fn_7F0B1F08(Target* target, s32 flags);                /* sets them */
void TargetClearFlagsCopy(Target* target, s32 flags);                /* 7F0B1F18  Game/Target.h's TargetClearFlags once more, as a function of its own */
void fn_7F0B1F28(Target* targets, Target* touch, Body* body, Control* control);     /* every frame: they go where the parts are; control isn't used */
void fn_7F0B20E4(Target* targets);                          /* their end */
s32 fn_7F0B2170(s32 target);                                /* a target's number to the body's part, -1: none */
void fn_7F0B2200(Target* attack, Target* target, void* data);
void fn_7F0B2258(AimTarget* aim, Target* targets, s32 part, Body* body, Control* control, s32* map, s32 flags);

#endif
