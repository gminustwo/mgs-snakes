#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Bullet.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SceneActors.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Bits of a model thrown out of a box, some every few frames. They fall, bounce off walls and floors (or stay there, or go through),
 * and change their color together. */

typedef struct ScatterBit {
    Vec4 mAt;                       /* 0x00 */
    Angles mAngles;                 /* 0x10 */
    Vec4 mScale;                    /* 0x18 */
    Vec4 mVelocity;                 /* 0x28 */
    Vec4 mSpin;                     /* 0x38  added to its angles */
    f32 mLife;                      /* 0x48  frames; 0: not there */
    s32 mBounces;                   /* 0x4C */
    s32 x50_;                       /* 0x50 */
} ScatterBit;
CHECK_SIZEOF(ScatterBit, 0x54);

enum { kScatterBounces = 0, kScatterStays = 1, kScatterFalls = 2 };     /* at a wall or a floor */

typedef struct Scatter {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30  they fly along its z */
    Instances* mInstances;          /* 0x70 */
    ScatterBit* mBits;              /* 0x74 */
    f32 mGravity;                   /* 0x78 */
    f32 mScaleMin, mScaleMax;       /* 0x7C */
    f32 mLifeMin, mLifeMax;         /* 0x84 */
    f32 mSpeedMin, mSpeedMax;       /* 0x8C */
    f32 mClock;                     /* 0x94  since the last were thrown */
    s32 mCount;                     /* 0x98 */
    s32 mTurn[3];                   /* 0x9C  the directions they are thrown in: from here, */
    s32 mTurnRange[3];              /* 0xA8  so far */
    s32 mBurst;                     /* 0xB4  how many at once */
    s32 mPeriod;                    /* 0xB8 */
    s32 mIsOn;                      /* 0xBC */
    s32 mKind;                      /* 0xC0  kScatterBounces .. */
    s32 mSpin;                      /* 0xC4 */
    u32 mColorFrom, mColorTo;       /* 0xC8  red is the lowest byte */
    s32 mTime, mLength;             /* 0xD0  how far it is with that; 300 a second */
    f32 mWidth, mHeight, mDepth;    /* 0xD8  half the box */
    u8 xe4_[4];
    s32 mLeft;                      /* 0xE8  300 a second */
} Scatter;
CHECK_SIZEOF(Scatter, 0xEC);

#define RED(c) ((c) & 0xFF)
#define GREEN(c) (((c) >> 8) & 0xFF)
#define BLUE(c) (((c) >> 16) & 0xFF)
#define ALPHA(c) (((c) >> 24) & 0xFF)
#define BLEND(part, from, to) ((from) + (s32)((part) * (f32)(s32)((to) - (from))))

void ScatterHide(Scatter* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        self->mBits[i].mLife = 0.0f;
        self->mInstances->mInstances[i].mAlpha = 0;
    }
}

void ScatterThrow(Scatter* self) {
    s32 i;
    Angles turn;
    s32 thrown;
    Vec4 at;
    ScatterBit* bit;

    bit = self->mBits;
    thrown = 0;
    for (i = 0; i < self->mCount; i++) {
        if (bit->mLife != 0.0f) {
            bit++;
            continue;
        }
        bit->mAngles.x = 2048.0f * Random01();
        bit->mAngles.y = 2048.0f * Random01();
        bit->mAngles.z = 2048.0f * Random01();
        bit->mScale.x = self->mScaleMin + (self->mScaleMax - self->mScaleMin) * Random01();
        bit->mScale.y = self->mScaleMin + (self->mScaleMax - self->mScaleMin) * Random01();
        bit->mScale.z = self->mScaleMin + (self->mScaleMax - self->mScaleMin) * Random01();
        bit->mScale.w = 1.0f;
        bit->mLife = self->mLifeMin + (self->mLifeMax - self->mLifeMin) * Random01();
        bit->mBounces = 0;
        bit->mSpin.x = (f32)self->mSpin * Random01();
        bit->mSpin.y = (f32)self->mSpin * Random01();
        bit->mSpin.z = (f32)self->mSpin * Random01();
        at.x = self->mWidth * RandomBothWays();
        at.y = self->mHeight * RandomBothWays();
        at.z = self->mDepth * RandomBothWays();
        at.w = 1.0f;
        PSVEC4Add(&self->mMatrix.mRow[3], &at, &bit->mAt);
        bit->mAt.w = 1.0f;
        turn.x = self->mTurn[0] + (u32)Random() % (u32)self->mTurnRange[0];
        if (turn.x >= 4096) {
            turn.x -= 4096;
        }
        turn.y = self->mTurn[1] + (u32)Random() % (u32)self->mTurnRange[1];
        if (turn.y >= 4096) {
            turn.y -= 4096;
        }
        turn.z = 0;
        TransformSet(&self->mMatrix);
        TransformTurn(&turn);
        bit->mVelocity.x = 0.0f;
        bit->mVelocity.y = 0.0f;
        bit->mVelocity.z = self->mSpeedMin + (self->mSpeedMax - self->mSpeedMin) * Random01();
        bit->mVelocity.w = 0.0f;
        TransformDirections(&bit->mVelocity, &bit->mVelocity, 1);
        bit->mVelocity.w = 0.0f;
        bit++;
        thrown++;
        if (thrown >= self->mBurst) {
            break;
        }
    }
}

void ScatterUpdate(Scatter* self) {
    ControlWall walls[2];
    Vec4 to, place, normal, step;
    s32 kinds[2];
    ScatterBit* bit;
    Instances* instances;
    s32 grounds;
    s32 i;
    u16 hit;
    f32 part;

    part = self->mLength < 1 ? 1.0f : (f32)self->mTime / (f32)self->mLength;
    self->mTime += (gFrameTicks + 1) * 5;
    if (self->mTime >= self->mLength) {
        self->mTime = self->mLength;
    }
    if (self->mLeft > 0) {
        self->mLeft -= (gFrameTicks + 1) * 5;
        self->mClock += lbl_7F47E5D0;
        if (self->mClock >= (f32)self->mPeriod) {
            self->mClock = 0.0f;
            ScatterThrow(self);
        }
        instances = self->mInstances;
        bit = self->mBits;
        grounds = MapsGrounds(gTextureSet);
        for (i = 0; i < self->mCount; bit++, i++) {
            if (bit->mLife > 0.0f) {
                bit->mLife -= lbl_7F47E5D0;
                if (bit->mLife <= 0.0f) {
                    bit->mLife = 0.0f;
                }
                instances->mInstances[i].mAlpha = 128;
                if (self->mKind != kScatterStays || bit->mBounces == 0) {
                    bit->mVelocity.y += self->mGravity * lbl_7F47E5D0;
                }
                PSVEC4Scale(&bit->mVelocity, &step, lbl_7F47E5D0);
                PSVEC4Add(&bit->mAt, &step, &to);
                if (self->mKind != kScatterFalls && bit->mBounces == 0) {
                    hit = fn_7F10B744(grounds, &bit->mAt, &to, 5, 0x44, 0x44);
                    if (hit & 1 || hit & 2) {
                        ControlWall* wall;

                        bit->mBounces++;
                        fn_7F10B7C4(&place);
                        fn_7F10B784(walls, kinds);
                        wall = walls;
                        WallNormal(&normal, wall++);      /* the first of two; that it steps on shows in the instructions */
                        MirrorDirection(&normal, &bit->mVelocity, &bit->mVelocity);
                        step.x = walls[0].z1 - walls[0].z0;
                        step.y = 0.0f;
                        step.z = walls[0].x0 - walls[0].x1;
                        if (self->mKind == kScatterStays) {
                            bit->mVelocity.x = bit->mVelocity.y = bit->mVelocity.z = 0.0f;
                            bit->mAt = place;
                        } else {
                            bit->mVelocity.x *= 0.6f;
                            bit->mVelocity.y *= 0.6f;
                            bit->mVelocity.z *= 0.6f;
                            bit->mSpin.x = (f32)self->mSpin * Random01();
                            bit->mSpin.y = (f32)self->mSpin * Random01();
                            bit->mSpin.z = (f32)self->mSpin * Random01();
                        }
                    }
                }
                PSVEC4Scale(&bit->mVelocity, &step, lbl_7F47E5D0);
                PSVEC4Add(&step, &bit->mAt, &bit->mAt);
                PSVEC4Scale(&bit->mSpin, &step, lbl_7F47E5D0);
                bit->mAngles.x += (s32)step.x;
                bit->mAngles.y += (s32)step.y;
                bit->mAngles.z += (s32)step.z;
                if (bit->mAngles.x >= 4096) {
                    bit->mAngles.x -= 4096;
                }
                if (bit->mAngles.y >= 4096) {
                    bit->mAngles.y -= 4096;
                }
                if (bit->mAngles.z >= 4096) {
                    bit->mAngles.z -= 4096;
                }
                TransformMake(&bit->mAt, &bit->mAngles);
                TransformScale(&bit->mScale);
                TransformGet2(&instances->mInstances[i].mMatrix);
                instances->mInstances[i].r = BLEND(part, RED(self->mColorFrom), RED(self->mColorTo));
                instances->mInstances[i].g = BLEND(part, GREEN(self->mColorFrom), GREEN(self->mColorTo));
                instances->mInstances[i].b = BLEND(part, BLUE(self->mColorFrom), BLUE(self->mColorTo));
                instances->mInstances[i].mAlpha = BLEND(part, ALPHA(self->mColorFrom), ALPHA(self->mColorTo));
            } else {
                instances->mInstances[i].mAlpha = 0;
            }
        }
    }
    if (self->mLeft <= 0 && self->mIsOn) {
        self->mIsOn = 0;
        ScatterHide(self);
    }
}

void ScatterEnd(Scatter* self) {
    if (self->mBits != NULL) {
        MemoryFreeLater(self->mBits);
    }
    if (self->mInstances != NULL) {
        InstancesHide(self->mInstances);
        InstancesFree(self->mInstances);
    }
}

s32 ScatterInit(Scatter* self, s32 name) {
    Model* model;
    s32 i, k;

    model = ResourceGet(ResourceId(name, 'k'));
    if (model == NULL) {
        return -1;
    }
    for (i = 0; i < 3; i++) {
        if (model->mLevel->mParts[i].mMeshes != NULL) {
            break;
        }
    }
    self->mInstances = InstancesNew(model->mLevel->mParts[i].mMeshes, 2, self->mCount, 0, model);
    if (self->mInstances == NULL) {
        return -1;
    }
    self->mBits = GV_AllocMemory(self->mCount * sizeof(ScatterBit));
    if (self->mBits == NULL) {
        return -1;
    }
    InstancesShow(self->mInstances);
    self->mInstances->mGroups = (s32)CurrentTexture(gCurrentMap);
    self->mInstances->mFlags &= 0xF;
    self->mIsOn = 0;
    self->mColorFrom = self->mColorTo = 0x80FFFFFF;
    self->mTime = self->mLength = 1;
    self->mKind = kScatterBounces;
    for (k = 0; k < self->mCount; k++) {
        self->mBits[k].mLife = 0.0f;
        self->mInstances->mInstances[k].mMatrix = kIdentity;
        self->mInstances->mInstances[k].r = 255;
        self->mInstances->mInstances[k].g = 255;
        self->mInstances->mInstances[k].b = 255;
        self->mInstances->mInstances[k].mAlpha = 0;
    }
    return 0;
}

/* Words: how many at once, how often, the shortest and longest life, the lowest and highest speed, how far to the sides (2048: all
 * round), for how long. */
#define SCATTER_START(self, words)                                  \
    if (words[1] > self->mCount) {                                  \
        words[1] = self->mCount;                                    \
    }                                                               \
    self->mBurst = words[1];                                        \
    self->mPeriod = words[2];                                       \
    self->mClock = 0.0f;                                            \
    self->mLifeMin = words[3];                                      \
    self->mLifeMax = words[4];                                      \
    self->mSpeedMin = words[5];                                     \
    self->mSpeedMax = words[6];                                     \
    self->mLeft = words[8];                                         \
    self->mIsOn = 1;                                                \
    spread = words[7];                                              \
    if (spread >= 2048) {                                           \
        spread = 2047;                                              \
    }                                                               \
    self->mTurn[0] = 4096 - spread;                                 \
    self->mTurn[1] = 4096 - spread;                                 \
    self->mTurn[2] = 0;                                             \
    self->mTurnRange[0] = spread * 2;                               \
    self->mTurnRange[1] = spread * 2;                               \
    self->mTurnRange[2] = 1;                                        \
    if (self->mTurnRange[0] == 0) {                                 \
        self->mTurnRange[0] = 1;                                    \
    }                                                               \
    if (self->mTurnRange[1] == 0) {                                 \
        self->mTurnRange[1] = 1;                                    \
    }

/* The message 0 for an actor that has one of these itself. */
void ScatterStart(Scatter* self, s32 message, s32* words, const Matrix* at) {
    s32 spread;

    switch (message) {
    case 0:
        SCATTER_START(self, words)
        self->mMatrix = *at;
        self->mSpin = 0;
        ScatterThrow(self);
        break;
    }
}

#define COLOR(r, g, b, a) (((a) & 0xFF) << 24 | ((b) & 0xFF) << 16 | ((g) & 0xFF) << 8 | ((r) & 0xFF))

/* What the color is now. The time is divided as whole numbers, so it is the first color until the end. */
#define COLOR_NOW(self) \
    part = self->mTime / self->mLength;                                             \
    self->mColorFrom = COLOR(BLEND(part, RED(self->mColorFrom), RED(self->mColorTo)),          \
                             BLEND(part, GREEN(self->mColorFrom), GREEN(self->mColorTo)),      \
                             BLEND(part, BLUE(self->mColorFrom), BLUE(self->mColorTo)),        \
                             BLEND(part, ALPHA(self->mColorFrom), ALPHA(self->mColorTo)))

s32 ScatterMessage(Scatter* self, s32 message, s32* words) {
    s32 spread;
    f32 part;

    switch (message) {
    case 0:
        SCATTER_START(self, words)
        self->mSpin = 32;
        ScatterThrow(self);
        break;
    case 1:
        COLOR_NOW(self);
        self->mColorTo = COLOR(words[1], words[2], words[3], 0x80);
        self->mLength = words[4];
        self->mTime = 1;
        break;
    case 2:
        COLOR_NOW(self);
        self->mColorTo = COLOR(words[1], words[2], words[3], words[4]);
        self->mLength = words[5];
        self->mTime = 1;
        break;
    case 4:
        self->mKind = words[1];
        if (self->mKind >= 3) {
            self->mKind = kScatterBounces;
        }
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewScatter(const Matrix* at, s32 count, f32 width, f32 height, f32 depth, f32 scaleMin, f32 scaleMax, f32 gravity, s32 name) {
    Scatter* self = ActorNew(9, 0x2000, sizeof(Scatter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScatterUpdate, (ActorFunc)ScatterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mCount = count;
        self->mWidth = 0.5f * width;
        self->mHeight = 0.5f * height;
        self->mDepth = 0.5f * depth;
        self->mScaleMin = scaleMin;
        self->mScaleMax = scaleMax;
        self->mGravity = gravity;
        self->mLeft = 0;
        self->mSpin = 32;
        if (ScatterInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScatterMessage);
    }
    return self;
}
