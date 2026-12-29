#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Resident.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/gcn_dgd.h"
#include "Game/ScreenHaze.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* Puffs through which the picture behind them is seen shifted, like hot air: each is a square with a copy of the screen, cut out by a moving
   picture of 8 x 4 parts. There is one such actor; others give it puffs. */

typedef struct HazePuff {
    Vec4 mPlace;                    /* 0x00 */
    u8 mIsOn;                       /* 0x10 */
    f32 mSize;                      /* 0x14 */
    f32 mRise;                      /* 0x18  in a frame */
    s16 mLife;                      /* 0x1C  1/300 s; it shrinks when less than 30 are left */
    u8 mPicture;                    /* 0x1E  0 to 29 */
} HazePuff;
CHECK_SIZEOF(HazePuff, 0x20);

enum { kPuffs = 255 };

typedef struct HazePuffs {
    Vec4 mCorners[4];               /* 0x00 */
    u8 x40_[0x40];
    Mtx mView;                      /* 0x80  as the graphics library has them */
    Matrix mProjection;             /* 0xB0 */
    HazePuff mPuffs[kPuffs];        /* 0xF0 */
} HazePuffs;
CHECK_SIZEOF(HazePuffs, 0x20D0);

struct ScreenHaze {
    Actor mActor;                   /* 0x0000 */
    DrawCall* mDraw;                /* 0x0030 */
    Matrix mAt;                     /* 0x0034  nobody here reads it */
    Matrix mCamera;                 /* 0x0074  how it is turned, not its place */
    f32 mSway;                      /* 0x00B4  how far the picture shifts */
    HazePuffs mPuffs;               /* 0x00B8 */
    GXTexObj mTexture;              /* 0x2188 */
    f32 mClock;                     /* 0x21A8  frames until the pictures change */
    void* mScreen;                  /* 0x21AC  the copy */
};
CHECK_SIZEOF(ScreenHaze, 0x21B0);

#define SCREEN_BYTES 0xE0000        /* 512 x 448, 4 bytes a pixel */

static ScreenHaze* sScreenHaze;     /* 805B0C40 */

static void HazePuffsAdd(HazePuffs* puffs, Vec4* at, s32 life, f32 size, f32 rise) {
    HazePuff* puff = NULL;
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        if (!puffs->mPuffs[i].mIsOn) {
            puff = &puffs->mPuffs[i];
            break;
        }
    }
    if (puff != NULL) {
        puff->mIsOn = 1;
        puff->mLife = life;
        puff->mPicture = (s32)(30.0f * Random01());
        puff->mPlace = *at;
        puff->mSize = size;
        puff->mRise = rise;
    }
}

static void ScreenHazeLook(ScreenHaze* self) {
    Mtx none;
    Mtx view;
    Matrix camera;
    Mtx turned;

    self->mCamera = gChannels[0].mCamera;
    self->mCamera.mRow[3].x = 0.0f;
    self->mCamera.mRow[3].y = 0.0f;
    self->mCamera.mRow[3].z = 0.0f;
    camera = gChannels[0].mCamera;
    camera.mRow[3].x = 0.0f;
    camera.mRow[3].y = 0.0f;
    camera.mRow[3].z = 0.0f;
    PSMTXIdentity(none);
    MatrixToMtx(&gChannels[0].mView, view);
    MatrixToMtx(&camera, turned);
    PSMTXConcat(view, none, self->mPuffs.mView);
    MTX44Transpose(&gChannels[0].mProjection, &self->mPuffs.mProjection);
}

static void ScreenHazeDraw(void* data) {
    ScreenHaze* self = data;
    s32 k;
    s32 i;
    void* image;
    HazePuffs* puffs = &self->mPuffs;
    Matrix none;
    Vec corners[4] = {{0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};
    Mtx matrix;
    Mtx scale;
    Mtx move;
    GXTexObj screen;
    f32 projection[7];
    f32 viewport[6];
    Vec4 at;
    Vec4 sway = {10.0f, 4.0f, 0.0f, 0.0f};
    Vec4 step;
    f32 x, y, z;

    GXSetProjection((f32(*)[4])&self->mPuffs.mProjection, 0);
    GXGetProjectionv(projection);
    GXGetViewportv(viewport);
    image = self->mScreen;
    GXInitTexObj(&screen, image, 512, 448, kGXRgba8, 0, 0, 0);
    GXSetZMode(1, 3, 0);
    GXSetNumTevStages(2);
    GXSetNumTexGens(2);
    GXLoadTexObj(&self->mTexture, 0);
    GXSetTevColor(2, (GXColor){1, 1, 1, 0});
    GXSetTevAlphaIn(0, 4, 7, 7, 7);
    GXSetTevColorIn(0, 15, 15, 15, 4);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 1);
    GXSetTevColorOp(0, 0, 0, 0, 1, 1);
    PSMTXIdentity(matrix);
    PSMTXScale(scale, 0.125f, 0.25f, 0.0f);
    PSMTXTrans(move, 0.0f, 0.0f, 1.0f);
    PSMTXConcat(scale, matrix, matrix);
    PSMTXConcat(move, matrix, matrix);
    GXLoadTexMtxImm(matrix, kGXTexMtx0, 0);
    GXSetTexCoordGen(0, 0, 1, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevAlphaIn(1, 7, 7, 7, 1);
    GXSetTevColorIn(1, 8, 15, 15, 2);
    GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
    GXSetTevColorOp(1, 0, 0, 0, 1, 0);
    GXLoadTexObj(&screen, 1);
    PSMTXIdentity(matrix);
    GXLoadTexMtxImm(matrix, kGXTexMtx0 + 3, 1);
    GXSetTexCoordGen(1, 1, 4, kGXTexMtx0 + 3);
    GXSetTevOrder(1, 1, 1, 4);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 0);
    GXSetVtxDesc(10, 1);
    GXSetVtxDesc(13, 1);
    GXLoadPosMtxImm(self->mPuffs.mView, 0);
    for (i = 0; i < kPuffs; i++) {
        if (puffs->mPuffs[i].mIsOn) {
            GXBegin(kGXTriangleStrip, 2, 4);
            for (k = 0; k < 4; k++) {
                PSMTX44Identity(&none);
                at = puffs->mCorners[k];
                PSVEC4Scale(&puffs->mCorners[k], &at, puffs->mPuffs[i].mSize);
                if (puffs->mPuffs[i].mLife < 30) {
                    PSVEC4Scale(&at, &at, puffs->mPuffs[i].mLife / 30.0f);
                }
                MatrixApply(&none, &at, &at);
                MatrixApply(&self->mCamera, &at, &at);
                PSVEC4Add(&at, &puffs->mPuffs[i].mPlace, &at);
                at.w = 1.0f;
                PSVEC4Scale(&sway, &step, self->mSway);     /* the next line makes that useless */
                step = sway;
                step.x *= RandomBothWays();
                MatrixApply(&self->mCamera, &step, &step);
                GXProject(at.x, at.y, at.z, puffs->mView, projection, viewport, &x, &y, &z);
                GXPosition3f32(at.x + step.x, at.y + step.y, at.z + step.z);
                /* the normal holds the place in the picture */
                GXNormal3f32((puffs->mPuffs[i].mPicture % 8) + corners[k].x, (puffs->mPuffs[i].mPicture / 8) + corners[k].y, corners[k].z);
                x /= 512.0f;
                y /= 448.0f;
                GXTexCoord2f32(x, y);
            }
            GXEnd();
        }
    }
    GXSetZMode(1, 3, 1);
    GXSetTexCopySrc(0, 0, 512, 448);
    GXSetTexCopyDst(512, 448, kGXRgba8, 0);
    GXCopyTex(image, 0);
    GXPixModeSync();
}

static void ScreenHazeUpdate(ScreenHaze* self) {
    u8 changes = 0;
    s32 i;

    ScreenHazeLook(self);
    self->mClock += lbl_7F47E5D0;
    if (self->mClock >= 1.0f) {
        self->mClock -= 1.0f;
        changes = 1;
    }
    for (i = 0; i < kPuffs; i++) {
        if (self->mPuffs.mPuffs[i].mIsOn) {
            self->mPuffs.mPuffs[i].mLife = (s32)(self->mPuffs.mPuffs[i].mLife - 5.0f * lbl_7F47E5D0);
            if (changes) {
                if (++self->mPuffs.mPuffs[i].mPicture >= 30) {
                    self->mPuffs.mPuffs[i].mPicture = 0;
                }
            }
            if (self->mPuffs.mPuffs[i].mLife < 0) {
                self->mPuffs.mPuffs[i].mIsOn = 0;
                self->mPuffs.mPuffs[i].mLife = 0;
            }
            self->mPuffs.mPuffs[i].mPlace.y += lbl_7F47E5D0 * (self->mPuffs.mPuffs[i].mRise * (0.1f * RandomBothWays() + 1.0f));
        }
    }
}

static void ScreenHazeEnd(ScreenHaze* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    sScreenHaze = NULL;
}

static s32 ScreenHazeSet(ScreenHaze* self, const Matrix* at, f32 sway) {
    self->mAt = *at;
    self->mSway = sway;
    return 1;
}

static s32 ScreenHazeInit(ScreenHaze* self, f32 size) {
    GXTlutObj palette;
    Texture* texture;
    Vec4* corner;
    s32 i;

    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 140);
    self->mScreen = ResidentShare(1, SCREEN_BYTES, 1);
    DCFlushRange(self->mScreen, SCREEN_BYTES);
    if (self->mDraw == NULL) {
        return -1;
    }
    corner = self->mPuffs.mCorners;
    {
        Vec4 corners[4] = {{-0.5f, 0.5f, 0.0f, 1.0f}, {0.5f, 0.5f, 0.0f, 1.0f}, {-0.5f, -0.5f, 0.0f, 1.0f}, {0.5f, -0.5f, 0.0f, 1.0f}};

        for (i = 0; i < 4; i++) {
            *corner = corners[i];
            PSVEC4Scale(corner, corner, size);
            corner++;
        }
    }
    ScreenHazeLook(self);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, ScreenHazeDraw, self);
    texture = TextureFind(0xF7C767);
    DrawGetTexture(gFoundTpl, texture->mIndex, &self->mTexture, &palette, 0);
    return 0;
}

static s32 ScreenHazeMessage(ScreenHaze* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

ScreenHaze* NewScreenHaze(const Matrix* at, f32 size, f32 sway) {
    if (sScreenHaze != NULL) {
        return sScreenHaze;
    }
    sScreenHaze = ActorNew(9, 0x2000, sizeof(ScreenHaze), 0);
    if (sScreenHaze == NULL) {
        return NULL;
    }
    if (!ScreenHazeSet(sScreenHaze, at, sway)) {
        return NULL;
    }
    ActorSetFuncs(sScreenHaze, (ActorFunc)ScreenHazeUpdate, (ActorFunc)ScreenHazeEnd);
    sScreenHaze->mActor.mFlags |= 0x80;
    sScreenHaze->mActor.mSibling = NULL;
    sScreenHaze->mActor.mOwner = NULL;
    sScreenHaze->mActor.mChild = NULL;
    sScreenHaze->mActor.mMessage = ActorDefaultMessage;
    sScreenHaze->mClock = 0.0f;
    if (ScreenHazeInit(sScreenHaze, size)) {
        ActorEnd(sScreenHaze);
        return NULL;
    }
    ActorSetMessage(sScreenHaze, (ActorMessageFunc)ScreenHazeMessage);
    return sScreenHaze;
}

ScreenHaze* ScreenHazeGet(void) {
    return sScreenHaze;
}

void ScreenHazePuff(ScreenHaze* self, Vec4* at, s32 life, f32 rise, f32 size) {
    HazePuffsAdd(&self->mPuffs, at, life, size, rise);
}
