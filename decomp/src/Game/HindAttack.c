#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Hind.h"
#include "Game/HindBoss.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/StreamPlayer.h"
#include "Game/Tank.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"

/* The Hind at one place (a guess: where Snake climbs down the tower): it comes up when he is there, looks for him, shoots, talks, follows
 * him to two other sides and flies away when he aims a weapon at it. */

enum {
    kHindWaits = 0,
    kHindRises = 1,
    kHindLooks = 2,
    kHindShoots = 3,
    kHindHovers = 4,
    kHindFollows = 5,
    kHindSideA = 6,
    kHindSideB = 7,
    kHindLeaves = 8,
    kHindGone = 9
};

typedef struct HindAttack {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    HindThing* mThing;              /* 0x25C  or NULL */
    Angles x260_;                   /* 0x260  a place, never set here */
    u8 x268_[0x10];
    s32 mName;                      /* 0x278 */
    s16 mRotorSpeed, mTailSpeed;    /* 0x27C  a frame, 4096 a turn */
    Vec4 mPlace;                    /* 0x280  where the gun is */
    Vec4 mGunPlace;                 /* 0x290  the gun, seen from the Hind */
    s32 mState;                     /* 0x2A0 */
    s32 mTime;                      /* 0x2A4  frames in this state */
    u8 x2a8_[0x20];
    s32 mClock;                     /* 0x2C8  frames, for swaying */
    Vec4 mSeen;                     /* 0x2CC  where Snake was when it began to shoot */
    s32 mSpeed;                     /* 0x2DC  a frame, along x */
    s32 mMayBegin;                  /* 0x2E0 */
    Angles x2e4_[10];               /* 0x2E4 */
    s32 mBeginScript;               /* 0x334  -1: none */
    s32 mEndScript;                 /* 0x338 */
    Vec4 mVoicePlace;               /* 0x33C  nearer to Snake than it is */
    Vec4 mMuzzle;                   /* 0x34C */
    s32 mVoices[3];                 /* 0x35C */
    s32 x368_;
    s32 mHasSpoken;                 /* 0x36C  it speaks every other time */
    s32 mCount;                     /* 0x370  since the message to begin */
    s32 mAimed;                     /* 0x374  frames with the weapon in Snake's hands */
    RadarMark mMark;                /* 0x378 */
    s32 mGunSoundTime;              /* 0x39C */
    s32 mBursts;                    /* 0x3A0 */
    u32 mRotorSound;                /* 0x3A4  see Sound/Playing.h */
    u32 mGunSound;                  /* 0x3A8 */
    Angles mTurns[25];              /* 0x3AC  HindAct reads kHindBones of them: the game's mistake */
    Vec4 mBoneAngles[kHindBones];   /* 0x474 */
    u8 x704_[0xC];
} HindAttack;
CHECK_OFFSETOF(HindAttack, mMark, 0x378);
CHECK_SIZEOF(HindAttack, 0x710);

static void HindSubtract(Vec4* a, Vec4* b, Vec4* to) {
    to->x = a->x - b->x;
    to->y = a->y - b->y;
    to->z = a->z - b->z;
}

static void HindTurnRotors(HindAttack* self) {
    self->mTurns[1].y = (self->mTurns[1].y + self->mRotorSpeed) & 0xFFF;
    self->mTurns[2].x = (self->mTurns[2].x + self->mTailSpeed) & 0xFFF;
}

/* What it did every fourth frame is gone. */
static void HindEveryFourth(HindAttack* self, s32 r4) {
    if (gFrames % 4 == 0) {
        return;
    }
}

/* Turns it to Snake, with the gun at mPlace. */
static void HindFace(HindAttack* self) {
    Matrix matrix;
    Vec4 way;
    Vec4 at;
    Vec4 gun;

    self->mControl.mPosition.x = self->mPlace.x;
    self->mControl.mPosition.y = self->mPlace.y;
    self->mControl.mPosition.z = self->mPlace.z;
    HindSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    self->mControl.mTurn.y = YawOf(way.x, way.z);
    self->mControl.mTurn.x = -YawOf(way.y, SqrtAbs(way.x * way.x + way.z * way.z));
    at = self->mControl.mPosition;
    TransformGet(&matrix);
    TransformMake(&at, &self->mControl.mRotation);
    TransformDirections(&self->mGunPlace, &gun, 1);
    VecSubtract(&at, &gun, &self->mControl.mPosition);
    TransformSet(&matrix);
}

static void HindShootAt(HindAttack* self, Angles place) {
    Vec4 at;

    at.x = place.x;
    at.y = place.y;
    at.z = place.z;
    if (at.z <= -22240.0f) {
        at.y -= 250.0f;
    }
    if (self->mTime % 2 == 0) {
        HindGunAim(&self->mBody, &self->mControl, &at, self->mTurns, 1.0f, 40.0f, 10000.0f, 512.0f, 1, &self->mMuzzle,
                   3, 4, 8);
    }
}

static void HindDrift(HindAttack* self) {
    self->mControl.mPosition.x += self->mSpeed;
    self->mPlace.x += self->mSpeed;
}

static void HindSway(HindAttack* self) {
    s32 time = self->mClock;

    self->mControl.mPosition.x += (AngleSin(time * 23) - AngleSin((time - 1) * 23)) * 2;
    self->mControl.mPosition.y += AngleSin(time * 64) - AngleSin((time - 1) * 64);
    self->mControl.mPosition.z += (AngleSin(time * 32) - AngleSin((time - 1) * 32)) * 2;
}

/* What Snake does: 0: near, 1: far, 2: left for side A, 3: back from there, 4: left for side B, 5: back. */
static s32 HindWatch(HindAttack* self) {
    Vec4 way;
    s32 length;
    s32 result;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    length = VecLength(&way);
    result = length >= 10000;
    if (gSnakePosition.z >= -10000.0f) {
        result = 2;
    }
    if (gSnakePosition.x <= -7250.0f) {
        result = 4;
    }
    if (self->mState == kHindSideA && gSnakePosition.z <= -10000.0f) {
        result = 3;
    }
    if (self->mState == kHindSideB && gSnakePosition.x >= -7250.0f) {
        result = 5;
    }
    return result;
}

#define SET_STATE(state)  \
    self->mState = state; \
    self->mTime = 0

#define KEEP_THING()                       \
    if (self->mThing != NULL) {            \
        self->mThing->mFlags |= 0x10000;   \
    }

/* Begins to shoot. Every other time it speaks first. */
#define BEGIN_SHOOTING()                                            \
    self->mState = kHindShoots;                                     \
    self->mSeen = gSnakePosition;                                   \
    self->mTime = 0;                                                \
    if (self->mHasSpoken) {                                         \
        self->mHasSpoken = 0;                                       \
    } else {                                                        \
        s32 which = RandomUnsigned(4);                              \
                                                                    \
        if (gPlayStopWait == 0) {                                   \
            switch (which) {                                        \
            case 0:                                                 \
                SoundPlayAt(0x7F6, &self->mVoicePlace, 1);          \
                StreamPlayVoice(self->mVoices[0], 0, 0x10);         \
                break;                                              \
            case 1:                                                 \
                SoundPlayAt(0x7F7, &self->mVoicePlace, 1);          \
                StreamPlayVoice(self->mVoices[1], 0, 0x10);         \
                break;                                              \
            case 2:                                                 \
                SoundPlayAt(0x7F8, &self->mVoicePlace, 1);          \
                StreamPlayVoice(self->mVoices[2], 0, 0x10);         \
                break;                                              \
            case 3:                                                 \
                SoundPlayAt(0x7F9, &self->mVoicePlace, 1);          \
                break;                                              \
            }                                                       \
            self->mHasSpoken = 1;                                   \
        }                                                           \
    }

/* A sound from Snake's place, a little towards x260_. */
#define PLAY_NEAR_SNAKE(at)                                         \
    at.x = (31.0f * gSnakePosition.x + self->x260_.x) / 32.0f;      \
    at.y = gSnakePosition.y;                                        \
    at.z = (31.0f * gSnakePosition.z + self->x260_.z) / 32.0f;      \
    HindSoundFrom(0, &at, 0x814)

#define TURN (2.0f * 3.1415927f)

static void HindAct(HindAttack* self) {
    Angles at;
    u8 volume;

    if (self->mRotorSound != 0 && self->mState != kHindRises && self->mState != kHindLeaves && self->mState != kHindGone) {
        s32 level = fn_80052050(VolumeByDistance(&self->mControl.mPosition, 50, 99, 15000, 60000));

        fn_800506B8(self->mRotorSound, level, 2);
        fn_800510DC(self->mRotorSound, &self->mControl.mPosition);
    }
    self->mMark.mAngle = self->mControl.mRotation.y;
    switch (self->mState) {
    case kHindWaits:
        if (gSnakePosition.z <= -15000.0f && self->mMayBegin) {
            Angles at;

            self->mBody.mObject->mFlags &= ~0x3000;
            SET_STATE(kHindRises);
            HindFace(self);
            ScriptCall(self->mBeginScript, NULL);
            PLAY_NEAR_SNAKE(at);
            self->mMark.mFlags &= ~1;
        }
        break;
    case kHindRises:
        HindTurnRotors(self);
        volume = VolumeByDistance(&self->mControl.mPosition, 50, 99, 15000, 60000);
        if (self->mRotorSound == 0) {
            self->mRotorSound = fn_80050158(fn_8004F994(0x7F3, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 0x25, 0, 0);
        }
        fn_80052050(volume);
        fn_800506B8(self->mRotorSound, 1, 80 - self->mTime);        /* not the volume: the game's mistake */
        fn_800510DC(self->mRotorSound, &self->mControl.mPosition);
        self->mPlace.y += 125.0f;
        self->mMark.mFlags |= 1;
        HindFace(self);
        if (self->mTime >= 80) {
            SET_STATE(kHindLooks);
        }
        break;
    case kHindLooks:
        HindTurnRotors(self);
        HindEveryFourth(self, 0);
        HindFace(self);
        HindSway(self);
        KEEP_THING();
        if (self->mTime >= 120) {
            BEGIN_SHOOTING();
        }
        break;
    case kHindShoots:
        HindTurnRotors(self);
        HindEveryFourth(self, 0);
        HindFace(self);
        HindSway(self);
        if (self->mTime == 1) {
            self->mBursts++;
        }
        if (self->mBursts > 1) {
            s32 level;

            at.x = self->mSeen.x - (f32)((self->mTime - 15) * 150);
            at.y = self->mSeen.y;
            at.z = self->mSeen.z;
            volume = VolumeByDistance(&self->mControl.mPosition, 20, 99, 15000, 32000);
            if (self->mGunSound == 0) {
                self->mGunSound = fn_80050158(fn_8004F994(0x7EE, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 0x25, 0, 0);
            }
            level = fn_80052050(volume);
            fn_800506B8(self->mGunSound, level, 2);
            self->mGunSoundTime = 10;
            HindShootAt(self, at);
        }
        if (self->mTime >= 31 || gSnakePosition.x <= -7500.0f) {
            SET_STATE(kHindHovers);
            if (self->mBursts > 1) {
                self->mBursts = 0;
            }
        }
        break;
    case kHindHovers:
        HindTurnRotors(self);
        HindEveryFourth(self, 0);
        HindFace(self);
        HindSway(self);
        KEEP_THING();
        switch (HindWatch(self)) {
        case 0:
            SET_STATE(kHindLooks);
            break;
        case 1:
            self->mState = kHindFollows;
            self->mSpeed = (gSnakePosition.x - self->mControl.mPosition.x) / 100.0f;
            self->mTime = 0;
            break;
        case 2:
            SET_STATE(kHindSideA);
            break;
        case 4:
            SET_STATE(kHindSideB);
            break;
        }
        break;
    case kHindFollows:
        HindTurnRotors(self);
        HindEveryFourth(self, 0);
        HindFace(self);
        HindDrift(self);
        HindSway(self);
        KEEP_THING();
        if (self->mTime >= 80) {
            BEGIN_SHOOTING();
        }
        break;
    case kHindSideA:
        HindTurnRotors(self);
        HindEveryFourth(self, 0);
        HindFace(self);
        HindSway(self);
        KEEP_THING();
        if (HindWatch(self) == 3) {
            BEGIN_SHOOTING();
        }
        break;
    case kHindSideB:
        HindTurnRotors(self);
        HindEveryFourth(self, 1);
        HindFace(self);
        HindSway(self);
        KEEP_THING();
        if (HindWatch(self) == 5) {
            self->mState = kHindLooks;
            self->mSeen = gSnakePosition;
            self->mTime = 0;
        }
        break;
    case kHindLeaves:
        HindTurnRotors(self);
        HindEveryFourth(self, 1);
        self->mPlace.y += 150.0;
        self->mPlace.z -= 100.0f;
        HindFace(self);
        KEEP_THING();
        if (self->mTime >= 200) {
            SET_STATE(kHindGone);
            self->mMark.mFlags &= ~1;
            ScriptCall(self->mEndScript, NULL);
            self->mBody.mObject->mFlags |= 0x3000;
            fn_7F024060(&self->mControl, 0);
        }
        if (self->mTime == 2) {
            Angles at;
            s32 level = fn_80052050(0);

            SoundPlayAt(0x7F9, &self->mVoicePlace, 1);
            fn_800506B8(self->mRotorSound, level, 300);
            fn_800510DC(self->mRotorSound, &self->mControl.mPosition);
            PLAY_NEAR_SNAKE(at);
        }
        break;
    case kHindGone:
        break;
    }
    if (self->mState != kHindWaits && self->mState != kHindRises && self->mState != kHindLeaves && self->mState != kHindGone) {
        if (gState->mWeapon == 7) {
            Vec4 at;
            Vec4 seen;
            f32 length;
            f32 angle;

            at = self->mControl.mPosition;
            TransformSet(&gChannels[kChannelMain].mView);
            TransformPoints(&at, &seen, 1);
            length = PSVECMag(&seen);
            seen.x /= length;
            seen.z /= length;
            angle = Atan2F(seen.x, seen.z);
            angle += 0.75f * TURN;
            while (angle < -TURN) {
                angle += TURN;
            }
            while (angle > TURN) {
                angle -= TURN;
            }
            if (self->mAimed > 10) {
                if (angle > 0.8f && angle < 2.2f) {
                    SET_STATE(kHindLeaves);
                    KEEP_THING();
                }
            } else {
                self->mAimed++;
            }
        } else {
            self->mAimed = 0;
        }
    }
    HindBoneAngles(self->mBoneAngles, self->mTurns, kHindBones);
    if (self->mGunSoundTime > 0) {
        self->mGunSoundTime--;
        if (self->mGunSoundTime == 0) {
            fn_80051688(self->mGunSound, 7, 0, 0);
            self->mGunSound = 0;
        }
    }
}

static void HindNothing(HindAttack* self) {
}

/* 0: it may begin, 1: it ends. */
static void HindMessages(HindAttack* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mCount = 1;
            break;
        case 1:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void HindAttackUpdate(HindAttack* self) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;

    fn_7F023170(control);
    fn_7F0427FC(body);
    LightsAt(&control->mPosition, &self->mLighting, &body->mObject->mLights);
    self->mVoicePlace.x = (3.0f * gSnakePosition.x + self->mControl.mPosition.x) / 4.0f;
    self->mVoicePlace.y = (3.0f * gSnakePosition.y + self->mControl.mPosition.y) / 4.0f;
    self->mVoicePlace.z = (3.0f * gSnakePosition.z + self->mControl.mPosition.z) / 4.0f;
    HindMessages(self);
    if (self->mCount >= 1 && self->mCount <= 4) {
        self->mCount++;
        if (self->mCount == 5) {
            self->mMayBegin = 1;
        }
    }
    HindAct(self);
    HindNothing(self);
    self->mTime++;
    self->mClock++;
    self->mControl.mPosition.y += self->mControl.mStep.y;
}

static void HindAttackEnd(HindAttack* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    RadarRemove(&self->mMark);
    if (self->mRotorSound != 0) {
        fn_80051688(self->mRotorSound, 7, 0, 0);
    }
    if (self->mGunSound != 0) {
        fn_80051688(self->mGunSound, 7, 0, 0);
    }
}

static s32 HindReady(HindAttack* self) {
    return 0;
}

static Vec4 sGunPlace = {0.0f, -1440.0f, 2980.0f, 0.0f};

static s32 HindAttackInit(HindAttack* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    char* at;
    s32 i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptFloats3(ScriptMore(), &control->mPosition.x);
    }
    if (ScriptFind('d') != NULL) {
        ScriptFloats3(ScriptMore(), (f32*)&control->mRotation);     /* the game's mistake: angles are s16 */
    }
    control->mTurn = control->mRotation;
    fn_7F024060(control, 1);
    fn_7F023FEC(control);
    fn_7F023F7C(control, 0, -2, -2);
    at = ScriptFind('m');
    if (at == NULL) {
        return -1;
    }
    RadarAdd(&self->mMark, &self->mControl.mPosition, 0x10, map);
    self->mMark.xa_ = 2;
    self->mPlace.x = (s32)self->mControl.mPosition.x;
    self->mPlace.y = (s32)self->mControl.mPosition.y;
    self->mPlace.z = (s32)self->mControl.mPosition.z;
    body = &self->mBody;
    fn_7F04272C(body, ScriptValue(at), 0x102);
    fn_7F042C1C(body, self->mBoneAngles);
    fn_7F042B20(body, &self->mLighting);
    self->mBody.mObject->mFlags |= 0x3000;
    if (ScriptFind('w') != NULL) {
        self->mRotorSpeed = ScriptValue(ScriptMore());
        self->mTailSpeed = ScriptValue(ScriptMore());
    } else {
        self->mRotorSpeed = 0;
        self->mTailSpeed = 0;
    }
    if (ScriptFind('g') != NULL) {
        ScriptFloats3(ScriptMore(), &self->mGunPlace.x);
    } else {
        self->mGunPlace = sGunPlace;
    }
    if (ScriptFind('e') != NULL) {
        self->mBeginScript = ScriptValue(ScriptMore());
    } else {
        self->mBeginScript = -1;
    }
    if (ScriptFind('s') != NULL) {
        self->mEndScript = ScriptValue(ScriptMore());
    } else {
        self->mEndScript = -1;
    }
    if (ScriptFind('v') != NULL) {
        self->mVoices[0] = ScriptValue(ScriptMore());
        self->mVoices[1] = ScriptValue(ScriptMore());
        self->mVoices[2] = ScriptValue(ScriptMore());
    }
    self->mState = kHindWaits;
    self->mTime = 0;
    self->mClock = 0;
    self->mMayBegin = 0;
    self->mHasSpoken = 1;
    self->mCount = 0;
    self->mBursts = 0;
    for (i = 0; i < 10; i++) {
        self->x2e4_[i].x = 0;
        self->x2e4_[i].y = 0;
        self->x2e4_[i].z = 0;
    }
    return HindReady(self) < 0 ? -1 : 0;
}

void* NewHindAttack(s32 name, s32 map) {
    HindAttack* self = ActorNew(6, 0x2000, sizeof(HindAttack), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)HindAttackUpdate, (ActorFunc)HindAttackEnd);
    if (HindAttackInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    self->mName = name;
    return self;
}
