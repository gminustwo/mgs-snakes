#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Runtime/String.h"

/* Short lines that fly out one way and fall. The same as Game/LineBurst.c, except that it doesn't slow down with the game, all vertices fade
 * alike, and the caller says how fast the lines fall and slow down. */

enum { kLines = 16, kLinePoints = 3, kLineVertices = kLines * kLinePoints };

typedef struct LineShower {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 mTime;                      /* 0x034 */
    Vec4 mVelocities[kLines];       /* 0x038 */
    s32 mAlpha;                     /* 0x138  at the start */
    s32 mLife;                      /* 0x13C  frames */
    f32 mFall;                      /* 0x140  how much faster it falls each frame */
    f32 mDrag;                      /* 0x144  what is left of its speed after a frame */
} LineShower;
CHECK_SIZEOF(LineShower, 0x148);

static void LineShowerUpdate(LineShower* self) {
    Vec4* points;
    Vec4* last;
    PrimVertex* vertex;
    s32 k;
    Vec4* velocity;
    s32 i;

    if (++self->mTime > self->mLife) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    self->mPrim->mBuffer ^= 1;
    velocity = self->mVelocities;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    last = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < kLines; i++) {
        for (k = 0; k < kLinePoints; k++) {
            if (vertex->a != 0) {
                vertex->a -= 2;
            }
            if (vertex->g != 0) {
                vertex->g -= 2;
            }
            vertex++;
        }
        memcpy(&points[1], last, 2 * sizeof(Vec4));
        PSVECAdd(last, velocity, points);
        velocity->x *= self->mDrag;
        velocity->y = self->mDrag * (velocity->y - self->mFall);
        velocity->z *= self->mDrag;
        velocity++;
        points += kLinePoints;
        last += kLinePoints;
    }
}

static void LineShowerEnd(LineShower* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void LineShowerMake(LineShower* self, Texture* texture, Vec4* at, Vec4* direction, f32 speed, f32 fall, f32 drag) {
    Vec4* points;
    Vec4* velocity;
    PrimVertex* vertex;
    s32 i, k;
    Matrix matrix;
    Vec4 way;
    Angles turn;

    self->mFall = fall;
    self->mDrag = drag;
    if (direction != NULL) {
        VecNormalize(direction, &way);
    } else {
        way.x = RandomBothWays();
        way.y = RandomBothWays();
        way.z = RandomBothWays();
    }
    fn_7F22F07C(&matrix, &way, at);
    points = self->mPrim->mPoints[0];
    vertex = self->mPrim->mVertices[0];
    velocity = self->mVelocities;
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
            vertex++;
            points++;
        }
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kLineVertices * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kLineVertices * sizeof(PrimVertex));
}

static s32 LineShowerInit(LineShower* self, Vec4* at, Vec4* direction, f32 speed, f32 fall, f32 drag) {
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
    self->mTime = 0;
    LineShowerMake(self, texture, at, direction, speed, fall, drag);
    return 0;
}

void* fn_7F229328(Vec4* at, Vec4* direction, f32 speed) {
    LineShower* self = ActorNew(6, kActorNoLowMemory, sizeof(LineShower), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LineShowerUpdate, (ActorFunc)LineShowerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAlpha = 40;
        self->mLife = 40;
        if (LineShowerInit(self, at, direction, speed, 1.0f, 0.8f) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F229414(Vec4* at, Vec4* direction, f32 speed, s32 alpha, s32 frames, f32 fall, f32 drag) {
    LineShower* self = ActorNew(6, kActorNoLowMemory, sizeof(LineShower), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LineShowerUpdate, (ActorFunc)LineShowerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAlpha = alpha;
        self->mLife = frames;
        if (LineShowerInit(self, at, direction, speed, fall, drag) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
