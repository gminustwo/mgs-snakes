#include "Game/SmokeRings.h"
#include "Engine/Actor.h"
#include "Game/SmokeRing.h"
#include "Sdk/MTX.h"

/* Makes some rings of smoke at once and goes. */

enum { kBrown = 0, kRed = 1, kGreen = 2 };

typedef struct SmokeRings {
    Actor mActor;                   /* 0x00 */
    Matrix* mAt;                    /* 0x30 */
    Vec4 mOffset;                   /* 0x34 */
    Vec4 mWay;                      /* 0x44 */
    s32 mDegrees;                   /* 0x54 */
    s32 mKind;                      /* 0x58 */
    s32 x5c_;                       /* 0x5C  passed on */
    s32 mCount;                     /* 0x60 */
    f32 mSize;                      /* 0x64 */
    f32 mFade;                      /* 0x68 */
    ActorFunc mAct;                 /* 0x6C */
} SmokeRings;
CHECK_SIZEOF(SmokeRings, 0x70);

static void SmokeRingsGo(SmokeRings* self) {
    ActorEnd(self);
}

static void SmokeRingsUpdate(SmokeRings* self) {
    self->mAct(self);
}

static void SmokeRingsEnd(SmokeRings* self) {
}

static s32 SmokeRingsInit(SmokeRings* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        Vec4 way = self->mWay;
        f32 size;

        PSVEC4Scale(&way, &way, Random01());
        size = self->mSize * Random01();
        switch (self->mKind) {
        case kBrown:
            NewSmokeRingBrown(self->mAt, &self->mOffset, &way, self->x5c_, size, self->mFade, self->mDegrees);
            break;
        case kRed:
            NewSmokeRingRed(self->mAt, &self->mOffset, &way, self->x5c_, size, self->mFade, self->mDegrees);
            break;
        case kGreen:
            NewSmokeRingGreen(self->mAt, &self->mOffset, &way, self->x5c_, size, self->mFade, self->mDegrees);
            break;
        }
    }
    return 0;
}

static void* SmokeRingsNew(s32 count, Matrix* at, Vec4* offset, Vec4* way, s32 r7, f32 size, f32 fade, s32 degrees, s32 kind) {
    SmokeRings* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeRings), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeRingsUpdate, (ActorFunc)SmokeRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = at;
        self->mOffset = *offset;
        self->mWay = *way;
        self->x5c_ = r7;
        self->mSize = size;
        self->mFade = fade;
        self->mDegrees = degrees;
        self->mKind = kind;
        self->mCount = count;
        self->mAct = (ActorFunc)SmokeRingsGo;
        if (SmokeRingsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewSmokeRings(s32 count, Matrix* at, Vec4* offset, Vec4* way, s32 r7, f32 size, f32 fade, s32 degrees) {
    return SmokeRingsNew(count, at, offset, way, r7, size, fade, degrees, kBrown);
}
