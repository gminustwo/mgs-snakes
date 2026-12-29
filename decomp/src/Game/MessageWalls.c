#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/ActorTable.h"
#include "Game/Map.h"
#include "Game/MovingWalls.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* A wall or a floor that the stage's script puts somewhere and moves by messages to its name. */

typedef struct MessageWall {
    ActorListEnd mActor;            /* 0x00 */
    void* mThing;                   /* 0x20  a MovingWall or a MovingFloor */
    s32 mName;                      /* 0x24 */
    s32 mIsFloor;                   /* 0x28 */
    s32 mCorners;                   /* 0x2C  a floor's: 3 or 4 */
} MessageWall;
CHECK_SIZEOF(MessageWall, 0x30);

/* A message's first word */
enum { kWallEnds = 0, kWallNotPassed = 1, kWallPassed = 2, kWallSetCorners = 3, kWallTurn = 4, kWallMove = 5 };

static void IntsCopy(s32* to, const s32* from, s32 count) {
    while (--count >= 0) {
        *to++ = *from++;
    }
}

/* about: 0 its middle, 1 and 2 its ends */
static void WallTurnAbout(MovingWall* wall, Angles* angles, s32 about) {
    s32 middle[4];

    switch (about) {
    case 0:
        middle[0] = (wall->mStart[0][0] + wall->mStart[1][0]) / 2;
        middle[1] = (wall->mStart[0][1] + wall->mStart[1][1]) / 2;
        middle[2] = (wall->mStart[0][2] + wall->mStart[1][2]) / 2;
        break;
    case 1:
        middle[0] = wall->mStart[0][0];
        middle[1] = wall->mStart[0][1];
        middle[2] = wall->mStart[0][2];
        break;
    case 2:
        middle[0] = wall->mStart[1][0];
        middle[1] = wall->mStart[1][1];
        middle[2] = wall->mStart[1][2];
        break;
    }
    WallTurn(wall, middle, angles);
}

/* about: 0 its middle, 1 to 4 a corner, 5 to 8 the middle of a side */
static void FloorTurnAbout(MovingFloor* floor, Angles* angles, s32 about) {
    s32 middle[4];
    s32* at = NULL;
    s32 corners = floor->mCorners;
    s32 side;
    s32 next;

    switch (about) {
    case 0:
        at = middle;
        if (corners == 3) {
            middle[0] = (floor->mStart[0][0] + floor->mStart[1][0] + floor->mStart[2][0]) / 3;
            middle[1] = (floor->mStart[0][1] + floor->mStart[1][1] + floor->mStart[2][1]) / 3;
            middle[2] = (floor->mStart[0][2] + floor->mStart[1][2] + floor->mStart[2][2]) / 3;
        } else {
            middle[0] = (floor->mStart[0][0] + floor->mStart[1][0] + floor->mStart[2][0] + floor->mStart[3][0]) / 4;
            middle[1] = (floor->mStart[0][1] + floor->mStart[1][1] + floor->mStart[2][1] + floor->mStart[3][1]) / 4;
            middle[2] = (floor->mStart[0][2] + floor->mStart[1][2] + floor->mStart[2][2] + floor->mStart[3][2]) / 4;
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
        at = floor->mStart[about - 1];
        break;
    case 5:
    case 6:
    case 7:
    case 8:
        side = about - 5;
        next = side + 1;
        at = middle;
        if (next == 4) {
            next = 0;
        }
        middle[0] = (floor->mStart[side][0] + floor->mStart[next][0]) / 2;
        middle[1] = (floor->mStart[side][1] + floor->mStart[next][1]) / 2;
        middle[2] = (floor->mStart[side][2] + floor->mStart[next][2]) / 2;
        break;
    }
    FloorTurn(floor, at, angles);
}

static void MessageWallUpdate(MessageWall* self) {
    s32 corners[4][4];
    Angles angles;
    Message* message;
    MovingWall* wall;
    MovingFloor* floor;
    s32 count;
    s32* flags;
    s32* words;
    s32 about;

    count = MessagesFor(self->mName, &message);
    if (count == 0) {
        return;
    }
    wall = self->mThing;
    if (self->mIsFloor == 0) {
        flags = &wall->mFlags;
        floor = NULL;
    } else {
        floor = (MovingFloor*)wall;
        wall = NULL;
        flags = &floor->mFlags;
    }
    while (--count >= 0) {
        words = message->mWords;
        switch (words[0]) {
        case kWallEnds:
            ActorEnd(self);
            return;
        case kWallNotPassed:
            *flags = *flags &= ~8;
            break;
        case kWallPassed:
            *flags = *flags |= 8;
            break;
        case kWallSetCorners:
            if (wall != NULL) {
                IntsCopy(corners[0], &words[1], 4);
                IntsCopy(corners[1], &message->mWords[5], 4);
                fn_7F10BB20(wall, corners[0], corners[1]);
            } else {
                IntsCopy(corners[0], &words[1], 3);
                IntsCopy(corners[1], &message->mWords[4], 3);
                IntsCopy(corners[2], &message->mWords[7], 3);
                if (self->mCorners == 4) {
                    IntsCopy(corners[3], &message->mWords[10], 3);
                }
                fn_7F10CA3C(floor, corners[0], corners[1], corners[2], corners[3]);
            }
            break;
        case kWallTurn:
            about = words[1];
            if (wall != NULL) {
                angles.x = 0;
                angles.y = words[2];
                angles.z = 0;
                WallTurnAbout(wall, &angles, about);
            } else {
                angles.x = words[2];
                angles.y = words[3];
                angles.z = words[4];
                FloorTurnAbout(floor, &angles, about);
            }
            break;
        case kWallMove:
            corners[0][0] = words[1];
            corners[0][1] = words[2];
            corners[0][2] = words[3];
            if (wall != NULL) {
                fn_7F10C154(wall, corners[0]);
            } else {
                fn_7F10D198(floor, corners[0]);
            }
            break;
        }
        message++;
    }
    ActorWait(self, self->mName);
}

static void MessageWallEnd(MessageWall* self) {
    if (self->mIsFloor == 0) {
        fn_7F10C3F0(self->mThing);
    } else {
        fn_7F10D51C(self->mThing);
    }
}

/* The options: m its map, N the kinds of what it stops (a guess), p its corners, a its flags; a wall's d and r: flags; a floor's n: 3 or 4 */
static s32 MessageWallInit(MessageWall* self, s32 name, s32 map, s32 isFloor) {
    s32 number, count;
    u32 isPlain;
    s32* at;
    s32 flags;
    s32 values[16] __attribute__((aligned(16)));
    s32 corners[4][4] __attribute__((aligned(16)));

    at = values;
    flags = 0;
    self->mName = name;
    self->mIsFloor = isFloor;
    if (ScriptFind('m') != NULL) {
        map = MapBitOfName(ScriptNextNumber());
    }
    number = ScriptNumber('N', 0);
    isPlain = ScriptFind('d') != NULL ? 1 : 0;
    if (isFloor == 0) {
        ScriptFind('p');
        while (ScriptMore() != NULL) {
            *at++ = ScriptNextNumber();
        }
        if (ScriptFind('a') != NULL) {
            flags = ScriptNextNumber();
        }
        flags |= number << 28;
        if (!isPlain) {
            flags |= 0x27800;
        }
        self->mThing = fn_7F10C1C8(MapsGrounds(map), &values[0], &values[4], flags);
        if (ScriptFind('r') != NULL && self->mThing != NULL) {
            ((MovingWall*)self->mThing)->mFlags &= ~0x800;
        }
    } else {
        ScriptFind('p');
        while (ScriptMore() != NULL) {
            *at++ = ScriptNextNumber();
        }
        memcpy(corners[3], &values[9], 3 * sizeof(s32));
        memcpy(corners[2], &values[6], 3 * sizeof(s32));
        memcpy(corners[1], &values[3], 3 * sizeof(s32));
        memcpy(corners[0], &values[0], 3 * sizeof(s32));
        if (ScriptFind('a') != NULL) {
            flags = ScriptNextNumber();
        }
        ScriptFind('n');
        count = self->mCorners = ScriptNextNumber();
        flags |= number << 28;
        self->mThing = fn_7F10D22C(MapsGrounds(map), corners[0], corners[1], corners[2], corners[3], count, flags);
    }
    ActorWait(self, name);
    return 0;
}

void* NewMessageWall(s32 name, s32 where) {
    MessageWall* self = ActorNew(8, 0x2000, sizeof(MessageWall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MessageWallUpdate, (ActorFunc)MessageWallEnd);
        if (MessageWallInit(self, name, where, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewMessageFloor(s32 name, s32 where) {
    MessageWall* self = ActorNew(8, 0x2000, sizeof(MessageWall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MessageWallUpdate, (ActorFunc)MessageWallEnd);
        if (MessageWallInit(self, name, where, 1) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
