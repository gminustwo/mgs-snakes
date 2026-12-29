#include "Game/SpikeFlash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/CurveTools.h"
#include "Game/SceneColor.h"
#include "Runtime/String.h"

/* A flash of spikes, each made of four sheets through its axis (a gun's, a guess), and the cutscenes' actor that fires it. */

enum { kSpikes = 7, kSheets = 4, kCorners = 4 };

#define kFrames 5.0f
#define kDegree (4095.0f / 360.0f)      /* a full turn is 4096: the game is one off */

typedef struct SpikeFlash {
    Actor mActor;                                   /* 0x000 */
    Prim* mPrim;                                    /* 0x030 */
    Texture* mTexture;                              /* 0x034 */
    Matrix mMatrix;                                 /* 0x038 */
    Vec4 mPoints[kSpikes * kSheets][kCorners];      /* 0x078  their w is never set */
    f32 mRed, mGreen, mBlue, mAlpha;                /* 0x778 */
    f32 mTime;                                      /* 0x788  frames left */
} SpikeFlash;
CHECK_SIZEOF(SpikeFlash, 0x78C);

typedef struct SceneSpikes {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    s32 x70_;                       /* 0x70  0 */
    s32 mColor;                     /* 0x74 */
} SceneSpikes;
CHECK_SIZEOF(SceneSpikes, 0x78);

static void SpikeFlashUpdate(SpikeFlash* self) {
    s32 i, k;
    PrimVertex* vertex;
    Vec4* point;
    f32 alpha;

    alpha = self->mTime / kFrames * self->mAlpha;
    self->mPrim->mBuffer ^= 1;
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (i = 0; i < kSpikes * kSheets; i++) {
        for (k = 0; k < kCorners; k++) {
            point->x = self->mPoints[i][k].x;
            point->y = self->mPoints[i][k].y;
            point->z = self->mPoints[i][k].z;
            vertex->a = alpha;
            point++;
            vertex++;
        }
    }
    self->mTime -= 1.0f;
    if (self->mTime < 0.0f) {
        ActorEnd(self);
    }
}

static void SpikeFlashEnd(SpikeFlash* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 SpikeFlashInit(SpikeFlash* self, const Matrix* at, u32 color) {
    f32 corners[kCorners][3] = {{0.0f, 0.0f, -300.0f}, {0.0f, 200.0f, 0.0f}, {0.0f, -200.0f, 0.0f}, {0.0f, 0.0f, 700.0f}};
    Angles sheet, spike;
    s32 i, j, k, n;
    f32 length, width, start;

    self->mMatrix = *at;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(color >> 8 & 0xFF);
    self->mBlue = (s32)(color >> 16 & 0xFF);
    self->mAlpha = (s32)(color >> 24);
    n = 0;
    spike.x = spike.y = spike.z = 0;
    spike.z = kDegree * (180.0f * Random01());
    for (i = 0; i < kSpikes; i++) {
        sheet.x = sheet.y = sheet.z = 0;
        if (i == 0) {
            spike.x = 0;
            length = 2.0f;
            width = 2.0f;
            start = -100.0f;
        } else {
            length = 0.4f * Random01() + 0.8f;
            width = 1.0f;
            start = 0.0f;
            spike.x = kDegree * (15.0f * Random01() + 30.0f);
        }
        for (j = 0; j < kSheets; j++) {
            for (k = 0; k < kCorners; k++) {
                self->mPoints[n][k].x = corners[k][0];
                self->mPoints[n][k].y = width * corners[k][1];
                self->mPoints[n][k].z = length * corners[k][2] + start;
                TransformSet(&kIdentity);
                TransformTurn(&sheet);
                TransformDirections(&self->mPoints[n][k], &self->mPoints[n][k], 1);
                TransformSet(&kIdentity);
                TransformTurnYXZ(&spike);
                TransformDirections(&self->mPoints[n][k], &self->mPoints[n][k], 1);
            }
            sheet.z += 45.0f * kDegree;
            n++;
        }
        spike.z += 60.0f * kDegree;
    }
    n = 0;
    for (i = 0; i < kSpikes; i++) {
        for (j = 0; j < kSheets; j++) {
            for (k = 0; k < kCorners; k++) {
                TransformSet(&self->mMatrix);
                TransformDirections(&self->mPoints[n][k], &self->mPoints[n][k], 1);
            }
            n++;
        }
    }
    n = 0;
    for (i = 0; i < kSpikes; i++) {
        for (j = 0; j < kSheets; j++) {
            for (k = 0; k < kCorners; k++) {
                self->mPoints[n][k].x += self->mMatrix.mRow[3].x;
                self->mPoints[n][k].y += self->mMatrix.mRow[3].y;
                self->mPoints[n][k].z += self->mMatrix.mRow[3].z;
            }
            n++;
        }
    }
    self->mTime = kFrames;
    return 0;
}

/* The picture is the lower right one of four. */
static s32 SpikeFlashMakeVertices(Prim* prim, Texture* texture, SpikeFlash* self) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i, k;
    f32 u, v, pixelU, pixelV, width, height;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kSpikes * kSheets; i++) {
        for (k = 0; k < kCorners; k++) {
            f32 column = 1.0f, row = 1.0f;

            point->x = self->mPoints[i][k].x;
            point->y = self->mPoints[i][k].y;
            point->z = self->mPoints[i][k].z;
            u = column * (48.0f * (pixelU = texture->mScaleU / 95.0f)) + texture->mU;
            v = row * (48.0f * (pixelV = texture->mScaleV / 95.0f)) + texture->mV;
            width = 47.0f * pixelU;
            height = 47.0f * pixelV;
            if (k % 4 == 0) {
                vertex->u = ToTexCoord(u);
                vertex->v = ToTexCoord(v);
            } else if (k % 4 == 1) {
                vertex->u = ToTexCoord(u);
                vertex->v = ToTexCoord(height + v);
            } else if (k % 4 == 2) {
                vertex->u = ToTexCoord(width + u);
                vertex->v = ToTexCoord(v);
            } else if (k % 4 == 3) {
                vertex->u = ToTexCoord(width + u);
                vertex->v = ToTexCoord(height + v);
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = self->mAlpha;
            point++;
            vertex++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSpikes * kSheets * kCorners * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSpikes * kSheets * kCorners * sizeof(PrimVertex));
    return 1;
}

static s32 SpikeFlashMakePrim(SpikeFlash* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0002, kSpikes * kSheets, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0xD7D8A9);
    if (texture == NULL) {
        return -1;
    }
    SpikeFlashMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewSpikeFlash(const Matrix* at, u32 color) {
    SpikeFlash* self = ActorNew(6, kActorNoLowMemory, sizeof(SpikeFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpikeFlashUpdate, (ActorFunc)SpikeFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SpikeFlashInit(self, at, color) < 0) {
            return NULL;
        }
        if (SpikeFlashMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void SceneSpikesUpdate(SceneSpikes* self) {
    self->x70_ = 0;
}

static void SceneSpikesEnd(SceneSpikes* self) {
    self->x70_ = 0;
}

static void SceneSpikesSetUp(SceneSpikes* self, Matrix* at) {
    self->mMatrix = *at;
    self->x70_ = 0;
    SCENE_COLOR_SET(self->mColor, 128, 128, 128, 64);
}

static s32 SceneSpikesInit(SceneSpikes* self, Matrix* at) {
    SceneSpikesSetUp(self, at);
    return 0;
}

static s32 SceneSpikesMessage(SceneSpikes* self, s32 message, s32 value) {
    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    case 0: {
        void* flash = NewSpikeFlash(&self->mMatrix, self->mColor);

        ActorLink(self, flash);
        break;
    }
    case 1:
        SCENE_COLOR_READ(self->mColor, (s32*)value)
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneSpikes(Matrix* at) {
    SceneSpikes* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SceneSpikes), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneSpikesUpdate, (ActorFunc)SceneSpikesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneSpikesInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneSpikesMessage);
    }
    return self;
}
