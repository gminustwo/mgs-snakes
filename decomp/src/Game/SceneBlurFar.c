#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Game/SceneFx.h"
#include "Game/SceneTasks.h"
#include "Sdk/GXVert.h"

/* Blurs what is far behind the depth that a cutscene is sharp at (Game/SceneFocus.c): soft copies of the picture are drawn into it, each a bit
   farther away. Game/SceneBlurNear.c does the same for what is near. */

typedef struct SceneBlur {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    s32 mLayers;                    /* 0x34  up to 8 */
    s32 mTime;                      /* 0x38  300 a second */
    s32 mLength;                    /* 0x3C */
    f32 mTo, mFrom;                 /* 0x40  how strong it is, 0 to 255 */
    s32 x48_;
    GXColor mColor;                 /* 0x4C  white, alpha: how strong it is now */
} SceneBlur;
CHECK_SIZEOF(SceneBlur, 0x50);

enum { kWidth = 512, kHeight = 448, kBlurLayers = 8 };

static SceneBlur* sSceneBlurFar;     /* 8057F908 */

/* Copies the picture for each layer and draws it at the layer's distance: only what lies behind that shows it. */
static void SceneBlurFarDraw(void* data) {
    SceneBlur* self = data;
    Matrix matrix;
    u8 samples[12][2] = {{0, 0}, {0, 0}, {0, 0}, {10, 0}, {10, 0}, {10, 0}, {0, 10}, {0, 10}, {0, 10}, {10, 10}, {10, 10}, {10, 10}};
    f32 projection[7];
    GXTexObj texture;
    u8 rows[7] = {21, 11, 0, 0, 0, 11, 21};
    void* picture;
    s32 i;

    if (self != NULL) {
        f32 begin = SceneFocusFarBegin();
        f32 end = SceneFocusFarEnd();

        GXSetZMode(1, 3, 0);
        for (i = 0; i < self->mLayers; i++) {
            f32 distance, x, y;

            if (self->mColor.a == 0) {
                return;         /* the depth isn't written from now on: the game's mistake */
            }
            MTX44Transpose(&gChannels[0].mProjection, &matrix);
            GXSetProjection((f32(*)[4])&matrix, 0);
            GXGetProjectionv(projection);
            GXSetTevAlphaIn(0, 7, 7, 7, 1);
            GXSetTevColorIn(0, 15, 15, 15, 8);
            GXSetTexCopySrc(0, 0, kWidth, kHeight);
            picture = fn_8004C3D0();
            GXSetCopyFilter(1, samples, 1, rows);
            if (picture != NULL) {
                fn_8004B588(4, 1);
                GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
                GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
            } else {
                picture = fn_8004C6F0();
                fn_8004B784(4, 0);
                GXSetTexCopyDst(kWidth, kHeight, 4, 0);
                GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
            }
            GXCopyTex(picture, 0);
            GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
            GXPixModeSync();
            fn_8004DB50();
            GXLoadTexObj(&texture, 0);
            GXSetTevColor(1, self->mColor);
            distance = begin + (f32)i * (end - begin) / (f32)self->mLayers;
            x = 1.0f / projection[1] * distance;
            y = 1.0f / projection[3] * distance;
            fn_8004D870();
            GXBegin(kGXQuads, 5, 4);
            GXPosition3f32(x, y, -distance);
            GXPosition2s16(0x1000, 0);
            GXPosition3f32(-x, y, -distance);
            GXPosition2s16(0, 0);
            GXPosition3f32(-x, -y, -distance);
            GXPosition2s16(0, 0x1000);
            GXPosition3f32(x, -y, -distance);
            GXPosition2s16(0x1000, 0x1000);
            GXEnd();
            fn_8004D990();
        }
        GXSetZMode(1, 3, 1);
    }
}

static void SceneBlurFarUpdate(SceneBlur* self) {
    s32 i;

    self->mTime += (gFrameTicks + 1) * 5;
    if (self->mTime > self->mLength) {
        self->mTime = self->mLength;
    }
    for (i = 0; i < self->mLayers; i++) {
        self->mColor.a = self->mFrom + (self->mTo - self->mFrom) * ((f32)self->mTime / (f32)self->mLength);
    }
}

static void SceneBlurFarEnd(SceneBlur* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    sSceneBlurFar = NULL;
}

static s32 SceneBlurFarInit(SceneBlur* self, s32 kind, f32 f1, f32 f2) {
    s32 i;

    if (self->mLayers > kBlurLayers) {
        self->mLayers = kBlurLayers;
    }
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510(kind));
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, SceneBlurFarDraw, self);
    for (i = 0; i < self->mLayers; i++) {
        self->mColor.r = 255;
        self->mColor.g = 255;
        self->mColor.b = 255;
        self->mColor.a = 0;
    }
    return 0;
}

/* to: 0 to 128 */
static void SceneBlurFarStart(SceneBlur* self, s32 length, f32 from, f32 to) {
    if (length == 0) {
        length = 1;
    }
    self->mFrom = from;
    self->mTo = 2.0f * to;
    if (self->mTo > 255.0f) {
        self->mTo = 255.0f;
    }
    self->mLength = length;
    self->mTime = 0;
}

/* 0: shown, 1: hidden, 2: how strong it gets, and in what time */
static s32 SceneBlurFarMessage(SceneBlur* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 2:
        SceneBlurFarStart(self, words[2], self->mFrom + (self->mTo - self->mFrom) * ((f32)self->mTime / (f32)self->mLength), words[1]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneBlurFar(s32 layers, s32 kind, f32 f1, f32 f2) {
    SceneBlur* self;

    if (sSceneBlurFar != NULL) {
        SceneBlurFarStart(sSceneBlurFar, 1, 0.0f, 0.0f);
        return NULL;
    }
    self = ActorNew(10, 0x2000, sizeof(SceneBlur), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBlurFarUpdate, (ActorFunc)SceneBlurFarEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLayers = layers;
        SceneBlurFarStart(self, 1, 0.0f, 0.0f);
        if (SceneBlurFarInit(self, kind, f1, f2) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneBlurFarMessage);
        sSceneBlurFar = self;
    }
    return self;
}
