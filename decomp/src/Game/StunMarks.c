#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/HeadMarks.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Three sparks that wind upwards from a head, one after the other, each with a line behind it (over somebody who is stunned: a guess).
 * A spark was to burst into eight at its end, but never does: see StunMarksUpdate. */

enum { kMarks = 3, kTrail = 8, kStarts = 49, kWindFrames = 64, kBurstFrames = 32 };

enum {
    kMarkWaits,
    kMarkStarts,
    kMarkWinds,
    kMarkBursts,
    kMarkFlies,
    kMarkEnds,
    kMarkEndsLater                  /* waits again after that; nothing goes here */
};

typedef struct StunMarks {
    Actor mActor;                   /* 0x000 */
    Vec4 mPoints[kMarks][kTrail];   /* 0x030  before the matrix, the newest first */
    Vec4 mSpeeds[kMarks][kTrail];   /* 0x1B0  of the eight that fly; while it winds: radius, speed up, turns by height, and the middle in [1] */
    s32 mStates[kMarks];            /* 0x330 */
    s16 mStarts[kMarks];            /* 0x33C  mTime then */
    s16 mLeft[kMarks];              /* 0x342  frames of that state */
    Prim* mSparks;                  /* 0x348 */
    Prim* mLines;                   /* 0x34C */
    Matrix* mMatrix;                /* 0x350 */
    s32 mTime;                      /* 0x354 */
} StunMarks;
CHECK_SIZEOF(StunMarks, 0x358);

static void StunMarksUpdate(StunMarks* self) {
    s32 i;
    Vec4* spark;
    Vec4* line;
    Vec4* point;
    Vec4* speed;
    PrimSprite* sprite;
    Vec4* eye;
    s32 k;
    s32 buffer;
    Vec4 way;
    Matrix matrix;

    eye = &gChannels[0].mCamera.mRow[3];
    self->mSparks->mBuffer ^= 1;
    self->mLines->mBuffer ^= 1;
    buffer = self->mSparks->mBuffer;
    speed = self->mSpeeds[0];
    point = self->mPoints[0];
    spark = self->mSparks->mPoints[buffer];
    line = self->mLines->mPoints[buffer];
    sprite = self->mSparks->mVertices[buffer];
    PrimUseTexture(self->mSparks, gTextureSet);
    PrimUseTexture(self->mLines, gTextureSet);
    memcpy(self->mSparks->mPoints[buffer], self->mSparks->mPoints[1 - buffer], kMarks * kTrail * sizeof(Vec4));
    memcpy(self->mLines->mPoints[buffer], self->mLines->mPoints[1 - buffer], kMarks * kTrail * sizeof(Vec4));
    memcpy(self->mSparks->mVertices[buffer], self->mSparks->mVertices[1 - buffer], kMarks * kTrail * sizeof(PrimSprite));
    memcpy(self->mLines->mVertices[buffer], self->mLines->mVertices[1 - buffer], kMarks * kTrail * sizeof(PrimVertex));
    for (i = 0; i < kMarks; i++) {
        switch (self->mStates[i] & 0xF) {
        case kMarkWaits:
            if (self->mStarts[i] < self->mTime) {
                self->mStates[i]++;
            }
            break;
        case kMarkStarts:
            speed[1].x = 50.0f * RandomBothWays();
            speed[1].y = 200.0f;
            speed[1].z = 50.0f * RandomBothWays();
            speed[1].w = 0.0f;
            speed[0].x = 10.0f * RandomBothWays();
            speed[0].y = 5.0f;
            speed[0].z = RandomBothWays() / (6.0f * 3.1415927f);
            speed[0].w = RandomBothWays() / (6.0f * 3.1415927f);
            sprite->mWidth = 20;
            sprite->mHeight = 20;
            for (k = 0; k < kTrail; k++) {
                point[k] = speed[1];
            }
            TransformSet(self->mMatrix);
            TransformPoints(point, spark, 1);
            TransformPoints(point, line, kTrail);
            self->mStates[i]++;
            break;
        case kMarkWinds:
            if (self->mTime % 3 == 0) {
                memmove(&point[1], &point[0], (kTrail - 1) * sizeof(Vec4));
            }
            point->y += speed->y;
            point->x = speed[0].x * cosf(speed[0].z * point->y) + speed[1].x;
            point->z = speed[0].x * sinf(speed[0].w * point->y) + speed[1].z;
            speed->y *= 0.95f;
            TransformSet(self->mMatrix);
            TransformPoints(point, spark, 1);
            TransformPoints(point, line, kTrail);
            if (--self->mLeft[i] < 0) {
                self->mStates[i] = self->mStates[i]++;      /* the game's mistake: the state stays as it is */
            }
            break;
        case kMarkBursts:
            for (k = 0; k < kTrail; k++) {
                f32 angle;

                spark[k] = spark[0];
                point[k] = lbl_7F493220;
                angle = k * (3.1415927f / 4.0f);
                speed[k].x = 2.0f * cosf(angle);
                speed[k].y = 2.0f * sinf(angle);
                speed[k].z = 0.0f;
                speed[k].w = 0.0f;
                sprite[k].a = 0x40;
                sprite[k].mWidth = 10;
                sprite[k].mHeight = 10;
            }
            self->mLeft[i] = kBurstFrames;
            self->mStates[i]++;
            break;
        case kMarkFlies:
            for (k = 0; k < kTrail; k++) {
                PSVECAdd(&speed[k], &point[k], &point[k]);
                PSVECScale(&speed[k], &speed[k], 0.95f);
                if (sprite[k].a != 0) {
                    sprite[k].a -= 2;
                }
            }
            PSVECSubtract(eye, line, &way);
            fn_7F22F07C(&matrix, &way, line);
            TransformSet(&matrix);
            TransformPoints(point, spark, kTrail);
            memmove(&line[1], &line[0], (kTrail - 1) * sizeof(Vec4));
            if (--self->mLeft[i] < 0) {
                self->mStates[i] = self->mStates[i]++;      /* here too */
            }
            break;
        case kMarkEndsLater:
            self->mLeft[i] = kWindFrames;
            self->mStarts[i] = self->mTime + kStarts;
        case kMarkEnds:
            for (k = 0; k < kTrail; k++) {
                spark[k] = lbl_7F493220;
                line[k] = lbl_7F493220;
                speed[k] = lbl_7F493220;
                point[k] = lbl_7F493220;
                sprite[k].mWidth = 0;
                sprite[k].mHeight = 0;
                sprite[k].a = 0x80;
            }
            self->mStates[i]++;
            break;
        default:
            self->mStates[i] = kMarkWaits;
            break;
        }
        speed += kTrail;
        point += kTrail;
        spark += kTrail;
        line += kTrail;
        sprite += kTrail;
    }
    self->mTime++;
}

static void StunMarksEnd(StunMarks* self) {
    if (self->mSparks != NULL) {
        PrimDelete(self->mSparks);
    }
    if (self->mLines != NULL) {
        PrimDelete(self->mLines);
    }
}

static void StunMarksFill(StunMarks* self, Texture* spark, Texture* line) {
    s32 i, k;
    Vec4* point;
    PrimSprite* sprite;
    PrimVertex* vertex;
    s16 u[2], v[2];

    u[0] = 0;
    v[0] = 0;
    u[1] = 0x1000;
    v[1] = 0x1000;
    point = self->mSparks->mPoints[0];
    sprite = self->mSparks->mVertices[0];
    vertex = self->mLines->mVertices[0];
    for (i = 0; i < kMarks; i++) {
        self->mStates[i] = kMarkWaits;
        self->mStarts[i] = i * kStarts;
        self->mLeft[i] = kWindFrames;
        for (k = 0; k < kTrail; k++) {
            *point = lbl_7F493220;
            self->mSpeeds[0][0] = lbl_7F493220;     /* always the first one */
            vertex->u = u[k & 1];
            vertex->v = v[k & 1];
            vertex->q = 0xFFE;
            vertex->mFlags = k != 0 ? 0xFFF : 0x8FFF;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = vertex->r = 0x80;
            sprite->g = vertex->g = 0x80;
            sprite->b = vertex->b = 0x80;
            sprite->a = 0x80;
            vertex->a = 0x80 - k * 16;
            point++;
            sprite++;
            vertex++;
        }
    }
    memcpy(self->mSparks->mPoints[1], self->mSparks->mPoints[0], kMarks * kTrail * sizeof(Vec4));
    memcpy(self->mSparks->mVertices[1], self->mSparks->mVertices[0], kMarks * kTrail * sizeof(PrimSprite));
    memcpy(self->mLines->mPoints[1], self->mSparks->mPoints[0], kMarks * kTrail * sizeof(Vec4));
    memcpy(self->mLines->mVertices[1], self->mLines->mVertices[0], kMarks * kTrail * sizeof(PrimVertex));
    memcpy(self->mPoints, self->mSpeeds, sizeof(self->mPoints));
}

static s32 StunMarksInit(StunMarks* self, Matrix* matrix) {
    Texture* spark;
    Prim* prim;
    Texture* line;

    spark = TextureFind(0xBC98FB);
    if (spark == NULL) {
        return -1;
    }
    prim = self->mSparks = PrimNew(0xA0004, 1, kMarks * kTrail, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, spark);
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    line = TextureFind(0x837EA4);
    if (line == NULL) {
        return -1;
    }
    prim = self->mLines = PrimNew(0x5B0001, 1, kMarks * kTrail, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, line);
    prim->mAlpha = 0x44;
    prim->mFlags |= 0xE000;
    self->mTime = 0;
    self->mMatrix = matrix;
    StunMarksFill(self, spark, line);
    PrimUseTexture(self->mSparks, gTextureSet);
    PrimUseTexture(self->mLines, gTextureSet);
    return 0;
}

void* NewStunMarks(Matrix* matrix) {
    StunMarks* self = ActorNew(6, kActorNoLowMemory, sizeof(StunMarks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StunMarksUpdate, (ActorFunc)StunMarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StunMarksInit(self, matrix) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
