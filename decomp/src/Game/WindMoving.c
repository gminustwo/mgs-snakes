#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/SmokePlume.h"
#include "Game/WindPlaces.h"
#include "Sdk/MTX.h"

/* The wind in a box that goes along with a thing, of which only the place is read. Nothing in the game makes one. */

typedef struct WindMoving {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    Vec4 mLow;                      /* 0x38  seen from the thing */
    Vec4 mHigh;                     /* 0x48 */
    u8 x58_[0x44];
    f32 mStrength;                  /* 0x9C */
    struct WindThing* mThing;       /* 0xA0 */
} WindMoving;
CHECK_OFFSETOF(WindMoving, mThing, 0xA0);

typedef struct WindThing {
    Vec4 mPlace;                    /* 0x00 */
    Angles mAngles;                 /* 0x10 */
} WindThing;

s32 WindMovingAt(const Vec4* at, Vec4* wind) {
    WindMoving* self = lbl_8057F518;
    Vec4 low, high;

    if (self != NULL) {
        PSVEC4Add(self->mThing, &self->mLow, &low);
        PSVEC4Add(self->mThing, &self->mHigh, &high);
        if (BoxHolds(at, &low, &high)) {
            wind->x = 0.0f;
            wind->y = 0.0f;
            wind->z = 0.5f * (self->mStrength * (1.0f + Random01()));
            TransformMake(&lbl_7F493220, &self->mThing->mAngles);
            TransformDirections(wind, wind, 1);
            return 1;
        }
    }
    wind->x = lbl_7F47ED28.x;
    wind->y = lbl_7F47ED28.y;
    wind->z = lbl_7F47ED28.z;
    return 0;
}
