#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* What a camcorder writes on its picture: the time, the last times it looked (they scroll up), a frame that follows the zoom, the sign that it
   records. For a cutscene. */

enum { kTimes = 5 };

/* The parts of a picture on the screen that are used here (Game/Layout.h). */
typedef struct CamcorderPicture {
    u8 x00_[0x18];
    s32 mFlags;                     /* 0x18  0x8000: not drawn */
    u8 x1c_[4];
    f32 mScale;                     /* 0x20 */
    f32 mPlace;                     /* 0x24 */
    u8 x28_[0xF];
    u8 mAlpha;                      /* 0x37 */
    u8 x38_[0x57];
    u8 x8f_;                        /* 0x8F  another alpha (a guess) */
} CamcorderPicture;
CHECK_SIZEOF(CamcorderPicture, 0x90);

typedef struct Camcorder {
    Actor mActor;                   /* 0x000 */
    s32 mLayout;                    /* 0x030  -1: none */
    s32 mFrames;                    /* 0x034  of the layout */
    s32 mFrame;                     /* 0x038 */
    u8 x3c_[4];
    Camera* mCamera;                /* 0x040 */
    Angles mAngles;                 /* 0x044 */
    OSCalendarTime mTimes[kTimes];  /* 0x04C  the last one is the newest */
    s32 mTick;                      /* 0x114  goes on by two a frame */
    s32 mScrolls;                   /* 0x118  0 or 1, in turns */
    s32 mScroll;                    /* 0x11C  9 to 0: how far down the lines are */
    u8 x120_[4];
    s32 x124_;                      /* 0x124 */
    s32 mBlink;                     /* 0x128 */
    u8 x12c_[8];
    f32 mZoom;                      /* 0x134  the camera's in the last frame */
    f32 mScale;                     /* 0x138  of the frame in the middle: 1, less or more while the zoom changes */
    CamcorderPicture* mFinder;      /* 0x13C */
    CamcorderPicture* mFinderTL;    /* 0x140 */
    CamcorderPicture* mFinderTR;    /* 0x144 */
    CamcorderPicture* mFinderBL;    /* 0x148 */
    CamcorderPicture* mFinderBR;    /* 0x14C */
    CamcorderPicture* mRecord;      /* 0x150 */
    CamcorderPicture* mZoomRight;   /* 0x154 */
    CamcorderPicture* mZoomLeft;    /* 0x158 */
    s32 mFlags;                     /* 0x15C  8: not shown */
    MenuFont* mTexts;               /* 0x160 */
    s32 (*mUpdate)(struct Camcorder* self);     /* 0x164 */
} Camcorder;
CHECK_SIZEOF(Camcorder, 0x168);

static s32 sHeight = 0x80;          /* of the small letters, in sixteenths */

static void CamcorderDrawTimes(Camcorder* self) {
    char text[32];
    s32 i, y, alpha;

    if (self->mFlags & 8) {
        return;
    }
    self->mTick++;
    if (self->mTick++ >= 35) {
        self->mTick = 0;
        self->mScrolls = 1 - self->mScrolls;
    }
    if (self->mScrolls != 0) {
        for (i = 0; i < kTimes - 1; i++) {
            self->mTimes[i] = self->mTimes[i + 1];
        }
        OSTicksToCalendarTime(OSGetTime(), &self->mTimes[kTimes - 1]);
        self->mScroll--;
        if (self->mScroll < 0) {
            self->mScroll = 9;
        }
    }
    y = self->mScroll + 32;
    for (i = 0; i < kTimes; i++) {
        if (y < 48) {
            alpha = 255 - (s32)(255.0f * ((48 - y) / 16.0f));
        } else {
            alpha = 255 - (s32)(255.0f * ((y - 48) / 16.0f));
        }
        if (alpha > 0) {
            sprintf(text, "Surveillance :%02d:%02d:%02d", self->mTimes[i].mHour, self->mTimes[i].mMinute, self->mTimes[i].mSecond);
            MenuTextPlace(self->mTexts, 1, 64, y, 0);
            MenuTextColor(self->mTexts, 1, 163, 211, 156, alpha);
            MenuTextDrawSized(self->mTexts, 1, (u8*)text, sHeight);
        }
        y += 7;
    }
}

static void CamcorderFollowZoom(Camcorder* self) {
    if (self->mZoom == self->mCamera->mZoom) {
        self->mScale -= (self->mScale - 1.0f) / 20.0f;
    } else {
        self->mScale -= ((self->mCamera->mZoom - self->mZoom < 0.0f ? 1.2f : 0.7f) - self->mScale) / 40.0f;
        if (self->mScale < 0.7f) {
            self->mScale = 0.7f;
        }
        if (self->mScale > 1.2f) {
            self->mScale = 1.2f;
        }
    }
    self->mFinder->mScale = self->mScale;
}

static void CamcorderDrawClock(Camcorder* self) {
    OSCalendarTime now;
    char text[16];

    if (self->mFlags & 8) {
        return;
    }
    OSTicksToCalendarTime(OSGetTime(), &now);
    sprintf(text, "%02d:%02d:%02d:%03d", now.mHour, now.mMinute, now.mSecond, now.mMilli);
    MenuTextPlace(self->mTexts, 1, 323, 295, 0);
    MenuTextColor(self->mTexts, 1, 163, 211, 156, 150);
    MenuTextDraw(self->mTexts, 1, (u8*)text);
}

static void CamcorderBlink(Camcorder* self) {
    self->mBlink++;
    if (self->mBlink >= 35) {
        self->mBlink = 0;
        self->mRecord->x8f_ = 255 - self->mRecord->x8f_;
    }
}

static void CamcorderShowZoom(Camcorder* self) {
    f32 place = 50.0f * (self->mCamera->mZoom / 10.0f);

    self->mZoomRight->mPlace = -place;
    self->mZoomRight->mPlace = -place;
    self->mZoomLeft->mPlace = place;
    self->mZoomLeft->mPlace = place;
}

static s32 CamcorderFindPictures(Camcorder* self) {
    s32 i;

    self->mFinder = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0xF31836);
    if (self->mFinder == NULL) {
        fn_7F275ECC("pRangeFinder");
        return -1;
    }
    self->mFinderTL = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0xB0AF23);
    if (self->mFinderTL == NULL) {
        fn_7F275ECC("pRangeFinderTL");
        return -1;
    }
    self->mFinderTR = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x77E76A);
    if (self->mFinderTR == NULL) {
        fn_7F275ECC("pRangeFinderTR");
        return -1;
    }
    self->mFinderBL = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0xAFA39D);
    if (self->mFinderBL == NULL) {
        fn_7F275ECC("pRangeFinderBL");
        return -1;
    }
    self->mFinderBR = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x5676AA);
    if (self->mFinderBR == NULL) {
        fn_7F275ECC("pRangeFinderBR");
        return -1;
    }
    self->mRecord = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x834B4E);
    if (self->mRecord == NULL) {
        fn_7F275ECC("pRecord");
        return -1;
    }
    self->mRecord->mAlpha = 255;
    self->mZoomRight = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0xD73162);
    if (self->mZoomRight == NULL) {
        fn_7F275ECC("pZoomRight");
        return -1;
    }
    self->mZoomLeft = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x73A974);
    if (self->mZoomLeft == NULL) {
        fn_7F275ECC("pZoomLeft");
        return -1;
    }
    for (i = 0; i < kTimes; i++) {
        OSTicksToCalendarTime(OSGetTime(), &self->mTimes[i]);
    }
    return 1;
}

static s32 CamcorderRun(Camcorder* self) {
    self->mCamera = ViewCamera(0);
    CamcorderFollowZoom(self);
    CamcorderDrawClock(self);
    CamcorderBlink(self);
    CamcorderDrawTimes(self);
    CamcorderShowZoom(self);
    CamcorderFollowZoom(self);
    self->mZoom = self->mCamera->mZoom;
    self->mAngles = self->mCamera->mAngles;
    return 0;
}

/* Until the layout has played once. */
static s32 CamcorderBegin(Camcorder* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mFrame = fn_7F2E4DE4(self->mLayout, 0);
        if (CamcorderFindPictures(self) >= 0) {
            self->mUpdate = CamcorderRun;
        }
    }
    return 0;
}

static s32 CamcorderUpdate(Camcorder* self) {
    self->mUpdate(self);
    return 0;
}

static void CamcorderEnd(Camcorder* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 CamcorderInit(Camcorder* self) {
    s32 layout;

    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x9BD4C1, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mScroll = 9;
    self->mScrolls = 0;
    self->mTick = 0;
    self->x124_ = 0;
    self->mScale = 1.0f;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = CamcorderBegin;
    self->mFlags = 4;
    self->mBlink = 0;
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

/* 0: shown, 1: hidden. */
static s32 CamcorderMessage(void* p, s32 message, s32 value) {
    Camcorder* self = p;

    switch (message) {
    case 0: {
        CamcorderPicture* picture;

        self->mFlags &= ~8;
        picture = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (picture == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        picture->mFlags &= ~0x8000;
        break;
    }
    case 1: {
        CamcorderPicture* picture;

        self->mFlags |= 8;
        picture = (CamcorderPicture*)fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (picture == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        picture->mFlags |= 0x8000;
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewCamcorder(void) {
    Camcorder* self = ActorNew(10, 0x2000, sizeof(Camcorder), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CamcorderUpdate, (ActorFunc)CamcorderEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CamcorderInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, CamcorderMessage);
    }
    return self;
}
