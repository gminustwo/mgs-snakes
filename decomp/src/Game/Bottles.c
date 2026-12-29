#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Game/Bottles.h"
#include "Game/Map.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"

/* The bottles' actor, and how bottles, their slices and splinters move. A bottle that is pushed slides, tips over an edge, falls, and
 * shatters on what it meets; a slice that stops falling topples over first. */

static Vec4 sGravity = {0.0f, -3.0f, 0.0f, 0.0f};
static Vec4 sBounce = {-0.38f, -0.38f, -0.38f, 0.0f};
static Vec4 sSplinterSize = {10.0f, 10.0f, 10.0f, 0.0f};
static Vec4 sSplinterBounce = {1.48f, 1.6f, 1.48f, 0.0f};

enum { kSoundShatter = 0x205 };

/* what makes a turn faster: 3 the way it goes */
#define FASTER(speed) ((speed) > 0 ? 3 : (speed) < 0 ? -3 : 0)
/* whether an angle went past a limit, seen from the side it comes from */
#define IS_PAST(way, angle, range, limit) ((way) >= 0 ? ((angle) & (range)) > (limit) : ((angle) & (range)) < (limit))
#define IS_SLOW(speed) ((s32)(speed).x == 0 && (s32)(speed).y == 0 && (s32)(speed).z == 0)

INLINE void AnglesAdd(Angles* to, const Angles* a, const Angles* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
}

static void BottlesMoveSplinters(Bottles* self);
static void SliceTopples(Bottles* self, BottleSlice* slice);
static void SliceTips(Bottles* self, BottleSlice* slice);
static s32 BottleSlides(Bottles* self, Bottle* bottle);
static s32 BottleTips(Bottles* self, Bottle* bottle);

void BottleEnd(Bottle* bottle) {
    if (bottle->mTargets != NULL) {
        TargetEnd(bottle->mTargets);
        GV_FreeMemory(bottle->mTargets);
        bottle->mTargets = NULL;
    }
    if (bottle->mObject != NULL) {
        ObjectHide(bottle->mObject);
        ObjectFree(bottle->mObject);
        bottle->mObject = NULL;
    }
}

static void BottlesEnd(Bottles* self) {
    s32 count;
    Bottle* bottle = self->mBottles;

    self->mCount &= ~kBottlesBit;
    for (count = self->mCount; --count >= 0; bottle++) {
        BottleEnd(bottle);
    }
    if (self->mBottles != NULL) {
        GV_FreeMemory(self->mBottles);
    }
    if (self->mSplinterInstances != NULL) {
        InstancesHide(self->mSplinterInstances);
        InstancesFree(self->mSplinterInstances);
    }
    if (self->mSplinterInsides != NULL) {
        InstancesHide(self->mSplinterInsides);
        InstancesFree(self->mSplinterInsides);
    }
    if (self->mBarriers != NULL) {
        GV_FreeMemory(self->mBarriers);
    }
    if (self->mSpot.mValue & 0x30000000) {
        CommonSpotRemove(&self->mSpot);
    }
}

static void BottlesUpdate(Bottles* self) {
    BottlesReadMessages(self);
    if (!(self->mCount & kBottlesBit)) {
        s32 count;
        s32 moves = 0;
        Bottle* bottle = self->mBottles;

        for (count = self->mCount; --count >= 0; bottle++) {
            if (bottle->mAct != NULL && bottle->mAct != BottleRests) {
                moves |= bottle->mAct(self, bottle);
            }
        }
        if (moves == 0) {
            self->mCount |= kBottlesBit;
        }
    }
    if (self->mNextSplinter & kBottlesBit) {
        BottlesMoveSplinters(self);
    }
}

static s32 BottlesInit(Bottles* self, s32 name, s32 map) {
    self->mGrounds = MapsGrounds(map);
    self->mName = name;
    self->mMap = map;
    BottlesFindModels();
    if (BottlesMake(self, map) != 0) {
        return -1;
    }
    if (BottlesMakeSplinters(self, map) != 0) {
        return -1;
    }
    if (BottlesReadBarriers(self, map) != 0) {
        return -1;
    }
    BottlesReadBreak(self);
    BottlesMakeSpot(self);
    return 0;
}

void* NewPutBottles(s32 name, s32 map) {
    Bottles* self = ActorNew(6, 0x2000, sizeof(Bottles), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BottlesUpdate, (ActorFunc)BottlesEnd);
        if (BottlesInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void BottlesMoveSplinters(Bottles* self) {
    s32 count;
    s32 moves = 0;
    BottleSplinter* splinter = self->mSplinters;
    Vec4 slow;

    for (count = kBottleSplinters; --count >= 0; splinter++) {
        if (splinter->mMoves != 0) {
            MatrixTurnXY(&splinter->mInstance->mMatrix, &kIdentity, splinter->mTurnX += splinter->mSpinX,
                         splinter->mTurnY += splinter->mSpinY);
            PSVEC4Add(&splinter->mSpeed, &sGravity, &splinter->mSpeed);
            switch (fn_7F32A51C(self->mBoxes, &splinter->mPosition, &splinter->mSpeed, &sSplinterBounce, &sSplinterSize)) {
            case 1:
            case 3:
                PSVEC4Scale(&splinter->mSpeed, &splinter->mSpeed, 0.9f);
                PSVEC4Scale(&splinter->mSpeed, &slow, 0.125f);
                if (IS_SLOW(slow)) {
                    splinter->mTurnX = 0;
                    splinter->mMoves = 0;
                }
                break;
            case 2:
                break;
            case 0:
                PSVEC4Add(&splinter->mPosition, &splinter->mSpeed, &splinter->mPosition);
                break;
            }
            MatrixMove(&splinter->mInstance->mMatrix, (Vec*)&splinter->mPosition);
        }
        moves |= splinter->mMoves;
    }
    if (moves == 0) {
        self->mNextSplinter &= ~kBottlesBit;
    } else if (self->mBottles->mObject != NULL) {
        ObjectMakeBox(self->mBottles->mObject);
    }
}

void BottlesThrowSplinters(Bottles* self, const Vec4* at, const Vec4* way, s32 count, s32 color, f32 strength) {
    BottleSplinter* splinter;
    s32 r = color >> 16 & 0xFF;
    s32 g = color >> 8 & 0xFF;
    s32 b = color & 0xFF;

    self->mNextSplinter &= ~kBottlesBit;
    while (--count >= 0) {
        if (self->mNextSplinter >= kBottleSplinters) {
            self->mNextSplinter = 0;
        }
        splinter = &self->mSplinters[self->mNextSplinter++];
        splinter->mInstance->r = r;
        splinter->mInstance->g = g;
        splinter->mInstance->b = b;
        splinter->mInstance->mAlpha = 0x80;
        splinter->mTurnX = 0;
        splinter->mTurnY = Random() & 0x7FF;
        splinter->mSpinX = 0x200;
        splinter->mSpinY = 0;
        splinter->mPosition.x = at->x + (splinter->mSpeed.x = strength * RandomBothWays());
        splinter->mPosition.y = at->y + (splinter->mSpeed.y = strength * RandomBothWays());
        splinter->mPosition.z = at->z + (splinter->mSpeed.z = strength * RandomBothWays());
        if (way != NULL) {
            splinter->mSpeed.x += 0.005f * way->x;
            splinter->mSpeed.z += 0.005f * way->z;
        }
        splinter->mMoves = 6;
    }
    self->mNextSplinter |= kBottlesBit;
}

/* Pushes away what stands within 80 of a bottle or, if there is one, of the slice. Returns whether there was something. */
static s32 BottlesPush(Bottles* self, Bottle* bottle, BottleSlice* slice, f32 strength) {
    s32 count, parts;
    s32 pushed = 0;
    Bottle* other;
    BottleSlice* stands;
    BottleSlice* lowest;                /* of those that stand on each other */
    Vec4 at, way;

    if (slice != NULL) {
        MatrixApply(&slice->mPart->mMatrix, &slice->mTarget->mOffset, &at);
        PSVEC4Add(&at, &slice->mTarget->mPosition, &at);
        bottle = slice->mBottle;
    } else {
        at = bottle->mPosition;
    }
    strength = -strength;
    for (count = self->mCount, other = self->mBottles; --count >= 0; other++) {
        if (bottle != other && other->mObject != NULL) {
            if ((parts = other->mObject->mPartCount / 2) > 1) {
                lowest = NULL;
                for (stands = other->mSlices; --parts >= 0; stands++) {
                    if (lowest == NULL) {
                        lowest = stands;
                    }
                    if (stands->mPart->mFlags & kPartHidden) {
                        lowest = NULL;
                        continue;
                    }
                    if (stands != lowest) {
                        stands->mAct = SliceFollows;
                    }
                    MatrixApply(&stands->mTarget->mMatrix, &stands->mTarget->mOffset, &way);
                    PSVEC4Add(&way, &stands->mTarget->mPosition, &way);
                    PSVEC4Subtract(&at, &way, &way);
                    if (way.x * way.x + way.z * way.z <= 6400.0f) {
                        lowest->mSpeed.x = way.x * strength + 10.0f * RandomBothWays();
                        lowest->mSpeed.z = way.z * strength + 10.0f * RandomBothWays();
                        lowest->mAct = lowest->mAct != NULL                                        ? lowest->mAct
                                       : (lowest->mRotation.x / 8 == 0 && lowest->mRotation.z / 8 == 0) ? SliceSlides
                                                                                                   : SliceFalls;
                        pushed = 1;
                    }
                }
            } else {
                PSVEC4Subtract(&at, &other->mPosition, &way);
                if (way.x * way.x + way.z * way.z <= 6400.0f) {
                    other->mSpeed.x = way.x * strength + 10.0f * RandomBothWays();
                    other->mSpeed.z = way.z * strength + 10.0f * RandomBothWays();
                    other->mAct = other->mAct != NULL ? other->mAct : BottleSlides;
                    pushed = 1;
                }
            }
        }
    }
    return pushed;
}

/* How far to move a part so that its lowest point is at height 0. */
static void PartFoot(ObjectPart* part, Vec4* to, Object* object) {
    ModelMesh* mesh;
    s32 i, j, k;
    ModelMesh* meshes = part->mModel->mMeshes;
    s16 point[4];
    Vec4 at;

    to->y = 6e7f;
    for (i = 0; i < part->mModel->mMeshCount; i++) {
        mesh = &meshes[i];
        for (j = 0; j < mesh->mStripCount; j++) {
            ModelStrip* strip = &mesh->mStrips[j];

            for (k = 0; k < strip->mPointCount; k++) {
                s16* from = (s16*)object->mModel->mPositions + strip->x0_[k] * 3;

                point[0] = from[0];
                point[1] = from[1];
                point[2] = from[2];
                point[3] = 1;
                ShortsToPlace(point, &at.x);
                MatrixApply(&part->mMatrix, &at, &at);
                if (at.y < to->y) {
                    to->y = at.y;
                }
            }
        }
    }
    to->x = to->z = kNone;
    to->y *= -1.0f;
}

void SlicePlace(BottleSlice* slice, s32 map) {
    Vec4 by, foot;

    slice->mPart->mMatrix = kIdentity;
    PartFoot(slice->mPart, &by, slice->mBottle->mObject);
    MatrixMove(&slice->mPart->mMatrix, (Vec*)&by);
    MatrixTurnXZY(&slice->mPart->mMatrix, &slice->mPart->mMatrix, &slice->mRotation);
    PartFoot(slice->mPart, &foot, slice->mBottle->mObject);
    PSVEC4Add(&foot, &slice->mPosition, &by);
    MatrixMove(&slice->mPart->mMatrix, (Vec*)&by);
    slice->mInside->mMatrix = slice->mPart->mMatrix;
    TargetSetMatrix(slice->mTarget, slice->mPart, map);
}

static void BottlePlace(Bottle* bottle, s32 map) {
    s32 count;
    Target* target = bottle->mTargets;

    MatrixTurnXZY(&bottle->mObject->mMatrix, &kIdentity, &bottle->mRotation);
    MatrixMove(&bottle->mObject->mMatrix, (Vec*)&bottle->mPosition);
    for (count = bottle->mBroken->mSkeleton + 1; --count >= 0; target++) {
        TargetSetMatrix(target, &bottle->mObject->mMatrix, map);
    }
}

s32 BottleRests(Bottles* self, Bottle* bottle) {
    return 0;
}

s32 BottleMoveSlices(Bottles* self, Bottle* bottle) {
    s32 count;
    s32 moves = 0;
    BottleSlice* slice = bottle->mSlices;

    for (count = bottle->mBroken->mSkeleton; --count >= 0; slice++) {
        if (slice->mAct != NULL) {
            slice->mAct(self, slice);
        }
        moves |= (s32)slice->mAct;
    }
    if (moves == 0) {
        bottle->mAct = BottleRests;
    }
    return 1;
}

static s32 BottleShatters(Bottles* self, Bottle* bottle) {
    SoundPlayAt(kSoundShatter, &bottle->mPosition, 0);
    BottleEnd(bottle);
    BottlesThrowSplinters(self, &bottle->mPosition, NULL, 10, bottle->mColor, 20.0f);
    bottle->mAct = BottleRests;
    return 0;
}

static s32 BottleFalls(Bottles* self, Bottle* bottle) {
    AnglesAdd(&bottle->mRotation, &bottle->mRotation, &bottle->mSpin);
    bottle->mSpeed.x *= 0.9f;
    bottle->mSpeed.z *= 0.9f;
    PSVEC4Add(&bottle->mSpeed, &sGravity, &bottle->mSpeed);
    if (BottleBounce(self, &bottle->mPosition, &bottle->mSpeed, &sBounce, &bottle->mTargets[1], 40.0f) != 0) {
        bottle->mAct = BottleShatters;
    }
    PSVEC4Add(&bottle->mPosition, &bottle->mSpeed, &bottle->mPosition);
    BottlePlace(bottle, self->mMap);
    return 1;
}

static s32 BottleTips(Bottles* self, Bottle* bottle) {
    bottle->mSpin.x += FASTER(bottle->mSpin.x);
    bottle->mSpin.z += FASTER(bottle->mSpin.z);
    AnglesAdd(&bottle->mRotation, &bottle->mRotation, &bottle->mSpin);
    PSVEC4Add(&bottle->mPosition, &bottle->mSpeed, &bottle->mPosition);
    if (IS_PAST(bottle->mSpin.x, bottle->mRotation.x, 0x3FF, 0x200) || IS_PAST(bottle->mSpin.z, bottle->mRotation.z, 0x3FF, 0x200)) {
        bottle->mAct = BottleFalls;
    }
    BottlePlace(bottle, self->mMap);
    return 1;
}

static s32 BottleSlides(Bottles* self, Bottle* bottle) {
    bottle->mSpeed.y = -3.0f;
    if (BottleBounce(self, &bottle->mPosition, &bottle->mSpeed, &sBounce, &bottle->mTargets[1], 40.0f) == 0) {
        bottle->mSpeed.y = kNone;
        bottle->mSpin.x = 12;
        bottle->mRotation.x = 0;
        bottle->mRotation.z = 0;
        bottle->mAct = BottleTips;
    } else {
        bottle->mPosition.x += bottle->mSpeed.x *= 0.6f;
        bottle->mPosition.z += bottle->mSpeed.z *= 0.6f;
        if ((s32)bottle->mSpeed.x == 0 && (s32)bottle->mSpeed.z == 0) {
            bottle->mAct = NULL;
        }
        BottlePlace(bottle, self->mMap);
    }
    BottlesPush(self, bottle, NULL, 0.1f);
    return 1;
}

void SliceFollows(Bottles* self, BottleSlice* slice) {
    if (slice[-1].mPart->mFlags & kPartHidden) {
        SLICE_HIDE(slice);
    }
    if (slice[-1].mAct == NULL) {
        slice->mAct = NULL;
    }
    slice->mRotation = slice[-1].mRotation;
    slice->mSpin = slice[-1].mSpin;
    slice->mPosition = slice[-1].mPosition;
    slice->mSpeed = slice[-1].mSpeed;
    slice->mPart->mMatrix = slice[-1].mPart->mMatrix;
    slice->mInside->mMatrix = slice[-1].mInside->mMatrix;
    TargetSetMatrix(slice->mTarget, slice->mPart, gCurrentMap);
}

static void SliceTopples(Bottles* self, BottleSlice* slice) {
    BottleSlice* next;
    Vec4 by, foot;

    slice->mSpin.x += FASTER(slice->mRotation.x);
    slice->mSpin.z += FASTER(slice->mRotation.z);
    if (slice->mRotation.x != 0) {
        if ((slice->mRotation.x += slice->mSpin.x) == 0) {
            slice->mRotation.x++;
        }
        if (IS_PAST(slice->mRotation.x, slice->mRotation.x, 0x7FF, 0x400)) {
            slice->mAct = NULL;
            slice->mRotation.x = slice->mRotation.x > 0 ? 0x400 : -0x400;
        }
    }
    if (slice->mRotation.z != 0) {
        if ((slice->mRotation.z += slice->mSpin.z) == 0) {
            slice->mRotation.z++;
        }
        if (IS_PAST(slice->mRotation.z, slice->mRotation.z, 0x7FF, 0x400)) {
            slice->mAct = NULL;
            slice->mRotation.z = slice->mRotation.z > 0 ? 0x400 : -0x400;
        }
    }
    slice->mRotation.y += slice->mSpin.y;
    slice->mPart->mMatrix = kIdentity;
    PartFoot(slice->mPart, &by, slice->mBottle->mObject);
    MatrixMove(&slice->mPart->mMatrix, (Vec*)&by);
    MatrixTurnXZY(&slice->mPart->mMatrix, &slice->mPart->mMatrix, &slice->mRotation);
    PartFoot(slice->mPart, &foot, slice->mBottle->mObject);
    BottlesPush(self, NULL, slice, 0.2f);
    for (next = slice + 1; next->mAct == SliceFollows; next++) {
        if (slice->mAct != NULL && fn_7F32A900(self->mBoxes, &slice->mPart->mMatrix, &slice->mSpeed, &sBounce, next->mTarget) & 2) {
            slice->mAct = NULL;
        }
        BottlesPush(self, NULL, next, 0.2f);
    }
    MatrixMove(&slice->mPart->mMatrix, (Vec*)&foot);
    MatrixMove(&slice->mPart->mMatrix, (Vec*)&slice->mPosition);
    slice->mInside->mMatrix = slice->mPart->mMatrix;
    TargetSetMatrix(slice->mTarget, slice->mPart, gCurrentMap);
}

void SliceFalls(Bottles* self, BottleSlice* slice) {
    AnglesAdd(&slice->mRotation, &slice->mRotation, &slice->mSpin);
    slice->mSpeed.x *= 0.9f;
    slice->mSpeed.y -= 3.0f;
    slice->mSpeed.z *= 0.9f;
    SlicePlace(slice, self->mMap);
    if (BottleBounce(self, &slice->mPosition, &slice->mSpeed, &sBounce, slice->mTarget, 40.0f) & 4) {
        if (slice->mSpeed.y >= kNone) {
            if (slice->mSpeed.y > 25.0f) {
                SLICE_HIDE(slice);
                BottlesThrowSplinters(self, &slice->mPosition, NULL, 10, slice->mBottle->mColor, 20.0f);
                SoundPlayAt(kSoundShatter, &slice->mPosition, 0);
                slice->mAct = NULL;
            } else {
                if (slice->mRotation.z == 0 && slice->mRotation.x == 0) {
                    slice->mSpin.y = (Random() & 31) - 16;
                    if (Random() & 0x100) {
                        slice->mRotation.z = 0;
                        slice->mRotation.x = slice->mSpin.y != 0 ? slice->mSpin.y : 1;
                    } else {
                        slice->mRotation.x = 0;
                        slice->mRotation.z = slice->mSpin.y != 0 ? slice->mSpin.y : 1;
                    }
                }
                slice->mAct = SliceTopples;
            }
            slice->mSpeed.y = kNone;
        }
    } else {
        PSVEC4Add(&slice->mPosition, &slice->mSpeed, &slice->mPosition);
    }
    SlicePlace(slice, self->mMap);
}

static void SliceTips(Bottles* self, BottleSlice* slice) {
    slice->mSpin.x += FASTER(slice->mSpin.x);
    slice->mSpin.z += FASTER(slice->mSpin.z);
    AnglesAdd(&slice->mRotation, &slice->mRotation, &slice->mSpin);
    PSVEC4Add(&slice->mPosition, &slice->mSpeed, &slice->mPosition);
    if (IS_PAST(slice->mSpin.x, slice->mRotation.x, 0x3FF, 0x100) || IS_PAST(slice->mSpin.z, slice->mRotation.z, 0x3FF, 0x100)) {
        slice->mAct = SliceFalls;
    }
    SlicePlace(slice, self->mMap);
}

void SliceSlides(Bottles* self, BottleSlice* slice) {
    slice->mRotation.x += slice->mSpin.x -= (slice->mSpin.x + slice->mRotation.x) / 8;
    slice->mRotation.z += slice->mSpin.z -= (slice->mSpin.z + slice->mRotation.z) / 8;
    slice->mRotation.y += slice->mSpin.y = slice->mSpin.y * 15 / 16;
    if (BottleBounce(self, &slice->mPosition, &slice->mSpeed, &sBounce, slice->mTarget, 40.0f) == 0) {
        slice->mSpin.x = 12;
        slice->mRotation.x = slice->mRotation.z = 0;
        slice->mAct = SliceTips;
    }
    PSVEC4Scale(&slice->mSpeed, &slice->mSpeed, 0.9f);
    PSVEC4Add(&slice->mPosition, &slice->mSpeed, &slice->mPosition);
    /* z twice: x was forgotten */
    if (slice->mRotation.z / 25 == 0 && slice->mSpin.z / 5 == 0 && slice->mRotation.z / 25 == 0 && slice->mSpin.z / 5 == 0
        && IS_SLOW(slice->mSpeed)) {
        slice->mRotation.x = slice->mRotation.z = 0;
        slice->mAct = NULL;
    }
    BottlesPush(self, NULL, slice, 0.2f);
    SlicePlace(slice, self->mMap);
}
