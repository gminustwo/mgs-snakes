#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Game/Effects.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* The whole picture swings to the left and right in waves, as seen by somebody who is dizzy: a copy of it is drawn in 49 strips, each
 * moved to the side. */

enum { kWobbleLines = 50 };

typedef struct PictureWobble {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    s32 x34_[5];                    /* 0x034  what it was made with; not used here */
    s32 mCount;                     /* 0x048  waves so far, below 0 */
    s32 mLeft;                      /* 0x04C  frames of this wave */
    s32 mQuarter;                   /* 0x050  of its length */
    s32 mStart;                     /* 0x054  its height; both in sixteenths of a pixel */
    s32 mWaveLength;                /* 0x058 */
    f32 mWidth;                     /* 0x05C */
    s32 mShifts[kWobbleLines];      /* 0x060 */
    s32 x128_;                      /* 0x128 */
} PictureWobble;
CHECK_SIZEOF(PictureWobble, 0x12C);

void PictureWobbleMove(PictureWobble* self) {
    s32 quarter;
    f32 part, at;
    s32 i;

    if (self->mLeft == 0) {
        self->mCount--;
        self->mQuarter = 30.0f * Random01() + 60.0f;
        self->mLeft = self->mQuarter * 4;
        self->mStart = 1600;
        self->mWaveLength = 2048;
        self->mWidth = 80.0f * Random01() + 80.0f;
    }
    part = (f32)(self->mLeft % self->mQuarter) / (f32)self->mQuarter;
    quarter = self->mLeft / self->mQuarter;
    if (quarter & 1) {
        part = 1.0f - part;
    }
    if (quarter & 2) {
        part = -part;
    }
    for (i = 0; i < kWobbleLines; i++) {
        at = (f32)(s32)(i * (448 * 16) / 50U - self->mStart) / (f32)self->mWaveLength;
        if (self->mLeft <= self->mQuarter * 4) {
            at *= 2.0f * 3.1415927f;
            self->mShifts[i] = part * (self->mWidth * sinf(at));
        }
    }
    if (self->mLeft > 0) {
        self->mLeft--;
    }
}

void PictureWobbleDraw(PictureWobble* self) {
    GXTexObj texture;
    void* copy;
    s32 i, top, bottom, v0, v1;

    copy = fn_8004C3D0();
    GXSetTexCopySrc(0, 0, 512, 448);
    if (copy != NULL) {
        fn_8004B588(4, 1);
        GXSetTexCopyDst(512, 448, kGXRgba8, 0);
        GXInitTexObj(&texture, copy, 512, 448, kGXRgba8, 0, 0, 0);
        GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXCopyTex(copy, 0);
        GXPixModeSync();
    } else {
        copy = fn_8004C6F0();
        fn_8004B784(4, 3);
        GXSetTexCopyDst(256, 224, kGXRgba8, 1);
        GXCopyTex(copy, 0);
        GXPixModeSync();
        GXInitTexObj(&texture, copy, 256, 224, kGXRgba8, 0, 0, 0);
    }
    GXSetZMode(1, 3, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 8, 2, 15);
    GXLoadTexObj(&texture, 0);
    {
        GXColor white = {255, 255, 255, 255};

        GXSetTevColor(1, white);
    }
    fn_8004D870();
    GXBegin(kGXQuads, 4, (kWobbleLines - 1) * 4);
    for (i = 0; i < kWobbleLines - 1; i++) {
        top = i * (448 * 16) / 50;
        bottom = (i + 1) * (448 * 16) / 50;
        v0 = i * 4096 / 50;
        v1 = (i + 1) * 4096 / 50;
        GXPosition2s16(self->mShifts[i] - 10 * 16, top);
        GXTexCoord2s16(0, v0);
        GXPosition2s16(self->mShifts[i] + 522 * 16, top);
        GXTexCoord2s16(4096, v0);
        GXPosition2s16(self->mShifts[i + 1] + 522 * 16, bottom);
        GXTexCoord2s16(4096, v1);
        GXPosition2s16(self->mShifts[i + 1] - 10 * 16, bottom);
        GXTexCoord2s16(0, v1);
    }
    GXEnd();
    fn_8004D990();
    GXSetZMode(1, 3, 1);
}

void PictureWobbleUpdate(PictureWobble* self) {
    PictureWobbleMove(self);
}

void PictureWobbleEnd(PictureWobble* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

s32 PictureWobbleInit(PictureWobble* self) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 140);
    if (self->mDraw == NULL) {
        return -1;
    }
    PictureWobbleMove(self);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)PictureWobbleDraw, self);
    return 0;
}

s32 PictureWobbleMessage(PictureWobble* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 2:
        self->x34_[0] = words[1];
        self->x34_[1] = words[2];
        self->x34_[2] = words[3];
        self->x34_[3] = words[4];
        self->x34_[4] = words[5];
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* fn_7F1A9A28(s32 frames, s32 r4, s32 r5, s32 r6, s32 r7) {
    PictureWobble* self = ActorNew(6, 0x2000, sizeof(PictureWobble), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PictureWobbleUpdate, (ActorFunc)PictureWobbleEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->x34_[0] = frames;
        self->x34_[1] = r4;
        self->x34_[2] = r5;
        self->x34_[3] = r6;
        self->x34_[4] = r7;
        if (PictureWobbleInit(self)) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)PictureWobbleMessage);
    }
    return self;
}
