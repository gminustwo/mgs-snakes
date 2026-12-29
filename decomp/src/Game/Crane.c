#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/PadVibration.h"
#include "Game/Raven.h"
#include "Game/SmokeColumn.h"
#include "Game/SoundPlace.h"
#include "Game/Spray.h"
#include "Game/StageSound.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* The crane of area21a. It goes back and forth between two places; the first blast takes it off its rail, the second one lets it fall. */

enum { kFull = 255, kSnakeName = 0xF6D542 };
#define kBlasts 0x203E0             /* the weapons that harm it */

enum {                              /* mWhole */
    kCraneIsWhole = 0,
    kCraneHangs = 1,
    kCraneIsGone = 2
};

enum {                              /* mState */
    kStateWait = 0,                 /* while it is whole */
    kStateRun = 1,
    kStateRunFast = 2,
    kStateStop = 3,
    kStateTurn = 4,
    kStateHit = 6,                  /* after the first blast */
    kStateFall = 8,                 /* after the second */
    kStateDown = 9
};

enum {                              /* mBegin, how a stage finds it */
    kBeginWhole = 0,
    kBeginHangs = 1,
    kBeginGone = 2
};

typedef struct Crane {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Body mBody;                     /* 0x020 */
    Body mArm;                      /* 0x04C */
    s32 x78_[2];
    Target mTarget;                 /* 0x080  these two can be hit, */
    Target mTarget2;                /* 0x140 */
    Target mAttack;                 /* 0x200  and this one hits Snake */
    Lighting mLight;                /* 0x2C0 */
    Lighting mArmLight;             /* 0x340 */
    s32 mName;                      /* 0x3C0 */
    s32 x3c4_;
    MovingWall* mWall;              /* 0x3C8 */
    s32 x3cc_;
    MovingWall* mWall2;             /* 0x3D0 */
    s32 x3d4_;
    s32 mPlaceCount;                /* 0x3D8 */
    Vec4 mPlaces[2];                /* 0x3DC  between these it goes */
    s32 mIsHit;                     /* 0x3FC */
    s32 mState;                     /* 0x400 */
    s32 mStep;                      /* 0x404  within the state */
    s32 mTime;                      /* 0x408 */
    s32 mWait;                      /* 0x40C  frames */
    s32 mWay;                       /* 0x410  1 or -1 */
    s16 mLength[4];                 /* 0x414  from the first place to the second */
    Vec4 mShake;                    /* 0x41C */
    Vec4 mPlace;                    /* 0x42C */
    Vec4 mFallen;                   /* 0x43C  how far */
    Angles mRotation;               /* 0x44C */
    Angles mArmTurn;                /* 0x454  it swings */
    s32 x45c_[2];
    s32 mPart;                      /* 0x464  0 to 255: how far it is */
    s32 mMap;                       /* 0x468 */
    s32 mHits;                      /* 0x46C */
    s32 mSmokeFrames;               /* 0x470  up to 150 */
    s32 mIsLow;                     /* 0x474 */
    s32 mHitFrame;                  /* 0x478 */
    s32 mCanFall;                   /* 0x47C */
    s32 mLastFrame;                 /* 0x480 */
    s32 mDeathScript;               /* 0x484  for whom it hits, -1: none any more */
    s32 mHitScript;                 /* 0x488  called with the number of the hit and mPart */
    s32 mPitScript;                 /* 0x48C  when Snake goes over there */
    s32 mAge;                       /* 0x490  counts to 10, from 222 on up to 1001 */
    s32 mBegin;                     /* 0x494 */
    s32 mBeginPart;                 /* 0x498 */
    s32 x49c_;                      /* 0x49C  0 */
    s32 mVibrateFrames;             /* 0x4A0 */
    s32 mVibrateWait;               /* 0x4A4 */
    s32 mVibrateKind;               /* 0x4A8 */
    u32 mBlastSound;                /* 0x4AC */
    u32 mStopSound;                 /* 0x4B0 */
    u32 mRunSound;                  /* 0x4B4 */
    u8 mRunVolume;                  /* 0x4B8 */
    u8 mStopVolume;                 /* 0x4B9 */
    u8 x4ba_[6];
} Crane;
CHECK_OFFSETOF(Crane, mTarget, 0x80);
CHECK_OFFSETOF(Crane, mPlace, 0x42C);
CHECK_OFFSETOF(Crane, mRunVolume, 0x4B8);
CHECK_SIZEOF(Crane, 0x4C0);

/* Four random places' worth of numbers are drawn around the crane, and nothing is made of them. */
static void CraneSparks(Vec4* at) {
    RandomSigned(0x200);
    RandomSigned(0x100);
    RandomSigned(0x40);
    RandomUnsigned(0x80);
    if (gFrames % 4 == 0) {
        RandomSigned(0x200);
        RandomSigned(0x100);
        RandomSigned(0x40);
        RandomSigned(0x80);
    }
}

static void CraneDust(Vec4* at) {
    RandomSigned(0x800);
    RandomSigned(0x800);
    RandomUnsigned(0x80);
}

/* The corner of the box that is the farthest one way, or of two such the one farther along the other axis. low, high: the edge there */
#define FIND_EDGE(low, high, start, isFarther, axis, isFarther2, axis2)                                             \
    low = start;                                                                                                    \
    n = 0;                                                                                                          \
    for (i = 0; i < 8; i++) {                                                                                       \
        if (corners[i].axis isFarther low.axis || (low.axis == corners[i].axis && corners[i].axis2 isFarther2 low.axis2)) {   \
            n = i;                                                                                                  \
            low = corners[i];                                                                                       \
        }                                                                                                           \
    }                                                                                                               \
    if (n >= 4) {                                                                                                   \
        n -= 4;                                                                                                     \
    }                                                                                                               \
    high = low;                                                                                                     \
    low.y = corners[n].y < corners[n + 4].y ? corners[n].y : corners[n + 4].y;                                      \
    high.y = corners[n].y > corners[n + 4].y ? corners[n].y : corners[n + 4].y

#define WALL_END(to, low, high)                                                                                     \
    to[0] = low.x;                                                                                                  \
    to[2] = low.z;                                                                                                  \
    to[1] = low.y;                                                                                                  \
    to[3] = high.y - low.y

/* Its walls go from corner to corner of the turned box. */
static void CranePlaceWalls(Crane* self, Matrix* matrix, const s16* min, const s16* max) {
    Vec4 corners[8];
    Vec4 high[4];
    Vec4 low[4];
    s32 from[4], to[4];
    s32 i, n;

    corners[0].x = min[0];
    corners[0].y = min[1];
    corners[0].z = min[2];
    corners[1].x = min[0];
    corners[1].y = min[1];
    corners[1].z = max[2];
    corners[2].x = max[0];
    corners[2].y = min[1];
    corners[2].z = max[2];
    corners[3].x = max[0];
    corners[3].y = min[1];
    corners[3].z = min[2];
    corners[4].x = min[0];
    corners[4].y = max[1];
    corners[4].z = min[2];
    corners[5].x = min[0];
    corners[5].y = max[1];
    corners[5].z = max[2];
    corners[6].x = max[0];
    corners[6].y = max[1];
    corners[6].z = max[2];
    corners[7].x = max[0];
    corners[7].y = max[1];
    corners[7].z = min[2];
    TransformSet(matrix);
    TransformPoints(corners, corners, 8);
    FIND_EDGE(low[0], high[0], corners[0], <, x, <, z);
    FIND_EDGE(low[1], high[1], corners[0], >, z, <, x);
    FIND_EDGE(low[2], high[2], corners[0], >, x, >, z);
    FIND_EDGE(low[3], high[3], corners[0], <, z, >, x);
    WALL_END(from, low[1], high[1]);
    WALL_END(to, low[2], high[2]);
    fn_7F10BB20(self->mWall, from, to);
    WALL_END(from, low[0], high[0]);
    WALL_END(to, low[3], high[3]);
    fn_7F10BB20(self->mWall2, from, to);
}

static s32 CraneReadPlaces(char* at, Vec4* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        ScriptFloats3(at, &to->x);
        to++;
        count++;
    }
    return count;
}

static void CraneMove(Crane* self) {
    s32 part = self->mPart;

    self->mPlace.x = self->mPlaces[0].x + self->mLength[0] * part / kFull + self->mShake.x + self->mFallen.x;
    self->mPlace.y = self->mPlaces[0].y + self->mLength[1] * part / kFull + self->mShake.y + self->mFallen.y;
    self->mPlace.z = self->mPlaces[0].z + self->mLength[2] * part / kFull + self->mShake.z + self->mFallen.z;
    if (self->mIsLow == 0 && self->mPlace.y <= 1000.0f) {
        self->mIsLow = 0x100;
    }
    if (self->mHits != 0 && self->mSmokeFrames < 150) {
        Vec4 at;

        self->mSmokeFrames++;
        at.x = self->mPlace.x + -2400.0f;
        at.y = self->mPlace.y + -1500.0f;
        at.z = self->mPlace.z;
        if (self->mBegin == kBeginWhole) {
            CraneSparks(&at);
        }
    }
}

static u8 CraneVolume(const Vec4* at, u8 share) {
    u8 heard = SoundVolumePercent(SoundVolumeAt(at, 1), share);
    s32 percent = StageSoundVolume();
    u8 volume;

    volume = (u8)heard + 20;
    volume = (u8)volume < 75 ? 75 : (u8)volume > 100 ? 100 : (u8)volume;
    if (percent < 100) {
        volume = volume * percent / 100;
    }
    return volume;
}

static void CraneSoundStop(Crane* self) {
    u16 sound;
    u8 level;

    if (fn_80051BB0(self->mRunSound, 0, 0)) {
        fn_80050B54(self->mRunSound, 30);
        self->mRunSound = 0;
    }
    sound = fn_8004F994(0x782, 0, &self->mStopVolume, 0, &level);
    if (sound != 0) {
        u8 volume = CraneVolume(&self->mPlace, self->mStopVolume);

        self->mStopSound = fn_80050158(sound, volume, &self->mPlace, 0x31, 0, 0);
        fn_7F397048(self->mStopSound, 0, level, 100);
    }
}

static s32 CraneWait(Crane* self) {
    switch (self->mStep) {
    case 0: {
        Vec4 at = self->mPlace;

        at.x -= 1500.0f;
        SoundPlayAt(0x783, &at, 1);
        self->mWait = RandomUnsigned(0x80) + 0x100;
        self->mStep = 1;
    }
    case 1:
        if (self->mWait-- > 0) {
            return 0;
        }
        break;
    }
    return 1;
}

static void CraneSoundRun(Crane* self) {
    u8 level;

    if (!fn_80051BB0(self->mRunSound, 0, 0)) {
        u16 sound = fn_8004F994(0x781, 0, &self->mRunVolume, 0, &level);

        if (sound != 0) {
            self->mRunSound = fn_80050158(sound, self->mRunVolume, &self->mPlace, 0x20, 0, 0);
            fn_7F397048(self->mRunSound, 0, level, 100);
        }
    } else {
        s32 volume = fn_80052050(CraneVolume(&self->mPlace, self->mRunVolume));

        fn_800506B8(self->mRunSound, volume, 0);
    }
}

static void CraneSounds(Crane* self) {
    if (self->mBlastSound != 0 && fn_80051BB0(self->mBlastSound, 0, 0)) {
        s32 volume = fn_80052050(StageSoundVolume());

        fn_800506B8(self->mBlastSound, volume, 3);
    }
    if (self->mStopSound != 0 && fn_80051BB0(self->mStopSound, 0, 0)) {
        fn_800506B8(self->mStopSound, fn_80052050(CraneVolume(&self->mPlace, self->mStopVolume)), 3);
    }
    if (self->mRunSound != 0 && fn_80051BB0(self->mRunSound, 0, 0)) {
        fn_800506B8(self->mRunSound, fn_80052050(CraneVolume(&self->mPlace, self->mRunVolume)), 3);
    }
}

/* The next three return 1 when they are through. */
static s32 CraneRun(Crane* self) {
    switch (self->mStep) {
    case 0:
        self->mWait = RandomUnsigned(0x40) + 0x40;
        self->mTime = 0;
        self->mStep = 1;
    case 1:
        CraneSoundRun(self);
        if (fn_7F0688B8() - self->mLastFrame > 50) {
            self->mLastFrame = fn_7F0688B8();
        }
        if (self->mPart > kFull) {
            self->mPart = kFull;
            self->mWay = -1;
            return 1;
        }
        if (self->mPart < 0) {
            self->mPart = 0;
            self->mWay = 1;
            return 1;
        }
        if (self->mWait-- > 0) {
            if (self->mWait & 1) {
                self->mPart += self->mWay;
            }
            return 0;
        }
        break;
    }
    return 1;
}

static s32 CraneRunFast(Crane* self) {
    switch (self->mStep) {
    case 0:
        self->mTime = 0;
        self->mWait = RandomUnsigned(0x100) + 0x80;
        self->mStep = 1;
    case 1:
        CraneSoundRun(self);
        if (fn_7F0688B8() - self->mLastFrame > 50) {
            self->mLastFrame = fn_7F0688B8();
        }
        if (self->mPart > kFull) {
            self->mPart = kFull;
            self->mWay = -1;
            return 1;
        }
        if (self->mPart < 0) {
            self->mPart = 0;
            self->mWay = 1;
            return 1;
        }
        if (self->mWait-- > 0) {
            if (self->mWait & 1) {
                self->mPart += self->mWay * 2;
            }
            return 0;
        }
        break;
    }
    return 1;
}

static s32 CraneStop(Crane* self) {
    switch (self->mStep) {
    case 0:
        self->mTime = 0x40;
        self->mWait = 16;
        self->mStep = 1;
        CraneSoundStop(self);
    case 1:
        if (self->mWait-- > 0) {
            self->mShake.z = RandomSigned(16);
            return 0;
        }
        self->mShake = lbl_7F493220;
        break;
    }
    return 1;
}

#define SHAKE()                             \
    self->mShake.x = RandomSigned(16);      \
    self->mShake.y = RandomSigned(16);      \
    self->mShake.z = RandomSigned(16)

/* It comes off its rail and tilts. */
static s32 CraneBreak(Crane* self) {
    switch (self->mStep) {
    case 0:
        if (self->mBegin != kBeginHangs && self->mBegin != kBeginGone) {
            CraneSoundStop(self);
        } else {
            self->mTime = 0;
            self->mWait = 48;
            self->mStep = 1;
        }
        if (self->mBlastSound != 0 && fn_80051AA0(self->mBlastSound)) {
            fn_80051A5C(self->mBlastSound);
            self->mTime = 0;
            self->mWait = 48;
            self->mStep = 1;
        }
        return 0;
    case 1:
        if (self->mWait-- > 0) {
            self->mRotation.z += 3;
            self->mFallen.y -= 15.0f;
            self->mFallen.x += 4.0f;
            SHAKE();
            return 0;
        }
        self->mWait = 48;
        self->mStep = 2;
    case 2:
        if (self->mWait-- > 0) {
            self->mRotation.x += 3;
            self->mRotation.y += 2;
            self->mFallen.z += 7.0f;
            SHAKE();
            return 0;
        }
        self->mWait = 96;
        self->mStep = 3;
    case 3:
        if (self->mWait-- > 0) {
            self->mRotation.x += 2;
            self->mRotation.y += 1;
            self->mFallen.z += 4.0f;
            SHAKE();
            return 0;
        }
        self->mShake = lbl_7F493220;
        break;
    }
    return 1;
}

static s32 CraneFall(Crane* self) {
    switch (self->mStep) {
    case 0:
        if (self->mBegin != kBeginGone) {
            self->mWait = 160;
            self->mStep = 1;
        }
        return 0;
    case 1:
        if (self->mWait-- > 0) {
            self->mRotation.x += 10;
            self->mFallen.y -= 80.0f;
            self->mPlace.y -= 80.0f;
            if (self->mWait == 70) {
                Vec4 at = self->mPlace;

                at.y = -1400.0f;
                NewSpray(&at, 480, 360);
            }
            if (self->mWait == 20) {
                SoundStartWith(0x8B0, 63, NULL, 0, 0);
            }
            return 0;
        }
        self->mShake = lbl_7F493220;
        break;
    }
    return 1;
}

static s32 CraneSink(Crane* self) {
    switch (self->mStep) {
    case 0:
        self->mWait = 100;
        self->mStep = 2;
    case 2:
        if (self->mWait-- > 0) {
            Vec4 at;

            self->mFallen.y -= 15.0f;
            at = self->mPlace;
            at.y = -1000.0f;
            if (self->mWait == 98) {
                Vec4 smoke = self->mPlace;

                smoke.y += 2000.0f;
                NewSmokeColumn(&smoke, 480, 2000.0f);
            }
            if (self->mBegin != kBeginGone) {
                CraneDust(&at);
            }
            return 0;
        }
        self->mShake = lbl_7F493220;
        break;
    }
    return 1;
}

static void CraneWork(Crane* self) {
    switch (self->mState) {
    case kStateStop:
        if (CraneStop(self)) {
            if (RandomUnsigned(16) < 8) {
                self->mState = kStateRun;
            } else {
                self->mState = kStateRunFast;
            }
            self->mStep = 0;
        }
        break;
    case kStateTurn:
        if (CraneStop(self)) {
            self->mState = kStateWait;
            self->mStep = 0;
        }
        break;
    case kStateWait:
        if (CraneWait(self)) {
            self->mState = kStateStop;
            self->mStep = 0;
        }
        break;
    case kStateRun:
        if (CraneRun(self)) {
            self->mState = kStateTurn;
            self->mStep = 0;
        }
        break;
    case kStateRunFast:
        if (CraneRunFast(self)) {
            self->mState = kStateTurn;
            self->mStep = 0;
        }
        break;
    }
    self->mTime++;
    self->mArmTurn.x = AngleSin(self->mTime * self->mWay * 64) / (self->mTime * 4 + 64);
    if (self->mTime > 0x100) {
        self->mArmTurn.x = 0;
    }
}

static void CraneWreck(Crane* self) {
    switch (self->mState) {
    case kStateHit:
        if (CraneBreak(self)) {
            self->mState = kStateFall;
            self->mStep = 0;
        }
        break;
    case kStateFall:
        if (self->mHits >= 2 && CraneFall(self)) {
            self->mState = kStateDown;
            self->mStep = 0;
        }
        break;
    case kStateDown:
        CraneSink(self);
        break;
    }
    self->mTime++;
    self->mArmTurn.x = AngleSin(self->mTime * self->mWay * 64) * 4 / (self->mTime * 4 + 64);
    if (self->mTime > 0x200) {
        self->mArmTurn.x = 0;
    }
}

static void CraneAct(Crane* self) {
    switch (self->mIsHit) {
    case 0:
        CraneWork(self);
        break;
    case 1:
        CraneWreck(self);
        break;
    }
}

static void CraneTellHit(Crane* self, s32 hit) {
    ScriptArgs args;
    s32 values[2];

    values[0] = hit;
    values[1] = self->mPart;
    args.mCount = 2;
    args.mValues = values;
    if (self->mHitScript != -1) {
        ScriptCall(self->mHitScript, &args);
    }
}

static const u8 sVibrate[] = {5, 6, 3, 5, 2, 15, 0, 0};
static const u8 sVibrate2[] = {5, 6, 3, 5, 2, 15, 0, 0};
static const u8 sVibrateEnd[] = {5, 6, 3, 5, 2, 15, 0, 0};
static const u8 sVibrateEnd2[] = {5, 6, 3, 5, 2, 15, 0, 0};

/* Snake lives on for what the script is about to show. */
#define KEEP_ALIVE()                        \
    if (gState->mLife == 0) {               \
        gPlayStopWait = 0;                  \
        gSnakeControl->mFlags &= ~0x10;     \
        gState->mLife = 1;                  \
    }

/* A stage that begins later in the story finds it at the place where it was hit. */
#define SHOW_HIT()                                                                                      \
    switch (self->mBegin) {                                                                             \
    case kBeginGone:                                                                                    \
        break;                                                                                          \
    case kBeginWhole:                                                                                   \
        CraneTellHit(self, 1);                                                                          \
        break;                                                                                          \
    case kBeginHangs:                                                                                   \
        self->mPart = self->mBeginPart;                                                                 \
        self->mPlace.z = self->mPlaces[0].z + self->mLength[2] * self->mPart / kFull;                   \
        break;                                                                                          \
    }

static void CraneUpdate(Crane* self) {
    Target* target;
    Target* target2;
    Target* attack;
    Matrix matrix, whole, armMatrix;
    Vec4 at, offset, armOffset, armPlace;
    s16 min[4], max[4];

    CraneSounds(self);
    MapSetCurrent(self->mMap);
    if (self->mBegin == kBeginGone) {
        self->mBody.mObject->mFlags |= 0x3000;
        self->mArm.mObject->mFlags |= 0x3000;
    }
    if (self->mVibrateFrames > 0) {
        self->mVibrateFrames--;
        switch (self->mVibrateKind) {
        case 0:
            self->mVibrateWait--;
            break;
        case 1:
            if (self->mVibrateWait == 0) {
                self->mVibrateWait = -1;
                NewPadVibration(sVibrate, 1);
                NewPadVibration(sVibrate2, 2);
            }
            break;
        }
        if (self->mVibrateFrames == 0) {
            NewPadVibration(sVibrateEnd, 1);
            NewPadVibration(sVibrateEnd2, 2);
        }
    }
    if (self->mAge < 10) {
        self->mAge++;
    }
    if (self->mAge > 8 && gSnakePosition.x < -8400.0f
        && ((gSnakePosition.z < -5000.0f && gSnakePosition.z > -12500.0f) || gSnakePosition.z > -2000.0f)
        && !(gSnakeStatus & 0x40) && self->mPitScript != -1) {
        KEEP_ALIVE();
        ScriptCall(self->mPitScript, NULL);
        self->mPitScript = -1;
        self->mDeathScript = -1;
        self->mVibrateKind = 1;
        self->mVibrateFrames = 48;
        self->mVibrateWait = 0;
    }
    if (self->mAge > 1000) {
        return;
    }
    if (self->mAge > 200) {
        self->mAge++;
    }
    CraneAct(self);
    CraneMove(self);
    offset.x = -80.0f;
    offset.y = 195.0f;
    offset.z = 0.0f;
    TransformMake(&self->mPlace, &self->mRotation);
    TransformMove(&offset);
    fn_7F0427FC(&self->mBody);
    LightsAt(&self->mPlace, &self->mLight, &self->mBody.mObject->mLights);
    TransformMake(&self->mPlace, &self->mRotation);
    TransformMove(&offset);
    armOffset.x = -1100.0f;
    armOffset.y = 200.0f;
    armOffset.z = 0.0f;
    TransformMove(&armOffset);
    TransformTurn(&self->mRotation);
    TransformGet2(&armMatrix);
    armPlace.x = armMatrix.mRow[3].x;
    armPlace.y = armMatrix.mRow[3].y;
    armPlace.z = armMatrix.mRow[3].z;
    TransformMake(&armPlace, &self->mArmTurn);
    fn_7F0427FC(&self->mArm);
    LightsAt(&self->mPlace, &self->mArmLight, &self->mArm.mObject->mLights);
    TransformMake(&self->mPlace, &self->mRotation);
    TransformGet(&whole);
    min[0] = -3000;
    min[1] = -500;
    min[2] = -250;
    max[0] = 3000;
    max[1] = 500;
    max[2] = 250;
    whole.mRow[3].y += 500.0f;
    CranePlaceWalls(self, &whole, min, max);
    if ((self->mHits == 2 && self->mAge > 600) || self->mBegin == kBeginGone) {
        self->mWall->mFlags = 0xD70;
        self->mWall2->mFlags = 0xD70;
    } else {
        self->mWall->mFlags = 0x570;
        self->mWall2->mFlags = 0x570;
    }
    target = &self->mTarget;
    target2 = &self->mTarget2;
    attack = &self->mAttack;
    if (self->mHits == 0) {
        if (self->mBegin != kBeginWhole) {
            SHOW_HIT();
            target->mHit &= ~1LL;
            target2->mHit &= ~1LL;
            if (self->mBegin != kBeginWhole) {
                self->mHits = 1;
                self->mIsHit = 1;
                self->mState = kStateHit;
                self->mStep = 0;
                return;
            }
        }
        at.x = self->mPlace.x + 200.0f + -2400.0f;
        at.y = self->mPlace.y + 500.0f + -1500.0f;
        at.z = self->mPlace.z;
        TargetSetPlace(attack, &at, gCurrentMap);
        TransformMake(&at, &self->mRotation);
        TransformGet2(&matrix);
        TargetSetMatrix(target, &matrix, gCurrentMap);
        TargetSetMatrix(target2, &matrix, gCurrentMap);
    } else if (self->mHits == 1) {
        if (self->mBegin >= kBeginGone) {
            if (self->mBegin <= kBeginHangs) {
                CraneTellHit(self, 2);
            }
            self->mHits = 2;
            self->mAge = 222;
            target->mHit &= ~1LL;
            target2->mHit &= ~1LL;
            self->mCanFall = 0;
            return;
        }
        at.x = self->mPlace.x + 500.0f + -2400.0f;
        at.y = self->mPlace.y + 500.0f + -1500.0f;
        at.z = self->mPlace.z;
        TargetSetPlace(attack, &at, gCurrentMap);
        at.x -= 100.0f;
        at.y -= 200.0f;
        at.z += 100.0f;
        TransformMake(&at, &self->mRotation);
        TransformGet2(&matrix);
        TargetSetMatrix(target, &matrix, gCurrentMap);
        TargetSetMatrix(target2, &matrix, gCurrentMap);
    } else if (self->mCanFall != 0 && self->mBegin >= kBeginGone) {
        self->mAge = 222;
    }
    TargetAdd(attack);
}

static void CraneHits(Target* attack, Target* target, void* data) {
    Crane* self = data;

    if (target->mName == kSnakeName && self->mDeathScript != -1) {
        KEEP_ALIVE();
        ScriptCall(self->mDeathScript, NULL);
        self->mPitScript = -1;
        self->mDeathScript = -1;
        SoundPlayAt(0x6DB, &self->mPlace, 1);
        self->mVibrateKind = 0;
        self->mVibrateFrames = 48;
        self->mVibrateWait = 10;
    }
}

static void CraneIsHit(Target* attack, Target* target, void* data) {
    Crane* self = data;

    if (self->mHitFrame == gFrames) {
        return;
    }
    self->mHitFrame = gFrames;
    if (self->mHits == 0) {
        if (target->mHit & 1) {
            SHOW_HIT();
            target->mHit &= ~1LL;
            if (attack->mKind & kBlasts) {
                self->mHits = 1;
                self->mIsHit = 1;
                self->mState = kStateHit;
                self->mStep = 0;
                self->mBlastSound = fn_800501FC(0x1E1, 100, NULL, 0, 0, 0, 0x31, 0, 1, 0);
            }
        }
    } else if (self->mHits == 1) {
        if ((target->mHit & 1) && (attack->mKind & kBlasts)) {
            if (self->mBegin <= kBeginHangs) {
                CraneTellHit(self, 2);
            }
            self->mHits = 2;
            self->mAge = 222;
            target->mHit &= ~1LL;
            self->mCanFall = 0;
        }
    }
}

static void CraneInitTargets(Crane* self, u32 map) {
    Vec4 offset = {-500.0f, 650.0f, -50.0f, 0.0f};
    Vec4 size = {250.0f, 950.0f, 180.0f, 0.0f};
    Target* target;

    target = &self->mTarget;
    TargetInit(target, 0x2004001, map, 2, &size, &offset);
    TargetSetFunc(target, CraneIsHit, self);
    TargetAdd(target);
    target = &self->mAttack;
    TargetInit(target, 0x1000001, map, 1, &size, &offset);
    TargetSetFunc(target, CraneHits, self);
    self->mCanFall = 1;
    offset.x = 2100.0f;
    offset.y = 1600.0f;
    size.x = 2700.0f;
    size.y = 200.0f;
    target = &self->mTarget2;
    TargetInit(target, 0x2004001, map, 2, &size, &offset);
    TargetSetFunc(target, CraneIsHit, self);
    TargetAdd(target);
}

/* An option's number, or another one without it. */
#define READ_NUMBER(field, letter, other)   \
    at = ScriptFind(letter);                \
    if (at != NULL) {                       \
        field = ScriptValue(at);            \
    } else {                                \
        field = other;                      \
    }

#define MAKE_WALLS(flags)                                   \
    from[0] = 0;                                            \
    from[2] = 0;                                            \
    from[1] = 0;                                            \
    from[3] = 1000 - from[1];                               \
    to[0] = 0;                                              \
    to[1] = 0;                                              \
    to[2] = 400;                                            \
    to[3] = 1000 - to[1];                                   \
    from[0] = 400;                                          \
    from[2] = 400;                                          \
    self->mWall = fn_7F10C1C8(bit, from, to, flags);        \
    to[0] = 400;                                            \
    to[2] = 0;                                              \
    from[0] = 0;                                            \
    from[2] = 0;                                            \
    self->mWall2 = fn_7F10C1C8(bit, from, to, flags)

static s32 CraneRead(Crane* self, s32 map) {
    Vec4 first, last;
    s32 from[4], to[4];
    char* at;
    s32 bit;

    bit = MapBit(MapNumber(MapsGrounds(map)));
    CraneInitTargets(self, map);
    at = ScriptFind('r');
    if (at != NULL) {
        self->mPlaceCount = CraneReadPlaces(at, self->mPlaces);
        self->mPlace.x = self->mPlaces[0].x;
        self->mPlace.y = self->mPlaces[0].y;
        self->mPlace.z = self->mPlaces[0].z;
    }
    self->mFallen = lbl_7F493220;
    self->mRotation = gNoAngles;
    READ_NUMBER(self->mDeathScript, 'd', -1);
    READ_NUMBER(self->mHitScript, 'p', -1);
    READ_NUMBER(self->mPitScript, 's', -1);
    READ_NUMBER(self->mBegin, 'c', 0);
    if (self->mBegin == kBeginHangs) {
        READ_NUMBER(self->mBeginPart, 'f', 0);
    }
    self->mAge = 0;
    self->mIsHit = 0;
    self->mState = kStateWait;
    self->mStep = 0;
    self->mWay = 1;
    self->mPart = 0;
    first = self->mPlaces[0];
    last = self->mPlaces[1];
    self->mLength[0] = (s32)last.x - (s32)first.x;
    self->mLength[1] = (s32)last.y - (s32)first.y;
    self->mLength[2] = (s32)last.z - (s32)first.z;
    self->mShake = lbl_7F493220;
    self->mHits = 0;
    self->mSmokeFrames = 0;
    self->mIsLow = 0;
    self->mHitFrame = 0;
    if (self->mBegin == kBeginGone) {
        MAKE_WALLS(0xD70);
    } else {
        MAKE_WALLS(0x570);
    }
    self->x49c_ = 0;
    self->mRunSound = 0;
    self->mBlastSound = 0;
    self->mStopSound = 0;
    return 0;
}

static s32 CraneInit(Crane* self, s32 map) {
    Vec4 step;
    Body* body;

    self->mMap = map;
    body = &self->mBody;
    step = lbl_7F493220;
    fn_7F04272C(body, NameHash("area21a_crane"), 2);
    fn_7F042B20(body, &self->mLight);
    fn_7F042B6C(body, &step);
    body = &self->mArm;
    fn_7F04272C(body, NameHash("area21a_crane_arm"), 2);
    fn_7F042B20(body, &self->mArmLight);
    fn_7F042B6C(body, &step);
    self->mLastFrame = fn_7F0688B8();
    self->mVibrateFrames = -1;
    self->mVibrateWait = -1;
    return 0;
}

static void CraneEnd(Crane* self) {
    fn_7F10C3F0(self->mWall);
    fn_7F10C3F0(self->mWall2);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mArm);
    if (fn_80051BB0(self->mRunSound, 0, 0)) {
        fn_80050B54(self->mRunSound, 0);
        self->mRunSound = 0;
    }
}

void* NewCrane(s32 name, s32 map) {
    Crane* self = ActorNew(4, 0x2000, sizeof(Crane), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CraneUpdate, (ActorFunc)CraneEnd);
        self->mName = name;
        if (CraneInit(self, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        CraneRead(self, map);
    }
    return self;
}
