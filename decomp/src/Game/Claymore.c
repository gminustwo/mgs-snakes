#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Bullet.h"
#include "Game/Claymore.h"
#include "Game/ClaymoreBlast.h"
#include "Game/Control.h"
#include "Game/FloatingText.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LooseThing.h"
#include "Game/Map.h"
#include "Game/MovingWalls.h"
#include "Game/Radar.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/WaterEntry.h"
#include "Sdk/MTX.h"

/* A claymore: a mine that goes off when somebody comes before it. Snake can take it up by crawling over it. */

enum { kWeaponClaymore = 8, kThermalGoggles = 13, kGoneFrames = 60, kNotYetFrames = 60, kPickUpDistance = 650 };

enum {                              /* Claymore.mFlags */
    kClaymoreSnakes = 1,            /* laid by Snake */
    kClaymoreStages = 2,            /* there from the start: only seen with the goggles */
    kClaymoreDone = 0x20,
    kClaymoreTaken = 0x80,
    kClaymoreWentOff = 0x100,
    kClaymoreShot = 0x200,
    kClaymoreFull = 0x400           /* Snake was told that he can't take more */
};

typedef struct Claymore {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Lighting mLighting;             /* 0x05C */
    RadarMark mMark;                /* 0x0DC */
    Matrix mMatrix;                 /* 0x100 */
    Vec4 mFront;                    /* 0x140  the middle of what it watches */
    Vec4 mMiddle;                   /* 0x150 */
    Target mWatch;                  /* 0x160  an attack: whom it hits comes before the claymore */
    Target mTarget;                 /* 0x220  itself, for shots and explosions */
    TargetDamage mDamage;           /* 0x2E0 */
    ControlWall mFloor;             /* 0x300  what it is on */
    u8 x350_[4];
    s32 x354_;                      /* 0x354  1 */
    s32 mSide;                      /* 0x358 */
    s32 mMaps;                      /* 0x35C */
    s32 mFlags;                     /* 0x360 */
    s32 mWait;                      /* 0x364  frames until it goes off with another explosion */
    s32 mTurn;                      /* 0x368  in which of four frames it looks */
    s32 mFunction;                  /* 0x36C  of the script, called at its end; 0: none */
    s32 mTime;                      /* 0x370  above 0: frames until it is gone, below: until it works */
    s32 mName;                      /* 0x374 */
    s32 mYaw;                       /* 0x378 */
    s32 mBlastFlags;                /* 0x37C  2: another one goes off close by, so without a flash */
    LooseThing mThing;              /* 0x380 */
    Rider mRider;                   /* 0x394 */
    struct Claymore* mNextBlast;    /* 0x3A4  gClaymoreBlasts */
    u8 x3a8_[8];
} Claymore;
CHECK_SIZEOF(Claymore, 0x3B0);

u8 gClaymores;

extern s32 lbl_8057F950;            /* 1: Psycho Mantis sets them all off (Game/MantisBoss.c) */

s32 ScriptOptionPlace(char letter, Vec4* to);     /* reads a place from the script, 0: no such option */
s32 ScriptOptionAngles(char letter, Angles* to);   /* and angles */

static void ClaymoreBlast(Claymore* self) {
    Matrix at;
    Vec4 way;

    MapSetCurrent(self->mMaps);
    way = lbl_7F493220;
    way.x = 700.0f;
    at = self->mWatch.mMatrix;
    at.mRow[3] = self->mMiddle;
    SoundPlayAt(0xAF, &self->mFront, 1);
    NoiseMake(11, &self->mFront, gCurrentMap);
    if (self->mFlags & kClaymoreStages) {
        fn_7F259908(10, &at, &lbl_7F493220, &way, 128.0f, 10, 0x1000000000000000LL);
    } else if (self->mMatrix.mRow[3].y < lbl_80556DEC && lbl_8058096C != NULL) {
        lbl_8058096C(&self->mMatrix.mRow[3], self->mSide, 1000, 2000, 40, 10, kWeaponClaymore, self->mBlastFlags);
    } else {
        fn_7F2598DC(10, &at, &lbl_7F493220, &way, 128.0f, 10, self->mBlastFlags);
    }
}

/* Where it is, without the tilt of its model. */
static void ClaymoreGetMatrix(Matrix* to, Claymore* self) {
    Matrix at;
    Matrix turn;
    Angles tilt = {0, 0, 0x155, 0};

    at = self->mBody.mObject->mMatrix;
    MatrixSetPlace(&lbl_7F493220, &at);
    TransformMake(&lbl_7F493220, &tilt);
    TransformGet2(&turn);
    PSMTX44Concat(&turn, &at, &at);
    MatrixSetPlace(&self->mBody.mObject->mMatrix.mRow[3], &at);
    *to = at;
}

/* The floor it is on moves or goes. */
static void ClaymoreRide(void* thing, void* data, s32 value, s32 what) {
    Claymore* self = data;

    if (what & 0x1000) {
        ActorEnd(self);
    } else if (what & 0x2000) {
        self->mFlags |= kClaymoreDone | kClaymoreShot;
        RiderRemove(self->mFloor.mMoving, &self->mRider);
        self->mFloor.mMoving = NULL;
    } else {
        Matrix before;
        Matrix now;

        before = self->mMatrix;
        RiderMoveMatrix(thing, &before, &now);
        TransformSet(&now);
        TransformGet2(&self->mMatrix);
        TransformGet2(&self->mBody.mObject->mMatrix);
        ClaymoreGetMatrix(&now, self);
        TargetSetMatrix(&self->mWatch, &now, self->mMaps);
        TargetSetMatrix(&self->mTarget, &now, self->mMaps);
    }
}

static void ClaymoreAddBlast(Claymore* self);

/* Somebody came before it. */
static void ClaymoreWatchFunc(Target* attack, Target* target, void* data) {
    Claymore* self = data;

    if ((target->mFlags & 0x100000) || (self->mFlags & kClaymoreDone) || (self->mThing.mFlags & 5)) {
        TargetForgetKind(attack, target);
        return;
    }
    if (gSnakeControl != NULL && target->mName == gSnakeControl->mName && (gState->x126_ != 0 || SnakeStatus(0x2000, 0))) {
        if (attack->mKind == target->mKind) {
            target->mHit &= ~1LL;
        }
        target->mKind &= ~attack->mKind;
        return;
    }
    if (fn_7F10B744(gAllGrounds, &self->mMiddle, &target->mPosition, 0xF, 0x44, 0x44)) {
        target->mHit &= ~1LL;
        target->mKind &= ~attack->mKind;
        return;
    }
    ClaymoreAddBlast(self);
    ClaymoreBlast(self);
    self->mFlags |= kClaymoreWentOff | kClaymoreDone;
}

/* It is hit itself. */
static void ClaymoreTargetFunc(Target* attack, Target* target, void* data) {
    Claymore* self = data;

    if ((self->mFlags & kClaymoreDone) || attack->mKind == 0x40000000000LL || attack->mKind == 0x800 || attack->mKind == 0x400000000000LL ||
        attack->mKind == 0x400 || attack->mKind == 0x4000) {
        return;
    }
    if (self->mThing.mFlags & 5) {
        return;
    }
    self->mFlags |= kClaymoreDone;
    if (attack->mKind & 0x203E0) {
        self->mWait = 8;
        ClaymoreAddBlast(self);
    } else {
        self->mFlags |= kClaymoreShot;
    }
}

/* Puts it on the list of those that go off, or finds one there that is close. */
static void ClaymoreAddBlast(Claymore* self) {
    Vec4 here;
    Vec4 there;
    Vec4 way;
    Claymore* other;
    Claymore* last = NULL;

    here.x = self->mMatrix.mRow[3].x;
    here.y = self->mMatrix.mRow[3].y;
    here.z = self->mMatrix.mRow[3].z;
    other = gClaymoreBlasts;
    while (self->mBlastFlags == 0 && other != NULL) {
        there.x = other->mMatrix.mRow[3].x;
        there.y = other->mMatrix.mRow[3].y;
        there.z = other->mMatrix.mRow[3].z;
        VecSubtract(&here, &there, &way);
        if (VecLength(&way) < 1500.0f) {
            self->mBlastFlags = 2;
        }
        last = other;
        other = other->mNextBlast;
    }
    if (self->mBlastFlags == 0) {
        if (last != NULL) {
            last->mNextBlast = self;
        } else {
            gClaymoreBlasts = self;
        }
        self->mNextBlast = NULL;
    }
}

/* Tells the script how it ended: 0: with the stage, 1: it went off, 2: Snake took it. */
static void ClaymoreCallScript(Claymore* self) {
    if (self->mFunction > 0) {
        s32 values[3];
        ScriptArgs args;

        args.mCount = 3;
        args.mValues = values;
        values[0] = (self->mFlags & kClaymoreDone) != 0;
        if (values[0] == 1 && (self->mFlags & kClaymoreTaken)) {
            values[0] = 2;
        }
        values[1] = self->mName;
        values[2] = self->mTarget.mKind;
        GameScriptCall(self->mFunction, &args);
    }
}

/* 1: Snake crawls over it and takes it. */
static s32 ClaymorePickUp(Claymore* self) {
    GXColor color;
    s32 result;

    if (PlayHasStopped()) {
        return 0;
    }
    if (gSnakeControl != NULL && gState->x126_ == 2) {
        if (VecDistance(&self->mMiddle, &SnakeActorPtr->mObject->mMatrix.mRow[3]) < 650.0f) {
            result = AmmoTake(kWeaponClaymore, 1);
            if (result == 0) {
                color.r = color.g = color.b = 0xC4;
                color.a = 0x80;
                ActorUnlink(&self->mActor);
                NewFloatingText(&self->mMiddle, "CLAYMORE", color);
                SoundPlay(SoundPanAt(&self->mMiddle, 1), 0x3F, 0x16);
                return 1;
            } else if (result == 1) {
                color.r = 0xC4;
                color.g = color.b = 0x40;
                color.a = 0x80;
                if (!(self->mFlags & kClaymoreFull)) {
                    ActorUnlink(&self->mActor);
                    ActorLink(self, NewFloatingText(&self->mMiddle, "FULL", color));
                    SoundPlay(SoundPanAt(&self->mMiddle, 1), 0x3F, 0xB);
                }
                self->mBody.mObject->mFlags &= ~0x3000;
                self->mFlags |= kClaymoreFull;
            }
        } else {
            self->mFlags &= ~kClaymoreFull;
        }
    }
    return 0;
}

/* The direction of 1, 1, 1 from there: nobody uses it. */
#define CLAYMORE_WAY(self, way)                                              \
    way.x = way.y = way.z = way.w = 1.0f;                                    \
    MatrixApply(&(self)->mBody.mObject->mMatrix, &way, &way);                \
    VecNormalize(&way, &way)

static void ClaymoreUpdate(Claymore* self) {
    Vec4 way;

    MapSetCurrent(self->mMaps);
    if (self->mThing.mFlags & 1) {
        ActorEnd(self);
        return;
    }
    if (self->mThing.mFlags & 2) {
        self->mBody.mObject->mFlags |= 0x3000;
        return;
    }
    if (self->mTime < 0) {
        if (++self->mTime >= 0) {
            self->mTime = 0;
            self->mWatch.mSide = 3;
        }
    }
    if (self->mTime > 0) {
        if (self->mTime == kGoneFrames) {
            self->mTime /= 4;
        }
        if (self->mFlags & kClaymoreShot) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else if (self->mFlags & kClaymoreWentOff) {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
        if (self->mTime < kGoneFrames / 2) {
            self->mBody.mObject->mFlags |= 0x3000;
        }
        if (--self->mTime == 0) {
            ActorEnd(self);
        }
        return;
    }
    if (self->mFlags & kClaymoreStages) {
        if (self->mTime <= 0 && SnakeItemInUse() == kThermalGoggles) {
            self->mBody.mObject->mFlags &= ~0x3000;
        } else {
            self->mBody.mObject->mFlags |= 0x3000;
        }
    }
    if (self->mWait > 0) {
        if (--self->mWait == 0 && !(self->mThing.mFlags & 4)) {
            ActorUnlink(&self->mActor);
            CLAYMORE_WAY(self, way);
            TransformSet(&self->mBody.mObject->mMatrix);
            ClaymoreBlast(self);
            self->mTime = kGoneFrames;
            return;
        }
    }
    if (self->mFlags & kClaymoreWentOff) {
        ActorUnlink(&self->mActor);
        CLAYMORE_WAY(self, way);
        NoiseMake(11, &self->mFront, gCurrentMap);
        self->mTime = kGoneFrames;
        return;
    }
    if ((self->mFlags & kClaymoreShot) || lbl_8057F950) {
        ActorUnlink(&self->mActor);
        CLAYMORE_WAY(self, way);
        ClaymoreBlast(self);
        self->mTime = kGoneFrames;
        return;
    }
    if (ClaymorePickUp(self)) {
        self->mFlags |= kClaymoreDone | kClaymoreTaken;
        ActorEnd(self);
        self->mTime = kGoneFrames;
        return;
    }
    if (gFrames % 4 == self->mTurn && fn_7F2BBB3C() && !fn_7F2BBBE0()) {
        TargetAdd(&self->mWatch);
    }
}

static void ClaymoreEnd(Claymore* self) {
    ClaymoreCallScript(self);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    RadarRemove(&self->mMark);
    LooseThingRemove(&self->mThing);
    if (WallIsMoving(&self->mFloor)) {
        RiderRemove(self->mFloor.mMoving, &self->mRider);
    }
    gClaymores--;
}

static void ClaymoreMakeTargets(Claymore* self) {
    Matrix at;
    Vec4 size;
    Vec4 offset;
    Target* target;

    ClaymoreGetMatrix(&at, self);
    target = &self->mWatch;
    size.x = 400.0f;
    size.y = 400.0f;
    size.z = 800.0f;
    offset.x = -550.0f;
    offset.y = -200.0f;
    offset.z = 450.0f;
    offset.w = 0.0f;
    if (self->mFlags & kClaymoreStages) {
        TargetInit(target, 0x1105001, 0, 3, &size, &offset);
    } else {
        offset.x = -850.0f;
        TargetInit(target, 0x1105001, 0, 2, &size, &offset);
        self->mTime = -kNotYetFrames;
    }
    TargetSetMatrix(target, &at, gCurrentMap);
    TargetSetDamage(target, &self->mDamage, 0, 0, 0, 0, &lbl_7F493220);
    TargetSetKind(target, 0x80000000000LL);
    TargetSetName(target, kWeaponClaymore);
    TargetSetFunc(target, ClaymoreWatchFunc, self);
    MatrixApply(&target->mMatrix, &offset, &offset);
    PSVEC4Add(&target->mPosition, &offset, &self->mFront);

    target = &self->mTarget;
    size.x = 25.0f;
    size.y = 150.0f;
    size.z = 80.0f;
    offset.x = -15.0f;
    offset.y = -200.0f;
    offset.z = 0.0f;
    offset.w = 0.0f;
    TargetInit(target, 0x2104011, 0, 3, &size, &offset);
    TargetSetMatrix(target, &at, gCurrentMap);
    TargetSetDamage(target, &self->mDamage, 0, 0, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, ClaymoreTargetFunc, self);
    TargetAdd(target);
    MatrixApply(&target->mMatrix, &offset, &offset);
    PSVEC4Add(&target->mPosition, &offset, &self->mMiddle);
    self->mYaw = YawTo(&self->mMiddle, &self->mFront);
}

/* a guess: how large it is shown */
static void MarkSetScale(RadarMark* mark, f32 scale) {
    mark->x10_ = 1.0f / scale;
}

static void ClaymoreMakeMark(Claymore* self, const Matrix* at, s32 maps) {
    RadarAdd(&self->mMark, &self->mMiddle, 8, maps);
    fn_7F041A9C(&self->mMark, self->mYaw, 0x400, 2200.0f, 3);
    fn_7F03C1DC(&self->mMark, 2000.0f, -2000.0f);
    MarkSetScale(&self->mMark, 1.0f);
    fn_7F03C1BC(&self->mMark, 0x103);
}

static s32 ClaymoreInit(Claymore* self, s32 name, Matrix* at, ControlWall* floor, s32 r7) {
    Vec4 place;
    s32 places[2];
    s32 maps, shown;

    self->mMatrix = *at;
    self->mSide = 3;
    self->x354_ = 1;
    self->mFlags = kClaymoreSnakes;
    self->mFloor = *floor;
    fn_7F04272C(&self->mBody, 0x174A1, 0x132);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F042B20(&self->mBody, &self->mLighting);
    TransformSet(at);
    switch (fn_7F022504()) {
    case 5:
    case 13:
    case 38:
    case 39:
        ObjectSetKind(self->mBody.mObject, 3);
        break;
    }
    TransformGet2(&self->mBody.mObject->mMatrix);
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    LightsAt(&place, &self->mLighting, &self->mBody.mObject->mLights);
    ClaymoreMakeTargets(self);
    ClaymoreMakeMark(self, at, gCurrentMap);
    PlacesBeside(&self->mMiddle, 0, 100, places);
    maps = MapBit(PlaceMap(places[0]));
    maps |= MapBit(PlaceMap(places[1]));
    shown = GroundsMaps(maps);
    ObjectUseTextures(self->mBody.mObject, shown);
    if (WallIsMoving(&self->mFloor)) {
        RiderAdd(self->mFloor.mMoving, &self->mRider, ClaymoreRide, self, 0);
    }
    self->mMaps = gCurrentMap;
    self->mThing.mKind = kWeaponClaymore;
    self->mThing.mPosition = &self->mMiddle;
    self->mThing.mFlags = 0;
    LooseThingAdd(&self->mThing);
    self->mTurn = gClaymores % 4;
    gClaymores++;
    self->mBlastFlags = 0;
    self->mNextBlast = NULL;
    return 0;
}

void* NewClaymore(Matrix* at, s32 name, ControlWall* floor, s32 r6) {
    Claymore* self = ActorNew(8, 0x2000, sizeof(Claymore), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ClaymoreUpdate, (ActorFunc)ClaymoreEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ClaymoreInit(self, name, at, floor, r6) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (gState->x168_ < 30000) {
            gState->x168_++;
        }
        fn_7F2568E4(kWeaponClaymore);
    }
    return self;
}

static s32 StageClaymoreInit(Claymore* self, s32 name, s32 maps) {
    ControlWall floors[2];
    Matrix at;
    Vec4 place;
    Vec4 offset = {-15.0f, 200.0f, 135.0f, 0.0f};
    Angles turn;
    s32 kinds[2];

    self->mName = name;
    ScriptOptionPlace('p', &place);
    ScriptOptionAngles('r', &turn);
    self->mFunction = ScriptNumber('O', 0);
    turn.x -= 0x400;
    turn.y += 0x800;
    turn.z -= 0x555;
    TransformMake(&place, &turn);
    TransformMove(&offset);
    TransformGet2(&at);
    MatrixGetPlace(&at, &place);
    fn_7F04272C(&self->mBody, 0x174A1, 0x132);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    ObjectUseTextures(self->mBody.mObject, maps);
    self->mBody.mTextureSet = maps;
    fn_7F042B20(&self->mBody, &self->mLighting);
    TransformGet2(&self->mBody.mObject->mMatrix);
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    switch (fn_7F022504()) {
    case 13:
        ObjectSetKind(self->mBody.mObject, 3);
        break;
    }
    LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
    self->mMatrix = at;
    self->mSide = 3;
    self->x354_ = 1;
    self->mFlags = kClaymoreStages;
    if (fn_7F106A30(MapsGrounds(maps), &place, 0xF, 0x404) & 1) {
        fn_7F106DDC(floors, kinds);
        self->mFloor = floors[0];
        if (WallIsMoving(&self->mFloor)) {
            RiderAdd(self->mFloor.mMoving, &self->mRider, ClaymoreRide, self, 0);
        }
    }
    ClaymoreMakeTargets(self);
    ClaymoreMakeMark(self, &at, maps);
    self->mMaps = maps;
    self->mThing.mKind = kWeaponClaymore;
    self->mThing.mPosition = &self->mMiddle;
    self->mThing.mFlags = 0;
    LooseThingAdd(&self->mThing);
    self->mTurn = gClaymores % 4;
    gClaymores++;
    self->mBlastFlags = 0;
    self->mBody.mObject->mFlags |= 0x3000;
    self->mNextBlast = NULL;
    return 0;
}

void* NewStageClaymore(s32 name, s32 maps) {
    Claymore* self = ActorNew(8, 0x2000, sizeof(Claymore), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ClaymoreUpdate, (ActorFunc)ClaymoreEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StageClaymoreInit(self, name, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
