#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/GunFume.h"

/* Smoke from three openings of something that moves, a gun's muzzle (a guess): ahead, and to both sides. */

typedef struct GunFumes {
    Actor mActor;                   /* 0x00 */
    const Matrix* mGun;             /* 0x30 */
    s32 mTime;                      /* 0x34  frames left */
} GunFumes;
CHECK_SIZEOF(GunFumes, 0x38);

static void GunFumesUpdate(GunFumes* self) {
    Matrix matrix;
    Vec4 offset;
    Angles turn;

    if (self->mTime > 0) {
        offset.x = 0.0f;
        offset.y = -30.0f;
        offset.z = 80.0f;
        turn.x = 0;
        turn.y = 0;
        turn.z = 0;
        TransformSet((Matrix*)self->mGun);
        TransformMove(&offset);
        TransformTurn(&turn);
        TransformGet2(&matrix);
        NewGunFume(&matrix, kGunFumeLong);
        offset.x = 10.0f;
        offset.y = -10.0f;
        offset.z = 110.0f;
        turn.x = 0x380;
        turn.y = 0x80;
        turn.z = 0;
        TransformSet((Matrix*)self->mGun);
        TransformMove(&offset);
        TransformTurn(&turn);
        TransformGet2(&matrix);
        NewGunFume(&matrix, kGunFumeShort);
        offset.x = -10.0f;
        offset.y = -10.0f;
        offset.z = 110.0f;
        turn.x = 0x380;
        turn.y = -0x80;
        turn.z = 0;
        TransformSet((Matrix*)self->mGun);
        TransformMove(&offset);
        TransformTurn(&turn);
        TransformGet2(&matrix);
        NewGunFume(&matrix, kGunFumeShort);
        self->mTime--;
    } else {
        ActorEnd(self);
    }
}

static void GunFumesEnd(GunFumes* self) {
}

static s32 GunFumesInit(GunFumes* self, const Matrix* gun) {
    if (gun == NULL) {
        return -1;
    }
    self->mGun = gun;
    self->mTime = 15;
    return 0;
}

void* NewGunFumes(const Matrix* gun) {
    GunFumes* self = ActorNew(6, kActorNoLowMemory, sizeof(GunFumes), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunFumesUpdate, (ActorFunc)GunFumesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunFumesInit(self, gun) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
