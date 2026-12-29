#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/gcn_dgd.h"
#include "Game/SceneArgs.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* The whole picture wavers and turns yellow: it is copied and drawn again as a net whose points take their colors from places that wander
   about. A cut scene starts it (guess: what somebody sees through gas). */

enum { kColumns = 12, kRows = 12, kStripPoints = 2 * kColumns, kStrips = kRows - 1, kWidth = 512, kHeight = 448 };

typedef struct RipplePoint {
    f32 x, y;                       /* 0x00  on the screen, from its middle */
    s16 x8_, xa_;                   /* 0x08  -1 */
    s16 mPhaseX, mPhaseY;           /* 0x0C  -515 to 515, 10 more every frame */
    f32 mStrength;                  /* 0x10 */
    f32 mScreenX, mScreenY;         /* 0x14  sixteenths of a pixel */
    f32 u, v;                       /* 0x1C  4096: the whole picture */
    s16 r, g, b, a;                 /* 0x24 */
} RipplePoint;
CHECK_SIZEOF(RipplePoint, 0x2C);

typedef struct ShortPair {
    s16 x, y;
} ShortPair;

typedef struct ScreenRipple {
    Actor mActor;                                   /* 0x0000 */
    u8 x30_[8];
    RipplePoint mPoints[kRows * kColumns];          /* 0x0038 */
    DrawCall* mDraw;                                /* 0x18F8 */
    f32 mWidth;                                     /* 0x18FC  the greater, the less it wavers */
    DisplayLists mLists;                            /* 0x1900 */
    ShortPair mPlaces[2][kStrips * kStripPoints];   /* 0x191C  one side is drawn, the other one written (gDrawBuffer) */
    u32 mColors[2][kStrips * kStripPoints];         /* 0x215C */
    ShortPair mTexCoords[2][kStrips * kStripPoints];        /* 0x299C */
} ScreenRipple;
CHECK_SIZEOF(ScreenRipple, 0x31DC);
CHECK_OFFSETOF(ScreenRipple, mTexCoords, 0x299C);


#define kPi 3.1415937f

static void RippleInitPoints(ScreenRipple* self) {
    RipplePoint* point = self->mPoints;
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
            point->mStrength = 1.0f;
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
            point->g = 242;
            point->b = 0;
            point->a = 255;
            point++;
        }
    }
}

static void RippleMove(ScreenRipple* self) {
    RipplePoint* point = self->mPoints;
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
        point->r = 255;
        point->g = 242;
        point->b = 0;
        point->a = 255;
        point++;
    }
}

/* The net as strips, for the graphics chip. */
static void RippleCopyPoints(ScreenRipple* self) {
    s32 k;
    RipplePoint* point = self->mPoints;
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

static void RippleMakeList(ScreenRipple* self) {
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

static void ScreenRippleUpdate(ScreenRipple* self) {
    if (!(gPause & 2)) {
        RippleMove(self);
        RippleCopyPoints(self);
    }
}

static void ScreenRippleEnd(ScreenRipple* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    fn_7F2EA3DC(&self->mLists);
}

static void ScreenRippleDraw(void* data) {
    ScreenRipple* self = data;
    void* picture;
    GXTexObj texture;

    if (self != NULL) {
        DrawSetBlend(0x44);
        GXSetBlendMode(2, 1, 0, 3);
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
        DCStoreRangeNoSync(self->mPlaces[gDrawBuffer], sizeof(self->mPlaces[0]));
        DCStoreRangeNoSync(self->mColors[gDrawBuffer], sizeof(self->mColors[0]));
        DCStoreRangeNoSync(self->mTexCoords[gDrawBuffer], sizeof(self->mTexCoords[0]));
        PPCSync();
        GXSetZMode(0, 3, 0);
        fn_8004D870();
        fn_7F2EA6CC(&self->mLists);
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
}

/* 0: it is shown (again) */
static s32 ScreenRippleMessage(ScreenRipple* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 ScreenRippleInit(ScreenRipple* self, s32 r4, s32 r5) {
    DrawCall* call;

    self->mWidth = 222.0f;
    self->mDraw = call = DrawCallNew(kDrawCallWorld, 4, 143);
    if (call == NULL) {
        return -1;
    }
    DrawCallShow(call);
    self->mDraw->mFlags &= ~kDrawCallNotIn;
    DrawCallSet(call, ScreenRippleDraw, self);
    fn_7F2EA328(&self->mLists, 56);
    fn_7F2EA428(&self->mLists);
    RippleMakeList(self);
    RippleInitPoints(self);
    return 0;
}

static void* NewScreenRipple(void) {
    ScreenRipple* self = ActorNew(10, 0x2000, sizeof(ScreenRipple), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenRippleUpdate, (ActorFunc)ScreenRippleEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScreenRippleInit(self, 0, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScreenRippleMessage);
    }
    return self;
}

void ScreenRippleStart(s32 name, SceneArgs* args) {
    NewScreenRipple();
}
