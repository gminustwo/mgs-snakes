#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/DripSource.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/SpriteBurst.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* A drop of water that falls from a DripSource, straight down and always as fast. It ends in a splash and a sound on the ground. */

typedef struct Drip {
    Actor mActor;                   /* 0x00 */
    s32 mAge;                       /* 0x30 */
    f32 mGround;                    /* 0x34  how high it is */
    Vec4 mPosition;                 /* 0x38 */
    Vec4 mNormal;                   /* 0x48  the ground's */
    DripSource* mSource;            /* 0x58 */
} Drip;
CHECK_SIZEOF(Drip, 0x5C);

/* How far it is heard: the usual ranges are moved out to where the camera is. */
static SoundRange sUsual = {2, 0.25881905f, 0.0f, {{2000, 3000, -1, -1}, {63, 16, 0, 255, 255}}, {{1500, 2500, -1, -1}, {63, 16, 0, 255, 255}}, 1.0f};
static SoundRange sMoved = {2, 0.25881905f, 0.0f, {{2000, 3000, -1, -1}, {63, 16, 0, 255, 255}}, {{1500, 2500, -1, -1}, {63, 16, 0, 255, 255}}, 1.0f};
static SoundRange sFirstPerson = {1, 0.5f, 0.0f, {{4800, -1, -1, -1}, {63, 0, 255, 255, 255}}, {{4300, -1, -1, -1}, {63, 0, 255, 255, 255}}, 1.0f};
static SoundRange sThird = {2, 0.25881905f, 0.0f, {{5000, 6000, -1, -1}, {63, 4, 31, 255, 255}}, {{5000, 6000, -1, -1}, {63, 4, 31, 255, 255}}, 1.0f};
static SoundRange sAimed = {2, 0.9396926f, 0.8660254f, {{6000, 9000, -1, -1}, {63, 63, 0, 255, 255}}, {{0, 5000, -1, -1}, {8, 0, 0, 255, 255}}, 1.0f};
static SoundRange* sRanges[4] = {&sMoved, &sFirstPerson, &sThird, &sAimed};

static void DripUpdate(Drip* self) {
    DripSource* source;

    self->mPosition.y -= 98.0f;
    if (self->mPosition.y <= self->mGround) {
        Matrix place;
        Angles angles;

        self->mPosition.y = self->mGround;
        VecToAngles(&self->mNormal, &angles);
        TransformMake(&self->mPosition, &angles);
        TransformGet2(&place);
        if (SnakeStatus(0x200000000000ull, 0) == 0 || gState->x15b0_ != 1) {
            s32 now = (s32)CurrentTexture(gTextureSet);
            s32 own = (s32)CurrentTexture(self->mSource->mMaps);

            if (own & now) {
                SoundShiftDistances(&gSnakePosition, sUsual.mFront.mDistances, sMoved.mFront.mDistances, 3);
                SoundPlayByRanges(0x4E8, &self->mPosition, sRanges);
                NewSpriteBurst(rand() % 2998191 + 1323242, &place, 2, 16, 15, 25, 0x200, 16.0f, 24.0f, 0.01f, 10.0f, 20.0f, 0.8f,
                               0x46D73B, 0x30303040, 0x30303000, kBurstAdds2);
            }
        }
        ActorEnd(self);
    }
    self->mAge++;
    if (self->mAge >= 120) {
        ActorEnd(self);
    }
    source = self->mSource;
    source->mDrips[source->mDripCount] = &self->mPosition;
    source->mDripCount++;
}

static void DripEnd(Drip* self) {
}

static s32 DripInit(Drip* self, const Vec4* at) {
    ControlWall floors[2];
    s32 kinds[2];
    f32 heights[2];

    self->mPosition = *at;
    if (fn_7F106A30(MapsGrounds(self->mSource->mMaps), &self->mPosition, 0x83, 0) & 1) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        self->mNormal.x = floors[0].mNormalX;
        self->mNormal.y = floors[0].mNormalY;
        self->mNormal.z = floors[0].mNormalZ;
        self->mNormal.w = 1.0f;
        VecNormalize(&self->mNormal, &self->mNormal);
        self->mGround = heights[0];
    } else {
        self->mNormal.x = 0.0f;
        self->mNormal.y = 1.0f;
        self->mNormal.z = 0.0f;
        self->mNormal.w = 1.0f;
        self->mGround = -200000.0f;
    }
    return 0;
}

void* NewDrip(DripSource* source, const Vec4* at) {
    Drip* self;

    if (source->mDripCount >= kDrips) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(Drip), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DripUpdate, (ActorFunc)DripEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSource = source;
        if (DripInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
