#include "Engine/Actor.h"
#include "Game/Gear.h"
#include "Game/GearKinds.h"

/* Gear in ready sets: an actor puts those pieces of a set on a figure that its flags name, and takes them off with itself. */

typedef struct GearSet {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
    u32 mPieces;                    /* 0x34 */
    void* mGear;                    /* 0x38  the actor of them */
} GearSet;
CHECK_SIZEOF(GearSet, 0x3C);

typedef struct GearKind {
    const GearFixed* mFixed;        /* 0x0  or NULL */
    const GearMore* mMore;          /* 0x4 */
} GearKind;

enum { kMostPieces = 16 };          /* of each sort */

static void GearSetUpdate(GearSet* self) {
}

static void GearSetEnd(GearSet* self) {
    if (!ActorIsEndedByOthers(self) && self->mGear != NULL) {
        ActorEnd(self->mGear);
    }
}

static const Vec4 kPlaces0[3] = {{-185.0f, 27.5f, 61.5f, 0.0f}, {-67.5f, -2.5f, 152.5f, 0.0f}, {120.0f, 22.5f, -60.0f, 0.0f}};
static const Vec4 kEnds0[3] = {{-65.0f, -10.0f, 42.5f, 0.0f}, {32.5f, -140.0f, 112.5f, 0.0f}, {20.0f, -92.5f, -117.5f, 0.0f}};
static const Vec4 kMorePlace0 = {0.0f, -40.0f, -140.0f, 0.0f};
static const GearFixed kFixed0[3] = {
    {0x291040, 0, NULL, 0, &kPlaces0[0], 13, &kEnds0[0]},
    {0x2A96F2, 0, NULL, 0, &kPlaces0[1], 13, &kEnds0[1]},
    {0x615B12, 0, NULL, 0, &kPlaces0[2], 17, &kEnds0[2]}
};
static const GearMore kMore0[1] = {{0x5B0984, NULL, 2, &kMorePlace0, 2}};

static const Vec4 kMorePlaces1[4] = {
    {95.0f, 85.0f, 107.5f, 0.0f}, {-95.0f, 85.0f, 107.5f, 0.0f}, {72.5f, 37.5f, 120.0f, 0.0f}, {-72.5f, 37.5f, 120.0f, 0.0f}
};
static const GearMore kMore1[4] = {
    {0x2BC559, NULL, 2, &kMorePlaces1[0], 3},
    {0x2BC55A, NULL, 2, &kMorePlaces1[1], 3},
    {0x2BC55B, NULL, 2, &kMorePlaces1[2], 3},
    {0x2BC55C, NULL, 2, &kMorePlaces1[3], 3}
};

static const Vec4 kPlaces2[2] = {{-109.8f, 90.67f, 55.0f, 0.0f}, {76.0f, 90.67f, 107.5f, 0.0f}};
static const Vec4 kEnds2[2] = {{-35.0f, -10.0f, 86.5f, 0.0f}, {55.5f, -127.5f, 106.5f, 0.0f}};
static const Angles kAngles2[2] = {{0, -626, -114, 0}, {0, 91, 171, 0}};
static const Angles kMoreAngles2 = {0, 1786, 0, 0};
static const Vec4 kMorePlace2 = {67.0f, 90.67f, -51.5f, 0.0f};
static const GearFixed kFixed2[2] = {
    {0xAB0F76, 0, &kAngles2[0], 0, &kPlaces2[0], 13, &kEnds2[0]},
    {0xAC51EB, 0, &kAngles2[1], 0, &kPlaces2[1], 17, &kEnds2[1]}
};
static const GearMore kMore2[1] = {{0xC4C814, &kMoreAngles2, 0, &kMorePlace2, 4}};

static const Vec4 kPlaces3[3] = {{-185.0f, 95.0f, 125.0f, 0.0f}, {-90.0f, -20.0f, 205.0f, 0.0f}, {175.0f, 95.0f, 125.0f, 0.0f}};
static const Vec4 kMorePlace3 = {185.0f, 105.0f, -70.0f, 0.0f};
static const Vec4 kEnds3[3] = {{-80.0f, -40.0f, 140.0f, 0.0f}, {40.0f, -270.0f, 200.0f, 0.0f}, {50.0f, -25.0f, 120.0f, 0.0f}};
static const GearFixed kFixed3[3] = {
    {0x28F428, 0, NULL, 0, &kPlaces3[0], 13, &kEnds3[0]},
    {0xA17378, 0, NULL, 0, &kPlaces3[1], 13, &kEnds3[1]},
    {0xB8EFD7, 0, NULL, 0, &kPlaces3[2], 17, &kEnds3[2]}
};
static const GearMore kMore3[1] = {{0xB8EFD6, NULL, 0, &kMorePlace3, 4}};

static const Vec4 kPlaces4[1] = {{112.0f, 47.0f, 87.0f, 1.0f}};
static const Vec4 kMorePlaces4[2] = {{-117.0f, 93.0f, 72.0f, 1.0f}, {81.0f, 147.0f, -77.0f, 1.0f}};
static const Vec4 kEnds4[1] = {{37.0f, -164.0f, 122.0f, 1.0f}};
static const GearFixed kFixed4[1] = {{0x56E71B, 0, NULL, 0, &kPlaces4[0], 17, &kEnds4[0]}};
static const GearMore kMore4[2] = {{0xD748DE, NULL, 0, &kMorePlaces4[0], 4}, {0x835EEA, NULL, 0, &kMorePlaces4[1], 4}};

static GearKind kKinds[5] = {{kFixed0, kMore0}, {NULL, kMore1}, {kFixed2, kMore2}, {kFixed3, kMore3}, {kFixed4, kMore4}};

static s32 GearSetInit(GearSet* self, void* owner, Body* body, s32 kind, u32 pieces) {
    GearFixed fixed[kMostPieces];
    GearMore more[kMostPieces];
    const GearFixed* allFixed;
    const GearMore* allMore;
    s32 fixedCount, moreCount;
    s32 i;

    fixedCount = moreCount = 0;
    self->mBody = body;
    self->mPieces = pieces;
    self->mGear = NULL;
    allFixed = kKinds[kind].mFixed;
    for (i = 0; i < kMostPieces; i++) {
        if (pieces & (1 << i)) {
            fixed[fixedCount++] = allFixed[i];
        }
    }
    allMore = kKinds[kind].mMore;
    for (i = 0; i < kMostPieces; i++) {
        if (pieces & (1 << (i + 16))) {
            more[moreCount++] = allMore[i];
        }
    }
    if (moreCount + fixedCount > 0) {
        if (owner == NULL) {
            owner = self;
        }
        ActorLink(owner, self->mGear = fn_7F2F8060(body, 0, 0, fixed, fixedCount, more, moreCount));
    } else {
        return -1;
    }
    return 0;
}

void* NewGearSet(void* owner, Body* body, s32 kind, u32 pieces) {
    GearSet* self = ActorNew(6, 0x2000, sizeof(GearSet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GearSetUpdate, (ActorFunc)GearSetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GearSetInit(self, owner, body, kind, pieces) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
