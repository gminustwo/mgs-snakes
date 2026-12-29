#include "Game/FeatherStream.h"
#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Instances.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/PointTools.h"
#include "Game/Situation.h"
#include "Game/SmokePlume.h"
#include "Game/Walls.h"
#include "Game/WindPlaces.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Things of one model that come out of a place one after the other, when a cutscene says so, and sail down like the feathers of
   Game/Feathers.c, whose code this is, changed: no wind while they fall, and it keeps time with the pictures. */

enum { kFeatherFalls = 0, kFeatherLies = 1, kFeatherSwims = 2 };

typedef struct Feathers {
    Actor mActor;                   /* 0x00 */
    s32 mGrounds;                   /* 0x30 */
    u16 mCount;                     /* 0x34 */
    u16 mLeft;                      /* 0x36  frames */
    Vec4 mPlace;                    /* 0x38  where they came from */
    u8 x48_[0x10];
    s32 mSeed;                      /* 0x58  below 0: the game's random numbers */
    /* mCount of each: */
    Matrix* mMatrices;              /* 0x5C */
    Angles* mAngles;                /* 0x60 */
    Angles* mSpins;                 /* 0x64 */
    Angles* mSpinGoals;             /* 0x68 */
    Vec4* mSteps;                   /* 0x6C */
    Vec4* mBounds;                  /* 0x70  of the floor below; nobody looks at them */
    Vec4* mWinds;                   /* 0x74 */
    u8* mStates;                    /* 0x78 */
    u8* mHasTurned;                 /* 0x7C  1: it lies on its back and has its new spin already */
    s16* mWaits;                    /* 0x80  random, 20 to 30; not used */
    u16* mLives;                    /* 0x84 */
    f32* mSpeeds;                   /* 0x88 */
    f32* mSpeedGoals;               /* 0x8C */
    f32* mSizes;                    /* 0x90 */
    s32* mFloors;                   /* 0x94  how high the floor below is */
    Instances* mInstances;          /* 0x98 */
    struct Feathers* mBefore;       /* 0x9C */
    struct Feathers* mAfter;        /* 0xA0 */
    Matrix mAt;                     /* 0xA4  where the next one comes from, along its z axis */
    s32 mNext;                      /* 0xE4 */
    s32 mMode;                      /* 0xE8  kStream... */
    f32 mFloor;                     /* 0xEC  how high the floor is, for kStreamFloor */
    u8* mFades;                     /* 0xF0  mCount: 0: it stays where it lies */
    f32 mClock;                     /* 0xF4  the time since the last whole frame, in frames */
} Feathers;
CHECK_SIZEOF(Feathers, 0xF8);

#define kNoFloor (-2100000000)

static Feathers* sFirst;            /* 805B0C38 */
static Feathers* sLast;             /* 805B0C3C */

static void FeathersAdd(Feathers* self) {
    if (sFirst == NULL) {
        sFirst = self;
        sLast = self;
        self->mBefore = NULL;
        self->mAfter = NULL;
    } else {
        sLast->mAfter = self;
        self->mBefore = sLast;
        self->mAfter = NULL;
        sLast = self;
    }
}

static void FeathersRemove(Feathers* self) {
    if (self->mBefore == NULL) {
        sFirst = self->mAfter;
        if (self->mAfter != NULL) {
            self->mAfter->mBefore = NULL;
        }
    } else {
        self->mBefore->mAfter = self->mAfter;
    }
    if (self->mAfter == NULL) {
        sLast = self->mBefore;
        if (self->mBefore != NULL) {
            self->mBefore->mAfter = NULL;
        }
    } else {
        self->mAfter->mBefore = self->mBefore;
    }
}

static s32 FeathersCount(void) {
    s32 count = 0;
    Feathers* feathers = sFirst;

    while (feathers != NULL) {
        feathers = feathers->mAfter;
        count++;
    }
    return count;
}

#define LESS(a, b) ((a) < (b) ? (a) : (b))
#define MORE(a, b) ((a) > (b) ? (a) : (b))

/* the same as QuadBounds in Game/EffectTools.c */
static void FloorBounds(const Vec4* corners, f32* bounds) {
    bounds[0] = corners[0].x;
    bounds[0] = LESS(bounds[0], corners[1].x);
    bounds[0] = LESS(bounds[0], corners[2].x);
    bounds[0] = LESS(bounds[0], corners[3].x);
    bounds[1] = corners[0].y;
    bounds[1] = LESS(bounds[1], corners[1].y);
    bounds[1] = LESS(bounds[1], corners[2].y);
    bounds[1] = LESS(bounds[1], corners[3].y);
    bounds[2] = corners[0].x;
    bounds[2] = MORE(bounds[2], corners[1].x);
    bounds[2] = MORE(bounds[2], corners[2].x);
    bounds[2] = MORE(bounds[2], corners[3].x);
    bounds[3] = corners[0].y;
    bounds[3] = MORE(bounds[3], corners[1].y);
    bounds[3] = MORE(bounds[3], corners[2].y);
    bounds[3] = MORE(bounds[3], corners[3].y);
}

static s32 RandomBetween(s32* seed, s32 least, s32 most);

#define kWindMost 100

static void FeathersUpdate(Feathers* self) {
    s32 swing = gFrames & 0xFFF;
    s32 i;
    s32 now;
    Matrix* matrix;
    Angles* angles;
    Instance* instance;
    u8 isTick;                      /* a whole frame has passed */
    f32 sine, along;
    s32 strength;
    ControlWall floors[2];
    ControlWall floors2[2];
    Matrix turn;
    Vec4 down = {0.0f, -9.8f, 0.0f, 1.0f};
    Vec4 pull;
    Vec4 up;
    Vec4 step;
    Vec4 moved;
    Vec4 wind;
    Vec4 scale;
    Vec4 place;                     /* its w is never set */
    Vec4* at;
    Angles before;                  /* only set for one that falls: the game's mistake */
    s32 kinds[2];
    f32 heights[2];
    s32 kinds2[2];
    f32 heights2[2];

    self->mClock += lbl_7F47E5D0;
    isTick = 0;
    if (self->mClock >= 1.0f) {
        isTick = 1;
    }
    self->mInstances->mGroups = (s32)CurrentTexture(gTextureSet);
    matrix = self->mMatrices;
    angles = self->mAngles;
    instance = self->mInstances->mInstances;
    now = gFrames % 30;
    for (i = 0; i < self->mCount; i++) {
        sine = fn_7F22F6C4(angles->x);
        if (self->mLives[i] != 0) {
            switch (self->mStates[i]) {
            case kFeatherFalls:
                if (isTick) {
                    if (AngleBetween(angles->x, 0x800) > 0x400) {
                        if (self->mHasTurned[i] == 0) {
                            if (rand() % 2 == 0) {
                                self->mSpinGoals[i].x = -RandomBetween(&self->mSeed, 12, 24);
                            } else {
                                self->mSpinGoals[i].x = RandomBetween(&self->mSeed, 12, 24);
                            }
                            self->mSpinGoals[i].y = RandomBetween(&self->mSeed, -12, 12);
                            if (rand() % 2 == 0) {
                                self->mSpeedGoals[i] *= -1.0f;
                            }
                            self->mHasTurned[i] = 1;
                            self->mSpeedGoals[i] *= 0.8f;
                        }
                    } else {
                        self->mHasTurned[i] = 0;
                    }
                    /* the goals go to the spins, not the other way round: the game's mistake */
                    EaseAnglesBy8(&self->mSpinGoals[i], &self->mSpins[i], 3);
                    self->mSpeeds[i] = 0.95f * self->mSpeeds[i] + 0.05f * self->mSpeedGoals[i];
                    PSVEC4Subtract(&self->mPlace, &matrix->mRow[3], &up);
                    VecNormalize(&up, &up);
                    PSVEC4Scale(&up, &up, 3.0f * (1.0f - AbsF(sine)));
                    PSVEC4Add(&up, &down, &pull);
                    PSVEC4Scale(&matrix->mRow[2], &self->mSteps[i], self->mSpeeds[i]);
                }
                before = *angles;
                angles->x += self->mClock * (self->mSpins[i].x * AbsF(sine) + self->mSpins[i].x);
                angles->x &= 0xFFF;
                angles->y += self->mClock * self->mSpins[i].y;
                angles->y &= 0xFFF;
                angles->z += self->mClock * self->mSpins[i].z;
                angles->z &= 0xFFF;
                TransformMake(&matrix->mRow[3], angles);
                TransformGet2(matrix);
                if (isTick) {
                    PSVEC4Scale(&matrix->mRow[2], &step, self->mSpeeds[i]);
                    PSVEC4Add(&step, &self->mSteps[i], &self->mSteps[i]);
                    PSVEC4Scale(&pull, &pull, 1.0f);
                    PSVEC4Add(&pull, &self->mSteps[i], &self->mSteps[i]);
                }
                PSVEC4Scale(&self->mSteps[i], &moved, lbl_7F47E5D0);
                PSVEC4Add(&matrix->mRow[3], &moved, &matrix->mRow[3]);
                if (self->mMode > kStreamNoFloor) {
                    if (matrix->mRow[3].y < lbl_80556DEC) {
                        angles->x = 0;
                        angles->z = 0;
                        self->mStates[i] = kFeatherSwims;
                        matrix->mRow[3].y = 30.0f + lbl_80556DEC;
                        fn_7F1D0654(&matrix->mRow[3], 120, 1500.0f);
                    } else if (matrix->mRow[3].y < self->mFloors[i]) {
                        matrix->mRow[3].y = self->mFloors[i];
                        angles->x = 0;
                        angles->z = 0;
                        self->mStates[i] = kFeatherLies;
                    } else if (self->mMode == kStreamGrounds && i % 30 == now) {
                        if (fn_7F106A30(self->mGrounds, &matrix->mRow[3], 3, 0x10) & 1) {
                            fn_7F106DDC(floors, kinds);
                            fn_7F106FC0(heights);
                            self->mFloors[i] = heights[0];
                            FloorBounds((Vec4*)floors, (f32*)&self->mBounds[i]);
                        } else {
                            self->mFloors[i] = kNoFloor;
                        }
                    }
                }
                break;
            case kFeatherLies:
                PSVEC4Scale(&matrix->mRow[2], &self->mSteps[i], self->mSpeeds[i]);
                WindStrengthAt(&matrix->mRow[3], &wind);
                VecNormalize(&wind, &wind);
                strength = LESS(lbl_80575900, kWindMost);
                along = AbsF(PSVECDotProduct(&wind, &matrix->mRow[2]));
                PSVEC4Scale(&wind, &wind, 0.7f * (along * strength));
                PointBetween(&self->mWinds[i], &self->mWinds[i], &wind, 0.05f);
                PSVEC4Add(&self->mWinds[i], &self->mSteps[i], &self->mSteps[i]);
                matrix->mRow[3].x += self->mSteps[i].x;
                if (self->mSteps[i].y > 0.0f) {
                    matrix->mRow[3].y += self->mSteps[i].y;
                }
                matrix->mRow[3].z += self->mSteps[i].z;
                self->mSpeeds[i] *= 0.95f;
                if ((s32)matrix->mRow[3].y - 10 > self->mFloors[i]) {
                    self->mStates[i] = kFeatherFalls;
                    self->mLives[i] -= LESS(8, self->mLives[i]);
                } else if (self->mMode == kStreamGrounds && i % 30 == now) {
                    if (fn_7F106A30(self->mGrounds, &matrix->mRow[3], 3, 0x10) & 1) {
                        fn_7F106DDC(floors2, kinds2);
                        fn_7F106FC0(heights2);
                        if (self->mFloors[i] > (s32)heights2[0]) {
                            self->mFloors[i] = heights2[0];
                        }
                    } else {
                        self->mFloors[i] = kNoFloor;
                    }
                }
                TransformMake(&matrix->mRow[3], angles);
                TransformGet2(matrix);
                matrix->mRow[3].w = 1.0f;
                break;
            case kFeatherSwims:
                PSVEC4Scale(&self->mSteps[i], &self->mSteps[i], 0.9f);
                TransformMake(&matrix->mRow[3], angles);
                TransformGet2(matrix);
                matrix->mRow[3].x += 20.0f * fn_7F22F6C4((swing + i * 128) & 0xFFF) + self->mSteps[i].x;
                matrix->mRow[3].y = 30.0f + lbl_80556DEC + 20.0f * fn_7F22F6C4((swing + i * 128) & 0x7FF);
                matrix->mRow[3].z += 20.0f * fn_7F22F6C4((swing + i * 128 + 0x400) & 0xFFF) + self->mSteps[i].z;
                matrix->mRow[3].w = 1.0f;
                break;
            }
            TransformSet(matrix);
            scale = (Vec4){self->mSizes[i], self->mSizes[i], self->mSizes[i], 1.0f};
            TransformScale(&scale);
            TransformGet2(&instance->mMatrix);
            instance->mMatrix.mRow[3].w = 1.0f;
            PSMTX44Identity(&turn);
            at = &place;
            at->x = instance->mMatrix.mRow[3].x;
            at->y = instance->mMatrix.mRow[3].y;
            at->z = instance->mMatrix.mRow[3].z;
            MatrixTurnX(&turn, &turn, 1.5707964f);
            PSMTX44Concat(&turn, &instance->mMatrix, &instance->mMatrix);
            instance->mMatrix.mRow[3].x = at->x;
            instance->mMatrix.mRow[3].y = at->y;
            instance->mMatrix.mRow[3].z = at->z;
            if (self->mMode == kStreamNoFloor) {
                if (self->mLives[i] != 0 && isTick) {
                    self->mLives[i]--;
                }
                if (self->mLives[i] < 0x80) {
                    instance->mAlpha = self->mLives[i];
                } else {
                    instance->mAlpha = 0x80;
                }
            } else {
                if (self->mLives[i] != 0 && self->mStates[i] != kFeatherFalls && self->mFades[i] != 0 && isTick) {
                    self->mLives[i]--;
                }
                if (self->mLives[i] < 0x80) {
                    instance->mAlpha = self->mLives[i];
                } else {
                    instance->mAlpha = 0x80;
                }
            }
        } else {
            instance->mAlpha = 0;
        }
        if (!isTick) {
            *angles = before;
        }
        matrix++;
        angles++;
        instance++;
    }
    if (isTick) {
        self->mClock -= 1.0f;
    }
}

/* least to most */
static s32 RandomBetween(s32* seed, s32 least, s32 most) {
    if (*seed < 0) {
        return least + rand() % (most - least + 1);
    }
    return least + (u32)RandomNext(seed) % (most - least + 1);
}

#define FREE(p)           \
    if ((p) != NULL) {    \
        GV_FreeMemory(p); \
    }

static void FeathersEnd(Feathers* self) {
    if (self->mInstances != NULL) {
        InstancesHide(self->mInstances);
        InstancesFree(self->mInstances);
    }
    FeathersRemove(self);
    FREE(self->mMatrices)
    FREE(self->mAngles)
    FREE(self->mSpins)
    FREE(self->mSpinGoals)
    FREE(self->mSteps)
    FREE(self->mBounds)
    FREE(self->mWinds)
    FREE(self->mStates)
    FREE(self->mHasTurned)
    FREE(self->mWaits)
    FREE(self->mLives)
    FREE(self->mSpeeds)
    FREE(self->mSpeedGoals)
    FREE(self->mSizes)
    FREE(self->mFloors)
    FREE(self->mFades)
}

static f32 RandomPart(s32* seed);

#define ALLOC(p, T)                                                \
    if (((p) = GV_AllocMemory(self->mCount * sizeof(T))) == NULL) { \
        return -1;                                                 \
    }                                                              \
    MemClear(p, self->mCount * sizeof(T));

static s32 FeathersInit(Feathers* self, Vec4* at, Vec4* way, s32 count, s32 seed) {
    s32 i;
    Instances* instances;
    Instance* instance;
    Matrix* matrix;
    Angles* angles;
    s32 spin;
    Model* model;
    ControlWall floors[2];
    Vec4 direction;
    Vec4 bounds;
    Vec4 place;
    Angles turn;
    f32 heights[2];
    s32 kinds[2];

    self->mGrounds = MapsGrounds(gTextureSet);
    self->mLeft = 600;
    self->mCount = count;
    self->mSeed = seed;
    ALLOC(self->mMatrices, Matrix)
    ALLOC(self->mAngles, Angles)
    ALLOC(self->mSpins, Angles)
    ALLOC(self->mSpinGoals, Angles)
    ALLOC(self->mSteps, Vec4)
    ALLOC(self->mBounds, Vec4)
    ALLOC(self->mWinds, Vec4)
    ALLOC(self->mStates, u8)
    ALLOC(self->mHasTurned, u8)
    ALLOC(self->mWaits, s16)
    ALLOC(self->mLives, u16)
    ALLOC(self->mSpeeds, f32)
    ALLOC(self->mSpeedGoals, f32)
    ALLOC(self->mSizes, f32)
    ALLOC(self->mFloors, s32)
    ALLOC(self->mFades, u8)
    model = ResourceGet(ResourceId(0x6E7A78, 'k'));
    if (model == NULL) {
        return -1;
    }
    for (i = 0; i < 3; i++) {
        if (model->mLevel->mParts[i].mMeshes != NULL) {
            break;
        }
    }
    instances = self->mInstances = InstancesNew(model->mLevel->mParts[i].mMeshes, 2, self->mCount, 0, model);
    if (instances == NULL) {
        return -1;
    }
    InstancesShow(instances);
    self->mInstances->mGroups = (s32)CurrentTexture(gTextureSet);
    if (fn_7F106A30(self->mGrounds, at, 3, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        FloorBounds((Vec4*)floors, (f32*)&bounds);
        fn_7F106FC0(heights);
    } else {
        bounds.x = -400000.0f;
        bounds.y = 400000.0f;
        bounds.z = -400000.0f;
        bounds.w = 400000.0f;
        heights[0] = -400000.0f;
        heights[1] = -400000.0f;
    }
    VecNormalize(way, &direction);
    fn_7F22F628(&turn, &direction);
    self->mPlace = *at;
    matrix = self->mMatrices;
    angles = self->mAngles;
    instance = instances->mInstances;
    for (i = 0; i < self->mCount; i++) {
        angles->x = -RandomBetween(&self->mSeed, 32, 512);
        angles->y = turn.y;
        angles->z = 0;
        place.x = 0.0f;
        place.y = 0.0f;
        place.z = 200.0f * RandomPart(&self->mSeed);
        place.w = 1.0f;
        TransformMake(at, angles);
        TransformPoints(&place, &place, 1);
        TransformGet2(matrix);
        matrix->mRow[3] = place;
        instance->r = 0.25f * gDefaultColors.mRow[0].x + (0.25f * gDefaultColors.mRow[3].x + 64.0f);
        instance->g = 0.25f * gDefaultColors.mRow[0].y + (0.25f * gDefaultColors.mRow[3].y + 64.0f);
        instance->b = 0.25f * gDefaultColors.mRow[0].z + (0.25f * gDefaultColors.mRow[3].z + 64.0f);
        instance->mAlpha = 0x80;
        TransformSet(matrix);
        TransformGet2(&instance->mMatrix);
        spin = (rand() % 2 == 0 ? -1 : 1) * RandomBetween(&self->mSeed, 12, 24);
        self->mSpins[i].x = spin;
        self->mSpinGoals[i].x = spin;
        spin = RandomBetween(&self->mSeed, -12, 12);
        self->mSpins[i].y = spin;
        self->mSpinGoals[i].y = spin;
        self->mSpins[i].z = 0;
        self->mSpinGoals[i].z = 0;
        self->mSteps[i] = lbl_7F493220;
        self->mBounds[i] = bounds;
        self->mWinds[i] = lbl_7F493220;
        self->mStates[i] = kFeatherFalls;
        self->mHasTurned[i] = 0;
        self->mWaits[i] = RandomBetween(&self->mSeed, 20, 30);
        self->mLives[i] = 0;
        self->mSpeeds[i] = 10.0f;
        self->mSpeedGoals[i] = RandomBetween(&self->mSeed, 10, 20);
        self->mSizes[i] = 1.0f;
        self->mFloors[i] = heights[0];
        matrix++;
        angles++;
        instance++;
    }
    FeathersAdd(self);
    return 0;
}

/* 0 up to 1 */
static f32 RandomPart(s32* seed) {
    if (*seed < 0) {
        return Random01();
    }
    return RandomNext01(seed);
}

/* Takes all of them away. */
static void FeathersClear(Feathers* self) {
    s32 i;
    Instance* instance = self->mInstances->mInstances;

    for (i = 0; i < self->mCount; i++) {
        self->mLives[i] = 0;
        instance->mAlpha = 0;
        instance++;
    }
}

static s32 FeathersMessage(void* data, s32 message, s32 value) {
    Feathers* self = data;
    s32* words = (s32*)value;
    Matrix matrix;
    Vec4 way;
    Angles turn;
    Angles* angles;

    switch (message) {
    case 0:
        if (self->mLives[self->mNext] == 0) {
            self->mMatrices[self->mNext] = self->mAt;
            self->mSpeeds[self->mNext] = words[1];
            self->mFades[self->mNext] = words[2];
            self->mLives[self->mNext] = words[3];
            if (self->mLives[self->mNext] == 0) {
                self->mLives[self->mNext] = 1;
            }
            way = (Vec4){0.0f, 0.0f, 1.0f, 0.0f};
            matrix = self->mAt;
            matrix.mRow[3].x = matrix.mRow[3].y = matrix.mRow[3].z = 0.0f;
            MatrixApply(&matrix, &way, &way);
            fn_7F22F628(&turn, &way);
            angles = &self->mAngles[self->mNext];
            angles->x = 0;
            angles->y = turn.y;
            angles->z = 0;
            angles->x = turn.x;
            angles->y = turn.y;
            angles->z = turn.z;
            if (self->mMode == kStreamFloor) {
                self->mFloors[self->mNext] = self->mFloor;
            }
            if (++self->mNext >= self->mCount) {
                self->mNext = 0;
            }
        }
        break;
    case 1:
        FeathersClear(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void* NewStreamFeathers(Vec4* at, Vec4* way, s32 count, s32 seed, s32 mode, f32 floor) {
    Feathers* self;

    if (FeathersCount() > 100) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(Feathers), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FeathersUpdate, (ActorFunc)FeathersEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMode = mode;
        self->mFloor = floor;
        if (FeathersInit(self, at, way, count, seed) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, FeathersMessage);
    }
    return self;
}

typedef struct FeatherStream {
    Actor mActor;                   /* 0x00 */
    Matrix mStart;                  /* 0x30 */
    Matrix mAt;                     /* 0x70 */
    s32 xb0_;                       /* 0xB0  100 */
    void* mFeathers;                /* 0xB4 */
} FeatherStream;
CHECK_SIZEOF(FeatherStream, 0xB8);

static void FeatherStreamUpdate(FeatherStream* self) {
}

static void FeatherStreamEnd(FeatherStream* self) {
}

static s32 FeatherStreamInit(FeatherStream* self) {
    return 0;
}

static s32 FeatherStreamMessage(FeatherStream* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        ActorSend(self->mFeathers, 0, value);
        break;
    case 1:
        ActorSend(self->mFeathers, 1, value);
        break;
    case 0x8000:
        ActorSend(self->mFeathers, message, value);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFeatherStream(const Matrix* at, s32 count, s32 mode, f32 floor) {
    FeatherStream* self = ActorNew(8, 0x2000, sizeof(FeatherStream), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FeatherStreamUpdate, (ActorFunc)FeatherStreamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStart = *at;
        self->mAt = *at;
        self->xb0_ = 100;
        if (FeatherStreamInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        {
            Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
            Vec4 place;

            VecNormalize(&way, &way);
            place = self->mAt.mRow[3];
            self->mFeathers = NewStreamFeathers(&place, &way, count, 100, mode, floor);
        }
        if (self->mFeathers == NULL) {
            ActorEnd(self);
            return NULL;
        }
        ActorLink(self, self->mFeathers);
        ActorSetMessage(self, (ActorMessageFunc)FeatherStreamMessage);
    }
    return self;
}
