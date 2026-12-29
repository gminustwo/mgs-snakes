#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Shutter.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/StingerSight.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What Snake sees when he looks through the camera: a horizon that lags behind when he looks up or down, a cross that tilts when he turns, another
   one that swells and shrinks with the zoom, and numbers: the zoom and the angles. */

/* A picture that can be turned and scaled. */
typedef struct TurnedPicture {
    u8 x00_[0x84];
    f32 mX, mY;                     /* 0x84 */
    f32 mWidth, mHeight;            /* 0x8C */
    u8 x94_[0xC];
    f32 mAngle;                     /* 0xA0 */
} TurnedPicture;

enum { kDisplayIsHidden = 8 };                              /* CameraDisplay.mFlags; 4 is set, too */
enum { kModeHidden = 8, kModeShown = 0x10 };                /* mMode */

typedef struct CameraDisplay {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30  -1: none */
    s32 mFrames;                    /* 0x34 */
    s32 mFrame;                     /* 0x38 */
    u8 x3c_[4];
    Picture* mHorizon;              /* 0x40 */
    u8 x44_[4];
    Picture* mSmallCross;           /* 0x48 */
    TurnedPicture* mCross;          /* 0x4C */
    f32 mScale;                     /* 0x50  mSmallCross's */
    f32 mZoom;                      /* 0x54  the camera's in the last frame */
    Angles mAngles;                 /* 0x58  and its angles */
    f32 mMost;                      /* 0x60  the zoom's bounds (a guess); not used */
    f32 mLeast;                     /* 0x64 */
    u8 mMode;                       /* 0x68  kModeHidden...: what the message 2 said */
    u8 mIsStopped;                  /* 0x69 */
    s32 mFlags;                     /* 0x6C */
    MenuFont* mTexts;               /* 0x70 */
    s32 (*mUpdate)(struct CameraDisplay* self);     /* 0x74 */
} CameraDisplay;
CHECK_SIZEOF(CameraDisplay, 0x78);

static s32 CameraDisplayOpen(CameraDisplay* self);

#define DEGREES (360.0f / 4069.0f)          /* 4096 was meant */
#define PI_CLOSE 3.1415937f

/* no farther from 0 than that */
#define CLAMP_BOTH(x, most)                 \
    if (((x) < 0.0f ? -1 : 1) < 0) {        \
        if ((x) < -(most)) {                \
            (x) = -(most);                  \
        }                                   \
    } else {                                \
        if ((x) > (most)) {                 \
            (x) = (most);                   \
        }                                   \
    }

#define CLAMP(x, least, most)               \
    if ((x) < (least)) {                    \
        (x) = (least);                      \
    }                                       \
    if ((x) > (most)) {                     \
        (x) = (most);                       \
    }

static s32 CameraDisplayMessage(CameraDisplay* self, s32 message, s32 value) {
    Picture* all;

    switch (message) {
    case 2:
        if (value == 8) {
            if (!(self->mFlags & kDisplayIsHidden)) {
                all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
                if (all == NULL) {
                    fn_7F275ECC("root");
                    return -1;
                }
                all->mFlags |= kPictureUnseen;
            }
            self->mMode = kModeHidden;
        } else {
            if (!(self->mFlags & kDisplayIsHidden)) {
                all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
                if (all == NULL) {
                    fn_7F275ECC("root");
                    return -1;
                }
                all->mFlags &= ~kPictureUnseen;
            }
            self->mIsStopped = 0;
            self->mMode = kModeShown;
        }
        break;
    case 8:
        self->mIsStopped = 1;
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static s32 CameraDisplayFindPictures(CameraDisplay* self) {
    Camera* camera = ViewCamera(0);

    self->mCross = (TurnedPicture*)fn_7F2E4FB0(self->mLayout, 0x351E76);
    if (self->mCross == NULL) {
        fn_7F275ECC("center_curs");
        return -1;
    }
    self->mCross->mWidth = 4.0f;
    self->mCross->mHeight = 44.0f;
    self->mCross->mX = 0.0f;
    self->mCross->mY = 0.0f;
    self->mSmallCross = fn_7F2E4FB0(self->mLayout, 0x23639F);
    if (self->mSmallCross == NULL) {
        fn_7F275ECC("center_s_curs");
        return -1;
    }
    self->mHorizon = fn_7F2E4FB0(self->mLayout, 0xC6F8B3);
    if (self->mHorizon == NULL) {
        fn_7F275ECC("horizon");
        return -1;
    }
    self->mAngles = camera->mAngles;
    return 0;
}

static void CameraDisplayMoveHorizon(CameraDisplay* self) {
    Vec4 v;                         /* x: how far the camera turned, degrees; w: how far this moves */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);

    v.x = camera->mAngles.x - self->mAngles.x;
    v.x *= DEGREES;
    v.w = 2.0f * 3.1415927f * 1000.0f * v.x / 360.0f;
    CLAMP_BOTH(v.w, 10.0f);
    self->mHorizon->mPlace.y -= (s32)v.w;
    if (v.w) {
        CLAMP(self->mHorizon->mPlace.y, -20.0f, 20.0f);
    }
    if (v.w == 0.0f) {
        v.x = 0.0f;
        v.y = self->mHorizon->mPlace.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 0.0f;
        to.y = 0.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 0.05f);
        self->mHorizon->mPlace.y += way.y;
    }
}

static void CameraDisplayScaleCross(CameraDisplay* self) {
    Camera* camera = ViewCamera(0);
    Picture* cross = self->mSmallCross;
    f32 way;

    if (self->mZoom == camera->mZoom) {
        way = (1.0f - self->mScale) / 4.0f;
        self->mScale += way;
    } else {
        self->mScale += ((camera->mZoom - self->mZoom < 0.0f ? 1.125f : 0.906f) - self->mScale) / 10.0f;
        CLAMP(self->mScale, 0.906f, 1.125f);
    }
    cross->x20_ = self->mScale;
    cross->mFlags &= ~kPictureUnseen;
}

static void CameraDisplayTurnCross(CameraDisplay* self) {
    Vec4 v;                         /* x: how far the camera turned, then how far this does, degrees */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);
    TurnedPicture* cross = self->mCross;

    camera = ViewCamera(0);
    v.x = camera->mAngles.y - self->mAngles.y;
    v.x *= DEGREES;
    v.x = 2.0f * 3.1415927f * (1000.0f * camera->mZoom) * v.x / 360.0f;
    CLAMP_BOTH(v.x, 10.0f);
    cross->mAngle -= PI_CLOSE * v.x / 360.0f;
    if (v.x) {
        CLAMP(cross->mAngle, -15.0f * PI_CLOSE / 180.0f, 15.0f * PI_CLOSE / 180.0f);
    }
    if (v.x == 0.0f) {
        v.x = cross->mAngle;
        v.y = 0.0f;
        v.z = 0.0f;
        v.w = 0.0f;
        to = lbl_7F493220;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 0.1f);
        cross->mAngle += way.x;
    }
}

static void CameraDisplayDrawNumbers(CameraDisplay* self) {
    char text[16];
    f32 x, y;
    Camera* camera = ViewCamera(0);

    sprintf(text, "%04d", (s32)(100.0f * (camera->mZoom - 1.0f)));
    x = 298.0f;
    y = 221.0f;
    MenuTextPlace(self->mTexts, 2, (s32)x, (s32)y, 0);
    MenuTextColor(self->mTexts, 2, 180, 250, 90, 60);
    MenuTextDrawHalf(self->mTexts, 2, (u8*)text);
    sprintf(text, "%04d %04d", camera->mAngles.x % 6000, camera->mAngles.y % 6000);
    x = 384.0f;
    y = 350.0f;
    MenuTextPlace(self->mTexts, 2, (s32)x, (s32)y, 0);
    MenuTextColor(self->mTexts, 2, 180, 250, 90, 60);
    MenuTextDrawHalf(self->mTexts, 2, (u8*)text);
}

/* Out of sight, and from the start again when it comes back. */
static void CameraDisplayHide(CameraDisplay* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    if (all == NULL) {
        fn_7F275ECC("root");
        return;
    }
    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = CameraDisplayOpen;
}

static s32 CameraDisplayRun(CameraDisplay* self) {
    Camera* camera = ViewCamera(0);

    if ((self->mIsStopped & 0xFF) == 1 || self->mFlags & kDisplayIsHidden) {
        return 1;
    }
    CameraDisplayDrawNumbers(self);
    if (gPause & 6) {
        return 1;
    }
    CameraDisplayScaleCross(self);
    CameraDisplayTurnCross(self);
    CameraDisplayMoveHorizon(self);
    self->mZoom = camera->mZoom;
    self->mAngles = camera->mAngles;
    return 0;
}

static s32 CameraDisplayOpen(CameraDisplay* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames - 1) {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            fn_7F2E4DE4(self->mLayout, self->mFrame);
            self->mFrame++;
        }
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (CameraDisplayFindPictures(self) < 0) {
            return -1;
        }
        ActorSendToOwner(self, 1, 0);
        self->mUpdate = CameraDisplayRun;
    }
    return 0;
}

static void CameraDisplayUpdate(CameraDisplay* self) {
    if (SituationFlagsGet(1)) {
        CameraDisplayHide(self);
        return;
    }
    if (fn_7F2509BC(self->mLayout, self->mMode >> 3 & 1) > 0) {
        self->mFlags &= ~kDisplayIsHidden;
    } else {
        self->mFlags |= kDisplayIsHidden;
    }
    if ((self->mMode & 0xFF) != kModeHidden) {
        self->mUpdate(self);
    }
}

static void CameraDisplayEnd(CameraDisplay* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 CameraDisplayInit(CameraDisplay* self) {
    s32 layout;

    ActorSetMessage(self, (ActorMessageFunc)CameraDisplayMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x19CCD, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mScale = 1.0f;
    self->mZoom = 2.0f;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mIsStopped = 0;
    self->mFlags = 4;
    self->mUpdate = CameraDisplayOpen;
    if (GameStatus(0x78000000)) {
        self->mTexts = NewMenuTexts(0x2000, 0x80E1, 4, 0x90);
    } else {
        self->mTexts = NewMenuTexts(0x2000, 2, 2, 0);
    }
    if (self->mTexts == NULL) {
        fn_7F275ECC("menu print");
        return -1;
    }
    ActorLink(self, self->mTexts);
    return 0;
}

void* fn_7F25758C(f32 least, f32 most) {
    CameraDisplay* self = ActorNew(10, 0x2000, sizeof(CameraDisplay), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)CameraDisplayUpdate, (ActorFunc)CameraDisplayEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mMost = most;
    self->mLeast = least;
    if (CameraDisplayInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
