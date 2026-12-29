#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Game/Effects.h"
#include "Game/RadioBurst.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A guard's radio that was shot to pieces: for three seconds sparks fly out of it now and then. */

enum { kFrames = 180 };

typedef struct RadioBurst {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30 */
    Vec4* mAt;                      /* 0x34 */
} RadioBurst;
CHECK_SIZEOF(RadioBurst, 0x38);

static void RadioBurstUpdate(RadioBurst* self) {
    if ((u32)Random() % 21 == 0) {
        Vec4 at = *self->mAt;

        fn_7F229328(self->mAt, NULL, -1.0f);
        SoundPlayAt(0x4E, self->mAt, 1);
        LightAddPoint(&at, 600.0f, 1200.0f, -0x100, 0x300);
    }
    if (++self->mTime > kFrames) {
        ActorEnd(self);
    }
}

static void RadioBurstEnd(RadioBurst* self) {
}

static s32 RadioBurstInit(RadioBurst* self, Matrix* at, TargetDamage* damage) {
    self->mTime = 0;
    self->mAt = &at->mRow[3];
    fn_7F229328(self->mAt, NULL, -1.0f);
    fn_7F228CE4((Control*)self->mAt);       /* only a place is looked at */
    SoundPlayAt(0x49, self->mAt, 1);
    SoundPlayAt(0x4E, self->mAt, 1);
    return 0;
}

void* NewRadioBurst(Matrix* at, TargetDamage* damage) {
    RadioBurst* self = ActorNew(6, kActorNoLowMemory, sizeof(RadioBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RadioBurstUpdate, (ActorFunc)RadioBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RadioBurstInit(self, at, damage) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
