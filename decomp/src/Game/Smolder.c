#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/SmokePuffs.h"

/* Puffs of smoke around a place for a while: many at first, then fewer. */

typedef struct Smolder {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    s32 mMap;                       /* 0x20 */
    s32 mDense;                     /* 0x24  frames with many puffs */
    s32 mSparse;                    /* 0x28 */
    Vec4 mPosition;                 /* 0x2C */
    u8 x3c_[0x30];
    Vec mPlace;                     /* 0x6C */
    u8 x78_[4];
} Smolder;
CHECK_SIZEOF(Smolder, 0x7C);


void SmolderUpdate(Smolder* self) {
    Vec4 at;
    Matrix matrix;

    MapSetCurrent(self->mMap);
    if (--self->mDense > 0) {
        if (self->mDense % 6 == 0) {
            at = self->mPosition;
            at.x += RandomSigned(0x200);
            at.z += RandomSigned(0x200);
            matrix.mRow[3].x = at.x;
            matrix.mRow[3].y = at.y;
            matrix.mRow[3].z = at.z;
            NewSmoke(&matrix);
        }
    } else if (--self->mSparse > 0) {
        if (self->mDense % 4 == 0) {
            at = self->mPosition;
            at.x += RandomSigned(0x100);
            at.z += RandomSigned(0x100);
            matrix.mRow[3].x = at.x;
            matrix.mRow[3].y = at.y;
            matrix.mRow[3].z = at.z;
            NewSmoke(&matrix);
        }
    } else {
        ActorEnd(self);
    }
}

s32 SmolderInit(Smolder* self, Vec4* at, s32 frames) {
    self->mMap = gCurrentMap;
    self->mPosition = *at;
    self->mPlace.x = at->x;
    self->mPlace.y = at->y;
    self->mPlace.z = at->z;
    self->mDense = frames;
    self->mSparse = frames / 4;
    return 0;
}

void SmolderEnd(Smolder* self) {
}

void* NewSmolder(Vec4* at, s32 frames) {
    Smolder* self = ActorNew(6, 0x2000, sizeof(Smolder), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmolderUpdate, (ActorFunc)SmolderEnd);
        if (SmolderInit(self, at, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
