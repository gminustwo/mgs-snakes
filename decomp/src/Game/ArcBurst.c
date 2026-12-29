#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/ArcBurst.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"
#include "Sdk/MTX.h"

/* Three electric arcs around a place on something that was hit, and again in the same place some times. */

enum { kArcs = 3 };

typedef struct ArcBurst {
    Actor mActor;                   /* 0x00 */
    Vec4 mBegins[kArcs];            /* 0x30 */
    Vec4 mEnds[kArcs];              /* 0x60 */
    u8 x90_[0x10];
    Vec4* mPoints;                  /* 0xA0  the caller's */
    Vec4 mPlace;                    /* 0xA4 */
    s32 mMore;                      /* 0xB4  how many more bursts */
    s32 mTime;                      /* 0xB8 */
} ArcBurst;
CHECK_SIZEOF(ArcBurst, 0xBC);

static void PointsNormal(Vec4* normal, Vec4* points) {
    Vec4 side1, side2;

    PSVEC4Subtract(&points[1], &points[0], &side1);
    PSVEC4Subtract(&points[2], &points[1], &side2);
    fn_7F1156FC(normal, &side1, &side2);
    VecNormalize(normal, normal);
}

static void ArcBurstUpdate(ArcBurst* self) {
    s32 i = kArcs;

    while (--i >= 0) {
        self->mEnds[i].x += 5.0f * RandomBothWays();
        self->mEnds[i].z += 5.0f * RandomBothWays();
        self->mBegins[i].x += 5.0f * RandomBothWays();
        self->mBegins[i].z += 5.0f * RandomBothWays();
    }
    if (self->mTime >= 0 && --self->mTime == 0) {
        if (self->mMore != 0) {
            NewArcBurst(&self->mPlace, self->mPoints, self->mMore);
        }
        ActorEnd(self);
    }
}

static s32 ArcBurstInit(ArcBurst* self, Vec4* at, Vec4* points, s32 count) {
    Vec4 color = {32.0f, 64.0f, 255.0f, 128.0f};
    Vec4 middle, spread, normal;
    s32 i;

    self->mPlace = *at;
    PointsNormal(&normal, points);
    PSVEC4Scale(&normal, &normal, 50.0f);
    PSVEC4Add(&normal, at, &middle);
    SoundPlaySpaced(0x87A, &self->mPlace, 0, 5);
    middle.w = 1.0f;
    spread.y = 0.0f;
    spread.w = 0.0f;
    i = kArcs;
    while (--i >= 0) {
        spread.x = 400.0f * RandomBothWays();
        spread.z = 400.0f * RandomBothWays();
        PSVEC4Add(at, &spread, &self->mBegins[i]);
        PSVEC4Subtract(at, &spread, &self->mEnds[i]);
        ActorLink(self, fn_7F1899C8(&self->mBegins[i], &middle, &self->mEnds[i], 5.0f * Random01() + 10.0f, &color, 15));
    }
    self->mPoints = points;
    self->mTime = 13;
    self->mMore = count - 1;
    return 0;
}

void* NewArcBurst(Vec4* at, Vec4* points, s32 count) {
    ArcBurst* self;

    if (count != 0) {
        self = ActorNew(6, 0x2000, sizeof(ArcBurst), 0);
        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)ArcBurstUpdate, NULL);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            if (ArcBurstInit(self, at, points, count) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
        return self;
    }
    return NULL;
}
