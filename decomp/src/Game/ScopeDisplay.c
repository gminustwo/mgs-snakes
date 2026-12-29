#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Sights.h"
#include "Game/Situation.h"
#include "Game/StingerSight.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The display of the item SCOPE: the crosshair's box, two dots and a line lag behind when the camera turns, two rows of frames run towards the
   middle with the zoom, bars move with the direction, and the numbers of a compass go by at the bottom. */

enum {
    kNumbers = 16,
    kFrames = 4,                    /* on each side */
    kBars = 8,
    kFont = 2
};

enum { kScopeIsHidden = 8 };

typedef struct ScopeNumber {
    s32 x0_;
    f32 mX;                         /* 0x04  pixels */
    u8 x8_[0x1C];
} ScopeNumber;
CHECK_SIZEOF(ScopeNumber, 0x24);

typedef struct ScopeDisplay {
    Actor mActor;                   /* 0x000 */
    s32 mLayout;                    /* 0x030  -1: none */
    s32 mFrames;                    /* 0x034  of the layout's beginning */
    s32 mFrame;                     /* 0x038 */
    u8 x3c_[4];
    Picture* mZoomGraph;            /* 0x040  as wide as the zoom is far */
    Picture* mLeft[kFrames];        /* 0x044 */
    Picture* mRight[kFrames];       /* 0x054 */
    Picture* mDotBelow;             /* 0x064 */
    Picture* mDotAbove;             /* 0x068 */
    Picture* mBars[kBars];          /* 0x06C */
    Picture* mBox;                  /* 0x08C */
    Picture* mLine;                 /* 0x090 */
    f32 mZoom;                      /* 0x094  the camera's in the last frame */
    f32 mBoxSize;                   /* 0x098 */
    f32 mGraphScale;                /* 0x09C */
    Camera* mCamera;                /* 0x0A0 */
    Vec4 mBarPlaces[kBars];         /* 0x0A4  where they began, not used here */
    ScopeNumber mNumbers[kNumbers]; /* 0x124 */
    Angles mAngles;                 /* 0x364  the camera's in the last frame */
    s32 mLeftCount;                 /* 0x36C */
    s32 mRightCount;                /* 0x370 */
    f32 mSize;                      /* 0x374 */
    s32 mFlags;                     /* 0x378 */
    MenuFont* mTexts;               /* 0x37C */
    s32 (*mUpdate)(struct ScopeDisplay* self);      /* 0x380 */
} ScopeDisplay;
CHECK_SIZEOF(ScopeDisplay, 0x384);

static s32 ScopeDisplayOpen(ScopeDisplay* self);

#define DEGREES (360.0f / 4096.0f)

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

static s32 ScopeDisplayFindPictures(ScopeDisplay* self) {
    Picture* picture;
    Camera* camera;
    s32 i, name;

    camera = ViewCamera(0);
    self->mZoomGraph = fn_7F2E4FB0(self->mLayout, 0xE42345);
    if (self->mZoomGraph == NULL) {
        fn_7F275ECC("zoom_graph_prog");
        return -1;
    }
    picture = fn_7F2E4FB0(self->mLayout, 0x7CF935);
    if (picture == NULL) {
        fn_7F275ECC("graph_r");
        return -1;
    }
    for (i = self->mRightCount; i < kFrames; i++) {
        self->mRight[i] = fn_7F2E20A8(picture);
        if (self->mRight[i] == NULL) {
            return -1;
        }
        self->mRightCount++;
    }
    picture->mFlags |= kPictureUnseen;
    picture = fn_7F2E4FB0(self->mLayout, 0x7CF92F);
    if (picture == NULL) {
        fn_7F275ECC("graph_l");
        return -1;
    }
    for (i = self->mLeftCount; i < kFrames; i++) {
        self->mLeft[i] = fn_7F2E20A8(picture);
        if (self->mLeft[i] == NULL) {
            return -1;
        }
        self->mLeftCount++;
    }
    picture->mFlags |= kPictureUnseen;
    self->mDotBelow = fn_7F2E4FB0(self->mLayout, 0xB0D4A8);
    if (self->mDotBelow == NULL) {
        fn_7F275ECC("center_dot_b");
        return -1;
    }
    self->mDotAbove = fn_7F2E4FB0(self->mLayout, 0xB0D4BA);
    if (self->mDotAbove == NULL) {
        fn_7F275ECC("center_dot_t");
        return -1;
    }
    self->mBox = fn_7F2E4FB0(self->mLayout, 0xAA0CAD);
    if (self->mBox == NULL) {
        fn_7F275ECC("center_box_dummy");
        return -1;
    }
    self->mLine = fn_7F2E4FB0(self->mLayout, 0x396DE8);
    if (self->mLine == NULL) {
        fn_7F275ECC("center_line");
        return -1;
    }
    for (i = 0, name = 0xFDD1A4; i < kBars; name++, i++) {
        self->mBars[i] = fn_7F2E4FB0(self->mLayout, name);
        if (self->mBars[i] == NULL) {
            fn_7F275ECC("8bar_prog");
            return -1;
        }
    }
    for (i = 0; i < kBars; i++) {
        self->mBarPlaces[i].x = 0.0f;
        self->mBarPlaces[i].y = self->mBars[i]->mPlace.y;
        self->mBarPlaces[i].z = 0.0f;
        self->mBarPlaces[i].w = 0.0f;
    }
    for (i = 0; i < kFrames; i++) {
        self->mLeft[i]->mBox.mFrom.x += (i - 1) * 13;
        self->mLeft[i]->mBox.mTo.x += (i - 1) * 13;
        self->mLeft[i]->mBox.mFrom.y += (i - 1) * 6;
        self->mLeft[i]->mBox.mTo.y -= (i - 1) * 6;
        self->mRight[i]->mBox.mFrom.x -= (i - 1) * 13;
        self->mRight[i]->mBox.mTo.x -= (i - 1) * 13;
        self->mRight[i]->mBox.mFrom.y += (i - 1) * 6;
        self->mRight[i]->mBox.mTo.y -= (i - 1) * 6;
    }
    for (i = 0; i < kNumbers; i++) {
        self->mNumbers[i].mX = 8.0f + i * 30;
    }
    self->mGraphScale = 81.0f / (21.5f * self->mSize);
    self->mAngles = camera->mAngles;
    self->mZoom = camera->mZoom;
    return 0;
}

static void ScopeDisplayMoveBox(ScopeDisplay* self) {
    Vec4 v;                         /* x, y: how far the camera turned, degrees; w, z: how far this moves */
    Vec4 way;
    Vec4 to;

    v.x = self->mCamera->mAngles.x - self->mAngles.x;
    v.y = self->mCamera->mAngles.y - self->mAngles.y;
    v.x *= DEGREES;
    v.y *= DEGREES;
    v.z = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * v.x / 360.0f;
    v.w = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * v.y / 360.0f;
    CLAMP_BOTH(v.z, 1.0f);
    CLAMP_BOTH(v.w, 1.0f);
    self->mBox->mPlace.x -= (s32)v.w;
    self->mBox->mPlace.y += (s32)v.z;
    if (v.z) {
        CLAMP(self->mBox->mPlace.y, 172.0f, 192.0f);
    }
    if (v.w) {
        CLAMP(self->mBox->mPlace.x, 246.0f, 266.0f);
    }
    if (v.z == 0.0f && v.w == 0.0f) {
        v.x = self->mBox->mPlace.x;
        v.y = self->mBox->mPlace.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 256.0f;
        to.y = 182.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 0.25f);
        self->mBox->mPlace.x += way.x;
        self->mBox->mPlace.y += way.y;
    }
    if (self->mZoom == self->mCamera->mZoom) {
        f32 more = (1.0f - self->mBoxSize) / 4.0f;

        self->mBoxSize += more;
    } else {
        self->mBoxSize += ((self->mCamera->mZoom - self->mZoom < 0.0f ? 1.125f : 0.906f) - self->mBoxSize) / 10.0f;
        CLAMP(self->mBoxSize, 0.906f, 1.125f);
    }
    self->mBox->x20_ = self->mBoxSize;
}

/* The two dots go apart when the camera turns to a side. */
static void ScopeDisplayMoveDots(ScopeDisplay* self) {
    Vec4 v;                         /* x, y: degrees; w, z: pixels */
    Vec4 way;
    Vec4 to;

    v.x = self->mCamera->mAngles.x - self->mAngles.x;
    v.y = self->mCamera->mAngles.y - self->mAngles.y;
    v.x *= DEGREES;
    v.y *= DEGREES;
    v.z = 2.0f * 3.1415927f * (50.0f * self->mCamera->mZoom) * v.y / 360.0f;
    v.w = 2.0f * 3.1415927f * (50.0f * self->mCamera->mZoom) * v.x / 360.0f;
    CLAMP_BOTH(v.z, 1.0f);
    CLAMP_BOTH(v.w, 1.0f);
    self->mDotAbove->mAt.x -= v.z;
    self->mDotAbove->mAt.y -= v.w;
    self->mDotBelow->mAt.x += v.z;
    self->mDotBelow->mAt.y -= v.w;
    self->mLine->mBox.mFrom.y -= v.w;
    self->mLine->mBox.mTo.y -= v.w;
    if (v.z) {
        CLAMP(self->mDotAbove->mAt.x, 244.0f, 264.0f);
        CLAMP(self->mDotBelow->mAt.x, 244.0f, 264.0f);
    }
    if (v.w) {
        CLAMP(self->mDotAbove->mAt.y, 162.0f, 182.0f);
        CLAMP(self->mDotBelow->mAt.y, 173.0f, 193.0f);
        if (self->mLine->mBox.mFrom.y < 172.0f) {
            self->mLine->mBox.mFrom.y = 172.0f;
            self->mLine->mBox.mTo.y = 172.0f;
        }
        if (self->mLine->mBox.mFrom.y > 192.0f) {
            self->mLine->mBox.mFrom.y = 192.0f;
            self->mLine->mBox.mTo.y = 192.0f;
        }
    }
    if (v.z == 0.0f && v.w == 0.0f) {
        v.x = self->mDotAbove->mAt.x;
        v.y = self->mDotAbove->mAt.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 254.0f;
        to.y = 172.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 1.0f / 6.0f);
        self->mDotAbove->mAt.x += way.x;
        self->mDotAbove->mAt.y += way.y;
        self->mLine->mBox.mFrom.y += way.y;
        self->mLine->mBox.mTo.y += way.y;
        v.x = self->mDotBelow->mAt.x;
        v.y = self->mDotBelow->mAt.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 254.0f;
        to.y = 183.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 1.0f / 6.0f);
        self->mDotBelow->mAt.x += way.x;
        self->mDotBelow->mAt.y += way.y;
    }
}

static void ScopeDisplayDrawNumbers(ScopeDisplay* self) {
    char text[8];
    f32 turn;
    f32 step;
    f32 y;
    s32 i, alpha;

    if (self->mFlags & kScopeIsHidden) {
        return;
    }
    if (gPause & 6) {
        step = 0.0f;
    } else {
        turn = self->mCamera->mAngles.y - self->mAngles.y;
        turn *= DEGREES;
        step = 200.0f * 3.1415927f * turn / 360.0f;
        CLAMP_BOTH(step, 4.0f);
    }
    MenuTextBlendCommon(0x48);
    y = 338.0f;
    for (i = 0; i < kNumbers; i++) {
        self->mNumbers[i].mX += step;
        if (self->mNumbers[i].mX > 496.0f) {
            f32 middle = 256.0f;

            self->mNumbers[i].mX = self->mNumbers[i].mX - 496.0f + middle - 240.0f;
        }
        if (self->mNumbers[i].mX < 16.0f) {
            f32 middle = 256.0f;

            self->mNumbers[i].mX = self->mNumbers[i].mX - 16.0f + middle + 240.0f;
        }
        alpha = 48 - (s32)AbsF(self->mNumbers[i].mX - 256.0f) / 2;
        if (alpha > 0) {
            f32 x = self->mNumbers[i].mX;

            sprintf(text, "%02d", (i + 8) % kNumbers);
            MenuTextPlace(self->mTexts, kFont, (s32)x, (s32)y, 0);
            MenuTextColor(self->mTexts, kFont, 180, 250, 90, alpha);
            MenuTextDrawHalf(self->mTexts, kFont, (u8*)text);
        }
    }
}

static void ScopeDisplayShowZoom(ScopeDisplay* self) {
    self->mZoomGraph->mWidth = (self->mCamera->mZoom - 2.0f) * self->mGraphScale;
    self->mZoomGraph->mWidth = self->mZoomGraph->mWidth > 81.0f ? 81.0f : self->mZoomGraph->mWidth;
}

static void ScopeDisplayDrawAngles(ScopeDisplay* self) {
    char text[16];
    f32 x, y;

    if (self->mFlags & kScopeIsHidden) {
        return;
    }
    sprintf(text, "%04d %04d", self->mCamera->mAngles.x & 0x7FF, self->mCamera->mAngles.y & 0x7FF);
    x = 378.0f;
    y = 80.0f;
    MenuTextPlace(self->mTexts, kFont, (s32)x, (s32)y, 0);
    MenuTextColor(self->mTexts, kFont, 180, 250, 90, 80);
    MenuTextDrawHalf(self->mTexts, kFont, (u8*)text);
}

/* The frames at the sides run in or out while the zoom changes, and get higher towards the edges. */
static void ScopeDisplayMoveFrames(ScopeDisplay* self) {
    f32 step = 0.0f;
    f32 part;
    s32 i;

    if (self->mCamera->mZoom == self->mZoom) {
        return;
    }
    if (self->mCamera->mZoom > self->mZoom) {
        step = 1.0f;
    }
    if (self->mCamera->mZoom < self->mZoom) {
        step = -1.0f;
    }
    for (i = 0; i < kFrames; i++) {
        self->mLeft[i]->mBox.mFrom.x += step;
        self->mLeft[i]->mBox.mTo.x = self->mLeft[i]->mBox.mFrom.x;
        self->mRight[i]->mBox.mFrom.x -= step;
        self->mRight[i]->mBox.mTo.x = self->mRight[i]->mBox.mFrom.x;
        if (self->mLeft[i]->mBox.mFrom.x < -11.0f) {
            self->mLeft[i]->mBox.mFrom.x = 42.0f;
            self->mLeft[i]->mBox.mTo.x = 42.0f;
            self->mRight[i]->mBox.mFrom.x = 470.0f;
            self->mRight[i]->mBox.mTo.x = 470.0f;
        }
        if (self->mLeft[i]->mBox.mFrom.x > 42.0f) {
            self->mLeft[i]->mBox.mFrom.x = -11.0f;
            self->mLeft[i]->mBox.mTo.x = -11.0f;
            self->mRight[i]->mBox.mFrom.x = 521.0f;
            self->mRight[i]->mBox.mTo.x = 521.0f;
        }
        part = 20.0f * ((self->mLeft[i]->mBox.mFrom.x - 13.0f) / 56.0f);
        self->mLeft[i]->mBox.mFrom.y = 52.0f + part;
        self->mLeft[i]->mBox.mTo.y = 318.0f - part;
        self->mRight[i]->mBox.mFrom.y = 52.0f + part;
        self->mRight[i]->mBox.mTo.y = 318.0f - part;
    }
}

static void ScopeDisplayMoveBars(ScopeDisplay* self) {
    f32 to, now, y;
    s32 i;

    for (i = 0; i < kBars; i++) {
        now = self->mBars[i]->mPlace.y;
        to = 308.0f - (self->mAngles.x + (self->mAngles.y & 0xFFF) * i / (9 - i)) % 116;
        if (AbsF(self->mBoxSize - 1.0f) >= 0.01f) {
            to += rand() % 64;
        }
        to *= 6.0f / 7.0f;
        y = EaseFBy8(now, to);
        if (y < 182.0f) {
            y = 182.0f;
        }
        if (y >= 292.0f) {
            y = 292.0f;
        }
        self->mBars[i]->mPlace.y = y;
    }
}

/* Out of sight, and from the start again when it comes back. */
static void ScopeDisplayHide(ScopeDisplay* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    if (all == NULL) {
        fn_7F275ECC("Root");
        return;
    }
    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = ScopeDisplayOpen;
}

static s32 ScopeDisplayRun(ScopeDisplay* self) {
    self->mCamera = ViewCamera(0);
    ScopeDisplayDrawNumbers(self);
    ScopeDisplayDrawAngles(self);
    if (gPause & 6) {
        return 0;
    }
    ScopeDisplayMoveBox(self);
    ScopeDisplayMoveDots(self);
    ScopeDisplayShowZoom(self);
    ScopeDisplayMoveFrames(self);
    ScopeDisplayMoveBars(self);
    self->mZoom = self->mCamera->mZoom;
    self->mAngles = self->mCamera->mAngles;
    return 0;
}

static s32 ScopeDisplayOpen(ScopeDisplay* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (ScopeDisplayFindPictures(self) >= 0) {
            self->mUpdate = ScopeDisplayRun;
        }
    }
    return 0;
}


static s32 ScopeDisplayUpdate(ScopeDisplay* self) {
    if (SituationFlagsGet(0x80)) {
        ScopeDisplayHide(self);
        return -1;
    }
    if (lbl_805732DC == 0) {
        if (fn_7F2509BC(self->mLayout, 0) > 0) {
            self->mFlags &= ~kScopeIsHidden;
        } else {
            self->mFlags |= kScopeIsHidden;
        }
    }
    self->mUpdate(self);
    return 0;
}

static void ScopeDisplayEnd(ScopeDisplay* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 ScopeDisplayInit(ScopeDisplay* self) {
    s32 layout;

    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x634A6C, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mLeftCount = 0;
    self->mRightCount = 0;
    self->mBoxSize = 1.0f;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = ScopeDisplayOpen;
    self->mFlags = 4;
    self->mFlags &= ~kScopeIsHidden;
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

static s32 ScopeDisplayMessage(ScopeDisplay* self, s32 message, s32 value) {
    Picture* all;

    switch (message) {
    case 0:
        self->mFlags &= ~kScopeIsHidden;
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags &= ~kPictureUnseen;
        break;
    case 1:
        self->mFlags |= kScopeIsHidden;
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags |= kPictureUnseen;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewScopeDisplay(f32 size) {
    ScopeDisplay* self = ActorNew(10, 0x2000, sizeof(ScopeDisplay), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScopeDisplayUpdate, (ActorFunc)ScopeDisplayEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mSize = size;
    if (ScopeDisplayInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    if (lbl_805732DC) {
        ActorSetMessage(self, (ActorMessageFunc)ScopeDisplayMessage);
    }
    return self;
}
