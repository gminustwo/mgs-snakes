#include "Engine/Actor.h"
#include "Engine/ViewClear.h"
#include "Game/Camera.h"
#include "Game/Map.h"
#include "Game/SceneParts.h"

/* A second picture in a part of the screen, seen from a place of its own. */

typedef struct SceneView {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Camera* mCamera;                /* 0x34 */
    Matrix mPose;                   /* 0x38  the camera looks along its -z */
    s32 mLeft, mTop;                /* 0x78 */
    s32 mRight, mBottom;            /* 0x80 */
} SceneView;
CHECK_SIZEOF(SceneView, 0x88);

enum { kSceneViewMove = 0x8000 };   /* a message: the value is the new pose */

extern s32 lbl_8057350C;            /* bit 0: the camera gets the flag 0x400 */

static void SceneViewUpdate(void* self) {
}

static void SceneViewEnd(void* actor) {
    SceneView* self = actor;

    if (self->mCamera != NULL) {
        self->mCamera->mIsOn = 0;
        ViewChange(1);
        fn_7F0259FC(self->mCamera);
    }
    ChannelSetOn(1, 0);
    ViewStop(1);
}

static s32 SceneViewInit(SceneView* self, s32 name, s32 left, s32 top, s32 right, s32 bottom) {
    Vec4 ahead = {0.0f, 0.0f, -1000.0f, 1.0f};
    Channel* channel;
    s32 flags;

    self->mName = name;
    self->mCamera = CameraNew(name, 1, 1, 0x80);
    self->mCamera->mEye = self->mPose.mRow[3];
    MatrixApply(&self->mPose, &ahead, &self->mCamera->mTarget);
    flags = kCameraEyeStays;
    if (lbl_8057350C & 1) {
        flags |= 0x400;
    }
    CameraSetKind(self->mCamera, 1, flags);
    CameraSetZoom(self->mCamera, 2.0f);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mIsOn = 1;
    ViewChange(1);
    self->mLeft = left;
    self->mTop = top;
    self->mRight = right;
    self->mBottom = bottom;
    channel = &gChannels[kChannelSecond];
    ChannelSetScreen(channel, left, top, right - left, bottom - top);
    SetCameraLookAt(channel, &lbl_7F493220, &lbl_7F493220, 2.0f);
    ViewGoOn(1);
    ViewChange(1);
    ChannelSetOn(1, 1);
    return 0;
}

static s32 SceneViewMessage(SceneView* self, s32 message, s32 value) {
    Vec4 ahead = {0.0f, 0.0f, -1000.0f, 1.0f};

    switch (message) {
    case 0:
        ViewGoOn(1);
        ViewChange(1);
        ChannelSetOn(1, 1);
        break;
    case 1:
        ViewStop(1);
        ChannelSetOn(1, 0);
        break;
    case kSceneViewMove:
        CameraSetZoom(self->mCamera, ViewCamera(0)->mZoom);
        self->mPose = *(Matrix*)value;
        self->mCamera->mEye = self->mPose.mRow[3];
        MatrixApply(&self->mPose, &ahead, &self->mCamera->mTarget);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneView(s32 name, const Matrix* pose, s32 left, s32 top, s32 right, s32 bottom) {
    SceneView* self = ActorNew(7, 0x2000, sizeof(SceneView), 0xFFF8);

    if (self != NULL) {
        ActorSetFuncs(self, SceneViewUpdate, SceneViewEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPose = *pose;
        if (SceneViewInit(self, name, left, top, right, bottom) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneViewMessage);
    }
    return self;
}
