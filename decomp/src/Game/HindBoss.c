#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/HindBoss.h"
#include "Game/HudFlags.h"
#include "Game/Raven.h"
#include "Game/Tank.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"

/* A frame of the Hind of the fight on the roof. It flies farther away than the stage reaches: where it leaves the stage's box it is
   drawn on the box's side, on the line to the camera, and as much smaller as that is nearer. */

#define PI 3.14159265f

/* Whole millimeters. */
typedef struct HindLine {
    s32 mFrom[3];                   /* 0x00 */
    s32 mWay[3];                    /* 0x0C */
} HindLine;
CHECK_SIZEOF(HindLine, 0x18);

/* The pad's flags while the camera shows a missile. */
#define kPadShut (kPadOff | kPadOffByScript | kPadOffInPause)


f32 gHindLight = 2.0f;
static s32 sVolumeLeast = 30, sVolumeMost = 99;
static s32 sVolumeNear = 20000, sVolumeFar = 64000;
static Vec4 sEndPlace = {0.0f, 0.0f, -5000.0f, 0.0f};

static void HindBossAngles(HindBoss* self) {
    s32 i;

    for (i = 0; i < 49; i++) {
        self->mTurnsInRadians[i].x = 2.0f * (PI * self->mTurns[i].x) / 4096.0f;
        self->mTurnsInRadians[i].y = 2.0f * (PI * self->mTurns[i].y) / 4096.0f;
        self->mTurnsInRadians[i].z = 2.0f * (PI * self->mTurns[i].z) / 4096.0f;
    }
}

static void HindLineMake(HindLine* line, Vec4* from, Vec4* to) {
    line->mFrom[0] = from->x;
    line->mFrom[1] = from->y;
    line->mFrom[2] = from->z;
    line->mWay[0] = to->x - from->x;
    line->mWay[1] = to->y - from->y;
    line->mWay[2] = to->z - from->z;
}

/* Far away, and without a w, if they never meet. */
static Vec4 HindLineMeets(HindLine* line, HindPlane* plane) {
    Vec4 at;
    s32 slope, along;

    slope = plane->a * line->mWay[0] + plane->b * line->mWay[1] + plane->c * line->mWay[2];
    if (slope == 0) {
        at.x = at.y = at.z = 2147483648.0f;
        return at;
    }
    along = ((-plane->a * line->mFrom[0] - plane->b * line->mFrom[1] - plane->c * line->mFrom[2] - plane->d) << 12) / slope;
    at.x = line->mFrom[0] + (line->mWay[0] * along >> 12);
    at.y = line->mFrom[1] + (line->mWay[1] * along >> 12);
    at.z = line->mFrom[2] + (line->mWay[2] * along >> 12);
    at.w = 1.0f;
    return at;
}

/* by: 4096 is 1 */
void HindMatrixStretch(Matrix* matrix, Vec4* by) {
    matrix->mRow[0].x *= by->x / 4096.0f;
    matrix->mRow[1].x *= by->x / 4096.0f;
    matrix->mRow[2].x *= by->x / 4096.0f;
    matrix->mRow[0].y *= by->y / 4096.0f;
    matrix->mRow[1].y *= by->y / 4096.0f;
    matrix->mRow[2].y *= by->y / 4096.0f;
    matrix->mRow[0].z *= by->z / 4096.0f;
    matrix->mRow[1].z *= by->z / 4096.0f;
    matrix->mRow[2].z *= by->z / 4096.0f;
}

void fn_7F078D5C(Matrix* matrix, f32 scale) {
    PSVECScale(&matrix->mRow[0], &matrix->mRow[0], scale);
    PSVECScale(&matrix->mRow[1], &matrix->mRow[1], scale);
    PSVECScale(&matrix->mRow[2], &matrix->mRow[2], scale);
}

static void HindPlaceMissile(HindBoss* self) {
    HindLine line;
    Vec way;
    HindPlane* plane = NULL;
    Vec4* eye;
    f32 distance;

    HindLineMake(&line, &gSnakePosition, &self->mMissileFrom);
    if (self->mMissileFrom.x < -self->mRoom) {
        plane = &self->mPlanes[0];
    } else if (self->mMissileFrom.x > self->mRoom) {
        plane = &self->mPlanes[1];
    }
    if (self->mMissileFrom.z < -self->mRoom) {
        plane = &self->mPlanes[2];
    } else if (self->mMissileFrom.z > self->mRoom) {
        plane = &self->mPlanes[3];
    }
    if (plane == NULL) {
        self->mMissilePlace = self->mMissileFrom;
        self->mMissileScale = 1.0f;
    } else {
        eye = &ViewCamera(0)->mEye;
        PSVECSubtract(&self->mMissileFrom, eye, &way);
        distance = PSVECMag(&way);
        self->mMissilePlace = HindLineMeets(&line, plane);
        PSVECSubtract(&self->mMissilePlace, eye, &way);
        self->mMissileScale = PSVECMag(&way);
        if (distance) {
            self->mMissileScale /= distance;
        }
        fn_7F078D5C(&self->mMissile.mObject->mMatrix, self->mMissileScale);
    }
}

enum { kHindGoesSilent, kHindSpeaks, kHindLeaves };

static s32 HindBossMessages(HindBoss* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0x29C504:
            return kHindGoesSilent;
        case 0xF14E2C:
            return kHindSpeaks;
        case 0x6BF02A:
            ActorEnd(self);
            return kHindLeaves;
        }
        message++;
    }
    return -1;
}

void HindBossUpdate(HindBoss* self) {
    Matrix matrix;
    HindLine line;
    Vec4 from;
    Vec4 at;
    Vec4 step;
    s32 distance;
    HindPlane* plane;
    f32 scale;
    s32 i;

    self->mBody.mObject->mFlags &= ~0x3000;
    if (self->xc0c_ < 4) {
        self->xc0c_++;
    } else if (gPlayStopWait != 0 && self->mPlayIsOver == 0) {
        GameStatusClear(0x20000000);
        gPads[0].mFlags &= ~kPadShut;
        self->mPlayIsOver = 1;
    }
    if (self->mPlayIsOver == 1 && self->xb80_ != NULL) {
        ActorEndIfAlive(self->xb80_);
        self->xb80_ = NULL;
    }
    switch (HindBossMessages(self)) {
    case kHindGoesSilent:
        self->mIsSilent = 1;
        break;
    case kHindSpeaks:
        self->mIsSilent = 0;
        break;
    case kHindLeaves:
        self->xbf4_ = 1;
        goto done;
    }
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLights[0], &self->mBody.mObject->mLights);

    if (self->mEngineSound != 0) {
        s32 level;
        u8 volume = VolumeByDistance(&self->mControl.mPosition, sVolumeLeast, sVolumeMost, sVolumeNear, sVolumeFar);

        level = fn_80052050((u8)(s32)(volume * (1.0f - (f32)self->mLife / self->mLifeMost)));
        fn_800506B8(self->mEngineSound, level, 2);
        fn_800510DC(self->mEngineSound, &self->mControl.mPosition);
    } else {
        self->mEngineSound = fn_80050158(fn_8004F994(0x81A, 0, 0, 0, 0), 0, &self->mControl.mPosition, 2, 0, 0);
    }
    if (self->mRotorSound != 0) {
        fn_800506B8(self->mRotorSound,
                    fn_80052050(VolumeByDistance(&self->mControl.mPosition, sVolumeLeast, sVolumeMost, sVolumeNear, sVolumeFar)), 2);
        fn_800510DC(self->mRotorSound, &self->mControl.mPosition);
    } else {
        self->mRotorSound = fn_80050158(fn_8004F994(0x815, 0, 0, 0, 0), 0, &self->mControl.mPosition, 2, 0, 0);
    }

    for (i = 0; i < 16; i++) {
        f32 bright = ((f32*)self->mLights[0].mColors)[i];

        bright *= gHindLight;
        if (bright > 255.0f) {
            bright = 255.0f;
        }
        ((f32*)self->mLights[0].mColors)[i] = bright;
    }
    self->mPartBodies[0].mObject->mParent = &self->mBody.mObject->mParts[7].mMatrix;
    fn_7F0427FC(&self->mPartBodies[0]);
    self->mLights[1].mPlaces = self->mLights[0].mPlaces;
    self->mLights[1].mColorRows = self->mLights[0].mColorRows;
    self->mPartBodies[1].mObject->mParent = &self->mBody.mObject->mParts[8].mMatrix;
    fn_7F0427FC(&self->mPartBodies[1]);
    self->mLights[2].mPlaces = self->mLights[0].mPlaces;
    self->mLights[2].mColorRows = self->mLights[0].mColorRows;

    switch (self->mMissileShown) {
    case 0:
        self->mMissile.mObject->mFlags |= 0x3000;
        break;
    case 1:
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags &= ~0x3000;
        TransformMake(&self->mMissilePlace, &self->mMissileTurn);
        fn_7F0427FC(&self->mMissile);
        self->mMissile.mObject->mLight->mPower[0] = 128.0f;
        self->mMissile.mObject->mLight->mPower[1] = 128.0f;
        self->mMissile.mObject->mLight->mPower[2] = 128.0f;
        HindPlaceMissile(self);
        break;
    case 2:
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags |= 0x3000;
        HindPlaceMissile(self);
        break;
    case 3:
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mPartBodies[1].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags &= ~0x3000;
        TransformMake(&self->mMissilePlace, &self->mMissileTurn);
        fn_7F0427FC(&self->mMissile);
        self->mMissile.mObject->mLight->mPower[0] = 128.0f;
        self->mMissile.mObject->mLight->mPower[1] = 128.0f;
        self->mMissile.mObject->mLight->mPower[2] = 128.0f;
        HindPlaceMissile(self);
        break;
    case 4:
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mPartBodies[1].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags |= 0x3000;
        break;
    }

    switch (self->mMissileView) {
    case 0:
        if (self->mViewBefore != self->mMissileView) {
            GameStatusClear(0x20000000);
            gPads[0].mFlags &= ~kPadShut;
        }
    case 999:
        self->mCamera->mIsOn = 0;
        break;
    case 11:
        GameStatusSet(0x20000000);
        gPads[0].mFlags |= kPadShut;
        HindPlaceMissile(self);
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags &= ~0x3000;
        TransformMake(&self->mMissilePlace, &self->mMissileTurn);
        fn_7F0427FC(&self->mMissile);
        LightsAt(&self->mMissilePlace, &self->mMissileLight, &self->mMissile.mObject->mLights);
        self->mCamera->mEye.x = -14598.0f;
        self->mCamera->mEye.y = 17975.0f;
        self->mCamera->mEye.z = 300.0f;
        self->mCamera->mTarget.x = -6935.0f;
        self->mCamera->mTarget.y = 19318.0f;
        self->mCamera->mTarget.z = -1365.0f;
        self->mCamera->mIsOn = 1;
        break;
    case 12:
        GameStatusSet(0x20000000);
        gPads[0].mFlags |= kPadShut;
        HindPlaceMissile(self);
        self->mPartBodies[0].mObject->mFlags |= 0x3000;
        self->mPartBodies[1].mObject->mFlags |= 0x3000;
        self->mMissile.mObject->mFlags &= ~0x3000;
        TransformMake(&self->mMissilePlace, &self->mMissileTurn);
        fn_7F0427FC(&self->mMissile);
        LightsAt(&self->mMissilePlace, &self->mMissileLight, &self->mMissile.mObject->mLights);
        self->mCamera->mEye.x = -14598.0f;
        self->mCamera->mEye.y = 17975.0f;
        self->mCamera->mEye.z = 2311.0f;
        self->mCamera->mTarget.x = -6935.0f;
        self->mCamera->mTarget.y = 19318.0f;
        self->mCamera->mTarget.z = -1365.0f;
        self->mCamera->mIsOn = 1;
        break;
    }
    if (self->mViewBefore != self->mMissileView) {
        fn_7F026B44(self->mCamera->mView);
        ViewChange(self->mCamera->mView);
    }
    self->mViewBefore = self->mMissileView;

    if (--self->x70c_ < 0) {
        self->x70c_ = 0;
    }
    if (self->x710_ > 0) {
        self->x710_--;
        if (self->x710_ == 0) {
            self->mTargets[0].mFlags |= 0x200;
            self->mTargets[1].mFlags |= 0x200;
            self->mTargets[2].mFlags |= 0x200;
            if (self->mLife <= 0 && self->mEnding == kHindFights) {
                self->mEnding = kHindIsBeaten;
                self->mMode = 0;
                self->mStep = 0;
            }
        }
    }
    switch (self->x6b8_) {
    case 2:
        fn_7F08F990(self);
        break;
    case 3:
        HindBossFly(self);
        break;
    }

    /* where it is drawn */
    if (!(gMissilesFly & 1)) {
        self->mEye = ViewCamera(0)->mEye;
    }
    from.x = self->mEye.x;
    from.y = self->mEye.y;
    from.z = self->mEye.z;
    at = self->mPlace;
    HindLineMake(&line, &from, &at);
    plane = NULL;
    if (at.x < -self->mRoom) {
        plane = &self->mPlanes[0];
        at = HindLineMeets(&line, plane);
    } else if (at.x > self->mRoom) {
        plane = &self->mPlanes[1];
        at = HindLineMeets(&line, plane);
    }
    HindLineMake(&line, &from, &at);
    if (at.z < -self->mRoom) {
        plane = &self->mPlanes[2];
        at = HindLineMeets(&line, plane);
    } else if (at.z > self->mRoom) {
        plane = &self->mPlanes[3];
        at = HindLineMeets(&line, plane);
    }
    from.x = (self->mPlace.x - self->mEye.x) / 8.0f;    /* here and below: the way */
    from.y = (self->mPlace.y - self->mEye.y) / 8.0f;
    from.z = (self->mPlace.z - self->mEye.z) / 8.0f;
    distance = 8.0f * SqrtAbs(from.x * from.x + from.y * from.y + from.z * from.z);
    if (plane == NULL) {
        self->mIsOutside = 0;
        self->mMiddle.x = self->mPlace.x;
        self->mMiddle.y = self->mPlace.y;
        self->mMiddle.z = self->mPlace.z;
        self->mScale = 1.0f;
    } else {
        s32 near;

        self->mIsOutside = 1;
        at = HindLineMeets(&line, plane);
        self->mMiddle.x = at.x;
        self->mMiddle.y = at.y;
        self->mMiddle.z = at.z;
        from.x = at.x - self->mEye.x;
        from.y = at.y - self->mEye.y;
        from.z = at.z - self->mEye.z;
        near = SqrtAbs(from.x * from.x + from.y * from.y + from.z * from.z);
        if (distance == 0) {
            distance = near << 12;
        } else {
            distance = (near << 12) / distance;
        }
        from.x = distance;
        from.y = distance;
        from.z = distance;
        scale = distance / 4096.0f;
        fn_7F078D5C(&self->mBody.mObject->mMatrix, scale);
        self->mScale = scale;
    }
    self->mControl.mPosition = at;

    {
        Vec4 middle = {0.0f, -1250.0f, -2000.0f, 1.0f};
        Vec4 end = sEndPlace;
        Vec4 size;

        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        step = middle;
        PSVECScale(&step, &step, self->mScale);
        PSVECScale(&end, &end, self->mScale);
        middle = step;
        TransformMove(&step);
        TransformGet2(&matrix);
        TargetSetMatrix(&self->mTargets[0], &matrix, gCurrentMap);
        PSVECScale(&kHindSize, &size, self->mScale);
        TargetSetSize(&self->mTargets[0], &size);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        VecAdd(&middle, &end, &step);
        TransformMove(&step);
        TransformGet2(&matrix);
        TargetSetMatrix(&self->mTargets[1], &matrix, gCurrentMap);
        TargetSetSize(&self->mTargets[1], &size);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        VecSubtract(&middle, &end, &step);
        TransformMove(&step);
        TransformGet2(&matrix);
        TargetSetMatrix(&self->mTargets[2], &matrix, gCurrentMap);
        TargetSetSize(&self->mTargets[2], &size);
    }
    if (self->x6b8_ == 2) {
        self->mTargets[0].mFlags &= ~0x200;
        self->mTargets[1].mFlags &= ~0x200;
        self->mTargets[2].mFlags &= ~0x200;
    }

    HindBossShoot(self);
    if (self->x1574_ == 0) {
        self->x1578_++;
    } else {
        self->x1578_ = 0;
    }
    if (self->x6b8_ != 2 && self->x1578_ >= 800) {
        self->x1578_ = 0;
        switch (RandomUnsigned(2)) {
        case 0:
            HindBossSpeak(self, 2);
            break;
        case 1:
            HindBossSpeak(self, 3);
            break;
        }
    }

    /* darker the farther away and the lower it is */
    {
        s32 far = distance;
        s32 below;
        s32 light;

        if (far > 60000) {
            far = 60000;
        }
        below = 0;
        if (self->mControl.mPosition.y < 0.0f) {
            f32 depth = 256.0f * self->mControl.mPosition.y / 32768.0f;

            below = depth < 0.0f ? -depth : depth;
        }
        light = (128 - far * 128 / 180000 - below) / 2;
        if (light < 0) {
            light = 0;
        }
        self->mBody.mObject->mLight->mPower[0] = light;
        self->mBody.mObject->mLight->mPower[1] = light;
        self->mBody.mObject->mLight->mPower[2] = light * 2;
    }
    self->mIsFirst = 0;
done:
    self->mWasHit = 0;
    self->mMark.mAngle = self->mControl.mRotation.y;
    HindBossAngles(self);
}

void HindBossEnd(HindBoss* self) {
    fn_7F24E030(0);
    RadarRemove(&self->mMark);
    fn_7F27E1C0(&self->mLifeBar);
    HudFlagsClear(0x3F);
    GameStatusClear(0x20000000);
    gPads[0].mFlags &= ~kPadShut;
    if (self->mScriptEnd >= 0 && self->mPlayIsOver != 1 && self->mEndsItself == 1) {
        ScriptCall(self->mScriptEnd, NULL);
    }
    if (self->xb84_ != NULL) {
        ActorEndIfAlive(self->xb84_);
        self->xb84_ = NULL;
    }
    if (self->xb80_ != NULL) {
        ActorEndIfAlive(self->xb80_);
        self->xb80_ = NULL;
    }
    if (self->mGunSound != 0) {
        fn_80051688(self->mGunSound, 7, 0, 0);
        self->mGunSound = 0;
    }
    if (self->mEngineSound != 0) {
        fn_80051688(self->mEngineSound, 7, 0, 0);
        self->mGunSound = 0;            /* the game's mistake, twice: it means the sound it has stopped */
    }
    if (self->mRotorSound != 0) {
        fn_80051688(self->mRotorSound, 7, 0, 0);
        self->mGunSound = 0;
    }
    fn_80051688(self->mVoice, 2, 0, 0);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mPartBodies[0]);
    fn_7F042AAC(&self->mPartBodies[1]);
    fn_7F042AAC(&self->mMissile);
    TargetEnd(&self->mTargets[0]);
    TargetEnd(&self->mTargets[1]);
    TargetEnd(&self->mTargets[2]);
}
