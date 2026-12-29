#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/Blast.h"
#include "Game/Status.h"
#include "Game/StunBlast.h"

/* A stun grenade goes off: starts the blast and counts how many there are for a moment. */

typedef struct StunBlast {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mTime;                      /* 0x20 */
} StunBlast;
CHECK_SIZEOF(StunBlast, 0x24);

static s32 sStunBlasts;             /* 8057F938 */

static void StunBlastUpdate(StunBlast* self) {
    if (--self->mTime <= 0) {
        ActorEnd(self);
    }
}

static void StunBlastEnd(StunBlast* self) {
    sStunBlasts--;
}

static s32 StunBlastInit(StunBlast* self, const Matrix* at) {
    Vec4 place;

    MatrixGetPlace(at, &place);
    NewBlast(&place, 0);
    self->mTime = 1;
    return 0;
}

void* NewStunBlast(const Matrix* at) {
    StunBlast* self;

    if (GameStatus(0x20) == 0) {
        sStunBlasts = 0;
    }
    self = ActorNew(8, 0x2000, sizeof(StunBlast), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StunBlastUpdate, (ActorFunc)StunBlastEnd);
        StunBlastInit(self, at);
        sStunBlasts++;
    }
    return self;
}
