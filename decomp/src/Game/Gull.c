#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Game/DizzyStars.h"
#include "Game/Gull.h"
#include "Game/Hanging.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SleepZs.h"
#include "Game/Wading.h"

/* One gull: how it is made, drawn and ended. What it does is in the files before (GullStates.c); its flock runs its frame. */

enum {
    kGullModel = 0x2136B1,
    kGullMotions = 0x484AE1             /* "kamome" */
};

/* Its bones move only where somebody sees them, but for some motions, which count anyway. */
static void GullDraw(Gull* self) {
    if (self->mShown == 0) {
        if (ChannelsMissBoxAll(&self->mMatrix, &self->mBody.mObject->mMax, &self->mBody.mObject->mMin) != -1
            || (self->mMotion >= 11 && self->mMotion <= 15) || (self->mMotion == 9 && self->mPlayer.mFrame < 30.0f)
            || (self->mMotion == 8 && self->mPlayer.mFrame < 69.0f)) {
            PosePlayUpdate(&self->mPlayer);
        } else {
            PosePlaySkip(&self->mPlayer);
        }
    }
    GullMoveOn(self);
    if (self->mShown != 0) {
        Body* body;

        if (self->mShown == 1) {
            TransformToObject(self->mBody2.mObject);
            if (self->mBody2.mFlags & 0x3000) {
                self->mBody2.mObject->mFlags |= 0x3000;
            } else {
                self->mBody2.mObject->mFlags &= ~0x3000;
            }
            body = &self->mBody2;
            self->mBody3.mObject->mFlags |= 0x3000;
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            TransformToObject(self->mBody3.mObject);
            self->mBody.mObject->mFlags |= 0x3000;
            self->mBody2.mObject->mFlags |= 0x3000;
            if (self->mBody3.mFlags & 0x3000) {
                self->mBody3.mObject->mFlags |= 0x3000;
            } else {
                self->mBody3.mObject->mFlags &= ~0x3000;
            }
            body = &self->mBody3;
        }
        if (body->mTextureSet != gCurrentMap) {
            body->mTextureSet = gCurrentMap;
            ObjectUseTextures(body->mObject, gCurrentMap);
        }
    } else {
        MotionPoses* poses = self->mPlayer.mMotions;

        TransformToObject(self->mBody.mObject);
        PoseApply(poses->mBodies[self->mPlayer.mMotion].mMotion, self->mPlayer.mBody->mObject, self->mPlayer.mPose);
        if (self->mBody.mFlags & 0x3000) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
        self->mBody2.mObject->mFlags |= 0x3000;
        self->mBody3.mObject->mFlags |= 0x3000;
        if (self->mBody.mTextureSet != gCurrentMap) {
            self->mBody.mTextureSet = gCurrentMap;
            ObjectUseTextures(self->mBody.mObject, gCurrentMap);
        }
    }
}

static void GullAct(Gull* self) {
    GullPrepare(self);
    GullThink(self);
    GullRunMove(self);
    GullFinish(self);
}

static void GullFrame(Gull* self) {
    GullFlock* flock;
    f32 before;

    gCurrentMap = self->mMap;
    before = self->mPosition.y;
    GullDraw(self);
    GullAct(self);
    flock = self->mFlock;
    if (!self->mIsWet && self->mPosition.y <= lbl_80556DEC && before > lbl_80556DEC) {
        WaterSplash(&self->mPosition);
        self->mIsWet = 1;
    }
    if (self->mPosition.y < flock->mWaterY) {
        GullFlockRemove(flock, self);
        fn_7F2F720C(&self->mBody, 0, 0, 0);
        ActorEnd(self);
    }
}

static void GullEnd(Gull* self) {
    GullFlock* flock = self->mFlock;

    fn_7F042AAC(&self->mBody);
    if (flock->mModels[2] != 0) {
        fn_7F042AAC(&self->mBody2);
    }
    if (flock->mModels[3] != 0) {
        fn_7F042AAC(&self->mBody3);
    }
    TargetEnd(&self->mTarget);
    GullEndMarks(self);
    ActorUnlink(&self->mActor);
}

static void GullInitBody(Gull* self, s32 model) {
    fn_7F04272C(&self->mBody, model, 0x122);
}

static void GullInitPlayer(Gull* self, s32 motions) {
    PosePlayInit(&self->mPlayer, &self->mFlock->mPoses, &self->mBody, 1);
    self->mMotionStep = lbl_7F493220;
    fn_7F042B6C(self->mPlayer.mBody, &self->mMotionStep);
}

static void GullInitPlace(Gull* self, Vec4* place, s32 yaw, s32 motions, s32 motion) {
    self->mPosition = *place;
    self->mStartY = place->y;
    self->mPosition.y += 128.0f;
    self->mRotation = self->mTurn = gNoAngles;
    self->mRotation.y = self->mTurn.y = self->mStartYaw = yaw;
    self->mTurnFrames = 8;
    self->mGrounds = MapsGrounds(self->mMap);
    self->x154_ = gNoAngles;
    self->mSpeed = 1.0f;
}

static Vec4 sSize = {200.0f, 200.0f, 200.0f, 1.0f};
static Vec4 sOffset = {0.0f, 0.0f, 0.0f, 1.0f};

static void GullInitTarget(Gull* self) {
    TargetInit(&self->mTarget, 0x2000010, 1, 2, &sSize, &sOffset);
    TargetSetKind(&self->mTarget, 0);
    TargetAdd(&self->mTarget);
    self->mTarget.mFlags = 0x2000211;
    TargetSetFunc(&self->mTarget, GullHitFunc, self);
    self->mLife = 50;
    GullSetTakeHits(self, GullTakeHits);
}

static void GullInitMarks(Gull* self) {
    self->mMarks = NULL;
}

void GullShowMarks(Gull* self, s32 kind) {
    if (self->mMarks != NULL) {
        ActorEndIfAlive(self->mMarks);
        self->mMarks = NULL;
    }
    switch (kind) {
    case 0:
        ActorLink(self, self->mMarks = NewSleepZs(&self->mBody.mObject->mParts[3].mMatrix));
        break;
    case 1:
        ActorLink(self, self->mMarks = NewDizzyStars(&self->mBody.mObject->mParts[3].mMatrix, &self->mMap));
        break;
    default:
        ActorLink(self, self->mMarks = NewSleepZs(&self->mBody.mObject->mParts[3].mMatrix));
        break;
    }
}

void GullEndMarks(Gull* self) {
    if (self->mMarks != NULL) {
        ActorEndIfAlive(self->mMarks);
        self->mMarks = NULL;
    }
}

static void GullInitVictim(Gull* self) {
    self->mVictimName = 0;
}

static void GullSetUp(Gull* self, s32 name, s32 map, Vec4* place, s32 yaw, s32 motion, s32 kind, s32 number) {
    GullFlock* flock = self->mFlock;

    self->mName = name;
    self->mMap = map;
    self->mNumber = number;
    self->mOrder = 0;
    self->mOrderFrom = -1;
    self->mDropWait = GullRandomBetween(flock, 0, 32);
    self->mIsWet = 0;
    if (flock->mModels[0] != 0) {
        GullInitBody(self, flock->mModels[0]);
    } else {
        GullInitBody(self, kGullModel);
    }
    if (flock->mModels[2] != 0) {
        fn_7F04272C(&self->mBody2, flock->mModels[2], 0x112);
    }
    if (flock->mModels[3] != 0) {
        fn_7F04272C(&self->mBody3, flock->mModels[3], 0x112);
    }
    GullInitPlayer(self, kGullMotions);
    GullInitPlace(self, place, yaw, kGullMotions, motion);
    GullInitTarget(self);
    GullInitMarks(self);
    GullInitVictim(self);
    GullStartFlying(self);
    GullSetFirstState(self, kind);
    GullBeginKind(self, kind);
    GullStartWaits(self);
    self->mFrame = GullFrame;
    self->mEnd = GullEnd;
    GullPlay(self, 0, motion);
    self->mPlayer.mFrame = GullRandomBetween(flock, 0, self->mPlayer.mMotions->mFrames[self->mPlayer.mMotion]);
    GullReadMessages(self);
}

static s32 GullInit(Gull* self, s32 name, s32 map, Vec4* place, s32 yaw, s32 motion, s32 kind, GullFlock* flock, s32 number, Vec4* min,
                    Vec4* max) {
    self->mFlock = flock;
    self->mMin = *min;
    self->mMax = *max;
    GullSetUp(self, name, map, place, yaw, motion, kind, number);
    return 0;
}

static void GullUpdate(Gull* self) {
}

void* NewGull(s32 name, s32 map, Vec4* place, s32 yaw, s32 motion, s32 kind, GullFlock* flock, s32 number, Vec4* min, Vec4* max) {
    Gull* self = ActorNew(6, 0x2000, sizeof(Gull), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GullUpdate, (ActorFunc)GullEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GullInit(self, name, map, place, yaw, motion, kind, flock, number, min, max) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
