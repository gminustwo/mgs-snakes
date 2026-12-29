#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/NameHash.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/SceneActors.h"
#include "Game/WaterDrops.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* Drops of melting snow on the camera's glass ("SnowWaterDropsOnCamera"): squares, each turned its own way, that fade out and come again
 * somewhere else. */

typedef struct CameraDrop {
    s32 mLeft;                      /* 0x00 */
    s32 mSize;                      /* 0x04  half its side */
    s32 mBrightness;                /* 0x08 */
    s32 mAlpha;                     /* 0x0C */
    s32 x, y;                       /* 0x10 */
    Angles mAngles;                 /* 0x18  only z */
    Vec4 mCorners[4];               /* 0x20 */
} CameraDrop;
CHECK_SIZEOF(CameraDrop, 0x60);

enum { kDropPictures = 3, kDropsEach = 5 };

typedef struct CameraDrops {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    CameraDrop mDrops[kDropPictures][kDropsEach];       /* 0x034 */
    TextureImage mImages[kDropPictures];                /* 0x5D4 */
    Texture* mTexture;              /* 0x670 */
    u8 x674_[8];
    s32 mWithMore;                  /* 0x67C */
    s32 x680_;                      /* 0x680 */
    s32 mTimeMin, mTimeMax;         /* 0x684 */
    s32 mSizeMin, mSizeMax;         /* 0x68C */
    s32 mBrightMin, mBrightMax;     /* 0x694 */
    u32 mColorWord;                 /* 0x69C  as it was given: red is the lowest byte */
    GXColor mColor;                 /* 0x6A0 */
} CameraDrops;
CHECK_SIZEOF(CameraDrops, 0x6A4);

void CameraDropsDraw(CameraDrops* self) {
    s32 i, k;
    CameraDrop* drop;

    if (self != NULL) {
        GXSetZMode(1, 3, 0);
        GXSetBlendMode(1, 4, 1, 0);
        drop = self->mDrops[0];
        for (i = 0; i < kDropPictures; i++) {
            GXLoadTexObj(&self->mImages[i].mTexture, 0);
            for (k = 0; k < kDropsEach; k++, drop++) {
                self->mColor.a = drop->mAlpha;
                if (drop->mAlpha != 0) {
                    GXSetTevColor(1, self->mColor);
                    GXBegin(kGXQuads, 4, 4);
                    GXPosition2s16(512.0f * (16.0f * drop->mCorners[0].x) / 512.0f, 448.0f * (16.0f * drop->mCorners[0].y) / 448.0f);
                    GXTexCoord2s16(0, 0);
                    GXPosition2s16(512.0f * (16.0f * drop->mCorners[1].x) / 512.0f, 448.0f * (16.0f * drop->mCorners[1].y) / 448.0f);
                    GXTexCoord2s16(4096, 0);
                    GXPosition2s16(512.0f * (16.0f * drop->mCorners[2].x) / 512.0f, 448.0f * (16.0f * drop->mCorners[2].y) / 448.0f);
                    GXTexCoord2s16(4096, 4096);
                    GXPosition2s16(512.0f * (16.0f * drop->mCorners[3].x) / 512.0f, 448.0f * (16.0f * drop->mCorners[3].y) / 448.0f);
                    GXTexCoord2s16(0, 4096);
                    GXEnd();
                }
            }
        }
        GXSetZMode(1, 3, 1);
    }
}

void CameraDropsUpdate(CameraDrops* self) {
    s32 i, k;
    CameraDrop* drop;
    Vec4 at;

    drop = self->mDrops[0];
    for (i = 0; i < kDropPictures; i++) {
        for (k = 0; k < kDropsEach; k++, drop++) {
            if (drop->mLeft > 0) {
                drop->mLeft--;
                if (drop->mLeft <= 0) {
                    WaterDropAdd(drop->x, drop->y, 196, 1.5f, 1.5f);
                } else {
                    drop->mAlpha = (f32)drop->mBrightness * ((f32)drop->mLeft / (f32)self->mTimeMax);
                }
            } else {
                drop->mLeft = (f32)(self->mTimeMax - self->mTimeMin) * Random01() + (f32)self->mTimeMin;
                drop->mSize = (f32)(self->mSizeMax - self->mSizeMin) * Random01() + (f32)self->mSizeMin;
                drop->mBrightness = (f32)(self->mBrightMax - self->mBrightMin) * Random01() + (f32)self->mBrightMin;
                drop->x = 512.0f * Random01();
                drop->y = 448.0f * Random01();
                at.x = drop->x;
                at.y = drop->y;
                at.z = 0.0f;
                at.w = 1.0f;
                drop->mAngles.z = 4096.0f * Random01();
                TransformMake(&at, &drop->mAngles);
                at.x = -drop->mSize;
                at.y = -drop->mSize;
                TransformPoints(&at, &drop->mCorners[0], 1);
                at.x = drop->mSize;
                at.y = -drop->mSize;
                TransformPoints(&at, &drop->mCorners[1], 1);
                at.x = drop->mSize;
                at.y = drop->mSize;
                TransformPoints(&at, &drop->mCorners[2], 1);
                at.x = -drop->mSize;
                at.y = drop->mSize;
                TransformPoints(&at, &drop->mCorners[3], 1);
            }
        }
    }
}

void CameraDropsEnd(CameraDrops* self) {
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
}

s32 CameraDropsInit(CameraDrops* self, s32 withMore) {
    s32 i, k;
    CameraDrop* drop;

    self->mTexture = TextureFindImage(0xBA791B, &self->mImages[0]);
    self->mTexture = TextureFindImage(0xBA791B, &self->mImages[1]);
    self->mTexture = TextureFindImage(0xBA791B, &self->mImages[2]);
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 128);
    if (self->mDraw == NULL) {
        return 1;
    }
    if (withMore) {
        ActorLink(self, NewWaterDrops(NameHash("SnowWaterDropsOnCamera"), 0));
    }
    self->mDraw->mFlags |= 0x20;
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)CameraDropsDraw, self);
    drop = self->mDrops[0];
    for (i = 0; i < kDropPictures; i++) {
        for (k = 0; k < kDropsEach; k++) {
            drop->mLeft = 0;
            drop->mSize = 0;
            drop->mBrightness = 0;
            drop->mAlpha = 0;
            drop->x = 0;
            drop->y = 0;
            drop->mAngles.x = 0;
            drop->mAngles.y = 0;
            drop->mAngles.z = 0;
            drop++;
        }
    }
    return 0;
}

s32 CameraDropsMessage(CameraDrops* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewCameraDrops(s32 withMore, s32 r4, s32 timeMin, s32 timeMax, s32 sizeMin, s32 sizeMax, s32 brightMin, s32 brightMax, u32 color) {
    CameraDrops* self = ActorNew(6, kActorNoLowMemory, sizeof(CameraDrops), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CameraDropsUpdate, (ActorFunc)CameraDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mWithMore = withMore;
        self->x680_ = r4;
        self->mTimeMin = timeMin;
        self->mTimeMax = timeMax;
        self->mSizeMin = sizeMin;
        self->mSizeMax = sizeMax;
        self->mBrightMin = brightMin;
        self->mBrightMax = brightMax;
        self->mColorWord = color;
        self->mColor.r = color;
        self->mColor.g = (color & 0xFF00) >> 8;
        self->mColor.b = (color & 0xFF0000) >> 16;
        if (CameraDropsInit(self, withMore) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    ActorSetMessage(self, (ActorMessageFunc)CameraDropsMessage);
    return self;
}
