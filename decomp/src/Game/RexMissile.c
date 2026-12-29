#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Rex.h"
#include "Game/RexMissile.h"
#include "Game/RexMissileTrail.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"

/* A missile of Rex's. It flies straight at first, then turns towards Snake, more and more until its fuel is gone. It bursts at walls, when
 * it hits somebody and when it is shot. */

typedef struct RexMissile {
    Actor mActor;                   /* 0x000 */
    s32 mMap;                       /* 0x030 */
    Body mBody;                     /* 0x034 */
    Lighting mLighting;             /* 0x060 */
    Matrix mMatrix;                 /* 0x0E0  its place and where it points */
    s32 mSpeed;                     /* 0x120 */
    Vec mGoal;                      /* 0x124 */
    u8 x130_[0x14];
    Vec4 mPlace;                    /* 0x144 */
    Vec4 mStep;                     /* 0x154 */
    f32 mTurn;                      /* 0x164  how far it can turn in a frame, 4096 a turn */
    s32 mWave;                      /* 0x168  its speed changes by the sine of this */
    s32 mAge;                       /* 0x16C */
    s32 mTimeGone;                  /* 0x170  frames that it stays after it has burst, -1: it flies */
    s32 mSoundTime;                 /* 0x174  counts up to the sound of its flight */
    s32 x178_;
    u8 x17c_[4];
    Target mTarget;                 /* 0x180 */
    u8 x240_[0x20];
    s32 mIsHit;                     /* 0x260 */
    u8 mSmoke;                      /* 0x264  3: may go (a guess, as TankShell's) */
    s32 mForce;                     /* 0x268  of the explosion (a guess) */
    void* mFlame;                   /* 0x26C  an actor */
} RexMissile;
CHECK_OFFSETOF(RexMissile, mTarget, 0x180);
CHECK_SIZEOF(RexMissile, 0x270);

static f32 sFirstTurn = 0.0153398085f;
static s32 sTurnsFrom = 20;
static s32 sTurnsUntil = 35;
static f32 sTurnMost = 25.0f;
static f32 sTurnMore = 4.0f;
static f32 sTurnLess = 1.0f;
static f32 sSpeed = 300.0f;
static Vec4 sRoom[2] = {            /* where it needs no walls to be looked for. Nothing is inside: a sign was forgotten in the second x */
    {15500.0f, 20000.0f, 26500.0f, 0.0f},
    {15500.0f, 0.0f, -26000.0f, 0.0f},
};
static Vec4 sAhead = {0.0f, 0.0f, 0.0f, 0.0f};
static f32 sTurnLast;

static void RexMissileUpdate(RexMissile* self) {
    Matrix at;
    Mtx mtx;
    Vec4 to, from;
    Vec way, ahead;
    Vec4 turn, now, turned, goal;
    Map* map;
    f32 dx, dz;
    s32 age;
    s32 hitsWall = 0;
    Vec4* next;

    MapSetCurrent(self->mMap);
    map = MapOfBits(self->mMap);
    if (self->mTimeGone == -1) {
        if (!self->mIsHit) {
            TargetSetPlace(&self->mTarget, &self->mPlace, gCurrentMap);
            TargetAdd(&self->mTarget);
        }
        from = self->mPlace;
        next = &to;
        PSVEC4Add(&from, &self->mStep, next);
        if (self->mPlace.x < sRoom[0].x && self->mPlace.y < sRoom[0].y && self->mPlace.z < sRoom[0].z
            && self->mPlace.x > sRoom[1].x && self->mPlace.y > sRoom[1].y && self->mPlace.z > sRoom[1].z) {
            self->mPlace = to;
        } else if (fn_7F10B744(map->mGround, &from, next, 0xF, 0x84, 0x84)) {
            fn_7F10B7C4(&self->mPlace);
            hitsWall = 1;
        } else {
            self->mPlace = to;
        }
        self->mMatrix.mRow[3].x = self->mPlace.x;
        self->mMatrix.mRow[3].y = self->mPlace.y;
        self->mMatrix.mRow[3].z = self->mPlace.z;
        TransformSet(&self->mMatrix);
        fn_7F0427FC(&self->mBody);
        if (hitsWall > 0 || self->mIsHit > 0) {
            self->mSmoke = 3;
            self->mTarget.mPosition = self->mPlace;
            if (self->mPlace.y < 10.0f) {
                self->mPlace.y = 10.0f;
            }
            fn_7F23B434(&self->mPlace, 1, 2500, 2000, self->mForce, 0, 7);
            if (self->mFlame != NULL) {
                ActorSendToChildren(self, 0x4665DC01, 0);
                ActorUnlink(self->mActor.mChild);
            }
            self->mBody.mObject->mFlags |= 0x3000;
            self->mTimeGone = 32;
            if (hitsWall == 1 && self->mPlace.y < 100.0f) {
                at = lbl_7F471C90;
                at.mRow[3].x = self->mMatrix.mRow[3].x;
                at.mRow[3].y = self->mMatrix.mRow[3].y;
                at.mRow[3].z = self->mMatrix.mRow[3].z;
                fn_7F0CB0B0(&at, 4000);
            }
        } else {
            sAhead.z = self->mSpeed + AngleSin(self->mWave) * 50 / 4096;
            TransformDirections(&sAhead, &self->mStep, 1);
            self->mStep.y -= 20.0f;
            self->mSpeed = EaseStep(self->mSpeed, sSpeed, 10);
            if (!(gGameStatus & 0x10)) {
                self->mGoal.x = gSnakePosition.x;
                self->mGoal.y = gSnakePosition.y;
                self->mGoal.z = gSnakePosition.z;
            }
            {                       /* turns towards the goal */
                Vec up = {0.0f, 1.0f, 0.0f};

                way.x = self->mGoal.x - self->mMatrix.mRow[3].x;
                way.y = self->mGoal.y - self->mMatrix.mRow[3].y;
                way.z = self->mGoal.z - self->mMatrix.mRow[3].z;
                SqrtAbs(PSVECDotProduct(&way, &way));
                ahead.x = self->mMatrix.mRow[2].x;
                ahead.y = self->mMatrix.mRow[2].y;
                ahead.z = self->mMatrix.mRow[2].z;
                fn_7F115334(&ahead, &way, &up, &turn);
                MatrixToMtx(&self->mMatrix, mtx);
                C_QUATMtx(&now, mtx);
                fn_7F114D04(&turn, &now, &goal);
                fn_7F11514C(&now, &goal, &turned, fn_7F1150B4(&now, &goal, 3.1415927f * self->mTurn / 2048.0f));
                PSMTXQuat(mtx, &turned);
                fn_7F114E84(mtx, &self->mMatrix);
            }
            self->mMatrix.mRow[3].x = self->mPlace.x;
            self->mMatrix.mRow[3].y = self->mPlace.y;
            self->mMatrix.mRow[3].z = self->mPlace.z;
            age = self->mAge++;
            if (age >= sTurnsFrom) {
                if (age < sTurnsUntil) {
                    self->mTurn = EaseFStep(self->mTurn, sTurnMost, sTurnMore);
                } else {
                    self->mTurn = EaseFStep(self->mTurn, sTurnLast, sTurnLess);
                }
            }
            if (++self->mSoundTime > 0) {
                self->mSoundTime = -90000;
            }
            if (self->mSoundTime == 0) {
                SoundPlayScaled(0x6E7, &self->mPlace, 1, 1.5f);
            }
            self->mWave += 50;
            dx = gSnakePosition.x - self->mPlace.x;
            dz = gSnakePosition.z - self->mPlace.z;
            if (AbsF(dx) < 12000.0f && AbsF(dz) < 12000.0f) {
                lbl_80558E94 = 45;
            }
        }
    } else if (self->mTimeGone == 0) {
        ActorEnd(self);
    } else {
        self->mTimeGone--;
    }
}

static void RexMissileEnd(RexMissile* self) {
    fn_7F042AAC(&self->mBody);
}

static void RexMissileHit(Target* attack, Target* target, void* data) {
    ((RexMissile*)data)->mIsHit = 1;
}

static s32 RexMissileInit(RexMissile* self, Matrix* from, Vec4* to, s32 r6, s32 force) {
    Matrix matrix;
    Vec4 size;
    Vec4 turn;
    Vec4* angles = &turn;
    Body* body = &self->mBody;

    fn_7F04272C(body, 0xB15EE4, 0x12);
    fn_7F042B20(body, &self->mLighting);
    angles->x = 3.1415927f * RandomSigned(32) / 2048.0f;
    angles->y = 3.1415927f * RandomSigned(32) / 2048.0f;
    angles->z = 3.1415927f * RandomSigned(32) / 2048.0f;
    MatrixTurnZ(&kIdentity, &matrix, angles->z);
    MatrixTurnY(&matrix, &matrix, angles->y);
    MatrixTurnX(&matrix, &matrix, angles->x);
    PSMTX44Concat(&matrix, from, &self->mMatrix);
    self->mPlace.x = from->mRow[3].x;
    self->mPlace.y = from->mRow[3].y;
    self->mPlace.z = from->mRow[3].z;
    self->mMatrix.mRow[3].x = from->mRow[3].x;
    self->mMatrix.mRow[3].y = from->mRow[3].y;
    self->mMatrix.mRow[3].z = from->mRow[3].z;
    TransformSet(&self->mMatrix);
    fn_7F0427FC(&self->mBody);
    self->mGoal.x = to->x / 4.0f;
    self->mGoal.y = to->y / 4.0f;
    self->mGoal.z = to->z / 4.0f;
    PSVEC4Subtract(&self->mBody.mObject->mMax, &self->mBody.mObject->mMin, &size);
    TargetInit(&self->mTarget, 0x1005001, self->mMap, 1, &size, &lbl_7F493220);
    TargetSetKind(&self->mTarget, 0x203E0);
    TargetSetFunc(&self->mTarget, RexMissileHit, self);
    TargetSetPlace(&self->mTarget, &self->mPlace, gCurrentMap);
    TargetAdd(&self->mTarget);
    self->mMap = gCurrentMap;
    self->mSpeed = RandomUnsigned(64) + 40;
    self->mWave = RandomUnsigned(1024);
    self->mTurn = sFirstTurn;
    self->mSoundTime = -30;
    self->mAge = 0;
    self->mForce = force;
    self->mIsHit = 0;
    self->x178_ = r6;
    SoundPlayScaled(0x6E6, &self->mPlace, 1, 2.0f);
    self->mSmoke = 0;
    self->mFlame = NewRexMissileTrail(&self->mBody.mObject->mMatrix);
    if (self->mFlame != NULL) {
        ActorLink(self, self->mFlame);
    }
    self->mTimeGone = -1;
    return 0;
}

void* NewRexMissile(Matrix* from, Vec4* to, s32 r5, s32 force) {
    RexMissile* self = ActorNew(6, 0x2000, sizeof(RexMissile), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RexMissileUpdate, (ActorFunc)RexMissileEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RexMissileInit(self, from, to, r5, force) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
