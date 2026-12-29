#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Effects.h"
#include "Game/Jeep.h"
#include "Game/JeepSnake.h"
#include "Game/Status.h"

/* Snake in the jeep. What he does is in Game/JeepSnakeGun.c (fn_7F0B8A24). */

enum { kPartHead = 12, kStatusShown = 0x78000000 };     /* the second one a guess: the game shows something and he is to live */

static Vec4 sScale = {0.5f, 0.5f, 0.5f, 1.0f};
static Vec4 sSize = {150.0f, 400.0f, 150.0f, 0.0f};

static s32 sMakesTarget;            /* 805592C0  stays 0 */
static s32 sFreesTarget;            /* 805592C4  the same */
static JeepSnake* sSnake;           /* 805596B8  nobody reads it */

static void JeepSnakeUpdate(JeepSnake* self) {
    Control* control = &self->mControl;
    Angles turn = control->mRotation;
    s16* head;
    Vec4 moved;
    Vec4 at;

    control->mRotation = gNoAngles;
    fn_7F04291C(&self->mBody);
    control->mRotation = turn;
    self->mStepAt.x = self->mStepAt.x + self->mControl.mStep.x;
    self->mStepAt.z = self->mStepAt.z + self->mControl.mStep.z;
    self->mStepAt.y = self->mBody.mHeight - 503.0f;
    fn_7F023170(control);
    fn_7F09199C(&self->mBody.mObject->mMatrix, &sScale);
    fn_7F0B8A24(self);
    TransformSet(&self->mBody.mObject->mMatrix);
    fn_7F0429C4(&self->mBody);
    gSnakePosition = control->mPosition;
    head = gJeepChase.mSnakeHead;
    fn_7F091A80(&self->mBody.mObject->mParts[kPartHead].mMatrix.mRow[3], (Angles*)head);
    VecSubtract(&gJeepChase.mJeep->mPosition, &self->mJeepPlace, &moved);
    self->mJeepPlace = gJeepChase.mJeep->mPosition;
    ShortsToFloats(head, (f32*)&at);
    VecAdd(&at, &moved, &at);
    FloatsToShorts((f32*)&at, head);
    if ((s16)(s32)gState->mLife <= 0) {
        if (!(gGameStatus & kStatusShown)) {
            gState->mLife = 0;
            self->mIsDead = 1;
        } else {
            gState->mLife = 1;
        }
    }
    TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
    if (self->mSafeTime == 0) {
        self->mTarget.mFlags = 0x11;
        self->mBody.mObject->mFlags &= ~0x3000;
    } else {
        self->mTarget.mFlags &= ~0x11;
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mSafeTime--;
    }
    if (self->mIsHidden != 0) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else if (gGameStatus & kStatusShown) {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    LightsAt(&self->mControl.mPosition, &self->mLights[0], &self->mBody.mObject->mLights);
    LightsAt((Vec4*)&self->mGun.mObject->mMatrix.mRow[3], &self->mLights[1], &self->mGun.mObject->mLights);
    gSnakePosition = control->mPosition;
    gSnakeControl->mRotation = gSnakeControl->mTurn = control->mRotation;
    gState->mPlace[0] = control->mPosition.x;
    gState->mPlace[1] = control->mPosition.y;
    gState->mPlace[2] = control->mPosition.z;
    gSnakeControl->mPosition.y += 100.0f;
    gState->mFacing = 0;
    lbl_80580A90 = control->mPosition;
    gState->mFacing = self->mControl.mRotation.y & 0xFFF;
    gSnakeControl->mFlags |= 2;
    self->mMatrix = self->mBody.mObject->mMatrix;
    gJeepChase.mSnakeMatrix = self->mBody.mObject->mMatrix;
}

static void JeepSnakeHit(Target* attack, Target* target, void* data) {
    JeepSnake* self = data;

    if (!(target->mHit & 1)) {
        return;
    }
    if (!(attack->mKind & 0x800800000004801CULL)) {
        return;
    }
    self->mHitAt = gFrames;
}

static void JeepSnakeMakeTarget(JeepSnake* self) {
    Target* target;
    s32 life;

    if (sMakesTarget != 0) {
        life = gState->mLife;
        target = &self->mTarget;
        TargetInit(target, 0x11, gCurrentMap, 1, &sSize, &lbl_7F493220);
        TargetSetDamage(target, &self->mDamage, 1, life, 0, 0, &lbl_7F493220);
        TargetSetFunc(target, JeepSnakeHit, self);
        TargetAdd(target);
    }
}

static s32 JeepSnakeInit(JeepSnake* self, s32 name) {
    Control* control = &self->mControl;
    Body* body;
    Body* gun;

    if (fn_7F022FB4(control, name, gCurrentMap, 0) < 0) {
        return -1;
    }
    control->mPosition = self->mJeep->mPosition;
    control->mRotation = self->mJeep->mRotation;
    if (fn_7F091AC8()) {
        self->mAim.y = 0x800;
        self->mYawTo = 0x800;
    }
    fn_7F023F7C(control, 750, 450, 450);
    fn_7F024060(control, 1);
    body = &self->mBody;
    gun = &self->mGun;
    fn_7F04272C(body, 0xF7A622, 0x1000122);
    fn_7F042C2C(body, 1, 0x406CE3, 0x20000);
    fn_7F042B20(body, &self->mLights[0]);
    fn_7F042C94(body, 0, 0, 0, 0, 0);
    fn_7F04272C(gun, 0x34951F, 0x12);
    fn_7F042B20(gun, &self->mLights[1]);
    fn_7F023E5C(control, body);
    JeepSnakeMakeTarget(self);
    control->x40_ = 0;
    control->mFlags |= 1;
    gState->mFacing = 0;
    lbl_80580A90 = control->mPosition;
    self->mLife = gState->mLife;
    gJeepChase.mSnakeBody = body;
    if (gJeepChase.mJeep != NULL) {
        self->mJeepPlace = gJeepChase.mJeep->mPosition;
    }
    AimTargetsSetMode(1);
    AimTargetsSetRange(8000.0f);
    return 0;
}

static void JeepSnakeEnd(JeepSnake* self) {
    if (sFreesTarget != 0) {
        TargetEnd(&self->mTarget);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mGun);
    fn_7F042AAC(&self->mBody);
    fn_7F0B8B20();
    sSnake = NULL;
}

void* fn_7F09C990(Control* jeep, Matrix* matrix) {
    JeepSnake* self = ActorNew(8, 0x2000, sizeof(JeepSnake), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JeepSnakeUpdate, (ActorFunc)JeepSnakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mJeep = jeep;
        self->mJeepMatrix = matrix;
        if (JeepSnakeInit(self, 0x6891CA) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sSnake = self;
        fn_7F0B8AE4(&self->mTarget, &self->mIsHidden, &self->mIsHurt, &self->mIsDead, 0.5f);
    }
    return self;
}
