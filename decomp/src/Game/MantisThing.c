#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Engine/Matrix.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* A thing in the room where Psycho Mantis fights (a guess): it stands there with a box that bullets and blows hit, trembles for a while
 * before it is thrown, and hurts Snake while it flies. See Game/MantisThing.h. */

typedef struct MantisThing {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    u8 x1dc_[0x84];
    Target mTarget;                 /* 0x260  what can be hit */
    Target mTarget2;                /* 0x320  a second box, of the pictures only */
    Target mTouch;                  /* 0x3E0  what hits others while it flies */
    AimTarget mAim;                 /* 0x4A0  Snake can aim at it */
    TargetDamage mDamage[3];        /* 0x4C0  the first one serves all */
    s32 x520_;
    u16 mOptions;                   /* 0x524  "f": bits, 0xFFFF: it was only called to clear the list */
    s32 mLife;                      /* 0x528 */
    s32 mWasPushed;                 /* 0x52C */
    s32 mHeight;                    /* 0x530  "h": where it stops above the ground, -1, -2: it doesn't */
    Vec4 mStep;                     /* 0x534 */
    u8 x544_[0x14];
    s32 x558_, x55c_;
    s32 mScript;                    /* 0x560  "e": runs when it breaks and when it ends, -1: none */
    ThingInfo* mInfo;               /* 0x564 */
    s32 mFrames;                    /* 0x568  up to 4 */
    void* mWalls[4];                /* 0x56C  around it, or NULL */
    void* mFloor;                   /* 0x57C  a guess; never set here */
    Vec4 mSize;                     /* 0x580  "t" */
    Vec4 mMiddle;                   /* 0x590  "o" */
    u8 x5a0_[0x150];
    s32 mVoice;                     /* 0x6F0 */
    s32 x6f4_;
    s32 mTouchWait;                 /* 0x6F8 */
    Vec4 mStart;                    /* 0x6FC */
    s32 x70c_;
} MantisThing;
CHECK_OFFSETOF(MantisThing, mTarget, 0x260);
CHECK_OFFSETOF(MantisThing, mOptions, 0x524);
CHECK_OFFSETOF(MantisThing, mWalls, 0x56C);
CHECK_SIZEOF(MantisThing, 0x710);

enum { kShakeTime = 45 };

void fn_7F1E088C(const Matrix* at, s32 r4);                             /* splinters (a guess) */


s32 gThingCount;
s32 gMantisSmashedA, gMantisSmashedB;            /* how often each picture was replaced */
static s32 sSmashedC;
static Body* sMovingBody;
ThingInfo gThings[kThings];

static s32 sTouchForce = 4;

#define HIDE(self) ((self)->mBody.mObject->mFlags |= 0x3000)

static void ThingMakeWalls(s32 map, s32 flags, s32* low, s32* high, void** walls) {
    s32 from[4];
    s32 to[4];

    from[0] = low[0];
    from[1] = low[1];
    from[2] = low[2];
    from[3] = high[1] - low[1];
    to[0] = low[0];
    to[1] = low[1];
    to[2] = high[2];
    to[3] = from[3];
    walls[0] = fn_7F10C1C8(map, from, to, flags);
    from[0] = high[0];
    from[2] = high[2];
    walls[1] = fn_7F10C1C8(map, from, to, flags);
    to[0] = high[0];
    to[2] = low[2];
    walls[2] = fn_7F10C1C8(map, from, to, flags);
    from[0] = low[0];
    from[2] = low[2];
    walls[3] = fn_7F10C1C8(map, from, to, flags);
}

ThingInfo* ThingFind(s32 name) {
    ThingInfo* info = gThings;
    s32 i;

    for (i = 0; i < gThingCount; i++) {
        if (info->mName == name) {
            return info;
        }
        info++;
    }
    return NULL;
}

/* Which thing it is. The names are hashes of names that end in a digit. */
#define NAMED(first, count)                 \
    s32 i;                                  \
                                            \
    for (i = 0; i < count; i++) {           \
        if (info->mName == (first) + i) {   \
            return 1;                       \
        }                                   \
    }                                       \
    return 0

static s32 IsSwarm1(ThingInfo* info) {
    NAMED(0x2B8B18, 5);
}

static s32 IsSwarm2(ThingInfo* info) {
    NAMED(0x2B8F18, 5);
}

static s32 IsShaker(ThingInfo* info) {
    return info->mName == 0x4AC258;
}

static s32 IsSpeaker(ThingInfo* info) {
    NAMED(0x4667C7, 3);
}

static s32 IsOfRow8(ThingInfo* info) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (info->mName == 0xC04030 + i || info->mName == 0xC04430 + i || info->mName == 0xC04830 + i) {
            return 1;
        }
    }
    return 0;
}

static s32 IsOfRow6(ThingInfo* info) {
    s32 i;

    for (i = 0; i < 6; i++) {
        if (info->mName == 0xC04C30 + i || info->mName == 0xC05030 + i) {
            return 1;
        }
    }
    return 0;
}

static s32 IsRow1(ThingInfo* info) {
    NAMED(0xC04030, 8);
}

static s32 IsRow2(ThingInfo* info) {
    NAMED(0xC04430, 8);
}

static s32 IsRow3(ThingInfo* info) {
    NAMED(0xC04830, 8);
}

static s32 IsRow4(ThingInfo* info) {
    NAMED(0xC04C30, 6);
}

static s32 IsRow5(ThingInfo* info) {
    NAMED(0xC05030, 6);
}

static s32 IsPicture(ThingInfo* info) {
    if (info->mName == 0x7FCFFA || info->mName == 0x7FCFFB) {
        return 1;
    }
    return 0;
}

static s32 IsWalled(ThingInfo* info) {
    return info->mName == 0xE63F69;
}

static s32 IsVanisher(ThingInfo* info) {
    return info->mName == 0x379210;
}

static s32 IsStomper(ThingInfo* info) {
    NAMED(0x87D3CE, 3);
}

static void ThingSet(MantisThing* self, s32 flags);

/* The two pictures change to something else, which of them to what depends on gMantisSwaps. For other things "model" isn't set, and the
 * game's register still holds ThingHit's self. */
static s32 ThingSmash(MantisThing* self) {
    Vec4 color = {0.0f, 10.0f, 0.0f, 0.0f};
    Model* model;
    Object* object;
    s32 odd = gMantisSwaps % 2;

#ifndef __MWERKS__
    model = (Model*)self;
#endif
    if ((self->mInfo->mName == 0x7FCFFA && odd == 0) || (self->mInfo->mName == 0x7FCFFB && odd == 1)) {
        if (++gMantisSmashedA <= 1) {
            model = ResourceGet(ResourceId(0xE3531, 'k'));
            fn_7F1EDD18(self->mInfo->mControl, &color, 3);
            ThingSet(self, kThingKeepsLife | kThingBreaks);
            self->mInfo->mWasSmashed = 0;
        }
    }
    if ((self->mInfo->mName == 0x7FCFFB && odd == 0) || (self->mInfo->mName == 0x7FCFFA && odd == 1)) {
        if (++gMantisSmashedB <= 1) {
            model = ResourceGet(ResourceId(0xD67A0, 'k'));
            fn_7F1EDD18(self->mInfo->mControl, &color, 3);
            ThingSet(self, kThingKeepsLife | kThingBreaks);
            self->mInfo->mWasSmashed = 0;
        }
    }
    object = ObjectNew(model, 0x19, 0);
    if (object != NULL) {
        PSMTX44Copy(&self->mBody.mObject->mMatrix, &object->mMatrix);
        object->mFlags = self->mBody.mObject->mFlags;
        ObjectHide(self->mBody.mObject);
        ObjectFree(self->mBody.mObject);
        self->mBody.mObject = object;
        ObjectShow(self->mBody.mObject);
        return 0;
    }
    return -1;
}

static void ThingSet(MantisThing* self, s32 flags) {
    self->mInfo->mFlags |= flags;
}

/* It is drawn a little beside its place. A row trembles as one: the last of it chooses where. */
#define TOGETHER(test, last)                    \
    if (test(self->mInfo)) {                    \
        static Vec4 sPlace;                     \
                                                \
        if (self->mInfo->mName == (last)) {     \
            sPlace = place;                     \
        } else {                                \
            place = sPlace;                     \
        }                                       \
    }

static void ThingShake(MantisThing* self) {
    Vec4 at = self->mControl.mPosition;
    Vec4 place;

    place.x = at.x + RandomSigned(16);
    place.y = at.y + RandomSigned(16);
    place.z = at.z + RandomSigned(16);
    TOGETHER(IsRow5, 0xC05035)
    TOGETHER(IsRow4, 0xC04C35)
    TOGETHER(IsRow3, 0xC04837)
    TOGETHER(IsRow2, 0xC04437)
    TOGETHER(IsRow1, 0xC04037)
    if (IsShaker(self->mInfo)) {
        self->mInfo->mControl->mPosition.x += RandomSigned(8);
        self->mInfo->mControl->mPosition.z += RandomSigned(8);
    } else {
        self->mBody.mObject->mMatrix.mRow[3].x = place.x;
        self->mBody.mObject->mMatrix.mRow[3].y = place.y;
        self->mBody.mObject->mMatrix.mRow[3].z = place.z;
    }
}

static void ThingClear(MantisThing* self, s32 flags);
static s32 ThingHas(MantisThing* self, s32 flags);

/* While it flies near Snake it hits him. */
static void ThingUpdateTouch(MantisThing* self) {
    Vec4 way;
    Target* touch;
    s32 isOff;
    s32 i;

    ThingClear(self, kThingTouches);
    ThingClear(self, kThingTouched);
    for (i = 0; i < kPads; i++) {
        isOff = 0;
        if (gPads[i].mFlags & (kPadOffInPause | kPadOffByScript | kPadOff)) {
            isOff = 1;
            break;
        }
    }
    if ((gSnakeStatus & 0x0000010000000000ULL) != 0 || isOff) {
        return;
    }
    if (ThingHas(self, kThingFlies)) {
        VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
        way.y = 0.0f;
        if (!(VecLength(&way) > 1000.0f)) {
            touch = &self->mTouch;
            TargetSetPlace(touch, &self->mControl.mPosition, gCurrentMap);
            touch->mDamage->x00_.x = self->mControl.mStep.x / 4.0f;
            touch->mDamage->x00_.y = self->mControl.mStep.y / 4.0f;
            touch->mDamage->x00_.z = self->mControl.mStep.z / 4.0f;
            if (touch->mFlags & 1) {
                ThingSet(self, kThingTouches);
                ThingSet(self, kThingTouched);
                TargetAdd(touch);
            }
        }
    }
}

static s32 ThingHas(MantisThing* self, s32 flags) {
    return (self->mInfo->mFlags & flags) != 0;
}

static void ThingClear(MantisThing* self, s32 flags) {
    self->mInfo->mFlags &= ~flags;
}

#define HITS_BULLET 0x000800000004801CULL
#define HITS_BLAST 0x203E0
#define HITS_80000 0x80000
#define HITS_2 2

/* What the target calls. */
static void ThingHit(Target* attack, Target* target, void* data) {
    MantisThing* self = data;
    s32 row8, row6;
    s32 i;

    ThingClear(self, kThingWasHit);
    if (!ThingHas(self, kThingStands)) {
        if ((attack->mKind & HITS_BULLET) != 0 || (attack->mKind & HITS_BLAST) != 0 || (attack->mKind & HITS_80000) != 0
            || (attack->mKind & HITS_2) != 0) {
            Matrix matrix;
            Angles angles;

            self->mInfo->mShakes = 1;
            self->mInfo->mShakeTime = kShakeTime;
            if (IsOfRow8(self->mInfo)) {
                if (ThingHas(self, kThingKeepsLife)) {
                    if (IsRow1(self->mInfo)) {
                        row8 = 0xC04030;
                    } else if (IsRow2(self->mInfo)) {
                        row8 = 0xC04430;
                    } else if (IsRow3(self->mInfo)) {
                        row8 = 0xC04830;
                    }
                    for (i = 0; i < 8; i++) {
                        ThingFind(row8 + i)->mShakes = 1;
                        ThingFind(row8 + i)->mShakeTime = kShakeTime;
                    }
                } else if (IsRow1(self->mInfo) && gThrow1Done == 0) {
                    NewMantisThrow(1, kThrowAll);
                    self->mInfo->mWasSmashed = 1;
                } else if (IsRow2(self->mInfo) && gThrow2Done == 0) {
                    NewMantisThrow(2, kThrowAll);
                    self->mInfo->mWasSmashed = 1;
                } else if (IsRow3(self->mInfo) && gThrow3Done == 0) {
                    NewMantisThrow(3, kThrowAll);
                    self->mInfo->mWasSmashed = 1;
                }
            }
            if (IsOfRow6(self->mInfo)) {
                if (ThingHas(self, kThingKeepsLife)) {
                    if (IsRow4(self->mInfo)) {
                        row6 = 0xC04C30;
                    } else if (IsRow5(self->mInfo)) {
                        row6 = 0xC05030;
                    }
                    for (i = 0; i < 6; i++) {
                        ThingFind(row6 + i)->mShakes = 1;
                        ThingFind(row6 + i)->mShakeTime = kShakeTime;
                    }
                } else if (IsRow4(self->mInfo) && gThrow4Done == 0) {
                    NewMantisThrow(4, kThrowAll);
                    self->mInfo->mWasSmashed = 1;
                } else if (IsRow5(self->mInfo) && gThrow5Done == 0) {
                    NewMantisThrow(5, kThrowAll);
                    self->mInfo->mWasSmashed = 1;
                }
            }
            if (IsSwarm1(self->mInfo)) {
                for (i = 0; i < 5; i++) {
                    ThingFind(0x2B8B18 + i)->mWasHit = 1;
                }
                NewMantisSwarm(1);
                self->mInfo->mWasSmashed = 1;
            }
            if (IsSwarm2(self->mInfo)) {
                for (i = 0; i < 5; i++) {
                    ThingFind(0x2B8F18 + i)->mWasHit = 1;
                }
                NewMantisSwarm(2);
                self->mInfo->mWasSmashed = 1;
            }
            if (IsVanisher(self->mInfo) && sSmashedC == 0) {
                Vec4 color = lbl_7F493220;

                SoundPlaySpaced(0x6DA, &self->mInfo->mControl->mPosition, 1, 10);
                fn_7F1EDD18(self->mInfo->mControl, &color, 3);
                sSmashedC = 1;
                self->mInfo->mWasSmashed = 1;
                ActorEnd(self);
            }
            fn_7F174234(&self->mTarget.mDamage->x00_, &angles);
            TransformMake(&self->mTarget.x80_, &angles);
            TransformGet2(&matrix);
            fn_7F1E088C(&matrix, 1);
        }
    } else {
        target->mFlags |= 1;
        if ((target->mHit & 1) != 0) {
            target->mHit &= ~1ULL;
            if ((attack->mKind & HITS_BULLET) != 0 || (attack->mKind & HITS_80000) != 0 || (attack->mKind & HITS_2) != 0) {
                Matrix matrix;
                Angles angles;

                fn_7F174234(&self->mTarget.mDamage->x00_, &angles);
                TransformMake(&self->mTarget.x80_, &angles);
                TransformGet2(&matrix);
                fn_7F1E088C(&matrix, 1);
                self->mInfo->mWasHit = 1;
                if (IsPicture(self->mInfo)) {
                    self->mInfo->mShakes = 1;
                    self->mInfo->mShakeTime = kShakeTime;
                }
                if (!ThingHas(self, kThingKeepsLife)) {
                    target->mDamage->mLife--;
                }
            } else if ((attack->mKind & HITS_BLAST) != 0) {
                if (!ThingHas(self, kThingKeepsLife)) {
                    target->mDamage->mLife -= 255;
                }
            }
        }
        ThingSet(self, kThingWasHit);
        if (target->mDamage->mLife <= 0 && !ThingHas(self, kThingKeepsLife) && !ThingHas(self, kThingBreaks)) {
            SoundPlaySpaced(0x6C7, &self->mControl.mPosition, 1, 0);
            self->mInfo->mWasSmashed = 1;
            ThingSmash(self);
            target->mDamage->mLife = self->mLife;
            if (self->mScript >= 0) {
                ScriptCall(self->mScript, NULL);
            }
        }
    }
}

/* One that is moved gives way to the others and to Snake. */
static void ThingPush(MantisThing* self) {
    Target* target = &self->mTarget;

    if (!ThingHas(self, kThingIsPushed)) {
        self->mWasPushed = 0;
        target->mFlags &= ~4;
        target->mHit &= ~4ULL;
        target->mDamage->x00_ = lbl_7F493220;
    } else {
        target->mFlags |= 4;
        target->mHit |= 4;
        self->mControl.mStep = self->mStep;
        self->mWasPushed = 0;
        if ((target->mHit & 4) != 0) {
            target->mHit &= ~4ULL;
            self->mControl.mStep.x += target->mPush->mStep.x;
            self->mControl.mStep.z += target->mPush->mStep.z;
            self->mWasPushed = 1;
        }
        target->mDamage->x00_ = lbl_7F493220;
        if (TargetsPushApart(target, lbl_80580B44)) {
            self->mControl.mStep.x *= 0.5f;
            self->mControl.mStep.z *= 0.5f;
            self->mWasPushed = 1;
        }
    }
}

static void ThingList(MantisThing* self) {
    AimTargetSet(&self->mAim, &self->mBody.mObject->mParts[1].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
}

static void ThingCount(MantisThing* self);
static void ThingSetHeight(MantisThing* self);

static void ThingUpdate(MantisThing* self) {
    ThingSetHeight(self);
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    ThingCount(self);
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    if (IsPicture(self->mInfo)) {
        TargetSetPlace(&self->mTarget2, &self->mControl.mPosition, gCurrentMap);
    }
    ThingUpdateTouch(self);
    ThingPush(self);
    if (gThrow1Done && IsRow1(self->mInfo)) {
        HIDE(self);
    }
    if (gThrow2Done && IsRow2(self->mInfo)) {
        HIDE(self);
    }
    if (gThrow3Done && IsRow3(self->mInfo)) {
        HIDE(self);
    }
    if (gThrow4Done && IsRow4(self->mInfo)) {
        HIDE(self);
    }
    if (gThrow5Done && IsRow5(self->mInfo)) {
        HIDE(self);
    }
    if (gMantisFell1 && IsSwarm1(self->mInfo)) {
        HIDE(self);
    }
    if (gMantisFell2 && IsSwarm2(self->mInfo)) {
        HIDE(self);
    }
    if (self->mInfo->mShakes) {
        if (self->mInfo->mShakeTime == kShakeTime) {
            if (IsShaker(self->mInfo)) {
                SoundPlaySpaced(0x840, &self->mInfo->mControl->mPosition, 1, 24);
            }
            if (IsSpeaker(self->mInfo) && !fn_80051BB0(self->mVoice, 0, 0)) {
                self->mVoice = SoundStartWith(0x843, 63, NULL, 0x25, 0);
            }
            if (IsOfRow8(self->mInfo) || IsOfRow6(self->mInfo)) {
                SoundPlaySpaced(0x6C5, &self->mInfo->mControl->mPosition, 1, 3);
            }
            if (IsWalled(self->mInfo)) {
                SoundPlaySpaced(0x8A2, &self->mInfo->mControl->mPosition, 1, 30);
            }
        }
        ThingShake(self);
        if (self->mInfo->mShakeTime % 15 == 0) {
            if (IsStomper(self->mInfo)) {
                SoundPlaySpaced(0x6C8, &self->mInfo->mControl->mPosition, 1, 15);
            }
            if (IsPicture(self->mInfo)) {
                SoundPlaySpaced(0x6CB, &self->mInfo->mControl->mPosition, 1, 15);
            }
        }
        self->mInfo->mShakeTime--;
        if (self->mInfo->mShakeTime <= 0) {
            if (fn_80051BB0(self->mVoice, 0, 0)) {
                fn_80050B54(self->mVoice, 0);
                self->mVoice = 0;
            }
            if (IsShaker(self->mInfo)) {
                self->mInfo->mControl->mStep = lbl_7F493220;
                self->mInfo->mControl->mPosition = self->mStart;
            }
            self->mInfo->mShakes = 0;
        }
        if (IsVanisher(self->mInfo) && sSmashedC) {
            HIDE(self);
        }
    }
    if (self->mTouchWait) {
        self->mTouchWait--;
    }
}

static void ThingCount(MantisThing* self) {
    if (self->mFrames < 4) {
        self->mFrames++;
    }
}

static void ThingSetHeight(MantisThing* self) {
    if (ThingHas(self, kThingIsFree)) {
        self->mControl.mFlags |= 3;
        self->mControl.x42_ = -2;
    } else if (ThingHas(self, kThingFlies) && self->mHeight > 0) {
        self->mControl.x40_ = self->mHeight;
        self->mControl.mFlags &= ~1;
    } else if (self->mControl.mStep.x == 0.0f && self->mControl.mStep.y == 0.0f && self->mControl.mStep.z == 0.0f) {
        self->mControl.mFlags |= 3;
        self->mControl.x42_ = -2;
    } else {
        if (self->mHeight == -1) {
            self->mControl.mFlags |= 1;
        } else if (self->mHeight == -2) {
            self->mControl.mFlags |= 3;
        } else {
            self->mControl.x40_ = self->mHeight;
            self->mControl.mFlags &= ~1;
        }
        self->mControl.x42_ = self->mHeight;
    }
}

static void ThingEnd(MantisThing* self) {
    s32 i;

    if (self->mInfo->mWasSmashed == 1 && self->mScript != -1) {
        ScriptCall(self->mScript, NULL);
    }
    self->mInfo->mStart = self->mControl.mPosition;
    self->mInfo->mStartRotation = self->mControl.mRotation;
    self->mInfo->mControl = NULL;
    self->mInfo->mWasHit = 0;
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    if (IsPicture(self->mInfo)) {
        TargetSetPlace(&self->mTarget2, &self->mControl.mPosition, gCurrentMap);
    }
    if (self->mOptions & 4) {
        AimTargetRemove(&self->mAim);
    }
    fn_7F023E10(&self->mControl);
    for (i = 0; i < 4; i++) {
        if (self->mWalls[i] != NULL) {
            fn_7F10C3F0(self->mWalls[i]);
        }
    }
    if (self->mFloor != NULL) {
        fn_7F10D51C(self->mFloor);
    }
    gThingCount--;
}

static void ThingTouch(Target* attack, Target* target, void* data);

/* Its box: "t" its size from the middle, "o" the middle, "a" the size of what hits others, "x" how much, by the difficulty. */
static s32 ThingMakeTargets(MantisThing* self) {
    s32 flags;
    Target* target;
    s32 map;
    Vec4 size;
    Vec4 middle;
    s32 high[4];
    s32 low[4];
    Target* touch;
    s32 i;
    s32 side;
    u64 kind;
    Target* target2;

    map = MapBit(MapNumber(MapsGrounds(self->mControl.mMapBit)));
    if (ScriptFind('t') != NULL) {
        ScriptFloats3(ScriptMore(), &size.x);
    } else {
        size = lbl_7F493220;
    }
    if (ScriptFind('o') != NULL) {
        ScriptFloats3(ScriptMore(), &middle.x);
    } else {
        middle = lbl_7F493220;
    }
    if (IsPicture(self->mInfo)) {
        size.x -= 40.0f;
        size.y = 200.0f;
        size.z = 250.0f;
        middle.x = 0.0f;
        middle.y = -100.0f;
    }
    self->mSize = size;
    self->mMiddle = middle;
    high[0] = middle.x + (self->mControl.mPosition.x + size.x);
    high[1] = middle.y + (self->mControl.mPosition.y + size.y);
    high[2] = middle.z + (self->mControl.mPosition.z + size.z);
    low[0] = middle.x + (self->mControl.mPosition.x - size.x);
    low[1] = middle.y + (self->mControl.mPosition.y - size.y);
    low[2] = middle.z + (self->mControl.mPosition.z - size.z);
    target = &self->mTarget;
    if (target == NULL) {
        return -1;
    }
    flags = 0x10;
    if (self->mOptions & 1) {
        flags |= 1;
        ThingSet(self, kThingStands);
    }
    if (self->mOptions & 2) {
        flags |= 4;
    }
    flags |= 0x2004005;
    TargetInit(target, flags, self->mControl.mMap, 2, &size, &middle);
    TargetSetDamage(target, &self->mDamage[0], 3, self->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTarget, ThingHit, self);
    TargetAdd(target);
    if (IsPicture(self->mInfo)) {
        target2 = &self->mTarget2;
        size.y = 200.0f;
        size.z = size.z / 2.0f - 25.0f;
        middle.y = 230.0f;
        middle.x = 40.0f;
        TargetInit(target2, flags, self->mControl.mMap, 2, &size, &middle);
        TargetSetDamage(target2, &self->mDamage[0], 3, self->mLife, 0, 0, &lbl_7F493220);
        TargetSetFunc(target2, ThingHit, self);
        TargetAdd(target2);
    }
    if (IsPicture(self->mInfo)) {
        middle.x = 0.0f;
        middle.y = 0.0f;
    }
    if (self->mOptions & 4) {
        ThingList(self);
    }
    if (IsWalled(self->mInfo)) {
        ThingMakeWalls(map, 0x140, low, high, self->mWalls);
    } else if (IsShaker(self->mInfo)) {
        if (IsShaker(self->mInfo)) {
            low[1] -= 100;
        }
    } else if (IsSpeaker(self->mInfo)) {
    }
    if (ScriptFind('a') != NULL) {
        ScriptFloats3(ScriptMore(), &size.x);
    } else {
        size = lbl_7F493220;
    }
    if (ScriptFind('x') != NULL) {
        for (i = 0; i < gState->mDifficulty; i++) {
            ScriptNextNumber();
        }
        sTouchForce = ScriptNextNumber();
    }
    touch = &self->mTouch;
    if (ThingHas(self, kThingBlows)) {
        kind = HITS_BLAST;
        side = 1;
    } else {
        kind = 0x0000030100000000ULL;
        side = 3;
    }
    TargetInit(touch, 0x1004001, self->mControl.mMap, 1, &size, &middle);
    if (IsOfRow8(self->mInfo)) {
        TargetSetDamage(touch, &self->mDamage[0], side, 0, 0, 1, &lbl_7F493220);
    } else if (IsSwarm1(self->mInfo) || IsSwarm2(self->mInfo)) {
        TargetSetDamage(touch, &self->mDamage[0], side, 0, 0, 1, &lbl_7F493220);
    } else {
        TargetSetDamage(touch, &self->mDamage[0], side, 0, 0, sTouchForce, &lbl_7F493220);
    }
    TargetSetFunc(touch, ThingTouch, self);
    TargetSetKind(touch, kind);
    TargetAdd(touch);
    return 0;
}

static void ThingTouch(Target* attack, Target* target, void* data) {
    MantisThing* self = data;

    if (ThingHas(self, kThingFlies) && (attack->mFlags & 1) && self->mTouchWait == 0) {
        SoundPlaySpaced(0x6DB, &self->mControl.mPosition, 1, 15);
        self->x6f4_ = 1;
        self->mTouchWait = 30;
    }
}

/* "f": three options, its life, 0: nobody moves it, 1: it explodes, 1: it can be shot down. */
static void ThingReadOptions(MantisThing* self) {
    char* at;
    s32 i;
    s32 value;

    self->mOptions = 0;
    self->mLife = 0;
    at = ScriptFind('f');
    if (at != NULL) {
        for (i = 0; i < 7; i++) {
            if (i < 3) {
                value = ScriptValue(at);
                if (value) {
                    self->mOptions |= 1 << i;
                    if (i == 0 && value >= 2) {
                        ThingSet(self, kThingKeepsLife);
                    }
                    if (i == 0 && value == 3) {
                        ThingSet(self, kThingBreaks);
                    }
                }
            } else if (i == 3) {
                self->mLife = ScriptValue(at);
                self->mTarget.mDamage->mLife = self->mLife;
            } else if (i == 4) {
                if (!ScriptValue(at)) {
                    ThingClear(self, 8);
                }
            } else if (i == 5) {
                if (ScriptValue(at)) {
                    ThingSet(self, kThingBlows);
                }
            } else if (i == 6) {
                if (ScriptValue(at)) {
                    ThingSet(self, kThingStands);
                }
            }
            at = ScriptMore();
        }
    }
}

static s32 ThingInit(MantisThing* self, s32 name, s32 map) {
    Control* control;
    Body* body;
    ThingInfo* info;
    Angles heights;

    self->mTouchWait = 0;
    if (ScriptFind('c') != NULL && ScriptValue(ScriptMore())) {
        gThingCount = 0;
        self->mOptions = 0xFFFF;
        return -1;
    }
    control = &self->mControl;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    info = &gThings[gThingCount];
    gThingCount++;
    info->mName = name;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));     /* the game's compiler makes the last one first */
    info->mStart = control->mPosition;
    info->mStartRotation = control->mRotation;
    info->mFlags = 0;
    info->mControl = control;
    info->mWasHit = 0;
    info->mWasSmashed = 0;
    self->mInfo = info;
    if (ScriptFind('h') != NULL) {
        ScriptShorts(ScriptFind('h'), &heights.x);
        fn_7F023F7C(control, heights.z, heights.x, heights.y);
        self->mHeight = heights.x;
    } else {
        fn_7F023F7C(control, 0, -2, -2);
        self->mHeight = -2;
    }
    control->x9c_ |= 0x84;
    control->xb4_ |= 1;
    body = &self->mBody;
    switch ((u16)ScriptNumber('m', 0)) {
    case 0:
        fn_7F04272C(body, 0x764532, 0x12);
        break;
    case 31:
        fn_7F04272C(body, 0x764D33, 0x12);
        break;
    case 32:
        fn_7F04272C(body, 0x764D34, 0x12);
        break;
    case 1:
        fn_7F04272C(body, 0x34E12B, 0x12);
        break;
    case 2:
        fn_7F04272C(body, 0x764532, 0x12);
        break;
    case 3:
        gMantisSmashedA = 0;
        fn_7F04272C(body, 0x4A5C2D, 0x12);
        break;
    case 53:
        fn_7F04272C(body, 0xE3531, 0x12);
        break;
    case 51:
        gMantisSmashedB = 0;
        fn_7F04272C(body, 0x14182A, 0x12);
        break;
    case 54:
        fn_7F04272C(body, 0xD67A0, 0x12);
        break;
    case 4:
        fn_7F04272C(body, 0x764532, 0x12);
        break;
    case 5:
        fn_7F04272C(body, 0x764532, 0x12);
        break;
    case 6:
        fn_7F04272C(body, 0x13631, 0x1000122);
        BodyNothing(body, 0x13631, 0x10);
        fn_7F042C2C(body, 3, 0xC12F9A, 0x20000);
        fn_7F042B6C(body, &self->mControl.mStep);
        fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
        fn_7F023E5C(&self->mControl, body);
        sMovingBody = body;
        self->mStart = control->mPosition;
        break;
    case 7:
        gThrow1Done = 0;
        fn_7F04272C(body, 0x2BE5F, 0x12);
        break;
    case 8:
        fn_7F04272C(body, 0x2BE60, 0x12);
        break;
    case 9:
        fn_7F04272C(body, 0x2BE61, 0x12);
        break;
    case 10:
        fn_7F04272C(body, 0x2BE62, 0x12);
        break;
    case 11:
        fn_7F04272C(body, 0x2BE63, 0x12);
        break;
    case 12:
        fn_7F04272C(body, 0x2BE64, 0x12);
        break;
    case 13:
        fn_7F04272C(body, 0x2BE65, 0x12);
        break;
    case 14:
        fn_7F04272C(body, 0x2BE66, 0x12);
        break;
    case 15:
        gThrow2Done = 0;
        fn_7F04272C(body, 0x2BE9F, 0x12);
        break;
    case 16:
        fn_7F04272C(body, 0x2BEA0, 0x12);
        break;
    case 17:
        fn_7F04272C(body, 0x2BEA1, 0x12);
        break;
    case 18:
        fn_7F04272C(body, 0x2BEA2, 0x12);
        break;
    case 19:
        fn_7F04272C(body, 0x2BEA3, 0x12);
        break;
    case 20:
        fn_7F04272C(body, 0x2BEA4, 0x12);
        break;
    case 21:
        fn_7F04272C(body, 0x2BEA5, 0x12);
        break;
    case 22:
        fn_7F04272C(body, 0x2BEA6, 0x12);
        break;
    case 23:
        gThrow3Done = 0;
        fn_7F04272C(body, 0x2BEDF, 0x12);
        break;
    case 24:
        fn_7F04272C(body, 0x2BEE0, 0x12);
        break;
    case 25:
        fn_7F04272C(body, 0x2BEE1, 0x12);
        break;
    case 26:
        fn_7F04272C(body, 0x2BEE2, 0x12);
        break;
    case 27:
        fn_7F04272C(body, 0x2BEE3, 0x12);
        break;
    case 28:
        fn_7F04272C(body, 0x2BEE4, 0x12);
        break;
    case 29:
        fn_7F04272C(body, 0x2BEE5, 0x12);
        break;
    case 30:
        fn_7F04272C(body, 0x2BEE6, 0x12);
        break;
    case 33:
        gThrow4Done = 0;
        fn_7F04272C(body, 0x2BF1F, 0x12);
        break;
    case 34:
        fn_7F04272C(body, 0x2BF20, 0x12);
        break;
    case 35:
        fn_7F04272C(body, 0x2BF21, 0x12);
        break;
    case 36:
        fn_7F04272C(body, 0x2BF22, 0x12);
        break;
    case 37:
        fn_7F04272C(body, 0x2BF23, 0x12);
        break;
    case 38:
        fn_7F04272C(body, 0x2BF24, 0x12);
        break;
    case 39:
        gThrow5Done = 0;
        fn_7F04272C(body, 0x2BF5F, 0x12);
        break;
    case 40:
        fn_7F04272C(body, 0x2BF60, 0x12);
        break;
    case 41:
        fn_7F04272C(body, 0x2BF61, 0x12);
        break;
    case 42:
        fn_7F04272C(body, 0x2BF62, 0x12);
        break;
    case 43:
        fn_7F04272C(body, 0x2BF63, 0x12);
        break;
    case 44:
        fn_7F04272C(body, 0x2BF64, 0x12);
        break;
    case 45:
        fn_7F04272C(body, 0x2A59ED, 0x12);
        break;
    case 46:
        gMantisFell1 = 0;
        gMantisFell2 = 0;
        fn_7F04272C(body, 0xFAFA2B, 0x12);
        break;
    case 47:
        fn_7F04272C(body, 0xFAFA2C, 0x12);
        break;
    case 48:
        fn_7F04272C(body, 0xFAFA2D, 0x12);
        break;
    case 49:
        fn_7F04272C(body, 0xFAFA2E, 0x12);
        break;
    case 50:
        fn_7F04272C(body, 0xFAFA2F, 0x12);
        break;
    case 52:
        fn_7F04272C(body, 0xB56BE7, 0x12);
        break;
    }
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    } else {
        self->mScript = -1;
    }
    if (ThingMakeTargets(self) < 0) {
        return -1;
    }
    ThingReadOptions(self);
    self->mWasPushed = 0;
    self->x558_ = 32;
    self->x55c_ = 0;
    return 0;
}

void* NewMantisThing(s32 name, s32 map) {
    MantisThing* self = ActorNew(8, 0x2000, sizeof(MantisThing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ThingUpdate, (ActorFunc)ThingEnd);
        if (ThingInit(self, name, map) < 0) {
            ActorEnd(self);
            if (self->mOptions == 0xFFFF) {
                return self;
            }
            return NULL;
        }
        lbl_805577B0 = 0;
    }
    return self;
}
