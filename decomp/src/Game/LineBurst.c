#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/SceneFx.h"
#include "Runtime/String.h"

/* A burst of short lines that fly apart and fall, as where a camera breaks. Each has three points: the first one flies, the others follow. */

enum { kLines = 16, kLinePoints = 3, kLineVertices = kLines * kLinePoints };

typedef struct LineBurst {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mVelocities[kLines];       /* 0x034 */
    f32 mAlphas[kLineVertices];     /* 0x134 */
    f32 mGreens[kLineVertices];     /* 0x1F4 */
    s32 mAlpha;                     /* 0x2B4  at the start */
    f32 mLife;                      /* 0x2B8  frames */
    f32 mTime;                      /* 0x2BC */
} LineBurst;
CHECK_SIZEOF(LineBurst, 0x2C0);


static void LineBurstUpdate(LineBurst* self) {
    Vec4* points;
    Vec4* last;
    Vec4* velocity;
    PrimVertex* vertex;
    s32 i;
    f32* alpha;
    f32* green;
    s32 k;
    Vec4 way;

    self->mTime += lbl_7F47E5D0;
    if (self->mTime > self->mLife) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    self->mPrim->mBuffer ^= 1;
    velocity = self->mVelocities;
    alpha = self->mAlphas;
    green = self->mGreens;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    last = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < kLines; i++) {
        for (k = 0; k < kLinePoints; k++) {
            if (*alpha) {
                *alpha -= 2.0f * lbl_7F47E5D0;
                if (*alpha < 0.0f) {
                    *alpha = 0.0f;
                }
            }
            vertex->a = *alpha;
            if (*green) {
                *green -= 2.0f * lbl_7F47E5D0;
                if (*green < 0.0f) {
                    *green = 0.0f;
                }
            }
            vertex->g = *green;
            alpha++;
            green++;
            vertex++;
        }
        PSVECSubtract(&last[0], &last[1], &way);
        PSVECScale(&way, &way, lbl_7F47E5D0);
        PSVECAdd(&way, &last[1], &points[1]);
        PSVECSubtract(&last[1], &last[2], &way);
        PSVECScale(&way, &way, lbl_7F47E5D0);
        PSVECAdd(&way, &last[2], &points[2]);
        PSVECScale(velocity, &way, lbl_7F47E5D0);
        PSVECAdd(&last[0], &way, &points[0]);
        velocity->x -= lbl_7F47E5D0 * (velocity->x - 0.8f * velocity->x);
        velocity->y -= lbl_7F47E5D0 * (velocity->y - 0.8f * (velocity->y - lbl_7F47E5D0));
        if (velocity->y < 0.0f) {
            velocity->y = -3.0f;
        }
        velocity->z -= lbl_7F47E5D0 * (velocity->z - 0.8f * velocity->z);
        velocity++;
        last += 3;
        points += 3;
    }
}

static void LineBurstEnd(LineBurst* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void LineBurstMake(LineBurst* self, Texture* texture, const Vec4* at, const Vec4* direction, f32 speed) {
    Vec4* points;
    Vec4* velocity;
    PrimVertex* vertex;
    s32 i, k;
    f32* alpha;
    f32* green;
    Matrix matrix;
    Vec4 way;
    Angles turn;

    if (direction != NULL) {
        VecNormalize(direction, &way);
    } else {
        way.x = RandomBothWays();
        way.y = RandomBothWays();
        way.z = RandomBothWays();
    }
    fn_7F22F07C(&matrix, &way, (Vec4*)at);
    points = self->mPrim->mPoints[0];
    vertex = self->mPrim->mVertices[0];
    velocity = self->mVelocities;
    alpha = self->mAlphas;
    green = self->mGreens;
    for (i = 0; i < kLines; i++, velocity++) {
        velocity->x = 0.0f;
        velocity->y = 0.0f;
        if (speed <= 0.0f) {
            velocity->z = 24.0f + 16.0f * Random01();
        } else {
            velocity->z = 0.5f * speed * (1.0f + Random01());
        }
        velocity->w = 0.0f;
        turn.x = (u32)Random() % 682 - 341;
        turn.y = (u32)Random() % 682 - 341;
        turn.z = 0;
        TransformSet(&matrix);
        TransformTurn(&turn);
        TransformDirections(velocity, velocity, 1);
        for (k = 0; k < kLinePoints; k++) {
            *points = *at;
            if (k & 1) {
                vertex->u = 4096;
                vertex->v = 4096;
            } else {
                vertex->u = 0;
                vertex->v = 0;
            }
            if (k != 0) {
                vertex->mFlags = 0xFFF;
            } else {
                vertex->mFlags = 0x8FFF;
            }
            vertex->q = 0x1000;
            vertex->r = 0xB0;
            vertex->g = (s32)(64.0f * RandomBothWays()) + 0x60;
            vertex->b = 0x50;
            vertex->a = self->mAlpha;
            *alpha = vertex->a;
            *green = vertex->g;
            vertex++;
            alpha++;
            green++;
            points++;
        }
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kLineVertices * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kLineVertices * sizeof(PrimVertex));
}

static s32 LineBurstInit(LineBurst* self, const Vec4* at, const Vec4* direction, f32 speed) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xB0001, kLines, kLinePoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    texture = TextureFind(0x6FFBF1);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    self->mTime = 0.0f;
    LineBurstMake(self, texture, at, direction, speed);
    return 0;
}

void* NewLineBurst(const Vec4* at, const Vec4* direction, s32 alpha, s32 frames, f32 speed) {
    LineBurst* self = ActorNew(6, kActorNoLowMemory, sizeof(LineBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LineBurstUpdate, (ActorFunc)LineBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAlpha = alpha;
        self->mLife = frames;
        if (LineBurstInit(self, at, direction, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
