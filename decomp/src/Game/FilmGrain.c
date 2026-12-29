#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/System.h"
#include "Game/SceneActors.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* Noise over the whole picture, for a scene: the game's own code, taken for a picture of 512 x 448 in grays. Every frame it begins
 * somewhere else, and is turned over in one of three ways. */

typedef struct FilmGrain {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    s32 mIsOff;                     /* 0x034 */
    s32 mFrom, mTo;                 /* 0x038  how dense: goes from one to the other */
    s32 mTime;                      /* 0x040 */
    s32 mLength;                    /* 0x044 */
    GXColor mColor;                 /* 0x048 */
    u32* mNoise;                    /* 0x04C */
    s32 mOffset;                    /* 0x050  not used */
    f32 u0, u1, v0, v1;             /* 0x054 */
    GXTexObj mTexture;              /* 0x064 */
    GXTlutObj mPalette;             /* 0x084 */
    u8 x90_[0x10];
    u16 mGrays[256];                /* 0x0A0 */
} FilmGrain;
CHECK_SIZEOF(FilmGrain, 0x2A0);

void fn_80006954(void);

#define ROUND_UP_32(x) (((s32)(x) + 31) & ~31)

void FilmGrainDraw(FilmGrain* self) {
    u32* noise;

    if ((self == NULL) | self->mIsOff) {
        return;
    }
    if (self != NULL) {
        noise = self->mNoise + ROUND_UP_32(rand() % 0x80000);
        GXInitTexObjCI(&self->mTexture, (void*)ROUND_UP_32(noise), 512, 448, 9, 0, 0, 0, 0);
        GXInitTexObjLOD(&self->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXLoadTlut(&self->mPalette, 0);
        GXLoadTexObj(&self->mTexture, 0);
        GXSetTevColor(1, self->mColor);
        GXBegin(kGXQuads, 4, 4);
        GXPosition2s16(0, 448 * 16);
        GXTexCoord2s16((s32)(4096.0f * self->u0), (s32)(4096.0f * self->v1));
        GXPosition2s16(0, 0);
        GXTexCoord2s16((s32)(4096.0f * self->u0), (s32)(4096.0f * self->v0));
        GXPosition2s16(512 * 16, 0);
        GXTexCoord2s16((s32)(4096.0f * self->u1), (s32)(4096.0f * self->v0));
        GXPosition2s16(512 * 16, 448 * 16);
        GXTexCoord2s16((s32)(4096.0f * self->u1), (s32)(4096.0f * self->v1));
        GXEnd();
        GXSetZMode(1, 3, 1);
    }
}

void FilmGrainUpdate(FilmGrain* self) {
    s32 way;

    self->mTime++;
    if (self->mIsOff == 0) {
        self->mOffset += 0x80;
        if (self->mOffset >= 0x10000) {
            self->mOffset = 0;
        }
        way = rand() % 3;
        if (way == 0) {
            self->u0 = 0.5f / 512.0f;
            self->u1 = 1.0f - 0.5f / 512.0f;
            self->v0 = 0.5f / 448.0f;
            self->v1 = 1.0f - 0.5f / 448.0f;
        } else if (way == 1) {
            self->u1 = 0.5f / 512.0f;
            self->u0 = 1.0f - 0.5f / 512.0f;
            self->v0 = 0.5f / 448.0f;
            self->v1 = 1.0f - 0.5f / 448.0f;
        } else if (way == 2) {
            self->u0 = 0.5f / 512.0f;
            self->u1 = 1.0f - 0.5f / 512.0f;
            self->v1 = 0.5f / 448.0f;
            self->v0 = 1.0f - 0.5f / 448.0f;
        }
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime > self->mLength) {
            self->mTime = self->mLength;
        }
        self->mColor.a = self->mFrom + (s32)((f32)self->mTime / (f32)self->mLength * (f32)(self->mTo - self->mFrom));
    }
}

void FilmGrainEnd(FilmGrain* self) {
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
}

s32 FilmGrainMessage(FilmGrain* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mIsOff = 0;
        break;
    case 1:
        self->mIsOff = 1;
        break;
    case 2:
        self->mFrom = self->mTo;
        self->mTo = words[1] * 2;
        self->mLength = words[2];
        if (self->mLength == 0) {
            self->mLength = 1;
        }
        self->mTime = 0;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

s32 FilmGrainInit(FilmGrain* self, s32 stage) {
    s32 i;

    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 8, fn_7F234510(stage));
    if (self->mDraw == NULL) {
        return -1;
    }
    self->mOffset = 0;
    self->mColor.r = 255;
    self->mColor.g = 255;
    self->mColor.b = 255;
    self->mColor.a = 128;
    self->mIsOff = 0;
    self->mFrom = 128;
    self->mTo = 128;
    self->mNoise = (u32*)fn_80006954;
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)FilmGrainDraw, self);
    for (i = 0; i < 256; i++) {
        self->mGrays[i] = i * 31 / 256 << 11 | (i * 31 / 256 | i * 63 / 256 << 5);
    }
    GXInitTlutObj(&self->mPalette, self->mGrays, 1, 256);
    return 0;
}

void* NewFilmGrain(s32 stage) {
    FilmGrain* self = ActorNew(10, 0x2000, sizeof(FilmGrain), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FilmGrainUpdate, (ActorFunc)FilmGrainEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FilmGrainInit(self, stage) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FilmGrainMessage);
    }
    return self;
}
