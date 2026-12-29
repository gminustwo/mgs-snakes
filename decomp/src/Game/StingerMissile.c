#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BackBlast.h"
#include "Game/Blood.h"
#include "Game/Bullet.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LaunchSmoke.h"
#include "Game/LooseThing.h"
#include "Game/Map.h"
#include "Game/MissileSmoke.h"
#include "Game/Nikita.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SparkSplash.h"
#include "Game/Status.h"
#include "Game/StingerMissile.h"
#include "Game/StingerSight.h"
#include "Game/TailSmoke.h"
#include "Game/Walls.h"
#include "Game/WaterEntry.h"
#include "Sdk/MTX.h"

enum { kExplodes = 1 };             /* StingerMissile.mFlags */
enum { kFalls = 0, kIsLit = 1 };    /* StingerMissile.mState */
enum { kFollows = 0, kIsNear = 1, kHasPassed = 2 };     /* StingerMissile.mGoal */
enum { kWeaponStinger = 7 };

#define DOTS 32

typedef struct StingerMissile {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    Body mBody;                     /* 0x110 */
    Vec4 mTurns[9];                 /* 0x13C  for its bones, radians: the four fins at each end unfold */
    Lighting mLighting;             /* 0x1CC */
    u8 x24c_[4];
    Target mAttack;                 /* 0x250  the line it flew in this frame */
    LooseThing mThing;              /* 0x310 */
    s32 mLife;                      /* 0x324  frames left */
    s32 mFlags;                     /* 0x328 */
    Vec4* mAhead;                   /* 0x32C  a point far ahead of it at the start; not used */
    s32 mState;                     /* 0x330 */
    s32 mAge;                       /* 0x334 */
    s32 mStateAge;                  /* 0x338 */
    s32 mLitAge;                    /* 0x33C  -1: not lit yet */
    f32 mSpeed;                     /* 0x340  more than at the start */
    f32 x344_;
    s32 x348_;                      /* 0x348  sTurn */
    Angles x34c_;
    Angles x354_;
    Prim* mPrim;                    /* 0x35C  the light of its flame */
    f32 mStrength;                  /* 0x360  of that light */
    s32 mPull;                      /* 0x364  grows: how much it is drawn to the goal beside its flight */
    s8 mGoal;                       /* 0x368  kFollows ... */
    Matrix mTail;                   /* 0x36C */
    u8 mSmoke;                      /* 0x3AC  2: none yet, 0: it smokes, 1: it is gone (a guess) */
} StingerMissile;
CHECK_OFFSETOF(StingerMissile, mBody, 0x110);
CHECK_OFFSETOF(StingerMissile, mAttack, 0x250);
CHECK_OFFSETOF(StingerMissile, mLife, 0x324);
CHECK_OFFSETOF(StingerMissile, mPrim, 0x35C);
CHECK_OFFSETOF(StingerMissile, mSmoke, 0x3AC);
CHECK_SIZEOF(StingerMissile, 0x3B0);

static s32 sIsFlying;                           /* 8057FB70  no other one is made for a second */
static s32 sCount;                              /* 8057FB74 */
static Vec4 sStart;                             /* 8057FB7C  its first step, seen from the launcher */
static s32 sLife;                               /* 8057FB8C  these five are the script's */
static f32 sPull;                               /* 8057FB90 */
static f32 sFaster;                             /* 8057FB94 */
static f32 sSpeedMost;                          /* 8057FB98 */
static s32 sTurn;                               /* 8057FB9C  the most it turns in a frame */
static Vec4 sAhead;                             /* 8057FBA0 */
static Vec4 sFirstDots[DOTS];                   /* 8057FBB0  its flame while it lights up: longer */
static Vec4 sDots[DOTS];                        /* 8057FDB0 */


static void StingerMissileHits(Target* attack, Target* target, void* data) {
    StingerMissile* self = data;
    Vec4 middle;

    TargetMiddle(&middle, target);
    if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0xF, 0x84, 0x84)) {
        TargetForgetKind(attack, target);
    } else {
        self->mFlags |= kExplodes;
    }
}

/* No more than it can turn in a frame. */
#define LIMIT(x, y)                                                 \
    {                                                               \
        s32 dy = y;                                                 \
        s32 dx = x;                                                 \
                                                                    \
        length = SqrtAbs(dx * dx + dy * dy);                        \
        if (length > sTurn + self->mSpeed / 10.0f) {                \
            x = dx * sTurn / length;                                \
            y = dy * sTurn / length;                                \
        }                                                           \
    }

#define TURN(x, y)                                                  \
    control->mTurn.x += x;                                          \
    control->mTurn.y += y;                                          \
    control->mRotation = control->mTurn;                            \
    control->x30_ = 1

static void StingerMissileFollow(Control* control, Angles* goal, StingerMissile* self, s16* r6, Vec4* way) {
    Vec4 pull;
    f32 much;
    s16 x, y;
    s32 length;

    if (self->mPull < 450) {
        much = sPull * self->mPull / 600.0f;
    } else {
        much = sPull;
    }
    VecNormalize(way, &pull);
    PSVEC4Scale(&pull, &pull, much);
    PSVEC4Add(&control->mPosition, &pull, &control->mPosition);
    self->mPull += 5;
    if (self->mSpeed > sSpeedMost) {
        self->mSpeed = sSpeedMost;
    }
    x = goal->x - control->mTurn.x;
    y = goal->y - control->mTurn.y;
    if (x > 0x800) {
        x -= 0x1000;
    } else if (x < -0x800) {
        x += 0x1000;
    }
    if (y > 0x800) {
        y -= 0x1000;
    } else if (y < -0x800) {
        y += 0x1000;
    }
    switch (self->mGoal) {
    case kFollows:
        LIMIT(x, y);
        much = AbsF(way->x);
        much += AbsF(way->y);
        much += AbsF(way->z);
        if (much < 6000.0f) {
            self->mGoal = kIsNear;
        }
        if (PSVECDotProduct(&self->mControl.mStep, way) < 0.0f) {
            self->mGoal = kIsNear;
            break;
        }
        TURN(x, y);
        break;
    case kIsNear:
        if (PSVECDotProduct(&self->mControl.mStep, way) > 0.0f) {
            LIMIT(x, y);
            TURN(x, y);
        } else {
            self->mGoal = kHasPassed;
            if (self->mLife > 90) {
                self->mLife = 30;
            } else if (self->mLife > 40) {
                self->mLife = 12;
            } else {
                self->mLife = 0;
            }
        }
        break;
    }
    self->mSpeed += sFaster;
}

static Vec4 sLamp = {120.0f, 4000.0f, 500.0f, 0.0f};
static Vec4 sTail = {0.0f, 900.0f, 0.0f, 0.0f};
static Vec4 sMiddle = {0.0f, 120.0f, 60.0f, 0.0f};

#define UNFOLD(x, by)                                               \
    if (x > 0.0f) {                                                 \
        x -= by;                                                    \
    } else if (x < 0.0f) {                                          \
        x += by;                                                    \
    }

static void StingerMissileUpdate(StingerMissile* self) {
    Vec4 before, goal, way, v, offset, middle;
    Angles angles;
    s16 unused;
    s32 alpha;
    PrimSprite* sprite;
    Control* control;
    s32 buffer, i;
    Vec4* turn;
    Matrix lamp;

    if (GameStatus(0x28000000) || (self->mThing.mFlags & 1)) {
        ActorEnd(self);
        return;
    }
    MapSetCurrent(gAllMaps);
    if ((self->mThing.mFlags & 4) && lbl_80580968 != NULL) {
        lbl_80580968(&self->mBody.mObject->mMatrix, 0, &self->mControl.mStep, NameHash("stg_msl"), 1, 750.0f, 500.0f);
        ActorEnd(self);
        return;
    }
    if (WaterEntry(&self->mControl.mPosition, &self->mControl.mStep, 150.0f, 200.0f)) {
        self->mFlags |= kExplodes;
    }
    control = &self->mControl;
    before = self->mControl.mPosition;
    if (lbl_80580000 != NULL) {
        MatrixApply(&lbl_80580000->mMatrix, &lbl_80580000->mOffset, &offset);
        PSVEC4Add(&lbl_80580000->mPosition, &offset, &goal);
    } else {
        goal = before;
    }
    PSVEC4Subtract(&goal, &before, &way);
    fn_7F023170(control);
    middle = gPads[0].mButtons & kPadR1 ? lbl_7F493220 : sMiddle;
    PSVEC4Add(&self->mControl.mPosition, &middle, &middle);
    TransformMake(&middle, &self->mControl.mRotation);
    fn_7F0427FC(&self->mBody);
    LightsAt(&middle, &self->mLighting, NULL);
    if (self->mControl.mWallCount || --self->mLife <= 0) {
        self->mFlags |= kExplodes;
    }
    TargetSetLine(&self->mAttack, &before, &control->mPosition, gAllMaps);
    TargetAdd(&self->mAttack);
    if ((self->mFlags & kExplodes) || lbl_8057FB78) {
        fn_7F23B434(&before, 3, 1000, 2000, 40, 10, kWeaponStinger);
        ActorEnd(self);
        return;
    }
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformMove(&sTail);
    TransformGet2(&self->mTail);
    switch (self->mState) {
    case kFalls:
        self->mPrim->mHidden |= 3 * kPrimHidden;
        self->mLitAge = -1;
        control->mStep.y += kGravity * 0.2f;
        PSVEC4Scale(&control->mStep, &control->mStep, 0.996f);
        if (self->mStateAge > 15) {
            SoundPlayAt(0x4D, &control->mPosition, 1);
            self->mStateAge = 0;
            self->mState = kIsLit;
            self->mSmoke = 0;
            NewSparkSplash(&self->mTail, 50.0f);
            NewSparkSplash(&self->mTail, 150.0f);
        }
        break;
    case kIsLit:
        if (&goal == NULL) {         /* never: goal is a local */
            ActorEnd(self);
            return;
        }
        self->mLitAge++;
        if (self->mStateAge == 15) {
            ActorLink(self, NewTailSmoke(&self->mTail, &lbl_7F493220, 60, 128.0f));
        }
        if (self->mStateAge == 20) {
            v.z = v.x = 0.0f;
            v.y = 1.0f;
            TransformSet(&self->mTail);
            TransformDirections(&v, &v, 1);
            NewLaunchSmoke(&self->mTail.mRow[3], &v);
        }
        if (lbl_80580000 != NULL) {
            VecToAngles(&way, &angles);
            angles.x -= 0x400;
            StingerMissileFollow(control, &angles, self, &unused, &way);
        } else {
            self->mSpeed += sFaster;
            if (self->mSpeed > sSpeedMost) {
                self->mSpeed = sSpeedMost;
            }
        }
        v.x = sStart.x;
        v.y = sStart.y - self->mSpeed;
        v.z = sStart.z;
        TransformMake(&lbl_7F493220, &control->mRotation);
        TransformDirections(&v, &v, 1);
        control->mStep = v;
        break;
    }
    gStingerPlace = self->mControl.mPosition;
    self->mPrim->mHidden &= ~(3 * kPrimHidden);
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&self->mTail);
    sprite = self->mPrim->mVertices[buffer];
    if (self->mLitAge != -1) {
        f32 strength;

        self->mStrength -= 2.0f;
        self->mStrength = self->mStrength > 0.0f ? self->mStrength : 0.0f;
        strength = self->mStrength;
        alpha = 0.5f * (strength * Random01() + strength);
        if (self->mLitAge < 32) {
            TransformPoints(sFirstDots, self->mPrim->mPoints[buffer], DOTS);
            for (i = 0; i < DOTS; i++) {
                sprite->mWidth = sprite->mHeight = (32 - self->mLitAge) * ((DOTS - i) * 16) / 4 + 300;
                sprite->a = alpha * (DOTS - i) / 32 + 16;
                sprite++;
            }
            TransformSet(&self->mBody.mObject->mMatrix);
            TransformMove(&sLamp);
            TransformGet2(&lamp);
            LightAddPoint(&lamp.mRow[3], 800.0f, 1600.0f, 0xFFC440, 0x300);
        } else {
            TransformPoints(sDots, self->mPrim->mPoints[buffer], DOTS);
            for (i = 0; i < DOTS; i++) {
                sprite->mWidth = sprite->mHeight = (DOTS - i) * 16 + 300;
                sprite->a = alpha * (DOTS - i) / 32 + 16;
                sprite++;
            }
        }
    } else {
        TransformPoints(sDots, self->mPrim->mPoints[buffer], DOTS);
        for (i = 0; i < DOTS; i++) {
            sprite->mWidth = sprite->mHeight = 0;
            sprite->a = 0;
            sprite++;
        }
    }
    if (self->mAge == 0) {
        v.z = v.x = 0.0f;
        v.y = 1.0f;
        TransformSet(&self->mTail);
        TransformDirections(&v, &v, 1);
        NewLaunchSmoke(&self->mTail.mRow[3], &v);
    }
    if (self->mAge == 4) {
        v.z = v.x = 0.0f;
        v.y = -1.0f;
        TransformSet(&self->mTail);
        TransformDirections(&v, &v, 1);
        NewBackBlast(&self->mTail.mRow[3], &v);
    }
    if (self->mAge == 4) {
        NewBloodSpurt(&control->mPosition, &control->mRotation, (Vec*)&control->mStep);
    }
    if (self->mAge == 60) {
        sIsFlying = 0;
    }
    if (self->mAge > 35) {
        turn = &self->mTurns[1];
        for (i = 0; i < 4; i++) {
            UNFOLD(turn->x, 0.06f);
            UNFOLD(turn->y, 0.06f);
            UNFOLD(turn->z, 0.06f);
            turn++;
        }
        for (i = 0; i < 4; i++) {
            UNFOLD(turn->x, 0.12f);
            UNFOLD(turn->y, 0.12f);
            UNFOLD(turn->z, 0.12f);
            turn++;
        }
    }
    self->mAge++;
    self->mStateAge++;
}

static void StingerMissileEnd(StingerMissile* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    LooseThingRemove(&self->mThing);
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    if (--sCount <= 0 && sIsFlying) {
        sIsFlying = 0;
    }
    gMissilesFly &= ~1;
    self->mSmoke = 1;
}

static void StingerMissileMakePrim(StingerMissile* self, Prim* prim, Texture* texture, s32 count, s32 points) {
    PrimSprite* sprite;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->r = 8;
                sprite->g = 0x18;
                sprite->b = 0x20;
                sprite->a = 0;
                sprite++;
            }
        }
    }
    MemClear(prim->mPoints[0], 0x200);
    MemClear(prim->mPoints[1], 0x200);
}

static s32 StingerMissileInitControl(StingerMissile* self, Matrix* from, Control* owner) {
    Control* control = &self->mControl;
    Vec4 place;
    Vec4 step;
    Angles angles;

    if (fn_7F022FB4(control, kWeaponStinger, gCurrentMap, 0) < 0) {
        return -1;
    }
    TransformSet(from);
    TransformDirections(&sStart, &step, 1);
    VecToAngles(&step, &angles);
    MatrixGetPlace(from, &place);
    angles.x -= 0x400;
    ControlPlace(control, &place, &angles);
    control->mStep = step;
    control->mMapBit = gAllMaps;
    control->mMap = gAllGrounds;
    fn_7F023F7C(control, 200, 500, 500);
    control->x9c_ = 0x84;
    control->xb4_ = 0x4084;
    control->mFlags |= 0x102;
    return 0;
}

#define FIN(number, a, b, c)                                        \
    turn.x = a;                                                     \
    turn.y = b;                                                     \
    turn.z = c;                                                     \
    self->mTurns[number] = turn

static s32 StingerMissileInitBody(StingerMissile* self, Matrix* from) {
    Body* body = &self->mBody;
    Vec4 turn;

    fn_7F04272C(body, 0xA1607A, 2);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B20(body, &self->mLighting);
    body->mObject->mMatrix = *from;
    self->mTurns[0] = lbl_7F493220;
    FIN(1, -0.48f * 3.1415937f, 0.0f, 0.0f);
    FIN(2, 0.0f, 0.0f, 0.48f * 3.1415937f);
    FIN(3, 0.48f * 3.1415937f, 0.0f, 0.0f);
    FIN(4, 0.0f, 0.0f, -0.48f * 3.1415937f);
    FIN(5, 0.0f, 0.72f * 3.1415937f, 0.0f);
    self->mTurns[6] = turn;
    self->mTurns[7] = turn;
    self->mTurns[8] = turn;
    return 0;
}

static void StingerMissileInitTarget(StingerMissile* self) {
    Target* attack = &self->mAttack;

    TargetInit(attack, 0x5011001, gTextureSet, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(attack, 0x80000000000LL);
    TargetSetName(attack, kWeaponStinger);
    TargetSetFunc(attack, StingerMissileHits, self);
}

#define COUNT_SHOT()                                                \
    if (++gState->x168_ > 30000) {                                  \
        gState->x168_ = 30000;                                      \
    }                                                               \
    AmmoUse(kWeaponStinger, 1);                                     \
    NewPadVibrationTimed(NameHash("rai_stg_fire"), 0);              \
    fn_7F2568E4(kWeaponStinger)

static s32 StingerMissileInit(StingerMissile* self, Matrix* from, Control* owner, s32 r6, s32 r7) {
    Vec4 at;
    Vec4 place;
    Vec4 toWall;
    Texture* texture;
    Prim* prim;
    s32 i;

    MatrixGetPlace(from, &place);
    if (owner != NULL) {
        at = owner->mPosition;
        at.y = place.y;
        if (lbl_8057FB78 || fn_7F10B744(owner->mMap, &at, &place, 0xF, 0x84, 0x84) > 0) {
            f32 length;                 /* no room for it: it explodes at the wall */

            fn_7F10B7A4(&toWall);
            length = VecLength(&toWall);
            if (length > 5.0f) {
                VecSetLength(&toWall, &toWall, 0.0f, length - 5.0f);
            }
            PSVEC4Add(&at, &toWall, &toWall);
            fn_7F23B434(&toWall, 3, 1000, 2000, 40, 10, kWeaponStinger);
            COUNT_SHOT();
            return -1;
        }
    }
    if (StingerMissileInitControl(self, from, owner) < 0) {
        return -1;
    }
    if (StingerMissileInitBody(self, from) < 0) {
        return -1;
    }
    StingerMissileInitTarget(self);
    if (lbl_80580000 != NULL) {
        self->mLife = sLife;
    } else {
        self->mLife = sLife / 2;
    }
    self->mAge = 0;
    self->mStateAge = 0;
    self->mState = kFalls;
    self->mSpeed = 0.0f;
    self->x344_ = 0.0f;
    self->x348_ = sTurn;
    self->x34c_.x = Random() & 0x1000;
    self->x34c_.y = Random() & 0x1000;
    self->x34c_.z = 0;
    self->x354_.x = (Random() & 0xF) - 8;
    self->x354_.y = (Random() & 0xF) - 8;
    self->x354_.z = 0;
    self->mGoal = kFollows;
    texture = TextureFind(0xBA1EC);
    prim = self->mPrim = PrimNew(0xA0004, 1, DOTS, 0);
    if (prim == NULL) {
        return -1;
    }
    StingerMissileMakePrim(self, prim, texture, 1, DOTS);
    for (i = 0; i < DOTS; i++) {
        sDots[i].x = 0.0f;
        sDots[i].y = -300.0f + 800.0f / 31.0f * (DOTS - i);
        sDots[i].z = 0.0f;
        sFirstDots[i].x = 0.0f;
        sFirstDots[i].y = -300.0f + 2.0f * (800.0f / 31.0f * (DOTS - i));
        sFirstDots[i].z = 0.0f;
    }
    self->mStrength = 96.0f;
    self->mLitAge = -1;
    SoundPlayAt(0x4C, &self->mControl.mPosition, 1);
    NoiseMake(10, &self->mControl.mPosition, self->mControl.mMapBit);
    LooseThingInit(&self->mThing, kWeaponStinger, &self->mControl.mPosition, &self->mControl.mStep);
    LooseThingAdd(&self->mThing);
    gMissilesFly |= 1;
    gStingerPlace = self->mControl.mPosition;
    self->mSmoke = 2;
    {
        Vec4 speed;
        Vec4 color;
        Vec4 spread = {75.0f, 100.0f, 75.0f, 0.0f};

        speed.x = 0.0f;
        speed.y = 100.0f;
        speed.z = 460.0f;
        speed.w = 1.0f;
        color.x = 16.0f;
        color.y = 16.0f;
        color.z = 32.0f;
        color.w = 0.0f;
        ActorLink(self, fn_7F25ECA4(60, &self->mTail, &lbl_7F493220, &speed, &color, &spread, &self->mSmoke, 256.0f, 64.0f, 2.5f));
    }
    return 0;
}

void* NewStingerMissile(Matrix* from, Control* owner, s32 r5, s32 r6) {
    StingerMissile* self;

    if (sIsFlying) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(StingerMissile), 0);
    if (self != NULL) {
        Vec4 ahead;

        sIsFlying = 1;
        sCount++;
        ahead.x = 0.0f;
        ahead.y = -100000.0f;
        ahead.z = 0.0f;
        TransformSet(from);
        TransformPoints(&ahead, &sAhead, 1);
        self->mAhead = &sAhead;
        ActorSetFuncs(self, (ActorFunc)StingerMissileUpdate, (ActorFunc)StingerMissileEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StingerMissileInit(self, from, owner, r5, r6) < 0) {
            ActorEnd(self);
            return NULL;
        }
        COUNT_SHOT();
    }
    return self;
}

/* The script's command. */
void StingerMissileCommand(void) {
    sTurn = ScriptNumber('t', 32);
    sSpeedMost = ScriptNumber('m', 400);
    sFaster = ScriptNumber('p', 14) / 10.0f;
    sPull = ScriptNumber('d', 70);
    sLife = ScriptNumber('l', 180);
    ScriptFind('s');
    sStart.x = ScriptNextNumber();
    sStart.y = ScriptNextNumber();
    sStart.z = ScriptNextNumber();
}
