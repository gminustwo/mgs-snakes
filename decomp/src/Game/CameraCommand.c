#include "Game/Camera.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/ChannelTextures.h"
#include "Game/Map.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* The script's command for a camera: turns it on or off and says how it films. */

enum { kOn = 1, kOnEntering = 0x88DD18, kOnInside = 0x1B31BE };     /* the hashes of "enter" and "inside" */

/* How it films, option c. */
enum {
    kFollowing = 0,                 /* a target that follows, seen from a fixed direction */
    kFixed = 1,                     /* an eye and a target */
    kWatching = 2,                  /* an eye that watches Snake (this and the next two are guesses) */
    kWatching2 = 3,
    kBehind = 4,                    /* an eye on the far side of Snake from the target */
    kTurned = 5
};

enum { kCaresForBounds = 0x08000000 };      /* an option for kFixed */

static Vec4 sEverywhere[2] = {{-1000000.0f, -1000000.0f, -1000000.0f, 0.0f}, {1000000.0f, 1000000.0f, 1000000.0f, 0.0f}};

extern s16 lbl_80580B08[];          /* where Snake is facing, a guess */

#define OUTRANKS(a, b) ((a)->mPriority > (b)->mPriority || ((a)->mPriority == (b)->mPriority && (a)->mStarted > (b)->mStarted))

static void CameraRead(Camera* camera, u32 options) {
    s32 ints[4];
    s32 low[4], high[4];            /* the bounds before; nothing looks at them */
    Vec4 delta;
    s32 kind;
    s32 when = 0;
    s32 wasOn;
    s32 movesOn = 0;
    Camera* current;

    if (ScriptFind('s')) {
        wasOn = camera->mIsOn;
        when = ScriptNextNumber();
        if (when == kOn || when == kOnEntering || when == kOnInside) {
            camera->mIsOn = 1;
        } else {
            camera->mIsOn = 0;
        }
        if (camera->mIsOn) {
            if (camera->mFrame == gFrames) {
                camera->mIsOn = 0;
            } else {
                camera->mFlags |= kCameraMovesOn;
            }
        } else {
            if ((camera->mFlags & kCameraMovesOn) && when != -1) {
                camera->mIsOn = 1;
                movesOn = 1;
            }
            if (when == -1) {
                camera->mFrame = gFrames;
            }
        }
        current = ViewCamera(camera->mView);
        if ((when != kOnInside || wasOn == 0) && (camera->mIsOn || current == camera)
            && (camera->mPriority <= current->mPriority
                || (camera->mPriority == current->mPriority && camera->mStarted <= current->mStarted))) {
            ViewChange(camera->mView);
        } else if (gCameraWork->mViews[camera->mView].mFlags & 0x1000) {
            ViewChange(camera->mView);
        }
        if (camera->mIsOn == 1) {
            if (ScriptFind('o')) {
                if ((when == kOnEntering || when == kOn) && OUTRANKS(current, camera)) {
                    CameraHold(current, ScriptNextNumber(), camera->mStarted);
                }
            } else if (gCameraHeld[camera->mView] && OUTRANKS(current, camera)) {
                gCameraHeld[camera->mView] = 0;
            }
        }
        if (!camera->mIsOn) {
            return;
        }
    }
    if (movesOn) {
        return;
    }
    if (ScriptFind('c')) {
        kind = ScriptNextNumber();
        camera->mFlags &= kCameraMovesOn;
    } else {
        kind = -1;
    }
    switch (kind) {
    case kFollowing:
        if (ScriptFind('b')) {
            *(Vec4*)low = camera->mEyeMin;
            *(Vec4*)high = camera->mEyeMax;
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMin.x, 3);
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMax.x, 3);
        } else if (!(camera->mFlags & kCameraRead)) {
            camera->mEyeMin = sEverywhere[0];
            camera->mEyeMax = sEverywhere[1];
        }
        if (ScriptFind('l')) {
            *(Vec4*)low = camera->mTargetMin;
            *(Vec4*)high = camera->mTargetMax;
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTargetMin.x, 3);
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTargetMax.x, 3);
        } else if (!(camera->mFlags & kCameraRead)) {
            camera->mTargetMin = sEverywhere[0];
            camera->mTargetMax = sEverywhere[1];
        }
        if (ScriptFind('r')) {
            ScriptNextAngles(&camera->mAngles.x);
        }
        if (ScriptFind('f')) {
            camera->mDistance = ScriptNextNumber();
        }
        if (camera->mDistance < 700) {
            camera->mDistance = 700;
        }
        camera->mHeld = 2;
        camera->mFlags |= 0x31;
        camera->mTarget.x = ClampFAround(camera->mTarget.x, gCameraFollowed[camera->mView].x, 750.0f);
        camera->mTarget.y = ClampFAround(camera->mTarget.y, gCameraFollowed[camera->mView].y, 300.0f);
        camera->mTarget.z = ClampFAround(camera->mTarget.z, gCameraFollowed[camera->mView].z, 750.0f);
        CameraPlaceEye(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        break;
    case kFixed:
        if (ScriptFind('p')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEye.x, 3);
        }
        if (ScriptFind('t')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTarget.x, 3);
        }
        camera->mHeld = 1;
        camera->mFlags |= kCameraEyeStays;
        CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        if (options & kCaresForBounds) {
            if (ScriptFind('b')) {
                *(Vec4*)low = camera->mEyeMin;
                *(Vec4*)high = camera->mEyeMax;
                ScriptNextVector(ints);
                IntsToFloats(ints, &camera->mEyeMin.x, 3);
                ScriptNextVector(ints);
                IntsToFloats(ints, &camera->mEyeMax.x, 3);
                camera->mFlags |= kCameraEyeBounds;
            } else {
                camera->mFlags &= ~kCameraEyeBounds;
            }
            if (ScriptFind('l')) {
                *(Vec4*)low = camera->mTargetMin;
                *(Vec4*)high = camera->mTargetMax;
                ScriptNextVector(ints);
                IntsToFloats(ints, &camera->mTargetMin.x, 3);
                ScriptNextVector(ints);
                IntsToFloats(ints, &camera->mTargetMax.x, 3);
                camera->mFlags |= kCameraTargetBounds;
            } else {
                camera->mFlags &= ~kCameraTargetBounds;
            }
        } else {
            camera->mFlags &= ~(kCameraEyeBounds | kCameraTargetBounds);
        }
        break;
    case kWatching:
        camera->mFlags |= 4;
        camera->mFlags &= ~(kCameraEyeBounds | kCameraTargetBounds);
        goto watch;
    case kWatching2:
        camera->mFlags |= 8;
        camera->mFlags &= ~(kCameraEyeBounds | kCameraTargetBounds);
        goto watch;
    case kTurned:
        camera->mFlags |= 0x80;
        camera->mFlags &= ~(kCameraEyeBounds | kCameraTargetBounds);
        if (ScriptFind('r')) {
            ScriptNextAngles(&camera->mAngles.x);
        }
    watch:
        if (ScriptFind('p')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEye.x, 3);
        }
        if (ScriptFind('b')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMin.x, 3);
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMax.x, 3);
            camera->mFlags |= kCameraEyeBounds;
        } else if (!(camera->mFlags & kCameraRead)) {
            camera->mEyeMin = sEverywhere[0];
            camera->mEyeMax = sEverywhere[1];
        }
        if (ScriptFind('l')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTargetMin.x, 3);
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTargetMax.x, 3);
            camera->mFlags |= kCameraTargetBounds;
        } else if (!(camera->mFlags & kCameraRead)) {
            camera->mTargetMin = sEverywhere[0];
            camera->mTargetMax = sEverywhere[1];
        }
        camera->mHeld = 1;
        camera->mFlags |= 0x21;
        if (kind != kTurned) {
            CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        } else {
            s16 yaw = camera->mAngles.y;

            camera->mTarget = gCameraFollowed[camera->mView];
            CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
            camera->mAngles.y = yaw;
        }
        break;
    case kBehind:
        if (ScriptFind('t')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mTarget.x, 3);
        }
        if (ScriptFind('b')) {
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMin.x, 3);
            ScriptNextVector(ints);
            IntsToFloats(ints, &camera->mEyeMax.x, 3);
        } else if (!(camera->mFlags & kCameraRead)) {
            camera->mEyeMin = sEverywhere[0];
            camera->mEyeMax = sEverywhere[1];
        }
        if (ScriptFind('f')) {
            camera->mDistance = ScriptNextNumber();
        }
        PSVEC4Subtract(&camera->mTarget, gCameraFollowed, &delta);
        VecSetLength(&delta, &delta, VecLength(&delta), camera->mDistance);
        PSVEC4Subtract(&camera->mTarget, &delta, &camera->mEye);
        camera->mHeld = 1;
        camera->mFlags |= 0x51;
        CameraGetAngles(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        break;
    }
    if (ScriptFind('a')) {
        ints[0] = ScriptNextNumber();
        camera->mZoom = ints[0] / 100.0f;
    }
    if (ScriptFind('i')) {
        s32 in = ScriptNextNumber();
        s32 target = ScriptNextNumber();
        s32 frames = ScriptNextNumber();
        s32 targetFrames = ScriptNextNumber();

        CameraSetBlend(camera, in, target, frames, targetFrames);
        if (ViewCamera(camera->mView) == camera && !(gCameraWork->mViews[camera->mView].mFlags & 0x101)) {
            Camera* view = ViewGet(camera->mView);

            if (view->mBlendIn != camera->mBlendIn || view->mBlendTarget != camera->mBlendTarget) {
                ViewSetBlendIn(camera->mView, camera->mBlendIn, camera->mFramesIn);
                ViewSetBlendTarget(camera->mView, camera->mBlendTarget, camera->mFramesTarget);
            }
        }
    } else if (!(camera->mFlags & kCameraRead)) {
        CameraSetBlend(camera, 0, -1, 0, 0);
    }
    if (ScriptFind('k') && ScriptNextNumber()) {
        camera->mFlags |= 0x1000;
    }
    if (ScriptFind('d')) {
        if (ScriptNextNumber()) {
            camera->mFlags |= 0x200;
        } else {
            camera->mFlags &= ~0x200;
        }
    }
    camera->mFlags &= ~0x03700000;
    camera->mFlags |= options;
    if (ScriptFind('E')) {
        s32 edge = ScriptNextNumber() + 1;
        s32 second = ScriptNextNumber();
        f32 from = ScriptNextNumber();
        f32 to = ScriptNextNumber();
        s32 turn = ScriptNextNumber();
        s32 byPlace = ScriptMore() ? ScriptNextNumber() : 0;

        if (edge == 1) {
            from = -from;
        }
        if (when != kOnInside || edge != camera->mEdge || second != camera->xa1_ || from != camera->mEdgeFrom || to != camera->mEdgeTo
            || turn != camera->mEdgeTurn) {
            camera->mEdge = edge;
            camera->xa1_ = second;
            camera->mEdgeFrom = from;
            camera->mEdgeTo = to;
            camera->mEdgeTurn = turn;
            camera->xa3_ = 0;
            camera->xa2_ = 0;
            if (byPlace == 1) {
                if (camera->mEdge == 1) {
                    camera->mEdgePart = AbsF(from) / (AbsF(from) + AbsF(to));
                } else {
                    camera->mEdgePart = 0.0f;
                }
            } else {
                s16 facing;

                facing = SnakeStatus(0x40, 0) ? lbl_80580B08[0] : gState->mFacing;
                if (camera->mEdge == 1) {
                    facing &= 0xFFF;
                    if (AngleBetween(facing, 0xC00) < 0x200) {
                        camera->mEdgePart = 0.0f;
                    } else if (AngleBetween(facing, 0x400) < 0x200) {
                        camera->mEdgePart = 1.0f;
                    } else {
                        camera->mEdgePart = 0.5f;
                    }
                } else {
                    facing &= 0xFFF;
                    if (AngleBetween(facing, 0) < 0x200) {
                        camera->mEdgePart = 0.0f;
                    } else if (AngleBetween(facing, 0x800) < 0x200) {
                        camera->mEdgePart = 1.0f;
                    } else {
                        camera->mEdgePart = 0.0f;
                    }
                }
            }
            camera->mEdgeStep = turn / AbsF(to - from);
        }
        camera->mFlags &= ~(kCameraEdgeX | kCameraEdgeZ);
        if (camera->mEdge == 1) {
            camera->mFlags |= kCameraEdgeX;
        } else {
            camera->mFlags |= kCameraEdgeZ;
        }
        camera->mEdgeAngles = camera->mAngles;
        camera->mEdgeDistance = camera->mDistance;
    } else {
        camera->mEdge = 0;
    }
    camera->mFlags |= kCameraRead;
}

/* With option z it has a second set of values (option N, its number): the command changes that one. */
void* CameraRunCommand(char* at) {
    Camera* camera;
    s32 options;
    s32 number = 0;

    if (gCameraWork == NULL) {
        return NULL;
    }
    camera = CameraFind((s32)at);
    if (camera == NULL) {
        return NULL;
    }
    options = ScriptNumber('z', 0);
    if (options & kCameraHasOther) {
        number = ScriptNumber('N', 0);
        if (number > 0) {
            if (CameraMakeOther(camera, number) < 0) {
                options &= ~kCameraHasOther;
            } else {
                *camera->mOther = *camera;
            }
        } else {
            options &= ~kCameraHasOther;
        }
    }
    CameraRead(camera, options);
    if (!(options & kCameraHasOther)) {
        CameraFreeOther(camera);
    } else {
        Camera old __attribute__((aligned(16))) = *camera->mOther;

        *camera->mOther = *camera;
        *camera = old;
        camera->mFlags |= kCameraHasOther;
        camera->mOtherNumber = number;
    }
    return camera;
}


void ViewSetSizes(s32 view, f32 first, f32 second) {
    if (first >= 0.0f) {
        gViewFirstSize[view] = first;
    }
    if (second >= 0.0f) {
        gViewSecondSize[view] = second;
    }
}

void ViewSetShift(s32 view, f32* by) {
    gViewIsShifted[view] = 1;
    gViewShift[view].x = -by[0];
    gViewShift[view].y = -by[1];
}


s32 ChannelMapCommand(void) {
    s32 channel = ScriptNumber('c', 0);
    s32 map = MapBitOfName(ScriptNumber('m', 0));

    ChannelSetMaps(channel, map);
    MapsShow();
    return 0;
}
