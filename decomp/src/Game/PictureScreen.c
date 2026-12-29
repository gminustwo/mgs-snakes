#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Game/Picture.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* The screen that pictures (Game/Picture.c) are on: an actor that has them all in a list and draws them into display lists once a frame,
   and the draw calls that show those. A picture's order says at which of six times. Places are in pixels of 512 x 384, the lists in
   sixteenths. */

enum { kOrders = 6, kLayers = 8, kSets = 16 };

typedef struct PictureScreen {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    DisplayLists mLists;            /* 0x020 */
    Mtx mMatrix;                    /* 0x03C  number 3 of the chip's: from 384 lines to 448 */
    Mtx mPlainMatrix;               /* 0x06C  number 6: does nothing */
    MantisPicture* mFirst;          /* 0x09C  those without a parent */
    TextureArchive* mSets[kSets];   /* 0x0A0  the textures in use, NULL: free */
    u32 mSetNames[kSets];           /* 0x0E0 */
    s32 mSetUsers[kSets];           /* 0x120 */
    DrawCall* mCalls[kOrders];      /* 0x160 */
    void* (*mAlloc)(s32 size);      /* 0x178  for the pictures' memory */
    void (*mFree)(void* memory);    /* 0x17C */
    s32 mLast[kOrders][kLayers];    /* 0x180  the flags (kPictureNoTexture, kPictureBright) of what was drawn last in each layer */
    s32 mIsPlain;                   /* 0x240 */
    s32 mFlags;                     /* 0x244  added to those of all pictures: kPictureAlways or 0 */
} PictureScreen;
CHECK_SIZEOF(PictureScreen, 0x248);

extern PictureScreen* gPictureScreen;
extern TextureImage sWhiteTexture;
extern u8 sWhitePixels[8 * 8 * 4];

void PictureScreenPlain(s32 isPlain) {
    if (gPictureScreen != NULL) {
        gPictureScreen->mIsPlain = isPlain;
    }
}

s32 PictureScreenIsMissing(void) {
    return gPictureScreen != NULL ? 0 : -1;
}

s32 PictureScreenAdd(MantisPicture* picture) {
    if (gPictureScreen == NULL) {
        return -1;
    }
    if (picture->mParent != NULL) {
        return -1;
    }
    picture->mNext = gPictureScreen->mFirst;
    if (gPictureScreen->mFirst != NULL) {
        gPictureScreen->mFirst->mBefore = picture;
    }
    gPictureScreen->mFirst = picture;
    return 0;
}

s32 PictureScreenRemove(MantisPicture* picture) {
    MantisPicture* other;

    if (picture->mParent != NULL) {
        return -1;
    }
    for (other = gPictureScreen->mFirst; other != NULL; other = other->mNext) {
        if (other == picture) {
            if (other->mBefore == NULL) {
                gPictureScreen->mFirst = picture->mNext;
            }
            picture->mNext = NULL;
            picture->mBefore = NULL;
            break;
        }
    }
    return 0;
}

#define FINE(x) (scale * (16.0f * (x)))
#define PACKED(color) (*(u32*)&(color))
/* 0x80 is the full alpha, as on the PlayStation 2 */
#define FULL_ALPHA(color)    \
    if ((color).a & 0x80) {  \
        (color).a |= 0xFF;   \
    } else {                 \
        (color).a <<= 1;     \
    }
#define SWAP(a, b) \
    b ^= a;        \
    a ^= b;        \
    b ^= a
/* from 384 lines to the picture's 448 */
#define LINES(y) ((y) * 448 / 384)

/* turns a corner about 0, 0 */
#define TURN(x, y)                \
    old = x;                      \
    x = old * cosine - y * sine;  \
    y = old * sine + y * cosine

/* A chain of pictures with all that hang on them, from the place left, top. */
void PicturesDraw(PictureScreen* self, MantisPicture* first, s32 parentOrder, f32 scale, s32 left, s32 top) {
    s32 flags;
    s32 layer;
    s32 last;
    MantisPicture* picture = first;
    s32 order;
    DisplayLists* lists;
    s32 x, y;
    s16 u0, v0, u1, v1;
    s32 isDrawn;

    while (picture != NULL) {
        order = picture->mOrder;
        flags = picture->mFlags;
        if (order < 0) {
            continue;
        }
        if (!(flags & kPictureUnseen)) {
            lists = &self->mLists;
            switch (picture->mKind) {
            case kPicturePlace:
                x = left + (s32)FINE(picture->mPlace.x);
                y = top + (s32)FINE(picture->mPlace.y);
                goto children;
            case kPicturePoint:
            case kPictureLine:
            case kPictureLines:
            case kPictureBox:
                flags |= kPictureNoTexture;
                break;
            }
            u0 = 0;
            v0 = 0;
            u1 = 0x1000;
            v1 = 0x1000;
            if ((flags | self->mFlags) & kPictureAlways) {
                isDrawn = 1;
                layer = picture->x15_ & 7;
                last = self->mLast[order][layer];
                fn_7F2EA4A0(lists);
                fn_7F2EA58C(lists, order << 4 | layer);
                if (flags & kPictureBright) {
                    if (!(last & kPictureBright)) {
                        fn_7F2EA5B0(lists, 2);
                    }
                } else if (last & kPictureBright) {
                    fn_7F2EA5B0(lists, 1);
                }
                if (flags & kPictureNoTexture) {
                    if (!(last & kPictureNoTexture)) {
                        fn_7F2EA598(lists, &sWhiteTexture.mTexture);
                    }
                } else {
                    fn_7F2EA598(lists, &picture->mTexture);
                    u0 = picture->mPart.mLeft * 4096 / picture->mWhole.mWidth;
                    v0 = picture->mPart.mTop * 4096 / picture->mWhole.mHeight;
                    u1 = (picture->mPart.mLeft + picture->mPart.mWidth) * 4096 / picture->mWhole.mWidth;
                    v1 = (picture->mPart.mTop + picture->mPart.mHeight) * 4096 / picture->mWhole.mHeight;
                    if (flags & kPictureMirrorU) {
                        SWAP(u0, u1);
                    }
                    if (flags & kPictureMirrorV) {
                        SWAP(v0, v1);
                    }
                }
                fn_7F2EA5BC(lists, flags & kPictureBlends ? picture->mAlpha : 0x2A);
                self->mLast[order][layer] = flags & (kPictureNoTexture | kPictureBright);
                fn_7F2EA5A4(lists, 3);
            } else {
                isDrawn = 0;
            }
            switch (picture->mKind) {
            case kPicturePoint:
                x = left + (s32)FINE(picture->mPlace.x);
                y = top + (s32)FINE(picture->mPlace.y);
                break;
            case kPictureLine:
                x = left + (s32)FINE(picture->mLine.mFrom.x);
                y = top + (s32)FINE(picture->mLine.mFrom.y);
                if (isDrawn) {
                    GXColor color0 = picture->mLine.mColors[0];
                    GXColor color1 = picture->mLine.mColors[1];
                    s32 x1, y1;

                    FULL_ALPHA(color0);
                    FULL_ALPHA(color1);
                    x1 = left + (s32)FINE(picture->mLine.mTo.x);
                    y1 = top + (s32)FINE(picture->mLine.mTo.y);
                    GXBegin(kGXLines, 4, 2);
                    GXPosition2s16(x, y);
                    GXColor1u32(PACKED(color0));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x1, y1);
                    GXColor1u32(PACKED(color1));
                    GXTexCoord2s16(0, 0);
                    GXEnd();
                }
                break;
            case kPictureLines:
                x = left + (s32)FINE(picture->mLines.mPoints[0].x);
                y = top + (s32)FINE(picture->mLines.mPoints[0].y);
                if (isDrawn) {
                    s32 i;

                    GXBegin(kGXLineStrip, 4, picture->mLines.mCount);
                    for (i = 0; i < picture->mLines.mCount; i++) {
                        GXColor color = picture->mLines.mPoints[i].mColor;
                        s32 pointX = left + (s32)FINE(picture->mLines.mPoints[i].x);
                        s32 pointY = top + (s32)FINE(picture->mLines.mPoints[i].y);

                        FULL_ALPHA(color);
                        GXPosition2s16(pointX, pointY);
                        GXColor1u32(PACKED(color));
                        GXTexCoord2s16(0, 0);
                    }
                    GXEnd();
                }
                break;
            case kPictureBox:
                x = left + (s32)FINE(picture->mBox.mFrom.x);
                y = top + (s32)FINE(picture->mBox.mFrom.y);
                if (isDrawn) {
                    GXColor color = picture->mLine.mColors[0];
                    s32 x1, y0, y1;

                    fn_7F2EA5A4(lists, 6);
                    FULL_ALPHA(color);
                    x1 = left + (s32)FINE(picture->mBox.mTo.x);
                    y0 = LINES(y);
                    y1 = LINES(top + (s32)FINE(picture->mBox.mTo.y));
                    GXBegin(kGXLines, 4, 8);
                    GXPosition2s16(x + 16, y0 + 8);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x1 - 16, y0 + 8);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x1 - 8, y0);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x1 - 8, y1);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x1 - 16, y1 - 8);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x + 16, y1 - 8);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x + 8, y1);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(x + 8, y0);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16(0, 0);
                    GXEnd();
                }
                break;
            case kPictureTexture:
                x = left + (s32)FINE(picture->mAt.x);
                y = top + (s32)FINE(picture->mAt.y);
                if (isDrawn) {
                    GXColor color = *(GXColor*)&picture->r;
                    s32 x1, y1;

                    FULL_ALPHA(color);
                    x1 = x + (s32)FINE(picture->mWidth);
                    y1 = y + (s32)FINE(picture->mHeight);
                    GXBegin(kGXQuads, 4, 4);
                    GXPosition2s16(x, y);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u0, (s16)v0);
                    GXPosition2s16(x1, y);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u1, (s16)v0);
                    GXPosition2s16(x1, y1);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u1, (s16)v1);
                    GXPosition2s16(x, y1);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u0, (s16)v1);
                    GXEnd();
                }
                break;
            case kPictureKind6:
                x = left + (s32)FINE(picture->mSix.mBox.mFrom.x);
                y = top + (s32)FINE(picture->mSix.mBox.mFrom.y);
                break;
            case kPictureTurned:
                x = left + (s32)FINE(picture->mTurned.mAt.x);
                y = top + (s32)FINE(picture->mTurned.mAt.y);
                if (isDrawn) {
                    GXColor color = picture->mTurned.mColor;
                    s32 x0, y0, x1, y1, x2, y2, x3, y3;
                    s32 old;
                    f32 sine, cosine;

                    FULL_ALPHA(color);
                    x0 = -picture->mTurned.mMiddle.x;
                    x3 = x0;
                    y0 = -picture->mTurned.mMiddle.y;
                    y1 = y0;
                    x1 = x0 + picture->mTurned.mWidth;
                    x2 = x1;
                    y2 = y0 + picture->mTurned.mHeight;
                    y3 = y2;
                    sine = SinFolded(picture->mTurned.mAngle);
                    cosine = SinFolded(1.5707964f + picture->mTurned.mAngle);
                    TURN(x0, y0);
                    TURN(x1, y1);
                    TURN(x2, y2);
                    TURN(x3, y3);
                    x0 = left + (s32)(scale * (x0 + 16.0f * picture->mTurned.mAt.x));
                    y0 = top + (s32)(scale * (y0 + 16.0f * picture->mTurned.mAt.y));
                    x1 = left + (s32)(scale * (x1 + 16.0f * picture->mTurned.mAt.x));
                    y1 = top + (s32)(scale * (y1 + 16.0f * picture->mTurned.mAt.y));
                    x2 = left + (s32)(scale * (x2 + 16.0f * picture->mTurned.mAt.x));
                    y2 = top + (s32)(scale * (y2 + 16.0f * picture->mTurned.mAt.y));
                    x3 = left + (s32)(scale * (x3 + 16.0f * picture->mTurned.mAt.x));
                    y3 = top + (s32)(scale * (y3 + 16.0f * picture->mTurned.mAt.y));
                    GXBegin(kGXQuads, 4, 4);
                    GXPosition2s16(x0, y0);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u0, (s16)v0);
                    GXPosition2s16(x1, y1);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u1, (s16)v0);
                    GXPosition2s16(x2, y2);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u1, (s16)v1);
                    GXPosition2s16(x3, y3);
                    GXColor1u32(PACKED(color));
                    GXTexCoord2s16((s16)u0, (s16)v1);
                    GXEnd();
                }
                break;
            case kPictureCorners:
                x = left + (s32)FINE(picture->mCorners.mAt[0].x);
                y = top + (s32)FINE(picture->mCorners.mAt[0].y);
                if (isDrawn) {
                    GXColor color0 = picture->mCorners.mColors[0];
                    GXColor color1 = picture->mCorners.mColors[1];
                    GXColor color2 = picture->mCorners.mColors[2];
                    GXColor color3 = picture->mCorners.mColors[3];
                    s32 x1, y1, x2, y2, x3, y3;

                    FULL_ALPHA(color0);
                    FULL_ALPHA(color1);
                    FULL_ALPHA(color2);
                    FULL_ALPHA(color3);
                    x1 = left + (s32)FINE(picture->mCorners.mAt[1].x);
                    y1 = top + (s32)FINE(picture->mCorners.mAt[1].y);
                    x2 = left + (s32)FINE(picture->mCorners.mAt[2].x);
                    y2 = top + (s32)FINE(picture->mCorners.mAt[2].y);
                    x3 = left + (s32)FINE(picture->mCorners.mAt[3].x);
                    y3 = top + (s32)FINE(picture->mCorners.mAt[3].y);
                    GXBegin(kGXQuads, 4, 4);
                    GXPosition2s16(x, y);
                    GXColor1u32(PACKED(color0));
                    GXTexCoord2s16((s16)u0, (s16)v0);
                    GXPosition2s16(x1, y1);
                    GXColor1u32(PACKED(color1));
                    GXTexCoord2s16((s16)u1, (s16)v0);
                    GXPosition2s16(x2, y2);
                    GXColor1u32(PACKED(color2));
                    GXTexCoord2s16((s16)u1, (s16)v1);
                    GXPosition2s16(x3, y3);
                    GXColor1u32(PACKED(color3));
                    GXTexCoord2s16((s16)u0, (s16)v1);
                    GXEnd();
                }
                break;
            case kPictureTriangle:
                x = left + (s32)FINE(picture->mTriangle.mAt[0].x);
                y = top + (s32)FINE(picture->mTriangle.mAt[0].y);
                if (isDrawn) {
                    GXColor color0 = picture->mTriangle.mColors[0];
                    GXColor color1 = picture->mTriangle.mColors[1];
                    GXColor color2 = picture->mTriangle.mColors[2];
                    s32 x1, y1, x2, y2;

                    FULL_ALPHA(color0);
                    FULL_ALPHA(color1);
                    FULL_ALPHA(color2);
                    x1 = left + (s32)FINE(picture->mTriangle.mAt[1].x);
                    y1 = top + (s32)FINE(picture->mTriangle.mAt[1].y);
                    x2 = left + (s32)FINE(picture->mTriangle.mAt[2].x);
                    y2 = top + (s32)FINE(picture->mTriangle.mAt[2].y);
                    GXBegin(kGXTriangles, 4, 3);
                    GXPosition2s16(x, y);
                    GXColor1u32(PACKED(color0));
                    GXTexCoord2s16((s16)u0, (s16)v0);
                    GXPosition2s16(x1, y1);
                    GXColor1u32(PACKED(color1));
                    GXTexCoord2s16((s16)u1, (s16)v0);
                    GXPosition2s16(x2, y2);
                    GXColor1u32(PACKED(color2));
                    GXTexCoord2s16((s16)u0, (s16)v1);
                    GXEnd();
                }
                break;
            }
            if (isDrawn) {
                fn_7F2EA688(lists, NULL);
            }
        children:
            if (picture->mChild != NULL) {
                if (picture->mNext == NULL) {
                    scale *= picture->x20_;
                    left = x;
                    top = y;
                    picture = picture->mChild;
                    continue;
                }
                PicturesDraw(self, picture->mChild, order, scale * picture->x20_, x, y);
            }
        }
        picture = picture->mNext;
    }
}

s32 fn_7F2E3F94(MantisPicture* picture, s32 texture, s32 set) {
    s32 result = -1;

    if (gPictureScreen != NULL) {
        switch (picture->mKind) {
        case kPicturePlace:
        case kPicturePoint:
        case kPictureLine:
        case kPictureLines:
        case kPictureBox:
            break;
        default:
            picture->mFound = TextureFindImageIn(gPictureScreen->mSetNames[set], texture, &picture->mImage);
            result = fn_7F2E4010(picture, &picture->mTexture);
            picture->mSet = set;
            break;
        }
    }
    return result;
}

s32 fn_7F2E4010(MantisPicture* picture, GXTexObj* texture) {
    s32 width, height;

    if (picture->mKind == kPicturePlace || picture->mKind == kPicturePoint || picture->mKind == kPictureLine ||
        picture->mKind == kPictureLines || picture->mKind == kPictureBox) {
        return -1;
    }
    TextureImageSize(&width, &height, NULL, NULL, texture);
    picture->mPart.mLeft = picture->mWhole.mLeft = 0;
    picture->mPart.mTop = picture->mWhole.mTop = 0;
    picture->mPart.mWidth = picture->mWhole.mWidth = 16.0f * width;
    picture->mPart.mHeight = picture->mWhole.mHeight = 16.0f * height;
    if (texture != &picture->mTexture) {
        picture->mImage = *(TextureImage*)texture;
    }
    picture->mFlags &= ~kPictureNoTexture;
    picture->mFound = NULL;
    picture->mSet = 0;
    return 0;
}

void* PictureAlloc(s32 size) {
    if (gPictureScreen == NULL) {
        return NULL;
    }
    return gPictureScreen->mAlloc(size);
}

void PictureFree(void* memory) {
    gPictureScreen->mFree(memory);
}

void* (*PictureAllocFunc(void))(s32 size) {
    if (gPictureScreen == NULL) {
        return NULL;
    }
    return gPictureScreen->mAlloc;
}

void (*PictureFreeFunc(void))(void* memory) {
    if (gPictureScreen == NULL) {
        return NULL;
    }
    return gPictureScreen->mFree;
}

static void* ScreenAlloc(s32 size) {
    return GV_AllocMemory(size);
}

static void ScreenFree(void* memory) {
    MemoryFreeLater(memory);
}

s32 fn_7F2E425C(u32 name) {
    PictureScreen* self = gPictureScreen;
    TextureArchive* archive;
    s32 wanted;
    s32 i;

    if (self == NULL) {
        return -1;
    }
    wanted = name;
    for (i = 0; i < kSets; i++) {
        if (self->mSetNames[i] == wanted) {
            self->mSetUsers[i]++;
            return i;
        }
        if (self->mSets[i] == NULL) {
            break;
        }
    }
    if (i == kSets) {
        return -1;
    }
    archive = TextureArchiveFind(wanted);
    if (archive == NULL) {
        return -1;
    }
    self->mSetNames[i] = wanted;
    self->mSets[i] = archive;
    self->mSetUsers[i]++;
    return i;
}

s32 fn_7F2E4330(s32 set) {
    PictureScreen* self;

    if ((self = gPictureScreen) == NULL) {
        return -1;
    }
    if (set < 0 || set >= kSets) {
        return -1;
    }
    if (self->mSetUsers[set] == 0) {
        return -1;
    }
    if (--self->mSetUsers[set] == 0) {
        self->mSets[set] = NULL;
        self->mSetNames[set] = -1;
    }
    return 0;
}

/* Shows the pictures of one order, its layers one after the other. */
void OverlayDraw(void* data) {
    s32 order = (s32)data;
    s32 i;

    if (gPictureScreen != NULL) {
        GXLoadPosMtxImm(gPictureScreen->mMatrix, 3);
        GXLoadPosMtxImm(gPictureScreen->mPlainMatrix, 6);
        fn_7F2EA87C();
        if (gPictureScreen->mIsPlain == 0) {
            GXSetDither(0);
        }
        GXSetZMode(1, 7, 0);
        GXSetTevAlphaIn(0, 7, 4, 5, 7);
        GXSetTevColorIn(0, 15, 8, 10, 15);
        for (i = 0; i < kLayers; i++) {
            GXSetTevColorOp(0, 0, 0, 0, 1, 0);
            fn_7F2EA6F0(&gPictureScreen->mLists, order << 4 | i);
        }
    }
}

void fn_7F2E44B0(void* data) {
    OverlayDraw((void*)5);
}

static void PictureScreenUpdate(PictureScreen* self) {
    s32 i, k;

    fn_7F2EA428(&self->mLists);
    for (i = 0; i < kOrders; i++) {
        for (k = 0; k < kLayers; k++) {
            self->mLast[i][k] = 0;
        }
    }
    if (lbl_8058A898 == 0) {
        self->mFlags = kPictureAlways;
    } else {
        self->mFlags = 0;
    }
    PicturesDraw(self, self->mFirst, -1, 1.0f, 0, 0);
}

static void PictureScreenEnd(PictureScreen* self) {
    s32 i;

    fn_7F2EA3DC(&self->mLists);
    for (i = 0; i < kOrders; i++) {
        if (self->mCalls[i] != NULL) {
            DrawCallHide(self->mCalls[i]);
            DrawCallFree(self->mCalls[i]);
        }
    }
    while (self->mFirst != NULL) {
        fn_7F2E18D4(self->mFirst);
    }
    if (gPictureScreen == self) {
        gPictureScreen = NULL;
    }
    ActorSetFree(self, MemoryFreeLater);
}

/* what of kDrawCallNotIn << 0 to 4 stays for each order: it is only called for one channel */
static s32 sNotIn[5] = {
    ~(kDrawCallNotIn << 0), ~(kDrawCallNotIn << 1), ~(kDrawCallNotIn << 2), ~(kDrawCallNotIn << 3), ~(kDrawCallNotIn << 4)
};

/* Not for the order 5: fn_7F2E44B0 draws it. */
static s32 PictureScreenHook(PictureScreen* self, s32 order) {
    DrawCall* call = NULL;
    s32 flags = kDrawCallLast;

    if (order < 4) {
        flags = kDrawCallWorld;
    }
    if (order != 5) {
        call = DrawCallNew(flags | kDrawCallAlways, 4, 0x90);
    }
    if (call == NULL) {
        return -1;
    }
    call->mFlags &= ~0x1F0;
    call->mFlags |= sNotIn[order] & 0x1F0;
    self->mCalls[order] = call;
    DrawCallShow(call);
    DrawCallSet(call, OverlayDraw, (void*)order);
    return 0;
}

static s32 PictureScreenInit(PictureScreen* self, s32 unused) {
    s32 i;

    memset(sWhitePixels, -1, sizeof(sWhitePixels));
    DCFlushRange(sWhitePixels, sizeof(sWhitePixels));
    memset(&sWhiteTexture, 0, sizeof(sWhiteTexture));
    GXInitTexObj(&sWhiteTexture.mTexture, sWhitePixels, 8, 8, kGXRgba8, 0, 0, 0);
    GXInitTexObjLOD(&sWhiteTexture.mTexture, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    self->mAlloc = ScreenAlloc;
    self->mFree = ScreenFree;
    self->mFirst = NULL;
    for (i = 0; i < kSets; i++) {
        self->mSets[i] = NULL;
        self->mSetNames[i] = -1;
        self->mSetUsers[i] = 0;
    }
    fn_7F2EA328(&self->mLists, 3000);
    PSMTXScale(self->mMatrix, 1.0f, 448.0f / 384.0f, 0.0f);
    PSMTXScale(self->mPlainMatrix, 1.0f, 1.0f, 0.0f);
    for (i = 0; i < kOrders; i++) {
        PictureScreenHook(self, i);
    }
    return 0;
}

void* NewPictureScreen(void) {
    PictureScreen* self;

    if (gPictureScreen != NULL) {
        return NULL;
    }
    self = ActorNew(11, 0x8000, sizeof(PictureScreen), 0);
    if (self == NULL) {
        return NULL;
    }
    if (PictureScreenInit(self, 0) != 0) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)PictureScreenUpdate, (ActorFunc)PictureScreenEnd);
    gPictureScreen = self;
    return self;
}
