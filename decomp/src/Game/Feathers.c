#include "Game/Feathers.h"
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

/* Feathers (the model's name is "feather"): they sail down turning over and over, carried by the wind, slide over the floor and swim
   on the water. */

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
} Feathers;
CHECK_SIZEOF(Feathers, 0xA4);

#define kNoFloor (-2100000000)

static Feathers* sFirst;            /* 805816E0 */
static Feathers* sLast;             /* 805816E4 */

static Vec4 sDown = {0.0f, -9.8f, 0.0f, 1.0f};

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
    s32 now;
    s32 i;
    Matrix* matrix;
    Angles* angles;
    Instance* instance;
    f32 sine, along;
    s32 strength;
    Vec4 pull;
    Vec4 up;
    Vec4 step;
    Vec4 wind;
    Vec4 floorWind;
    ControlWall floors[2];
    s32 kinds[2];
    f32 heights[2];
    ControlWall floors2[2];
    s32 kinds2[2];
    f32 heights2[2];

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
                PSVEC4Add(&up, &sDown, &pull);
                PSVEC4Scale(&matrix->mRow[2], &self->mSteps[i], self->mSpeeds[i]);
                angles->x += self->mSpins[i].x * AbsF(sine) + self->mSpins[i].x;
                angles->x &= 0xFFF;
                angles->y += self->mSpins[i].y;
                angles->y &= 0xFFF;
                angles->z += self->mSpins[i].z;
                angles->z &= 0xFFF;
                TransformMake(&matrix->mRow[3], angles);
                TransformGet2(matrix);
                PSVEC4Scale(&matrix->mRow[2], &step, self->mSpeeds[i]);
                PSVEC4Add(&step, &self->mSteps[i], &self->mSteps[i]);
                PSVEC4Add(&pull, &self->mSteps[i], &self->mSteps[i]);
                WindStrengthAt(&matrix->mRow[3], &wind);
                VecNormalize(&wind, &wind);
                strength = (f32)(lbl_80575900 < kWindMost) ? lbl_80575900 : kWindMost;
                along = AbsF(PSVECDotProduct(&wind, &matrix->mRow[2]));
                PSVEC4Scale(&wind, &wind, 0.8f * (along * strength));
                PointBetween(&self->mWinds[i], &self->mWinds[i], &wind, 0.05f);
                PSVEC4Add(&self->mWinds[i], &self->mSteps[i], &self->mSteps[i]);
                if (matrix->mRow[2].y > 0.0f) {
                    self->mSpinGoals[i].x += (s32)(32.0f * along);
                } else {
                    self->mSpinGoals[i].x -= (s32)(32.0f * along);
                }
                if (self->mSpinGoals[i].x >= 24) {
                    self->mSpinGoals[i].x = 24;
                } else if (self->mSpinGoals[i].x <= -24) {
                    self->mSpinGoals[i].x = -24;
                }
                PSVEC4Add(&matrix->mRow[3], &self->mSteps[i], &matrix->mRow[3]);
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
                } else if (i % 30 == now) {
                    if (fn_7F106A30(self->mGrounds, &matrix->mRow[3], 3, 0x10) & 1) {
                        fn_7F106DDC(floors, kinds);
                        fn_7F106FC0(heights);
                        self->mFloors[i] = heights[0];
                        FloorBounds((Vec4*)floors, (f32*)&self->mBounds[i]);
                    } else {
                        self->mFloors[i] = kNoFloor;
                    }
                }
                break;
            case kFeatherLies:
                PSVEC4Scale(&matrix->mRow[2], &self->mSteps[i], self->mSpeeds[i]);
                WindStrengthAt(&matrix->mRow[3], &floorWind);
                VecNormalize(&floorWind, &floorWind);
                strength = LESS(lbl_80575900, kWindMost);
                along = AbsF(PSVECDotProduct(&floorWind, &matrix->mRow[2]));
                PSVEC4Scale(&floorWind, &floorWind, 0.7f * (along * strength));
                PointBetween(&self->mWinds[i], &self->mWinds[i], &floorWind, 0.05f);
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
                } else if (i % 30 == now) {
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
            {
                Vec4 scale;

                TransformSet(matrix);
                scale = (Vec4){self->mSizes[i], self->mSizes[i], self->mSizes[i], 1.0f};
                TransformScale(&scale);
                TransformGet2(&instance->mMatrix);
                instance->mMatrix.mRow[3].w = 1.0f;
                if (self->mLives[i] != 0) {
                    self->mLives[i]--;
                }
                if (self->mLives[i] < 0x80) {
                    instance->mAlpha = self->mLives[i];
                }
            }
        } else {
            instance->mAlpha = 0;
        }
        matrix++;
        angles++;
        instance++;
    }
    if (self->mLeft != 0) {
        self->mLeft--;
        if (self->mLeft == 0) {
            ActorEnd(self);
        }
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
    InstancesHide(self->mInstances);
    InstancesFree(self->mInstances);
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
    s32 sign;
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
    model = ResourceGet(ResourceId(0x4BC762, 'k'));     /* "feather" */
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
        angles->y = turn.y + RandomBetween(&self->mSeed, -512, 512);
        angles->z = 0;
        place.x = 0.0f;
        place.y = 0.0f;
        place.z = 200.0f * RandomPart(&self->mSeed);
        place.w = 1.0f;
        TransformMake(at, angles);
        TransformPoints(&place, &place, 1);
        TransformGet2(matrix);
        matrix->mRow[3] = place;
        angles->x += RandomBetween(&self->mSeed, -512, 512);
        angles->y += RandomBetween(&self->mSeed, -512, 512);
        instance->r = 0.25f * gDefaultColors.mRow[0].x + (0.25f * gDefaultColors.mRow[3].x + 64.0f);
        instance->g = 0.25f * gDefaultColors.mRow[0].y + (0.25f * gDefaultColors.mRow[3].y + 64.0f);
        instance->b = 0.25f * gDefaultColors.mRow[0].z + (0.25f * gDefaultColors.mRow[3].z + 64.0f);
        instance->mAlpha = 0x80;
        TransformSet(matrix);
        TransformGet2(&instance->mMatrix);
        spin = RandomBetween(&self->mSeed, 12, 24) * (rand() % 2 == 0 ? -1 : 1);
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
        self->mLives[i] = RandomBetween(&self->mSeed, 400, 600);
        self->mSpeeds[i] = RandomBetween(&self->mSeed, 75, 100);
        self->mSpeedGoals[i] = RandomBetween(&self->mSeed, 10, 20);
        self->mSizes[i] = 2.0f * RandomPart(&self->mSeed) + 1.0f;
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

void* NewFeathers(Vec4* at, Vec4* way, s32 count, s32 seed) {
    Feathers* self;

    if (FeathersCount() > 16) {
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
        if (FeathersInit(self, at, way, count, seed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
