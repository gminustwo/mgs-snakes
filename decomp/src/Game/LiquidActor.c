#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/LiquidFight.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* The actor of the fist fight with Liquid on Metal Gear Rex: its setup from the script, its frame, the fight's camera, and what a hit does.
 * What he does is in LiquidMoves.c and LiquidActs.c, what he decides in LiquidThink.c. */

enum {                              /* Liquid.xa70_ */
    kEdgeHeard = 1,                 /* the sound of Snake at the edge was played */
    kEdgeFalls = 2,                 /* the camera is set for the motion 19, */
    kEdgeHangs = 4                  /* and for the motion 8 */
};

enum {
    kSnakeHangs = 0x1000,           /* gSnakeStatus, a guess */
    kMotionHang = 8,                /* Snake's motions, guesses */
    kMotionFall = 19,
    kMotionAtEnd = 4,               /* MotionLayer.mFlags */
    kFullTime = 10800,              /* three minutes */
    kLowLife = 64
};


static s32 sLeastLife = 255;        /* 7F479458  goes down to his life by one each frame; nothing here reads it */

static s32 sDistance;               /* 80561938  the camera's, in 256 mm */
static s32 sFrames;                 /* 8056193C  since the camera's mode was set */
static Liquid* sLiquid;             /* 80561940 */
static s32* sMode;                  /* 80561944  his mCameraMode */
static Vec4* sPosition;             /* 80561948  where he is; not read */

/* Keeps a place near another one. */
static void PlaceClampAround(Vec4* place, const Vec4* middle) {
    place->x = ClampAround(place->x, middle->x, 250);
    place->y = ClampAround(place->y, middle->y, 100);
    place->z = ClampAround(place->z, middle->z, 250);
}

void LiquidCameraSet(s32 mode) {
    *sMode = mode;
    sFrames = 0;
}

static void CameraFollows(Liquid* self) {
    Vec4 target = self->mCamera->mTarget;
    s32 distance;

    PlaceClampAround(&target, &gSnakePosition);
    EaseFAllBy4(&self->mCamera->mTarget, &target, 3);
    distance = sLiquid->mSnakeDistance + 4000;
    if (distance > 8000) {
        distance = 8000;
    }
    if (self->mCamera->mDistance < distance) {
        self->mCamera->mDistance = distance;
    } else if (self->mCamera->mDistance > distance - 1000) {
        self->mCamera->mDistance = EaseBy8(self->mCamera->mDistance, distance);
    }
    sDistance = (self->mCamera->mDistance + 5120) / 256;
    self->mCamera->mAngles.x = 0x1B8;
    self->mCamera->mAngles.y = 0x800;
    if (self->mDrop != kLiquidStands) {
        self->mCamera->mAngles.x = 0x3FF;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mDistance = 5000;
    }
    if ((gSnakeStatus & kSnakeHangs) && !(self->xa70_ & kEdgeHeard)) {
        SoundPlayFull(&gSnakePosition, 0x7FD);
        self->xa70_ |= kEdgeHeard;
    }
    if (gSnakeStatus & kSnakeHangs) {
        *sMode = kLiquidCamEdge;
        sFrames = 0;
    }
}

static void CameraOnLiquid(Liquid* self) {
    if (sFrames == 0) {
        self->mCamera->mAngles.y = sLiquid->mSnakeYaw;
    }
    gPads[0].mFlags |= 0x103;
    self->mCamera->mTarget = sLiquid->mControl.mPosition;
    self->mCamera->mAngles.x = 0x280;
    sFrames++;
}

static void CameraReturns(Liquid* self) {
    EaseAllBy8(&self->mCamera->mTarget, &gSnakePosition, 3);        /* takes them for whole numbers */
    self->mCamera->mAngles.x = EaseBy8(self->mCamera->mAngles.x, 0x1B8);
    self->mCamera->mAngles.y = EaseBy8(self->mCamera->mAngles.y, 0x800);
    self->mCamera->mDistance = EaseBy8(self->mCamera->mDistance, 6000);
    if (!(gSnakeStatus & kSnakeHangs)) {
        self->mCamera->mAngles.x = 0x1B8;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mDistance = 6000;
        *sMode = kLiquidCamFollows;
    }
    sFrames++;
}

static void CameraGoesRound(Liquid* self) {
    if (sFrames == 0) {
        self->mCamera->mTarget = sLiquid->mControl.mPosition;
        self->mCamera->mDistance = 5000;
        self->mCamera->mAngles.x = 1000;
        self->mCamera->mAngles.y = sLiquid->mControl.mRotation.y + 0x200;
        self->mCamera->mDistance = 3000;
    }
    if (sFrames == 16) {
        self->mCamera->mAngles.y = sLiquid->mControl.mRotation.y - 0x200;
        self->mCamera->mDistance = 2000;
    }
    if (sFrames == 48) {
        self->mCamera->mAngles.y = sLiquid->mControl.mRotation.y + 0x800;
        self->mCamera->mDistance = 500;
    }
    sFrames++;
}

/* Which part of the edge a place is at. */
static s32 EdgeAt(const Vec4* at) {
    f32 x = at->x;
    f32 z = at->z;

    if (z > 6500.0f) {
        return 0;
    }
    if (z < -775.0f) {
        return 4;
    }
    if (z > 4700.0f) {
        if (x < 1600.0f) {
            return 1;
        }
        return 7;
    }
    if (x < -2000.0f) {
        return 3;
    }
    if (x < 400.0f) {
        return 2;
    }
    if (x < 5775.0f) {
        return 6;
    }
    return 5;
}

/* Keeps the camera on one side of the edge. */
static void CameraLimitYaw(Liquid* self, s32 side) {
    if (side == 1) {
        if (self->mCamera->mAngles.y < 0x71C) {
            self->mCamera->mAngles.y = 0x71C;
        }
        if (self->mCamera->mAngles.y > 0x8E4) {
            self->mCamera->mAngles.y = 0x8E4;
        }
    } else {
        if (self->mCamera->mAngles.y < 0x31C) {
            self->mCamera->mAngles.y = 0x31C;
        }
        if (self->mCamera->mAngles.y > 0x4E4) {
            self->mCamera->mAngles.y = 0x4E4;
        }
    }
}

static void CameraAtEdge(Liquid* self) {
    s32 edge = EdgeAt(&gSnakePosition);

    if (!GameStatus(0x20000000)) {
        sFrames = 0;
    }
    if (sFrames == 0) {
        self->mCamera->mTarget = gSnakePosition;
        self->mCamera->mAngles.y = sLiquid->mSnakeYaw - 0x800;
        self->mCamera->mAngles.y &= 0xFFF;
        self->mCamera->mAngles.x = 240;
        self->mCamera->mDistance = 5000;
        switch (edge) {
        case 0:
            self->mCamera->mAngles.x = -0x100;
            self->mCamera->mAngles.y = 0x800;
            self->mCamera->mDistance = 2000;
            self->mCamera->mTarget.y += 1000.0f;
            break;
        case 1:
            self->mCamera->mAngles.x = -0x100;
            self->mCamera->mAngles.y = 0x400;
            self->mCamera->mDistance = 2000;
            self->mCamera->mTarget.y += 1000.0f;
            break;
        case 2:
            self->mCamera->mAngles.x = -100;
            CameraLimitYaw(self, 1);
            break;
        case 3:
            self->mCamera->mAngles.x = 450;
            CameraLimitYaw(self, 2);
            break;
        case 4:
            self->mCamera->mAngles.x = 0x280;
            self->mCamera->mAngles.y = 0;
            break;
        case 5:
            self->mCamera->mAngles.x = 0x300;
            self->mCamera->mAngles.y = 0x800;
            break;
        case 6:
            self->mCamera->mAngles.x = -180;
            CameraLimitYaw(self, 1);
            break;
        case 7:
            self->mCamera->mAngles.x = -0x100;
            self->mCamera->mAngles.y = 0xC00;
            self->mCamera->mDistance = 2000;
            self->mCamera->mTarget.y += 1000.0f;
            break;
        }
    }
    if (SnakeActorPtr->mMotion->mLayers->mNumber == kMotionHang && !(self->xa70_ & kEdgeHangs)) {
        self->xa70_ |= kEdgeHangs;
        self->mCameraPlace.x = gSnakePosition.x;
        self->mCameraPlace.y = gSnakePosition.y;
        self->mCameraPlace.z = gSnakePosition.z;
        self->mCameraAngles.x = self->mCamera->mAngles.x;
        self->mCameraAngles.y = self->mCamera->mAngles.y;
        self->mCameraAngles.z = self->mCamera->mAngles.z;
        self->mCameraDistance = 15000;
        switch (edge) {
        case 0:
            gSnakeControl->mPosition.z += 200.0f;
            break;
        case 1:
            gSnakeControl->mPosition.x -= 200.0f;
            break;
        case 6:
            self->mCameraAngles.y = 0x800;
            break;
        case 7:
            gSnakeControl->mPosition.x += 200.0f;
            self->mCameraAngles.y = 0x800;
            break;
        }
    }
    if (SnakeActorPtr->mMotion->mLayers->mNumber == kMotionFall && !(self->xa70_ & kEdgeFalls)) {
        self->xa70_ |= kEdgeFalls;
        self->mCameraPlace.x = gSnakePosition.x;
        self->mCameraPlace.y = gSnakePosition.y;
        self->mCameraPlace.z = gSnakePosition.z;
        self->mCameraDistance = 5000;
        self->mCameraAngles.z = 0;
        switch (edge) {
        case 0:
            self->mCameraAngles.x = 0x3FF;
            self->mCameraAngles.y = 0x800;
            self->mCameraDistance = 6500;
            self->mCameraPlace.z -= 1000.0f;
            gSnakeControl->mPosition.y += 50.0f;
            break;
        case 1:
            self->mCameraAngles.x = 0x300;
            self->mCameraAngles.y = 0x800;
            self->mCameraDistance = 6500;
            self->mCameraPlace.x += 1000.0f;
            gSnakeControl->mPosition.y += 100.0f;
            break;
        case 2:
            self->mCameraAngles.x = -0x100;
            self->mCameraAngles.y = 0x800;
            break;
        case 3:
            self->mCameraAngles.x = 0x300;
            self->mCameraAngles.y = 0x800;
            self->mCameraDistance = 6500;
            self->mCameraPlace.x += 2000.0f;
            self->mCameraPlace.z -= 500.0f;
            gSnakeControl->mPosition.x += 600.0f;
            break;
        case 4:
            self->mCameraAngles.x = 0x300;
            self->mCameraAngles.y = 0x800;
            self->mCameraDistance = 6500;
            gSnakeControl->mPosition.z += 300.0f;
            break;
        case 5:
            self->mCameraAngles.x = 0x300;
            self->mCameraAngles.y = 0x800;
            break;
        case 6:
            self->mCameraAngles.x = -0x100;
            self->mCameraAngles.y = 0x800;
            break;
        case 7:
            self->mCameraAngles.x = 0x300;
            self->mCameraAngles.y = 0x800;
            self->mCameraDistance = 6500;
            self->mCameraPlace.x -= 1000.0f;
            gSnakeControl->mPosition.y += 50.0f;
            break;
        }
    }
    if ((self->xa70_ & kEdgeFalls) || (self->xa70_ & kEdgeHangs)) {
        self->mCamera->mAngles.x = self->mCameraAngles.x;
        self->mCamera->mAngles.y = self->mCameraAngles.y;
        self->mCamera->mAngles.z = self->mCameraAngles.z;
        self->mCamera->mAngles.w = 1;
        self->mCamera->mTarget.x = self->mCameraPlace.x;
        self->mCamera->mTarget.y = self->mCameraPlace.y;
        self->mCamera->mTarget.z = self->mCameraPlace.z;
        self->mCamera->mTarget.w = 1.0f;
        self->mCamera->mDistance = self->mCameraDistance;
    }
    if (SnakeActorPtr->mMotion->mLayers->mNumber == kMotionFall && (SnakeActorPtr->mMotion->mLayers->mFlags & kMotionAtEnd)) {
        *sMode = kLiquidCamReturns;
        sFrames = 0;
        gSnakeControl->mTurn.x = 0;
        self->xa70_ &= ~kEdgeFalls;
        self->xa70_ &= ~kEdgeHeard;
        self->xa70_ &= ~kEdgeHangs;
    }
    sFrames++;
}

static void LiquidCameraRun(Liquid* self) {
    switch (*sMode) {
    case kLiquidCamFollows:
        CameraFollows(self);
        break;
    case kLiquidCamLiquid:
        CameraOnLiquid(self);
        break;
    case kLiquidCamEdge:
        CameraAtEdge(self);
        break;
    case kLiquidCamReturns:
        CameraReturns(self);
        break;
    case kLiquidCamRound:
        CameraGoesRound(self);
        break;
    }
}

static void LiquidShowLife(Liquid* self);
static s32 LiquidInitBar(Liquid* self);
static void LiquidInitCamera(Liquid* self);
static void LiquidIsHit(Target* attack, Target* target, void* data);

static void LiquidUpdate(Liquid* self) {
    Control* control = &self->mControl;
    Camera* now;

    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    LightsAt(&control->mPosition, &self->mLighting, NULL);
    LiquidAct(self);
    TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetPlace(&self->mSecondTarget, &control->mPosition, gCurrentMap);
    self->x880_--;
    if (self->x880_ < 0) {
        self->x880_ = 0;
    }
    self->mLife = self->mTarget.mDamage->mLife;
    if (self->mLife < sLeastLife) {
        sLeastLife--;
    }
    if (self->mPhase != 0) {
        LiquidShowLife(self);
    }
    if (self->mPhase != 0 && self->mOverTime == 0 && self->mTimeLeft == 0) {
        gPads[0].mFlags |= 0x103;
        self->mOverTime = 1;
        if (gPlayStopWait == 0 && gState->mLife > 0) {
            if (self->mSnakeDiedScript >= 0) {
                ScriptCall(self->mSnakeDiedScript, NULL);
            }
            PlayEnd(NULL);
            gPlayStopWait = -2;
        }
    }
    if (self->mOverTime > 0) {
        gPadMotors2[0] = 6;
        gPadMotors[0] = 6;
        if (self->mOverTime == 60) {
            SoundPlay(32, 63, 0x804);
            gPlayStopWait = 1;
            PlayEnd(NULL);
        }
        self->mOverTime++;
    }
    if (self->mTimeLeft != 0 && self->mTimeLeft < kFullTime && self->mTimeLeft >= 0 && self->mTimeLeft % 60 == 0) {
        if (self->mTimeLeft <= 1800) {
            SoundPlay(0, 63, 0x803);
        } else {
            SoundPlay(0, 63, 0x802);
        }
    }
    LiquidCameraRun(self);
    now = ViewCamera(self->mCamera->mView);
    self->mCamera->mIsOn = 1;
    if ((self->mCamera->mIsOn != 0 || now == self->mCamera)
        && (self->mCamera->mPriority <= now->mPriority
            || (self->mCamera->mPriority == now->mPriority && self->mCamera->mStarted <= now->mStarted))) {
        ViewChange(self->mCamera->mView);
    } else if (gCameraWork->mViews[self->mCamera->mView].mFlags & 0x1000) {
        ViewChange(self->mCamera->mView);
    }
    self->mTimeLeft--;
    if (self->mBlowTime > 0 && self->mBlowTime < 30000) {
        self->mBlowTime++;
    }
}

static void LiquidInitFilm(Liquid* self) {
    sPosition = &self->mControl.mPosition;
    sMode = &self->mCameraMode;
    sLiquid = self;
    sFrames = 0;
    self->mCamera->mAngles.x = 0x1B8;
    self->mCamera->mAngles.y = 0x800;
    self->mCamera->mAngles.z = 0;
    self->mCamera->mDistance = 4000;
    self->mCamera->mHeld = 2;
    self->mCameraMode = 0;
}

static void LiquidInitTarget(Liquid* self) {
    static Vec4 sSize = {200.0f, 838.0f, 200.0f, 0.0f};
    Target* target = &self->mTarget;

    TargetInit(target, 0x2004097, self->mControl.mMap, 2, &sSize, &lbl_7F493220);
    TargetSetDamage(target, &self->mDamage, 1, 255, 255, 0, &lbl_7F493220);
    TargetSetTouch(target, &self->mTouch, (s32)&self->mControl, (s32)&self->mBody);
    self->mTouch.xc_ = 0;
    TargetSetFunc(target, LiquidIsHit, self);
    TargetAdd(target);
}

static s32 LiquidReadVoices(Liquid* self) {
    if (ScriptFind('v') != NULL) {
        s32 i = 0;
        s32* texts = self->mTexts;

        while (1) {
            char* at = ScriptMore();

            if (at == NULL || i == 19) {
                break;
            }
            *texts++ = ScriptValue(at);
            i++;
        }
    }
    self->mVoices[0] = 0x147C;
    self->mVoices[1] = 0x1480;
    self->mVoices[2] = 0x1481;
    self->mVoices[3] = 0x1482;
    self->mVoices[4] = 0x1483;
    self->mVoices[5] = 0x1484;
    self->mVoices[6] = 0x1485;
    self->mVoices[7] = 0x1486;
    self->mVoices[8] = 0x1487;
    self->mVoices[9] = 0x1488;
    self->mVoices[10] = 0x1489;
    self->mVoices[11] = 0x148A;
    self->mVoices[12] = 0x148B;
    self->mVoices[13] = 0x156;
    self->mVoices[14] = 0x158;
    self->mVoices[15] = 0x159;
    self->mVoices[16] = 0x147D;
    self->mVoices[17] = 0x147E;
    self->mVoices[18] = 0x147F;
    return 0;
}

static s32 LiquidReadForces(Liquid* self) {
    s32 i;

    self->mPunchLoss = 5;
    self->mKickLoss = 8;
    self->mThrowLoss = 4;
    if (ScriptFind('y') != NULL) {
        for (i = 0; i < 3; i++) {
            (&self->mPunchLoss)[i] = ScriptNextNumber();
        }
    }
    self->mForces[0] = 28;
    self->mForces[1] = 56;
    self->mForces[2] = 64;
    self->mForces[3] = 32;
    self->mForces[4] = 64;
    if (ScriptFind('z') != NULL) {
        for (i = 0; i < 5; i++) {
            self->mForces[i] = ScriptNextNumber();
        }
    }
    return 0;
}

static s32 LiquidInitParts(Liquid* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    s32 level;
    s32 i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F024060(control, 3);
    fn_7F023FEC(control);
    body = &self->mBody;
    fn_7F04272C(body, 0xF39FE5, 0x1000122);
    BodyNothing(body, 0xF39FE5, 0x10);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C2C(body, 3, 0x406AFA, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
    ActorLink(self, self->mHair = HairNew(0x4328C8, 0x290CBA, 17, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x5E05F4, 1.0f));
    if (LiquidReadVoices(self) < 0) {
        return -1;
    }
    if (LiquidReadForces(self) < 0) {
        return -1;
    }
    LiquidInitBar(self);
    LiquidInitCamera(self);
    LiquidInitFilm(self);
    LiquidInitTarget(self);
    HudFlagsSet(4);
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
        default:
            level = 4;
            break;
        }
        self->mTag.mIsShown = 0;
        self->mTag.mPocket.mScripts[0] = ScriptNextNumber();
        {
            char* at = ScriptNextBlock();

            for (i = 0; i < level; i++) {
                at = ScriptNextBlock();
            }
            ScriptGoOnAt(at);
        }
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
            ActorLink(self, fn_7F17D79C(body, &self->mTag.mIsShown));
            ActorLink(self, fn_7F2136D0(body, 0x938048, &lbl_7F493220, &self->mTag.mIsShown));
            ActorLink(self, self->mTagChain = HairNew(0x1DCE8E, 0x11FD24, 12, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
        }
    } else {
        self->mTag.mNumber = -1;
        self->mTag.mPocket.mMost = 0;
        self->mTag.mPocket.mCount = 0;
    }
    if (ScriptFind('t') != NULL) {
        self->mTimeLeft = ScriptNextNumber();
    } else {
        self->mTimeLeft = kFullTime;
    }
    gState->x13e_ = 1;
    return 0;
}

static void LiquidEnd(Liquid* self) {
    s32 i;

    for (i = 0; i < kLiquidWalls; i++) {
        fn_7F10C3F0(self->mWalls[i]);
    }
    lbl_80561908 = 0;
    SpeechClear();
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mLifeBar);
    TargetEnd(&self->mTarget);
    TargetEnd(&self->mSecondTarget);
    fn_7F0259FC(self->mCamera);
}

static s32 LiquidInit(Liquid* self, s32 name, s32 map) {
    s32 box[2][4] __attribute__((aligned(16)));      /* from, to */
    char* at;

    if (LiquidInitParts(self, name, map) < 0) {
        return -1;
    }
    LiquidEffectAdd(self, 2);
    self->x8cc_ = 0;
    at = ScriptFind('m');
    if (at != NULL) {
        self->x8cc_ = ScriptValue(at);
    }
    /* eight walls in a ring round the place */
    box[0][1] = 8000;
    box[0][3] = 5000;
    box[1][1] = 8000;
    box[1][3] = 5000;
    box[0][0] = 950;
    box[0][2] = 6700;
    box[1][0] = 1750;
    box[1][2] = 6700;
    self->mWalls[0] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = 950;
    box[0][2] = 6700;
    box[1][0] = 950;
    box[1][2] = 4000;
    self->mWalls[1] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = -2300;
    box[0][2] = 3500;
    box[1][0] = 950;
    box[1][2] = 4000;
    self->mWalls[2] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = -2050;
    box[0][2] = -650;
    box[1][0] = -2300;
    box[1][2] = 3500;
    self->mWalls[3] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = -2050;
    box[0][2] = -650;
    box[1][0] = 5850;
    box[1][2] = -750;
    self->mWalls[4] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = 5850;
    box[0][2] = -750;
    box[1][0] = 5750;
    box[1][2] = 3300;
    self->mWalls[5] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = 2500;
    box[0][2] = 4000;
    box[1][0] = 5750;
    box[1][2] = 3300;
    self->mWalls[6] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    box[0][0] = 1750;
    box[0][2] = 6700;
    box[1][0] = 2500;
    box[1][2] = 4000;
    self->mWalls[7] = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26018);
    self->mControl.mPosition.x = 250.0f;
    self->mControl.mPosition.y = 12500.0f;
    self->mControl.mPosition.z = 150.0f;
    self->mControl.mTurn.y = 0x400;
    self->xa70_ = 0;
    self->mTime = 0;
    self->mTime2 = 0;
    self->mAct = NULL;
    self->mAct2 = NULL;
    self->mPhase = 0;
    self->mState = 0;
    self->mStep = 0;
    self->mStepTime = 0;
    self->mSafeTime = 0;
    self->mOverTime = 0;
    self->mLife = 255;
    self->x880_ = 0;
    self->mPath = NULL;
    self->mPathAt = 0;
    self->mTries = 1;
    self->x88c_ = 0;
    self->x858_ = 0;
    self->mStrikesBack = 0;
    self->mCorner = 0;
    self->mDrop = kLiquidStands;
    self->mBlows = 0;
    self->mBlowTime = 0;
    self->mWasBeaten = 0;
    return 0;
}

void* NewLiquid(s32 name, s32 map) {
    Liquid* self = ActorNew(4, 0x2000, sizeof(Liquid), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LiquidUpdate, (ActorFunc)LiquidEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScriptFind('e') != NULL) {
            self->x8f0_ = ScriptValue(ScriptMore());
        } else {
            self->x8f0_ = -1;
        }
        if (ScriptFind('b') != NULL) {
            self->mSnakeDiedScript = ScriptValue(ScriptMore());
        } else {
            self->mSnakeDiedScript = -1;
        }
        if (ScriptFind('s') != NULL) {
            self->x8f8_ = ScriptValue(ScriptMore());
        } else {
            self->x8f8_ = -1;
        }
        if (LiquidInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void LiquidShowLife(Liquid* self) {
    self->mLifeBar.mLife = self->mTarget.mDamage->mLife;
    self->mLifeBar.mStamina = self->mTarget.mDamage->x16_;
}

static s32 LiquidInitBar(Liquid* self) {
    fn_7F27E314(&self->mLifeBar, "LIQUID", 16, 160, 3, 255, 255, 0, 30, 10);
    fn_7F27E4C4(&self->mLifeBar, 2);
    fn_7F27E598(&self->mLifeBar, 255, 255, 0, 30);
    fn_7F27E0C8(&self->mLifeBar);
    fn_7F27E638(&self->mLifeBar);
    return 0;
}

static void LiquidInitCamera(Liquid* self) {
    Camera* camera = CameraNew(0xE0BBDF, 0, 3, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x402);
        CameraSetDistance(camera, 1000);
        CameraSetZoom(camera, 2.0f);
        if (SnakeStatus(0, 0x8000000000000002LL)) {
            CameraSetBlend(camera, 0, 0, 0, 0);
        } else {
            CameraSetBlend(camera, 0, 0, 0, 0);
        }
    }
}

/* Counts the blows that hit him within 50 frames of each other. Returns 1 with the third one. */
static s32 LiquidCountBlow(Liquid* self) {
    if (self->mBlowTime <= 50) {
        self->mBlows++;
        self->mBlowTime = 1;
    } else {
        self->mBlows = 1;
        self->mBlowTime = 1;
    }
    if (self->mBlows == 3) {
        self->mBlows = 0;
        self->mBlowTime = 0;
        return 1;
    }
    return 0;
}

/* A TargetFunc. */
static void LiquidIsHit(Target* attack, Target* target, void* data) {
    Liquid* self = data;
    s32 hit;

    self->mHitKind = 0;
    hit = self->mTarget.mHit;
    self->mHitBy = *attack;
    if (hit & 1) {
        if (attack->mFlags & 1) {
            if (attack->mKind & kHitBlow) {
                target->mDamage->mLife -= self->mPunchLoss;
                target->mDamage->x16_ -= self->mPunchLoss;
                self->mTarget.mDamage->x00_ = lbl_7F493220;
                LiquidSetWalls(self, 0);
                if (LiquidCountBlow(self)) {
                    self->mWasBeaten = 1;
                    if (self->mLife < kLowLife) {
                        LiquidSet(self, LiquidFall);
                    } else {
                        LiquidSet(self, LiquidThrownBack);
                    }
                } else {
                    LiquidSet(self, LiquidHurt);
                }
            }
            if (attack->mKind & kHitKick) {
                target->mDamage->mLife -= self->mKickLoss;
                target->mDamage->x16_ -= self->mKickLoss;
                LiquidSetWalls(self, 0);
                if (self->mLife < kLowLife) {
                    LiquidSet(self, LiquidFall);
                } else {
                    LiquidSet(self, LiquidThrownBack);
                }
            }
            if (attack->mKind & (kHitBlow | kHitKick)) {
                Vec4 at;
                Vec4 way;

                at.x = self->mBody.mObject->mParts[11].mMatrix.mRow[3].x;
                at.y = self->mBody.mObject->mParts[11].mMatrix.mRow[3].y;
                at.z = self->mBody.mObject->mParts[11].mMatrix.mRow[3].z;
                way.x = at.x - attack->mPosition.x;
                way.y = at.y - attack->mPosition.y;
                way.z = at.z - attack->mPosition.z;
                if (target->mDamage->mLife < 50) {
                    fn_7F1E50F0(&self->mBody.mObject->mParts[11].mMatrix, &at, &way, 0, 0);
                }
            }
            target->mDamage->x10_ = attack->mKind;
            self->mHitKind = attack->mKind;
        }
        self->mTarget.mDamage->mForce = 0;
        self->mTarget.mHit = 0;
    }
}

