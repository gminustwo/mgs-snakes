#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/System.h"
#include "Game/MenuFont.h"
#include "Game/Monitor.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* What a video recorder writes into its picture: PLAY, STOP or EJECT, the number and place of the surveillance camera, and how long
   the tape has run. */

typedef struct VtrDisplay {
    Actor mActor;                   /* 0x00 */
    s32 mPlay;                      /* 0x30 */
    s32 mStop;                      /* 0x34 */
    s32 mEject;                     /* 0x38 */
    s32 mCamera;                    /* 0x3C */
    s32 mRuns;                      /* 0x40 */
    s32 mSecond;                    /* 0x44  the clock's, when the tape's went on last */
    OSCalendarTime mStart;          /* 0x48 */
    OSCalendarTime mNow;            /* 0x70  the clock, then what mTape shows */
    OSCalendarTime mTape;           /* 0x98 */
    u8 xc0_[0x10];
    MenuFont* mTexts;               /* 0xD0 */
} VtrDisplay;
CHECK_SIZEOF(VtrDisplay, 0xD4);

static OSCalendarTime sTape = {0};  /* goes on where the last display ended */
static Vec sEye;

static s32 VtrMessage(void* actor, s32 message, s32 value) {
    VtrDisplay* self = actor;

    switch (message) {
    case 0:
        break;
    case 1:
        break;
    case 2:
        self->mPlay = 1;
        self->mStop = 0;
        self->mEject = 0;
        self->mCamera = 0;
        break;
    case 3:
        self->mPlay = 0;
        self->mStop = 1;
        self->mEject = 0;
        self->mCamera = 0;
        break;
    case 4:
        self->mPlay = 0;
        self->mStop = 0;
        self->mEject = 1;
        self->mCamera = 0;
        break;
    case 5:
        self->mPlay = 0;
        self->mStop = 0;
        self->mEject = 0;
        self->mCamera = 1;
        break;
    case 6:
        OSTicksToCalendarTime(OSGetTime(), &self->mStart);
        self->mSecond = self->mStart.mSecond;
        self->mRuns = 1;
        break;
    case 7:
        self->mRuns = 0;
        break;
    case 8:
        OSTicksToCalendarTime(OSGetTime(), &self->mStart);
        sTape.mHour = 0;
        sTape.mMinute = 0;
        sTape.mSecond = 0;
        sTape.mMilli = 0;
        self->mTape.mHour = sTape.mHour;
        self->mTape.mMinute = sTape.mMinute;
        self->mTape.mSecond = sTape.mSecond;
        self->mTape.mMilli = sTape.mMilli;
        self->mNow.mMilli = sTape.mMilli;
        self->mNow.mSecond = sTape.mSecond;
        self->mNow.mMinute = sTape.mMinute;
        self->mNow.mHour = sTape.mHour;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void VtrDrawTime(VtrDisplay* self) {
    char text[16];

    if (self->mRuns) {
        OSTicksToCalendarTime(OSGetTime(), &self->mNow);
        self->mTape.mMilli = self->mNow.mMilli;
        if (self->mSecond != self->mNow.mSecond) {
            self->mSecond = self->mNow.mSecond;
            self->mTape.mSecond++;
            if (self->mTape.mSecond >= 60) {
                self->mTape.mSecond = 0;
                self->mTape.mMinute++;
                if (self->mTape.mMinute >= 60) {
                    self->mTape.mMinute = 0;
                    self->mTape.mHour++;
                    if (self->mTape.mHour >= 60) {
                        self->mTape.mHour = 0;
                    }
                }
            }
        }
        self->mNow.mMilli = self->mTape.mMilli;
        self->mNow.mSecond = self->mTape.mSecond;
        self->mNow.mMinute = self->mTape.mMinute;
        self->mNow.mHour = self->mTape.mHour;
    }
    sprintf(text, "%02d:%02d:%02d:%02d", self->mTape.mHour, self->mTape.mMinute, self->mTape.mSecond, self->mTape.mMilli / 10);
    MenuTextPlace(self->mTexts, 1, 10, 35, 0);
    MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
    MenuTextDrawStep(self->mTexts, 1, (u8*)text, 660, 230);
}

static void VtrDrawCamera(VtrDisplay* self) {
    char text[32];
    MonitorView* view;

    if (self->mCamera) {
        sprintf(text, "CAMERA - %c ", (s8)('A' + MonitorNumber()));
        MenuTextPlace(self->mTexts, 1, 10, 77, 0);
        MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
        MenuTextDrawStep(self->mTexts, 1, (u8*)text, 495, 172);
        view = MonitorGetView();
        if (view != NULL) {
            sEye.x = view->mEye.x;
            sEye.y = view->mEye.y;
            sEye.z = view->mEye.z;
        }
        sprintf(text, "X.%.2d Y.%.2d Z.%.2d", (s32)sEye.x, (s32)sEye.y, (s32)sEye.z);
        MenuTextPlace(self->mTexts, 1, 10, 108, 0);
        MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
        MenuTextDrawStep(self->mTexts, 1, (u8*)text, 495, 172);
    }
}

static void VtrDrawPlay(VtrDisplay* self) {
    char text[32];

    if (self->mPlay) {
        sprintf(text, "PLAY");
        MenuTextPlace(self->mTexts, 1, 10, 77, 0);
        MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
        MenuTextDrawStep(self->mTexts, 1, (u8*)text, 495, 172);
    }
}

static void VtrDrawStop(VtrDisplay* self) {
    char text[32];

    if (self->mStop) {
        sprintf(text, "STOP");
        MenuTextPlace(self->mTexts, 1, 10, 77, 0);
        MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
        MenuTextDrawStep(self->mTexts, 1, (u8*)text, 495, 172);
    }
}

static void VtrDrawEject(VtrDisplay* self) {
    char text[32];

    if (self->mEject) {
        sprintf(text, "EJECT");
        MenuTextPlace(self->mTexts, 1, 10, 77, 0);
        MenuTextColor(self->mTexts, 1, 255, 255, 255, 255);
        MenuTextDrawStep(self->mTexts, 1, (u8*)text, 495, 172);
    }
}

static void VtrUpdate(void* self) {
    VtrDrawPlay(self);
    VtrDrawStop(self);
    VtrDrawEject(self);
    VtrDrawCamera(self);
    VtrDrawTime(self);
}

static void VtrEnd(void* actor) {
    VtrDisplay* self = actor;

    sTape.mHour = self->mNow.mHour;
    sTape.mMinute = self->mNow.mMinute;
    sTape.mSecond = self->mNow.mSecond;
    sTape.mMilli = self->mNow.mMilli;
}

static s32 VtrInit(VtrDisplay* self, s32 kind) {
    self->mTexts = NewMenuTexts(0x2000, 0xE0 | kDrawCallAlways | kDrawCallWorld, 8, fn_7F234510(kind));
    if (self->mTexts == NULL) {
        fn_7F275ECC("NewViewVTRDisplay print");
        return -1;
    }
    ActorLink(self, self->mTexts);
    sEye.z = sEye.y = sEye.x = 0.0f;
    self->mPlay = 0;
    self->mStop = 0;
    self->mEject = 0;
    self->mCamera = 0;
    self->mRuns = 1;
    self->mNow.mHour = sTape.mHour;
    self->mNow.mMinute = sTape.mMinute;
    self->mNow.mSecond = sTape.mSecond;
    self->mNow.mMilli = sTape.mMilli;
    self->mTape.mHour = sTape.mHour;
    self->mTape.mMinute = sTape.mMinute;
    self->mTape.mSecond = sTape.mSecond;
    self->mTape.mMilli = sTape.mMilli;
    return 0;
}

void* NewViewVTRDisplay(s32 kind) {
    VtrDisplay* self = ActorNew(10, 0x2000, sizeof(VtrDisplay), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, VtrUpdate, VtrEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (VtrInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, VtrMessage);
    }
    return self;
}
