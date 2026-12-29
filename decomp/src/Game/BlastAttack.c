#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Vector.h"
#include "Game/BlastAttack.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/WaterBlast.h"
#include "Sdk/MTX.h"

typedef struct BlastAttack {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Target mTargets[2];             /* 0x020 */
    TargetDamage mDamages[2];       /* 0x1A0 */
} BlastAttack;
CHECK_SIZEOF(BlastAttack, 0x1E0);

static void BlastAttackUpdate(BlastAttack* self) {
    ActorEnd(self);
}

/* Somebody was hit: not if a wall is between him and all of the box's corners. */
static void BlastAttackHit(Target* attack, Target* target, void* data) {
    BlastAttack* self = data;
    Vec4 middle;
    Vec4 size;
    Vec4 corner;
    Vec4* box = &size;
    s32 grounds, i;

    if (self->mTargets[0].mKind & 0x800) {
        return;
    }
    if (attack->mSize.x > 4000.0f || attack->mSize.y > 4000.0f || attack->mSize.z > 4000.0f) {
        return;
    }
    size = attack->mSize;
    grounds = MapsGrounds(attack->mMap);
    TargetMiddle(&middle, target);
    if (!fn_7F10B744(grounds, &attack->mPosition, &middle, 0x4F, 0x40, 0x2000040)) {
        return;
    }
    for (i = 0; i < 8; i++) {
        corner.x = i & 1 ? box->x : -box->x;
        corner.y = i & 2 ? box->y : -box->y;
        corner.z = i & 4 ? box->z : -box->z;
        PSVEC4Add(&attack->mPosition, &corner, &corner);
        if (fn_7F10B744(grounds, &attack->mPosition, &corner, 0x4F, 0x40, 0x2000040)) {
            f32 length;

            fn_7F10B7A4(&corner);
            length = VecLength(&corner);
            if (length < 1.0f) {
                continue;
            }
            VecSetLength(&corner, &corner, 0.0f, length - 1.0f);
            PSVEC4Add(&attack->mPosition, &corner, &corner);
        }
        if (!fn_7F10B744(grounds, &corner, &middle, 0x4F, 0x40, 0x2000040)) {
            return;
        }
    }
    TargetForgetKind(attack, target);
}

static s32 BlastAttackInit(BlastAttack* self, Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags);

void* NewBlastAttack(Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags) {
    BlastAttack* self = ActorNew(8, 0x2000, sizeof(BlastAttack), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastAttackUpdate, NULL);
        BlastAttackInit(self, place, side, size, size2, force, x16, kind, flags);
    }
    return self;
}

static void BlastAttackMakeTargets(BlastAttack* self, Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags);

static s32 BlastAttackInit(BlastAttack* self, Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags) {
    BlastAttackMakeTargets(self, place, side, size, size2, force, x16, kind, flags);
    if (!(flags & kBlastNoWater)) {
        NewWaterBlast(place);
    }
    if (!(flags & kBlastNoNoise)) {
        NoiseMake(11, place, MapsAt(gCurrentMap, place));
    }
    if (!(flags & kBlastNoSound)) {
        SoundPlayAt(0x882, place, 1);
    }
    return 0;
}

static void BlastAttackMakeTargets(BlastAttack* self, Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags) {
    s64 kinds;
    Target* target = &self->mTargets[0];
    TargetDamage* damage = &self->mDamages[0];
    s32 strength = force;           /* of each box */
    Vec4 half;
    Vec4 push;

    if (!(flags & kBlastSmall)) {
        strength /= 2;
    }
    half.x = half.y = half.z = size / 2.0f;
    push.x = half.x / 8.0f;
    TargetInit(target, kTargetAttacks, 0, side, &half, &lbl_7F493220);
    kinds = 1LL << kind;
    TargetSetKind(target, kinds);
    TargetSetDamage(target, damage, 4, 0xFF, 0, strength, &push);
    TargetSetPlace(target, place, gCurrentMap | gTextureSet);
    TargetSetFunc(target, BlastAttackHit, self);
    TargetAdd(target);
    if (!(flags & kBlastSmall)) {
        target = &self->mTargets[1];
        half.x = half.y = half.z = size2 / 2.0f;
        push.x = half.x / 8.0f;
        TargetInit(target, kTargetAttacks, gTextureSet, side, &half, &lbl_7F493220);
        TargetSetKind(target, kinds);
        TargetSetDamage(target, &self->mDamages[1], 4, 0xFF, x16, strength, &push);
        TargetSetPlace(target, place, gCurrentMap | gTextureSet);
        TargetSetFunc(target, BlastAttackHit, self);
        TargetAdd(target);
    }
}
