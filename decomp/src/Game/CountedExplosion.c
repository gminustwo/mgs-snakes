#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/BigExplosion.h"
#include "Game/CountedExplosion.h"
#include "Game/Status.h"

typedef struct CountedExplosion {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    s32 mTime;                      /* 0x20 */
} CountedExplosion;
CHECK_SIZEOF(CountedExplosion, 0x24);

static s32 sCount;                  /* 8057F930 */

static void CountedExplosionUpdate(CountedExplosion* self) {
    if (--self->mTime <= 0) {
        ActorEnd(self);
    }
}

static void CountedExplosionEnd(CountedExplosion* self) {
    sCount--;
}

static s32 CountedExplosionInit(CountedExplosion* self, Matrix* at) {
    Vec4 place;

    MatrixGetPlace(at, &place);
    NewBigExplosion(&place, 0);
    self->mTime = 480;
    return 0;
}

void* NewCountedExplosion(Matrix* at) {
    CountedExplosion* self;

    if (!GameStatus(0x10)) {
        sCount = 0;
    }
    self = ActorNew(8, 0x2000, sizeof(CountedExplosion), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CountedExplosionUpdate, (ActorFunc)CountedExplosionEnd);
        CountedExplosionInit(self, at);
        sCount++;
    }
    return self;
}
