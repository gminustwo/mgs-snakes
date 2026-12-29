#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Blast.h"
#include "Game/BlastSmoke.h"
#include "Game/Effects.h"
#include "Game/Explosion.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/ScreenFlash.h"
#include "Game/ScreenSpots.h"
#include "Game/SmokeTrail.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Walls.h"

/* A blast that blinds: smoke away from the nearest wall, four trails of smoke, a white flash, spots of light and a shaking pad. */

#define PI 3.1415937f                       /* the game's */

enum { kBegins = 0, kGoesOn = 1, kIsOver = 2 };     /* mState */

typedef struct Blast {
    Actor mActor;                           /* 0x00 */
    s32 mShake, mShake2;                    /* 0x30  frames, of the pad's two motors */
    s32 mNumber;                            /* 0x38  -1: it isn't the newest any more */
    s32 mState;                             /* 0x3C */
    s32 mLife;                              /* 0x40 */
    s32 x44_;
    Vec4 mPlace;                            /* 0x48 */
    s32 mIsQuiet;                           /* 0x58  game status 0x20 stays as it is */
} Blast;
CHECK_SIZEOF(Blast, 0x5C);

static s32 sCount;                          /* how many there are; the newest one's number */

static void BlastUpdate(Blast* self) {
    if (self->mNumber == sCount) {
        switch (self->mState) {
        case kBegins:
            self->mState = kGoesOn;
            if (!self->mIsQuiet) {
                GameStatusSet(0x20);
            }
            break;
        case kGoesOn:
            self->mState = kIsOver;
            GameStatusClear(0x20);
            break;
        }
    } else {
        self->mNumber = -1;
    }
    if (!GameStatus(0x10000000)) {
        if (self->mShake > 0) {
            self->mShake--;
            PadMotorSet(0, Random() & 1);
        }
        if (self->mShake2 > 0) {
            f32 strength;
            u32 most;

            self->mShake2--;
            strength = fn_7F2050F8(&self->mPlace, 1.0f);
            most = ((u32)Random() & 0xF) + 240;
            PadMotor2Set(0, most * strength);
        }
    }
    self->mLife--;
    if (self->mShake <= 0 && self->mShake2 <= 0 && self->mLife < 0) {
        ActorEnd(self);
    }
}

static void BlastEnd(Blast* self) {
    if (--sCount <= 0) {
        sCount = 0;
    }
    GameStatusClear(0x20);
}

static s32 BlastInit(Blast* self, Vec4* place, s32 quiet, s32 frames, s32 alpha) {
    u32 grounds;
    s32 count, i;
    ControlWall walls[2];
    Vec4 way;
    f32 heights[2];
    s32 kinds[2];
    Angles blast;
    Angles turn;
    f32 yaw;
    f32 pitch;

    self->mIsQuiet = quiet;
    self->mLife = frames;
    self->mPlace = *place;
    grounds = MapsGrounds(gTextureSet);
    if (fn_7F106A30(grounds, place, 15, 0) & 1) {
        fn_7F106FC0(heights);
    }
    count = fn_7F1081A8(grounds, place, 1000, 15, 0, 1000);
    blast.y = 0;
    blast.z = 0;
    pitch = 0.0f;
    if (count) {
        fn_7F108634(walls, kinds);
        fn_7F108740(&way);
        yaw = Atan2F(way.x, way.z);
        blast.y = (s32)(0.5f + 2048.0f * yaw / PI) & 0xFFF;
        pitch = PI / 2.0f;
    }
    blast.x = (s32)(0.5f + 1024.0f * pitch / PI) & 0xFFF;
    fn_7F1C7B2C(0, 0x200, 10, place);
    NewBlastSmoke(place, &blast);
    if (sCount < 3) {
        self->mShake = 15;
        self->mShake2 = 30;
    } else {
        self->mShake = 4;
        self->mShake2 = 4;
    }
    for (i = 0; i < 4; i++) {
        way.x = 0.0f;
        way.y = 0.5f * (150.0f * Random01()) + 75.0f;
        way.z = 0.0f;
        turn.x = Random() & 0x7FF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&way, &way, 1);
        NewSmokeTrail(place, &way, 20);
    }
    NewScreenFlash(255, 255, 255, alpha, 255, 255, 255, 0, frames);
    NewScreenSpots(15);
    return 0;
}

void* NewBlast(Vec4* place, s32 quiet) {
    Blast* self = ActorNew(6, kActorNoLowMemory, sizeof(Blast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastUpdate, (ActorFunc)BlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mNumber = ++sCount;
        self->mState = kBegins;
        if (BlastInit(self, place, quiet, 240, 64) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewBlastTimed(Vec4* place, s32 quiet, s32 frames) {
    Blast* self = ActorNew(6, kActorNoLowMemory, sizeof(Blast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastUpdate, (ActorFunc)BlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mNumber = ++sCount;
        self->mState = kBegins;
        if (BlastInit(self, place, quiet, frames, 128) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
