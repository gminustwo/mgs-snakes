#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/LifeBar.h"
#include "Game/Ocelot.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"

/* Baker, tied up in the middle of the room where Snake fights Ocelot. He groans when he is hit; without life the game is over. */

enum { kBakerParts = 9 };

typedef struct BakerHit {           /* what a part's target is called with */
    struct Baker* mBaker;           /* 0x0 */
    ObjectPart* mPart;              /* 0x4 */
    s32 mNumber;                    /* 0x8 */
} BakerHit;

typedef struct BakerPart {
    Vec4 mSize;                     /* 0x00  w: the part's number */
    Vec4 mOffset;                   /* 0x10 */
} BakerPart;

enum {                              /* Baker.mState: his motion has the same number, or nearly */
    kBakerSits = 0,
    kBakerMoves = 1,                /* every ten seconds */
    kBakerShocked = 2,
    kBakerHurt = 3,
    kBakerDies = 4,
    kBakerDead = 5
};

typedef struct Baker {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    u8 x5c_[4];
    Control mControl;               /* 0x060 */
    u8 x140_[0xB0];
    Lighting mLighting;              /* 0x1F0 */
    Target mTarget;                 /* 0x270 */
    Target mPartTargets[kBakerParts];       /* 0x330 */
    BakerHit mHits[kBakerParts];    /* 0x9F0 */
    u8 xa5c_[4];
    TargetDamage mDamage;           /* 0xA60 */
    LifeBar mBar;                   /* 0xA80 */
    RadarMark mMark;                /* 0xAE8 */
    s32 mScript;                    /* 0xB0C  runs when he is dead, -1: none */
    s32 mHasBar;                    /* 0xB10 */
    u8 xb14_[8];
    s32 mState;                     /* 0xB1C */
    s32 mTime;                      /* 0xB20  frames */
    s32 xb24_;
    s32 mMap;                       /* 0xB28 */
    s32 xb2c_;                      /* 0xB2C  the script's "h", not used here */
    s32 mLife;                      /* 0xB30 */
    u8 xb34_[4];
    s32 mCanMove;                   /* 0xB38 */
    s32 mName;                      /* 0xB3C */
    s32 mIsAwake;                   /* 0xB40  the fight goes on (a guess) */
    void* mSparks;                  /* 0xB44  an actor at his part 12 (a guess) */
    u8 xb48_[8];
} Baker;
CHECK_OFFSETOF(Baker, mTarget, 0x270);
CHECK_OFFSETOF(Baker, mHits, 0x9F0);
CHECK_OFFSETOF(Baker, mMark, 0xAE8);
CHECK_SIZEOF(Baker, 0xB50);



static void BakerPlay(Baker* self, s32 r4, s32 motion, s32 frames);

static Vec4 sBloodAtEnd = {0.0f, 400.0f, 800.0f, 0.0f};

/* once per frame: what he does next */
static void BakerThink(Baker* self) {
    switch (self->mState) {
    case kBakerSits:
        self->mTime++;
        if (self->mTime >= 600) {
            self->mTime = 0;
            if (self->mCanMove) {
                self->mState = kBakerMoves;
                if (self->mIsAwake) {
                    SoundPlayVolume(&self->mControl.mPosition, 0x61D, 63);
                }
                BakerPlay(self, 0, 1, 40);
            }
        }
        break;
    case kBakerMoves:
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            self->mState = kBakerSits;
            BakerPlay(self, 0, 0, 40);
        }
        break;
    case kBakerShocked:
        if (self->mTime == 20) {
            fn_7F22DA88(self->mSparks, 0x20000000);
            BakerPlay(self, 0, 4, 60);
        }
        if (self->mTime == 300) {
            fn_7F22DA88(self->mSparks, 0x40000000);
            self->mTime = 0;
            self->mState = kBakerSits;
            BakerPlay(self, 0, 0, 60);
        }
        self->mTime++;
        break;
    case kBakerHurt:
        self->mTime++;
        if (self->mTime >= 20) {
            self->mTime = 0;
            self->mState = kBakerSits;
            BakerPlay(self, 0, 0, 40);
        }
        break;
    case kBakerDies:
        if (self->mBody.mMotion->mLayers->mFlags & 4) {
            fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodAtEnd, 0);
            self->mState = kBakerDead;
            BakerPlay(self, 0, 4, 40);
            if (gState->mLife > 0) {
                if (self->mScript != -1) {
                    ScriptCall(self->mScript, NULL);
                }
                gPlayStopWait = 0;
                PlayEnd(self);
            }
        }
        break;
    case kBakerDead:
        break;
    }
}

static void BakerDie(Baker* self, s32 bleeds);

static void BakerMessages(Baker* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 10:
            ActorEnd(self);
            break;
        case 3:
            BakerDie(self, 1);
            break;
        case 0:
            fn_7F27E648(&self->mBar);
            self->mBody.mObject->mFlags |= 0x3000;
            self->mIsAwake = 0;
            break;
        case 1:
            self->mBody.mObject->mFlags &= ~0x3000;
            break;
        case 2:
            self->mIsAwake = 1;
            fn_7F27E638(&self->mBar);
            fn_7F03C1BC(&self->mMark, 1);
            break;
        }
        message++;
    }
}

static void BakerMoveTargets(Baker* self);
static void BakerShowLife(Baker* self);

void BakerUpdate(Baker* self) {
    BakerMessages(self);
    fn_7F04291C(&self->mBody);
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    BakerThink(self);
    if (self->mIsAwake) {
        BakerShowLife(self);
    }
    BakerMoveTargets(self);
}

void BakerEnd(Baker* self) {
    fn_7F2F6F10(&self->mBody);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mBar);
    TargetEnd(&self->mTarget);
    RadarRemove(&self->mMark);
}

static void BakerBleed(Baker* self, Target* target, s32 r5) {
    ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, r5, 0));
}

static void BakerPartHit(Target* attack, Target* target, void* data);

/* something hit the box around him */
void BakerHitFunc(Target* attack, Target* target, void* data) {
    if (target->mHit & 1) {
        if (!(attack->mKind & 0x400000000000)) {
            if ((gSnakeStatus & 1) || (gSnakeStatus & 0x40000000000)) {
                if (!(attack->mKind & 0x20BE0)) {
                    return;
                }
            }
            BakerPartHit(attack, target, data);
        }
    }
}

static Vec4 sBloodPlace = {0.0f, 400.0f, 800.0f, 0.0f};

static void BakerDie(Baker* self, s32 bleeds) {
    self->mState = kBakerDies;
    self->mTime = 0;
    BakerPlay(self, 0, 3, 40);
    SoundPlay(0, 63, 0x611);
    if (OcelotIsAlive()) {
        gState->x15dc_ = 1;
    }
    if (!self->mIsAwake) {
        gPlayStopWait = 120;
        PadOff(0);
    }
    if (bleeds) {
        fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodPlace, 0);
        sBloodPlace.x = 800.0f;
        fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodPlace, 0);
        sBloodPlace.x = -800.0f;
        fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodPlace, 0);
        sBloodPlace.x = 0.0f;
        sBloodPlace.y = -300.0f;
        sBloodPlace.z = 500.0f;
        fn_7F1E50F0(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodPlace, 0, 0);
        fn_7F1E50F0(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &sBloodPlace, 0, 0);
    }
}

static void BakerPartHit(Target* attack, Target* target, void* data) {
    s32 kills;
    BakerHit* hit = data;
    Baker* self = hit->mBaker;
    s16 life;
    Vec4 way;
    Vec4* chest;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (self->mState != kBakerSits && self->mState != kBakerMoves && self->mState != kBakerShocked) {
        return;
    }
    if (!OcelotIsAlive()) {
        return;
    }
    if (attack->mKind & 2) {
        fn_7F03FE14(&self->mBody, hit->mNumber, &target->x80_, attack->mDamage);
        if (self->mState != kBakerShocked) {
            self->mState = kBakerShocked;
            self->mTime = 0;
        } else {
            self->mTime = 0;
        }
        return;
    }
    if (self->mState == kBakerShocked) {
        fn_7F22DA88(self->mSparks, 0x40000000);
    }
    kills = (attack->mKind & 0x203E0) || (attack->mKind & 0x800000004801C) || (!self->mIsAwake && !(attack->mKind & 0x800));
    BakerBleed(self, target, 0);
    life = self->mTarget.mDamage->mLife;
    TargetHurt(attack, target);
    if (kills) {
        self->mTarget.mDamage->mLife = 0;
    }
    if (gPlayStopWait && self->mTarget.mDamage->mLife <= 0) {
        self->mTarget.mDamage->mLife = life;
    }
    chest = &self->mBody.mObject->mParts[11].mMatrix.mRow[3];
    way.x = chest->x - attack->mPosition.x;
    way.y = chest->y - attack->mPosition.y;
    way.z = chest->z - attack->mPosition.z;
    fn_7F1D2694(chest);
    if (self->mTarget.mDamage->mLife <= 0) {
        BakerDie(self, 1);
        fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &way, 0);
    } else {
        self->mState = kBakerHurt;
        self->mTime = 0;
        BakerPlay(self, 0, 2, 40);
        SoundPlayVolume(&self->mControl.mPosition, 0x610, 63);
        SoundPlayVolume(&self->mControl.mPosition, 0x61B, 63);
        fn_7F1E50F0(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3], &way, 0, 0);
    }
}

static void BakerMakeControl(Control* control, s32 name) {
    fn_7F022FB4(control, name, 0, 0);
    fn_7F023F7C(control, 1040, 0, 0);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->mFlags |= 0x10;
}

static s32 BakerReadOptions(Baker* self, s32 name, s32 map) {
    s32 values[3];

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mControl.mPosition.x = values[0];
        self->mControl.mPosition.y = values[1];
        self->mControl.mPosition.z = values[2];
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mControl.mRotation.x = self->mControl.mTurn.x = values[0];
        self->mControl.mRotation.y = self->mControl.mTurn.y = values[1];
        self->mControl.mRotation.z = self->mControl.mTurn.z = values[2];
    }
    self->xb2c_ = ScriptNumber('h', 100);
    self->mLife = ScriptNumber('t', 100);
    self->mHasBar = ScriptFind('s') != NULL ? ScriptValue(ScriptMore()) : 0;
    self->mCanMove = ScriptFind('m') != NULL ? ScriptValue(ScriptMore()) : 1;
    self->mScript = ScriptFind('e') != NULL ? ScriptValue(ScriptMore()) : -1;
    self->xb24_ = 0;
    self->mTime = 0;
    self->mState = kBakerSits;
    self->mMap = map;
    self->mIsAwake = 0;
    return 0;
}

static BakerPart sBakerParts[kBakerParts] = {
    {{96.0f, 140.0f, 96.0f, 12.0f}, {0.0f, 30.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 4.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 8.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 275.0f, 65.0f, 9.0f}, {0.0f, -160.0f, 0.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 13.0f}, {70.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 14.0f}, {75.0f, -250.0f, -20.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 17.0f}, {-50.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 18.0f}, {-60.0f, -250.0f, -20.0f, 0.0f}},
    {{210.0f, 350.0f, 150.0f, 1.0f}, {0.0f, 50.0f, 0.0f, 0.0f}},
};

static s32 BakerMakeTargets(Baker* self, s32 name, u32 map) {
    Vec4 size = {425.0f, 850.0f, 425.0f, 0.0f};
    Vec4 offset = {0.0f, -195.0f, 0.0f, 0.0f};
    s32 maps = map;
    BakerHit* hit;
    Target* target = &self->mTarget;
    Target* targets;
    BakerPart* part = sBakerParts;
    s32 i;

    TargetInit(target, 0x2050015, maps, 2, &size, &offset);
    TargetSetDamage(target, &self->mDamage, 1, self->mLife, self->mLife, 0, &lbl_7F493220);
    TargetSetFunc(target, BakerHitFunc, &self->mHits[8]);
    TargetSetName(target, 0xE1CD03);
    TargetAdd(target);
    targets = self->mPartTargets;
    hit = self->mHits;
    TargetAddParts(target, targets, kBakerParts, 0);
    for (i = 0; i < kBakerParts; i++, targets++, part++, hit++) {
        hit->mPart = &self->mBody.mObject->mParts[(s32)part->mSize.w];
        hit->mBaker = self;
        hit->mNumber = part->mSize.w;
        TargetInit(targets, 0x2014011, maps, 2, &part->mSize, &part->mOffset);
        TargetSetKind(targets, 0);
        TargetSetDamage(targets, &self->mDamage, 1, self->mLife, self->mLife, 0, &lbl_7F493220);
        TargetSetFunc(targets, BakerPartHit, hit);
        TargetSetName(targets, 0xE1CD03);
    }
    return 0;
}

static void BakerMakeBody(Body* body, s32 model, Control* control, Lighting* light) {
    fn_7F04272C(body, model, 0x1000122);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 1, 0x313635, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static void BakerMakeBar(Baker* self) {
    if (self->mHasBar) {
        LifeBar* bar = &self->mBar;

        fn_7F27E314(bar, "BAKER", 16, 50, 0, self->mLife, self->mLife, 0, 30, 6);
        fn_7F27E4C4(bar, 1);
        fn_7F27E0C8(bar);
        fn_7F27E648(bar);
    }
}

static s32 BakerMakeMark(Baker* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 0x201, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 3000.0f, -3000.0f);
    self->mMark.xa_ = 3;
    fn_7F03C1CC(&self->mMark, 1);
    return 0;
}

s32 BakerInit(Baker* self, s32 name, s32 map) {
    Control* control = &self->mControl;

    BakerMakeControl(control, name);
    BakerReadOptions(self, name, map);
    BakerMakeBody(&self->mBody, 0x313635, control, &self->mLighting);
    BakerMakeTargets(self, name, map);
    BakerMakeBar(self);
    BakerMakeMark(self);
    ActorLink(self, self->mSparks = fn_7F22DD68(&self->mBody.mObject->mParts[12], &self->mTarget, &self->mControl));
    return 0;
}

void* NewBaker(s32 name, s32 map) {
    Baker* self = ActorNew(6, 0x2000, sizeof(Baker), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)BakerUpdate, (ActorFunc)BakerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BakerInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void BakerPlay(Baker* self, s32 r4, s32 motion, s32 frames) {
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, frames);
    fn_7F110BF4(self->mBody.mMotion, 5.0f);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

static void BakerMoveTargets(Baker* self) {
    BakerHit* hit = self->mHits;
    Target* target = self->mPartTargets;
    s32 i;

    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    for (i = 0; i < kBakerParts; i++, target++, hit++) {
        TargetSetMatrix(target, hit->mPart, gCurrentMap);
    }
}

static void BakerShowLife(Baker* self) {
    if (self->mHasBar) {
        self->mBar.mLife = self->mTarget.mDamage->mLife;
        self->mBar.mStamina = self->mTarget.mDamage->x16_;
    }
}
