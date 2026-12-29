#include "Engine/Actor.h"
#include "Game/Ground.h"
#include "Game/MovingWalls.h"
#include "Game/ObjectWalls.h"
#include "Game/Target.h"
#include "Game/Walls.h"

enum { kWalls = 4, kFloors = 2 };

enum { kWallsOfFirstPart = 4 };

typedef struct ObjectWalls {
    Actor mActor;                   /* 0x00 */
    MovingWall* mWalls[kWalls];     /* 0x30 */
    MovingFloor* mFloors[kFloors];  /* 0x40  below, above */
    s32 x48_;
    s32 mMap;                       /* 0x4C */
} ObjectWalls;
CHECK_SIZEOF(ObjectWalls, 0x50);

static void ObjectWallsMove(ObjectWalls* self, Matrix* matrix) {
    s32 i;
    s32 place[4];

    place[0] = matrix->mRow[3].x;
    place[1] = matrix->mRow[3].y;
    place[2] = matrix->mRow[3].z;
    for (i = 0; i < kWalls; i++) {
        fn_7F10BF44(self->mWalls[i], (s32*)&lbl_7F493210, matrix);
        fn_7F10C154(self->mWalls[i], place);
    }
    for (i = 0; i < kFloors; i++) {
        fn_7F10CF70(self->mFloors[i], (s32*)&lbl_7F493210, matrix);
        fn_7F10D198(self->mFloors[i], place);
    }
}

static void ObjectWallsUpdate(ObjectWalls* self) {
}

static void ObjectWallsEnd(ObjectWalls* self) {
    s32 i;

    for (i = 0; i < kWalls; i++) {
        if (self->mWalls[i] != NULL) {
            fn_7F10C3F0(self->mWalls[i]);
        }
    }
    for (i = 0; i < kFloors; i++) {
        if (self->mFloors[i] != NULL) {
            fn_7F10D51C(self->mFloors[i]);
        }
    }
}

/* The corners' fourth numbers are the walls' height there. */
#define SET_CORNER(corner, a, b, c) ((corner).x = (a), (corner).y = (b), (corner).z = (c))

static s32 ObjectWallsInit(ObjectWalls* self, s32 grounds, Object* object, s32 flags, s32 floorFlags, u32 isMarked, Vec* scale) {
    Ints4 corners[4];
    Model* model;
    s32 height;
    s32 i;

    model = object->mModel;
    if (flags & kWallsOfFirstPart) {
        ObjectPart* part = object->mParts;

        flags &= ~kWallsOfFirstPart;
        SET_CORNER(corners[0], part->mMin.x, part->mMin.y, part->mMin.z);
        SET_CORNER(corners[1], part->mMax.x, part->mMin.y, part->mMin.z);
        SET_CORNER(corners[2], part->mMin.x, part->mMin.y, part->mMax.z);
        SET_CORNER(corners[3], part->mMax.x, part->mMax.y, part->mMax.z);
    } else {
        SET_CORNER(corners[0], model->mMin.x, model->mMin.y, model->mMin.z);
        SET_CORNER(corners[1], model->mMax.x, model->mMin.y, model->mMin.z);
        SET_CORNER(corners[2], model->mMin.x, model->mMin.y, model->mMax.z);
        SET_CORNER(corners[3], model->mMax.x, model->mMax.y, model->mMax.z);
    }
    if (scale != NULL) {
        corners[0].x = corners[0].x * scale->x;
        corners[0].z = corners[0].z * scale->z;
        corners[1].x = corners[1].x * scale->x;
        corners[1].z = corners[1].z * scale->z;
        corners[2].x = corners[2].x * scale->x;
        corners[2].z = corners[2].z * scale->z;
        corners[3].x = corners[3].x * scale->x;
        corners[3].y = corners[3].y * scale->y;
        corners[3].z = corners[3].z * scale->z;
    }
    height = corners[3].y - corners[0].y;
    corners[3].y = corners[0].y;
    for (i = 0; i < 4; i++) {
        corners[i].w = height;
    }
    self->mWalls[0] = fn_7F10C1C8(grounds, &corners[0].x, &corners[1].x, flags);
    self->mWalls[1] = fn_7F10C1C8(grounds, &corners[0].x, &corners[2].x, flags);
    self->mWalls[2] = fn_7F10C1C8(grounds, &corners[3].x, &corners[1].x, flags);
    self->mWalls[3] = fn_7F10C1C8(grounds, &corners[3].x, &corners[2].x, flags);
    if (isMarked) {
        WallSetFlags(self->mWalls[0], flags);
        WallSetFlags(self->mWalls[1], flags);
        WallSetFlags(self->mWalls[2], flags);
        WallSetFlags(self->mWalls[3], flags);
    }
    self->mFloors[0] = fn_7F10D22C(grounds, &corners[0].x, &corners[1].x, &corners[3].x, &corners[2].x, 4, floorFlags);
    for (i = 0; i < 4; i++) {
        corners[i].y += height;
    }
    self->mFloors[1] = fn_7F10D22C(grounds, &corners[0].x, &corners[1].x, &corners[3].x, &corners[2].x, 4, floorFlags);
    ObjectWallsMove(self, &object->mMatrix);
    self->mMap = gCurrentMap;
    ActorAddFlags(self, kActorPaused);
    return 0;
}

static ObjectWalls* ObjectWallsNew(s32 grounds, Object* object, s32 flags, s32 floorFlags, u32 isMarked, Vec* scale) {
    ObjectWalls* self = ActorNew(6, 0x2000, sizeof(ObjectWalls), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ObjectWallsUpdate, (ActorFunc)ObjectWallsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ObjectWallsInit(self, grounds, object, flags, floorFlags, isMarked, scale) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

ObjectWalls* fn_7F27F810(s32 grounds, Object* object, s32 flags, s32 floorFlags) {
    return ObjectWallsNew(grounds, object, flags, floorFlags, 0, NULL);
}

ObjectWalls* fn_7F27F838(s32 grounds, Object* object, s32 flags, s32 floorFlags, u32 isMarked) {
    return ObjectWallsNew(grounds, object, flags, floorFlags, isMarked, NULL);
}

void fn_7F27F85C(ObjectWalls* self, Matrix* matrix) {
    ObjectWallsMove(self, matrix);
}

void fn_7F27F87C(ObjectWalls* self, void* thing) {
    s32 owner = (s32)thing;
    s32 i;

    /* That function does for walls and floors what its name says of targets: it sets the word at 0xC. */
    for (i = 0; i < kWalls; i++) {
        TargetSetSide((Target*)self->mWalls[i], owner, 0);
    }
    for (i = 0; i < kFloors; i++) {
        TargetSetSide((Target*)self->mFloors[i], owner, 1);
    }
}
