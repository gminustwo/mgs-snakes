#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Game/SnakeLook.h"
#include "Game/SoundPlace.h"
#include "Game/ZoomCamera.h"

typedef struct ZoomCamera {
    Actor mActor;                   /* 0x00 */
    Camera* mCamera;                /* 0x30 */
    Camera* mFrom;                  /* 0x34  it looks where this one does */
    Pad* mPad;                      /* 0x38 */
    s32 mKeepsSpeed;                   /* 0x3C  how fast Snake looks round stays as it is */
    s32 mFromName;                  /* 0x40 */
    s32 x44_[2];
    f32 mLeast, mMost;              /* 0x4C */
    f32 mRange;                     /* 0x54  between them */
    f32 mStep;                      /* 0x58 */
} ZoomCamera;
CHECK_SIZEOF(ZoomCamera, 0x5C);

static f32 sZoomNow;                /* 805804A0  not 0: this zoom in place of the player's */

static s32 ZoomPressure(s32 pressure);

void fn_7F27FB98(f32 zoom) {
    sZoomNow = zoom;
}

void fn_7F27FBA4(void) {
    sZoomNow = 0.0f;
}

static void ZoomCameraUpdate(ZoomCamera* self) {
    Camera* camera;
    Pad* pad;
    f32 zoom, left, step, speed;
    s32 pressure;
    u32 buttons;

    if (!self->mFrom->mIsOn) {
        return;
    }
    if (gPause) {
        return;
    }
    camera = self->mCamera;
    camera->mEye = self->mFrom->mEye;
    camera->mTarget = self->mFrom->mTarget;
    camera->mAngles = self->mFrom->mAngles;
    camera->mDistance = self->mFrom->mDistance;
    pad = self->mPad;
    buttons = pad->mButtons;
    zoom = camera->mZoom;
    left = self->mMost - zoom;
    if (left == 0.0f) {
        left = 1.0f;
    }
    step = self->mStep * self->mRange / left;
    if (buttons & kPadCircle) {
        pressure = ZoomPressure(pad->mPressures[5]);
        zoom += step * pressure;
        if (zoom < self->mMost && (gFrames & 6) == 0 && pressure != 0) {
            SoundPlay(0x20, 0x3F, 0x24);
        }
    } else if (buttons & kPadCross) {
        pressure = ZoomPressure(pad->mPressures[6]);
        zoom -= step * pressure;
        if (zoom > self->mLeast && (gFrames & 6) == 0 && pressure != 0) {
            SoundPlay(0x20, 0x3F, 0x24);
        }
    }
    if (zoom > self->mMost) {
        zoom = self->mMost;
    }
    if (zoom < self->mLeast) {
        zoom = self->mLeast;
    }
    if (sZoomNow != 0.0f) {
        camera->mZoom = sZoomNow;
    } else {
        camera->mZoom = zoom;
    }
    if (self->mKeepsSpeed == 0) {       /* the closer it looks, the slower he turns */
        speed = 16.0f - 16.0f * ((zoom - self->mLeast) / self->mRange);
        if (zoom > 20.0f) {
            speed /= 3.0f;
        } else if (zoom > 10.0f) {
            speed *= 0.5f;
        }
        if (speed < 1.0f) {
            if (gFrames & 1) {
                lbl_7F4860D4 = 1;
            } else {
                lbl_7F4860D4 = 0;
            }
        } else {
            lbl_7F4860D4 = speed;
        }
        lbl_7F4860D8 = lbl_7F4860D4;
    }
}

/* How hard the button is pressed, 0 to 255, as 1 or 2. */
static s32 ZoomPressure(s32 pressure) {
    if (pressure >= 90) {
        return pressure / 90;
    }
    return 1;
}

static void ZoomCameraEnd(ZoomCamera* self) {
    fn_7F0259FC(self->mCamera);
    if (self->mCamera != NULL) {
        ViewChange(self->mCamera->mView);
    }
}

static s32 ZoomCameraInit(ZoomCamera* self, s32 name) {
    Camera* camera;

    camera = CameraNew(name, self->mFrom->mView, 2, 0x10);
    self->mCamera = camera;
    if (camera == NULL) {
        return -1;
    }
    CameraSetKind(camera, 1, 2);
    CameraSetBlend(camera, 5, 6, 0, 0);
    CameraCopyPose(camera, self->mFrom);
    camera->mIsOn = 1;
    ViewChange(camera->mView);
    return 0;
}

void* fn_7F27FF9C(Camera** made, Camera* from, Pad* pad, s32 keepsSpeed, f32 least, f32 most, f32 step, s32 name) {
    ZoomCamera* self = ActorNew(7, 0x2000, sizeof(ZoomCamera), 0xA0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ZoomCameraUpdate, (ActorFunc)ZoomCameraEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mKeepsSpeed = keepsSpeed;
        self->mFrom = from;
        self->mFromName = from->mName;
        self->mPad = pad;
        self->mLeast = least;
        self->mMost = most;
        self->mStep = step;
        self->mRange = most - least;
        if (ZoomCameraInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
        *made = self->mCamera;
    }
    return self;
}
