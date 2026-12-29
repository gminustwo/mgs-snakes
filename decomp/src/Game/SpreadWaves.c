#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/SpreadEffects.h"
#include "Runtime/Math.h"

/* Level squares with a picture that grow from a place, slower and slower, and fade in the second half of their life. */

typedef struct Wave {
    Vec4 mCorners[4];               /* 0x00 */
    Vec4 mVelocities[4];            /* 0x40 */
    f32 mSpeed;                     /* 0x80 */
    f32 mSlowing;                   /* 0x84 */
    s32 mLife;                      /* 0x88  1/300 s */
    u8 x8c_[4];
    s32 mFullLife;                  /* 0x90 */
    struct Wave* mNext;             /* 0x94 */
} Wave;
CHECK_SIZEOF(Wave, 0x98);

typedef struct SpreadWaves {
    Actor mActor;                   /* 0x00 */
    Wave* mWaves;                   /* 0x30 */
    Wave* mUsed;                    /* 0x34 */
    Wave* mUnused;                  /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mAt;                     /* 0x44 */
    s16 mTime;                      /* 0x84  as long as it is 0 or more, new ones come; -1: none */
    s16 mPerFrame;                  /* 0x86 */
    s16 mPieces;                    /* 0x88 */
    s16 mPoints;                    /* 0x8A  of a piece */
    f32 mSize;                      /* 0x8C */
    u8 x90_[4];
    s16 mLife;                      /* 0x94 */
    f32 mSpeed;                     /* 0x98 */
    f32 mSlowing;                   /* 0x9C */
    u32 mColor;                     /* 0xA0 */
} SpreadWaves;
CHECK_SIZEOF(SpreadWaves, 0xA4);

static void SpreadWavesMove(SpreadWaves* self) {
    Wave* wave = self->mUsed;
    Wave* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    Wave* next;
    s32 r, g, b, a;
    s32 i;
    f32 half;

    if (wave != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (wave != NULL) {
        next = wave->mNext;
        r = self->mColor & 0xFF;
        g = self->mColor >> 8 & 0xFF;
        b = self->mColor >> 16 & 0xFF;
        a = self->mColor >> 24 & 0xFF;
        wave->mSpeed -= wave->mSlowing * EffectSpeed();
        if (wave->mSpeed > 0.0f) {
            for (i = 0; i < 4; i++) {
                wave->mCorners[i].x += wave->mVelocities[i].x * EffectSpeed();
                wave->mCorners[i].y += wave->mVelocities[i].y * EffectSpeed();
                wave->mCorners[i].z += wave->mVelocities[i].z * EffectSpeed();
            }
            EffectDirection(&wave->mVelocities[0], &wave->mVelocities[0]);
            EffectScale(&wave->mVelocities[0], &wave->mVelocities[0], wave->mSpeed);
            EffectDirection(&wave->mVelocities[1], &wave->mVelocities[1]);
            EffectScale(&wave->mVelocities[1], &wave->mVelocities[1], wave->mSpeed);
            EffectDirection(&wave->mVelocities[2], &wave->mVelocities[2]);
            EffectScale(&wave->mVelocities[2], &wave->mVelocities[2], wave->mSpeed);
            EffectDirection(&wave->mVelocities[3], &wave->mVelocities[3]);
            EffectScale(&wave->mVelocities[3], &wave->mVelocities[3], wave->mSpeed);
        } else {
            wave->mSpeed = 0.0f;
        }
        half = 0.5f * wave->mFullLife;
        if (wave->mLife < half) {
            f32 part = wave->mLife / half;

            r = r * part;
            g = g * part;
            b = b * part;
            a = a * part;
        }
        point[0] = wave->mCorners[0];
        point[1] = wave->mCorners[1];
        point[2] = wave->mCorners[2];
        point[3] = wave->mCorners[3];
        point += 4;
        for (i = 0; i < 4; i++) {
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
            vertex++;
        }
        wave->mLife -= 5.0f * EffectSpeed();
        if (wave->mLife < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = wave->mNext;
            }
            wave->mNext = self->mUnused;
            self->mUnused = wave;
        } else {
            before = wave;
        }
        wave = next;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPoints / 4; count++) {
            for (i = 0; i < 4; i++) {
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
                *point++ = lbl_7F493220;
            }
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

void EffectScale(Vec4* to, Vec4* from, f32 scale) {
    to->x = from->x * scale;
    to->y = from->y * scale;
    to->z = from->z * scale;
    to->w = 1.0f;
}

void EffectDirection(Vec4* to, Vec4* from) {
    f32 length = EffectRoot(from->x * from->x + from->y * from->y + from->z * from->z);

    if (length < 0.0001f) {
        to->x = to->y = to->z = to->w = 0.0f;
        return;
    }
    to->x = from->x / length;
    to->y = from->y / length;
    to->z = from->z / length;
    to->w = 0.0f;
}

f32 EffectRoot(f32 x) {
    f32 root = sqrtf(x);

    if (FloatKind(root) == kFloatNan) {
        root = 0.0f;
    }
    return root;
}

f32 EffectSpeed(void) {
    if (lbl_7F47E5D0 < 0.1f) {
        return 0.1f;
    }
    if (lbl_7F47E5D0 > 10.0f) {
        return 10.0f;
    }
    return lbl_7F47E5D0;
}

/* A level square around 0, its corners this far out along x and z. */
#define SET_CORNERS(corners, size) \
    corners[0].x = -(size);        \
    corners[0].y = 0.0f;           \
    corners[0].z = -(size);        \
    corners[0].w = 1.0f;           \
    corners[1].x = (size);         \
    corners[1].y = 0.0f;           \
    corners[1].z = -(size);        \
    corners[1].w = 1.0f;           \
    corners[2].x = -(size);        \
    corners[2].y = 0.0f;           \
    corners[2].z = (size);         \
    corners[2].w = 1.0f;           \
    corners[3].x = (size);         \
    corners[3].y = 0.0f;           \
    corners[3].z = (size);         \
    corners[3].w = 1.0f

static void SpreadWavesAdd(SpreadWaves* self) {
    Vec4 corners[4];
    Vec4 at;
    Angles angles;
    s32 i;
    Wave* wave;

    for (i = 0; i < self->mPerFrame; i++) {
        wave = self->mUnused;
        if (wave == NULL) {
            break;
        }
        self->mUnused = wave->mNext;
        wave->mNext = self->mUsed;
        self->mUsed = wave;
        SET_CORNERS(corners, self->mSize);
        angles.x = 0;
        angles.y = 0;
        angles.z = 0;
        at = self->mAt.mRow[3];
        TransformMake(&at, &angles);
        TransformPoints(corners, wave->mCorners, 4);
        wave->mSpeed = self->mSpeed;
        wave->mSlowing = self->mSlowing;
        SET_CORNERS(corners, self->mSpeed);
        at = lbl_7F493220;
        TransformMake(&at, &angles);
        TransformPoints(corners, wave->mVelocities, 4);
        wave->mLife = wave->mFullLife = self->mLife;
    }
}

static void SpreadWavesUpdate(SpreadWaves* self) {
    if (self->mTime < 0) {
        self->mTime = -1;
    } else {
        SpreadWavesAdd(self);
    }
    self->mTime -= 5;
    SpreadWavesMove(self);
}

static void SpreadWavesEnd(SpreadWaves* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mWaves != NULL) {
        MemoryFreeLater(self->mWaves);
    }
}

static void WavesLink(Wave* wave, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        wave->mNext = wave + 1;
        wave++;
    }
    wave->mNext = NULL;
}

/* One corner, the same in both buffers. */
#define SET_VERTEX(n, tu, tv, flags) \
    vertex0[n].u = tu;               \
    vertex1[n].u = tu;               \
    vertex0[n].v = tv;               \
    vertex1[n].v = tv;               \
    vertex0[n].q = 0x1000;           \
    vertex1[n].q = 0x1000;           \
    vertex0[n].mFlags = flags;       \
    vertex1[n].mFlags = flags;       \
    vertex0[n].r = 0;                \
    vertex1[n].r = 0;                \
    vertex0[n].g = 0;                \
    vertex1[n].g = 0;                \
    vertex0[n].b = 0;                \
    vertex1[n].b = 0;                \
    vertex0[n].a = 0x24;             \
    vertex1[n].a = 0x24

static void SpreadWavesMakePrim(Prim* prim, Texture* texture, s32 count) {
    s32 pieces = count / 128;
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];

    for (i = 0; i < pieces; i++) {
        for (k = 0; k < 32; k++) {
            SET_VERTEX(0, 0, 0, 0x8FFF);
            SET_VERTEX(1, 0x1000, 0, 0x8FFF);
            SET_VERTEX(2, 0, 0x1000, 0xFFF);
            SET_VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex0 += 4;
            vertex1 += 4;
        }
        *point0++ = lbl_7F493220;   /* once per piece, not once per point */
        *point1++ = lbl_7F493220;
    }
}

static s32 SpreadWavesInit(SpreadWaves* self) {
    Prim* prim;
    Texture* texture = TextureFind(0x133522);

    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mWaves = GV_AllocMemory(self->mPoints / 4 * (self->mPieces * sizeof(Wave)));
    if (self->mWaves == NULL) {
        return -1;
    }
    WavesLink(self->mWaves, self->mPieces * (self->mPoints / 4));
    self->mUsed = NULL;
    self->mUnused = self->mWaves;
    prim = self->mPrim = PrimNew(0xB0002, self->mPieces, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    SpreadWavesMakePrim(prim, texture, self->mPieces * self->mPoints);
    return 0;
}

static s32 SpreadWavesMessage(SpreadWaves* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mPerFrame = 1;
        self->mSize = values[1] / 100.0f;
        self->mLife = values[2];
        self->mSpeed = values[3] / 100.0f;
        self->mSlowing = values[4] / 100.0f;
        self->mTime = 1;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSpreadWaves(const Matrix* at, s32 count, u32 color) {
    SpreadWaves* self = ActorNew(9, kActorNoLowMemory, sizeof(SpreadWaves), 0);

    if (self != NULL) {
        self->mTime = -1;
        self->mPieces = (count + 127) / 128;
        self->mPoints = 128;
        self->mAt = *at;
        self->mColor = color;
        ActorSetFuncs(self, (ActorFunc)SpreadWavesUpdate, (ActorFunc)SpreadWavesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SpreadWavesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SpreadWavesMessage);
    }
    return self;
}
