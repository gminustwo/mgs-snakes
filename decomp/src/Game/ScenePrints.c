#include "Game/ScenePrints.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* Footprints that a cutscene puts where it wants; they don't fade. Game/GroundPrints.c has those of the game. */

enum { kPrints = 32 };

typedef struct ScenePrints {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 mColor;                     /* 0x70 */
    s32 mOnFloor;                   /* 0x74 */
    void* mPrints[kPrints];         /* 0x78 */
    s32 mCount;                     /* 0xF8 */
} ScenePrints;
CHECK_SIZEOF(ScenePrints, 0xFC);

typedef struct ScenePrint {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
} ScenePrint;
CHECK_SIZEOF(ScenePrint, 0x34);

static void* NewScenePrint(Matrix* at, s32 color, s32 isRight, s32 onFloor);

static void ScenePrintsUpdate(ScenePrints* self) {
}

static void ScenePrintsEnd(ScenePrints* self) {
}

static s32 ScenePrintsMessage(void* data, s32 message, s32 value) {
    ScenePrints* self = data;
    void* print;
    s32 i;

    switch (message) {
    case 0:
        if (self->mCount < kPrints) {
            print = NewScenePrint(&self->mAt, self->mColor, ((s32*)value)[1], self->mOnFloor);
            if (print != NULL) {
                ActorLink(self, print);
                self->mPrints[self->mCount] = print;
                self->mCount++;
            }
        }
        break;
    case 1:
        for (i = 0; i < self->mCount; i++) {
            ActorEndIfAlive(self->mPrints[i]);
        }
        self->mCount = 0;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(data, message, value);
    }
    return 0;
}

void* NewScenePrints(const Matrix* at, s32 color, s32 onFloor) {
    ScenePrints* self = ActorNew(9, kActorNoLowMemory, sizeof(ScenePrints), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScenePrintsUpdate, (ActorFunc)ScenePrintsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = *at;
        self->mColor = color;
        self->mOnFloor = onFloor;
        self->mCount = 0;
        ActorSetMessage(self, ScenePrintsMessage);
    }
    return self;
}

static void ScenePrintUpdate(ScenePrint* self) {
    self->mPrim->mBuffer ^= 1;
}

static void ScenePrintEnd(ScenePrint* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

/* Where a part points, seen from above: its x axis, 0 to 4095. */
static s32 PartYaw(Matrix* part) {
    Vec4 way;
    f32 yaw;

    way.x = 1.0f;
    way.y = 0.0f;
    way.z = 0.0f;
    way.w = 1.0f;
    TransformSet(part);
    TransformDirections(&way, &way, 1);
    yaw = Atan2F(way.x, way.z);
    return (s32)(0.5f + (2048.0f * yaw / 3.1415937f - 1024.0f)) & 0xFFF;
}

static void ScenePrintPlace(Prim* prim, Matrix* at, s32 isRight, s32 onFloor) {
    ControlWall floors[2] __attribute__((aligned(16)));
    Vec4 right[4] __attribute__((aligned(16))) = {{84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}};
    Vec4 left[4] __attribute__((aligned(16))) = {{-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}};
    Vec4 place;                     /* its w is never set */
    Angles angles = {0xC00, 0, 0, 0};       /* flat */
    Angles turn = {0, 0, 0, 0};
    s32 kinds[2];
    Vec4* points;

    place.x = at->mRow[3].x;
    place.y = at->mRow[3].y;
    place.z = at->mRow[3].z;
    if (onFloor) {
        if (fn_7F106A30(gShownGrounds, &place, 1, 0x44)) {
            fn_7F106DDC(floors, kinds);
            FloorAngles(floors, &angles);
            place.y = 5.0f + fn_7F106FDC();
        }
    }
    points = prim->mPoints[0];
    turn.z = PartYaw(at) + (0xFFF - angles.y) % 0xFFF;
    TransformMake(&lbl_7F493220, &turn);
    if (isRight) {
        TransformPoints(right, points, 4);
    } else {
        TransformPoints(left, points, 4);
    }
    TransformMake(&place, &angles);
    TransformPoints(points, points, 4);
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
}

/* One corner: its place in the picture; flags 0x8FFF only begins the strip. */
#define CORNER(n, tu, tv, flags)      \
    vertices[n].u = tu;               \
    vertices[n].v = tv;               \
    vertices[n].q = 0x1000;           \
    vertices[n].mFlags = flags;       \
    vertices[n].r = r;                \
    vertices[n].g = g;                \
    vertices[n].b = b;                \
    vertices[n].a = a

static s32 ScenePrintSetUp(Prim* prim, Texture* texture, u32 color) {
    s32 r, g, b, a;
    PrimVertex* vertices;
    Vec4* points;

    a = (u8)(color >> 24);
    b = (u8)(color >> 16);
    g = (u8)(color >> 8);
    r = (u8)(color);
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    points[0] = lbl_7F493220;
    points[1] = lbl_7F493220;
    points[2] = lbl_7F493220;
    points[3] = lbl_7F493220;
    CORNER(0, 0, 0x1000, 0x8FFF);
    CORNER(1, 0x1000, 0x1000, 0x8FFF);
    CORNER(2, 0, 0, 0xFFF);
    CORNER(3, 0x1000, 0, 0xFFF);
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 1;
}

static s32 ScenePrintInit(ScenePrint* self, Matrix* at, s32 color, s32 isRight, s32 onFloor) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0x1F0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x7138B2);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mFlags |= 0xE000;
    prim->mPriority = 0;
    ScenePrintSetUp(prim, texture, color);
    ScenePrintPlace(prim, at, isRight, onFloor);
    return 0;
}

static void* NewScenePrint(Matrix* at, s32 color, s32 isRight, s32 onFloor) {
    ScenePrint* self = ActorNew(9, kActorNoLowMemory, sizeof(ScenePrint), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScenePrintUpdate, (ActorFunc)ScenePrintEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScenePrintInit(self, at, color, isRight, onFloor) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
