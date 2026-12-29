#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/gcn_dgd.h"
#include "Game/HudFlags.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* While the camera is under water the whole picture wavers and has a color: it is copied and drawn again as a net whose points take their
   colors from places that wander about (Game/ScreenRipple.c is the same without water). When the camera comes up, the water runs off,
   away from what is above. */

enum { kColumns = 12, kRows = 12, kStripPoints = 2 * kColumns, kStrips = kRows - 1, kWidth = 512, kHeight = 448 };

enum {                              /* UnderwaterView.mState */
    kViewDry,                       /* not drawn */
    kViewDives,                     /* it begins to waver */
    kViewUnder,
    kViewRises                      /* for one frame */
};

enum { kPassAppear, kPassSettle, kPassRunOff };                     /* ViewPass */
enum { kCameraUnder = 1, kCameraAbove = 3 };                        /* ViewCheckCamera */

typedef struct WaterPoint {
    f32 x, y;                       /* 0x00  on the screen, from its middle */
    s16 x8_, xa_;                   /* 0x08  -1 */
    s16 mPhaseX, mPhaseY;           /* 0x0C  -515 to 515 */
    f32 mStrength;                  /* 0x10  0 to 1 */
    f32 mScreenX, mScreenY;         /* 0x14  sixteenths of a pixel */
    f32 u, v;                       /* 0x1C  4096: the whole picture */
    s16 r, g, b, a;                 /* 0x24 */
} WaterPoint;
CHECK_SIZEOF(WaterPoint, 0x2C);

typedef struct ShortPair {
    s16 x, y;
} ShortPair;

typedef struct UnderwaterView {
    Actor mActor;                                   /* 0x0000 */
    u8 x30_[8];
    WaterPoint mPoints[kRows * kColumns];           /* 0x0038 */
    DrawCall* mDraw;                                /* 0x18F8 */
    f32 mHeight;                                    /* 0x18FC  the camera's, a frame ago */
    s16 mFlags;                                     /* 0x1900  1: something on the display covers it: hidden from the next frame on */
    s16 mState;                                     /* 0x1902 */
    Vec4 mUp;                                       /* 0x1904  which way is up on the screen; z, w: half a screen of it the other way */
    f32 mRed, mGreen, mBlue;                        /* 0x1914 */
    u8 x1920_[4];
    f32 mWidth;                                     /* 0x1924  the greater, the less it wavers */
    s32 mTime;                                      /* 0x1928  in this state */
    DisplayLists mLists;                            /* 0x192C */
    ShortPair mPlaces[2][kStrips * kStripPoints * 3 / 2];   /* 0x1948  one side is drawn, the other one written (gDrawBuffer). Too
                                                       large: once for three numbers a point (a guess) */
    u32 mColors[2][kStrips * kStripPoints];         /* 0x25A8 */
    ShortPair mTexCoords[2][kStrips * kStripPoints];        /* 0x2DE8 */
} UnderwaterView;
CHECK_SIZEOF(UnderwaterView, 0x3628);
CHECK_OFFSETOF(UnderwaterView, mTexCoords, 0x2DE8);

static UnderwaterView* sView;       /* 8057F7F0  only written */

#define kPi 3.1415937f

static void ViewInitPoints(UnderwaterView* self) {
    WaterPoint* point = self->mPoints;
    s32 column, row;

    for (row = 0; row < kRows; row++) {
        for (column = 0; column < kColumns; column++) {
            s32 number;
            f32 a, b, c, d;

            point->x = -256.0f + 512.0f / 11.0f * column;
            point->y = -224.0f + 448.0f / 11.0f * row;
            if (column == kColumns - 1) {
                point->x = 256.0f;
            }
            if (row == kRows - 1) {
                point->y = 224.0f;
            }
            number = column + row * kColumns;
            point->mStrength = 0.0f;
            point->x8_ = -1;
            point->xa_ = -1;
            a = sinf(2.0f * kPi * number / 144.0f);
            b = sinf(3.5f * kPi * number / 144.0f);
            c = sinf(5.0f * kPi * number / 144.0f);
            d = sinf(6.6f * kPi * number / 144.0f);
            a *= a;
            c *= c;
            point->mPhaseX = 3.0f * (128.0f * a) + 128.0f * b;
            point->mPhaseY = 3.5f * (128.0f * c) + 0.5f * (128.0f * d);
            point->mScreenX = 16.0f * (256.0f + point->x);
            point->mScreenY = 16.0f * (224.0f + point->y);
            point->u = 4096.0f * (256.0f + point->x) / 512.0f;
            point->v = 4096.0f * (224.0f + point->y) / 448.0f;
            point->r = 255;
            point->g = 255;
            point->b = 255;
            point++;
        }
    }
}

/* kCameraUnder, kCameraAbove or 0 */
static s32 ViewCheckCamera(UnderwaterView* self) {
    s32 result = 0;

    if (gChannels[kChannelMain].mCamera.mRow[3].y < lbl_80556DEC) {
        result = kCameraUnder;
    }
    if (gChannels[kChannelMain].mCamera.mRow[3].y > lbl_80556DEC) {
        TransformSet(&gChannels[kChannelMain].mView);
        TransformDirections(&gChannels[kChannelMain].mCamera.mRow[1], &self->mUp, 1);
        self->mUp.z = -256.0f * self->mUp.x;
        self->mUp.w = -256.0f * self->mUp.y;
        result = kCameraAbove;
    }
    self->mHeight = gChannels[kChannelMain].mCamera.mRow[3].y;
    return result;
}

/* One frame of a change of the points' strengths; 1: it is through for all. The game never asks for kPassSettle or kPassRunOff on purpose:
   it passes mTime, which hardly leaves 0. */
static s32 ViewPass(UnderwaterView* self, s32 pass) {
    WaterPoint* point = self->mPoints;
    s32 i;
    s32 done = 0;

    switch (pass) {
    case kPassAppear:
        for (i = 0; i < kRows * kColumns; i++) {
            point->mStrength += 0.075f + 0.05f * Random01();
            point->mPhaseX += 5;
            point->mPhaseY += 5;
            if (point->mPhaseX > 515) {
                point->mPhaseX -= 1030;
            }
            if (point->mPhaseY > 515) {
                point->mPhaseY -= 1030;
            }
            if (point->mStrength > 1.0f) {
                done++;
                point->mStrength = 1.0f;
            }
            point++;
        }
        break;
    case kPassSettle:
        for (i = 0; i < kRows * kColumns; i++) {
            point->mStrength -= 0.05f * Random01();
            if (point->mStrength < 1.0f) {
                point->mStrength = 1.0f;
                done++;
            }
            point++;
        }
        break;
    case kPassRunOff: {
        f32 x = self->mUp.x * (42.667f * self->mTime);
        f32 y = self->mUp.y * (42.667f * self->mTime);
        f32 z = self->mUp.z;
        f32 w = self->mUp.w;

        self->mTime++;

        for (i = 0; i < kRows * kColumns; i++) {
            f32 a, b;

            if (x < 0.0001f && -0.0001f < x) {
                a = 0.0f;
            } else {
                a = (point->x - z) / x;
            }
            if (y < 0.0001f && -0.0001f < y) {
                b = 0.0f;
            } else {
                b = (point->y - w) / y;
            }
            if (a + b <= 1.0f) {
                point->mStrength -= 0.05f;
                if (point->mStrength < 0.0f) {
                    point->mStrength = 0.0f;
                    done++;
                }
            }
            point++;
        }
        break;
    }
    }
    return done == kRows * kColumns;
}

static void ViewMove(UnderwaterView* self) {
    WaterPoint* point = self->mPoints;
    s32 i;

    for (i = 0; i < kRows * kColumns; i++) {
        f32 x, y, dx, dy;

        point->mPhaseX += 10;
        point->mPhaseY += 10;
        if (point->mPhaseX > 515) {
            point->mPhaseX -= 1030;
        }
        if (point->mPhaseY > 515) {
            point->mPhaseY -= 1030;
        }
        dx = point->mStrength * (__abs(point->mPhaseX) - 128) / self->mWidth;
        dy = point->mStrength * (__abs(point->mPhaseY) - 128) / self->mWidth;
        x = 256.0f + point->x + dx;
        y = 224.0f + point->y + dy;
        x = ClampBetween(x, 511.5f, 0.5f);
        y = ClampBetween(y, 447.5f, 0.5f);
        point->u = 4096.0f * x / 512.0f;
        point->v = 4096.0f * y / 448.0f;
        point->r = (s8)(s32)self->mRed;
        point->g = (s8)(s32)self->mGreen;
        point->b = (s8)(s32)self->mBlue;
        point->a = (s8)(s32)(255.0f * point->mStrength);
        point++;
    }
}

/* The same picture again, for a pause. The colors here are weaker, and the alpha stays. */
static void ViewStay(UnderwaterView* self) {
    WaterPoint* point = self->mPoints;
    s32 i;

    for (i = 0; i < kRows * kColumns; i++) {
        f32 x, y, dx, dy;

        dx = point->mStrength * (__abs(point->mPhaseX) - 128) / self->mWidth;
        dy = point->mStrength * (__abs(point->mPhaseY) - 128) / self->mWidth;
        x = 256.0f + point->x + dx;
        y = 224.0f + point->y + dy;
        x = ClampBetween(x, 511.5f, 0.5f);
        y = ClampBetween(y, 447.5f, 0.5f);
        point->u = 4096.0f * x / 512.0f;
        point->v = 4096.0f * y / 448.0f;
        point->r = (s8)(s32)(self->mRed * point->mStrength);
        point->g = (s8)(s32)(self->mGreen * point->mStrength);
        point->b = (s8)(s32)(self->mBlue * point->mStrength);
        point++;
    }
}

/* The net as strips, for the graphics chip. */
static void ViewCopyPoints(UnderwaterView* self) {
    s32 k;
    WaterPoint* point = self->mPoints;
    s32 i;
    ShortPair* place = self->mPlaces[gDrawBuffer];
    u32* color = self->mColors[gDrawBuffer];
    ShortPair* texCoord = self->mTexCoords[gDrawBuffer];

    for (i = kStrips; --i >= 0;) {
        for (k = kColumns; --k >= 0;) {
            place[0].x = point->mScreenX;
            place[0].y = point->mScreenY;
            color[0] = point->r << 24 | point->g << 16 | point->b << 8 | point->a;
            texCoord[0].x = point->u;
            texCoord[0].y = point->v;
            place[1].x = point[kColumns].mScreenX;
            place[1].y = point[kColumns].mScreenY;
            place += 2;
            color[1] = point[kColumns].r << 24 | point[kColumns].g << 16 | point[kColumns].b << 8 | point[kColumns].a;
            color += 2;
            texCoord[1].x = point[kColumns].u;
            texCoord[1].y = point[kColumns].v;
            texCoord += 2;
            point++;
        }
    }
}

static void ViewMakeList(UnderwaterView* self) {
    s32 k, i;
    s32 number = 0;
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);

    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(11, 3);
    GXSetVtxDesc(13, 3);
    GXSetTevAlphaIn(0, 7, 7, 7, 5);
    GXSetTevColorIn(0, 15, 8, 10, 15);
    for (i = kStrips; --i >= 0;) {
        GXBegin(kGXTriangleStrip, 4, kStripPoints);
        for (k = kColumns; --k >= 0;) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            GXPosition1x16(number + 1);
            GXColor1x16(number + 1);
            GXTexCoord1x16(number + 1);
            number += 2;
        }
        GXEnd();
    }
    fn_7F2EA688(&self->mLists, before);
}

static void ViewUpdateDry(UnderwaterView* self) {
    if (self->mTime++ == 0) {
        self->mDraw->mFlags |= kDrawCallNotIn;
    }
    if (ViewCheckCamera(self) == kCameraUnder) {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        self->mState++;
        self->mTime = 0;
    }
}

static void ViewUpdateDives(UnderwaterView* self) {
    if (GameStatus(0x4000) || HudFlagsGet(0x700)) {
        if (self->mFlags & 1) {
            self->mDraw->mFlags |= kDrawCallNotIn;
        }
        self->mFlags |= 1;
        ViewStay(self);
        return;
    }
    if (gPause & 2) {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        ViewStay(self);
        return;
    }
    self->mFlags &= ~1;
    self->mDraw->mFlags &= ~kDrawCallNotIn;
    if (ViewCheckCamera(self) == kCameraAbove) {
        self->mTime = 0;
        self->mState = kViewRises;
    } else if (ViewPass(self, self->mTime)) {
        self->mTime++;
        self->mTime = 0;
        self->mState++;
    }
    ViewMove(self);
}

static void ViewUpdateUnder(UnderwaterView* self) {
    if (GameStatus(0x4000) || HudFlagsGet(0x700)) {
        if (self->mFlags & 1) {
            self->mDraw->mFlags |= kDrawCallNotIn;
        }
        self->mFlags |= 1;
        ViewStay(self);
        return;
    }
    if (gPause & 2) {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        ViewStay(self);
        return;
    }
    self->mFlags &= ~1;
    self->mDraw->mFlags &= ~kDrawCallNotIn;
    if (ViewCheckCamera(self) == kCameraAbove) {
        self->mState++;
        self->mTime = 0;
    }
    ViewMove(self);
}

static void UnderwaterViewUpdate(UnderwaterView* self) {
    switch (self->mState) {
    case kViewDry:
        ViewUpdateDry(self);
        break;
    case kViewDives:
        ViewUpdateDives(self);
        break;
    case kViewUnder:
        ViewUpdateUnder(self);
        break;
    case kViewRises:
        self->mState = kViewDry;
        ViewUpdateDry(self);
        break;
    }
    ViewCopyPoints(self);
}

static void UnderwaterViewEnd(UnderwaterView* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    fn_7F2EA3DC(&self->mLists);
}

/* A DrawCallFunc. */
static void UnderwaterViewDraw(void* data) {
    UnderwaterView* self = data;
    void* picture;
    GXTexObj texture;

    if (self != NULL) {
        GXSetBlendMode(2, 1, 0, 3);
        GXSetZMode(1, 3, 0);
        GXSetTexCopySrc(0, 0, kWidth, kHeight);
        picture = fn_8004C3D0();
        if (picture != NULL) {
            fn_8004B588(4, 1);
            GXSetTexCopyDst(kWidth, kHeight, 6, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, 6, 0, 0, 0);
        } else {
            picture = fn_8004C6F0();
            fn_8004B784(4, 0);
            GXSetTexCopyDst(kWidth, kHeight, 4, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
        }
        GXCopyTex(picture, 0);
        GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXPixModeSync();
        GXLoadTexObj(&texture, 0);
        GXSetArray(9, self->mPlaces[gDrawBuffer], sizeof(ShortPair));
        GXSetArray(11, self->mColors[gDrawBuffer], sizeof(u32));
        GXSetArray(13, self->mTexCoords[gDrawBuffer], sizeof(ShortPair));
        DCFlushRange(self->mPlaces[gDrawBuffer], sizeof(self->mPlaces[0]));
        DCFlushRange(self->mColors[gDrawBuffer], sizeof(self->mColors[0]));
        DCFlushRange(self->mTexCoords[gDrawBuffer], sizeof(self->mTexCoords[0]));
        fn_8004D870();
        fn_7F2EA6CC(&self->mLists);
        fn_8004D990();
    }
}

/* c: a color, w: how much it wavers */
static s32 UnderwaterViewInit(UnderwaterView* self, s32 r4, s32 r5) {
    DrawCall* draw;

    self->mHeight = gChannels[kChannelMain].mCamera.mRow[3].y;
    self->mTime = 0;
    if (ScriptFind('c') != NULL) {
        self->mRed = ScriptNextNumber();
        self->mGreen = ScriptNextNumber();
        self->mBlue = ScriptNextNumber();
    } else {
        self->mRed = 128.0f;
        self->mGreen = 128.0f;
        self->mBlue = 160.0f;
    }
    if (ScriptFind('w') != NULL) {
        self->mWidth = 128.0f / ScriptNextNumber();
    } else {
        self->mWidth = 32.0f;
    }
    self->mDraw = draw = DrawCallNew(0x30 | kDrawCallWorld, 4, 143);
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    if (lbl_80556DEC > self->mHeight) {
        self->mState = kViewDives;
        self->mDraw->mFlags &= ~kDrawCallNotIn;
    } else {
        self->mState = kViewDry;
        self->mDraw->mFlags |= kDrawCallNotIn;
    }
    DrawCallSet(draw, UnderwaterViewDraw, self);
    fn_7F2EA328(&self->mLists, 56);
    fn_7F2EA428(&self->mLists);
    ViewMakeList(self);
    ViewInitPoints(self);
    return 0;
}

void* NewUnderwaterView(void) {
    UnderwaterView* self = ActorNew(10, 0x2000, sizeof(UnderwaterView), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)UnderwaterViewUpdate, (ActorFunc)UnderwaterViewEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (UnderwaterViewInit(self, 0, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sView = self;
    }
    return self;
}
