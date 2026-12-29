#include "Game/Camera.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* The actor of one camera: every frame it moves the camera the way its flags say, while it is on. */

enum {
    kCameraFollows = 1,             /* it moves with what it follows */
    kCameraBehind = 0x40,           /* the eye is on the far side of the target from what it follows */
    kCameraKeepsYaw = 0x80,
    kCameraFirstPerson = 0x100,     /* its angles are those of the first person's view */
    kCameraEnds = 0x1000,
    kCameraNoRangeX = 0x100000,     /* the target is right at what it follows: on x, y, z */
    kCameraNoRangeY = 0x200000,
    kCameraNoRangeZ = 0x400000,
    kCameraNoRange = 0x700000,
    kCameraIsHeld = 0x40000000,     /* CameraHold's */
    kViewIsTurned = 0x8000          /* a view's: Snake's facing counts the other way round (a guess) */
};

typedef struct CameraActor {
    ActorListEnd mActor;            /* 0x00 */
    Camera mCamera;                 /* 0x20 */
    s32 xec_;
} CameraActor;
CHECK_SIZEOF(CameraActor, 0xF0);

extern s16 lbl_80580B08[];          /* where Snake is facing, a guess */

static Vec4* const sFollowedInstead[2] = {NULL, NULL};         /* by view: a fixed place for the camera to follow */

static void CameraFollow(Vec4* target, Vec4* range, s32 flags, s32 view) {
    if (flags & kCameraNoRangeX) {
        target->x = gCameraFollowed[view].x;
    } else {
        target->x = ClampFAround(target->x, gCameraFollowed[view].x, range->x);
    }
    if (flags & kCameraNoRangeZ) {
        target->z = gCameraFollowed[view].z;
    } else {
        target->z = ClampFAround(target->z, gCameraFollowed[view].z, range->z);
    }
    if (flags & kCameraNoRangeY) {
        target->y = gCameraFollowed[view].y;
    } else {
        target->y = ClampFAround(target->y, gCameraFollowed[view].y, range->y);
    }
}

/* Snake walks along an edge: the camera goes ahead of him to the side he has been facing for a while. */
static void CameraAlongX(Camera* camera) {
    s16 facing;
    f32 by;

    facing = SnakeStatus(0x40, 0) ? lbl_80580B08[0] : gState->mFacing;
    if (gCameraWork->mViews[camera->mView].mFlags & kViewIsTurned) {
        facing += 0x800;
    }
    facing &= 0xFFF;
    if (AngleBetween(facing, 0x400) < 0x200) {
        if (camera->xa3_ < 0xFF) {
            camera->xa3_++;
        }
        if (camera->xa3_ - camera->xa1_ > 0) {
            camera->mEdgePart += camera->mEdgeStep;
            if (camera->mEdgePart > 1.0f) {
                camera->mEdgePart = 1.0f;
            }
        }
    } else if (AngleBetween(facing, 0xC00) < 0x200) {
        if (camera->xa2_ < 0xFF) {
            camera->xa2_++;
        }
        if (camera->xa2_ - camera->xa1_ > 0) {
            camera->mEdgePart -= camera->mEdgeStep;
            if (camera->mEdgePart < 0.0f) {
                camera->mEdgePart = 0.0f;
            }
        }
    } else {
        camera->xa3_ = 0;
        camera->xa2_ = 0;
    }
    by = camera->mEdgePart * (camera->mEdgeTo - camera->mEdgeFrom) + camera->mEdgeFrom;
    camera->mEye.x = camera->mTarget.x + by;
    camera->mTarget.x += by;
    VecClamp(&camera->mTarget, &camera->mTargetMin, &camera->mTargetMax);
    CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
}

static void CameraAlongZ(Camera* camera) {
    s16 facing;
    f32 by;

    facing = SnakeStatus(0x40, 0) ? lbl_80580B08[0] : gState->mFacing;
    if (gCameraWork->mViews[camera->mView].mFlags & kViewIsTurned) {
        facing += 0x800;
    }
    facing &= 0xFFF;
    if (AngleBetween(facing, 0) < 0x200) {
        if (camera->xa2_ < 0xFF) {
            camera->xa2_++;
        }
        if (camera->xa2_ - camera->xa1_ > 0) {
            camera->mEdgePart -= camera->mEdgeStep;
            if (camera->mEdgePart < 0.0f) {
                camera->mEdgePart = 0.0f;
            }
        }
    } else if (AngleBetween(facing, 0x800) < 0x200) {
        if (camera->xa3_ < 0xFF) {
            camera->xa3_++;
        }
        if (camera->xa3_ - camera->xa1_ > 0) {
            camera->mEdgePart += camera->mEdgeStep;
            if (camera->mEdgePart > 1.0f) {
                camera->mEdgePart = 1.0f;
            }
        }
    } else {
        camera->xa3_ = 0;
        camera->xa2_ = 0;
    }
    by = camera->mEdgePart * (camera->mEdgeTo - camera->mEdgeFrom) + camera->mEdgeFrom;
    camera->mEye.z = camera->mTarget.z + by;
    CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
}

static void CameraMove(CameraActor* self, s32 flags) {
    Camera* camera = &self->mCamera;
    s32 view = self->mCamera.mView;
    Vec4 delta;
    Vec4 range = {750.0f, 300.0f, 750.0f, 0.0f};

    if (camera->mDistance < 2000) {         /* the nearer, the closer it follows */
        range.x -= (2000.0f - camera->mDistance) / 2.0f;
        if (range.x < 250.0f) {
            range.x = 250.0f;
        }
        range.z = range.x;
    }
    if (camera->mHeld == 2) {
        if (camera->mFlags & kCameraNoRange) {
            CameraFollow(&camera->mTarget, &range, camera->mFlags, camera->mView);
        } else {
            VecClampAround(&camera->mTarget, &gCameraFollowed[view], &range);
        }
        if (flags & kCameraTargetBounds) {
            VecClamp(&camera->mTarget, &camera->mTargetMin, &camera->mTargetMax);
        }
        if (flags & kCameraFirstPerson) {
            camera->mAngles = FirstPersonPitch[view];
        }
        if (camera->mEdge) {
            CameraPlaceEye(camera, &camera->mTarget, &camera->mEdgeAngles, &camera->mEdgeDistance);
            if (camera->mEdge == 1) {
                CameraAlongX(camera);
            } else {
                CameraAlongZ(camera);
            }
        } else {
            CameraPlaceEye(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        }
        if (flags & kCameraEyeBounds) {
            VecClamp(&camera->mEye, &camera->mEyeMin, &camera->mEyeMax);
        }
    } else if (camera->mHeld == 1) {
        if (flags & kCameraBehind) {
            PSVEC4Subtract(&camera->mTarget, &gCameraFollowed[view], &delta);
            VecSetLength(&delta, &delta, VecLength(&delta), camera->mDistance);
            PSVEC4Subtract(&camera->mTarget, &delta, &camera->mEye);
            if (flags & kCameraEyeBounds) {
                VecClamp(&camera->mEye, &camera->mEyeMin, &camera->mEyeMax);
            }
            CameraGetAngles(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
        } else {
            s16 pitch, yaw;

            if (camera->mFlags & kCameraNoRange) {
                CameraFollow(&camera->mTarget, &range, camera->mFlags, camera->mView);
            } else {
                VecClampAround(&camera->mTarget, &gCameraFollowed[view], &range);
            }
            if (flags & kCameraTargetBounds) {
                VecClamp(&camera->mTarget, &camera->mTargetMin, &camera->mTargetMax);
            }
            pitch = camera->mAngles.x;
            yaw = camera->mAngles.y;
            CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
            if (flags & kCameraKeepsYaw) {
                if (AngleBetween(camera->mAngles.y, yaw) > 960) {
                    camera->mAngles.x = pitch;
                }
                if (camera->mAngles.x < -960) {
                    camera->mAngles.x = pitch;
                }
                if (camera->mAngles.x > 960) {
                    camera->mAngles.x = pitch;
                }
                camera->mAngles.y = yaw;
                CameraPlaceTarget(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
            }
        }
    } else if (camera->mHeld == 2) {        /* never: that was handled above */
        if (camera->mFlags & kCameraNoRange) {
            CameraFollow(&camera->mTarget, &range, camera->mFlags, camera->mView);
        } else {
            VecClampAround(&camera->mTarget, &gCameraFollowed[view], &range);
        }
        if (flags & kCameraTargetBounds) {
            VecClamp(&camera->mTarget, &camera->mTargetMin, &camera->mTargetMax);
        }
        CameraPlaceEye(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
    }
}

/* One that doesn't follow: what isn't given is made from the rest. */
static void CameraStay(CameraActor* self, s32 flags) {
    Camera* camera = &self->mCamera;
    s32 view = camera->mView;

    if (camera->mHeld == 4) {
        if (flags & kCameraFirstPerson) {
            camera->mAngles = FirstPersonPitch[view];
        }
        CameraPlaceTarget(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
    } else if (camera->mHeld == 1) {
        CameraGetPose(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
    } else if (camera->mHeld == 2) {
        CameraPlaceEye(camera, &camera->mTarget, &camera->mAngles, &camera->mDistance);
    }
}

/* On the way to the values of its other half, see CameraRunCommand. */
static void CameraChange(Camera* camera) {
    Camera* other;
    s32 frames;

    if (gPause) {
        return;
    }
    frames = camera->mOtherNumber;
    if (frames <= 0) {
        CameraFreeOther(camera);
        camera->mFlags &= ~kCameraHasOther;
    } else {
        other = camera->mOther;
        EaseFAllIn(&camera->mEye, &other->mEye, frames, 3);
        EaseFAllIn(&camera->mTarget, &other->mTarget, frames, 3);
        camera->mZoom = EaseFIn(camera->mZoom, other->mZoom, frames);
        camera->mOtherNumber--;
        fn_7F026B44(camera->mView);
    }
}

static void CameraActorUpdate(CameraActor* self) {
    s32 flags;
    Camera* camera;

    if (gCameraWork == NULL) {
        return;
    }
    flags = self->mCamera.mFlags;
    camera = &self->mCamera;
    if (flags & kCameraEnds) {
        fn_7F0259FC(camera);
        ActorEnd(self);
        return;
    }
    if (flags & kCameraIsHeld) {
        ActorEnd(self);
        return;
    }
    if (flags & kCameraMovesOn) {
        camera->mFlags = flags & ~kCameraMovesOn;
    }
    if (camera->mIsOn) {
        if (sFollowedInstead[camera->mView] != NULL) {
            gCameraFollowed[camera->mView] = *sFollowedInstead[camera->mView];
        }
        if (flags & kCameraHasOther) {
            CameraChange(camera);
        } else if (flags & kCameraFollows) {
            CameraMove(self, flags);
        } else {
            CameraStay(self, flags);
        }
    }
}

static void CameraActorEnd(CameraActor* self) {
    fn_7F0259FC(&self->mCamera);
}

enum { kCameraIsThere = 0xFF };

static const s32 sPriorities[] = {0, 3, 6, 8};

static s32 CameraActorRead(CameraActor* self, s32 name) {
    Camera* camera;
    s32 view, priority, started;

    started = 0;
    priority = 0;
    view = 0;
    if (ScriptFind('c')) {
        view = ScriptNextNumber();
    }
    if (ScriptFind('l')) {
        priority = sPriorities[ScriptNextNumber()];
    }
    if (ScriptFind('p')) {
        started = ScriptNextNumber();
    }
    camera = &self->mCamera;
    if (fn_7F024B28(name, view) != NULL) {
        return kCameraIsThere;
    }
    fn_7F02593C(camera, name, view, priority, started);
    return 0;
}

void* NewCameraActor(s32 name) {
    CameraActor* self;
    s32 result = 0;

    if (gCameraWork == NULL) {
        return NULL;
    }
    self = ActorNew(7, 0x2000, sizeof(CameraActor), 0x80);
    if (self == NULL) {
        return NULL;
    }
    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CameraActorUpdate, (ActorFunc)CameraActorEnd);
        result = CameraActorRead(self, name);
        if (result < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    if (result == kCameraIsThere) {
        ActorEnd(self);
    }
    return self;
}

Camera* CameraNew(s32 name, s32 view, s32 priority, u32 started) {
    CameraActor* self;
    Camera* camera = NULL;

    if (gCameraWork == NULL) {
        return NULL;
    }
    if (fn_7F024B28(name, view) != NULL) {
        return NULL;
    }
    self = ActorNew(7, 0x2000, sizeof(CameraActor), 0x80);
    if (self == NULL) {
        return NULL;
    }
    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CameraActorUpdate, (ActorFunc)CameraActorEnd);
        camera = &self->mCamera;
        fn_7F02593C(camera, name, view, priority, started);
    }
    return camera;
}

void* CameraHold(Camera* camera, s32 frames, u32 started) {
    CameraActor* self;
    Camera* copy;

    if (gCameraWork == NULL) {
        return NULL;
    }
    if (gCameraHolder != NULL) {
        ActorEndNowIfAlive(gCameraHolder);
    }
    gCameraHolder = NULL;
    self = ActorNew(7, 0x2000, sizeof(CameraActor), 0x80);
    if (self == NULL) {
        return NULL;
    }
    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CameraActorUpdate, (ActorFunc)CameraActorEnd);
        copy = &self->mCamera;
        *copy = *camera;
        fn_7F02593C(copy, 0xEE3100, copy->mView, copy->mPriority, started);
        gCameraHolder = (Actor*)self;
        gCameraHeld[camera->mView] = frames + 1;
        ViewChange(camera->mView);
        CameraActorUpdate(self);
    }
    return self;
}
