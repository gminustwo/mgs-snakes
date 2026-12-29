#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Cartridges.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Escort.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GunShots.h"
#include "Game/HitEffects.h"
#include "Game/Items.h"
#include "Game/LampGlow.h"
#include "Game/Map.h"
#include "Game/Nikita.h"
#include "Game/Radar.h"
#include "Game/Raven.h"
#include "Game/SmokeStrip.h"
#include "Game/SmokeTrail.h"
#include "Game/SoundPlace.h"
#include "Game/SparkShower.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Game/WatchCamera.h"
#include "Game/Watcher.h"
#include "Game/WatcherList.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The surveillance cameras: they swing from side to side, call the alarm when they see Snake or a guard who isn't well, are disturbed by
   chaff, burn when they are shot, and the last kind shoots. Times run on by 5 a frame. What the guards know is in Game/SquadCommand.c. */

enum {                              /* mKind */
    kCameraPlain = 0,
    kCameraSecond = 1,              /* another model */
    kCameraGun = 2                  /* "gcm" */
};

enum {                              /* mMode; the names of the last ones are guesses */
    kSwings = 0,
    kBroken = 1,
    kSeesSnake = 2,
    kDisturbed = 3,                 /* by chaff: GameStatus(0x10) */
    kLooksAtGuard = 4,
    kShoots = 5,
    kAlarmed = 6,
    kSeesAlly = 7,
    kSentTo = 8,                    /* nothing sets this one */
    kTold = 9                       /* a message told it to look at the ally */
};

enum {                              /* CameraSight.mSeen; most are guesses */
    kSeesHim = 1,
    kSeesBox = 2,                   /* he has item 6 in his hand */
    kSeesHimCrawl = 4,
    kSeesHimMove = 8,
    kSeesHimAct = 0x10,
    kSeesHimOften = 0x20,
    kSeesHisZone = 0x40,            /* a wall is between them */
    kSeesTheAlly = 0x80,
    kSeesNikita = 0x80000000
};

enum { kNever = 9999, kPartHead = 1, kHiddenParts = 0x3000, kStep = 5 };

enum { kBoxHead, kBoxLens, kBoxExtra, kBoxNeck, kBoxStand, kBoxes };        /* mTargets; what they stand for is a guess */

typedef struct WatchCamera {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Model* mBrokenModel;            /* 0x05C */
    Control mControl;               /* 0x060 */
    u8 x140_[0xB0];
    Lighting mLighting;             /* 0x1F0 */
    Matrix mGun;                    /* 0x270 */
    Vec4 mPosition;                 /* 0x2B0 */
    Vec4 mEye;                      /* 0x2C0 */
    Vec4 mBelow;                    /* 0x2D0  1880 below: where the radar shows it */
    Angles mStart;                  /* 0x2E0 */
    void* mMarks;                   /* 0x2E8 */
    s32 mNumber;                    /* 0x2EC  for the reports */
    s32 mJerkTime;                  /* 0x2F0 */
    s32 mReported;                  /* 0x2F4  the guard's name */
    s32 mWasShot;                   /* 0x2F8  1: it counts for Snake */
    s32 mTurnSound;                 /* 0x2FC */
    s32 mJerkSound;                 /* 0x300 */
    s32 mSoundTime;                 /* 0x304 */
    s32 mUrgency;                   /* 0x308  of its mode: only one with less may take its place */
    s32 mHurt;                      /* 0x30C  1: broken, 2: blown up */
    s32 mTime;                      /* 0x310 */
    s32 mLostTime;                  /* 0x314  since it saw anybody */
    s32 mLooksAtFound;              /* 0x318  1: at mSight.mFoundAt, 0: at mSight.mTo */
    s32 mMap;                       /* 0x31C */
    s32 mName;                      /* 0x320 */
    s32 mIsOff;                     /* 0x324  bit 0 */
    s32 mSwing;                     /* 0x328  how far to each side, */
    s32 mSwingAlarm;                /* 0x32C  in an alarm */
    s32 mYaw;                       /* 0x330  from mMiddle */
    s32 mSwingBack;                 /* 0x334 */
    s32 mSwingWait;                 /* 0x338  frames at each end */
    f32 mRanges[4];                 /* 0x33C  how far it sees; the second one in an alarm */
    Angles mField;                  /* 0x34C */
    s8 mKind;                       /* 0x354 */
    s32 mMiddle;                    /* 0x358 */
    CameraSight mSight;             /* 0x35C */
    RadarMark mRadar;               /* 0x3A8 */
    u16 mWait;                      /* 0x3CC */
    u16 mJerkWait;                  /* 0x3CE */
    s16 mJerkX, mJerkY;             /* 0x3D0 */
    u8 x3d4_[0xC];
    Target mTargets[kBoxes];        /* 0x3E0 */
    Vec4 mLamp;                     /* 0x7A0  its lamp's color */
    s32 x7b0_;
    s32 x7b4_;
    s32 mScript;                    /* 0x7B8  option 'e': run when it breaks */
    s32 mShots;                     /* 0x7BC  100 for each one that is left, the rest is a wait */
    s32 mState;                     /* 0x7C0  option 's': 1: broken, 2: blown up */
    s32 mHasFired;                  /* 0x7C4 */
    s32 mNikitaTime;                /* 0x7C8  how long it has seen the Nikita, */
    s32 mNikitaMost;                /* 0x7CC  option 'n': how long until it is shot down */
    s32 mYawBefore;                 /* 0x7D0 */
    s32 mSparkTime;                 /* 0x7D4 */
    u8 x7d8_;
    s8 mMode;                       /* 0x7D9 */
    s8 mStep;                       /* 0x7DA */
    s8 x7db_, x7dc_;
    s32 mCall;                      /* 0x7E0  option 'O': the script's function that is called once when it sees Snake */
    s32 mTold;                      /* 0x7E4  1: message 3 came */
    WatcherSquad* mSquad;           /* 0x7E8 */
    s32 x7ec_;
} WatchCamera;
CHECK_SIZEOF(WatchCamera, 0x7F0);
CHECK_OFFSETOF(WatchCamera, mSight, 0x35C);
CHECK_OFFSETOF(WatchCamera, mTargets, 0x3E0);
CHECK_OFFSETOF(WatchCamera, mCall, 0x7E0);

extern struct SoundRange* const lbl_7F47F7D8[4];

static Vec4 sSearched;              /* 8057F6C0  where all search */
static s32 sDisturbed;              /* 8057F6D0  how long the chaff still works */

static void CameraSetMode(WatchCamera* self, s32 mode);
static void CameraSetStep(WatchCamera* self, s32 step);
static s32 CameraStepTime(void);

/* Keeps an angle of 0 to 4095 between -below and above. */
static void AngleLimit(s16* angle, s32 above, s32 below) {
    if (*angle > above && *angle < 0x800) {
        *angle = above;
    } else if (*angle < 0x1000 - below && *angle >= 0x800) {
        *angle = 0x1000 - below;
    }
}

/* Keeps the way from the middle within most. If it would turn by nearly half a circle at once it goes by half of it. */
static void SwingLimit(Angles* turn, s32 middle, s32 most, s16 now) {
    s16 from; s32 least;

    least = -most;
    turn->y -= middle;
    from = now - middle;
    if (turn->y >= 0x800) {
        turn->y -= 0x1000;
    } else if (turn->y <= -0x800) {
        turn->y += 0x1000;
    }
    if (from >= 0x800) {
        from -= 0x1000;
    } else if (from <= -0x800) {
        from += 0x1000;
    }
    if (least > turn->y) {
        turn->y = least;
    } else if (most < turn->y) {
        turn->y = most;
    }
    if (__abs(from - turn->y) > 2000) {
        turn->y = (turn->y + from) / 2;
    }
    turn->y += middle;
}

static void SightInit(CameraSight* sight, Angles* field, f32 range) {
    sight->x1c_[0] = 0;
    sight->x1c_[1] = 0;
    sight->x1c_[2] = 0;
    sight->x1c_[3] = 0;
    sight->mField = *field;
    sight->mRange = range;
    sight->mFoundName = -1;
    sight->x3c_ = -10;
}

/* It is broken: tells the script and the guards. */
static void CameraReport(WatchCamera* self, s32 how) {
    ScriptArgs args;
    s32 values[2];

    args.mCount = 2;
    args.mValues = values;
    values[0] = self->mName;
    values[1] = how;
    if (self->mScript != 0) {
        GameScriptRunInPlay((char*)self->mScript, &args);
    }
    fn_7F16E4C0(self->mNumber, &self->mControl.mPosition, self->mControl.mMap, 900, 0x10);
    if (self->mWasShot == 1) {
        gState->x180_++;
        if (gState->x180_ > 30000) {
            gState->x180_ = 30000;
        }
    }
}

static void SplintersThere(Vec4* at, Vec4* way) {
    Angles angles;
    Matrix matrix;

    fn_7F174234(way, &angles);
    TransformMake(at, &angles);
    TransformGet2(&matrix);
    fn_7F1E088C(&matrix);
}

static void CameraBreak(WatchCamera* self) {
    SoundPlayAt(0x230, &self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], 1);
    NewSparkShower(&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], &lbl_7F493220);
    CameraSetMode(self, kBroken);
    self->mSight.x1c_[0] = 0;
    self->mSparkTime = 750;
    self->mRadar.mFlags &= ~1;
    self->mTargets[kBoxHead].mFlags &= ~0x200;
    ObjectSetPart(self->mBody.mObject, self->mBrokenModel, 1, 1);
    if (self->mBody.mObject->mLights.mMode == 3) {
        ObjectSetKind(self->mBody.mObject, 3);
    }
    CameraReport(self, 1);
}

static void CameraSetMode(WatchCamera* self, s32 mode) {
    self->mMode = mode;
    self->mStep = 0;
    self->x7db_ = 0;
    self->x7dc_ = 0;
    self->mTime = 0;
    self->mLostTime = 0;
}

static void CameraBlowUp(WatchCamera* self) {
    s16 i;

    for (i = 0; i < 2; i++) {
        Vec4 way;
        Angles angles;

        way.x = 0.0f;
        way.y = 75.0f + 0.5f * (150.0f * Random01());
        way.z = 0.0f;
        angles.x = Random() & 0x7FF;
        angles.y = Random() & 0xFFF;
        angles.z = 0;
        TransformMake(&lbl_7F493220, &angles);
        TransformDirections(&way, &way, 1);
        NewSmokeTrail(&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], &way, 20);
    }
    self->mBody.mObject->mParts[kPartHead].mFlags |= kHiddenParts;
    self->mTargets[kBoxHead].mFlags |= kTargetOff;
    self->mTargets[kBoxNeck].mFlags |= kTargetOff;
    self->mSight.x1c_[0] = 0;
    self->mSparkTime = 0;
    self->mRadar.mFlags &= ~1;
    self->mTargets[kBoxHead].mFlags &= ~0x200;
    ObjectSetPart(self->mBody.mObject, self->mBrokenModel, 1, 1);
    CameraReport(self, 2);
    CameraSetMode(self, kBroken);
}

/* The three boxes' functions. The stand only gives splinters. */
static void CameraStandHit(Target* attack, Target* target, void* data) {
    WatchCamera* self = data;

    if (target->mHit & 1 && attack->mFlags & 1 && target->mKind & 0x00080000000C801ELL && attack->mDamage != NULL) {
        SplintersThere(&target->x80_, &attack->mDamage->x00_);
        SoundPlayAt(0x28, &self->mPosition, 1);
    }
    target->mKind = 0;
}

static void CameraHit(Target* attack, Target* target, void* data) {
    WatchCamera* self = data;

    if (target->mHit & 1 && attack->mFlags & 1) {
        if (target->mKind & 0x1000000000000000LL) {
            self->mWasShot = 0;
        } else {
            self->mWasShot = 1;
        }
        if (target->mKind & 0x00080000000C801ELL) {
            if (target->mKind & 0x000800000004801CLL && self->mMode != kBroken) {
                self->mHurt = 1;
            } else if (attack->mDamage != NULL) {
                SplintersThere(&target->x80_, &attack->mDamage->x00_);
                SoundPlayAt(0x28, &self->mPosition, 1);
            }
        } else if (target->mKind & 0x203E0 && self->mMode != kBroken && self->mHurt != 2) {
            SoundPlayAt(0x4E, &self->mPosition, 1);
            self->mHurt = 2;
        }
    }
    target->mKind = 0;
}

/* The camera with a gun: shots don't break it. */
static void GunCameraHit(Target* attack, Target* target, void* data) {
    WatchCamera* self = data;

    if (target->mHit & 1 && attack->mFlags & 1) {
        if (target->mKind & 0x1000000000000000LL) {
            self->mWasShot = 0;
        } else {
            self->mWasShot = 1;
        }
        if (target->mKind & 0x00080000000C801ELL) {
            SplintersThere(&target->x80_, &attack->mDamage->x00_);
            SoundPlayAt(0x28, &self->mPosition, 1);
        } else if (target->mKind & 0x203E0 && self->mMode != kBroken) {
            self->mHurt = 2;
        }
    }
    target->mKind = 0;
}

#define BOX(number, flags, sx, sy, sz, ox, oy, oz, func)                            \
    size.x = sx;                                                                    \
    size.y = sy;                                                                    \
    size.z = sz;                                                                    \
    offset.x = ox;                                                                  \
    offset.y = oy;                                                                  \
    offset.z = oz;                                                                  \
    TargetInit(&self->mTargets[number], flags, map, 2, &size, &offset);             \
    TargetSetFunc(&self->mTargets[number], func, self);                             \
    TargetSetKind(&self->mTargets[number], 0);                                      \
    TargetAdd(&self->mTargets[number])

static void CameraInitTargets(WatchCamera* self) {
    Vec4 size, offset;
    s32 map = self->mControl.mMapBit;

    if (self->mKind == kCameraPlain) {
        BOX(kBoxHead, 0x2004211, 100.0f, 70.0f, 240.0f, 0.0f, 120.0f, 90.0f, CameraHit);
        BOX(kBoxNeck, 0x2004011, 55.0f, 55.0f, 40.0f, 0.0f, 120.0f, 370.0f, CameraHit);
        BOX(kBoxStand, 0x2004011, 50.0f, 45.0f, 200.0f, 0.0f, 15.0f, 170.0f, CameraStandHit);
    } else if (self->mKind == kCameraGun) {
        BOX(kBoxHead, 0x2004211, 20.0f, 30.0f, 400.0f, 0.0f, 110.0f, 210.0f, GunCameraHit);
        BOX(kBoxExtra, 0x2004011, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, GunCameraHit);
        BOX(kBoxNeck, 0x2004011, 50.0f, 25.0f, 210.0f, -90.0f, 180.0f, 50.0f, CameraHit);
        BOX(kBoxLens, 0x2004011, 100.0f, 35.0f, 100.0f, 0.0f, 110.0f, 20.0f, CameraHit);
        BOX(kBoxStand, 0x2004011, 75.0f, 55.0f, 70.0f, 5.0f, 70.0f, 290.0f, CameraStandHit);
    } else if (self->mKind == kCameraSecond) {
        BOX(kBoxHead, 0x2004211, 100.0f, 70.0f, 240.0f, 0.0f, 120.0f, 90.0f, CameraHit);
        BOX(kBoxNeck, 0x2004011, 55.0f, 55.0f, 40.0f, 0.0f, 120.0f, 370.0f, CameraHit);
        BOX(kBoxStand, 0x2004011, 90.0f, 45.0f, 200.0f, 0.0f, 15.0f, 210.0f, CameraStandHit);
    }
}

/* The short way from one angle to another. */
static s32 SwingWay(s32 from, s32 to) {
    s32 way = to - from;

    way &= 0xFFF;
    if (way >= 0x800) {
        way = 0x1000 - way;
        way = -way;
    }
    return way;
}

/* Jerks about while the chaff works. */
static void CameraDisturbed(WatchCamera* self) {
    s32 beforeY, beforeX, way;

    self->mControl.mTurn.x &= 0xFFF;
    self->mControl.mTurn.y &= 0xFFF;
    if (self->mJerkWait >= self->mJerkTime) {
        self->mJerkWait = self->mJerkWait - self->mJerkTime;
        self->mJerkTime = ((((rand() >> 16) * 51) >> 15) + 10) * 5;
        self->mJerkWait = 0;
        beforeX = self->mJerkX;
        self->mJerkX = (Random() & 0x15) - 10;
        beforeY = self->mJerkY;
        way = __abs(beforeX - self->mJerkX);
        self->mJerkY = (Random() & 0x15) - 10;
        way += __abs(beforeY - self->mJerkY);
        if (Random() & 1) {
            self->mJerkX *= -1;
        }
        if (Random() & 1) {
            self->mJerkY *= -1;
        }
        if (way > 13) {
            SoundPlayByRanges(self->mJerkSound, &self->mControl.mPosition, lbl_7F47F7D8);
        }
    }
    self->mControl.mTurn.x += self->mJerkX;
    self->mControl.mTurn.y += self->mJerkY;
    self->mControl.mTurn.z = 0;
    self->mJerkWait += kStep;
    self->mLamp.x = (u32)Random() & 0x7F;
    self->mLamp.y = (u32)Random() & 0x7F;
    self->mLamp.z = (u32)Random() & 0x7F;
    self->mLamp.w = 127.0f;
    if (GameStatus(0x10)) {
        sDisturbed = 600;
    } else if ((sDisturbed -= kStep) <= 0) {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
    }
}

static void CameraAlarm(WatchCamera* self) {
    SoundPlayAt(0x53, self->mSight.mFrom, 1);
    fn_7F22DA88(self->mMarks, 0x8010);
    fn_7F171C94();
}

/* From side to side in an alarm: wider and faster than CameraSwing. */
static void CameraSwingFast(WatchCamera* self) {
    s32 left;

    SwingWay(self->mYaw, self->mSwingAlarm);
    switch (self->mSwingBack) {
    case 0:
        left = self->mSwingAlarm - self->mYaw;
        if (self->mWait != 0) {
            self->mWait -= kStep;
        } else if (left > 10) {
            self->mYaw += 10;
        } else {
            self->mWait = self->mSwingWait * 5 / 2;
            self->mSwingBack = 1;
        }
        break;
    case 1:
        left = -(self->mSwingAlarm + self->mYaw);
        if (self->mWait != 0) {
            self->mWait -= kStep;
        } else if (__abs(left) > 10) {
            self->mYaw -= 10;
        } else {
            self->mWait = self->mSwingWait * 5 / 2;
            self->mSwingBack = 0;
        }
        break;
    }
    self->mControl.mTurn.x = self->mStart.x;
    self->mControl.mTurn.y = self->mMiddle + self->mYaw;
    self->mControl.mTurn.z = 0;
}

static Vec4 sSparksAt = {90.0f, 50.0f, 150.0f, 1.0f};
static Vec4 sSparksAt2 = {-80.0f, 40.0f, -30.0f, 1.0f};

/* Smoke and splinters of a broken one, for a while. */
static void CameraSmokes(WatchCamera* self) {
    s32 i, angle;
    Vec4 at, way;

    if (self->mSparkTime <= 0) {
        self->mLamp.x = 0.0f;
        self->mLamp.y = 0.0f;
        self->mLamp.z = 0.0f;
        self->mLamp.w = 0.0f;
        return;
    }
    if (self->mSparkTime == 735) {
        SoundPlayAt(0x49, &self->mPosition, 1);
        if (self->mKind == kCameraPlain) {
            sSparksAt.x = 63.0f;
            sSparksAt2.x = -58.0f;
        }
        for (i = 0; i < 6; i++) {
            Vec4 spark = sSparksAt;

            if (i > 3) {
                spark = sSparksAt2;
            }
            ActorLink(self, fn_7F21DAD0(&self->mBody.mObject->mParts[kPartHead].mMatrix, &spark, 6000, 25.0f, 10.0f));
        }
    }
    if (self->mSparkTime < 725) {
        if (self->mSparkTime < 640) {
            self->mLamp.x = 128.0f;
            self->mLamp.y = 0.0f;
            self->mLamp.z = 0.0f;
            self->mLamp.w = self->mSparkTime / 5;
        }
        if (((Random() >> 8) & 0xF) == 0) {
            SoundPlayAt(0x4E, &self->mPosition, 1);
            angle = (Random() >> 8) & 0xFFF;
            way.x = 100.0f * fn_7F17438C(angle);
            way.z = 100.0f * fn_7F174330(angle);
            way.y = ((u32)Random() >> 8) & 0x7F;
            at = self->mEye;
            SplintersThere(&at, &way);
        }
    }
    self->mSparkTime -= kStep;
}

/* Broken: its head sinks. */
static void CameraBroken(WatchCamera* self) {
    CameraSmokes(self);
    self->mControl.mTurn.x += 2;
    if (self->mControl.mTurn.x > 0x1000) {
        self->mControl.mTurn.x %= 0x1000;
        self->mControl.mRotation.x %= 0x1000;
    }
}


/* It has just seen him: looks, then calls the alarm. */
static void SeesSnakeBegin(WatchCamera* self) {
    if (self->mTime == 0 && gState->x13e_ != 1) {
        SoundPlayAt(0x5F, self->mSight.mFrom, 1);
    }
    if (self->mTime > 450) {
        if (gState->x13e_ != 1 && self->mKind != kCameraGun) {
            fn_7F1701E4(0x400);
        }
        CameraSetStep(self, 1);
    }
    if (CameraStepTime() + 300 > self->mTime && self->mTime >= 300) {
        if (gState->x13e_ != 1) {
            CameraAlarm(self);
        }
        if (self->mKind != kCameraGun) {
            fn_7F16F298(1);
        }
    }
    AnglesTo(self->mSight.mFrom, self->mSight.mTo, &self->mControl.mTurn);
    self->mTime += CameraStepTime();
}

static s32 CameraStepTime(void) {
    return kStep;
}

static void CameraSetStep(WatchCamera* self, s32 step) {
    self->mStep = step;
    self->x7db_ = 0;
    self->x7dc_ = 0;
    self->mTime = 0;
    self->mLostTime = 0;
}

static void CameraSearches(WatchCamera* self) {
    if (gState->x13e_ == 2) {
        CameraSwingFast(self);
    } else {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
    }
}

/* Follows him until it has lost him for two seconds. */
static void CameraFollows(WatchCamera* self) {
    if (self->mLostTime <= 600) {
        AnglesTo(&self->mPosition, self->mSight.mTo, &self->mControl.mTurn);
        fn_7F1701E4(0x400);
        if (gState->x13e_ != 1) {
            CameraAlarm(self);
        }
    } else if (gState->x13e_ == 1) {
        AnglesTo(&self->mPosition, self->mSight.mTo, &self->mControl.mTurn);
    } else {
        CameraSetMode(self, kAlarmed);
        self->mUrgency = 50;
    }
}

/* The same with a gun: bursts of up to 16 shots with waits between them. */
static void CameraShoots(WatchCamera* self) {
    self->mLamp.x = 127.0f;
    self->mLamp.y = 30.0f;
    self->mLamp.z = 30.0f;
    self->mLamp.w = 127.0f;
    if (self->mLostTime <= 600) {
        AnglesTo(&self->mPosition, self->mSight.mTo, &self->mControl.mTurn);
        if (self->mSight.mSeen & kSeesTheAlly || self->mSight.mSeen & kSeesHim || self->mSight.mSeen & kSeesNikita) {
            if (self->mShots >= 100) {
                Vec4 muzzle = {0.0f, 230.0f, 640.0f, 0.0f};
                Angles turn = {-0x400, 0, 0, 0};

                TransformSet(&self->mBody.mObject->mParts[kPartHead].mMatrix);
                TransformMove(&muzzle);
                TransformTurn(&turn);
                TransformGet2(&self->mGun);
                if (self->mShots / 100 % 4 == 0) {
                    Vec4 middle = {0.0f, 230.0f, 0.0f, 0.0f};
                    Vec4 side = {-20.0f, 230.0f, 85.0f, 0.0f};
                    Angles down = {-0x400, 0, 0, 0};
                    Matrix at;

                    fn_7F2666A8(&self->mGun, &lbl_7F493220);
                    TransformSet(&self->mBody.mObject->mParts[kPartHead].mMatrix);
                    TransformMove(&side);
                    TransformTurn(&down);
                    TransformGet2(&at);
                    fn_7F270F48(&at, &lbl_7F493220);
                    TransformSet(&self->mBody.mObject->mParts[kPartHead].mMatrix);
                    TransformMove(&middle);
                    TransformTurn(&down);
                    TransformGet2(&at);
                    fn_7F27727C(&at, 0x223, 1, 25, 5, 20000, 1000, 18);
                    SoundPlayAt(0x2D, &at.mRow[3], 1);
                    self->mHasFired = 1;
                }
                self->mShots -= 100;
            }
            if (self->mShots < 100) {
                if (self->mShots == 0) {
                    self->mShots = ((Random() & 0xA) + 6) * 400;
                    self->mShots += (Random() & 0x19) + 10;
                }
                self->mShots--;
            }
        }
    } else if (gState->x13e_ == 1 || gState->x13e_ == 2) {
        CameraSwingFast(self);
    } else {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
    }
}

static void CameraSeesSnake(WatchCamera* self) {
    s32 map;

    self->mSight.mTo = &sSearched;
    fn_7F170180(self->mSight.mTo, &map);
    switch (self->mStep) {
    case 0:
        SeesSnakeBegin(self);
        break;
    case 1:
        if (self->mSight.mSeen & kSeesHim && !(self->mSight.mSeen & kSeesBox)) {
            self->mLostTime = 0;
        } else if (self->mSight.mSeen & kSeesHisZone) {
            self->mLostTime = 0;
        } else if (self->mSight.mSeen & kSeesTheAlly) {
            self->mLostTime = 0;
        } else {
            self->mLostTime += CameraStepTime();
        }
        if (self->mKind == kCameraGun) {
            CameraShoots(self);
        } else {
            CameraFollows(self);
        }
        self->mSight.mRange = self->mRanges[1];
        break;
    }
}

static void CameraSeesAlly(WatchCamera* self) {
    if (fn_7F37E8A4() == NULL) {
        return;
    }
    self->mSight.mTo = fn_7F37E8A4();
    switch (self->mStep) {
    case 0:
        if (self->mTime == 0 && gState->x13e_ != 1) {
            SoundPlayAt(0x5F, self->mSight.mFrom, 1);
        }
        if (self->mTime > 55 && self->mTime <= 60) {
            if (gState->x13e_ != 1) {
                CameraAlarm(self);
            }
            fn_7F16F298(1);
        }
        if (self->mTime > 60) {
            if (gState->x13e_ != 1) {
                fn_7F1701E4(0x400);
            }
            CameraSetStep(self, 1);
        }
        AnglesTo(self->mSight.mFrom, self->mSight.mTo, &self->mControl.mTurn);
        self->mTime += CameraStepTime();
        break;
    case 1:
        if (self->mSight.mSeen & kSeesTheAlly) {
            self->mLostTime = 0;
        } else {
            self->mLostTime += CameraStepTime();
        }
        CameraFollows(self);
        self->mSight.mRange = self->mRanges[1];
        break;
    }
}

static void CameraWasTold(WatchCamera* self) {
    self->mTold &= ~1;
    if (fn_7F37E8A4() != NULL) {
        self->mSight.mTo = fn_7F37E8A4();
        self->mLostTime = 0;
        AnglesTo(&self->mPosition, self->mSight.mTo, &self->mControl.mTurn);
        self->mUrgency = 0x31;
        self->mSight.mRange = self->mRanges[1];
    }
}

/* Shoots at Snake's guided missile until it blows up. */
static void CameraShootsNikita(WatchCamera* self) {
    self->mSight.mTo = &gNikitaPlace;
    self->mSight.mRange = self->mRanges[1];
    if (self->mSight.mSeen & kSeesNikita) {
        self->mLostTime = 0;
        self->mNikitaTime += CameraStepTime();
        if (self->mNikitaTime > self->mNikitaMost) {
            NikitaExplode();
            self->mNikitaTime = 0;
        }
    } else {
        self->mLostTime += CameraStepTime();
        if (self->mNikitaTime > 0) {
            self->mNikitaTime -= CameraStepTime() * 4;
        }
    }
    CameraShoots(self);
}

static void GuardFound(WatchCamera* self) {
    if (self->mLooksAtFound == 0 && !(self->mSight.mSeen & kSeesHimOften)) {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
        return;
    }
    if (self->mTime > 600) {
        if (self->mLooksAtFound == 1) {
            fn_7F16E4C0(self->mReported, &self->mSight.mFoundAt, self->mControl.mMap, 600, 0x20);
        } else if (self->mLooksAtFound == 0) {
            fn_7F16E4C0(self->mNumber, self->mSight.mTo, self->mControl.mMap, 600, 0x40);
        }
        self->mRadar.mFlags |= 4;
        CameraSetStep(self, 1);
        self->mTime = 0;
        return;
    }
    if (self->mTime < 155 && self->mTime >= 150) {
        fn_7F22DA88(self->mMarks, 0x8010);
        SoundPlayAt(0x5F, self->mSight.mFrom, 1);
    }
    if (self->mLooksAtFound == 1) {
        AnglesTo(self->mSight.mFrom, &self->mSight.mFoundAt, &self->mControl.mTurn);
    } else {
        AnglesTo(self->mSight.mFrom, self->mSight.mTo, &self->mControl.mTurn);
    }
    self->mTime += kStep;
}

static void GuardReported(WatchCamera* self) {
    if (self->mLooksAtFound == 0 && !(self->mSight.mSeen & kSeesHimOften)) {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
        fn_7F16E678(self->mNumber);
        return;
    }
    if (self->mTime > 600) {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
        self->mRadar.mFlags &= ~4;
        return;
    }
    if (self->mLooksAtFound == 1) {
        AnglesTo(self->mSight.mFrom, &self->mSight.mFoundAt, &self->mControl.mTurn);
    } else {
        AnglesTo(self->mSight.mFrom, self->mSight.mTo, &self->mControl.mTurn);
    }
    self->mRadar.mFlags |= 4;
    self->mTime++;
}

static void CameraSeesGuard(WatchCamera* self) {
    self->mSight.mTo = &lbl_80580A90;
    switch (self->mStep) {
    case 0:
        GuardFound(self);
        break;
    case 1:
        GuardReported(self);
        break;
    }
}

static s32 NoChoice2(WatchCamera* self) {
    return 0;
}

static void SentToBegin(WatchCamera* self) {
    if (self->mTime > 1200) {
        fn_7F22DA88(self->mMarks, 0x8015);
        CameraSetStep(self, 1);
        self->mTime = 0;
        return;
    }
    if (self->mTime < 155 && self->mTime >= 150) {
        fn_7F22DA88(self->mMarks, 0x8014);
        SoundPlayAt(0x5F, self->mSight.mFrom, 1);
    }
    AnglesTo(self->mSight.mFrom, &self->mSight.mFoundAt, &self->mControl.mTurn);
    self->mTime += kStep;
}

static void SentToGoesOn(WatchCamera* self) {
    if (self->mTime > 1200) {
        CameraSetMode(self, kSwings);
        self->mUrgency = kNever;
        self->mRadar.mFlags &= ~4;
        return;
    }
    AnglesTo(self->mSight.mFrom, &self->mSight.mFoundAt, &self->mControl.mTurn);
    self->mTime += kStep;
}

static void CameraSentTo(WatchCamera* self) {
    self->mSight.mTo = &lbl_80580A90;
    switch (self->mStep) {
    case 0:
        SentToBegin(self);
        break;
    case 1:
        SentToGoesOn(self);
        break;
    }
}

/* How far something is above a view, seen across it (a guess). */
static f32 AboveView(const Vec4* eye, const Vec4* ahead, const Vec4* at) {
    Vec4 way, right, up;

    PSVEC4Subtract(at, eye, &way);
    fn_7F1156FC(&right, &way, ahead);
    fn_7F1156FC(&up, &right, ahead);
    VecNormalize(&up, &up);
    return -PSVECDotProduct(&way, &up);
}

/* The same as in Game/CameraSight.c. */
static s32 SightHolds(CameraSight* sight, const Vec4* at) {
    Vec4 way;
    s32 pitch;

    PSVEC4Subtract(at, sight->mFrom, &way);
    if (VecLength(&way) > sight->mRange) {
        return 0;
    }
    if (AngleBetween(sight->mAngles.y, VecYaw(&way)) > sight->mField.y) {
        return 0;
    }
    pitch = AngleWay(sight->mAngles.x, VecPitch(&way));
    if (pitch > sight->mField.x || pitch < -sight->mField.x) {
        return 0;
    }
    return 1;
}

static s32 WallBetween(u32 map, const Vec4* from, const Vec4* to) {
    return fn_7F10B744(map, from, to, 0xF, 0x10000, 0x10000);
}

/* Whether it sees Snake or the ally, and what of him. */
static void SightLookForSnake(CameraSight* sight) {
    s32 map = sight->mMap;
    WatcherSquad* squad = fn_7F1701F4();

    sight->mSeen = 0;
    if (squad->mFlags & 1) {
        return;
    }
    if (squad->mFlags & 0x800000) {
        return;
    }
    if (fn_7F37E8A4() != NULL && SightHolds(sight, fn_7F37E8A4()) && !WallBetween(map, sight->mFrom, fn_7F37E8A4())) {
        sight->mSeen |= kSeesTheAlly;
    }
    if (SnakeItemInUse() == 8) {
        return;
    }
    if (squad->mFlags & 1) {
        return;
    }
    if (squad->mFlags & 0x800000) {
        return;
    }
    if (gSnakeStatus & 2) {
        return;
    }
    if (gSnakeStatus & 0x4000 && !(gSnakeStatus & 0x80000040000LL) && !(fn_7F16E37C() & 1) && gState->x13e_ != 1) {
        return;
    }
    if (!SightHolds(sight, &lbl_80580A90)) {
        return;
    }
    if (WallBetween(map, sight->mFrom, &lbl_80580A90)) {
        if (fn_7F033764(gSnakeControl->mMap, PlaceZone(lbl_80580B20))->mFlags & 0x40) {
            sight->mSeen |= kSeesHisZone;
        }
        return;
    }
    sight->mSeen |= kSeesHim;
    if (SnakeItemInUse() == 6 && gState->x138_ & 0x40 && !(fn_7F170398() & 0x10)) {
        sight->mSeen |= kSeesBox;
        if (SnakeStatus(1, 0) && SnakeStance()) {
            if (AboveView(&gChannels[0].mCamera.mRow[3], &gChannels[0].mCamera.mRow[2], sight->mFrom) < 350.0f) {
                sight->mSeen |= kSeesHimCrawl;
            }
        }
        if (SnakeStatus(0x10000000000000LL, 0)) {
            sight->mSeen |= kSeesHimMove;
        }
        if (lbl_80580A24 != -1) {
            sight->mSeen |= kSeesHimAct;
        }
        if (gSnakeStatus & 0x20 || gSnakeStatus & 0x400) {
            sight->mSeen |= kSeesHimOften;
        }
    }
}

/* Whether it sees a guard who isn't well; his name. */
static s32 SightFindGuard(CameraSight* sight, s32 map) {
    WatcherSquad* squad = fn_7F1701F4();
    s32 i;
    WatcherWork* work;
    Vec4* at;
    u64 flags;
    s32 isFound;
    s16 name;
    WatcherLies* lies;
    Vec4 place;

    sight->mFound = 0;
    for (i = 0; i < squad->mBusyCount; i++) {
        work = squad->mBusy[i];
        at = &work->mControl->mPosition;
        flags = work->mActs->mFlags;
        if (SightHolds(sight, at) && !WallBetween(map, sight->mFrom, at)) {
            isFound = 0;
            if (flags & 0x4000000000000LL && !(work->mActs->mTraits & 0x1000000)) {
                sight->mFound |= 1;
                isFound = 1;
            }
            if (flags & 0x800000000LL) {
                sight->mFound |= 2;
                isFound = 1;
            }
            if (flags & 0x800000000000LL) {
                sight->mFound |= 0x40;
                isFound = 1;
            }
            if (flags & 0x4000 && !fn_7F12928C(work->mActs)) {
                sight->mFound |= 8;
                isFound = 1;
            }
            if (flags & 8) {
                sight->mFound |= 4;
                isFound = 1;
            }
            if (flags & 0x2000) {
                sight->mFound |= 0x10;
                isFound = 1;
            }
            if (flags & 0x2000000000000LL && !(work->mActs->mTraits & 0x800000)) {
                sight->mFound |= 0x20;
                isFound = 1;
            }
            name = work->x138_;
            if (!isFound) {
                name = 0;
            }
            if (!fn_7F16E774(name) && name != 0) {
                sight->mFoundMap = work->mControl->mMap;
                sight->mFoundAt = work->mControl->mPosition;
                return work->x138_;
            }
        }
    }
    if (WatcherLiesCountAgain()) {
        lies = SightFindLying(sight, &place);
        if (lies != NULL) {
            name = lies->mName;
            sight->mFound |= 0x80;
            if (!fn_7F16E774(name) && name != 0) {
                sight->mFoundMap = lies->mControl->mMap;
                sight->mFoundAt = lies->mControl->mPosition;
                return lies->mName;
            }
        }
    }
    return 0;
}

static s32 SightLookForGuard(CameraSight* sight) {
    s32 name = SightFindGuard(sight, sight->mMap);

    return name != 0 ? name : 0;
}

static void SightUpdate(CameraSight* sight) {
    SightLookForSnake(sight);
    sight->mFoundName = SightLookForGuard(sight);
    if (gNikitaState[0] == 1 && SightHolds(sight, &gNikitaPlace) == 1 && !WallBetween(gSnakeControl->mMap, sight->mFrom, &gNikitaPlace)) {
        sight->mSeen |= kSeesNikita;
    }
}

/* What makes it change its mode, in this order; 1: it has. */
static s32 ChooseDisturbed(WatchCamera* self) {
    if (GameStatus(0x10) && self->mUrgency > 12) {
        CameraSetMode(self, kDisturbed);
        self->mUrgency = 12;
        return 1;
    }
    return 0;
}

static s32 NoChoice(WatchCamera* self) {
    return 0;
}

static s32 ChooseAlly(WatchCamera* self) {
    if (!(self->mTold & 2) && self->mSight.mSeen & kSeesTheAlly && !(self->mSight.mSeen & kSeesHim) && self->mUrgency > 0x20) {
        CameraSetMode(self, kSeesAlly);
        self->mUrgency = 0x20;
        return 1;
    }
    return 0;
}

static s32 ChooseTold(WatchCamera* self) {
    if (self->mTold & 1 && self->mUrgency > 0x31) {
        CameraSetMode(self, kTold);
        self->mUrgency = 0x31;
        return 1;
    }
    return 0;
}

static s32 ChooseAlarmed(WatchCamera* self) {
    if (gState->x13e_ == 2 && self->mUrgency > 50) {
        CameraSetMode(self, kAlarmed);
        self->mUrgency = 50;
        return 1;
    }
    return 0;
}

static s32 ChooseSnake(WatchCamera* self) {
    if (self->mSight.mSeen & kSeesHim && !(self->mSight.mSeen & kSeesBox) && self->mUrgency > 30) {
        CameraSetMode(self, kSeesSnake);
        self->mUrgency = 30;
        return 1;
    }
    if (gState->x13e_ == 1 && self->mUrgency > 30 && !(self->mSight.mSeen & kSeesTheAlly)) {
        CameraSetMode(self, kSeesSnake);
        CameraSetStep(self, 1);
        self->mUrgency = 30;
        return 1;
    }
    return 0;
}

static s32 ChooseGuard(WatchCamera* self) {
    if (self->mKind == kCameraGun) {
        return 0;
    }
    if (self->mSight.mSeen & kSeesHim && self->mSight.mSeen & kSeesBox && self->mSight.mSeen & kSeesHimOften
        && !fn_7F16E774(self->mNumber) && self->mUrgency > 0x34) {
        CameraSetMode(self, kLooksAtGuard);
        self->mUrgency = 0x34;
        self->mLooksAtFound = 0;
        return 1;
    }
    if (!fn_7F16E774(self->mSight.mFoundName) && self->mSight.mFoundName != 0
        && (self->mSight.mFound & 0x20 || self->mSight.mFound & 8 || self->mSight.mFound & 0x80) && self->mUrgency > 0x34) {
        CameraSetMode(self, kLooksAtGuard);
        self->mUrgency = 0x34;
        self->mLooksAtFound = 1;
        self->mReported = self->mSight.mFoundName;
        return 1;
    }
    return 0;
}

static s32 ChooseNikita(WatchCamera* self) {
    if (self->mKind != kCameraGun) {
        return 0;
    }
    if (self->mSight.mSeen & kSeesNikita && self->mUrgency > 0x34) {
        CameraSetMode(self, kShoots);
        self->mUrgency = 0x34;
        CameraAlarm(self);
        return 1;
    }
    return 0;
}

static s32 ChooseHurt(WatchCamera* self) {
    if (self->mHurt == 0) {
        return 0;
    }
    if (self->mUrgency > 10) {
        self->mUrgency = 10;
        if (self->mHurt == 1) {
            CameraBreak(self);
            return 1;
        } else if (self->mHurt == 2) {
            CameraBlowUp(self);
            return 1;
        }
    } else {
        return 0;
    }
    return 0;
}

static s32 (*const sChoices[10])(WatchCamera* self) = {ChooseHurt, ChooseDisturbed, ChooseSnake, NoChoice, ChooseAlly,
                                                       ChooseAlarmed, ChooseGuard, ChooseNikita, NoChoice2, ChooseTold};

static void CameraLimitTurn(WatchCamera* self) {
    self->mSight.mAngles = self->mControl.mRotation;
    AngleLimit(&self->mControl.mTurn.x, 750, 128);
    if (self->mMode == kSwings || self->mMode == kDisturbed) {
        SwingLimit(&self->mControl.mTurn, self->mMiddle, self->mSwing, self->mSight.mAngles.y);
    } else {
        SwingLimit(&self->mControl.mTurn, self->mMiddle, self->mSwingAlarm, self->mSight.mAngles.y);
    }
}

static void CameraMessages(WatchCamera* self) {
    Message* message = self->mControl.mMessages;
    s32 i;

    for (i = self->mControl.mMessageCount; i > 0; i--) {
        switch (message->mWords[0]) {
        case 1:
            self->mIsOff |= 1;
            break;
        case 2:
            self->mIsOff &= 1;      /* the game's mistake (~1 was meant): it stays off */
            break;
        case 3:
            self->mTold |= 1;
            break;
        }
        message++;
    }
}

#define LAMP(red, green, blue, alpha) \
    self->mLamp.x = red;              \
    self->mLamp.y = green;            \
    self->mLamp.z = blue;             \
    self->mLamp.w = alpha

static void CameraSetLamp(WatchCamera* self) {
    switch (self->mMode) {
    case kSwings:
        LAMP(64.0f, 180.0f, 112.0f, 60.0f);
        break;
    case kBroken:
        break;
    case kSeesSnake:
        LAMP(255.0f, 80.0f, 48.0f, 60.0f);
        break;
    case kDisturbed:
        break;
    case kSeesAlly:
        LAMP(255.0f, 80.0f, 48.0f, 200.0f);
        LAMP(255.0f, 80.0f, 48.0f, 60.0f);
        break;
    case kAlarmed:
        LAMP(180.0f, 148.0f, 64.0f, 60.0f);
        break;
    case kLooksAtGuard:
        LAMP(180.0f, 148.0f, 64.0f, 60.0f);
        break;
    case kShoots:
        LAMP(255.0f, 80.0f, 48.0f, 60.0f);
        break;
    case kSentTo:
        LAMP(180.0f, 148.0f, 64.0f, 60.0f);
        break;
    }
}

/* The object goes to its pose. */
static void CameraPlace(WatchCamera* self) {
    Vec4 eye;
    Angles turn;

    LightsAt(&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
    eye.x = 0.0f;
    eye.y = 50.0f;
    eye.z = 150.0f;
    turn = self->mStart;
    turn.x = 0;
    ObjectUseTextures(self->mBody.mObject, self->mMap);
    TransformMake(&self->mControl.mPosition, &turn);
    TransformToObject(self->mBody.mObject);
    TransformGet2(&self->mBody.mObject->mParts[0].mMatrix);
    self->mRadar.mAngle = self->mControl.mRotation.y;
    TransformMake(&self->mPosition, &self->mControl.mRotation);
    if (self->mHasFired == 1) {
        Vec4 kick = {0.0f, 0.0f, 13.0f, 1.0f};

        self->mHasFired = 0;
        TransformMove(&kick);
    }
    TransformGet2(&self->mBody.mObject->mParts[kPartHead].mMatrix);
    TransformPoints(&eye, &self->mEye, 1);
    self->mBelow = self->mEye;
    self->mBelow.y = self->mEye.y - 1880.0f;
}

static void CameraSwing(WatchCamera* self) {
    s32 left;

    SwingWay(self->mYaw, self->mSwing);
    switch (self->mSwingBack) {
    case 0:
        left = self->mSwing - self->mYaw;
        if (self->mWait != 0) {
            self->mWait -= kStep;
        } else if (left > 5) {
            self->mYaw += 5;
        } else {
            self->mWait = self->mSwingWait * 5;
            self->mSwingBack = 1;
        }
        break;
    case 1:
        left = -(self->mSwing + self->mYaw);
        if (self->mWait != 0) {
            self->mWait -= kStep;
        } else if (__abs(left) > 5) {
            self->mYaw -= 5;
        } else {
            self->mWait = self->mSwingWait * 5;
            self->mSwingBack = 0;
        }
        break;
    }
    self->mControl.mTurn.x = self->mStart.x;
    self->mControl.mTurn.y = self->mMiddle + self->mYaw;
    self->mControl.mTurn.z = 0;
}

static void CameraSwings(WatchCamera* self) {
    CameraSwing(self);
    self->mSight.mRange = self->mRanges[0];
}

static void CameraInitRadar(WatchCamera* self) {
    RadarMark* mark = &self->mRadar;

    self->mRadar.mWidth = (u16)(self->mSight.mField.y * 2);
    mark->xa_ = 1;
    mark->mLength = self->mSight.mRange;
    fn_7F03C1DC(mark, 1800.0f, -1800.0f);
}

static void CameraTurnSound(WatchCamera* self) {
    s32 volume, pan;

    if (self->mMode == kDisturbed) {
        return;
    }
    if ((gVBlankTotal - self->mSoundTime) * 5 > 20) {
        SoundLevelByRanges(&self->mControl.mPosition, &volume, &pan, lbl_7F47F7D8);
        if (volume > 10) {
            SoundPlayVolume(&self->mControl.mPosition, self->mTurnSound, volume);
        }
        self->mSoundTime = gVBlankTotal;
    }
}

static void WatchCameraUpdate(WatchCamera* self) {
    s32 i;
    Matrix at;

    if (self->mIsOff & 1) {
        return;
    }
    if (self->mSquad->mFlags & 0x800000) {
        return;
    }
    SightUpdate(&self->mSight);
    CameraSetLamp(self);
    for (i = 0; i < 10; i++) {
        if (sChoices[i](self)) {
            break;
        }
    }
    if (self->mSight.mSeen & kSeesHim) {
        if (gState->x13e_ == 1) {
            fn_7F16E364(1);
        }
        fn_7F1701B4(&lbl_80580A90, MapsGrounds(lbl_80580AA8));
        if (self->mMode != kBroken && self->mMode != kDisturbed && self->mCall != 0) {
            SoundPlayAt(0x5F, self->mSight.mFrom, 1);
            CameraAlarm(self);
            ScriptCall(self->mCall, NULL);
            self->mCall = 0;
        }
    }
    if (self->mSight.mSeen & kSeesTheAlly) {
        if (gState->x13e_ == 1) {
            fn_7F16E364(2);
        }
        if (!(fn_7F16E37C() & 1)) {
            fn_7F1701B4(fn_7F37E8A4(), MapsGrounds(fn_7F37E8C8()->mMapBit));
        }
    }
    self->mRadar.mFlags &= ~4;
    gCurrentMap = self->mControl.mMapBit;
    switch (self->mMode) {
    case kSwings:
        CameraSwings(self);
        break;
    case kSeesSnake:
        CameraSeesSnake(self);
        break;
    case kSeesAlly:
        CameraSeesAlly(self);
        break;
    case kTold:
        CameraWasTold(self);
        break;
    case kAlarmed:
        CameraSearches(self);
        break;
    case kDisturbed:
        CameraDisturbed(self);
        break;
    case kLooksAtGuard:
        CameraSeesGuard(self);
        break;
    case kShoots:
        CameraShootsNikita(self);
        break;
    case kSentTo:
        CameraSentTo(self);
        break;
    case kBroken:
        CameraBroken(self);
        break;
    }
    CameraLimitTurn(self);
    fn_7F023170(&self->mControl);
    CameraPlace(self);
    {
        Angles turn = {-0x118, 0, 0, 0};

        TransformSet(&self->mBody.mObject->mParts[kPartHead].mMatrix);
        TransformTurn(&turn);
        TransformGet2(&at);
    }
    TargetSetMatrix(&self->mTargets[kBoxExtra], &at, gCurrentMap);
    TargetSetMatrix(&self->mTargets[kBoxStand], &self->mBody.mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetMatrix(&self->mTargets[kBoxHead], &self->mBody.mObject->mParts[kPartHead].mMatrix, gCurrentMap);
    TargetSetMatrix(&self->mTargets[kBoxLens], &self->mBody.mObject->mParts[kPartHead].mMatrix, gCurrentMap);
    TargetSetMatrix(&self->mTargets[kBoxNeck], &self->mBody.mObject->mParts[kPartHead].mMatrix, gCurrentMap);
    CameraMessages(self);
    if (self->mControl.mMapBit == lbl_80580AA8 && self->mYawBefore != self->mControl.mRotation.y) {
        CameraTurnSound(self);
    }
    self->mYawBefore = self->mControl.mRotation.y;
}

static void WatchCameraEnd(WatchCamera* self) {
    fn_7F042AAC(&self->mBody);
    fn_7F023E10(&self->mControl);
    RadarRemove(&self->mRadar);
    TargetEnd(&self->mTargets[0]);
}

static Vec4 sLampGun = {-55.0f, 185.0f, 250.0f, 1.0f};
static Vec4 sLampSecond = {75.0f, 160.0f, 355.0f, 1.0f};
static Vec4 sLampPlain = {82.0f, 167.0f, 355.0f, 1.0f};

static void CameraClearMode(WatchCamera* self);

s32 WatchCameraInit(WatchCamera* self, s32 name, s32 map, s32 kind) {
    s32 model, texture;
    s16 i;
    s16 yaw;
    Matrix matrix;
    s32 numbers[3];
    Vec4 at;
    Angles turn;

    self->mJerkTime = 1;
    self->mUrgency = kNever;
    self->mSquad = fn_7F1701F4();
    self->mTold = 0;
    self->mNumber = fn_7F17036C();
    switch (self->mNumber % 4) {
    case 0:
        self->mTurnSound = 0x5E;
        self->mJerkSound = 0xB7;
        break;
    case 1:
        self->mTurnSound = 0xB4;
        self->mJerkSound = 0xB8;
        break;
    case 2:
        self->mTurnSound = 0xB5;
        self->mJerkSound = 0xB9;
        break;
    case 3:
        self->mTurnSound = 0xB6;
        self->mJerkSound = 0xBA;
        break;
    default:
        self->mTurnSound = 0;
        self->mJerkSound = 0;
        break;
    }
    self->mKind = kind;
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &at);           /* the fourth number is whatever follows them: the game's mistake */
    } else {
        at = lbl_7F493220;
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        self->mStart.x = numbers[0];
        self->mStart.y = numbers[1];
        self->mStart.z = 0;
    } else {
        self->mStart = gNoAngles;
    }
    self->mSwing = ScriptNumber('d', 0x200);
    if (self->mSwing > 2000) {
        self->mSwing = 2000;
    }
    self->mSwingAlarm = ScriptNumber('a', self->mSwing);
    if (self->mSwingAlarm > 2000) {
        self->mSwingAlarm = 2000;
    }
    if (ScriptFind('O') != NULL) {
        self->mCall = ScriptNextNumber();
    }
    yaw = 0;
    if (ScriptFind('c') == NULL) {
        self->mMiddle = self->mStart.y;
    } else {
        self->mMiddle = ScriptNextNumber();
        if (ScriptMore() != NULL) {
            yaw = ScriptNextNumber();
        }
    }
    self->mField.x = ScriptNumber('x', 0x200);
    self->mField.y = ScriptNumber('y', 0x200);
    self->mField.z = 0;
    if (ScriptFind('i') != NULL) {
        for (i = 0; i <= 3; i++) {
            if (ScriptMore() != NULL) {
                self->mRanges[i] = ScriptNextNumber();
            } else {
                self->mRanges[i] = self->mRanges[0];
            }
        }
    } else {
        self->mRanges[0] = self->mRanges[1] = self->mRanges[2] = self->mRanges[3] = 4000.0f;
    }
    SightInit(&self->mSight, &self->mField, self->mRanges[0]);
    self->mSwingBack = 0;
    self->mState = ScriptNumber('s', 0);
    self->mSwingWait = ScriptNumber('w', 60);
    self->mScript = ScriptNumber('e', 0);
    if (ScriptFind('n') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        self->mNikitaMost = numbers[0];
    } else {
        self->mNikitaMost = 600;
    }
    texture = ScriptNumber('l', -1);
    self->mName = name;
    self->mJerkWait = 0;
    self->mWait = 0;
    CameraClearMode(self);
    self->mSight.mTo = &lbl_80580A90;
    self->mSight.mFrom = &self->mEye;
    if (self->mState == 0) {
        if (kind == kCameraSecond) {
            model = 0xAE5BB9;
        } else if (kind == kCameraPlain) {
            model = 0x1DB23;
        } else {
            model = NameHash("gcm");
        }
    } else {
        if (kind == kCameraSecond) {
            model = 0x7F8D0A;
        } else if (kind == kCameraPlain) {
            model = 0x268BDD;
        } else {
            model = NameHash("gcm");
        }
    }
    if (kind == kCameraSecond) {
        self->mBrokenModel = ResourceGet(ResourceId(0x7F8D0A, 'k'));
    } else if (kind == kCameraPlain) {
        self->mBrokenModel = ResourceGet(ResourceId(0x268BDD, 'k'));
    } else if (kind == kCameraGun) {
        self->mBrokenModel = ResourceGet(ResourceId(NameHash("gcm"), 'k'));
    }
    fn_7F04272C(&self->mBody, model, 0x122);
    fn_7F042B20(&self->mBody, &self->mLighting);
    fn_7F022FB4(&self->mControl, name, map, 0);
    if (texture != -1) {
        ObjectSetKind(self->mBody.mObject, (s16)texture);
    }
    fn_7F023E5C(&self->mControl, &self->mBody);
    fn_7F024034(&self->mControl);
    fn_7F023FCC(&self->mControl);
    self->mControl.x30_ = 0x10;
    self->mControl.mFlags = 0x2513;
    self->mControl.mPosition = at;
    turn = gNoAngles;
    turn.y = self->mStart.y;
    TransformMake(&at, &turn);
    TransformMove(&self->mBody.mObject->mParts[kPartHead].x120_);
    TransformGet2(&matrix);
    MatrixGetPlace(&matrix, &self->mPosition);
    self->mMap = self->mControl.mMapBit;
    self->mSight.mAngles = self->mStart;
    self->mControl.mTurn = self->mSight.mAngles;
    self->mControl.mRotation = self->mControl.mTurn;
    self->mYaw = yaw;
    self->mControl.mRotation.y = self->mMiddle + yaw;
    self->mControl.mTurn.y = self->mMiddle + yaw;
    fn_7F023170(&self->mControl);
    ObjectUseTextures(self->mBody.mObject, self->mControl.mMapBit);
    TransformMake(&self->mControl.mPosition, &self->mControl.mTurn);
    TransformToObject(self->mBody.mObject);
    RadarAdd(&self->mRadar, &self->mBelow, 0xB, self->mMap);
    CameraInitRadar(self);
    if (self->mState != 0) {
        self->mRadar.mFlags &= ~1;
    }
    if (ScriptFind('v') != NULL && ScriptMore() != NULL) {
        s32 above = ScriptNextNumber();

        if (ScriptMore() != NULL) {
            s32 below = ScriptNextNumber();

            fn_7F03C1DC(&self->mRadar, above - at.y, below - at.y);
        }
    }
    CameraInitTargets(self);
    self->mLamp.x = 127.0f;
    self->mLamp.y = 127.0f;
    self->mLamp.z = 127.0f;
    self->mLamp.w = 127.0f;
    self->x7b0_ = 0x80010001;
    if (self->mKind == kCameraGun) {
        ActorLink(self, NewLampGlow(&self->mBody.mObject->mParts[kPartHead].mMatrix, &sLampGun, &self->mLamp, 110, 0));
    } else if (self->mKind == kCameraSecond) {
        ActorLink(self, NewLampGlow(&self->mBody.mObject->mParts[kPartHead].mMatrix, &sLampSecond, &self->mLamp, 110, 0));
    } else {
        ActorLink(self, NewLampGlow(&self->mBody.mObject->mParts[kPartHead].mMatrix, &sLampPlain, &self->mLamp, 110, 0));
    }
    self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[kPartHead], NULL, &self->mControl);
    ActorLink(self, self->mMarks);
    self->mYawBefore = self->mControl.mRotation.y;
    self->mSparkTime = 0;
    if (self->mState & 1) {
        CameraSetMode(self, kBroken);
        self->mRadar.mFlags &= 1;           /* the game's mistake: ~1 was meant */
        self->mUrgency = 0;
        self->mControl.mTurn.x = 750;
        self->mTargets[kBoxHead].mFlags &= ~0x200;
    } else if (self->mState & 2) {
        CameraSetMode(self, kBroken);
        self->mBody.mObject->mParts[kPartHead].mFlags |= kHiddenParts;
        self->mTargets[kBoxHead].mFlags |= kTargetOff;
        self->mTargets[kBoxNeck].mFlags |= kTargetOff;
        self->mUrgency = 0;
        self->mRadar.mFlags &= ~1;
        self->mTargets[kBoxHead].mFlags &= ~0x200;
    }
    return 1;
}

static void CameraClearMode(WatchCamera* self) {
    self->mMode = 0;
    self->mStep = 0;
    self->x7db_ = 0;
    self->x7dc_ = 0;
}

#define NEW_CAMERA(name, map, kind)                                                         \
    WatchCamera* self = ActorNew(6, 0x4000, sizeof(WatchCamera), 0x30);                     \
                                                                                            \
    if (self != NULL) {                                                                     \
        ActorSetFuncs(self, (ActorFunc)WatchCameraUpdate, (ActorFunc)WatchCameraEnd);       \
        self->mActor.mFlags |= 0x80;                                                        \
        self->mActor.mSibling = NULL;                                                       \
        self->mActor.mOwner = NULL;                                                         \
        self->mActor.mChild = NULL;                                                         \
        self->mActor.mMessage = ActorDefaultMessage;                                        \
        if (WatchCameraInit(self, name, map, kind) == 0) {                                  \
            ActorEnd(self);                                                                 \
            return NULL;                                                                    \
        }                                                                                   \
    }                                                                                       \
    return self

void* NewWatchCamera(s32 name, s32 map) {
    NEW_CAMERA(name, map, kCameraPlain);
}

void* NewWatchCamera2(s32 name, s32 map) {
    NEW_CAMERA(name, map, kCameraSecond);
}

void* NewGunCamera(s32 name, s32 map) {
    NEW_CAMERA(name, map, kCameraGun);
}
