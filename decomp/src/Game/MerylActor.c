#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Meryl.h"
#include "Game/MerylAlly.h"
#include "Runtime/String.h"

/* Meryl: her setup from the script's command, her frame and her end. What she does is in MerylThink.c. */


void* fn_7F2D8CF0(Object* object, s32 name);


void* fn_7F306788(Object* object, s32 part, s32 r5, s32 r6, s32 parent);    /* a part that swings; NULL: no memory */
void fn_7F306768(void* swing);
void fn_7F306938(void* swing);                              /* its frame */

s32 fn_7F37CE50(s32 number);                                /* 1: Snake has this dog tag */
void* fn_7F17D79C(Body* body, s32* isShown);                /* actors: the tag's */
void* fn_7F2136D0(Body* body, s32 name, const Vec4* at, s32* isShown);

static void MerylShake(Meryl* self);

Meryl* MerylGet(void) {
    return gMeryl;
}

static void MerylHitsOn(Meryl* self);
static void MerylHitsOff(Meryl* self);

void MerylTargetsOn(Meryl* self) {
    self->mFlags |= 0x20;
    MerylHitsOn(self);
    MerylTouchOn(self);
}

void MerylTargetsOff(Meryl* self) {
    self->mFlags &= ~0x20;
    MerylHitsOff(self);
    MerylTouchOff(self);
}

static void MerylHitsOn(Meryl* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, 0x80000);
        fn_7F0B1F08(target, 0x2000013);
    }
}

void MerylTargetsTouchOnly(Meryl* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, 0x2080013);
        fn_7F0B1F08(target, 2);
    }
}

void MerylTouchOn(Meryl* self) {
    TargetClearFlagsCopy(&self->mTouch, 0x80000);
    fn_7F0B1F08(&self->mTouch, 0x2000080);
}

static void MerylHitsOff(Meryl* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, 0x2000013);
        fn_7F0B1F08(target, 0x80000);
    }
}

void MerylTouchOff(Meryl* self) {
    TargetClearFlagsCopy(&self->mTouch, 0x2000080);
    fn_7F0B1F08(&self->mTouch, 0x80000);
}

/* Where Snake is, while he stands in one zone only and that is known. */
static void MerylNoteSnake(Meryl* self) {
    s32 place = lbl_80580B20;

    if ((place & 0xFF) == ((place >> 8) & 0xFF) && (place & 0xFF) != 0xFF) {
        self->mSnakePlace = place;
        self->mSnakeAt = gSnakePosition;
        self->mSnakeMap = lbl_80580AA8;
    }
}

/* The message "ルート変更" (another route): its number and the place to guard. 1: there was one. */
static s32 MerylMessages(Meryl* self) {
    Message* message;
    s32 left;
    s32 zone;
    Vec4 at;

    self->mControl.mMessageCount = MessagesFor(self->mControl.mName, &self->mControl.mMessages);
    message = self->mControl.mMessages;
    for (left = self->mControl.mMessageCount; left > 0; left--, message++) {
        s32 word = message->mWords[0];

        if (word == NameHash("\xA5\xEB\xA1\xBC\xA5\xC8\xCA\xD1\xB9\xB9")) {
            self->mWatch.mWantedRoute = message->mWords[1];
            at.x = (u16)message->mWords[2];
            at.y = (u16)message->mWords[3];
            at.z = (u16)message->mWords[4];
            fn_7F103FC0(0, &at, &zone);
            self->mWatch.mZones[0] = zone;
            return 1;
        }
    }
    return 0;
}

static void MerylShake(Meryl* self) {
    void* shake;
    s32 flags, strength;

    flags = self->mShakeFlags;
    shake = self->mShake;
    if (flags & 1) {
        strength = 0;
    } else if (flags & 2) {
        strength = 1;
    } else if (flags & 4) {
        strength = 2;
    } else {
        strength = -1;
    }
    fn_7F2D2900(shake, strength);
    if (flags & 8) {
        s32 part = fn_7F0B2170(self->mHitTarget);

        switch (part) {
        case 0:
        case 1:
        case 2:
        case 12:
            fn_7F2D2D64(self->mShake, -1);
            break;
        default:
            fn_7F2D2D64(self->mShake, part);
            break;
        }
    }
    fn_7F2D1DE0(shake);
}

static s32 sSwings = 1;

static void MerylUpdate(Meryl* self) {
    Control* control = &self->mControl;

    gMeryl = self;
    fn_7F04291C(&self->mBody);
    fn_7F023170(control);
    fn_7F0429C4(&self->mBody);
    self->mFlags &= ~0x40;
    MerylShake(self);
    self->mShakeFlags = 0;
    self->mHitTarget = 0;
    self->x1010_ = 0;
    LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    MerylNoteSnake(self);
    MerylMessages(self);
    MerylFrame(self);
    fn_7F0B1F28(self->mTargets, &self->mTouch, &self->mBody, &self->mControl);
    fn_7F0DCEC8(&self->mLifeBar, self->mDamage.mLife, self->mStamina, &self->mLifeBarTime);
    fn_7F27E638(&self->mLifeBar);
    fn_7F2BB23C(1);
    gMerylLife = self->mDamage.mLife;
    gMerylStamina = self->mDamage.x16_;
    if (self->mLookBone != 0) {
        fn_7F0DD028(&self->mBody, &self->mLook, &self->mLookOffset, &self->mLookBone);
    }
    self->mPhaseTime++;
    gMerylPosition = control->mPosition;
    if (self->mFlags & 0x40) {
        control->mFlags |= 2;
    } else {
        control->mFlags &= ~2;
    }
    if (sSwings) {
        if (self->mSwing[0] != NULL) {
            fn_7F306938(self->mSwing[0]);
        }
        if (self->mSwing[1] != NULL) {
            fn_7F306938(self->mSwing[1]);
        }
    }
}

static void MerylInitTargets(Meryl* self) {
    FigureTargetsSetup setup;
    Vec4 size = {370.0f, 800.0f, 370.0f, 0.0f};

    self->mStamina = 100;
    self->mStrength = 100;
    setup.mData = self;
    setup.mDamage = &self->mDamage;
    setup.mFunc = MerylHitFunc;
    setup.mTargets = self->mTargets;
    setup.mSize = &size;
    setup.mLife = self->mWatch.mLife;
    setup.mStamina = self->mWatch.mStamina;
    setup.x20_ = (Vec4*)&self->mHeld;
    setup.mControl = &self->mControl;
    setup.mBody = &self->mBody;
    setup.mSide = 2;
    setup.mTouch = &self->mTouch;
    setup.mTouchSide = 2;
    setup.mTouchFunc = fn_7F0B2200;
    fn_7F0B1A5C(&setup, 1);
    self->mTouch.xbc_ = 0x45791;
    fn_7F0B2258(&self->mAim, self->mTargets, 2, &self->mBody, &self->mControl, &self->mControl.mMap, 4);
    self->mHitTarget = 0;
    self->x1004_ = 0;
    self->mFlags |= 0x20;
}

static void MerylInitLifeBar(Meryl* self, LifeBarSetup* setup) {
    s32 i;

    setup->mBar = &self->mLifeBar;
    memset(setup->mBar, 0, sizeof(LifeBar));
    for (i = 0; i < 5; i++) {
        setup->mLife[i] = self->mDamage.mLife;
        setup->mMaxLife[i] = self->mDamage.mLife;
    }
    setup->mX = 16;
    setup->mY = 100;
    setup->mWidth = 4;
    setup->x38_ = 0;
    setup->x3c_ = 30;
    setup->x40_ = 6;
    setup->mColor = 4;
    setup->mShown = 1;
    setup->mHasStamina = 0;
    setup->mStamina = 0;
    setup->x54_ = 0;
    setup->mMaxStamina = 0;
    fn_7F0DCDF4(setup, "Meryl");
    self->mLifeBarTime = 0;
    fn_7F2BB23C(1);
}

static void MerylInitShake(Meryl* self) {
    self->mShake = fn_7F2D2410(&self->mControl, &self->mBody);
    self->mShakeFlags = 0;
}

static void MerylInitMotion(Meryl* self) {
    MerylMotion* motion = &self->mMotion;

    MemClear(motion, 0x20);
    motion->mAction = 0;
    motion->mRadius = 450;
    motion->x1c_ = 1;
    self->mMotion.mFunc = NULL;
    self->mMotion.mFunc2 = NULL;
    self->mMotion.mTime = 0;
    self->mMotion.mTime2 = 0;
}

static s32 MerylInitBody(Meryl* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;
    Body* weapon = &self->mWeapon;
    s32 motions;
    s32 i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    control->x38_[0] = 750.0f;
    fn_7F023F7C(control, 1024, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->xb4_ |= 0x2000000;
    control->mFlags |= 4;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F024060(control, 7);
    fn_7F0688B0(control, 4);
    fn_7F023FC0(control, 0x20, 0);
    ZoneUserSet(&self->mZoneUser, control, 0, 0, 2);
    ZoneUserAdd(&self->mZoneUser);
    if (self->mScene == 0) {        /* both scenes have the same ones */
        motions = 0x10270D;
    } else {
        motions = 0x10270D;
    }
    fn_7F04272C(body, 0xF13930, 0x1000122);
    fn_7F042C2C(body, 2, motions, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F042B20(body, &self->mLighting);
    fn_7F023E5C(control, body);
    fn_7F04272C(weapon, 0x806C4F, 0x12);
    fn_7F042B20(weapon, &self->mLighting);
    fn_7F042B74(weapon, body, 6);
    for (i = 0; i > 1; i++) {       /* never: < was meant */
        self->mAct[i] = NULL;
    }
    MerylSetAct(self, 0);
    self->mLookOffset.x = 0.0f;
    self->mLookOffset.w = 1.0f;
    self->mLook = 0;
    if (self->mScene != 0) {
        self->mLookOffset.y = -36.0f;
        self->mLookOffset.z = 107.0f;
        self->mLookBone = 9;
    } else {
        self->mLookOffset.y = 0.0f;
        self->mLookOffset.z = 0.0f;
        self->mLookBone = 0;
    }
    ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
    self->x10bc_ = fn_7F2D8CF0(body->mObject, 0xF13930);
    MerylInitMotion(self);
    if ((self->mSwing[0] = fn_7F306788(body->mObject, 21, 87, 87, 2)) == NULL) {
        return -1;
    }
    if ((self->mSwing[1] = fn_7F306788(body->mObject, 22, 87, 87, 12)) == NULL) {
        return -1;
    }
    self->mGear = MerylGear(&self->mBody);
    return 0;
}

static void MerylFree(Meryl* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mWeapon);
    TargetEnd(self->mTargets);
    fn_7F27E1C0(&self->mLifeBar);
    fn_7F2D23E8(self->mShake);
}

static void MerylEnd(Meryl* self) {
    gMeryl = NULL;
    fn_7F2BB23C(0);
    MerylHoldReset();
    MerylFree(self);
    if (self->mSwing[0] != NULL) {
        fn_7F306768(self->mSwing[0]);
    }
    if (self->mSwing[1] != NULL) {
        fn_7F306768(self->mSwing[1]);
    }
    if (self->mGear != NULL) {
        ActorEndIfAlive(self->mGear);
    }
}

static s32 MerylReadPatrol(Meryl* self) {
    Maps* maps = fn_7F039A44();
    MerylWatch* watch = &self->mWatch;
    Patrol* patrol = &maps->mWays->mPatrols[watch->mRoutes[watch->mRoute]];
    PatrolPoint* point;
    s32 i;

    self->mPatrolCount = patrol->mCount;
    point = patrol->mPoints;
    for (i = 0; i < self->mPatrolCount; i++, point++) {
        self->mPatrol[i].x = point->x;
        self->mPatrol[i].y = point->y;
        self->mPatrol[i].z = point->z;
        self->mPatrol[i].w = point->mCommand;
    }
    return 0;
}

/* An option's values, until there are no more. How many there were. */

static s32 ReadIntsToEnd(char* at, s32* to) {
    s32 count = 0;
    s32 value;

    for (;;) {
        if (ScriptMore() == NULL) {
            break;
        }
        value = ScriptNextNumber();
        if (value == -1) {
            break;
        }
        *to = value;
        to++;
        count++;
    }
    return count;
}

static s32 MerylReadVoices(Meryl* self) {
    char* at;

    at = ScriptFind('v');
    if (at != NULL && ScriptReadInts(at, self->mTexts) > kMerylVoices) {
        return -1;
    }
    at = ScriptFind('t');
    if (at != NULL && ReadIntsToEnd(at, self->mVoices) > kMerylVoices) {
        return -1;
    }
    return 0;
}

/* Places (three numbers each) as the zones they are in; one that is higher than 30 m: none. */
static s32 MerylReadZones(Meryl* self, char* at, s8* to) {
    s32 count = 0;
    s16 place[4];
    Vec4 point;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        ScriptShorts(at, place);
        if (place[1] < 30000) {
            ShortsToFloats(place, (f32*)&point);
            *to = fn_7F1025F8(self->mControl.mMap, &point, -1);
        } else {
            *to = -1;
        }
        to++;
        count++;
    }
    return count;
}

/* Returns how many scripts there are, -1: too many. */
static s32 MerylReadScripts(Meryl* self) {
    char* at;
    s32 i;

    if (ScriptFind('m') != NULL) {
        self->mOptionM = ScriptValue(ScriptMore());
    } else {
        self->mOptionM = -1;
    }
    if (ScriptFind('e') != NULL) {
        self->mOptionE = ScriptValue(ScriptMore());
    } else {
        self->mOptionE = -1;
    }
    for (i = 0; i < 6; i++) {
        self->mScripts[i] = -1;
    }
    i = 0;
    at = ScriptFind('a');
    if (at != NULL) {
        while (at != NULL) {
            if (i >= 6) {
                return -1;
            }
            self->mScripts[i] = ScriptValue(at);
            at = ScriptMore();
            i++;
        }
    }
    return i;
}

static void MerylInitRadar(Meryl* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 0);
    self->mMark.xa_ = 5;
}

static void MerylReadRoutes(Meryl* self) {
    char* at;

    self->mWatch.mRoutes[0] = 0;
    self->mWatch.mRoute = 0;
    at = ScriptFind('r');
    if (at != NULL) {
        ScriptReadBytes(at, self->mWatch.mRoutes);
    }
    self->mWatch.mWantedRoute = self->mWatch.mRoutes[0];
}

static void MerylInitWay(Meryl* self) {
    self->mStart = self->mPatrol[2];
    self->mStartMap = gCurrentMap;
    self->mStartPlace = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
    self->mGoal = self->mNext = self->mStartPlace;
    self->mNextPoint = self->mStart;
    self->mPhaseTime = 0;
    self->x1310_ = 3;
    self->mVoice = 0;
}

static void MerylReadLife(Meryl* self) {
    char* at;

    self->mWatch.mLife = 100;
    at = ScriptFind('l');
    if (at != NULL) {
        self->mWatch.mLife = ScriptValue(at);
    }
    if (self->mWatch.mLife < 32) {
        self->mWatch.mLife = 32;
    }
    self->mWatch.mMaxLife = self->mWatch.mLife;
    gMerylLife = self->mWatch.mLife;
}

static void MerylReadStamina(Meryl* self) {
    char* at;

    self->mWatch.mStamina = 100;
    at = ScriptFind('f');
    if (at != NULL) {
        self->mWatch.mStamina = ScriptValue(at);
    }
    gMerylStamina = self->mWatch.mStamina;
}

static void MerylReadB(Meryl* self) {
    char* at;

    self->mWatch.mB = 'A';
    at = ScriptFind('b');
    if (at != NULL) {
        self->mWatch.mB = ScriptValue(at);
    }
}

static void MerylReadGuarded(Meryl* self) {
    char* at;

    self->mWatch.mZones[self->mWatch.mRoute] = 0xFF;
    at = ScriptFind('n');
    if (at != NULL) {
        MerylReadZones(self, at, (s8*)self->mWatch.mZones);
    }
}

static void MerylReadA(Meryl* self) {
    char* at;

    self->mWatch.mA = 'A';
    at = ScriptFind('a');
    if (at != NULL) {
        self->mWatch.mA = ScriptValue(at);
    }
}

static void MerylInitThinking(Meryl* self) {
    self->mPhase = 0;
    self->mMode = 0;
    self->mStep = 0;
    self->mStepTime = 0;
    self->mPatrolAt = 0;
    self->mTarget = self->mPatrol[0];
    self->mTargetPlace = fn_7F1025F8(self->mControl.mMap, &self->mTarget, -1);
    self->mTargetMap = gCurrentMap;
    self->x1334_ = 0;
    self->mFacing = 0;
    self->mViewAngle = 0x800;
    self->mViewLength = 4000;
    self->x12f8_ = 0;
    self->x12f4_ = 0;
    self->x1308_ = 0;
    self->x13d4_ = 0;
    self->mStared = 0;
    self->mStaredOther = 0;
    self->mStareVoice = 0;
    self->mAnger = 0;
    self->mCommand = 0;
}

/* She begins at a point of her patrol; Snake too gets a place in the first scene. */
static void MerylPlace(Meryl* self) {
    if (self->mFromPatrol) {
        self->mControl.mPosition = self->mPatrol[3];
    } else {
        self->mControl.mPosition = self->mPatrol[2];
        if (self->mScene == 0) {
            gSnakeControl->mPosition.x = 6000.0f;
            gSnakeControl->mPosition.y = 0.0f;
            gSnakeControl->mPosition.z = -12000.0f;
        }
    }
    fn_7F023EA8(&self->mControl);
}

static s32 MerylInit(Meryl* self, s32 name, s32 map) {
    LifeBarSetup setup;
    char* at;
    s32 i, level;

    gMeryl = self;
    self->mScene = 0;
    at = ScriptFind('s');
    if (at != NULL) {
        self->mScene = ScriptValue(at);
    }
    self->mFromPatrol = 0;
    at = ScriptFind('c');
    if (at != NULL) {
        self->mFromPatrol = ScriptValue(at);
    }
    if (MerylInitBody(self, name, map) != 0) {
        return -1;
    }
    if (MerylReadVoices(self) < 0) {
        return -1;
    }
    if (MerylReadScripts(self) < 0) {
        return -1;
    }
    self->mWatch.x0_ = 0;
    self->mFlags = 0;
    MerylReadRoutes(self);
    MerylReadLife(self);
    MerylReadStamina(self);
    MerylReadB(self);
    self->mWatch.x12_ = 1;
    MerylReadPatrol(self);
    MerylPlace(self);
    MerylReadGuarded(self);
    MerylReadA(self);
    MerylInitTargets(self);
    if (ScriptFind('z') != NULL) {
        self->mOptionZ = ScriptValue(ScriptMore());
    } else {
        self->mOptionZ = -1;
    }
    MerylInitThinking(self);
    self->mPlaceTimes[2] = 0;
    self->mPlaceTimes[1] = 0;
    self->mPlaceTimes[0] = 0;
    self->mSafeTime = 0;
    self->x1008_ = 0;
    for (i = 0; i < 8; i++) {
        self->x1338_[i] = 0;
    }
    self->x1338_[7] = 0x17;
    self->x1338_[4] = -1;
    MerylInitRadar(self);
    MerylInitWay(self);
    MerylInitLifeBar(self, &setup);
    MerylInitShake(self);
    fn_7F3A7B90();
    MerylHoldReset();
    if (ScriptFind('j') != NULL) {
        level = 0;
        switch (gState->mDifficulty) {
        case 10:
            break;
        case 20:
            level = 1;
            break;
        case 30:
            level = 2;
            break;
        case 40:
            level = 3;
            break;
        case 50:
            level = 4;
            break;
        }
        self->mTag.mIsShown = 0;
        self->mTag.mPocket.mScripts[0] = ScriptNextNumber();
        at = ScriptNextBlock();
        for (i = 0; i < level; i++) {
            at = ScriptNextBlock();
        }
        ScriptGoOnAt(at);
        self->mTag.mNumber = ScriptNextNumber();
        self->mTag.mPocket.mName = ScriptNextString();
        ScriptNextString();
        ScriptNextNumber();
        self->mTag.mPocket.mChances[0] = 100;
        self->mTag.mPocket.mMost = 1;
        self->mTag.mPocket.mCount = 0;
        if (fn_7F37CE50(self->mTag.mNumber)) {
            self->mTag.mPocket.mCount = 1;
        } else {
            ActorLink(self, fn_7F17D79C(&self->mBody, &self->mTag.mIsShown));
            ActorLink(self, fn_7F2136D0(&self->mBody, 0x938048, &lbl_7F493220, &self->mTag.mIsShown));
        }
    } else {
        self->mTag.mNumber = -1;
        self->mTag.mPocket.mMost = 0;
        self->mTag.mPocket.mCount = 0;
    }
    self->mHits = 0;
    ActorLink(self, self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[12], self->mTargets, &self->mControl));
    return 0;
}

void* NewMeryl(s32 name, s32 map) {
    Meryl* self = ActorNew(6, 0x2000, sizeof(Meryl), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MerylUpdate, (ActorFunc)MerylEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MerylInit(self, name, map) < 0) {
            gMeryl = NULL;
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
