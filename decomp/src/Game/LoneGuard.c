#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Gear.h"
#include "Game/Ground.h"
#include "Game/LoneGuard.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/VoiceCommands.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"

/* The guard of Game/LoneGuard.h: how he is made and hit, what his acts are built from, and the first of them. */

/* What a point of his ways says in its w: which way to look there, and what to do. */
#define POINT_YAW(bits) (((bits) & 0x1F) << 9)
#define POINT_DETAIL(bits) ((bits) >> 5 & 7)
#define POINT_DOES(bits) ((bits) >> 10 & 3)

enum { kPointLast = 2 };            /* POINT_DOES: the way ends here */

enum { kDoorName = 0x7047D0 };      /* the one door that counts as xd68_ */

enum { kUsualFrames = 40 };         /* to get into a motion */

enum { kLoneTired = 4, kLoneTiredToo = 5 };     /* motions before he falls asleep */

static s32 LoneInitBody(LoneGuard* self, s32 name, s32 where);
static void LoneBleed(LoneGuard* self, s32 unused);
static void LoneAlarmFalls(LoneGuard* self);
static void fn_7F4375E0(LoneGuard* self, s32 time);
static void fn_7F437BB0(LoneGuard* self, s32 time);
static void fn_7F437C8C(LoneGuard* self, s32 time);
static void fn_7F438314(LoneGuard* self, s32 time);

static Vec4 sFarAhead = {0.0f, 0.0f, 7000.0f, 0.0f};
static s32 sForce = 4;
static Vec4 sBodySize = {300.0f, 750.0f, 300.0f, 0.0f};
static Vec4 sTouchSize = {100.0f, 500.0f, 100.0f, 0.0f};
static Vec4 sNoOffset = {0.0f, 0.0f, 0.0f, 0.0f};

static const s16 sVoices[kLoneVoices] = {
    0x142D, 0x142E, 0x142F, 0x1430, 0x1431, 0x1432, 0x1438, 0x1439, 0x143A,
    0x1418, 0x0845, 0x177A, 0x143B, 0x139B, 0x139C, 0x177B, 0x139D, 0x139E,
};

static void LoneShake(LoneGuard* self) {
    if (self->mShakeStrength > 0) {
        fn_7F2D2900(self->mShake, 0);
    } else {
        fn_7F2D2900(self->mShake, -1);
    }
    fn_7F2D1DE0(self->mShake);
}

s32 LoneTurnFromWall(LoneGuard* self) {
    if (self->mControl.mWallCount > 0) {
        s32 yaw = VecYaw(&self->mControl.mToWalls[0]);

        if (AngleBetween(yaw, self->mControl.mTurn.y) > 0x600) {
            self->mControl.mTurn.y = yaw + 0x800;
            return 1;
        }
    }
    return 0;
}

static void LoneUpdate(LoneGuard* self) {
    Camera* now;
    Camera* camera;

    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LoneShake(self);
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    TargetSetPlace(&self->mTouch, &self->mControl.mPosition, gCurrentMap);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    self->mControl.mHeight = self->mBody.mHeight;
    self->mWay.mHere = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, self->mWay.mHere);
    now = ViewCamera(self->mCamera->mView);
    camera = self->mCamera;
    if ((camera->mIsOn || now == camera)
        && (camera->mPriority <= now->mPriority || (camera->mPriority == now->mPriority && camera->mStarted <= now->mStarted))) {
        ViewChange(camera->mView);
    } else if (gCameraWork->mViews[camera->mView].mFlags & 0x1000) {
        ViewChange(camera->mView);
    }
    fn_7F43C348(self);
    LoneAlarmFalls(self);
    if (self->mSpeed.y < 0.0f && self->mControl.mOnGround != 0) {
        self->mSpeed.y = 0.0f;
    }
    self->mSpeed.y -= 16.0f;
    self->mControl.mStep.y += self->mSpeed.y;
}

static void LoneEnd(LoneGuard* self) {
    fn_7F10C3F0(self->mWall);
    AimTargetRemove(&self->mAim);
    if (self->x788_ != NULL) {
        ActorEndIfAlive(self->x788_);
    }
    if (self->mGun != NULL) {
        ActorEndIfAlive(self->mGun);
    }
    if (self->x77c_ != NULL) {
        ActorEndIfAlive(self->x77c_);
    }
    TargetEnd(&self->mTarget);
    TargetEnd(&self->mTouch);
    RadarRemove(&self->mMark);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F2D23E8(self->mShake);
    fn_7F0259FC(self->mCamera);
    SpeechClear();
}

static void LoneInitCamera(LoneGuard* self) {
    Camera* camera = CameraNew(0x6B2B70, 0, 1, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x402);
        CameraSetDistance(camera, 1000);
        CameraSetZoom(camera, 2.0f);
        CameraSetBlend(camera, 0, 0, 0, 0);
        self->mCamera->mIsOn = 0;
    }
}

/* A wall at a fixed place, which goes on and off with the door (LoneGoToDoor). */
static void LoneInitWall(LoneGuard* self, s32 map) {
    s32 box[2][4] __attribute__((aligned(16)));

    box[0][1] = 0;
    box[0][3] = 3500;
    box[1][1] = 0;
    box[1][3] = 3500;
    box[0][0] = -3800;
    box[0][2] = 8500;
    box[1][0] = -3800;
    box[1][2] = 7000;
    self->mWall = fn_7F10C1C8(MapsGrounds(map), box[0], box[1], 0x26028);
}

static void LoneInitVoices(LoneGuard* self) {
    s32 i;
    s32* text;
    char* at;

    for (i = 0; i < kLoneVoices; i++) {
        self->mVoices[i] = sVoices[i];
    }
    if (ScriptFind('v') != NULL) {
        i = 0;
        text = self->mTexts;
        for (;;) {
            if ((at = ScriptMore()) == NULL) {
                break;
            }
            if (i == kLoneVoices) {
                break;
            }
            *text = ScriptValue(at);
            text++;
            i++;
        }
    }
}

static void LoneInitScripts(LoneGuard* self) {
    s32 i;
    s32* script;
    char* at;

    if (ScriptFind('e') != NULL) {
        i = 0;
        script = self->mScripts;
        for (;;) {
            if ((at = ScriptMore()) == NULL) {
                break;
            }
            if (i == kLoneScripts) {
                break;
            }
            *script = ScriptValue(at);
            script++;
            i++;
        }
    }
}

/* Something hits him. */
static void LoneHit(Target* attack, Target* target, void* data) {
    LoneGuard* self = data;

    if (LoneHasFlags(self, kLoneOut)) {
        return;
    }
    if (LoneHasFlags(self, kLoneFlag80000000)) {
        fn_7F437040(&self->mTarget);
        return;
    }
    if (attack->mFlags & 1) {
        if (!LoneHasFlags(self, kLoneCantBeHit)) {
            if (attack->mKind & 0x30100000000LL) {
                LoneSetAct(self, fn_7F43A228);
                SoundPlayFull(&self->mControl.mPosition, 0x34);
                if (self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
                    LoneSetAct(self, fn_7F43B6E0);
                }
            } else if (attack->mKind & 0x23000203E0LL) {
                self->mTarget.mFlags |= 0x20;
                self->mTouch.mFlags |= 0x20;
                SoundPlayFull(&self->mControl.mPosition, 0x35);
                LoneSetAct(self, fn_7F43A550);
                LoneClearTurns(self);
                SpeechClear();
                if (self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
                    LoneSetAct(self, fn_7F43B6E0);
                }
            } else if (attack->mKind & 0x800000004801CLL) {
                LoneSetAct(self, fn_7F43A228);
                LoneSetFlags(self, 0x400);
                SoundPlayFull(&self->mControl.mPosition, 0x100);
            } else {
                LoneSetAct(self, fn_7F43A550);
            }
            TargetHurt(attack, target);
        } else {
            LoneBleed(self, 6);
        }
    } else if ((target->mHit & 2) && (attack->mFlags & 2)) {
        if (!LoneHasFlags(self, kLoneCantBeHit)) {
            if (attack->mKind & 0x400000000LL) {
                target->mFlags |= 0x20;
                self->mTouch.mFlags |= 0x20;
                LoneSetAct(self, fn_7F43A628);
                LoneClearTurns(self);
                fn_7F437040(&self->mTarget);
                SpeechClear();
            } else {
                target->mFlags |= 0x20;
                SoundPlayFull(&self->mControl.mPosition, 0x114);
                self->mHeldTime = 0;
                LoneSetAct(self, fn_7F43B314);
                LoneClearTurns(self);
                SpeechClear();
            }
        } else {
            attack->mHit &= ~2LL;
            target->mHit &= ~2LL;
        }
    } else if (target->mHit & 2) {
        if (lbl_80580B64->mHeld != NULL) {
            if (lbl_80580B64->mHeld->xc_ & kHoldKills) {
                LoneSetAct(self, fn_7F43B3B8);
            }
        } else {
            LoneSetAct(self, fn_7F43B138);
        }
        target->mHit &= ~2LL;
    }
    if (gPlayStopWait && self->mTarget.mDamage->mLife <= 0) {
        self->mTarget.mDamage->mLife = 1;
    }
}

/* Something runs into him. */
static void LoneRunInto(Target* attack, Target* target, void* data) {
    LoneGuard* self = data;

    if (LoneHasFlags(self, kLoneOut)) {
        return;
    }
    if (LoneHasFlags(self, kLoneFlag80000000)) {
        return;
    }
    if (lbl_80580B64->mHeld == NULL && self->mTouched.mOther == NULL && (attack->mFlags & 0x80)
        && !LoneHasFlags(self, kLoneCantBeHit)) {
        if (attack->mFlags & 0x80) {
            target->x80_ = attack->mPosition;
            self->mTouch.mFlags &= ~0x80;
            LoneSetAct(self, fn_7F43A3A8);
            SoundPlayFull(&self->mControl.mPosition, 0x100);
        }
    }
}

static s32 LoneInitTargets(LoneGuard* self) {
    Target* target;

    self->mLife = 192;
    target = &self->mTarget;
    TargetInit(target, 0x2000013, self->mControl.mMap, 2, &sBodySize, &sNoOffset);
    TargetSetDamage(target, &self->mDamage, 1, 192, 0, sForce, &lbl_7F493220);
    TargetSetTouch(target, &self->mTouched, (s32)&self->mControl, (s32)&self->mBody);
    TargetSetFunc(target, (TargetFunc)LoneHit, self);
    TargetAdd(target);
    target = &self->mTouch;
    TargetInit(target, 0x2000080, self->mControl.mMap, 2, &sTouchSize, &sNoOffset);
    TargetSetFunc(target, (TargetFunc)LoneRunInto, self);
    TargetAdd(target);
    AimTargetSet(&self->mAim, &self->mBody.mObject->mParts[1].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
    return 0;
}

/* His ways are the stage's first five patrols. */
static s32 LoneInitWays(LoneGuard* self) {
    Patrol* patrol = gMaps->mWays->mPatrols;
    s32 i, k;
    PatrolPoint* point;
    s16 count;
    s32 way;

    for (i = 0; i < kLoneWays; i++) {
        count = patrol->mCount;
        if (count < 0) {
            return -1;
        }
        point = patrol->mPoints;
        for (k = 0; k < count; k++) {
            self->mWays[i][k].x = point->x;
            self->mWays[i][k].y = point->y;
            self->mWays[i][k].z = point->z;
            self->mWays[i][k].w = point->x20_;
            point++;
        }
        patrol++;
    }
    way = 1;
    if (ScriptFind('r') != NULL) {
        way = ScriptValue(ScriptMore());
    }
    self->xcdc_ = self->mWays[0][0];
    self->mPost = self->mWays[4][0];
    self->mPoint = self->mWays[way];
    self->mSeen = *self->mPoint;
    self->xca8_ = 0;
    self->mArrived = 0;
    return 0;
}

static s32 LoneBegin(LoneGuard* self, s32 name, s32 where) {
    char* at;

    if (LoneInitBody(self, name, where) < 0) {
        return -1;
    }
    if (LoneInitTargets(self) < 0) {
        return -1;
    }
    if (LoneInitWays(self) < 0) {
        return -1;
    }
    LoneInitVoices(self);
    SpeechClear();
    LoneInitScripts(self);
    LoneInitCamera(self);
    LoneInitWall(self, where);
    self->mGun = fn_7F43C674(&self->mControl, &self->mBody, 6, &self->mGunFlags);
    self->mShake = fn_7F2D2410(&self->mControl, &self->mBody);
    self->mDoorOpens = 0;
    self->mDoor = 0;
    self->xd6a_ = 0;
    self->xd68_ = 0;
    if ((at = ScriptFind('m')) != NULL) {
        self->mMode = ScriptValue(at);
    } else {
        self->mMode = 0;
    }
    self->mNextMode = 0;
    self->mModeTime = 0;
    self->xd08_ = 0;
    self->mFlags = 0;
    if (self->mMode == 4) {
        LoneSetFlags(self, kLoneFlag20);
    }
    if ((at = ScriptFind('f')) != NULL) {
        self->mScene = ScriptValue(at);
        if (self->mScene == 3) {
            self->mFlags |= 2;
        }
    }
    if ((at = ScriptFind('b')) != NULL) {
        if (ScriptValue(at) == 1) {
            self->mFlags |= 1;
        }
    }
    if ((at = ScriptFind('c')) != NULL) {
        self->xd84_ = ScriptValue(at);
    } else {
        self->xd84_ = 0;
    }
    if ((at = ScriptFind('s')) != NULL) {
        self->xd86_ = ScriptValue(at);
    } else {
        self->xd86_ = 0;
    }
    if (self->xd84_ == 1) {
        if (self->xd86_ == 0) {
            LoneSetFlags(self, 0x400000);
        }
    } else {
        LoneSetFlags(self, 0x4000);
    }
    if (self->xd84_ >= 3) {
        LoneSetFlags(self, 0x2000000);
    }
    if (self->mScene >= 2) {
        LoneSetFlags(self, 0x4000);
        LoneSetFlags(self, 0x800000);
    }
    LoneSetFlags(self, 0x20000000);
    self->mSnakeBits = 0;
    self->mStatus = gSnakeStatus;
    self->mStatus &= ~0x8000000000200000LL;
    self->mAct = NULL;
    self->mTime = 0;
    self->mNextAct = NULL;
    self->mCount = 0;
    self->mStep = 0;
    self->xd5a_ = 0;
    self->mPlace = 0;
    self->xd5e_ = 0;
    self->xd5c_ = 0;
    self->mShakeStrength = 0;
    self->mHeldTime = 0;
    self->xd90_ = 0;
    self->xd8c_ = 0;
    self->mSpeed = lbl_7F493220;
    CaveWayBegin(&self->mWay, self->mControl.mMap, &self->mControl.mPosition);
    return 0;
}

static s32 LoneInitBody(LoneGuard* self, s32 name, s32 where) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, where, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    RadarAdd(&self->mMark, &control->mPosition, 3, -1);
    fn_7F03C1DC(&self->mMark, 1000.0f, -800.0f);
    body = &self->mBody;
    fn_7F04272C(body, 0x23E574, 0x1000122);
    fn_7F042C1C(body, self->mBodyTurns);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C2C(body, 3, 0xB06685, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F042C94(body, 1, 0, 0, 0, 0);
    fn_7F042C94(body, 2, 0, 0, 0, 0);
    fn_7F023E5C(control, body);
    self->mEyes = 1;
    ActorLink(self, fn_7F3828F4(body, &self->mEyes, 4));
    ActorLink(self, self->mHeadMark = fn_7F22DD68(&body->mObject->mParts[12], &self->mTarget, control));
    fn_7F130FA0(self, body);
    return 0;
}

void* NewLoneGuard(s32 name, s32 where) {
    LoneGuard* self = ActorNew(6, 0x2000, sizeof(LoneGuard), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LoneUpdate, (ActorFunc)LoneEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LoneBegin(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void LoneSetAct(LoneGuard* self, LoneGuardAct act) {
    self->mAct = act;
    self->mStep = self->mCount = 0;
    self->mTime = 0;
}

void LoneSetMotion(LoneGuard* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, frames);
}

s32 LoneMotionEnded(LoneGuard* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

s32 LoneHasFlags(LoneGuard* self, s32 flags) {
    return (self->mFlags & flags) != 0;
}

void LoneSetFlags(LoneGuard* self, s32 flags) {
    self->mFlags |= flags;
}

void LoneClearFlags(LoneGuard* self, s32 flags) {
    self->mFlags &= ~flags;
}

void LoneTurnBones(LoneGuard* self) {
    BodyTurnBone(&self->mBody, &self->mTurns[0], 0);
    BodyTurnBone(&self->mBody, &self->mTurns[1], 1);
    BodyTurnBone(&self->mBody, &self->mTurns[2], 2);
    BodyTurnBone(&self->mBody, &self->mTurns[3], 3);
    BodyTurnBone(&self->mBody, &self->mTurns[4], 4);
    BodyTurnBone(&self->mBody, &self->mTurns[5], 5);
    BodyTurnBone(&self->mBody, &self->mTurns[6], 6);
    BodyTurnBone(&self->mBody, &self->mTurns[7], 7);
    BodyTurnBone(&self->mBody, &self->mTurns[8], 8);
    BodyTurnBone(&self->mBody, &self->mTurns[9], 9);
    BodyTurnBone(&self->mBody, &self->mTurns[10], 10);
    BodyTurnBone(&self->mBody, &self->mTurns[11], 11);
    BodyTurnBone(&self->mBody, &self->mTurns[12], 12);
}

void LoneClearTurns(LoneGuard* self) {
    s32 i;

    for (i = 0; i < 16; i++) {
        self->mTurns[i] = gNoAngles;
    }
}

void LoneSetMode(LoneGuard* self, s32 mode) {
    LoneSetFlags(self, kLoneModeNext);
    self->mNextMode = mode;
}

void LoneShowOnRadar(LoneGuard* self) {
    fn_7F03C1BC(&self->mMark, 2);
}

void LoneHideOnRadar(LoneGuard* self) {
    fn_7F03C1CC(&self->mMark, 2);
}

void LoneNoteSnakeNear(LoneGuard* self) {
    f32 way;

    way = self->mControl.mPosition.x - gSnakePosition.x;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    way = self->mControl.mPosition.z - gSnakePosition.z;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    way = self->mControl.mPosition.y - gSnakePosition.y;
    if (way < -1250.0f || way > 0.0f) {
        return;
    }
    if (fn_7F10B744(gSnakeControl->mMap, &self->mControl.mPosition, &gSnakePosition, 15, 16, 16)) {
        return;
    }
    gSnakeStatus |= 0x400000000000LL;
}

s32 LoneWallBefore(LoneGuard* self) {
    Vec4 at;
    Vec4 snake;
    Vec4* to;

    MapSetCurrent(self->mControl.mMapBit);
    MapOfBits(self->mControl.mMapBit);
    to = &at;
    snake = gSnakePosition;
    at = self->mControl.mPosition;
    if (fn_7F10B744(self->mControl.mMap, &snake, to, 12, 0, 0)) {
        fn_7F10B7C4(to);
        VecSubtract(to, &snake, &snake);
        return VecLength(&snake);
    }
    return -1;
}

/* Now and then he speaks, and goes on with this one afterwards. */
void fn_7F435B68(LoneGuard* self, LoneGuardAct next) {
    if (LoneHasFlags(self, 0x100000) || self->mAct == fn_7F4370D0 || self->mAct == fn_7F437388 || SpeechPlays()) {
        return;
    }
    if (self->mAct == fn_7F4370D0 || self->mAct == fn_7F437388) {
        return;
    }
    if (gFrames % 800 == 0) {
        self->mNextAct = next;
        LoneSetAct(self, fn_7F4370D0);
    }
}

static void LoneNextPoint(LoneGuard* self) {
    self->mPoint++;
}

/* He turns to his point; mArrived: he is there. */
static void LoneGoToPoint(LoneGuard* self) {
    Vec4 way;
    Vec4 at;                        /* its w is never set */

    self->mArrived = 0;
    at.x = self->mControl.mPosition.x;
    at.z = self->mControl.mPosition.z;
    at.y = 0.0f;
    VecSubtract(self->mPoint, &at, &way);
    self->mControl.mTurn.y = VecYaw(&way);
    if ((s32)VecLength(&way) < 320) {
        self->mArrived = 1;
    }
}

s32 LoneIsInBox(LoneGuard* self, u32 name) {
    s32 i;
    u32* at;

    if (self->xd68_ != 0) {
        return 1;
    }
    at = self->mWatch.mNames;
    for (i = 0; i < self->mWatch.mCount; i++, at++) {
        if (*at == name) {
            return 1;
        }
    }
    return 0;
}

s32 LoneSnakeIsInBox(u32 name) {
    ControlZones* snake = (ControlZones*)gSnakeControl;
    u32* at = snake->mNames;
    s32 i;

    for (i = 0; i < snake->mCount; i++, at++) {
        if (*at == name) {
            return 1;
        }
    }
    return 0;
}

void LoneUpdateSnakeBits(LoneGuard* self) {
    s32 bits = 0;
    ControlZones* snake = (ControlZones*)gSnakeControl;
    u32* at = snake->mNames;
    s32 i;

    for (i = 0; i < snake->mCount; i++, at++) {
        if (*at == 0x565AF5) {
            bits |= kSnakeInZone1;
        }
        if (*at == 0x8630C3) {
            bits |= kSnakeInZone2;
        }
    }
    if (gState->x15cc_ != 0 && (gSnakeStatus & 2)) {
        bits |= kSnakeInBox;
    }
    if ((bits & kSnakeInBox) != (self->mSnakeBits & kSnakeInBox)) {
        if (bits & kSnakeInBox) {
            if (LoneHasFlags(self, kLoneFlag20)) {
                LoneSetFlags(self, 0x40);
            } else {
                LoneSetFlags(self, 0x10);
            }
        } else {
            if (!LoneHasFlags(self, kLoneFlag20)) {
                LoneSetFlags(self, 0x40000000);
            }
            LoneClearFlags(self, 0x10);
            LoneClearFlags(self, 0x40);
        }
    }
    self->mSnakeBits = bits;
}

/* What item 24 (gState->x15c8_) does begins or stops to count for him. */
void fn_7F435EA8(LoneGuard* self) {
    s32 was = self->mStatus & 0x200000;
    s32 now = gState->x15c8_;

    if (was != now) {
        if (now != 0) {
            if (LoneHasFlags(self, kLoneFlag20)) {
                if (!LoneHasFlags(self, kLoneSeesSnake2)) {
                    LoneSetFlags(self, 0x100);
                }
            } else {
                LoneSetFlags(self, kLoneSeesSnake2);
            }
        } else {
            if (!LoneHasFlags(self, kLoneFlag20)) {
                LoneSetFlags(self, kLoneSeesSnake2);
            }
            LoneClearFlags(self, 0x100);
        }
    }
    self->mStatus = gSnakeStatus;
}

static void LoneInterrupt(LoneGuard* self) {
    self->mActBefore = self->mAct;
    LoneSetAct(self, fn_7F439C8C);
}

void fn_7F435FAC(LoneGuard* self) {
    s32 bits = self->mSnakeBits;

    if (self->mScene == 2 && !LoneHasFlags(self, kLoneSeesSnake2) && !LoneHasFlags(self, kLoneFlag20) && gState->x15c8_ != 0
        && !SnakeStatus(0, 0x8000000000200000LL)) {
        LoneSetFlags(self, 0x80002);
    }
    if (bits & kSnakeInBox) {
        if (LoneHasFlags(self, 0x40)) {
            SpeechClear();
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            SpeechAddLater(self->mVoices[6], kUsualFrames);
            SpeechSetLaterText(self->mTexts[6]);
            self->mMode = 6;
            self->mModeTime = 0;
        }
    } else if (LoneHasFlags(self, 0x100)) {
        LoneInterrupt(self);
        self->mActBefore = fn_7F439608;
    } else if (LoneHasFlags(self, kLoneSeesSnake2) && SnakeStatus(0, 0x8000000000200000LL) && !LoneHasFlags(self, 0x80000)) {
        LoneSetFlags(self, 0x8000000);
        LoneInterrupt(self);
        LoneSetFlags(self, 0x80000);
    }
}

static s32 LoneSnakeIsOut(LoneGuard* self) {
    return !(self->mSnakeBits & kSnakeInBox);
}

void LoneSetWay(LoneGuard* self, s32 way) {
    self->mPoint = self->mWays[way];
}

/* His head turns to a place far away. */
static void LoneLookAhead(LoneGuard* self) {
    Vec4 way;
    s32 turn;

    VecSubtract(&sFarAhead, &self->mControl.mPosition, &way);
    turn = VecYaw(&way);
    turn = (turn - self->mControl.mRotation.y) & 0xFFF;
    if (turn > 0x800) {
        turn -= 0x1000;
    }
    if (turn > 0x300) {
        turn = 0x300;
    }
    if (turn < -0x300) {
        turn = -0x300;
    }
    self->mTurns[12].y = EaseBy4(self->mTurns[12].y, turn);
}

void LoneTurnToSnake(LoneGuard* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    self->mControl.mTurn.y = VecYaw(&way);
}

s32 LoneSnakeDistance(LoneGuard* self) {
    Vec4 way;
    Vec4 at;

    at = self->mControl.mPosition;
    at.y = gSnakePosition.y;
    VecSubtract(&gSnakePosition, &at, &way);
    return VecLength(&way);
}

/* 1: he sees Snake (a guess) */
static s32 LoneSees(LoneGuard* self) {
    Vec4 way;
    Vec4 eye;
    Vec4 snake;
    s32 yaw;
    s32 distance;
    s32 sees;

    eye = *(Vec4*)&self->mBody.mObject->mParts[12].mMatrix.mRow[3];
    snake = lbl_80580A90;
    VecSubtract(&snake, &eye, &way);
    yaw = VecYaw(&way);
    distance = VecLength(&way);
    sees = 1;
    if (distance > 480) {
        if (distance > self->mMark.mLength) {
            sees = 0;
        }
        if (AngleBetween(self->mMark.mAngle, yaw) > self->mMark.mLength) {      /* the length once more: a mistake of the game's */
            sees = 0;
        }
    }
    if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mControl.mPosition, 15, 0x80, 0)) {
        sees = 0;
    }
    return sees;
}

/* 1: Snake stands in front of him, out of the box */
static s32 LoneFacesSnake(LoneGuard* self) {
    Vec4 way;
    s32 yaw;
    s32 facing;

    if (gState->x15cc_ != 0 && (gSnakeStatus & 2)) {
        return 0;
    }
    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    yaw = VecYaw(&way);
    facing = self->mControl.mRotation.y & 0xFFF;
    if (facing > 0x1E0 && facing < 0xE1F) {
        if (yaw > facing - 0x1E0 && yaw < facing + 0x1E0) {
            return 1;
        }
        return 0;
    }
    if (facing < 0x1E0) {
        if (yaw < facing + 0x1E0 || yaw > ((facing - 0x1E0) & 0xFFF)) {
            return 1;
        }
        return 0;
    }
    if (yaw > facing - 0x1E0 || yaw < ((facing + 0x1E0) & 0xFFF)) {
        return 1;
    }
    return 0;
}

void LoneAimAtSnake(LoneGuard* self) {
    Vec4 way;
    Vec4 snake;
    Vec4 own;
    Vec4 slope;                     /* its y and w are never set */
    s32 pitch;
    s32 part;

    if (gSnakeStatus & 0x20) {
        part = 0;
    } else {
        part = 12;
    }
    snake.x = SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[3].x;
    snake.y = SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[3].y;
    snake.z = SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[3].z;
    snake.w = SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[3].w;
    own.x = self->mBody.mObject->mParts[10].mMatrix.mRow[3].x;
    own.y = self->mBody.mObject->mParts[10].mMatrix.mRow[3].y;
    own.z = self->mBody.mObject->mParts[10].mMatrix.mRow[3].z;
    own.w = self->mBody.mObject->mParts[10].mMatrix.mRow[3].w;
    VecSubtract(&snake, &own, &way);
    slope.z = SqrtAbs(way.x * way.x + way.z * way.z);
    slope.x = way.y;
    pitch = -VecYaw(&slope);
    if (pitch < -0x800) {
        pitch += 0x1000;
    }
    if (pitch > 700) {
        pitch = 700;
    }
    self->mTurns[3].x = EaseBy4(self->mTurns[3].x, pitch);
    self->mTurns[11].x = EaseBy4(self->mTurns[11].x, pitch);
    self->mTurns[7].x = EaseBy4(self->mTurns[7].x, pitch);
    self->mTurns[11].y = 0;
}

static void LoneTellDoor(LoneGuard* self, s32 opens) {
    ScriptArgs args;
    s32 value;

    value = opens;
    args.mCount = 1;
    args.mValues = &value;
    ScriptCall(self->mScripts[2], &args);
}

static void LoneOpenDoor(LoneGuard* self, s32 door) {
    Message message;
    s32 words[2];

    message.mTo = door;
    message.mWordCount = 2;
    message.mWords = words;
    words[0] = 1;
    words[1] = -1;
    MessageSend(&message);
    if (door == kDoorName) {
        self->xd68_ = 1;
        LoneTellDoor(self, 1);
    } else {
        self->xd6a_ = 1;
    }
}

static void LoneCloseDoor(LoneGuard* self, s32 door) {
    Message message;
    s32 words[2];

    message.mTo = door;
    message.mWordCount = 2;
    message.mWords = words;
    words[0] = 2;
    words[1] = -1;
    MessageSend(&message);
    if (door == kDoorName) {
        self->xd68_ = 0;
        LoneTellDoor(self, 0);
    } else {
        self->xd6a_ = 0;
    }
}

void LoneGoToDoor(LoneGuard* self, s32 door, s32 opens, LoneGuardAct next) {
    self->mDoor = door;
    self->mDoorOpens = opens;
    self->mNextAct = next;
    if (opens == 0) {
        *self->mWall &= ~8;
    } else {
        *self->mWall |= 8;
    }
}

static void LoneBleed(LoneGuard* self, s32 unused) {
    ActorLink(self, fn_7F1E50F0(&self->mTarget.mMatrix, &self->mTarget.x80_, &self->mTarget.mDamage->x00_, 0, 0));
    self->mControl.mStep = lbl_7F493220;
}

/* 1: he leaves Snake alone (a guess) */
static s32 LoneIsDone(LoneGuard* self) {
    u16 scene = self->mScene;

    if (self->xd84_ >= 5 || self->xd8c_ >= 5) {
        self->mScene = 3;
        return 1;
    }
    if (scene == 0 || (scene == 2 && !LoneHasFlags(self, kLoneSeesSnake2))) {
        return 0;
    }
    if (scene == 1) {
        return 1;
    }
    return LoneHasFlags(self, kLoneSeesSnake2) != 0;
}

void LoneLeave(LoneGuard* self) {
    s32 values[4];
    ScriptArgs args;

    if (self->xd80_ >= 0) {
        args.mCount = 4;
        args.mValues = values;
        if (self->mScene < 3 && LoneHasFlags(self, kLoneSeesSnake2)) {
            self->mScene = 3;
        }
        values[0] = self->mScene;
        values[1] = LoneHasFlags(self, 1) != 0;
        values[2] = self->mMode == 3;
        values[3] = LoneHasFlags(self, kLoneOut);
        ScriptCall(self->mScripts[0], &args);
        ActorEnd(self);
    }
}

void LoneTellEnd(LoneGuard* self) {
    ScriptArgs args;
    s32 value;

    args.mCount = 1;
    args.mValues = &value;
    value = lbl_805B1A98;
    ScriptCall(self->mScripts[6], &args);
}

void LoneBeginMode(LoneGuard* self) {
    if (LoneHasFlags(self, kLoneModeNext)) {
        LoneClearFlags(self, kLoneModeNext);
        if (self->mNextMode < 0) {
            LoneLeave(self);
        } else if (LoneHasFlags(self, 0x2000)) {
            LoneClearFlags(self, 0x2000);
            if (LoneIsDone(self)) {
                LoneLeave(self);
            } else {
                self->mMode = self->mNextMode;
                self->mModeTime = 0;
            }
        } else {
            self->mMode = self->mNextMode;
            self->mModeTime = 0;
        }
    }
}

void fn_7F436AD4(LoneGuard* self) {
    if (self->mKnockTime != 0 && --self->mKnockTime == 0) {
        SoundPlayFull(&self->mPost, 0x725);
    }
}

/* A matrix's angles. */
static void LoneMatrixAngles(const Matrix* matrix, Angles* angles) {
    f32 sine = -matrix->mRow[0].z;
    f32 cosine = sqrtf(1.0f - sine * sine);
    f32 x, y, z;

    if (cosine < 0.00001f) {
        if (sine > 0.0f) {
            y = 1.5707964f;
        } else {
            y = -1.5707964f;
        }
        x = Atan2F(-matrix->mRow[2].y, matrix->mRow[1].y);
        z = 0.0f;
    } else {
        y = Atan2F(sine, cosine);
        x = Atan2F(matrix->mRow[1].z / cosine, matrix->mRow[2].z / cosine);
        z = Atan2F(matrix->mRow[0].y / cosine, matrix->mRow[0].x / cosine);
    }
    angles->x = (s32)(2048.0f * x / 3.1415927f) & 0xFFF;
    angles->y = (s32)(2048.0f * y / 3.1415927f) & 0xFFF;
    angles->z = (s32)(2048.0f * z / 3.1415927f) & 0xFFF;
    if (angles->z >= 0x800) {
        angles->z -= 0x1000;
    }
    if (angles->z > 0x400 || angles->z < -0x400) {
        angles->z = (angles->z + 0x800) & 0xFFF;
        angles->y = (angles->y + 0x800) & 0xFFF;
        angles->x = (0x800 - angles->x) & 0xFFF;
    }
}

/* His field of view for the radar. The angles of his head aren't used any more, and MTX44Transpose has its parameters the wrong way
 * round: it overwrites the kept matrix, which then becomes the current one. */
void fn_7F436CD4(LoneGuard* self) {
    Matrix before;
    Matrix turned;
    Angles angles;
    Matrix* head = &self->mBody.mObject->mParts[12].mMatrix;

    TransformGet(&before);
    MTX44Transpose(&turned, &before);
    PSMTX44Concat(&turned, head, &turned);
    LoneMatrixAngles(&turned, &angles);
    TransformSet(&before);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x400, 6000.0f, self->mMarkColor);
}

void LoneSetAlarm(LoneGuard* self, s32 on) {
    WatcherSquad* squad = fn_7F1701F4();

    if (on) {
        if (!LoneHasFlags(self, 0x10000000)) {
            LoneSetFlags(self, 0x10000000);
            fn_7F1701B4(&gSnakePosition, lbl_80580AA8);
            squad->mAlarm = 0x410;
        }
    } else {
        LoneClearFlags(self, 0x10000000);
    }
}

/* While he doesn't see Snake the alarm is kept up a little less. */
static void LoneAlarmFalls(LoneGuard* self) {
    WatcherSquad* squad = fn_7F1701F4();

    if (LoneHasFlags(self, 0x10000000)) {
        if (!LoneSees(self)) {
            if (squad->mAlarm < 0x100) {
                squad->mAlarm += 32;
            } else {
                squad->mAlarm += 12;
            }
        } else {
            squad->mAlarm = 0x410;
        }
    }
}

void LoneStepSounds(LoneGuard* self) {
    Vec4* at = &self->mControl.mPosition;
    MotionLayer* layer;
    s32 other;
    s32 frame;

    switch (self->mMotion) {
    case 1:
    case 2:
    case 0x21:
        layer = self->mBody.mMotion->mLayers;
        frame = layer->mFrame;
        other = layer->mData->mSteps / 2 + 9;
        if (frame == 7 || frame == 11) {
            SoundPlayAt(fn_7F173B30(4) + 0x6B, at, 2);
        }
        if (frame == other) {
            SoundPlayAt(fn_7F173B30(4) + 0x6B, at, 2);
        }
        break;
    }
}

static void fn_7F436F18(LoneGuard* self) {
    if (LoneIsInBox(self, 0x565AF5) || self->xd68_ == 1) {
        LoneSetAct(self, fn_7F438F30);
    } else {
        self->mActBefore = fn_7F43845C;
        LoneSetAct(self, fn_7F439C8C);
    }
}

/* Counts how long Snake has been in the box. */
void fn_7F436F90(LoneGuard* self) {
    if (!LoneHasFlags(self, 0x10) || !(gSnakeStatus & 2)) {
        self->xd90_ = 0;
    } else if (self->xd90_ >= 0 && self->xd90_ < 24) {
        self->xd90_++;
    }
}

static s32 LoneBoxIsOdd(LoneGuard* self) {
    return self->xd90_ == 24;
}

void fn_7F437040(Target* target) {
    target->mDamage->x10_ = 1;
    target->mDamage->x00_ = lbl_7F493220;
}

/* He looks at Snake for a while. */
static void fn_7F437078(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetMotion(self, 0, kUsualFrames);
        LoneTurnToSnake(self);
    }
    if (time == 120) {
        LoneSetAct(self, self->mNextAct);
    }
}

/* He says one of his lines, with a gesture. */
void fn_7F4370D0(LoneGuard* self, s32 time) {
    if (time == 0) {
        if (!LoneHasFlags(self, 0x4000)) {
            SpeechClear();
            SpeechAddLater(self->mVoices[0], kUsualFrames);
            SpeechSetLaterText(self->mTexts[0]);
            self->mVoice = self->mVoices[0];
        } else {
            SpeechClear();
            self->mVoice = self->mVoices[10];
        }
        LoneSetMotion(self, 0, kUsualFrames);
        LoneTurnBones(self);
    }
    switch (self->mStep) {
    case 0:
        if (self->mVoice == self->mVoices[10]) {
            SoundPlayAt(self->mVoices[10], &self->mControl.mPosition, 1);
            fn_7F2DAB9C(self->mTexts[10], 0);
            LoneSetMotion(self, 0x22, kUsualFrames);
            self->mStep = 1;
            self->mCount = 0;
        } else if (SpeechPlays()) {
            if (++self->mCount == 30) {
                LoneSetMotion(self, 0x22, kUsualFrames);
                self->mStep = 1;
                self->mCount = 0;
            }
        }
        break;
    case 1:
        self->mCount++;
        if (self->mCount == 25) {
            self->mEyes = 5;
        }
        if (self->mCount == 40) {
            self->mEyes = 1;
        }
        if (self->mBody.mMotion->mLayers->mNumber == 0x22 && LoneMotionEnded(self)) {
            if (LoneHasFlags(self, 0x4000)) {
                LoneSetAct(self, self->mNextAct);
                LoneClearTurns(self);
            } else {
                LoneSetMotion(self, 0, kUsualFrames);
                self->mStep = 2;
            }
        }
        break;
    case 2:
        if (!SpeechPlays()) {
            LoneSetAct(self, self->mNextAct);
            LoneSetFlags(self, 0x4000);
            LoneClearTurns(self);
        }
        break;
    }
}

void fn_7F4372E0(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0xC00;
        self->xd90_ = -1;
        LoneSetFlags(self, kLoneFlag20);
        LoneSetMotion(self, gFrames & 1 ? kLoneTiredToo : kLoneTired, kUsualFrames);
    }
    if (time == 36) {
        SoundPlay(0, 63, 0x164);
    }
    if (LoneMotionEnded(self)) {
        LoneSetAct(self, fn_7F4375E0);
    }
}

/* He wonders about the box. */
void fn_7F437388(LoneGuard* self, s32 time) {
    if (time == 0) {
        Vec4 way;

        VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
        self->mControl.mTurn.y = VecYaw(&way);
        LoneSetMotion(self, 0, kUsualFrames);
        SpeechClear();
        SpeechAddLater(self->mVoices[12], kUsualFrames);
        SpeechSetLaterText(self->mTexts[12]);
    }
    if (time > 32 && !SpeechPlays()) {
        LoneSetAct(self, self->mNextAct);
        self->xd90_ = -1;
    }
}

/* He answers a noise, or what Snake does with somebody (gState->x11a_). */
static void LoneAnswerNoise(LoneGuard* self) {
    s32 line;

    if (!SpeechPlays() && lbl_80556E14) {
        switch (gFrames & 1) {
        case 0:
            line = 13;
            break;
        case 1:
            line = 16;
            break;
        }
        SpeechAddVoice(self->mVoices[line]);
        SpeechAddText(self->mTexts[line]);
    } else {
        switch (gState->x11a_) {
        case 24:
        case 25:
        case 51:
            switch (gFrames & 1) {
            case 0:
                line = 13;
                break;
            case 1:
                line = 16;
                break;
            }
            SpeechAddLater(self->mVoices[line], kUsualFrames);
            SpeechSetLaterText(self->mTexts[line]);
            break;
        }
    }
}

void fn_7F43753C(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0xC00;
        LoneSetMotion(self, 0, kUsualFrames);
    }
    if (LoneBoxIsOdd(self)) {
        self->mNextAct = fn_7F43753C;
        LoneSetAct(self, fn_7F437388);
    } else if (time == 180) {
        self->mNextAct = fn_7F43753C;
        LoneSetAct(self, fn_7F437078);
    } else {
        LoneAnswerNoise(self);
    }
}

static void fn_7F4375E0(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag20);
        LoneHideOnRadar(self);
        LoneSetMotion(self, 6, kUsualFrames);
        self->xd90_ = -1;
        self->mEyes = 5;
    }
    if (!LoneHasFlags(self, 0x10000) && time % 200 == 0) {
        fn_7F22DA88(self->mHeadMark, 0);
    }
    switch (self->mStep) {
    case 0:
        if (time % 64 == 0) {
            SoundPlay(0, 63, 0x11C);
        }
        if (time == 696) {
            self->mStep = 1;
            LoneSetMotion(self, 7, kUsualFrames);
        }
        break;
    case 1:
        if (LoneMotionEnded(self)) {
            LoneSetFlags(self, 0x10000);
            LoneSetMotion(self, 0, kUsualFrames);
            fn_7F22DA88(self->mHeadMark, -1);
            if (!LoneHasFlags(self, 0x2000000)) {
                SpeechAddVoice(self->mVoices[3]);
                SpeechAddText(self->mTexts[3]);
                LoneSetFlags(self, 0x2000000);
                self->mStep = 2;
            } else {
                LoneShowOnRadar(self);
                LoneSetMode(self, 2);
                LoneClearFlags(self, 0x10000);
            }
            self->mEyes = 1;
            LoneClearFlags(self, kLoneFlag20);
        }
        break;
    case 2:
        if (time == 1022) {
            LoneSetMotion(self, 5, kUsualFrames);
        }
        if (self->mBody.mMotion->mLayers->mNumber == 5 && LoneMotionEnded(self)) {
            LoneSetMotion(self, 0, kUsualFrames);
        }
        if (time > 1022 && !SpeechPlays()) {
            self->mStep = 3;
            SpeechAddVoice(self->mVoices[4]);
            SpeechAddText(self->mTexts[4]);
            LoneSetMotion(self, 4, kUsualFrames);
        }
        self->mEyes = 1;
        break;
    case 3:
        if (self->mBody.mMotion->mLayers->mNumber == 4 && LoneMotionEnded(self)) {
            LoneSetMotion(self, 0, kUsualFrames);
        }
        if (self->mBody.mMotion->mLayers->mNumber == 0 && !SpeechPlays()) {
            LoneShowOnRadar(self);
            LoneSetMode(self, 2);
            LoneClearFlags(self, 0x10000);
        }
        self->mEyes = 1;
        break;
    }
}

/* He walks up and down, and stops at the points of his way. */
void fn_7F4378A8(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneTurnBones(self);
        LoneNextPoint(self);
        LoneSetMotion(self, 1, kUsualFrames);
    }
    LoneLookAhead(self);
    LoneGoToPoint(self);
    if (self->mArrived) {
        if (POINT_DOES((s32)self->mPoint->w) == kPointLast) {
            if (self->mStep == 0) {
                LoneClearTurns(self);
                if (self->xd86_ == 1 || LoneHasFlags(self, 0x400000)) {
                    LoneSetMode(self, 0);
                } else {
                    LoneSetAct(self, fn_7F43B868);
                    return;
                }
                self->mStep = 1;
            }
        } else {
            LoneClearTurns(self);
            self->mNextAct = fn_7F4378A8;
            if (LoneHasFlags(self, 0x20000000)) {
                if (!LoneHasFlags(self, 0x100000) && !SpeechPlays()) {
                    LoneSetAct(self, fn_7F4370D0);
                }
                LoneClearFlags(self, 0x20000000);
                return;
            }
            if (LoneBoxIsOdd(self)) {
                self->mNextAct = fn_7F4378A8;
                LoneSetAct(self, fn_7F437388);
                return;
            }
            if (RandomSigned(128) > 0 || LoneHasFlags(self, 0x100000) || SpeechPlays()) {
                LoneSetAct(self, fn_7F437078);
            } else {
                LoneSetAct(self, fn_7F4370D0);
            }
        }
    }
    LoneAnswerNoise(self);
}

void fn_7F437A88(LoneGuard* self, s32 time) {
    if (time == 0) {
        s32 has;
        s32 line;

        self->mEyes = 5;
        self->xd90_ = -1;
        LoneSetFlags(self, kLoneFlag20);
        LoneSetMotion(self, 0x20, kUsualFrames);
        has = LoneHasFlags(self, 0x800000);
        line = 2;
        if (!has) {
            line = 1;
        }
        LoneSetFlags(self, 0x800000);
        SpeechClear();
        SpeechAddLater(self->mVoices[line], kUsualFrames);
        SpeechSetLaterText(self->mTexts[line]);
        SoundPlay(0, 63, 0x71B);
    }
    switch (self->mStep) {
    case 0:
        self->mEyes = 1;
        if (LoneMotionEnded(self)) {
            LoneSetMotion(self, 0x1F, kUsualFrames);
            self->mStep = 1;
        }
        break;
    case 1:
    default:
        self->mEyes = 1;
        if (!SpeechPlays()) {
            LoneSetAct(self, fn_7F437C8C);
        }
        break;
    }
}

/* He is where he wanted to go in his need, for ten seconds. */
static void fn_7F437BB0(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetMotion(self, 0, kUsualFrames);
        LoneHideOnRadar(self);
        self->xd8c_++;
    }
    if (time == 600 && self->mStep == 0) {
        LoneSetFlags(self, 0x2000);
        LoneSetMode(self, 4);
        self->mStep = 1;
    }
}

void fn_7F437C34(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag20);
        LoneSetMotion(self, 0, kUsualFrames);
        LoneSetAct(self, fn_7F437E7C);
    }
}

static void fn_7F437C8C(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag20);
        LoneNextPoint(self);
        LoneSetMotion(self, 0x21, kUsualFrames);
    }
    LoneGoToPoint(self);
    if (self->mArrived) {
        if (POINT_DOES((s32)self->mPoint->w) == kPointLast) {
            LoneSetAct(self, fn_7F437BB0);
        } else {
            LoneNextPoint(self);
        }
    }
}

static void fn_7F437D2C(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0;
        LoneSetMotion(self, 5, kUsualFrames);
        SpeechAddVoice(self->mVoices[5]);
        SpeechAddText(self->mTexts[5]);
    }
    if (LoneMotionEnded(self) && self->mBody.mMotion->mLayers->mNumber == 5) {
        LoneSetMotion(self, 0, kUsualFrames);
        self->mStep++;
    }
    if (self->mBody.mMotion->mLayers->mNumber == 0 && !SpeechPlays()) {
        self->mStep++;
    }
    if (self->mStep == 2) {
        LoneSetFlags(self, 0x1000000);
        LoneSetAct(self, fn_7F437E7C);
    }
}

void fn_7F437E14(LoneGuard* self, s32 time) {
    LoneSetFlags(self, kLoneFlag20);
    LoneSetMotion(self, 0, kUsualFrames);
    self->mControl.mTurn.y = self->mControl.mRotation.y = 0x400;
    LoneSetAct(self, fn_7F437E7C);
    LoneSetFlags(self, 0x1000000);
}

/* He comes back. */
void fn_7F437E7C(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag20);
        LoneNextPoint(self);
        LoneSetMotion(self, 1, kUsualFrames);
        if (!LoneHasFlags(self, 0x1000000)) {
            SoundPlay(0, 63, 0x71A);
            SoundPlay(0, 63, 0x71D);
        }
    }
    if (LoneIsInBox(self, 0xC3BB2)) {
        LoneClearFlags(self, kLoneFlag20);
    }
    LoneGoToPoint(self);
    if (self->mArrived) {
        s16 bits = self->mPoint->w;

        if (POINT_DOES(bits) == kPointLast) {
            if (self->mStep == 0) {
                LoneClearFlags(self, 0x1000000);
                LoneSetMode(self, 0);
            }
        } else if ((s16)POINT_DETAIL(bits) == 4) {
            LoneSetAct(self, fn_7F437D2C);
        } else {
            LoneNextPoint(self);
        }
    }
}

static void fn_7F437FB0(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetMotion(self, 0, kUsualFrames);
        self->mControl.mTurn.y = POINT_YAW((s32)self->mPoint->w);
        fn_7F22DA88(self->mHeadMark, 0x20008001);
    }
    if (LoneSnakeIsOut(self)) {
        fn_7F436F18(self);
    } else if (LoneMotionEnded(self)) {
        LoneSetAct(self, fn_7F438314);
    }
}

static void fn_7F438054(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneClearTurns(self);
        self->mControl.mTurn.y = POINT_YAW((s16)self->mPoint->w);
        LoneSetMotion(self, 0x1D, kUsualFrames);
    }
    if (LoneMotionEnded(self) && self->mStep == 0) {
        LoneSetMotion(self, 0x1E, kUsualFrames);
    }
    if (LoneFacesSnake(self) || time == 480 || !(self->mSnakeBits & kSnakeInZone1)) {
        LoneSetAct(self, fn_7F438F30);
    } else if (LoneMotionEnded(self)) {
        self->mControl.mPosition = *self->mPoint;
        fn_7F22DA88(self->mHeadMark, 0x20008001);
    }
}

/* He opens or closes a door. */
void fn_7F438188(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        if (self->mDoorOpens == 0) {
            LoneCloseDoor(self, self->mDoor);
            self->mKnockTime = 32;
        }
        LoneSetMotion(self, 7, kUsualFrames);
        SoundPlay(0, 63, 0x71C);
    }
    if (LoneMotionEnded(self)) {
        if (self->mDoorOpens == 1) {
            LoneOpenDoor(self, self->mDoor);
            self->mKnockTime = 32;
        }
        LoneSetAct(self, self->mNextAct);
    }
}

void fn_7F43823C(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneTurnBones(self);
        LoneSetMotion(self, 2, kUsualFrames);
        CaveWaySetGoal(&self->mWay, self->mControl.mMap, self->mWays[3][0]);
    }
    LoneLookAhead(self);
    if (CaveWayTurn(&self->mWay, &self->mControl) < 0) {
        LoneSetWay(self, 3);
        LoneSetAct(self, fn_7F437FB0);
    }
}

static void fn_7F438314(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneTurnBones(self);
        LoneSetMotion(self, 2, kUsualFrames);
        LoneNextPoint(self);
    }
    LoneLookAhead(self);
    if (LoneSnakeIsOut(self)) {
        LoneClearTurns(self);
        fn_7F436F18(self);
        return;
    }
    LoneGoToPoint(self);
    if (self->mArrived) {
        s16 bits = self->mPoint->w;
        s32 detail = POINT_DETAIL(bits);

        if (POINT_DOES(bits) == kPointLast) {
            LoneSetAct(self, fn_7F438054);
        } else if (detail == 1) {
            LoneClearTurns(self);
            LoneSetAct(self, fn_7F437FB0);
        } else if (detail == 2) {
            LoneClearTurns(self);
            self->mControl.mTurn.y = -0x400;
            LoneGoToDoor(self, kDoorName, 1, fn_7F438314);
            LoneSetAct(self, fn_7F438188);
        } else {
            LoneNextPoint(self);
        }
    }
}

/* He goes back to where he began. */
void fn_7F43845C(LoneGuard* self, s32 time) {
    if (time == 0) {
        s32 i;

        self->mMarkColor &= ~2;
        LoneSetFlags(self, kLoneFlag80000000);
        LoneTurnBones(self);
        LoneSetMotion(self, 1, kUsualFrames);
        CaveWaySetGoal(&self->mWay, self->mControl.mMap, self->mWays[0][0]);
        LoneClearFlags(self, 0x40);
        if (LoneHasFlags(self, 0x100)) {
            LoneClearFlags(self, 0x100);
            LoneSetFlags(self, kLoneSeesSnake2);
        }
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags &= ~(kPadOff | kPadOffByScript | kPadOffInPause);
        }
        LoneSetAlarm(self, 0);
        *self->mWall |= 8;
    }
    LoneLookAhead(self);
    CaveWayTurn(&self->mWay, &self->mControl);
    if (CaveWayIsNear(&self->mWay, &self->mControl.mPosition, 250)) {
        LoneClearTurns(self);
        LoneSetMode(self, 2);
    }
}

/* He runs after Snake; while that one is in the box, to a place of its own. */
void fn_7F4385AC(LoneGuard* self, s32 time) {
    Vec4 to;                        /* its w is never set */
    Vec4 way;
    s32 distance;

    if (self->mSnakeBits & kSnakeInZone2) {
        LoneSetAct(self, fn_7F439740);
        return;
    }
    distance = LoneSnakeDistance(self);
    if (gSnakeStatus & 2) {
        to.x = -7700.0f;
        to.z = 8000.0f;
        to.y = self->mControl.mPosition.y;
        VecSubtract(&to, &self->mControl.mPosition, &way);
        distance = VecLength(&way);
    }
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneSetMotion(self, 2, kUsualFrames);
        if (distance < 1000 && !(gSnakeStatus & 0x630)) {
            self->mNextAct = fn_7F4385AC;
            LoneSetAct(self, fn_7F438DA0);
            return;
        }
        if (distance < 2500 && ((gSnakeStatus & 2) || LoneWallBefore(self) < 0)) {
            self->mNextAct = fn_7F4385AC;
            LoneSetAct(self, fn_7F438AC4);
            return;
        }
        LoneSetAlarm(self, 1);
        self->mWay.mGoalBefore = -1;
    }
    if (gSnakeStatus & 2) {
        to.x = -7700.0f;
        to.z = 8000.0f;
        to.y = 0.0f;
        CaveWaySetGoal(&self->mWay, self->mControl.mMap, to);
    } else {
        CaveWaySetGoalSnake(&self->mWay);
    }
    CaveWayTurn(&self->mWay, &self->mControl);
    if (distance < 1000 && !(gSnakeStatus & 0x630)) {
        self->mNextAct = fn_7F4385AC;
        LoneSetAct(self, fn_7F438DA0);
    } else if (distance < 1500 && ((gSnakeStatus & 2) || LoneWallBefore(self) < 0)) {
        self->mNextAct = fn_7F4385AC;
        LoneSetAct(self, fn_7F438AC4);
    }
    if (self->mScene != 4 && (self->mSnakeBits & kSnakeInZone1)) {
        LoneSetAct(self, fn_7F438918);
    }
}
