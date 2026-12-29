#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/VectorWork.h"
#include "Engine/View.h"
#include "Game/Monitor.h"
#include "Game/Scene.h"
#include "Game/SceneCamera.h"

typedef struct SceneCameraActor {
    Actor mActor;                   /* 0x00 */
    Camera* mCamera;                /* 0x30 */
    u8 mByScript;                   /* 0x34  the script allowed it: with the left stick, no zoom */
    s32 x38_;                       /* 0x38 */
    s32 mMostX, mMostY;             /* 0x3C  how far it can be turned, 4096 is a full turn */
    s32 x44_, x48_;                 /* 0x44 */
    Angles mTurn;                   /* 0x4C  by the player */
    s32 x54_, x58_;                 /* 0x54 */
    u8 mIsOn;                       /* 0x5C */
} SceneCameraActor;
CHECK_SIZEOF(SceneCameraActor, 0x60);

extern s32 lbl_8057350C;            /* bit 0: the camera's flag 0x400 */
static SceneCameraActor* sSceneCamera;      /* 80574700  NULL: none */

#define kPi 3.1415937f              /* the game's own, a little off */

/* three functions of the script */
void SceneCameraOff(void) {
    if (sSceneCamera != NULL) {
        sSceneCamera->mIsOn = 0;
    }
}

void SceneCameraOn(void) {
    if (sSceneCamera != NULL) {
        sSceneCamera->mIsOn = 1;
    }
}

void SceneCameraFree(void) {
    if (sSceneCamera != NULL) {
        sSceneCamera->mMostX = 100;
        sSceneCamera->mMostY = 100;
        sSceneCamera->mByScript = 1;
    }
}

Camera* SceneCamera(void) {
    if (sSceneCamera != NULL) {
        return sSceneCamera->mCamera;
    }
    return NULL;
}

void SceneCameraLook(Camera* camera, Matrix* view, Angles turn) {
    Matrix matrix;
    Matrix inverse;
    Vec4 way;
    Vec4 target;
    Vec4 at;

    PSVEC4Subtract(&camera->mTarget, &camera->mEye, &way);
    MatrixLookAt(view, &camera->mEye, &camera->mTarget);
    if (camera->mDistance > 0) {
        MatrixInvert(view, &inverse);
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        at.x = at.y = 0.0f;
        at.z = -camera->mDistance;
        at.w = 1.0f;
        gVuMatrix2 = matrix;
        gVuMatrix = inverse;
        gVuVec = at;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec);
        target = gVuVec;
        PSVEC4Subtract(&target, &camera->mEye, &way);
        MatrixLookAt(view, &camera->mEye, &target);
    }
    camera->mAngles.z = -camera->mAngles.z;
    MatrixInvert(view, &matrix);
    fn_7F1146F0((f32(*)[4])&matrix, (f32(*)[4])&matrix, 2.0f * kPi * camera->mAngles.z / 4096.0);
    MatrixInvert(&matrix, view);
}

#define PRESSURE(n) (GvPads[0].mPressures[n] / 200.0f)

/* The buttons for up, down, left and right, and the numbers of their pressures. */
static void SceneCameraTurn(SceneCameraActor* self, u32 up, u32 down, u32 left, u32 right, s32 upPressure, s32 downPressure, s32 leftPressure,
                            s32 rightPressure) {
    if (GvPads[0].mButtons & up) {
        self->mTurn.x = self->mTurn.x + 10.0f * PRESSURE(upPressure);
        if (self->mTurn.x > self->mMostX) {
            self->mTurn.x = self->mMostX;
        }
    } else if (GvPads[0].mButtons & down) {
        self->mTurn.x = self->mTurn.x - 10.0f * PRESSURE(downPressure);
        if (self->mTurn.x < -self->mMostX) {
            self->mTurn.x = -self->mMostX;
        }
    }
    if (GvPads[0].mButtons & left) {
        self->mTurn.y = self->mTurn.y + 10.0f * PRESSURE(leftPressure);
        if (self->mTurn.y > self->mMostY) {
            self->mTurn.y = self->mMostY;
        }
    } else if (GvPads[0].mButtons & right) {
        self->mTurn.y = self->mTurn.y - 10.0f * PRESSURE(rightPressure);
        if (self->mTurn.y < -self->mMostY) {
            self->mTurn.y = -self->mMostY;
        }
    }
}

static void SceneCameraTake(SceneCameraActor* self, MonitorView* from) {
    self->mCamera->mEye = from->mEye;
    self->mCamera->mTarget = from->mTarget;
    self->mCamera->mZoom = from->mZoom;
    self->mCamera->mAngles.z = 4096.0f * from->mRoll / (2.0f * kPi);
}

static void SceneCameraUpdate(SceneCameraActor* self) {
    Matrix view;
    Angles turn;
    MonitorView* from;
    f32 zoom = 0.0f;

    if (gMonitorIsRunning) {
        from = MonitorGetView();
    } else {
        from = (MonitorView*)fn_7F198680(0);
    }
    if (from == NULL) {
        return;
    }
    SceneCameraTake(self, from);
    if (self->mIsOn) {
        if (self->mByScript) {
            SceneCameraTurn(self, kPadUp, kPadDown, kPadLeft, kPadRight, 2, 3, 1, 0);
            turn.x = self->mTurn.x;
            turn.y = self->mTurn.y;
        } else if (!gMonitorIsRunning) {
            if (GvPads[0].mButtons & kPadR2) {
                zoom = GvPads[0].mPressures[11] / 255.0f;
                self->mCamera->mZoom *= 1.0f + zoom;
            } else {
                self->x44_ = self->x48_ = 0;
                self->mTurn.x = 0;
                self->mTurn.y = 0;
            }
            SceneCameraTurn(self, kPadRightStickUp, kPadRightStickDown, kPadRightStickLeft, kPadRightStickRight, 14, 15, 13, 12);
            turn.x = self->mTurn.x * zoom;
            turn.y = self->mTurn.y * zoom;
        } else {
            self->mTurn.x = 0;
            self->mTurn.y = 0;
            zoom = MonitorZoom();
            self->mCamera->mZoom *= 1.0f + zoom;
            MonitorGetAngles(&self->mTurn);
            turn.x = self->mTurn.x;
            turn.y = self->mTurn.y;
        }
    } else {
        turn.x = 0;
        turn.y = 0;
    }
    SceneCameraLook(self->mCamera, &view, turn);
    ViewSetup(gChannels, &view, self->mCamera->mZoom);
    fn_7F026B44(0);
}

static void SceneCameraEnd(SceneCameraActor* self) {
    if (self->mCamera != NULL) {
        self->mCamera->mIsOn = 0;
        ViewChange(0);
        fn_7F0259FC(self->mCamera);
    }
    sSceneCamera = NULL;
}

static s32 SceneCameraInit(SceneCameraActor* self, s32 r4, s32 name, s32 r6) {
    s32 flags;

    self->mCamera = CameraNew(name, 0, 1, 0x80);
    self->mTurn = gNoAngles;
    self->mByScript = 0;
    self->mMostX = 75;
    self->mMostY = 60;
    self->mIsOn = 1;
    flags = kCameraEyeStays;
    if (lbl_8057350C & 1) {
        flags |= 0x400;
    }
    CameraSetKind(self->mCamera, 1, flags);
    CameraSetZoom(self->mCamera, 2.0f);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mIsOn = 1;
    ViewChange(0);
    return 0;
}

static s32 SceneCameraMessage(void* actor, s32 message, s32 value) {
    return ActorDefaultMessage(actor, message, value);
}

void* NewSceneCamera(s32 r3, s32 name, s32 r5) {
    SceneCameraActor* self = ActorNew(7, 0x2000, sizeof(SceneCameraActor), 0xFFF8);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneCameraUpdate, (ActorFunc)SceneCameraEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneCameraInit(self, r3, name, r5) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sSceneCamera = self;
        ActorSetMessage(self, SceneCameraMessage);
    }
    return self;
}
