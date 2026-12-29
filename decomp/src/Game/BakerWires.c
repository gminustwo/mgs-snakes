#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ocelot.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* The wires around Baker in the room where Snake fights Ocelot (a guess, by the place and what it does). Who touches one sets off the
 * explosives: the first at the corner where Snake is, then one after the other all around the room. */

enum { kWires = 20, kBlasts = 8 };

enum { kWiresOff = 0, kWiresWait = 1, kWiresExplode = 2, kWiresDone = 3 };

typedef struct WireHit {            /* what a wire's target is called with */
    struct BakerWires* mWires;      /* 0x0 */
    s32 mNumber;                    /* 0x4 */
} WireHit;

typedef struct BakerWires {
    ActorListEnd mActor;            /* 0x0000  an actor's first fields */
    Body mBody;                     /* 0x0020 */
    Vec4 mPlaces[kWires];           /* 0x004C */
    Target mTargets[kWires];        /* 0x0190 */
    Target mBlast;                  /* 0x1090  what the explosion hits */
    WireHit mHits[kWires];          /* 0x1150 */
    TargetDamage mDamage;           /* 0x11F0 */
    TargetDamage mBlastDamage;      /* 0x1210 */
    Target mZone;                   /* 0x1230  shots into it set them off as well */
    u8 x12f0_[0x80];
    Vec4 mPosition;                 /* 0x1370 */
    Angles mRotation;               /* 0x1380 */
    s32 mFlags;                     /* 0x1388  0x10000000: switched on by a message */
    s32 mName;                      /* 0x138C */
    s32 mScript;                    /* 0x1390  runs when they go off */
    s32 mState;                     /* 0x1394 */
    s32 mCount;                     /* 0x1398  explosions so far */
    s32 mCorner;                    /* 0x139C  where the next one is */
    s32 mWidth;                     /* 0x13A0  half of it */
    s32 mHeight;                    /* 0x13A4 */
    s32 mWireCount;                 /* 0x13A8 */
    s32 mBegins;                    /* 0x13AC */
    s32 mIsArmed;                   /* 0x13B0  a touch is enough */
    s32 x13b4_;                     /* 0x13B4  4 after an explosion; nothing counts it down */
    u8 x13b8_[8];
} BakerWires;
CHECK_OFFSETOF(BakerWires, mTargets, 0x190);
CHECK_OFFSETOF(BakerWires, mZone, 0x1230);
CHECK_OFFSETOF(BakerWires, mPosition, 0x1370);
CHECK_SIZEOF(BakerWires, 0x13C0);


static const s32 sSounds[3] = {0x88A, 0x29, 0x41};

static Vec4 sBlasts[kBlasts] = {
    {-3325.0f, 200.0f, 6700.0f, 0.0f}, {-3325.0f, 200.0f, 5275.0f, 0.0f},
    {-1750.0f, 200.0f, 5275.0f, 0.0f}, {-1750.0f, 200.0f, 6700.0f, 0.0f},
    {-3325.0f, 1200.0f, 6700.0f, 0.0f}, {-3325.0f, 1200.0f, 5275.0f, 0.0f},
    {-1750.0f, 1200.0f, 5275.0f, 0.0f}, {-1750.0f, 1200.0f, 6700.0f, 0.0f},
};
static Vec4 sFires[4] = {
    {-4268.0f, 2325.0f, 8411.0f, 0.0f}, {-4879.0f, 3120.0f, 4238.0f, 0.0f},
    {-761.0f, 3100.0f, 3630.0f, 0.0f}, {-115.0f, 2340.0f, 7753.0f, 0.0f},
};
static u8 sVibrateFirst[] = {7, 10, 0, 0};
static u8 sVibrate[] = {7, 10, 1, 1, 0, 0};
static u8 sVibrateLast[] = {7, 2, 6, 2, 5, 2, 4, 2, 3, 2, 2, 1, 1, 2, 0, 0};
static Vec4 sZoneOffset = {-2500.0f, 1800.0f, 6000.0f, 0.0f};
static Vec4 sZoneSize = {2500.0f, 1800.0f, 2500.0f, 0.0f};

/* The corner of the room that Snake is in. */
#define SNAKE_CORNER(isFar, isLeft) ((isFar && isLeft) ? 0 : (!isFar && isLeft) ? 1 : !isFar ? 2 : 3)

static void BakerWiresPlace(BakerWires* self) {
    Matrix matrix;

    fn_7F173F74(&matrix, &self->mRotation);
    fn_7F173EC4(&self->mPosition, &matrix);
    TransformSet(&matrix);
    TransformToObject(self->mBody.mObject);
}

static void BakerWiresMessages(BakerWires* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 1:
            self->mFlags |= 0x10000000;
            self->mBody.mObject->mFlags &= ~0x3000;
            self->mState = kWiresWait;
            break;
        case 0:
            self->mFlags &= ~0x10000000;
            self->mBody.mObject->mFlags |= 0x3000;
            self->mState = kWiresOff;
            break;
        case 2:
            self->mState = kWiresOff;
            ActorEnd(self);
            break;
        case 3:
            self->mIsArmed = 1;
            break;
        }
        message--;
    }
}

static void BakerWiresUpdate(BakerWires* self) {
    BakerWiresMessages(self);
    switch (self->mState) {
    case kWiresOff:
        break;
    case kWiresWait:
        if (fn_7F03C214(gSnakeControl, 0x3D32A5) && OcelotIsAlive()) {
            Vec4 size, zero;
            s32 isFar = gSnakePosition.z > 6000.0f;
            s32 isLeft = gSnakePosition.x < -2500.0f;
            Target* blast = &self->mBlast;
            TargetDamage* damage = &self->mBlastDamage;

            self->mCorner = SNAKE_CORNER(isFar, isLeft);
            self->mCount = 0;
            self->mState = kWiresExplode;
            self->mBegins = 1;
            size.x = size.y = size.z = 500.0f;
            zero.x = zero.y = zero.z = zero.w = 0.0f;
            TargetInit(blast, 0x1000000, gTextureSet, 1, &size, &lbl_7F493220);
            TargetSetKind(blast, 0x0B00000000000008ULL);
            TargetSetDamage(blast, damage, 1, 255, 0, 255, &zero);
            TargetSetPlace(blast, &gSnakeControl->mPosition, gCurrentMap | gTextureSet);
            TargetAdd(blast);
        }
        break;
    case kWiresExplode:
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
            self->mScript = 0;
        }
        if (self->mBegins) {
            Message message;
            s32 word;

            message.mTo = 0xE1CD03;
            message.mWordCount = 1;
            message.mWords = &word;
            word = 3;
            MessageSend(&message);
            fn_7F205744(&sFires[self->mCorner & 3], 3);
            NewPadVibration(sVibrateFirst, 0x201);
            fn_7F23ADAC(&sBlasts[self->mCorner], 1, 500, 1000, 1000, 1000, 9, 2);
        }
        if (self->mBegins || gFrames % 15 == 0) {
            self->mBegins = 0;
            self->x13b4_ = 4;
            fn_7F205744(&sBlasts[self->mCorner], 2);
            self->mCorner = (u32)++self->mCorner >= kBlasts ? 0 : self->mCorner;
            self->mState = (u32)++self->mCount >= kBlasts ? kWiresDone : kWiresExplode;
            NewPadVibration(sVibrate, 0x201);
            SoundPlayScaled(sSounds[(u32)Random() % 3], &sBlasts[self->mCorner], 1, 1.3f);
        }
        if (self->x13b4_ == 1) {
            self->x13b4_ = 0;
            fn_7F205744(&sFires[self->mCorner & 3], 2);
        }
        break;
    case kWiresDone:
        self->mCorner = 0;
        self->mCount = 0;
        gPlayStopWait = 1;
        NewPadVibration(sVibrateLast, 0x201);
        break;
    }
}

static void BakerWiresEnd(BakerWires* self) {
    s32 i;

    fn_7F042AAC(&self->mBody);
    for (i = 0; i < self->mWireCount; i++) {
        TargetEnd(&self->mTargets[i]);
    }
    TargetEnd(&self->mZone);
}

static void BakerWiresTouched(Target* attack, Target* target, void* data) {
    WireHit* hit = data;
    BakerWires* self = hit->mWires;

    if (self->mState == kWiresWait && self->mIsArmed && (attack->mKind & 0x0000400000000800ULL) == 0) {
        self->mState = kWiresExplode;
        self->mCorner = hit->mNumber;
        self->mBegins = 1;
        self->mCount = 0;
    }
}

static void BakerWiresZoneHit(Target* attack, Target* target, void* data) {
    BakerWires* self = data;

    if ((target->mHit & 1) != 0 && (attack->mKind & 0x200) != 0) {
        s32 isFar = gSnakePosition.z > 6000.0f;
        s32 isLeft = gSnakePosition.x < -2500.0f;

        self->mCorner = SNAKE_CORNER(isFar, isLeft);
        self->mCount = 0;
        self->mState = kWiresExplode;
        self->mBegins = 1;
        lbl_8058093C -= gState->mLife + 1;
    }
}

static s32 BakerWiresInit(BakerWires* self, s32 name, s32 map) {
    char* at;
    Vec4 size;
    s32 i;

    self->mName = name;
    gCurrentMap = map;
    fn_7F04272C(&self->mBody, 0xFE68F8, 0x11);
    ObjectUseTextures(self->mBody.mObject, gCurrentMap);
    if ((at = ScriptFind('p')) != NULL) {
        ScriptVector(at, &self->mPosition);
    } else {
        self->mPosition = lbl_7F493220;
    }
    if ((at = ScriptFind('r')) != NULL) {
        ScriptShorts(at, &self->mRotation.x);
    } else {
        self->mRotation = gNoAngles;
    }
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    }
    if ((at = ScriptFind('c')) != NULL) {
        while (ScriptMore() != NULL) {
            ScriptVector(at, &self->mPlaces[self->mWireCount]);
            self->mWireCount++;
        }
    }
    if (ScriptFind('w') != NULL) {
        self->mWidth = ScriptValue(ScriptMore()) >> 1;
    }
    if (ScriptFind('h') != NULL) {
        self->mHeight = ScriptValue(ScriptMore()) >> 1;
    }
    size.x = size.z = self->mWidth;
    size.y = self->mHeight;
    for (i = 0; i < self->mWireCount; i++) {
        WireHit* hit = &self->mHits[i];
        Target* target = &self->mTargets[i];

        hit->mWires = self;
        hit->mNumber = i;
        TargetInit(target, 0x2000001, map, 2, &size, &self->mPlaces[i]);
        TargetSetDamage(target, &self->mDamage, 0, 1, 1, 0, &lbl_7F493220);
        TargetSetFunc(target, BakerWiresTouched, hit);
        TargetAdd(target);
    }
    TargetInit(&self->mZone, 0x2001001, map, 3, &sZoneSize, &sZoneOffset);
    TargetSetFunc(&self->mZone, BakerWiresZoneHit, self);
    TargetAdd(&self->mZone);
    TransformMake(&self->mPosition, &self->mRotation);
    TransformToObject(self->mBody.mObject);
    self->mBody.mObject->mFlags &= ~0x3000;
    self->mState = kWiresWait;
    self->mCorner = 0;
    self->mCount = 0;
    self->mIsArmed = 0;
    BakerWiresPlace(self);
    return 1;
}

void* NewBakerWires(s32 name, s32 map) {
    BakerWires* self = ActorNew(6, 0x2000, sizeof(BakerWires), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BakerWiresUpdate, (ActorFunc)BakerWiresEnd);
        if (BakerWiresInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
