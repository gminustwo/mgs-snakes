#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Nikita.h"
#include "Game/Picture.h"
#include "Game/Situation.h"
#include "Game/StingerSight.h"
#include "Game/Target.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* The display of the Nikita, seen from the missile: a cross that lags behind when it turns, with lines to the edges of the screen, a mark on the
   target that the cross is on, a bar for the time that is left, and two numbers that mean nothing. */

enum {                              /* NikitaDisplay.mFlags; 4 is set, too */
    kDisplayIsHidden = 8,
    kDisplayWasShown = 0x10,        /* a picture of the beginning has been shown */
    kDisplayShows = 0x20            /* the next one is to be shown */
};

typedef struct NikitaDisplay {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    s32 mFrames;                    /* 0x34 */
    s32 mFrame;                     /* 0x38  of the beginning: 0 or 1 */
    s32 x3c_;                       /* 0x3C  6 more every frame */
    Picture* mCross;                /* 0x40 */
    Picture* mLines;                /* 0x44  four lines hang on it: up, down, left, right */
    Picture* mMark;                 /* 0x48 */
    Picture* mPointer;              /* 0x4C  on the scale at the side */
    Picture* mTimeBar;              /* 0x50 */
    Angles mAngles;                 /* 0x54  the camera's in the last frame */
    s32 mNumber1;                   /* 0x5C */
    s32 mNumber2;                   /* 0x60 */
    s32 mFlags;                     /* 0x64 */
    void (*mUpdate)(struct NikitaDisplay* self);    /* 0x68 */
} NikitaDisplay;
CHECK_SIZEOF(NikitaDisplay, 0x6C);

static void NikitaDisplayOpen(NikitaDisplay* self);

#define DEGREES (360.0f / 4069.0f)          /* 4096 was meant */
#define SCREEN (6.0f / 7.0f)                /* 448 lines to 384 */

#define CLAMP(x, least, most)               \
    if ((x) < (least)) {                    \
        (x) = (least);                      \
    } else if ((x) > (most)) {              \
        (x) = (most);                       \
    }

static s32 NikitaDisplayMessage(void* data, s32 message, s32 value) {
    Actor* self = data;

    switch (message) {
    case 2:
    case 0xFF01:
        self->mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static void NikitaDisplayFindPictures(NikitaDisplay* self) {
    Camera* camera = ViewCamera(0);

    self->mCross = fn_7F2E4FB0(self->mLayout, 0x2C28FC);
    self->mLines = fn_7F2E4FB0(self->mLayout, 0x6ACAD9);
    self->mMark = fn_7F2E4FB0(self->mLayout, 0xC31AAB);
    self->mPointer = fn_7F2E4FB0(self->mLayout, 0x3A9DAF);
    self->mTimeBar = fn_7F2E4FB0(self->mLayout, 0xF462A2);
    self->mAngles = camera->mAngles;
}

static void NikitaDisplayMovePointer(NikitaDisplay* self) {
    Camera* camera = ViewCamera(0);
    f32 way;

    way = camera->mAngles.y - self->mAngles.y;
    way *= DEGREES;
    way = 2.0f * 3.1415927f * 50.0f * way / 360.0f;
    CLAMP(way, -10.0f, 10.0f);
    self->mPointer->mPlace.x -= (s32)way;
    if (way != 0.0f) {
        CLAMP(self->mPointer->mPlace.x, 146.0f, 366.0f);
    }
    if (way == 0.0f) {
        self->mPointer->mPlace.x += (256.0f - self->mPointer->mPlace.x) / 20.0f;
    }
}

static void NikitaDisplayMoveCross(NikitaDisplay* self) {
    Camera* camera = ViewCamera(0);
    f32 wayY, wayX;

    wayY = camera->mAngles.x - self->mAngles.x;
    wayX = camera->mAngles.y - self->mAngles.y;
    wayY *= DEGREES;
    wayX *= DEGREES;
    wayY = 2.0f * 3.1415927f * 50.0f * wayY / 360.0f;
    wayX = 2.0f * 3.1415927f * 50.0f * wayX / 360.0f;
    CLAMP(wayX, -10.0f, 10.0f);
    CLAMP(wayY, -10.0f, 10.0f);
    self->mCross->mPlace.x -= (s32)wayX;
    self->mCross->mPlace.y += (s32)wayY;
    if (wayX != 0.0f) {
        CLAMP(self->mCross->mPlace.x, 236.0f, 276.0f);
    }
    if (wayY != 0.0f) {
        CLAMP(self->mCross->mPlace.y, 172.0f, 212.0f);
    }
    if (wayX == 0.0f && wayY == 0.0f) {
        self->mCross->mPlace.x += (256.0f - self->mCross->mPlace.x) / 10.0f;
        self->mCross->mPlace.y += (192.0f - self->mCross->mPlace.y) / 10.0f;
    }
}

/* They end 30 before the cross. */
static void NikitaDisplayMoveLines(NikitaDisplay* self) {
    Picture* line;

    line = self->mLines->mChild;
    line->mLine.mFrom.x = line->mLine.mTo.x = self->mCross->mPlace.x;
    line->mLine.mTo.y = self->mCross->mPlace.y - 30.0f;
    line = line->mNext;
    line->mLine.mFrom.x = line->mLine.mTo.x = self->mCross->mPlace.x;
    line->mLine.mFrom.y = 30.0f + self->mCross->mPlace.y;
    line = line->mNext;
    line->mLine.mTo.x = self->mCross->mPlace.x - 30.0f;
    line->mLine.mFrom.y = line->mLine.mTo.y = self->mCross->mPlace.y;
    line = line->mNext;
    line->mLine.mFrom.x = 30.0f + self->mCross->mPlace.x;
    line->mLine.mFrom.y = line->mLine.mTo.y = self->mCross->mPlace.y;
}

static void NikitaDisplayDrawNumbers(NikitaDisplay* self) {
    f32 x, y;

    if (self->mFlags & kDisplayIsHidden) {
        return;
    }
    if (!(gPause & 6)) {
        self->mNumber1 = (u32)Random() % 90000 + 10000;
        self->mNumber2 = (u32)Random() % 9000 + 1000;
    }
    x = 72.0f + self->mCross->mPlace.x;
    y = SCREEN * (80.0f + self->mCross->mPlace.y);
    fn_7F0B9990(1, (s32)x, (s32)y, 1);
    MenuTextColorCommon(1, 120, 240, 100, 35);
    MenuTextPrintSmall("%05d", self->mNumber1);
    x -= 8.0f;
    y += SCREEN * 20.0f;
    fn_7F0B9990(1, (s32)x, (s32)y, 1);
    MenuTextPrintSmall("%04d", self->mNumber2);
}

/* The first target that the cross is on. The nearer it is, the closer the cross has to be. */
static void NikitaDisplayMarkTarget(NikitaDisplay* self) {
    Target* target;
    Target* next = TargetsFirst();
    Matrix matrix;
    Vec4 size;
    Vec4 low;
    Vec4 middle;
    Vec4 screen;
    Vec4 at;
    f32 range;
    f32 x;
    s32 atX;

    while (next->mNext != NULL) {
        target = next;
        next = next->mNext;
        if (target->mFlags & 0x100) {
            continue;
        }
        if (!(target->mFlags & 0x200)) {
            continue;
        }
        if (target->mFlags & kTargetTurned) {
            MatrixApply(&target->mMatrix, &target->mOffset, &middle);
            matrix = target->mMatrix;
        } else {
            middle = target->mOffset;
            matrix = kIdentity;
        }
        PSVEC4Add(&target->mPosition, &middle, &at);
        MatrixSetPlace(&at, &matrix);
        size = target->mSize;
        size.w = 1.0f;
        PSVEC4Subtract(&lbl_7F493220, &size, &low);
        low.w = 1.0f;
        if (ChannelsMissBoxAll(&matrix, &size, &low) & 1) {
            continue;
        }
        PointToScreen(&screen, &at);
        screen.y = SCREEN * (screen.y - 32.0f);
        range = VecDistance(&at, &ViewGet(0)->mEye);
        range = 0.5f + range / 16000.0f;
        if (range < 1.0f) {
            range = 1.0f;
        }
        if (range > 6.0f) {
            range = 6.0f;
        }
        atX = 20.0f + (x = self->mCross->mPlace.x);
        if (__abs((s32)(screen.x - atX)) < 40.0f * range &&
            __abs((s32)(screen.y - (s32)(20.0f + self->mCross->mPlace.y))) < 40.0f * range) {
            Picture* mark = self->mMark;

            mark->mBox.mFrom.x = 25.0f + x;
            mark->mBox.mTo.x = 58.0f + mark->mBox.mFrom.x;
            mark->mBox.mFrom.y = self->mCross->mPlace.y - 21.0f;
            mark->mBox.mTo.y = 10.0f + mark->mBox.mFrom.y;
            mark->mLine.mColors[0].a = 0x80;
            mark->mChild->a = 0x80;
            mark->mFlags &= ~kPictureUnseen;
            mark->mChild->mFlags &= ~kPictureUnseen;
            mark->mFlags &= ~kPictureUnseen;
            return;
        }
    }
}

static void NikitaDisplayShowTime(NikitaDisplay* self) {
    self->mTimeBar->mWidth = gNikitaTimeLeft * (96.0f / gNikitaTime);
}

/* Out of sight, and from the start again when it comes back. */
static void NikitaDisplayHide(NikitaDisplay* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mFlags |= kDisplayShows;
    self->mFlags &= ~kDisplayWasShown;
    self->mUpdate = NikitaDisplayOpen;
}

static void NikitaDisplayRun(NikitaDisplay* self) {
    Camera* camera = ViewCamera(0);

    NikitaDisplayDrawNumbers(self);
    if (gPause & 6 || self->mFlags & kDisplayIsHidden) {
        return;
    }
    self->mMark->mFlags |= kPictureUnseen;
    NikitaDisplayMovePointer(self);
    NikitaDisplayMoveCross(self);
    NikitaDisplayMoveLines(self);
    NikitaDisplayMarkTarget(self);
    NikitaDisplayShowTime(self);
    self->x3c_ += 6;
    self->mAngles = camera->mAngles;
}

static void NikitaDisplayOpen(NikitaDisplay* self) {
    s32 state = fn_7F2E50A0(self->mLayout);

    if (state == kLayoutMoves) {
        return;
    }
    if (self->mFlags & kDisplayShows) {
        if (state == 0) {
            fn_7F2E4DE4(self->mLayout, self->mFrame);
            self->mFlags |= kDisplayWasShown;
            self->mFlags &= ~kDisplayShows;
        }
    } else if (self->mFlags & kDisplayWasShown) {
        switch (self->mFrame) {
        case 0:
            self->mFrame = 1;
            self->mFlags |= kDisplayShows;
            break;
        case 1:
            NikitaDisplayFindPictures(self);
            self->mUpdate = NikitaDisplayRun;
            break;
        }
        self->mFlags &= ~kDisplayWasShown;
    }
}

static void NikitaDisplayUpdate(NikitaDisplay* self) {
    if (fn_7F2509BC(self->mLayout, 0) > 0) {
        self->mFlags &= ~kDisplayIsHidden;
    } else {
        self->mFlags |= kDisplayIsHidden;
    }
    if (SituationFlagsGet(2)) {
        NikitaDisplayHide(self);
    }
    self->mUpdate(self);
}

static void NikitaDisplayEnd(NikitaDisplay* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 NikitaDisplayInit(NikitaDisplay* self) {
    ActorSetMessage(self, NikitaDisplayMessage);
    self->mLayout = fn_7F2E4AE4(0x1C5D4, 0, 0, 0);
    if (self->mLayout < 0) {
        return -1;
    }
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = NikitaDisplayOpen;
    self->x3c_ = 0;
    self->mNumber1 = 0;
    self->mNumber2 = 0;
    self->mFlags = kDisplayShows | 4;
    return 0;
}

void* fn_7F2565A4(void) {
    NikitaDisplay* self = ActorNew(10, 0x2000, sizeof(NikitaDisplay), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)NikitaDisplayUpdate, (ActorFunc)NikitaDisplayEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (NikitaDisplayInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
