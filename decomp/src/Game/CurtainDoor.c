#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/FortPutMotion.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"

/* A door that opens to one side like a curtain when a message tells it to. The points of its folds are still worked out as on the
   PlayStation, but nothing here draws them: what is seen is an object that NewFortPutMotion makes. */

enum { kDoorOpens = 0x3A02, kDoorShuts = 0x418B };          /* messages */

enum { kIsStill = -1, kGoesDown = 0, kGoesUp = 1 };         /* CurtainDoor.mState */

enum { kFolds = 11, kFoldPoints = 8, kOpeningFull = 0x200, kDoorHeight = 2500 };

typedef struct FoldPoint {
    s16 x, y, z, w;
} FoldPoint;

typedef struct CurtainDoor {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x020 */
    s32 mMap;                       /* 0x024 */
    s32 x28_[2];
    FoldPoint mPoints[kFolds][kFoldPoints];         /* 0x030 */
    Vec4 mPlace;                    /* 0x2F0 */
    s32 mOpening;                   /* 0x300 */
    s32 mState;                     /* 0x304 */
    s32 mSpeed;                     /* 0x308 */
    void* mWall;                    /* 0x30C  in the way while it is shut */
    s32 mHasWall;                   /* 0x310 */
    Ints4 mFrom, mTo;               /* 0x314  the wall's ends; w: its height */
    s32 mGrounds;                   /* 0x334 */
} CurtainDoor;
CHECK_SIZEOF(CurtainDoor, 0x338);

static Vec4 sEnds[2] = {{500.0f, 2500.0f, 0.0f, 0.0f}, {-500.0f, 0.0f, 0.0f, 0.0f}};

static s32 DoorReadMessages(CurtainDoor* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        s32 word = message->mWords[0];

        switch (word) {
        case kDoorShuts:
            return word;
        case kDoorOpens:
            return word;
        }
    }
    return -1;
}

static void ScriptVecOr(char letter, s16 x, s16 y, s16 z, Vec4* to) {
    if (ScriptFind(letter) != NULL) {
        ScriptFloats3(ScriptMore(), &to->x);
    } else {
        to->x = x;
        to->y = y;
        to->z = z;
    }
}

/* From two corners. DoorInit sets other ones right after. */
static void DoorSetWall(CurtainDoor* self, Matrix* matrix, Vec4* from, Vec4* to) {
    Vec4 a, b;
    s32 bottom, height;

    if (matrix != NULL) {
        TransformSet(matrix);
        TransformPoints(from, &a, 1);
        TransformPoints(to, &b, 1);
    } else {
        a = *from;
        b = *to;
    }
    height = a.y - b.y;
    if (height > 0) {
        bottom = b.y;
    } else {
        height = -height;
        bottom = a.y;
    }
    self->mFrom.x = a.x;
    self->mFrom.y = bottom;
    self->mFrom.z = a.z;
    self->mFrom.w = height;
    self->mTo.x = b.x;
    self->mTo.y = bottom;
    self->mTo.z = b.z;
    self->mTo.w = height;
}

static void DoorMakePoints(FoldPoint (*points)[kFoldPoints], CurtainDoor* self) {
    s32 i;

    MemClear(points, 0xB0);         /* a mistake of the game: a quarter of them */
    for (i = 0; i < kFolds; i++, points++) {
        (*points)[0].y = (*points)[1].y = 2500;
        (*points)[2].y = (*points)[3].y = (*points)[4].y = (*points)[5].y = 1250;
    }
    points[-1][0].x = points[-1][2].x = points[-1][4].x = points[-1][6].x = 650;
    points[-1][1].x = points[-1][3].x = points[-1][5].x = points[-1][7].x = 750;
}

/* The folds are pushed together to one side as it opens. */
static void DoorFold(FoldPoint (*points)[kFoldPoints], s32 opening) {
    s32 i;
    s32 slack;                      /* how far an edge is moved */
    s32 to;                         /* where the fold ends when it is shut */
    s32 room;

    slack = opening * 400 / 256;
    to = 0;
    for (i = 0; i < 5; i++) {
        points[0][0].x = points[0][2].x = points[0][4].x = points[0][6].x = slack + to;
        points[0][1].x = points[0][3].x = points[0][5].x = points[0][7].x = points[0][0].x + 50;
        points[1][0].x = points[1][2].x = points[1][4].x = points[1][6].x = slack + to + 50;
        to = (i + 1) * 650 / 5;
        room = 650 - (4 - i) * 50 - to;
        slack = room * opening / 256;
        points[1][1].x = points[1][3].x = points[1][5].x = points[1][7].x = slack + to;
        points += 2;
    }
}

static void DoorUpdate(CurtainDoor* self) {
    MapSetCurrent(self->mMap);
    switch (DoorReadMessages(self)) {
    case kDoorShuts:
        self->mState = kGoesDown;
        self->mSpeed = 16;
        SoundPlayAt(0x2AF, &self->mPlace, 0);
        {
            Message message;
            s32 words[3] = {3, 0, 0};

            message.mWords = words;
            message.mWordCount = 3;
            message.mTo = self->mName;
            MessageSend(&message);
        }
        break;
    case kDoorOpens:
        self->mState = kGoesUp;
        self->mSpeed = 16;
        SoundPlayAt(0x2AD, &self->mPlace, 0);
        {
            Message message;
            s32 words[3] = {3, 1, 0};

            message.mWords = words;
            message.mWordCount = 3;
            message.mTo = self->mName;
            MessageSend(&message);
        }
        break;
    }
    switch (self->mState) {
    case kGoesDown:
        if ((self->mOpening += self->mSpeed + 5) > kOpeningFull) {
            self->mOpening = kOpeningFull;
            self->mState = kIsStill;
            if (self->mHasWall != 0) {
                fn_7F10C3F0(self->mWall);
                self->mWall = NULL;
                self->mHasWall = 0;
            }
        }
        break;
    case kGoesUp:
        if ((self->mOpening -= self->mSpeed + 5) < 0) {
            self->mOpening = 0;
            self->mState = kIsStill;
            if (self->mHasWall != 1) {
                self->mWall = fn_7F10C1C8(self->mGrounds, &self->mFrom.x, &self->mTo.x, 0x2101100);
                self->mHasWall = 1;
            }
        }
        break;
    }
    self->mSpeed -= self->mSpeed / 4;
    DoorFold(self->mPoints, self->mOpening);
}

static void DoorEnd(CurtainDoor* self) {
    if (self->mHasWall != 0) {
        fn_7F10C3F0(self->mWall);
        self->mWall = NULL;
    }
}

static s32 DoorInit(CurtainDoor* self, s32 name, s32 map) {
    Matrix front, back;
    Vec4 angles;
    Vec4 at;
    s16 turn[4];

    MapSetCurrent(map);
    ScriptVecOr('p', 0, 0, 0, &self->mPlace);
    front.mRow[3].x = back.mRow[3].x = self->mPlace.x;
    front.mRow[3].y = back.mRow[3].y = self->mPlace.y;
    front.mRow[3].z = back.mRow[3].z = self->mPlace.z;
    ScriptVecOr('d', 0, 0, 0, &angles);
    MatrixTurnZ(&front, &front, angles.z);
    MatrixTurnY(&front, &front, angles.y);
    MatrixTurnX(&front, &front, angles.x);
    angles.y += 2048.0f;
    MatrixTurnZ(&back, &back, angles.z);
    MatrixTurnY(&back, &back, angles.y);
    MatrixTurnX(&back, &back, angles.x);
    DoorMakePoints(self->mPoints, self);
    DoorFold(self->mPoints, 0);
    FloatsToShorts(&angles.x, turn);
    at = self->mPlace;
    at.x = at.x - 650.0f - 50.0f;
    if (turn[1] == 0x800) {
        at.z -= 50.0f;
    } else {
        at.z += 50.0f;
    }
    NewFortPutMotion(self->mName, map, 0x890ED0, 0, 0x9FF48A, 2, &at, &gNoAngles, kPutEnded, NULL);
    self->mGrounds = MapBit(MapNumber(MapsGrounds(map)));
    DoorSetWall(self, &front, &sEnds[0], &sEnds[1]);
    self->mFrom.x = self->mPlace.x - 650.0f;
    self->mFrom.y = self->mPlace.y;
    self->mFrom.z = self->mPlace.z;
    self->mFrom.w = kDoorHeight;
    self->mTo.x = self->mPlace.x + 1300.0f;
    self->mTo.y = self->mPlace.y;
    self->mTo.z = self->mPlace.z;
    self->mTo.w = kDoorHeight;
    self->mWall = fn_7F10C1C8(self->mGrounds, &self->mFrom.x, &self->mTo.x, 0x2101100);
    return 0;
}

/* Made by the scripts (the table at 7F46EB74). */
void* NewCurtainDoor(s32 name, s32 map) {
    CurtainDoor* self = ActorNew(6, 0x2000, sizeof(CurtainDoor), 0);

    if (self != NULL) {
        self->mName = name;
        self->mMap = map;
        ActorSetFuncs(self, (ActorFunc)DoorUpdate, (ActorFunc)DoorEnd);
        if (DoorInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mOpening = 0;
        self->mSpeed = 0;
        self->mState = kIsStill;
        self->mHasWall = 1;
    }
    return self;
}
