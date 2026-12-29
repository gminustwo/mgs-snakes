#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Transform.h"
#include "Engine/ViewClear.h"
#include "Game/Camera.h"
#include "Game/ChannelTextures.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/SecondView.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* The small picture in the corner that shows what somebody else sees: the second channel with a camera of its own. The script makes the
   actor, others give it something to show for a while. */

enum {                              /* mFlags */
    kSecondShows = 1,               /* somebody gave it a view, for so long */
    kSecondStays = 2,               /* a message turned it on */
    kSecondShown = 8,               /* goes with kSecondShows */
    kSecondOn = 0x10,               /* by a message */
    kSecondCovered = 0x80           /* SecondViewHide */
};

enum { kHudCovered = 0x20, kHudSecondView = 0x2000 };       /* HudFlagsGet; the first one is a guess */

enum { kDelay = 40 };               /* frames before it zooms */

typedef struct SecondView {
    Actor mActor;                   /* 0x00 */
    Camera* mCamera;                /* 0x30 */
    s32 mFollows;                   /* 0x34  mEyeFrom and mTargetFrom are looked at every frame */
    u32 mFrames;                    /* 0x38 */
    u32 mFrame;                     /* 0x3C */
    f32 mZoom;                      /* 0x40 */
    f32 mZoomEnd;                   /* 0x44 */
    f32 mZoomStep;                  /* 0x48 */
    s32 x4c_;                       /* 0x4C */
    Vec4* mTargetFrom;              /* 0x50 */
    Vec4* mEyeFrom;                 /* 0x54 */
    Vec4 mEye;                      /* 0x58 */
    Vec4 mTarget;                   /* 0x68 */
    s32 mLeft, mTop;                /* 0x78 */
    s32 mRight, mBottom;            /* 0x80 */
    s32 mName;                      /* 0x88  for messages */
    s32 mScript;                    /* 0x8C */
    s32 mFlags;                     /* 0x90 */
    u8 x94_[4];
    s32 mIsCovered;                 /* 0x98  kHudCovered was set */
} SecondView;
CHECK_SIZEOF(SecondView, 0x9C);

static SecondView* sSecondView;     /* 8057F860  NULL: none */

/* A place behind and above somebody who looks that way, or the wall in front of it. */
static void SecondViewBehind(Vec4* eye, Vec4* target, Vec4* from, Vec4* to) {
    Matrix matrix;
    Vec4 way;
    Vec4 offset = {0.0f, 300.0f, -600.0f, 0.0f};

    PSVECSubtract(to, from, &way);
    fn_7F22F07C(&matrix, &way, from);
    TransformSet(&matrix);
    TransformDirections(&offset, &offset, 1);
    PSVECAdd(from, &offset, eye);
    *target = *to;
    if (fn_7F10B744(MapsGrounds(gCurrentMap), target, eye, 15, 0, 0) & 3) {
        Vec4 wall;

        fn_7F10B7C4(&wall);
        *eye = wall;
    }
}

static void SecondViewShow(SecondView* self) {
    Channel* channel = &gChannels[kChannelSecond];
    s32 isChanged = 0;

    if (!(gPause & 2)) {
        if (self->mFrame > kDelay && self->mZoom <= self->mZoomEnd) {
            self->mZoom += self->mZoomStep;
            CameraSetZoom(self->mCamera, self->mZoom);
            isChanged = 1;
        }
        if (self->mFollows != 0) {
            SecondViewBehind(&self->mEye, &self->mTarget, self->mEyeFrom, self->mTargetFrom);
            self->mCamera->mTarget = self->mTarget;
            self->mCamera->mEye = self->mEye;
            isChanged = 1;
        }
    }
    if (isChanged) {
        ViewChange(1);
        SetCameraLookAt(channel, &self->mEye, &self->mTarget, self->mZoom);
    }
    if (channel->mFlags & kChannelMirrored) {
        self->mFlags &= ~(kSecondShows | kSecondShown);
        ViewStop(1);
        HudFlagsClear(kHudSecondView);
        self->mFlags &= ~kSecondCovered;
        if (self->mCamera != NULL) {
            self->mCamera->mIsOn = 0;
        }
    } else if (!(gPause & 2)) {
        if (++self->mFrame > self->mFrames) {
            self->mFlags &= ~(kSecondShows | kSecondShown);
            ViewStop(1);
            HudFlagsClear(kHudSecondView);
            self->mFlags &= ~kSecondCovered;
            ChannelSetOn(1, 0);
            if (self->mCamera != NULL) {
                self->mCamera->mIsOn = 0;
            }
        }
    }
}

static void SecondViewUpdate(SecondView* self) {
    Channel* channel = &gChannels[kChannelSecond];
    Message* message;
    s32 wasOn, isOn;
    s32 count, i;

    if (self->mIsCovered != 0) {
        if (HudFlagsGet(kHudCovered) == 0) {
            self->mIsCovered = 0;
            if (!(channel->mFlags & kChannelMirrored) && (self->mFlags & (kSecondShown | kSecondOn)) && !(self->mFlags & kSecondCovered)) {
                ChannelSetOn(1, 1);
                HudFlagsSet(kHudSecondView);
            }
        } else {
            return;
        }
    } else if (HudFlagsGet(kHudCovered) != 0) {
        if (!(channel->mFlags & kChannelMirrored)) {
            ChannelSetOn(1, 0);
        }
        HudFlagsClear(kHudSecondView);
        self->mIsCovered = 1;
        return;
    }
    if (HudFlagsGet(kHudSecondView) != 0) {
        if (gPause & 2) {
            ChannelSetOn(1, 0);
            HudFlagsClear(kHudSecondView);
            return;
        }
        if ((self->mFlags & (kSecondShown | kSecondOn)) && !(self->mFlags & kSecondCovered)) {
            ChannelSetOn(1, 1);
            HudFlagsSet(kHudSecondView);
        }
    }
    isOn = channel->mFlags;
    wasOn = isOn;
    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        for (i = 0; i < count; i++) {
            isOn = message->mWords[0];
            if (isOn != 0) {
                self->mFlags |= kSecondOn;
            } else {
                self->mFlags &= ~kSecondOn;
            }
            message++;
        }
    }
    if (HudFlagsGet(kHudSecondView) != 0) {
        if (gState->mItem == 12 || gState->mItem == 13) {
            isOn = 0;
            self->mFlags &= ~kSecondOn;
        }
    }
    if (channel->mFlags & kChannelMirrored) {
        self->mFlags &= ~kSecondOn;
    }
    if (HudFlagsGet(kHudCovered) == 0 && wasOn != isOn) {
        if (isOn != 0) {
            HudFlagsSet(kHudSecondView);
            ViewGoOn(1);
            ViewChange(1);
            self->mFlags |= kSecondStays;
            ChannelSetOn(1, 1);
            self->mFlags &= ~kSecondShows;
        } else {
            HudFlagsClear(kHudSecondView);
            ViewStop(1);
            ChannelSetOn(1, 0);
            self->mFlags &= ~(kSecondStays | kSecondCovered);
        }
    }
    if (self->mFlags & kSecondShows) {
        SecondViewShow(self);
    }
}

static void SecondViewEnd(SecondView* self) {
    if (HudFlagsGet(kHudSecondView) != 0) {
        ChannelSetOn(1, 0);
    }
    ViewStop(1);
    if (self->mCamera != NULL) {
        fn_7F0259FC(self->mCamera);
    }
    HudFlagsClear(kHudSecondView);
    sSecondView = NULL;
}

static void SecondViewMakeCamera(SecondView* self, Vec4* eye, Vec4* target) {
    Camera* camera = CameraNew(0, 1, 7, 0xFD);

    self->mCamera = camera;
    CameraSetKind(camera, 1, 2);
    CameraSetZoom(camera, 2.0f);
    camera->mEye = *eye;
    camera->mTarget = *target;
    CameraSetBlend(camera, 1, 1, 0, 0);
}

static void* SecondViewStart(Vec4* eye, Vec4* target, s32 frames, s32 x4c, s32 follows, s32 map, f32 zoom, f32 zoomEnd, f32 zoomStep) {
    SecondView* self = sSecondView;

    if (gState->x13e_ != 0) {
        return NULL;
    }
    if (self == NULL) {
        return NULL;
    }
    if (self->mFlags & kSecondStays) {
        return NULL;
    }
    if (self->mCamera == NULL) {
        SecondViewMakeCamera(self, &lbl_7F493220, &lbl_7F493220);
    }
    self->mFrames = frames;
    self->x4c_ = x4c;
    self->mFollows = follows;
    self->mZoom = zoom;
    self->mZoomEnd = zoomEnd;
    self->mZoomStep = zoomStep;
    self->mEye = *eye;
    self->mTarget = *target;
    self->mEyeFrom = eye;
    self->mTargetFrom = target;
    self->mFrame = 0;
    if (follows != 0) {
        SecondViewBehind(&self->mEye, &self->mTarget, self->mEyeFrom, self->mTargetFrom);
    }
    CameraSetZoom(self->mCamera, zoom);
    self->mCamera->mEye = *eye;
    self->mCamera->mTarget = *target;
    CameraSetBlend(self->mCamera, 1, 1, 0, 0);
    self->mCamera->mIsOn = 1;
    ViewChange(1);
    fn_7F026B44(1);
    SetCameraLookAt(&gChannels[kChannelSecond], &self->mEye, &self->mTarget, self->mZoom);
    self->mFlags |= kSecondShows;
    self->mFlags |= kSecondShown;
    ChannelSetMaps(1, map);
    ChannelSetOn(1, 1);
    ViewGoOn(1);
    HudFlagsSet(kHudSecondView);
    return self;
}

static s32 SecondViewInit(SecondView* self) {
    Channel* channel = &gChannels[kChannelSecond];

    self->mFlags = 0;
    self->mLeft = 376;
    self->mTop = 30;
    self->mRight = 376 + 120;
    self->mBottom = 30 + 104;
    ChannelSetScreen(channel, 376, 30, 120, 104);
    SetCameraLookAt(channel, &lbl_7F493220, &lbl_7F493220, 2.0f);
    return 0;
}

void* NewSecondView(s32 name, s32 script) {
    SecondView* self;

    if (sSecondView != NULL) {
        return NULL;
    }
    self = ActorNew(3, 0x2000, sizeof(SecondView), 0);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SecondViewUpdate, (ActorFunc)SecondViewEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mName = name;
    self->mScript = script;
    self->mIsCovered = HudFlagsGet(kHudCovered) != 0;
    if (SecondViewInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    sSecondView = self;
    return self;
}

/* Hides it while something else is on the screen, */
void fn_7F22ED88(void) {
    SecondView* self = sSecondView;

    if (self != NULL && HudFlagsGet(kHudSecondView) != 0) {
        ChannelSetOn(1, 0);
        HudFlagsClear(kHudSecondView);
        self->mFlags |= kSecondCovered;
    }
}

/* and shows it again. */
void SecondViewUncover(void) {
    SecondView* self = sSecondView;

    if (self != NULL && (self->mFlags & (kSecondShown | kSecondOn)) && HudFlagsGet(kHudCovered) == 0) {
        ChannelSetOn(1, 1);
        HudFlagsSet(kHudSecondView);
        self->mFlags &= ~kSecondCovered;
    }
}

void fn_7F22EE5C(void) {
    SecondView* self = sSecondView;

    if (self != NULL && self->mCamera != NULL) {
        self->mFlags = 0;
        ChannelSetOn(1, 0);
        ViewStop(1);
        HudFlagsClear(kHudSecondView);
    }
}

void* fn_7F22EEB8(Vec4* eye, Vec4* target, s32 frames, s32 x4c, f32 zoom, f32 zoomEnd, f32 zoomStep, s32 map) {
    if (GameStatus(0x78000000) != 0 || HudFlagsGet(kHudCovered) != 0) {
        return NULL;
    }
    return SecondViewStart(eye, target, frames, x4c, 0, map, zoom, zoomEnd, zoomStep);
}

/* For the script: whether somebody's view is shown. */
s32 SecondViewShows(void) {
    s32 result = 0;
    SecondView* self = sSecondView;

    if (self != NULL) {
        s32 shows = 0;

        if ((self->mFlags & kSecondShows) && HudFlagsGet(kHudSecondView) != 0) {
            shows = 1;
        }
        result = shows ? 1 : 0;
    }
    return result;
}
