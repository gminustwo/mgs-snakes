#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Game/ElevatorFence.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/PrimMake.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The fence of an open elevator (Game/ElevatorFence.h): its model, a wall that moves with it, and a flat picture on the ground beside it
   that grows and shrinks (its shade, a guess). */

#define PI 3.1415927f

enum { kFenceModel = 0x41809B, kShadeTexture = 0x5E2989 };

enum {                              /* ElevatorFence.mFlags */
    kFenceGoesDown = 1,             /* to mSecond */
    kFenceGoesUp = 2                /* to mFirst */
};

enum { kSoundFenceStarts = 0x4EB, kSoundFenceDown = 0x4EC, kSoundFenceUp = 0x4ED };

enum { kWallLetsPass = 8 };         /* MovingWall.mFlags, a guess: not for everybody */

typedef struct ElevatorFence {
    Actor mActor;                   /* 0x00 */
    Vec4 mFirst;                    /* 0x30  the upper place */
    Vec4 mSecond;                   /* 0x40  the lower one, where it lets people pass */
    f32 mSpeed;                     /* 0x50  up */
    Object* mObject;                /* 0x54 */
    s32 mName;                      /* 0x58  the messages' */
    s32 mFlags;                     /* 0x5C */
    void (*mEnded)(s32 way);        /* 0x60  or NULL */
    Texture* mTexture;              /* 0x64 */
    Prim* mShade;                   /* 0x68 */
    MovingWall* mWall;              /* 0x6C */
} ElevatorFence;
CHECK_SIZEOF(ElevatorFence, 0x70);

static Vec4 sSoundPlace = {0.0f, 5000.0f, -10000.0f, 1.0f};

/* The shade's corners at the second place and at the first. */
static Vec4 sShadeCorners[4][2] = {
    {{-2000.0f, 5000.0f, -10500.0f, 1.0f}, {-2280.0f, 5000.0f, -10500.0f, 1.0f}},
    {{2000.0f, 5000.0f, -10500.0f, 1.0f}, {2000.0f, 5000.0f, -10500.0f, 1.0f}},
    {{-2250.0f, 5000.0f, -10550.0f, 1.0f}, {-2250.0f, 5000.0f, -10000.0f, 1.0f}},
    {{2000.0f, 5000.0f, -10550.0f, 1.0f}, {2000.0f, 5000.0f, -10000.0f, 1.0f}}
};
static Vec4 sShadePoints[4] = {
    {-2250.0f, 5000.0f, -10500.0f, 1.0f}, {2000.0f, 5000.0f, -10500.0f, 1.0f},
    {-2250.0f, 5000.0f, -10000.0f, 1.0f}, {2000.0f, 5000.0f, -10000.0f, 1.0f}
};

/* The game's mistake, it seems: 32768 is half a turn, and all that 16 times. The only caller's angles are 0. */
static void FencePlace(Matrix* to, const Vec4* place, const Angles* angles) {
    MatrixTurnY(&kIdentity, to, 16.0f * (PI * angles->y / 32768.0f));
    MatrixTurnX(to, to, 16.0f * (PI * angles->x / 32768.0f));
    MatrixTurnZ(to, to, 16.0f * (PI * angles->z / 32768.0f));
    *(Vec*)&to->mRow[3] = *(Vec*)place;
}

static void FenceMoveShade(ElevatorFence* self) {
    f32 rest;
    f32 share;
    PrimVertex* vertices;
    Vec4* points;
    Vec4 part;
    s32 i;

    share = self->mObject->mMatrix.mRow[3].y - self->mSecond.y;
    share /= self->mFirst.y - self->mSecond.y;
    self->mShade->mBuffer ^= 1;
    points = self->mShade->mPoints[self->mShade->mBuffer];
    vertices = self->mShade->mVertices[self->mShade->mBuffer];
    vertices[0].v = vertices[1].v = (s32)(4096.0f * (rest = 1.0f - share));
    for (i = 0; i < 4; i++) {
        PSVEC4Scale(&sShadeCorners[i][1], &points[i], share);
        PSVEC4Scale(&sShadeCorners[i][0], &part, rest);
        PSVEC4Add(&points[i], &part, &points[i]);
    }
}

static void FenceMoveWall(ElevatorFence* self, f32 up) {
    Ints4 by;

    by = (Ints4){0, up, 0, 0};
    fn_7F10C154(self->mWall, &by.x);
}

/* way: 1 down, -1 up. Down it slows down in the last 100 millimeters; up it is slow until then. */
static void FenceMove(ElevatorFence* self, f32 goal, f32 way) {
    if (self->mObject->mMatrix.mRow[3].y > 100.0f * way + goal) {
        self->mSpeed -= 3.0f * way;
    } else {
        self->mSpeed += way;
    }
    self->mSpeed = self->mSpeed * way < -50.0f * way ? -50.0f * way : self->mSpeed * way > -1.0f * way ? -1.0f * way : self->mSpeed;
    self->mObject->mMatrix.mRow[3].y += self->mSpeed;
    if (self->mObject->mMatrix.mRow[3].y * way < goal * way) {
        SoundPlayAt(way > 0.0f ? kSoundFenceDown : kSoundFenceUp, &sSoundPlace, 0);
        if (way > 0.0f) {
            self->mWall->mFlags |= kWallLetsPass;
        } else {
            self->mWall->mFlags &= ~kWallLetsPass;
        }
        self->mObject->mMatrix.mRow[3].y = goal;
        self->mFlags = 0;
        if (self->mEnded != NULL) {
            self->mEnded(-way);
        }
    }
    FenceMoveWall(self, self->mSpeed);
}

static void FenceMessages(ElevatorFence* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count > 0) {
        switch (message->mWords[0]) {
        case 0:
            SoundPlayAt(kSoundFenceStarts, &sSoundPlace, 0);
            self->mFlags |= kFenceGoesDown;
            self->mFlags &= ~kFenceGoesUp;
            break;
        case 1:
            SoundPlayAt(kSoundFenceStarts, &sSoundPlace, 0);
            self->mFlags |= kFenceGoesUp;
            self->mFlags &= ~kFenceGoesDown;
            self->mWall->mFlags &= ~kWallLetsPass;
            break;
        }
        message++;
        count--;
    }
}

static void FenceUpdate(ElevatorFence* self) {
    FenceMessages(self);
    if (self->mFlags & (kFenceGoesDown | kFenceGoesUp)) {
        FenceMoveShade(self);
    }
    if (self->mFlags & kFenceGoesDown) {
        FenceMove(self, self->mSecond.y, 1.0f);
    } else if (self->mFlags & kFenceGoesUp) {
        FenceMove(self, self->mFirst.y, -1.0f);
    }
}

static void FenceEnd(ElevatorFence* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mShade != NULL) {
        PrimDelete(self->mShade);
    }
    if (self->mWall != NULL) {
        fn_7F10C3F0(self->mWall);
    }
}

/* From one lower corner of the model's box to the other, along its far side. */
static MovingWall* FenceMakeWall(ElevatorFence* self, Object* object, s32 map) {
    s32 box[4][4];                  /* the first two are used */
    Vec4 max;
    Vec4 min;
    Vec4 half;
    Vec4 middle;
    Vec4 corner;
    MovingWall* wall;

    max = (Vec4){object->mModel->mMax.x, object->mModel->mMax.y, object->mModel->mMax.z, 0.0f};
    min = (Vec4){object->mModel->mMin.x, object->mModel->mMin.y, object->mModel->mMin.z, 0.0f};
    PSVEC4Subtract(&max, &min, &half);
    PSVEC4Scale(&half, &half, 0.5f);
    half.w = 0.0f;
    PSVEC4Add(&max, &min, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    middle.x += object->mModel->mCenter.x;
    middle.y += object->mModel->mCenter.y;
    middle.z += object->mModel->mCenter.z;
    middle.w = 1.0f;
    map = MapsGrounds(map);
    corner.x = middle.x - half.x;
    corner.y = middle.y - half.y;
    corner.z = middle.z - half.z;
    corner.w = 1.0f;
    MatrixApply(&object->mMatrix, &corner, &corner);
    corner.w = 1200.0f;
    Vec4ToInts(box[0], (f32*)&corner);
    corner.x = middle.x + half.x;
    corner.y = middle.y - half.y;
    corner.z = middle.z - half.z;
    corner.w = 1.0f;
    MatrixApply(&object->mMatrix, &corner, &corner);
    corner.w = 1200.0f;
    Vec4ToInts(box[1], (f32*)&corner);
    if ((wall = fn_7F10C1C8(map, box[0], box[1], 0x1200)) != NULL) {
        wall->mFlags &= ~0x800;
    }
    /* the game's mistake: not looked at NULL here */
    if (self->mFlags & kFenceStartsSecond) {
        wall->mFlags |= kWallLetsPass;
    }
    return wall;
}

static s32 FenceMakeShade(ElevatorFence* self) {
    if ((self->mShade = fn_7F33BF18(1, kShadeTexture, 0x44, 0x503F3F3F)) == NULL) {
        return Complain("Prim failed. No memory : NewPutElevatorFence\n");
    }
    self->mTexture = TextureFind(kShadeTexture);
    memcpy(&self->mShade->mPoints[0][0], &sShadePoints[0], 2 * sizeof(Vec4));
    memcpy(&self->mShade->mPoints[1][0], &sShadePoints[0], 2 * sizeof(Vec4));
    if (self->mFlags & kFenceStartsSecond) {
        memcpy(&self->mShade->mPoints[0][2], &sShadePoints[0], 2 * sizeof(Vec4));
        memcpy(&self->mShade->mPoints[1][2], &sShadePoints[0], 2 * sizeof(Vec4));
    } else {
        memcpy(&self->mShade->mPoints[0][2], &sShadePoints[2], 2 * sizeof(Vec4));
        memcpy(&self->mShade->mPoints[1][2], &sShadePoints[2], 2 * sizeof(Vec4));
    }
    return 0;
}

static s32 FenceInit(ElevatorFence* self, s32 name, s32 map, const Vec4* first, const Vec4* second, const Angles* angles, s32 flags,
                     void (*ended)(s32 way)) {
    Model* model;
    const Vec4* place;

    self->mName = name;
    self->mEnded = ended;
    self->mFlags = flags & ~(kFenceGoesDown | kFenceGoesUp);
    if ((model = ResourceGet(ResourceId(kFenceModel, 'k'))) == NULL) {
        return Complain("No Fence Model<w12c_elvsk01.kms> : NewPutElevatorFence\n");
    }
    if ((self->mObject = ObjectNew(model, 0x12, 0)) == NULL) {
        return Complain("Cannot make OBJS(maybe no memory) : NewPutElevatorFence\n");
    }
    ObjectShow(self->mObject);
    self->mFirst = *first;
    self->mSecond = *second;
    place = flags & kFenceStartsSecond ? &self->mSecond : &self->mFirst;
    FencePlace(&self->mObject->mMatrix, place, angles);
    self->mSpeed = 0.0f;
    if ((self->mWall = FenceMakeWall(self, self->mObject, map)) == NULL) {
        return Complain("Cannot make DynamicSegment : NewPutElevatorFence\n");
    }
    return FenceMakeShade(self) != 0 ? -1 : 0;
}

void* NewPutElevatorFence(s32 name, s32 map, const Vec4* first, const Vec4* second, const Angles* angles, s32 flags, void (*ended)(s32 way)) {
    ElevatorFence* self = ActorNew(6, 0x2000, sizeof(ElevatorFence), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FenceUpdate, (ActorFunc)FenceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FenceInit(self, name, map, first, second, angles, flags, ended) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
