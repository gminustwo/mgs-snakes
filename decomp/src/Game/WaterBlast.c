#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/WaterBlast.h"
#include "Game/WaterEffects.h"

/* An explosion below the water: starts one effect after the other. */

enum { kBlastFrames = 8 };

typedef struct WaterBlast {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30  frames that are left */
    Vec4 mPlace;                    /* 0x34 */
} WaterBlast;
CHECK_SIZEOF(WaterBlast, 0x44);

/* Three domes that open towards the camera, turned against each other. */
static void WaterBlastMakeDomes(WaterBlast* self, f32 size) {
    Matrix base, at;
    Angles way, turn;
    s32 roll;

    fn_7F1C6BF4(&self->mPlace, &gChannels[0].mCamera.mRow[3], &way);
    turn.y = 0;
    turn.z = 0;
    way.z = Random() >> 8 & 0xFFF;
    TransformMake(&self->mPlace, &way);
    TransformGet2(&base);
    turn.x = Random() >> 8 & 0x3F;
    TransformMake(&lbl_7F493220, &turn);
    TransformGet2(&at);
    PSMTX44Concat(&at, &base, &at);
    NewWaterDome(&at, size * (0.25f * Random01() + 0.75f));

    roll = Random() >> 8 & 0x1FF;
    roll += way.z;
    way.z = roll + 1500;
    TransformMake(&self->mPlace, &way);
    TransformGet2(&base);
    turn.x = Random() >> 8 & 0x3F;
    TransformMake(&lbl_7F493220, &turn);
    TransformGet2(&at);
    PSMTX44Concat(&at, &base, &at);
    NewWaterDome(&at, size * (0.25f * Random01() + 0.75f));

    roll = Random() >> 8 & 0x1FF;
    roll += way.z;
    way.z = roll + 2300;
    TransformMake(&self->mPlace, &way);
    TransformGet2(&base);
    turn.x = Random() >> 8 & 0x3F;
    TransformMake(&lbl_7F493220, &turn);
    TransformGet2(&at);
    PSMTX44Concat(&at, &base, &at);
    NewWaterDome(&at, size * (0.25f * Random01() + 0.75f));
}

static void WaterBlastUpdate(WaterBlast* self) {
    if (self->mTime == 8) {
        WaterBlastMakeDomes(self, 1700.0f);
    }
    if (self->mTime == 8) {
        NewGasBurst(&self->mPlace, 180, 800.0f);
    }
    if (self->mTime == 7) {
        NewWaterColumn(&self->mPlace, 3, 500.0f, 1200.0f);
    }
    if (self->mTime == 6) {
        NewWaterSpray(&self->mPlace, 100, 1500.0f);
    }
    if (self->mTime == 4) {
        NewWaterSpray(&self->mPlace, 250, 1000.0f);
    }
    if (self->mTime-- <= 0) {
        ActorEnd(self);
    }
}

static void WaterBlastEnd(WaterBlast* self) {
}

static s32 WaterBlastInit(WaterBlast* self) {
    Vec4 way;

    self->mTime = kBlastFrames;
    PSVEC4Subtract(&self->mPlace, &gChannels[0].mCamera.mRow[3], &way);
    VecLength(&way);
    return 0;
}

void* NewWaterBlast(const Vec4* place) {
    WaterBlast* self = ActorNew(6, kActorNoLowMemory, sizeof(WaterBlast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterBlastUpdate, (ActorFunc)WaterBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *place;
        if (WaterBlastInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
