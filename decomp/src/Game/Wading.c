#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Wading.h"
#include "Sdk/MTX.h"

/* Splashes and sounds of somebody who goes through water, and his breath when he comes up. */

typedef struct Wading {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    u32 mControlName;               /* 0x34 */
    s32 mIsOff;                     /* 0x38 */
    Vec4 mBefore;                   /* 0x3C  where the part was in the last frame that splashes: the foot, */
    u8 x4c_[0x10];                  /*       or in two places of the story the head */
    Vec4 mHeadBefore;               /* 0x5C */
    s32 mHeldBreath;                /* 0x6C */
} Wading;
CHECK_SIZEOF(Wading, 0x70);

enum { kPartHead = 12, kPartFoot = 16 };     /* guesses: one is up and the other down */
enum { kSoundSplash = 0x30A, kSoundDive = 0x762, kSoundSurface = 0x763, kSoundBreath = 0x310, kSoundGasp = 0x311 };

static s32 sFramesUnder;            /* 8057EF48  nobody reads it */
static s32 sSoundWait;              /* 8057EF4C */
extern struct SoundRange* const lbl_7F47EF48[3];

#define SOUND_WITH_WAIT(sound, at, frames) \
    if (sSoundWait <= 0) {                 \
        sSoundWait = frames;               \
        WaterSoundAt(sound, at);           \
    }

#define ON_WATER(place, at)   \
    place.x = at->x;          \
    place.y = lbl_80556DEC;   \
    place.z = at->z

static void WaterSoundAt(s32 sound, Vec4* at) {
    Vec4 place;

    ON_WATER(place, at);
    if (AbsF(gSnakePosition.x - at->x) < 1.0f && AbsF(gSnakePosition.y - at->y) < 1.0f && AbsF(gSnakePosition.z - at->z) < 1.0f) {
        SoundPlayAt(sound, &place, 1);
    } else if (gSnakePosition.y - lbl_80556DEC < 20000.0f) {
        SoundPlayAt(sound, &place, 1);
    } else {
        SoundPlayByRanges(sound, &place, lbl_7F47EF48);
    }
}

void WaterSplash(Vec4* at) {
    Vec4 place;

    SOUND_WITH_WAIT(kSoundSplash, at, 4);
    ON_WATER(place, at);
    fn_7F1D1614(&place, 500.0f, 100.0f, 0x80808020);
    fn_7F1CA758(&place, 300.0f, 1000.0f);
    fn_7F1D0654(&place, 600, 30000.0f);
}

/* The faster, the larger. */
static void WaterSplashAtSpeed(Vec4* at, f32 speed) {
    Vec4 place;

    SOUND_WITH_WAIT(kSoundSplash, at, 4);
    ON_WATER(place, at);
    speed = AbsF(speed);
    if (speed < 200.0f) {
        speed = 200.0f;
    }
    if (speed > 400.0f) {
        speed = 400.0f;
    }
    speed = 0.25f * AbsF(speed);
    NewFallingBits(&place, 1000.0f, 1.5f * speed, 0xA0A0A0FF, 10);
    fn_7F1D1614(&place, 500.0f, 2.0f * speed, 0x80808020);
    fn_7F1D0654(&place, (s32)speed * 2, 15000.0f);
    fn_7F1CA758(&place, 3.0f * speed, 18.0f * speed);
}

static void WaterDive(Vec4* at, f32 speed) {
    Vec4 place;

    SOUND_WITH_WAIT(kSoundDive, at, 4);
    ON_WATER(place, at);
    speed = AbsF(speed);
    if (speed < 200.0f) {
        speed = 200.0f;
    }
    if (speed > 400.0f) {
        speed = 400.0f;
    }
    speed = 0.25f * AbsF(speed);
    fn_7F1D0654(&place, (s32)speed * 2, 15000.0f);
    fn_7F1CA758(&place, 3.0f * speed, 18.0f * speed);
}

static void WaterSurface(Vec4* at, f32 speed) {
    Vec4 place;

    SOUND_WITH_WAIT(kSoundSurface, at, 4);
    ON_WATER(place, at);
    speed = AbsF(speed);
    if (speed < 200.0f) {
        speed = 200.0f;
    }
    if (speed > 400.0f) {
        speed = 400.0f;
    }
    speed = 0.25f * AbsF(speed);
    fn_7F1D0654(&place, (s32)speed * 2, 15000.0f);
    fn_7F1CA758(&place, 3.0f * speed, 18.0f * speed);
}

void WaterSplashLarge(Vec4* at) {
    Vec4 place;

    SOUND_WITH_WAIT(kSoundSplash, at, 16);
    ON_WATER(place, at);
    NewFallingBits(&place, 1000.0f, 300.0f, 0xA0A0A0FF, 30);
    fn_7F1D1614(&place, 500.0f, 200.0f, 0x80808020);
    fn_7F1D0654(&place, 600, 30000.0f);
    fn_7F1CA758(&place, 500.0f, 3000.0f);
}

/* These two sound a little nearer than they are. */
void WaterSplashSized(Vec4* at, f32 f1, f32 f2) {
    Vec4 place;
    Vec4 eye;

    place.x = at->x;
    place.y = fn_7F0224C0(at->x);
    place.z = at->z;
    fn_7F1D1614(&place, f1, f2, 0x80808040);
    fn_7F1D0654(&place, 60, 3000.0f);
    eye = gChannels[kChannelMain].mCamera.mRow[3];
    PSVEC4Subtract(&place, &eye, &place);
    PSVEC4Scale(&place, &place, 0.85f);
    PSVEC4Add(&place, &eye, &place);
    SoundPlayAt(0x543, &place, 0);
}

void WaterSplashSmall(Vec4* at) {
    Vec4 place;
    Vec4 eye;

    ON_WATER(place, at);
    eye = gChannels[kChannelMain].mCamera.mRow[3];
    PSVEC4Subtract(&place, &eye, &place);
    PSVEC4Scale(&place, &place, 0.85f);
    PSVEC4Add(&place, &eye, &place);
    SoundPlayAt(0x543, &place, 0);
    fn_7F1D1614(&place, 50.0f, 50.0f, 0x80808040);
    fn_7F1D0654(&place, 60, 3000.0f);
}

/* The last one first. */
static void WadingMessages(Wading* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff = 1;
            break;
        case 1:
            self->mIsOff = 0;
            break;
        case -1:
        case 2:
            ActorEnd(self);
            return;
        }
        message--;
    }
}

#define BREATHE()                                     \
    if (gState->mAir < gState->mMaxAir / 3) {         \
        SoundPlay(0x20, 0x3F, kSoundBreath);          \
    } else {                                          \
        SoundPlay(0x20, 0x3F, kSoundGasp);            \
    }

static void WadingUpdate(Wading* self) {
    Object* object;
    s32 i;
    Control* control;
    f32 foot, head;

    sSoundWait--;
    WadingMessages(self);
    if (self->mIsOff) {
        return;
    }
    for (i = 0; i < gControlCount; i++) {
        control = gControls[i];
        if (control->mName != self->mControlName) {
            continue;
        }
        object = control->mBody->mObject;
        head = object->mParts[kPartHead].mMatrix.mRow[3].y;
        foot = object->mParts[kPartFoot].mMatrix.mRow[3].y;
        switch (gState->x15b0_) {
        case 4:
        case 9:
            if (head < lbl_80556DEC && self->mBefore.y >= lbl_80556DEC) {
                sFramesUnder = 0;
                WaterDive(&object->mParts[kPartHead].mMatrix.mRow[3], control->mStep.y);
                NoiseMake(9, &object->mParts[kPartHead].mMatrix.mRow[3], control->mMapBit);
            }
            if (head > lbl_80556DEC && self->mBefore.y <= lbl_80556DEC) {
                WaterSurface(&object->mParts[kPartHead].mMatrix.mRow[3], control->mStep.y);
                NoiseMake(9, &object->mParts[kPartHead].mMatrix.mRow[3], control->mMapBit);
            }
            self->mBefore = object->mParts[kPartHead].mMatrix.mRow[3];
            self->mBefore.y = head;
            if (head < lbl_80556DEC) {
                sFramesUnder++;
            }
            if (lbl_80556DEC > lbl_80580B64->xad4_) {
                self->mHeldBreath = 1;
            } else {
                if (self->mHeldBreath == 1 && !(gSnakeStatus & 0x8000)) {
                    BREATHE();
                }
                self->mHeldBreath = 0;
            }
            break;
        default:
            if (!fn_7F03C214(gSnakeControl, 0x8460CA) && foot < lbl_80556DEC && self->mBefore.y >= lbl_80556DEC
                && lbl_80580B64->mBody.mMotion->mLayers->mNumber != 6) {
                WaterSplashAtSpeed(&object->mParts[kPartFoot].mMatrix.mRow[3], control->mStep.y);
                NoiseMake(9, &object->mParts[kPartFoot].mMatrix.mRow[3], control->mMapBit);
            }
            self->mBefore = object->mParts[kPartFoot].mMatrix.mRow[3];
            if (head > lbl_80556DEC && self->mHeadBefore.y <= lbl_80556DEC) {
                BREATHE();
            }
            self->mHeadBefore = object->mParts[kPartHead].mMatrix.mRow[3];
            break;
        }
    }
}

static void WadingEnd(Wading* self) {
}

static s32 WadingInit(Wading* self) {
    Control* control;

    self->mIsOff = 0;
    self->mControlName = -1;
    if (ScriptFind('n') != NULL) {
        self->mControlName = ScriptNextNumber();
        control = ControlFind(self->mControlName);
        if (control == NULL) {
            return -1;
        }
    } else {
        return -1;
    }
    self->mBefore = control->mPosition;
    self->mHeadBefore = lbl_7F493220;
    self->mHeldBreath = 0;
    return 0;
}

void* NewWading(s32 name) {
    Wading* self = ActorNew(8, kActorNoLowMemory, sizeof(Wading), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WadingUpdate, (ActorFunc)WadingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (WadingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
