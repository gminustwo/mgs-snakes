#include "Game/Camera.h"
#include "Engine/Ease.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Situation.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* How a view gets from what it shows to the camera it is to show, and what the rest of the game may ask of the cameras. */

#define PI 3.1415937f                       /* the game's */
#define kNoFloor -1000000.0f
#define kFar 64.0f                          /* less than that is the same place */

extern Angles gBlendAngles[2];              /* 805576F4  from the eye to the target: on the way, and at its end */
extern s32 gBlendDistance;                  /* 805576F0 */


static s32 IsFar(Vec4* a, Vec4* b) {
    if (AbsF(a->x - b->x) > kFar || AbsF(a->y - b->y) > kFar || AbsF(a->z - b->z) > kFar) {
        return 1;
    }
    return 0;
}

/* The end of every step: the way is over when its time is and the view is there. */
static void BlendStep(CameraView* view, Camera* now, Camera* to) {
    if (--view->mBlendFrames > 0 || IsFar(&now->mEye, &to->mEye) || IsFar(&now->mTarget, &to->mTarget)) {
        return;
    }
    view->mFlags &= ~kViewBlends;
}

void BlendCut(CameraView* view, Camera* now, Camera* to) {
    memcpy(now, to, sizeof(Camera));
    view->mFlags &= ~kViewBlends;
}

void BlendBy4(CameraView* view, Camera* now, Camera* to) {
    EaseFAllBy4(&now->mEye, &to->mEye, 3);
    EaseFAllBy4(&now->mTarget, &to->mTarget, 3);
    now->mAngles.z = EaseAngleBy4(now->mAngles.z, to->mAngles.z);
    now->mZoom = EaseFBy4(now->mZoom, to->mZoom);
    BlendStep(view, now, to);
}

static void BlendBy8(CameraView* view, Camera* now, Camera* to) {
    EaseFAllBy8(&now->mEye, &to->mEye, 3);
    EaseFAllBy8(&now->mTarget, &to->mTarget, 3);
    now->mAngles.z = EaseAngleBy8(now->mAngles.z, to->mAngles.z);
    now->mZoom = EaseFBy8(now->mZoom, to->mZoom);
    BlendStep(view, now, to);
}

static void BlendBy16(CameraView* view, Camera* now, Camera* to) {
    EaseFAllBy16(&now->mEye, &to->mEye, 3);
    EaseFAllBy16(&now->mTarget, &to->mTarget, 3);
    now->mZoom = EaseFBy16(now->mZoom, to->mZoom);
    now->mAngles.z = EaseAngleBy16(now->mAngles.z, to->mAngles.z);
    BlendStep(view, now, to);
}

static void BlendIn(CameraView* view, Camera* now, Camera* to) {
    s32 frames = view->mBlendFrames;

    if (frames >= 0) {
        EaseFAllIn(&now->mEye, &to->mEye, frames, 3);
        EaseFAllIn(&now->mTarget, &to->mTarget, frames, 3);
    } else {
        now->mEye = to->mEye;
        now->mTarget = to->mTarget;
    }
    if (frames > 0) {
        now->mZoom = EaseFIn(now->mZoom, to->mZoom, frames);
    } else {
        now->mZoom = to->mZoom;
    }
    BlendStep(view, now, to);
}

/* Turns around the target instead of going straight, if there is much to turn. */
static void BlendAround(CameraView* view, Camera* now, Camera* to) {
    if (view->mBlendFrames == 24) {
        Vec4 way;

        PSVEC4Subtract(&now->mTarget, &now->mEye, &way);
        gBlendDistance = VecLength(&way);
        VecToAngles(&way, &gBlendAngles[0]);
        PSVEC4Subtract(&to->mTarget, &to->mEye, &way);
        VecToAngles(&way, &gBlendAngles[1]);
    }
    EaseFAllBy8(&now->mTarget, &to->mTarget, 3);
    now->mZoom = EaseFBy4(now->mZoom, to->mZoom);
    now->mAngles.z = EaseAngleBy8(now->mAngles.z, to->mAngles.z);
    if (AngleBetween(gBlendAngles[0].y, gBlendAngles[1].y) > 160) {
        gBlendDistance = EaseBy8(gBlendDistance, to->mDistance);
        EaseAnglesBy4(&gBlendAngles[0], &gBlendAngles[1], 3);
        CameraPlaceEye(now, &now->mTarget, &gBlendAngles[0], &gBlendDistance);
    } else {
        EaseFAllBy8(&now->mEye, &to->mEye, 3);
    }
    if (to->mFlags & kCameraEyeBounds) {
        VecClamp(&now->mEye, &to->mEyeMin, &to->mEyeMax);
    }
    if (to->mFlags & kCameraTargetBounds) {
        VecClamp(&now->mTarget, &to->mTargetMin, &to->mTargetMax);
    }
    BlendStep(view, now, to);
}

static void BlendTurning(CameraView* view, Camera* now, Camera* to) {
    s32 way = AngleBetween(now->mAngles.y, to->mAngles.y);

    if (view->mBlendFrames < 24 || way < 0x100) {
        EaseFAllBy8(&now->mEye, &to->mEye, 3);
        EaseFAllBy8(&now->mTarget, &to->mTarget, 3);
        CameraGetPose(now, &now->mTarget, &now->mAngles, &now->mDistance);
    } else {
        if (way < 0x200) {
            EaseAnglesBy8(&now->mAngles, &to->mAngles, 3);
        } else {
            EaseAnglesBy8(&now->mAngles, &to->mAngles, 3);
        }
        if (view->mBlendFrames < 32) {
            EaseFAllBy8(&now->mTarget, &to->mTarget, 3);
        } else {
            EaseFAllBy8(&now->mTarget, &to->mTarget, 3);
        }
        now->mDistance = EaseBy4(now->mDistance, to->mDistance);
        CameraPlaceEye(now, &now->mTarget, &now->mAngles, &now->mDistance);
    }
    now->mAngles.z = EaseAngleBy8(now->mAngles.z, to->mAngles.z);
    now->mZoom = EaseFBy8(now->mZoom, to->mZoom);
    if (to->mFlags & kCameraEyeBounds) {
        VecClamp(&now->mEye, &to->mEyeMin, &to->mEyeMax);
    }
    if (to->mFlags & kCameraTargetBounds) {
        VecClamp(&now->mTarget, &to->mTargetMin, &to->mTargetMax);
    }
    BlendStep(view, now, to);
}

/* The eye stays on the side of that height where it goes. */
#define KEEP_SIDE(now, to)                                                      \
    if (kNoFloor != lbl_80556DEC) {                                             \
        if ((to)->mEye.y > lbl_80556DEC && (now)->mEye.y < lbl_80556DEC) {      \
            (now)->mEye.y = 1.0f + lbl_80556DEC;                                \
        } else if ((to)->mEye.y < lbl_80556DEC && (now)->mEye.y > lbl_80556DEC) { \
            (now)->mEye.y = lbl_80556DEC - 1.0f;                                \
        }                                                                       \
    }

/* Into the first person, and back out of it (a guess): the walls are looked at. */
void BlendToEye(CameraView* view, Camera* now, Camera* to) {
    Vec4 way, hit;

    if (view->mBlendFrames == 18) {
        view->mBlendFrames--;
        return;
    }
    if (view->mBlendFrames > 9) {
        EaseFAllBy4(&now->mTarget, &to->mEye, 3);
        now->mAngles.x = EaseAngleBy2(now->mAngles.x, to->mAngles.x);
        now->mAngles.y = EaseAngleBy4(now->mAngles.y, to->mAngles.y);
        now->mAngles.z = EaseAngleBy4(now->mAngles.z, to->mAngles.z);
        now->mDistance = EaseBy16(now->mDistance, to->mDistance);
        CameraPlaceEye(now, &now->mTarget, &now->mAngles, &now->mDistance);
    } else {
        EaseFAllBy4(&now->mEye, &to->mEye, 3);
        EaseAnglesBy4(&now->mAngles, &to->mAngles, 3);
        now->mDistance = EaseBy4(now->mDistance, to->mDistance);
        CameraPlaceTarget(now, &now->mTarget, &now->mAngles, &now->mDistance);
    }
    KEEP_SIDE(now, to)
    PSVEC4Subtract(&now->mEye, &to->mEye, &way);
    VecSetLength(&way, &way, 0.0f, 200.0f + VecLength(&way));
    PSVEC4Add(&to->mEye, &way, &way);
    if (fn_7F10B744(gShownGrounds, &to->mEye, &way, 0x4F, 4, 4)) {
        f32 length;

        fn_7F10B7A4(&hit);
        length = VecLength(&hit);
        if (length > 200.0f) {
            VecSetLength(&hit, &hit, 0.0f, length - 200.0f);
        } else if (length > 100.0f) {
            VecSetLength(&hit, &hit, 0.0f, length - 100.0f);
        }
        PSVEC4Add(&to->mEye, &hit, &now->mEye);
        CameraPlaceTarget(now, &now->mTarget, &now->mAngles, &now->mDistance);
    }
    now->mZoom = EaseFBy4(now->mZoom, to->mZoom);
    if (--view->mBlendFrames < 0) {
        now->mAngles = to->mAngles;
        now->mDistance = to->mDistance;
        BlendStep(view, now, to);
    }
}

typedef void (*EaseAllFunc)(void* values, const void* to, s32 count);
typedef s32 (*EaseFunc)(s32 from, s32 to);

static void BlendFromEye(CameraView* view, Camera* now, Camera* to) {
    Vec4 hit, eye, target;
    f32 length;
    s32 frame = 18 - view->mBlendFrames;

    if (frame < 4) {
        s32 left = 4 - frame;

        EaseFAllIn(&now->mTarget, &to->mTarget, left, 3);
        EaseAnglesIn(&now->mAngles, &to->mAngles, left, 3);
    } else {
        EaseFunc easeDistance;
        EaseAllFunc easeAngles, easePlace;

        if (frame > 10) {
            easePlace = EaseFAllBy4;
            easeAngles = EaseAnglesBy2;
            easeDistance = EaseBy4;
        } else {
            easePlace = EaseFAllBy4;
            easeAngles = EaseAnglesBy4;
            easeDistance = EaseBy4;
        }
        easePlace(&now->mTarget, &to->mTarget, 3);
        easeAngles(&now->mAngles, &to->mAngles, 3);
        now->mDistance = easeDistance(now->mDistance, to->mDistance);
    }
    now->mZoom = EaseFBy4(now->mZoom, to->mZoom);
    CameraPlaceEye(now, &now->mTarget, &now->mAngles, &now->mDistance);
    if ((AngleBetween(now->mAngles.y, to->mAngles.y) > 0x80 || AngleBetween(now->mAngles.x, to->mAngles.x) > 0x80)
        && !fn_7F10B744(gShownGrounds, &to->mTarget, &to->mEye, 0x4F, 4, 4)
        && fn_7F10B744(gShownGrounds, &to->mTarget, &now->mEye, 0x4F, 4, 4)) {
        fn_7F10B7A4(&hit);
        length = VecLength(&hit);
        if (AbsF(length) < 10.0f) {
            PSVEC4Subtract(&to->mEye, &to->mTarget, &hit);
            VecSetLength(&hit, &hit, 0.0f, 10.0f);
        } else if (length > 200.0f) {
            VecSetLength(&hit, &hit, 0.0f, length - 200.0f);
        } else if (length > 100.0f) {
            VecSetLength(&hit, &hit, 0.0f, length - 100.0f);
        } else {
            VecSetLength(&hit, &hit, 0.0f, length - 10.0f);
        }
        PSVEC4Add(&to->mTarget, &hit, &now->mEye);
        CameraPlaceTarget(now, &now->mTarget, &now->mAngles, &now->mDistance);
    }
    eye = now->mEye;
    target = now->mTarget;
    if (to->mFlags & kCameraEyeBounds) {
        VecClamp(&now->mEye, &to->mEyeMin, &to->mEyeMax);
    }
    if (to->mFlags & kCameraTargetBounds) {
        VecClamp(&now->mTarget, &to->mTargetMin, &to->mTargetMax);
    }
    if (AbsF(eye.x - now->mEye.x) > 1.0f || AbsF(eye.y - now->mEye.y) > 1.0f || AbsF(eye.z - now->mEye.z) > 1.0f
        || AbsF(target.x - now->mTarget.x) > 1.0f || AbsF(target.y - now->mTarget.y) > 1.0f
        || AbsF(target.z - now->mTarget.z) > 1.0f) {
        now->mEye = to->mEye;
        now->mTarget = to->mTarget;
        CameraGetPose(now, &now->mTarget, &now->mAngles, &now->mDistance);
        if (view->mBlendFrames > 1) {
            view->mBlendFrames = 1;
        }
    }
    KEEP_SIDE(now, to)
    if (--view->mBlendFrames < 0) {
        now->mAngles = to->mAngles;
        now->mDistance = to->mDistance;
        BlendStep(view, now, to);
    }
    now->mFlags |= 0x20000000;
}

/* The kinds of blends the scripts know: the way to this camera, and the way from it to the next one. */
void CameraSetBlend(Camera* camera, s32 in, s32 target, s32 frames, s32 targetFrames) {
    CameraBlendFunc blend = NULL;

    switch (in) {
    case 0:
        blend = BlendCut;
        frames = 0;
        break;
    case 1:
        blend = BlendBy4;
        frames = 32;
        break;
    case 2:
        blend = BlendBy8;
        frames = 48;
        break;
    case 3:
        blend = BlendBy16;
        frames = 96;
        break;
    case 4:
        blend = BlendIn;
        break;
    case 5:
        blend = BlendToEye;
        frames = 18;
        break;
    case 8:
        blend = BlendAround;
        frames = 24;
        break;
    case 9:
        blend = BlendTurning;
        frames = 48;
        break;
    }
    camera->mFramesIn = frames;
    camera->mBlendIn = blend;
    switch (target) {
    case -1:
        targetFrames = 0;
        blend = NULL;
        break;
    case 0:
        blend = BlendCut;
        targetFrames = 0;
        break;
    case 1:
        blend = BlendBy4;
        targetFrames = 32;
        break;
    case 2:
        blend = BlendBy8;
        targetFrames = 48;
        break;
    case 3:
        blend = BlendBy16;
        targetFrames = 96;
        break;
    case 4:
        blend = BlendIn;
        break;
    case 6:
        blend = BlendFromEye;
        targetFrames = 18;
        break;
    case 8:
        blend = BlendAround;
        targetFrames = 24;
        break;
    case 9:
        blend = BlendTurning;
        targetFrames = 48;
        break;
    }
    camera->mFramesTarget = targetFrames;
    camera->mBlendTarget = blend;
}

void CameraSet(Camera* camera, Vec4* eye, Vec4* target, f32 zoom, s32 held, s32 isOn) {
    camera->mEye = *eye;
    camera->mTarget = *target;
    camera->mZoom = zoom;
    camera->mHeld = held;
    camera->mIsOn = isOn;
    camera->x30_ = 0;
}

void ViewChange(s32 view) {
    if (gCameraWork != NULL) {
        gCameraWork->mViews[view].mFlags |= kViewChanges;
    }
}

void fn_7F026B44(s32 view) {
    if (gCameraWork != NULL) {
        gCameraWork->mViews[view].mFlags |= kViewCuts;
    }
}

void ViewGoOn(s32 view) {
    if (gCameraWork != NULL && (gCameraWork->mViews[view].mFlags & kViewStopped)) {
        gCameraWork->mViews[view].mFlags &= ~kViewStopped;
        gCameraWork->mViews[view].mFlags |= 0x1000;
    }
}

void ViewStop(s32 view) {
    if (gCameraWork != NULL) {
        gCameraWork->mViews[view].mFlags |= kViewStopped;
    }
}

static f32 ClampF(f32 value, f32 min, f32 max) {
    if (value < min) {
        value = min;
    }
    if (value > max) {
        value = max;
    }
    return value;
}

void VecClamp(Vec4* v, Vec4* min, Vec4* max) {
    v->x = ClampF(v->x, min->x, max->x);
    v->y = ClampF(v->y, min->y, max->y);
    v->z = ClampF(v->z, min->z, max->z);
}

void VecClampAround(Vec4* v, Vec4* middle, Vec4* range) {
    v->x = ClampFAround(v->x, middle->x, range->x);
    v->y = ClampFAround(v->y, middle->y, range->y);
    v->z = ClampFAround(v->z, middle->z, range->z);
}

void CameraGetPose(Camera* camera, Vec4* target, Angles* angles, s32* distance) {
    Vec4 way;

    PSVEC4Subtract(target, &camera->mEye, &way);
    *distance = VecLength(&way);
    angles->y = VecYaw(&way);
    angles->x = 2048.0f * Atan2F(-way.y, sqrtf(way.x * way.x + way.z * way.z)) / PI;
}

void CameraGetAngles(Camera* camera, Vec4* target, Angles* angles, s32* distance) {
    Vec4 way;

    PSVEC4Subtract(target, &camera->mEye, &way);
    angles->y = VecYaw(&way);
    angles->x = 2048.0f * Atan2F(-way.y, sqrtf(way.x * way.x + way.z * way.z)) / PI;
}

void CameraPlaceTarget(Camera* camera, Vec4* target, Angles* angles, s32* distance) {
    Vec4 way;

    AnglesToVec(angles, *distance, &way);
#ifndef __MWERKS__
    way.w = 0.0f;                   /* the game never sets it: what the stack holds there is mostly a pointer into the heap, next to 0 as a float */
#endif
    PSVEC4Add(&camera->mEye, &way, target);
}

void CameraPlaceEye(Camera* camera, Vec4* target, Angles* angles, s32* distance) {
    Vec4 way;

    AnglesToVec(angles, *distance, &way);
#ifndef __MWERKS__
    way.w = 0.0f;                   /* as in CameraPlaceTarget */
#endif
    PSVEC4Subtract(target, &way, &camera->mEye);
}

void CameraSetKind(Camera* camera, s32 held, s32 flags) {
    camera->mHeld = held;
    camera->mFlags = flags;
}

void CameraSetEyeBounds(Camera* camera, Vec* bounds) {
    camera->mEyeMin.x = bounds[0].x;
    camera->mEyeMin.y = bounds[0].y;
    camera->mEyeMin.z = bounds[0].z;
    camera->mEyeMax.x = bounds[1].x;
    camera->mEyeMax.y = bounds[1].y;
    camera->mEyeMax.z = bounds[1].z;
}

void CameraSetTargetBounds(Camera* camera, Vec* bounds) {
    camera->mTargetMin.x = bounds[0].x;
    camera->mTargetMin.y = bounds[0].y;
    camera->mTargetMin.z = bounds[0].z;
    camera->mTargetMax.x = bounds[1].x;
    camera->mTargetMax.y = bounds[1].y;
    camera->mTargetMax.z = bounds[1].z;
}

void CameraSetAngles(Camera* camera, Angles* angles) {
    camera->mAngles.x = angles->x;
    camera->mAngles.y = angles->y;
    camera->mAngles.z = angles->z;
}

void CameraSetDistance(Camera* camera, s32 distance) {
    camera->mDistance = distance;
}

void CameraSetZoom(Camera* camera, f32 zoom) {
    camera->mZoom = zoom;
}

Camera* ViewGet(s32 index) {
    if (gCameraWork == NULL) {
        return NULL;
    }
    return &gCameraWork->mViews[index].mShown;
}

Camera* ViewCamera(s32 view) {
    if (gCameraWork == NULL) {
        return NULL;
    }
    return gCameraWork->mViews[view].mCamera;
}

void ViewSetBlendIn(s32 view, void* func, u16 frames) {
    gCameraWork->mViews[view].mNow.mBlendIn = func;
    gCameraWork->mViews[view].mNow.mFramesIn = frames;
}

void ViewSetBlendTarget(s32 view, void* func, u16 frames) {
    gCameraWork->mViews[view].mNow.mBlendTarget = func;
    gCameraWork->mViews[view].mNow.mFramesTarget = frames;
}

void CameraCopyPose(Camera* to, Camera* from) {
    to->mEye = from->mEye;
    to->mTarget = from->mTarget;
    to->mAngles = from->mAngles;
    to->mDistance = from->mDistance;
    to->mZoom = from->mZoom;
}

void fn_7F02705C(s32 view) {
    if (gCameraWork != NULL) {
        gCameraWork->mViews[view].mFlags |= 0x8000;
    }
}

s32 CameraMakeOther(Camera* camera, s32 number) {
    Camera* other = camera->mOther;

    if (other == NULL) {
        other = GV_AllocMemory(sizeof(Camera));
        if (other == NULL) {
            return -1;
        }
    }
    camera->mOther = other;
    camera->mOtherNumber = number;
    return 1;
}

void CameraFreeOther(Camera* camera) {
    if (camera->mOther != NULL) {
        MemoryFreeLater(camera->mOther);
        camera->mOther = NULL;
        camera->mOtherNumber = 0;
    }
}
