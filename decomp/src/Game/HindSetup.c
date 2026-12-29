#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HindBoss.h"
#include "Game/Map.h"

/* Makes the Hind of the fight from the script's options, and what happens when it is hit. */

const f32 kZoom = 2.0f;

/* What the script's numbers are multiplied with. */
#define kFrames 60                                              /* a second */
#define kDegree (4096.0f / 360.0f)
#define kMeter 1000.0f
#define kKilometersPerHour (1000000.0f / 3600.0f / kFrames)     /* mm a frame */

s32 AngleNormal(s32 angle) {
    while (angle < -0x800) {
        angle += 0x1000;
    }
    while (angle > 0x800) {
        angle -= 0x1000;
    }
    return angle;
}

static void ScriptReadList(char* at, s32* to) {
    s32 i = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        to[i] = ScriptValue(at);
        i++;
    }
}

static void HindPlaneMake(HindPlane* plane, Vec4* p, Vec4* q, Vec4* r) {
    Vec a, b, away;

    a.x = q->x - p->x;
    a.y = q->y - p->y;
    a.z = q->z - p->z;
    b.x = r->x - q->x;
    b.y = r->y - q->y;
    b.z = r->z - q->z;
    away.x = -p->x;
    away.y = -p->y;
    away.z = -p->z;
    plane->a = a.y * b.z - a.z * b.y;
    plane->b = a.z * b.x - a.x * b.z;
    plane->c = a.x * b.y - a.y * b.x;
    plane->d = plane->a * away.x + plane->b * away.y + plane->c * away.z;
}

/* Bullets do a third of what a missile does, and only a missile's worth of them takes a life. */
static void HindBossHit(Target* attack, Target* target, HindBoss* self) {
    if ((attack->mKind == 8 || attack->mKind == 0x10 || attack->mKind == 0x40000) && self->x710_ <= 0) {
        self->mLifeShare -= self->mHitShare / 3;
        if (self->mLifeShare < 0) {
            self->mLifeShare = 0;
        }
        self->mLifeBar.mLife = self->mLifeShare;
        self->x1578_ = 0;
        self->mBulletDamage += self->mHitShare / 3;
        if (self->mBulletDamage >= self->mHitShare) {
            self->mBulletDamage -= self->mHitShare;
            self->mLife--;
            self->x710_ = self->mHitPause;
            self->mTargets[0].mFlags &= ~0x200;
            self->mTargets[1].mFlags &= ~0x200;
            self->mTargets[2].mFlags &= ~0x200;
            self->mWasHit = 1;
            if (self->mScale < 10000.0f / 4096.0f) {
                self->mWasHit = 2;
            }
        }
    }
    if ((attack->mKind == 0x80 || attack->mKind == 0x20000) && self->x710_ <= 0) {
        if (self->mControl.mPosition.y > 0.0f || attack->mKind == 0x20000) {
            self->mLife--;
            self->mLifeShare -= self->mHitShare;
            if (self->mLifeShare < 0) {
                self->mLifeShare = 0;
            }
            self->x710_ = self->mHitPause;
            self->mTargets[0].mFlags &= ~0x200;
            self->mTargets[1].mFlags &= ~0x200;
            self->mTargets[2].mFlags &= ~0x200;
            self->mWasHit = 1;
            if (self->mScale < 10000.0f / 4096.0f) {
                self->mWasHit = 2;
            }
            self->mLifeBar.mLife = self->mLifeShare;
            self->x1578_ = 0;
        }
    }
}

const Vec4 kHindSize = {2000.0f, 2000.0f, 2500.0f, 1.0f};

/* These return NULL when the option has no more values. */
static char* ScriptReadScaled(f32* to, f32 scale) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = scale * ScriptValue(at);
    }
    return at;
}

static char* ScriptReadScaledInt(s32* to, f32 scale) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = scale * ScriptValue(at);
    }
    return at;
}

static char* ScriptReadScaledShort(s16* to, f32 scale) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = scale * ScriptValue(at);
    }
    return at;
}

static char* ScriptReadFloat(f32* to) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = ScriptValue(at);
    }
    return at;
}

static char* ScriptReadInt(s32* to) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = ScriptValue(at);
    }
    return at;
}

static char* ScriptReadShort(s16* to) {
    char* at = ScriptMore();

    if (at != NULL) {
        *to = ScriptValue(at);
    }
    return at;
}

static Vec4 sAttackSize = {5000.0f, 3000.0f, 5000.0f, 0.0f};
static Vec4 sAttackForce = {100.0f, 0.0f, 0.0f, 0.0f};

void* NewHindBoss(s32 name, s32 map) {
    HindBoss* self = ActorNew(6, 0x2000, sizeof(HindBoss), 0);
    u32 maps;
    s32 i;
    char* at;
    Vec4 a, b, c;
    Body* missile;

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)HindBossUpdate, (ActorFunc)HindBossEnd);
    if (fn_7F022FB4(&self->mControl, name, map, 0) < 0) {
        ActorEnd(self);
        return NULL;
    }
    self->mName = name;
    self->mStream = -1;
    maps = MapBit(MapNumber(MapsGrounds(map)));
    self->mLights[0].mPower[0] = 32.0f;
    self->mLights[0].mPower[1] = 32.0f;
    self->mLights[0].mPower[2] = 32.0f;
    if (ScriptFind('a') != NULL) {
        ScriptReadFloat(&self->mLights[0].mPower[0]);
        ScriptReadFloat(&self->mLights[0].mPower[1]);
        ScriptReadFloat(&self->mLights[0].mPower[2]);
    }
    self->mRotorTurns[0] = 233;
    self->mRotorTurns[1] = 205;
    if (ScriptFind('r') != NULL) {
        ScriptReadInt(&self->mRotorTurns[0]);
        ScriptReadInt(&self->mRotorTurns[1]);
    }
    if (ScriptFind('e') != NULL) {
        ScriptReadScaledInt(&self->x630_, 16.0f * kKilometersPerHour);
        ScriptReadScaledInt(&self->x634_, 16.0f / kFrames);
        ScriptReadScaledInt(&self->x638_, kDegree);
    }
    self->x650_ = 1;
    if (ScriptFind('d') != NULL) {
        if (ScriptReadInt(&self->mLife) != NULL) {
            self->mLifeMost = self->mLife;
            self->mHitShare = 1024 / self->mLifeMost + 1;
        }
        if (ScriptReadInt(&self->mHitPause) != NULL) {
            self->mHitPause++;
        }
        ScriptReadScaledInt(&self->x648_, 16.0f * kKilometersPerHour);
        ScriptReadScaledInt(&self->x64c_, 16.0f / kFrames);
        ScriptReadInt(&self->x650_);
        if (self->x650_ < 1) {
            self->x650_ = 1;
        }
    }
    if (ScriptFind('g') != NULL) {
        if (ScriptReadInt(&self->mGunPause) != NULL) {
            self->mGunPause++;
        }
        ScriptReadScaledInt(&self->x658_, kDegree);
        ScriptReadScaledInt(&self->x65c_, kDegree);
        ScriptReadInt(&self->x660_[0]);
        ScriptReadInt(&self->x660_[1]);
        ScriptReadInt(&self->x660_[2]);
        ScriptReadInt(&self->x660_[3]);
        ScriptReadScaledInt(&self->x670_, kMeter);
        ScriptReadScaledInt(&self->x674_, kKilometersPerHour);
    }
    if (ScriptFind('m') != NULL) {
        ScriptReadInt(&self->x678_);
        ScriptReadInt(&self->x67c_);
        if (ScriptReadInt(&self->x680_) != NULL) {
            self->x680_++;
        }
        ScriptReadScaledInt(&self->x684_, kDegree);
        ScriptReadScaledInt(&self->x688_, kDegree);
        ScriptReadInt(&self->x68c_);
        ScriptReadInt(&self->x690_);
        ScriptReadScaledInt(&self->x694_, kMeter);
        ScriptReadScaledInt(&self->x698_, kKilometersPerHour);
        at = ScriptMore();
        if (at != NULL && ScriptValue(at) == 1) {
            self->x69c_ = &gSnakePosition;
        }
    }
    if (ScriptFind('p') != NULL) {
        ScriptReadScaled(&self->mPlace.x, kMeter);
        ScriptReadScaled(&self->mPlace.y, kMeter);
        ScriptReadScaled(&self->mPlace.z, kMeter);
        self->mGoal = self->mPlace;
        self->mGoalEnd = self->mPlace;
        ScriptReadScaledShort(&self->mControl.mTurn.x, kDegree);
        ScriptReadScaledShort(&self->mControl.mTurn.y, kDegree);
        ScriptReadScaledShort(&self->mControl.mTurn.z, kDegree);
        at = ScriptMore();
        if (at != NULL) {
            Vec4 ahead = lbl_7F493220;

            TransformMake(&lbl_7F493220, &self->mControl.mTurn);
            ahead.z = 16.0f * (kKilometersPerHour * ScriptValue(at));
            TransformPoints(&ahead, &ahead, 1);
            self->x6e8_.x = ahead.x;
            self->x6e8_.y = ahead.y;
            self->x6e8_.z = ahead.z;
        }
        ScriptReadFloat(&self->x6a0_.w);
        ScriptReadScaled(&self->x6a0_.x, kMeter);
        ScriptReadScaled(&self->x6a0_.y, kMeter);
        ScriptReadScaled(&self->x6a0_.z, kMeter);
        ScriptReadShort(&self->x6b6_);
        ScriptReadScaledShort(&self->x6b0_[0], kDegree);
        ScriptReadScaledShort(&self->x6b0_[1], kDegree);
        ScriptReadScaledShort(&self->x6b0_[2], kDegree);
    }
    if (ScriptFind('b') != NULL) {
        ScriptReadInt(&self->x6b8_);
    }
    if (ScriptFind('w') != NULL) {
        ScriptReadScaledInt(&self->x6bc_, kMeter);
    }
    self->mScriptEnd = -1;
    if (ScriptFind('z') != NULL) {
        ScriptReadInt(&self->mScriptEnd);
    }
    self->mControl.mFlags |= 3;
    self->mControl.x30_ = 0;
    fn_7F024060(&self->mControl, 1);
    RadarAdd(&self->mMark, &self->mControl.mPosition, 0x11, map);
    self->mMark.xa_ = 2;
    fn_7F04272C(&self->mBody, 0x747828, 0x102);
    fn_7F042C1C(&self->mBody, self->mTurnsInRadians);
    fn_7F042B20(&self->mBody, &self->mLights[0]);
    fn_7F04272C(&self->mPartBodies[0], 0xCE62A, 0x102);
    fn_7F042B20(&self->mPartBodies[0], &self->mLights[1]);
    fn_7F042C1C(&self->mPartBodies[0], self->mPartTurns[0]);
    fn_7F04272C(&self->mPartBodies[1], 0xCE62A, 0x102);
    fn_7F042B20(&self->mPartBodies[1], &self->mLights[2]);
    fn_7F042C1C(&self->mPartBodies[1], self->mPartTurns[1]);
    self->mIsFirst = 1;
    self->mControl.mRotation.x = self->mControl.mTurn.x;
    self->mControl.mRotation.y = self->mControl.mTurn.y;
    self->mControl.mRotation.z = self->mControl.mTurn.z;
    self->x70c_ = self->x680_ / 2;
    self->xa98_ = self->mLifeShare = 1024;
    if (self->x6b8_ != 2) {
        for (i = 0; i < 3; i++) {       /* all three, three times */
            TargetInit(&self->mTargets[0], 0x2204201, maps, 2, (Vec4*)&kHindSize, &lbl_7F493220);
            TargetSetKind(&self->mTargets[0], 0x80);
            TargetInit(&self->mTargets[1], 0x2204201, maps, 2, (Vec4*)&kHindSize, &lbl_7F493220);
            TargetSetKind(&self->mTargets[1], 0x80);
            TargetInit(&self->mTargets[2], 0x2204201, maps, 2, (Vec4*)&kHindSize, &lbl_7F493220);
            TargetSetKind(&self->mTargets[2], 0x80);
        }
        fn_7F27E314(&self->mLifeBar, "HIND", 16, 180, 3, self->mLifeShare, self->mLifeShare, 0, 30, 10);
        fn_7F27E4C4(&self->mLifeBar, 2);
        fn_7F27E0C8(&self->mLifeBar);
        fn_7F27E638(&self->mLifeBar);
        for (i = 0; i < 3; i++) {
            TargetSetDamage(&self->mTargets[i], &self->mDamage, 1, self->mLifeShare, 0, 0, &lbl_7F493220);
            TargetSetFunc(&self->mTargets[i], (TargetFunc)HindBossHit, self);
            TargetAdd(&self->mTargets[i]);
        }
    } else {
        for (i = 0; i < 3; i++) {
            TargetInit(&self->mTargets[i], 0, maps, 2, (Vec4*)&kHindSize, &lbl_7F493220);
        }
    }
    self->mRotorSpeed = self->mRotorTurns[0] * 4096 / 60 / 30;
    self->mTailRotorSpeed = self->mRotorTurns[1] * 4096 / 60 / 30;
    {
        Object* object = self->mBody.mObject;

        self->mRoom = object->mModel->mMax.x - object->mModel->mMin.x > object->mModel->mMax.y - object->mModel->mMin.y
                         ? object->mModel->mMax.x - object->mModel->mMin.x
                         : object->mModel->mMax.y - object->mModel->mMin.y;
        self->mRoom = self->mRoom > self->mBody.mObject->mModel->mMax.z - self->mBody.mObject->mModel->mMin.z
                         ? self->mRoom
                         : self->mBody.mObject->mModel->mMax.z - self->mBody.mObject->mModel->mMin.z;
        self->mRoom /= 3;
        self->mRoom = 33200 - self->mRoom;
#define SIDE(plane, ax, ay, az, bx, by, bz, cx, cy, cz)               \
    a.x = ax; a.y = ay; a.z = az;                                     \
    b.x = bx; b.y = by; b.z = bz;                                     \
    c.x = cx; c.y = cy; c.z = cz;                                     \
    HindPlaneMake(plane, &a, &b, &c)
        SIDE(&self->mPlanes[0], -self->mRoom, 0.0f, 0.0f, -self->mRoom, 1.0f, 0.0f, -self->mRoom, 0.0f, 1.0f);
        SIDE(&self->mPlanes[1], self->mRoom, 0.0f, 0.0f, self->mRoom, 1.0f, 0.0f, self->mRoom, 0.0f, 1.0f);
        SIDE(&self->mPlanes[2], 0.0f, 0.0f, -self->mRoom, 0.0f, 1.0f, -self->mRoom, 1.0f, 0.0f, -self->mRoom);
        SIDE(&self->mPlanes[3], 0.0f, 0.0f, self->mRoom, 0.0f, 1.0f, self->mRoom, 1.0f, 0.0f, self->mRoom);
    }
    at = ScriptFind('v');
    if (at != NULL) {
        ScriptReadList(at, self->mTexts);
    }
    at = ScriptFind('c');
    if (at != NULL) {
        self->xb88_ = ScriptValue(at);
    } else {
        self->xb88_ = -1;
    }
    at = ScriptFind('s');
    if (at != NULL) {
        self->xb8c_ = ScriptValue(at);
    } else {
        self->xb8c_ = -1;
    }
    self->mSaid = 0;
    self->mSaidHit = 0;
    self->mMode = 0;
    self->mStep = 0;
    self->mAge = 0;
    self->mTime = 0;
    self->mCount = 0;
    self->mTime2 = 0;
    self->x86c_ = 0;
    self->mAngle = 0x600;
    self->mTurnsOn = 0;
    self->x850_ = 0;
    self->x854_ = 0;
    self->mIsOutside = 0;
    self->mEnding = 0;
    self->x8c8_ = lbl_7F493220;
    self->x710_ = 0;
    self->mMissileShown = 0;
    self->mMissileView = 0;
    self->mViewBefore = 0;
    self->mPassing = 0;
    self->xb70_ = 0;
    self->xb74_ = 0;
    self->mHurtTime = 10800;
    self->mReels = 0;
    self->mIsSilent = 0;
    self->mPassedAt = 0;
    self->xb7c_ = 0;
    self->xbf4_ = 0;
    self->xb80_ = NULL;
    self->mIsLow = 0;
    self->mIsAbove = -1;
    self->mPlayIsOver = 0;
    self->xc0c_ = 0;
    self->mBurstsLeft = RandomUnsigned(8) + 8;
    self->mHoldsFire = 0;
    self->xc18_ = 0;
    self->xc1c_ = 0;
    missile = &self->mMissile;
    fn_7F04272C(missile, 0xCE62A, 0x112);
    fn_7F042C1C(missile, self->mMissileTurns);
    fn_7F042B20(missile, &self->mMissileLight);
    TargetInit(&self->mBlast, 1, maps, 2, &sAttackSize, &lbl_7F493220);
    switch (gState->mDifficulty) {
    case 10:
    case 20:
    default:
        TargetSetDamage(&self->mBlast, &self->mBlastDamage, 7, 0x100, 0, 0, &sAttackForce);
        break;
    case 30:
        TargetSetDamage(&self->mBlast, &self->mBlastDamage, 7, 0x200, 0, 0, &sAttackForce);
        break;
    case 40:
        TargetSetDamage(&self->mBlast, &self->mBlastDamage, 7, 0x400, 0, 0, &sAttackForce);
        break;
    case 50:
        TargetSetDamage(&self->mBlast, &self->mBlastDamage, 7, 0x800, 0, 0, &sAttackForce);
        break;
    }
    self->x1578_ = 0;
    self->mCamera = fn_7F024B28(0xC76F86, 0);
    if (self->mCamera == NULL) {
        self->mCamera = CameraNew(0xC76F86, 0, 1, 0);
    }
    CameraSetKind(self->mCamera, 1, 0x402);
    CameraSetDistance(self->mCamera, 1000);
    CameraSetZoom(self->mCamera, kZoom);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mIsOn = 0;
    self->mCamera->mFramesIn = 0xFFFF;
    self->mCamera2 = fn_7F024B28(0x4106FB, 0);
    if (self->mCamera2 == NULL) {
        self->mCamera2 = CameraNew(0x4106FB, 0, 1, 0);
    }
    CameraSetKind(self->mCamera2, 1, 0x402);
    CameraSetDistance(self->mCamera2, 1000);
    CameraSetZoom(self->mCamera2, kZoom);
    CameraSetBlend(self->mCamera2, 0, 0, 0, 0);
    self->mCamera2->mIsOn = 0;
    self->mCamera2->mFramesIn = 0xFFFF;
    self->mEndsItself = 0;
    self->mBulletDamage = 0;
    self->mGunOff = 0;
    return self;
}


/* Something that burns at a place, from the script. The burning itself is another actor's work. */
typedef struct Flame {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    f32 mSize;                      /* 0x20 */
    Vec mPlace;                     /* 0x24 */
    u8 x30_[4];
    void* mFire;                    /* 0x34 */
    s8 mState;                      /* 0x38  the fire's */
} Flame;
CHECK_SIZEOF(Flame, 0x3C);


static s32 FlameInit(Flame* self, s32 name, s32 map) {
    if (ScriptFind('s') != NULL) {
        ScriptReadFloat(&self->mSize);
    }
    self->mPlace.x = 1.0f;
    if (ScriptFind('p') != NULL) {
        ScriptReadFloat(&self->mPlace.x);
        ScriptReadFloat(&self->mPlace.y);
        ScriptReadFloat(&self->mPlace.z);
    }
    self->mState = 0;
    self->mFire = fn_7F182160(&self->mPlace, &self->mState, self->mSize);
    if (self->mFire == NULL) {
        return 0;
    }
    return 1;
}

static void FlameUpdate(Flame* self) {
}

static void FlameEnd(Flame* self) {
    ActorEnd(self->mFire);
}

void* NewFlame(s32 name, s32 map) {
    Flame* self = ActorNew(6, 0x2000, sizeof(Flame), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)FlameUpdate, (ActorFunc)FlameEnd);
    if (FlameInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
