#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Mist.h"
#include "Sdk/MTX.h"

/* Mist over the ground: every patch is a box with 5 x 5 sprites that drift through it and start again when they are old. */

enum { kSide = 5, kPatches = 40, kWalkers = 2 };

/* a sprite's age in frames */
enum { kGrown = 200, kFading = 600, kOld = 800 };

typedef struct MistPatch {
    Prim* mPrim;                    /* 0x000 */
    u16 mAges[kSide][kSide];        /* 0x004 */
    Vec4 mSteps[kSide][kSide];      /* 0x038  how each sprite moves; w: how fast it turns */
    Vec4 mSeenMin, mSeenMax;        /* 0x1C8  the box with room for the sprites' size around it */
    Vec4 mMin, mMax;                /* 0x1E8 */
} MistPatch;
CHECK_SIZEOF(MistPatch, 0x208);

/* Somebody who blows it aside. */
typedef struct MistWalker {
    u8 mFlags;                      /* 0x00  1: in use, 2: he goes through the patch that is being drawn */
    const Vec4* mPosition;          /* 0x04 */
    Vec4 mBefore;                   /* 0x08 */
    Vec4 mDirection;                /* 0x18 */
    f32 mRadius2;                   /* 0x28  squared */
    f32 mSpeed;                     /* 0x2C  up to 100 */
} MistWalker;
CHECK_SIZEOF(MistWalker, 0x30);

typedef struct Mist {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mScript;                    /* 0x0034 */
    s32 mWind;                      /* 0x0038  0: none, 1: along x, 2: every sprite its own way, 3: along x and against z (a guess) */
    u8 mCount;                      /* 0x003C */
    MistPatch mPatches[kPatches];   /* 0x0040 */
    u8 mWalkerCount;                /* 0x5180  never counted up */
    MistWalker mWalkers[kWalkers];  /* 0x5184 */
} Mist;
CHECK_SIZEOF(Mist, 0x51E4);

Mist* gMist;                        /* 80555F88  there is one at most */



static void PatchBlow(const Vec4* at, MistPatch* patch, f32 radius2);
static void SpriteBlow(const Vec4* at, const Vec4* point, Vec4* step, u16* age, f32 radius2, f32 speed, f32 size2);
static void SpriteStart(Mist* self, s32 i, s32 j, Vec4* point, Vec4* other, Vec4* step, MistPatch* patch, Vec4* cell);

f64 cos(f64 x);

/* The compiler's library has these two in its math.h. The whole module calls the copies made here. */
INLINE f32 cosf(f32 x) {
    return (f32)cos(x);
}

#ifndef __MWERKS__
#define __frsqrte __builtin_ppc_frsqrte
#endif

INLINE f32 sqrtf(f32 x) {
    volatile f32 root;

    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);

        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        root = (f32)(x * guess);
        return root;
    }
    return x;
}

/* The game's own mistake: without parentheses SQUARE(a - b) is a - b * a - b. */
#define SQUARE(x) x * x

/* Is a ball in the box? Nearly: see SQUARE. */
static s32 BoxHasBall(const f32* min, const f32* max, const f32* at, f32 radius) {
    f32 distance = 0.0f;
    f32 radius2 = radius * radius;
    s32 i;

    for (i = 0; i < 3; i++) {
        if (at[i] < min[i]) {
            distance += SQUARE(at[i] - min[i]);
        } else if (at[i] > max[i]) {
            distance += SQUARE(at[i] - max[i]);
        }
    }
    return distance <= radius2;
}

void MistBlow(const Vec4* at, f32 radius) {
    f32 radius2;
    Matrix matrix;
    s32 i;

    if (gMist != NULL && gMist->mCount != 0) {
        radius2 = radius * radius;
        MatrixTranspose(&gMist->mPatches[0].mPrim->mMatrix, &matrix);
        for (i = 0; i < gMist->mCount; i++) {
            MistPatch* patch = &gMist->mPatches[i];

            if (ChannelsMissBoxAll(&matrix, &patch->mSeenMin, &patch->mSeenMax) != -1 &&
                BoxHasBall(&patch->mSeenMin.x, &patch->mSeenMax.x, &at->x, radius)) {
                PatchBlow(at, patch, radius2);
            }
        }
    }
}

s32 MistAddWalker(const Vec4* at, f32 radius) {
    s32 done = 0;
    s32 i;
    MistWalker* walker;

    if (gMist != NULL && gMist->mWalkerCount < kWalkers) {
        radius *= radius;
        walker = gMist->mWalkers;
        for (i = 0; i < kWalkers && !done; i++, walker++) {
            if (!(walker->mFlags & 1)) {
                walker->mFlags |= 1;
                done = 1;
                walker->mPosition = at;
                walker->mBefore = *at;
                walker->mDirection = lbl_7F493220;
                walker->mSpeed = 0.0f;
                walker->mRadius2 = radius;
            }
        }
    }
    return done;
}

static void WalkersMove(Mist* self) {
    s32 i;
    MistWalker* walker = self->mWalkers;

    for (i = 0; i < kWalkers; i++) {
        if (walker->mFlags & 1) {
            PSVEC4Subtract(walker->mPosition, &walker->mBefore, &walker->mDirection);
            walker->mSpeed = PSVECMag(&walker->mDirection);
            walker->mSpeed = walker->mSpeed < 100.0f ? walker->mSpeed : 100.0f;
            VecNormalize(&walker->mDirection, &walker->mDirection);
            walker->mBefore = *walker->mPosition;
        }
        walker++;
    }
}

static void WalkersFind(Mist* self, const Vec4* min, const Vec4* max) {
    s32 i;
    MistWalker* walker = self->mWalkers;

    for (i = 0; i < kWalkers; i++) {
        if (walker->mFlags & 1) {
            if (BoxHolds(walker->mPosition, min, max)) {
                walker->mFlags |= 2;
            } else {
                walker->mFlags &= ~2;
            }
        }
        walker++;
    }
}

static void WalkersBlow(Mist* self, const Vec4* point, Vec4* step, u16* age, f32 size2) {
    s32 i;
    MistWalker* walker = self->mWalkers;

    for (i = 0; i < kWalkers; i++) {
        if (walker->mFlags & 1 && walker->mFlags & 2) {
            SpriteBlow(walker->mPosition, point, step, age, walker->mRadius2, walker->mSpeed / 1.2f, size2);
        }
        walker++;
    }
}

static void PatchBlow(const Vec4* at, MistPatch* patch, f32 radius2) {
    s32 i, j;
    Prim* prim = patch->mPrim;
    PrimSprite* vertex = prim->mVertices[prim->mBuffer];
    Vec4* point = prim->mPoints[prim->mBuffer];

    for (i = 0; i < kSide; i++) {
        for (j = 0; j < kSide; j++) {
            SpriteBlow(at, point, &patch->mSteps[i][j], &patch->mAges[i][j], radius2, 400.0f, vertex->mWidth * vertex->mWidth);
            point++;
            vertex++;
        }
    }
}

/* Away from the place, if it is close enough; and then it soon fades. */
static void SpriteBlow(const Vec4* at, const Vec4* point, Vec4* step, u16* age, f32 radius2, f32 speed, f32 size2) {
    f32 x = point->x - at->x;
    f32 z = point->z - at->z;
    f32 distance = x * x + z * z;

    if (distance < radius2 + size2 && 0.0f != distance) {
        distance = sqrtf(distance);
        x /= distance;
        z /= distance;
        step->x = x * speed;
        step->z = z * speed;
        if (step->w < 0.03f) {
            step->w += 0.007f;
        }
        if (*age > kGrown && *age < kFading) {
            *age = kFading;
        }
    }
}

static void PatchMove(Mist* self, MistPatch* patch) {
    f32 size;                       /* the first sprite has what is left in the register */
    s32 i, j;
    PrimSprite* vertex; PrimSprite* other;
    Vec4* point; Vec4* otherPoint;
    u16* age;
    Vec4 cell;
    s32 buffer;
    Prim* prim = patch->mPrim;

    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    vertex = prim->mVertices[buffer];
    other = prim->mVertices[1 - buffer];
    point = prim->mPoints[buffer];
    otherPoint = prim->mPoints[1 - buffer];
    PSVEC4Subtract(&patch->mMax, &patch->mMin, &cell);
    cell.x *= 0.25f;
    cell.z *= 0.25f;
    for (i = 0; i < kSide; i++) {
        for (j = 0; j < kSide; j++) {
            age = &patch->mAges[i][j];
            vertex->mWidth = size * cosf(point->w);
            vertex->mHeight = size * sinf(point->w);
            WalkersBlow(self, point, &patch->mSteps[i][j], age, vertex->mWidth);
            switch (self->mWind) {
            case 1:
                if (point->x + patch->mSteps[i][j].x > patch->mMax.x) {
                    point->x = patch->mMax.x;
                } else if (point->x + patch->mSteps[i][j].x < patch->mMin.x) {
                    point->x = patch->mMin.x;
                } else {
                    point->x += patch->mSteps[i][j].x;
                }
                if (point->z + patch->mSteps[i][j].z < patch->mMin.z) {
                    point->z = patch->mMin.z;
                } else {
                    point->z += patch->mSteps[i][j].z;
                }
                point->y += patch->mSteps[i][j].y;
                point->w += patch->mSteps[i][j].w;
                break;
            case 3:
                if (point->x + patch->mSteps[i][j].x > patch->mMax.x) {
                    point->x = patch->mMax.x;
                } else if (point->x + patch->mSteps[i][j].x < patch->mMin.x) {
                    point->x = patch->mMin.x;
                } else {
                    point->x += patch->mSteps[i][j].x;
                }
                if (point->z + patch->mSteps[i][j].z > patch->mMax.z) {
                    point->z = patch->mMax.z;
                } else {
                    point->z += patch->mSteps[i][j].z;
                }
                point->y += patch->mSteps[i][j].y;
                point->w += patch->mSteps[i][j].w;
                break;
            case 2:
            default:
                PSVEC4Add(point, &patch->mSteps[i][j], point);
                break;
            }
            *otherPoint = *point;
            if (*age <= kGrown) {
                f32 part = (f32)*age / 200.0f;

                vertex->a = 11.0f * part;
                size = 1100.0f * part;
            } else if (*age <= kFading) {
                vertex->a = 11;
                size = 1100.0f;
            } else {
                f32 part = (800.0f - (f32)*age) / 200.0f;

                vertex->a = 11.0f * part;
                size = 1100.0f * part;
            }
            if (self->mWind != 1 && self->mWind != 3) {
                if (patch->mSteps[i][j].x < -0.5f) {
                    patch->mSteps[i][j].x += 0.5f;
                } else if (patch->mSteps[i][j].x > 0.5f) {
                    patch->mSteps[i][j].x -= 0.5f;
                }
                if (patch->mSteps[i][j].z < -0.5f) {
                    patch->mSteps[i][j].z += 0.5f;
                } else if (patch->mSteps[i][j].z > 0.5f) {
                    patch->mSteps[i][j].z -= 0.5f;
                }
            }
            (*age)++;
            if (*age >= kOld) {
                SpriteStart(self, i, j, point, otherPoint, &patch->mSteps[i][j], patch, &cell);
                vertex->a = 0;
                other->a = 0;
                *age = 0;
            }
            point++;
            otherPoint++;
            vertex++;
            other++;
        }
    }
}

/* The last message counts. */
static void MistMessages(Mist* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    for (message += count - 1; --count >= 0; message--) {
        switch (message->mWords[0]) {
        case 1:
            self->mWind = 1;
            break;
        case 2:
            self->mWind = 2;
            break;
        case 3:
            self->mWind = 3;
            break;
        default:
            self->mWind = 0;
            break;
        }
    }
}

static void MistUpdate(Mist* self) {
    Matrix matrix;
    s32 i;

    MistMessages(self);
    WalkersMove(self);
    if (gMist->mCount != 0) {
        MatrixTranspose(&self->mPatches[0].mPrim->mMatrix, &matrix);
        for (i = 0; i < self->mCount; i++) {
            MistPatch* patch = &self->mPatches[i];

            if (ChannelsMissBoxAll(&matrix, &patch->mSeenMin, &patch->mSeenMax) == -1 || lbl_8059F24C & 1) {
                patch->mPrim->mKind |= 0x10000;      /* does nothing: the field has 16 bits */
                patch->mPrim->mFlags |= 3 * kPrimHidden;
            } else {
                patch->mPrim->mKind &= ~0x10000;
                patch->mPrim->mFlags &= ~(3 * kPrimHidden);
                WalkersFind(self, &patch->mSeenMin, &patch->mSeenMax);
                PatchMove(self, patch);
            }
        }
    }
}

static void MistEnd(Mist* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        self->mPatches[i].mPrim = fn_7F1C6BB4(self->mPatches[i].mPrim);
    }
    gMist = NULL;
}

static void PatchMakePrim(MistPatch* patch, void* texture) {
    Prim* prim = patch->mPrim;
    PrimSprite* vertex; PrimSprite* other;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    vertex = prim->mVertices[0];
    other = prim->mVertices[1];
    for (i = 0; i < kSide * kSide; i++) {
        vertex->u0 = other->u0 = 0;
        vertex->v0 = other->v0 = 0;
        vertex->u1 = other->u1 = 0x1000;
        vertex->v1 = other->v1 = 0x1000;
        vertex->mWidth = other->mWidth = 1100;
        vertex->mHeight = other->mHeight = 1100;
        vertex->r = other->r = 0xFF;
        vertex->g = other->g = 0xFF;
        vertex->b = other->b = 0xFF;
        vertex->a = other->a = 0;
        vertex++;
        other++;
    }
}

/* A new sprite: where, and which way it goes. */
static void SpriteStart(Mist* self, s32 i, s32 j, Vec4* point, Vec4* other, Vec4* step, MistPatch* patch, Vec4* cell) {
    switch (self->mWind) {
    case 1:
        step->x = 2.0f * (1.0f - 2.0f * Random01());
        step->y = 0.05f + 0.5f * Random01();
        step->z = 10.0f * Random01();
        step->w = 0.008f + Random01() / 100.0f;
        break;
    case 3:
        step->x = 2.0f * (1.0f - 2.0f * Random01());
        step->y = 0.05f + 0.5f * Random01();
        step->z = -10.0f * Random01();
        step->w = 0.008f + Random01() / 100.0f;
        break;
    case 2:
        *step = lbl_7F493220;
        step->w = 0.005f + Random01() / 100.0f;
        break;
    default:
        step->x = 1.0f - 2.0f * Random01();
        step->y = 1.0f + Random01();
        step->z = 1.0f - 2.0f * Random01();
        step->w = 0.005f + Random01() / 100.0f;
        break;
    }
    point->x = patch->mMin.x + i * cell->x + (25.0f - 50.0f * Random01());
    point->y = patch->mMin.y;
    point->z = patch->mMin.z + j * cell->z + (25.0f - 50.0f * Random01());
    point->w = other->w = 6.2831872f * Random01();
    *other = *point;
}

static void PatchStart(Mist* self, MistPatch* patch) {
    s32 j, i;
    Vec4 cell;
    Vec4* point = patch->mPrim->mPoints[0];
    Vec4* other = patch->mPrim->mPoints[1];

    PSVEC4Subtract(&patch->mMax, &patch->mMin, &cell);
    cell.x *= 0.25f;
    cell.z *= 0.25f;
    for (i = 0; i < kSide; i++) {
        for (j = 0; j < kSide; j++) {
            SpriteStart(self, i, j, point, other, &patch->mSteps[i][j], patch, &cell);
            patch->mAges[i][j] = 800.0f * Random01();
            point++;
            other++;
        }
    }
}

/* s: the wind, b: the boxes, two corners each */
static void MistReadScript(Mist* self) {
    u8 count = 0;
    MistPatch* patch = self->mPatches;
    Vec4 center, half;

    switch (ScriptNumber('s', 0)) {
    case 1:
        self->mWind = 1;
        break;
    case 2:
        self->mWind = 2;
        break;
    case 3:
        self->mWind = 3;
        break;
    default:
        self->mWind = 0;
        break;
    }
    ScriptFind('b');
    while (ScriptMore() != NULL && count < kPatches) {
        ScriptFloats3(ScriptMore(), &patch->mMin.x);
        ScriptFloats3(ScriptMore(), &patch->mMax.x);
        PSVEC4Subtract(&patch->mMax, &patch->mMin, &half);
        PSVEC4Scale(&half, &half, 0.5f);
        PSVEC4Add(&patch->mMin, &half, &center);
        half.x += 650.0f;
        half.z += 650.0f;
        PSVEC4Subtract(&center, &half, &patch->mSeenMin);
        PSVEC4Add(&center, &half, &patch->mSeenMax);
        patch++;
        count++;
    }
    self->mCount = count;
}

static s32 MistInit(Mist* self, s32 name, s32 script) {
    s32 i;
    void* texture;

    self->mName = name;
    self->mScript = script;
    MistReadScript(self);
    texture = TextureFind(0x98909E);
    for (i = 0; i < self->mCount; i++) {
        if ((self->mPatches[i].mPrim = PrimNew(kPrimBlended | kPrimFog | kPrimTextured | kPrimSpritesTurned, kSide * kSide, 1, 0)) != NULL) {
            PatchMakePrim(&self->mPatches[i], texture);
            PatchStart(self, &self->mPatches[i]);
        } else {
            return -1;
        }
    }
    MistAddWalker(&gSnakePosition, gSnakeControl->x40_);
    return 0;
}

void* NewMist(s32 name, s32 script) {
    Mist* self = ActorNew(6, 0x2000, sizeof(Mist), 0);

    gMist = self;
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MistUpdate, (ActorFunc)MistEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MistInit(self, name, script) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
