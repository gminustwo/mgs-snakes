#include "Game/SpinTrail.h"
#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/TwinTrail.h"

typedef struct SpinTrail {
    Actor mActor;                   /* 0x00 */
    s16 mColor[4];                  /* 0x30 */
    Vec4* mPlace;                   /* 0x38  its middle */
    Vec4 mStart;                    /* 0x3C  where that was at first: the line stays square to the way from there */
    Vec4 mEnds[2];                  /* 0x4C */
    s32 mTurn;                      /* 0x6C */
    f32 mRadius;                    /* 0x70 */
} SpinTrail;
CHECK_SIZEOF(SpinTrail, 0x74);

static void SpinTrailMove(SpinTrail* self) {
    Angles angles;

    fn_7F1C6BF4(&self->mStart, self->mPlace, &angles);
    self->mTurn += 0x20;
    angles.z = self->mTurn & 0xFFF;
    self->mEnds[0].x = self->mRadius;
    self->mEnds[0].y = 0.0f;
    self->mEnds[0].z = 0.0f;
    self->mEnds[1].x = -self->mRadius;
    self->mEnds[1].y = 0.0f;
    self->mEnds[1].z = 0.0f;
    TransformMake(self->mPlace, &angles);
    TransformPoints(self->mEnds, self->mEnds, 2);
}

static void SpinTrailUpdate(SpinTrail* self) {
    SpinTrailMove(self);
}

static void SpinTrailEnd(SpinTrail* self) {
}

static s32 SpinTrailInit(SpinTrail* self) {
    void* trail;

    self->mStart = *self->mPlace;
    SpinTrailMove(self);
    trail = NewTwinTrail(&self->mEnds[0], &self->mEnds[1], 16, self->mColor);
    if (trail != NULL) {
        ActorLink(self, trail);
    }
    return 0;
}

void* NewSpinTrail(Vec4* at, GXColor color, f32 radius) {
    SpinTrail* self = ActorNew(8, kActorNoLowMemory, sizeof(SpinTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpinTrailUpdate, (ActorFunc)SpinTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = at;
        self->mRadius = radius;
        self->mColor[0] = color.r;
        self->mColor[1] = color.g;
        self->mColor[2] = color.b;
        self->mColor[3] = color.a;
        if (SpinTrailInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
