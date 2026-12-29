#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* What an explosion does to those around it: a small box and a large one that hit for a few frames whoever isn't behind a wall. */

enum { kBlastTargets = 64, kBoxCorners = 8, kWallMask = 0x4F, kWalls = 0x40, kFloors = 0x2000040, kSnakeName = 0xF6D542 };

enum {
    kBlastQuiet = 1,                /* no noise for the guards */
    kBlastUnseen = 2,               /* no flash */
    kBlastNearOnly = 4,             /* the small box alone, with all of the force */
    kBlastSilent = 8,
    kBlastThroughWalls = 0x10,
    kBlastSpecial = 0x20            /* one more kind of weapon for the large box */
};

typedef struct BlastDamage {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Vec4 mPlace;                    /* 0x020 */
    Vec4 mNearCorners[kBoxCorners];         /* 0x030  where the boxes' corners are, or the walls before them */
    Vec4 mFarCorners[kBoxCorners];          /* 0x0B0 */
    Target mNear;                   /* 0x130 */
    Target mFar;                    /* 0x1F0 */
    TargetDamage mNearDamage;       /* 0x2B0 */
    TargetDamage mFarDamage;        /* 0x2D0 */
    s32 mFlags;                     /* 0x2F0 */
    s32 mCount;                     /* 0x2F4 */
    Target* mTargets[kBlastTargets];        /* 0x2F8  who was hit already */
    s32 mNoiseAt;                   /* 0x3F8  gFrames when it began, 0: no noise */
    s32 mMaps;                      /* 0x3FC */
} BlastDamage;
CHECK_SIZEOF(BlastDamage, 0x400);

static void BlastDamageUpdate(BlastDamage* self) {
    if (self->mNoiseAt != 0) {
        if (gFrames - self->mNoiseAt > 2) {
            NoiseMake(11, &self->mPlace, self->mMaps);
            ActorEnd(self);
        }
    } else {
        ActorEnd(self);
    }
}

static s32 WasHit(BlastDamage* self, Target* target) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        if (self->mTargets[i] == target) {
            return 1;
        }
    }
    return 0;
}

/* The middle of a target. Snake's is higher with that status and ground (guess: he lies in the grass or the water). */
#define TARGET_PLACE(at, target)                                                                                         \
    TargetMiddle(&at, target);                                                                                           \
    if (SnakeStatus(0x20, 0) && (gSnakeControl->mGroundKinds[0] & 0x8000) && target->mName == kSnakeName) {              \
        at.y += 450.0f;                                                                                                  \
    }

static void BlastDamageHit(Target* attack, Target* target, void* data) {
    BlastDamage* self = data;
    Vec4 at;
    Vec4* corner;
    u32 grounds;
    s32 i;

    if (self->mFlags & kBlastThroughWalls) {
        return;
    }
    if (self->mCount >= kBlastTargets) {
        TargetForgetKind(attack, target);
        return;
    }
    if (self->mNear.mKind & 0x800) {
        return;
    }
    if (attack->mSize.x > 4000.0f || attack->mSize.y > 4000.0f || attack->mSize.z > 4000.0f) {
        return;
    }
    grounds = MapsGrounds(attack->mMap);
    if (attack == &self->mNear) {
        TARGET_PLACE(at, target);
        if (fn_7F10B744(grounds, &attack->mPosition, &at, kWallMask, kWalls, kFloors) == 0) {
            self->mTargets[self->mCount] = target;
            self->mCount++;
            return;
        }
    } else {
        if (WasHit(self, target)) {
            return;
        }
    }
    if (target->mSize.x < 200.0f || target->mSize.y < 200.0f || target->mSize.z < 200.0f) {
        TargetForgetKind(attack, target);
        return;
    }
    if (attack == &self->mNear) {
        corner = self->mNearCorners;
    } else {
        corner = self->mFarCorners;
    }
    TARGET_PLACE(at, target);
    for (i = 0; i < kBoxCorners; i++) {
        if (fn_7F10B744(grounds, corner, &at, kWallMask, kWalls, kFloors) == 0) {
            self->mTargets[self->mCount] = target;
            self->mCount++;
            return;
        }
        corner++;
    }
    TargetForgetKind(attack, target);
}

static s32 BlastDamageInit(BlastDamage* self, const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags);

void* fn_7F23ADAC(const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags) {
    BlastDamage* self = ActorNew(8, 0x2000, sizeof(BlastDamage), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastDamageUpdate, NULL);
        BlastDamageInit(self, at, side, near, far, force, x16, weapon, flags);
    }
    return self;
}

static void BlastDamageMakeTargets(BlastDamage* self, const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags);

static s32 BlastDamageInit(BlastDamage* self, const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags) {
    self->mNoiseAt = 0;
    BlastDamageMakeTargets(self, at, side, near, far, force, x16, weapon, flags);
    if (!(flags & kBlastUnseen)) {
        fn_7F205744(at, 2);
    }
    if (!(flags & kBlastQuiet)) {
        self->mMaps = MapsAt(gCurrentMap, at);
        self->mPlace = *(Vec4*)at;
        self->mNoiseAt = gFrames;
    }
    if (!(flags & kBlastSilent)) {
        if (weapon == 9) {
            SoundPlayScaled(0x88A, at, 1, 1.3f);
        } else if (gFrames & 1) {
            SoundPlayScaled(0x29, at, 1, 1.3f);
        } else {
            SoundPlayScaled(0x41, at, 1, 1.3f);
        }
    }
    self->mFlags = flags;
    return 0;
}

/* A corner of a box, and from the middle to there as far as nothing is in the way, less a millimeter. */
#define CORNER(by, size, i)                  \
    by.x = (i) & 1 ? size[0] : -size[0];       \
    by.y = (i) & 2 ? size[1] : -size[1];       \
    by.z = (i) & 4 ? size[2] : -size[2]

static void BlastDamageMakeTargets(BlastDamage* self, const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags) {
    TargetDamage* largeDamage;
    s32 nearOnly = flags & kBlastNearOnly;
    Vec4 size;
    Target* large;
    u64 kind;
    Target* target = &self->mNear;
    Vec4 push;
    TargetDamage* damage = &self->mNearDamage;
    s32 strength = force;

    if (!nearOnly) {
        strength /= 2;
    }
    size.x = size.y = size.z = near / 2.0f;
    push.x = size.x / 8.0f;
    push.y = 0.0f;
    push.z = 0.0f;
    push.w = 0.0f;
    TargetInit(target, kTargetAttacks, gTextureSet, side, &size, &lbl_7F493220);
    TargetSetKind(target, kind = 1LL << weapon);
    TargetSetFunc(target, BlastDamageHit, self);
    TargetSetDamage(target, damage, 4, 0xFF, 0, strength, &push);
    TargetSetPlace(target, at, gCurrentMap | gTextureSet);
    if (nearOnly) {
        TargetAdd(target);
        return;
    }
    large = &self->mFar;
    largeDamage = &self->mFarDamage;
    size.x = size.y = size.z = far / 2.0f;
    push.x = size.x / 8.0f;
    push.y = 0.0f;
    push.z = 0.0f;
    push.w = 0.0f;
    TargetInit(large, kTargetAttacks, gTextureSet, side, &size, &lbl_7F493220);
    TargetSetKind(large, kind);
    if (flags & kBlastSpecial) {
        large->mKind |= 0x1000000000000000LL;
    }
    TargetSetFunc(large, BlastDamageHit, self);
    TargetSetDamage(large, largeDamage, 4, 0xFF, x16, strength, &push);
    TargetSetPlace(large, at, gCurrentMap | gTextureSet);
    TargetAdd(large);
    TargetAdd(&self->mNear);
    if (!(flags & kBlastThroughWalls)) {
        Vec4* nearCorner = self->mNearCorners;
        Vec4* farCorner = self->mFarCorners;
        f32 nearSize[4];
        f32 length;
        u32 grounds;
        f32 farSize[4];
        Vec4 by;
        s32 i;

        *(Vec4*)nearSize = self->mNear.mSize;
        *(Vec4*)farSize = self->mFar.mSize;
        grounds = MapsGrounds(self->mNear.mMap);
        for (i = 0; i < kBoxCorners; i++, nearCorner++, farCorner++) {
            CORNER(by, nearSize, i);
            PSVEC4Add(&self->mNear.mPosition, &by, nearCorner);
            if (fn_7F10B744(grounds, &self->mNear.mPosition, nearCorner, kWallMask, kWalls, kFloors)) {
                fn_7F10B7A4(&by);
                length = VecLength(&by);
                if (length <= 1.0f) {
                    continue;
                }
                VecSetLength(&by, &by, 0.0f, length - 1.0f);
                PSVEC4Add(&self->mNear.mPosition, &by, nearCorner);
            }
            CORNER(by, farSize, i);
            PSVEC4Add(&self->mFar.mPosition, &by, farCorner);
            if (fn_7F10B744(grounds, &self->mFar.mPosition, farCorner, kWallMask, kWalls, kFloors)) {
                fn_7F10B7A4(&by);
                length = VecLength(&by);
                if (length <= 1.0f) {
                    continue;
                }
                VecSetLength(&by, &by, 0.0f, length - 1.0f);
                PSVEC4Add(&self->mFar.mPosition, &by, farCorner);
            }
        }
    }
}

void* fn_7F23B434(Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon) {
    return fn_7F23ADAC(at, side, near, far, force, x16, weapon, 0);
}

void* fn_7F23B458(Matrix* at, s32 side, s32 near, s32 far, s32 force, s32 x16, s32 weapon, s32 flags) {
    Vec4 place;

    place.x = at->mRow[3].x;
    place.y = at->mRow[3].y;
    place.z = at->mRow[3].z;
    return fn_7F23ADAC(&place, side, near, far, force, x16, weapon, flags);
}
