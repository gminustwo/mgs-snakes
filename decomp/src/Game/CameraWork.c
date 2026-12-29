#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/ViewClear.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The actor of all cameras: chooses for each view the camera it shows, goes there, and sets the channel. */

#define PI 3.1415937f                       /* the game's */
#define kPhaseEnd (1000000.0f * PI)
#define kAngleToRadians (2.0f * PI / 4096.0f)

enum { kLists = 9, kMaxCameras = 32 };

/* Camera.mFlags, as far as they are used here only */
enum {
    kCameraTurnsPad = 0x200,                /* up on the stick is away from it */
    kCameraKeepsPad = 0x400,                /* up stays what it was */
    kCameraNotShifted = 0x4000000,
    kCameraHasBounds = 0x1000000,
    kCameraMovesInPause = 0x10000000,
    kCameraHasPose = 0x20000000             /* the angles are set already */
};

/* CameraView.mFlags */
enum { kViewComesBack = 0x1000, kViewSteady = 0x4000, kViewNew = 0x8000 };

static Camera* sCameras[kMaxCameras];       /* 80557618 */
static s32 sCameraCount;                    /* 80557698 */
static s32 lbl_80557614;                    /* set to 0, never read here */

f32 lbl_7F470418[4];                        /* set to 0, never read here, as is the next one */
static f32 lbl_7F470428[4];
static s32 sPadOrigins[2];                  /* 7F470438  what up on the stick was for each view's last camera of a high priority */
static f32 sFirstPhase[2];                  /* 7F470440  of the shaking */
static f32 sSecondPhase[2];                 /* 7F470448 */
static f32 sSecondMost = 64.0f;             /* 7F470450 */
static f32 sPhaseStep = 0.0351016037f;        /* 7F470454 */
static Vec4 sNoEye = {0.0f, 0.0f, 0.0f, 0.0f};      /* 7F470458 */
static Vec4 sNoTarget = {0.0f, 0.0f, 1.0f, 0.0f};   /* 7F470468 */

extern s32 sFollowedInstead[2];             /* 7F4709E8 */

static void CameraApply(s32 index, Camera* now, Camera* camera, Camera* shown, CameraLookFunc look);
static void CameraPadOrigin(Camera* camera);

void CameraRemember(Camera* camera) {
    sCameras[sCameraCount] = camera;
    sCameraCount++;
}

void CameraForget(u32 name) {
    Camera** at = sCameras;
    s32 i, count;

    for (i = 0; i < sCameraCount; i++) {
        Camera* camera = *at;

        if (camera->mName == name) {
            camera->mFlags |= kCameraIsGone;
            break;
        }
        at++;
    }
    count = sCameraCount;
    if (i != count) {
        for (; i < count - 1; i++) {
            at[0] = at[1];
            at++;
        }
        if (count > 0) {
            sCameraCount--;
        }
    }
}

Camera* fn_7F024B28(s32 name, s32 view) {
    s32 count = sCameraCount;
    Camera** at = sCameras;

    while (--count >= 0) {
        Camera* camera = *at++;

        if ((u32)camera->mName == name && camera->mView == view) {
            return camera;
        }
    }
    return NULL;
}

Camera* CameraFind(s32 name) {
    s32 count = sCameraCount;
    Camera** at = sCameras;

    while (--count >= 0) {
        Camera* camera = *at++;

        if ((u32)camera->mName == name) {
            return camera;
        }
    }
    return NULL;
}

/* The first that is on, NULL: none */
static Camera* ViewFirstCamera(CameraView* view) {
    Camera* list = view->mLists;
    Camera* camera;
    s32 isFound = 0;
    s32 i;

    for (i = 0; i < kLists; i++) {
        camera = list;
        do {
            camera = camera->x30_;
            if (camera == NULL) {
                goto next;
            }
        } while (camera->mIsOn == 0);
        isFound = 1;
    next:
        if (isFound) {
            break;
        }
        list++;
    }
    return camera;
}

/* Which camera the view shows now, and how it gets there. held: the frames left of CameraHold's */
static Camera* ViewChoose(CameraView* view, s32* held) {
    Camera* camera;
    Camera* before;

    if (*held > 0) {
        (*held)--;
    }
    if (gCameraHolder != NULL && *held == 0) {
        ActorEndNowIfAlive(gCameraHolder);
        gCameraHolder = NULL;
        view->mFlags |= kViewChanges;
    }
    if (view->mFlags & kViewChanges) {
        before = view->mCamera;
        camera = ViewFirstCamera(view);
        if (camera != NULL) {
            view->mFlags &= ~kViewChanges;
            if (camera == view->mCamera && camera->mPriority == 2) {
                return camera;
            }
            view->mFlags |= kViewBlends;
            if (view->mFlags & kViewComesBack) {
                view->mNow = *camera;
                view->mFlags &= ~kViewComesBack;
                view->mBlend = BlendCut;
                return camera;
            }
            if (camera->mPriority == 2) {
                if (before->mFlags & kCameraEyeBounds) {
                    view->mNow.mEyeMin = before->mEyeMin;
                    view->mNow.mEyeMax = before->mEyeMax;
                    view->mNow.mFlags |= kCameraEyeBounds;
                } else {
                    view->mNow.mFlags &= ~kCameraEyeBounds;
                }
                if (before->mFlags & kCameraTargetBounds) {
                    view->mNow.mTargetMin = before->mTargetMin;
                    view->mNow.mTargetMax = before->mTargetMax;
                    view->mNow.mFlags |= kCameraTargetBounds;
                } else {
                    view->mNow.mFlags &= ~kCameraTargetBounds;
                }
            }
            /* the new one's way in, or the old one's way out */
            if (view->mNow.mPriority == camera->mPriority) {
                if (view->mNow.mStarted > camera->mStarted) {
                    view->mBlend = (CameraBlendFunc)camera->mBlendIn;
                    view->mBlendFrames = camera->mFramesIn;
                } else if (view->mNow.mBlendTarget != NULL) {
                    view->mBlend = (CameraBlendFunc)view->mNow.mBlendTarget;
                    view->mBlendFrames = view->mNow.mFramesTarget;
                } else {
                    view->mBlend = (CameraBlendFunc)camera->mBlendIn;
                    view->mBlendFrames = camera->mFramesIn;
                }
            } else if (view->mNow.mPriority > camera->mPriority) {
                view->mBlend = (CameraBlendFunc)camera->mBlendIn;
                view->mBlendFrames = camera->mFramesIn;
            } else if (view->mNow.mBlendTarget != NULL) {
                view->mBlend = (CameraBlendFunc)view->mNow.mBlendTarget;
                view->mBlendFrames = view->mNow.mFramesTarget;
            } else {
                view->mBlend = (CameraBlendFunc)camera->mBlendIn;
                view->mBlendFrames = camera->mFramesIn;
            }
            view->mNow.mPriority = camera->mPriority;
            view->mNow.mStarted = camera->mStarted;
            view->mNow.mBlendIn = camera->mBlendIn;
            view->mNow.mFramesIn = camera->mFramesIn;
            view->mNow.mBlendTarget = camera->mBlendTarget;
            view->mNow.mFramesTarget = camera->mFramesTarget;
        }
    } else {
        camera = view->mCamera;
    }
    return camera;
}

/* mNow follows the view's camera. */
static void ViewMove(CameraView* view) {
    Camera* now = &view->mNow;
    Camera* camera = view->mCamera;
    s32 roll;

    if (view->mFlags & kViewBlends) {
        view->mBlend(view, now, camera);
    } else if (camera != NULL) {
        if (view->mFlags & kViewCuts) {
            now->mEye = camera->mEye;
            now->mTarget = camera->mTarget;
            now->mZoom = camera->mZoom;
            view->mFlags &= ~kViewCuts;
        } else {
            EaseFAllBy4(&now->mEye, &camera->mEye, 3);
            EaseFAllBy4(&now->mTarget, &camera->mTarget, 3);
            now->mZoom = EaseFBy4(now->mZoom, camera->mZoom);
        }
        now->mAngles = camera->mAngles;
        now->mDistance = camera->mDistance;
        now->mPriority = camera->mPriority;
    }
    if (camera->mFlags & kCameraHasBounds) {
        if (camera->mFlags & kCameraEyeBounds) {
            VecClamp(&now->mEye, &camera->mEyeMin, &camera->mEyeMax);
        }
        if (camera->mFlags & kCameraTargetBounds) {
            VecClamp(&now->mTarget, &camera->mTargetMin, &camera->mTargetMax);
        }
    }
    roll = now->mAngles.z & 0xFFF;
    if (roll > 0x800) {
        roll -= 0x1000;
    }
    now->mEye.w = kAngleToRadians * roll;
    if (!(now->mFlags & kCameraHasPose)) {
        CameraGetPose(now, &now->mTarget, &now->mAngles, &now->mDistance);
    }
    now->mFlags &= ~kCameraHasPose;
}

static void CameraWorkUpdate(CameraWork* self) {
    Camera* now;
    CameraView* view;
    s32 i;
    Camera* camera;
    s32* held;

    held = gCameraHeld;
    view = self->mViews;
    for (i = 0; i < 2; i++, view++, held++) {
        if (view->mFlags & kViewStopped || gChannels[i].mFlags == 0) {
            continue;
        }
        now = &view->mNow;
        camera = ViewChoose(view, held);
        if (camera == NULL) {
            SetCameraLookAt(&gChannels[i], &sNoEye, &sNoTarget, 0.0f);
        }
        if (camera == NULL) {
            continue;
        }
        if (i == 0) {
            if (camera->mPriority == 0) {
                if (!GameStatus(0x40) && lbl_7F4934CC == 0) {
                    lbl_7F4934CC = 1;
                }
                GameStatusSet(0x40);
            } else {
                if (GameStatus(0x40) && lbl_7F4934CC == 0) {
                    lbl_7F4934CC = 1;
                }
                GameStatusClear(0x40);
            }
        }
        view->mCamera = camera;
        if (gPause == 0 || camera->mFlags & kCameraMovesInPause) {
            ViewMove(view);
            CameraPadOrigin(view->mCamera);
            CameraApply(i, now, view->mCamera, &view->mShown, (CameraLookFunc)view->mLook);
            view->mFlags &= ~kViewNew;
        }
    }
}

static void CameraApply(s32 index, Camera* now, Camera* camera, Camera* shown, CameraLookFunc look) {
    Vec4 eye, target;
    s32 view = now->mView;

    eye = now->mEye;
    target = now->mTarget;
    if (now->mPriority > 2 && AbsF(gViewFirstSize[view]) > 0.1f && !(gCameraWork->mViews[view].mFlags & kViewSteady)) {
        f32 shake;

        if (AbsF(gViewSecondSize[view]) > 0.001f) {
            f32 first, second;

            if (!(gPause & 6)) {
                sFirstPhase[view] += gViewSecondSize[view];
                sSecondPhase[view] += sPhaseStep;
            }
            first = gViewFirstSize[view];
            second = first > sSecondMost ? sSecondMost : first;
            shake = first * sinf(sFirstPhase[view]);
            shake += second * sinf(sSecondPhase[view]);
        } else {
            shake = gViewFirstSize[view];
        }
        eye.y += shake;
        target.y += shake;
        if (sFirstPhase[view] > kPhaseEnd) {
            sFirstPhase[view] = 0.0f;
        }
        if (sSecondPhase[view] > kPhaseEnd) {
            sSecondPhase[view] = 0.0f;
        }
    }
    if (gViewIsShifted[index] && !(now->mFlags & kCameraNotShifted)) {
        Vec4 shift;

        gViewIsShifted[index] = 0;
        TransformMake(&lbl_7F493220, &now->mAngles);
        TransformDirections(&gViewShift[index], &shift, 1);
        PSVEC4Add(&eye, &shift, &eye);
        PSVEC4Add(&target, &shift, &target);
        if (camera->mFlags & kCameraEyeBounds) {
            VecClamp(&eye, &camera->mEyeMin, &camera->mEyeMax);
        }
        if (camera->mFlags & kCameraTargetBounds) {
            VecClamp(&target, &camera->mTargetMin, &camera->mTargetMax);
        }
    }
    look(&gChannels[index], &eye, &target, now->mZoom);
    *shown = *now;
    shown->mEye = eye;
    shown->mTarget = target;
    CameraGetPose(shown, &shown->mTarget, &shown->mAngles, &shown->mDistance);
    if (index == 0) {
        gState->mCameraEye[0] = eye.x;
        gState->mCameraEye[1] = eye.y;
        gState->mCameraEye[2] = eye.z;
        gState->mCameraTarget[0] = target.x;
        gState->mCameraTarget[1] = target.y;
        gState->mCameraTarget[2] = target.z;
        gState->mCameraPitch = shown->mAngles.x;
        gState->mCameraYaw = shown->mAngles.y;
    }
}

/* What up on the stick means: away from the camera, or what it was before, or nothing else than up. */
static void CameraPadOrigin(Camera* camera) {
    s32 view = camera->mView;

    if (view == 0) {
        if (camera->mFlags & kCameraTurnsPad) {
            PadSetOrigin(camera->mAngles.y + 0x800);
            if (camera->mPriority > 4) {
                sPadOrigins[view] = camera->mAngles.y + 0x800;
            }
        } else if (camera->mFlags & kCameraKeepsPad) {
            PadSetOrigin(sPadOrigins[view]);
        } else {
            PadSetOrigin(0);
            sPadOrigins[view] = 0;
        }
    }
}

static void CameraWorkEnd(CameraWork* self) {
    gCameraWork = NULL;
}

void ViewsInit(void) {
    s32 i = 2;
    CameraWork* work = gCameraWork;
    s32* held;
    Camera* list;
    CameraView* view;
    s32 k;

    gCameraHolder = NULL;
    view = work->mViews;
    held = gCameraHeld;
    while (--i >= 0) {
        list = view->mLists;
        for (k = 0; k < kLists; k++, list++) {
            list->x30_ = NULL;
            list->mStarted = 0xFF;
        }
        view->mLook = SetCameraLookAt;
        view->mCamera = &view->mNow;
        view->mBlendFrames = 0;
        view->mBlend = NULL;
        view->mFlags = kViewStopped;
        view++;
        *held++ = 0;
        FirstPersonFlag[i] = 0;
        gViewIsShifted[i] = 0;
        lbl_7F470418[i] = 0.0f;
        gViewFirstSize[i] = 0.0f;
        lbl_7F470428[i] = 0.0f;
        gViewSecondSize[i] = 0.0f;
        sFirstPhase[i] = 0.0f;
        sSecondPhase[i] = 0.0f;
    }
    sCameraCount = 0;
    memset(sPadOrigins, 0, sizeof(sPadOrigins));
}

CameraWork* NewCameraWork(void) {
    CameraWork* self = ActorNew(7, 0x2000, sizeof(CameraWork), 0xFFF7);

    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CameraWorkUpdate, (ActorFunc)CameraWorkEnd);
        gCameraWork = self;
        ViewsInit();
        ViewGoOn(0);
    }
    sFollowedInstead[0] = 0;
    sFollowedInstead[1] = 0;
    lbl_80557614 = 0;
    return self;
}

/* A script's function: c, the view. Not 0: it is on its way to a camera */
s32 ScriptViewBlends(void) {
    s32 view = ScriptNumber('c', 0);

    return gCameraWork->mViews[view].mFlags & kViewBlends;
}
