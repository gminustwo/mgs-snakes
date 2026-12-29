#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Game/MovingWalls.h"
#include "Game/SlidingDoor.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Game/ZoneDoor.h"
#include "Sound/Voice.h"

/* A door that slides to one side (or up) while somebody is at it: the traps before it tell it who comes and goes. It may want a card, have a
 * second half that goes another way than the first. The walls that move with it are what is in the way. */

enum { kCardItem = 0x12, kNames = 4 };

enum {                              /* SlidingDoor.mState */
    kShut = 0, kOpens = 1, kOpen = 2, kShuts = 3
};

enum {                              /* SlidingDoor.mFlags */
    kSnakeWaits = 1,                /* he is there without the card in his hand */
    kFreeInAlarm = 2,               /* option a: no card is wanted while GameState.x13e_ is 1 */
    kSnakeIsAt = 4,
    kHasSecond = 8,
    kInZones = 0x10,                /* mZoneDoor is on the list */
    kFree = 0x20,                   /* whoever comes, but Snake */
    kHasPlaces = 0x40               /* option r */
};

enum {                              /* the first word of a message; the second one: who, or what it is about */
    kComes = 1, kGoes = 2, kShow = 3, kHide = 4, kHideIn = 5, kLock = 6, kOpenNow = 7, kSetFree = 8, kSetCard = 9
};

enum {                              /* what the names of option A are told */
    kTellShuts = 1, kTellRefuses = 2, kTellOpens = 3
};

enum {                              /* MovingWall.mFlags; guesses */
    kWallOff = 8,
    kWallShut = 0x400,
    kWallNot = 0x800,
    kWallPassed = 0x100000,
    kDoorWall = 0x2103100,
    kSecondWall = 0x2F3FFF0,
    kAlarmWall = 0xF3FFE0
};

typedef struct DoorHalf {
    Body mBody;                     /* 0x00 */
    f32 mWidth;                     /* 0x2C  how far it goes */
    MovingWall* mWalls[4];          /* 0x30  the first two: the first half's, in place of its own mWalls */
} DoorHalf;
CHECK_SIZEOF(DoorHalf, 0x40);

typedef struct SlidingDoor {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Vec4 mPosition;                 /* 0x05C */
    Angles mAngles;                 /* 0x06C */
    s32 mName;                      /* 0x074  the messages' */
    s32 mState;                     /* 0x078 */
    char* mScript;                  /* 0x07C  is told 1: it opens, 0: it is shut */
    s32 mUsers;                     /* 0x080  who are at it */
    f32 mAt;                        /* 0x084  0: shut, to mWay */
    f32 mStep;                      /* 0x088 */
    f32 mWay;                       /* 0x08C  below 0: the other way */
    MovingWall* mWalls[2];          /* 0x090 */
    MovingWall* mGateWalls[4];      /* 0x098  mShape 1 */
    Body* mCaster;                  /* 0x0A8  a hidden copy that hangs on it and casts its shadow (a guess), or NULL */
    s32 mFlags;                     /* 0x0AC */
    s32 mCard;                      /* 0x0B0  the level it wants */
    s32 mNameCount;                 /* 0x0B4 */
    s32 mNames[kNames];             /* 0x0B8  who are told what it does */
    s32 mSide;                      /* 0x0C8  1, or -1 */
    s32 mIsVertical;                /* 0x0CC  1: it goes up */
    s32 mShape;                     /* 0x0D0  0: a wall, 1: a gate that things pass above and below (a guess) */
    s32 mSound;                     /* 0x0D4  which ones, 0 to 4 */
    s32 mVoice;                     /* 0x0D8  the one that plays */
    DoorHalf* mSecond;              /* 0x0DC */
    f32 mWidth;                     /* 0x0E0 */
    u8 xe4_[0xC];
    ZoneDoor mZoneDoor;             /* 0x0F0  keeps guards out while it wants a card */
    s32 mMap;                       /* 0x120 */
    Vec4 mPlaces[2];                /* 0x124  not used here */
    u8 x144_[0xC];
} SlidingDoor;
CHECK_SIZEOF(SlidingDoor, 0x150);
CHECK_OFFSETOF(SlidingDoor, mZoneDoor, 0xF0);

/* Two more walls that stand there in an alarm, while Snake isn't at the door. */
typedef struct DoorAlarm {
    Actor mActor;                   /* 0x00 */
    SlidingDoor* mDoor;             /* 0x30 */
    MovingWall* mWalls[2];          /* 0x34 */
    s32 mIsOn;                      /* 0x3C */
} DoorAlarm;
CHECK_SIZEOF(DoorAlarm, 0x40);

static void* NewDoorAlarm(SlidingDoor* door, s32 ground, s32 other, s32 (*corners)[4]);

/* Tells the zones on both sides that there is a door, and guards that they need the card. */
static void DoorSetZones(SlidingDoor* self) {
    Vec4 middle = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 at;
    s32 places[2];
    MapZone* zone;
    MapZone* other;

    if (self->mFlags & kInZones) {
        return;
    }
    middle.x = AbsF(self->mBody.mObject->mParts[0].mMin.x) > AbsF(self->mBody.mObject->mParts[0].mMax.x)
                   ? self->mBody.mObject->mParts[0].mMin.x
                   : self->mBody.mObject->mParts[0].mMax.x;
    middle.x *= 0.5f;
    TransformMake(&self->mPosition, &self->mAngles);
    TransformPoints(&middle, &at, 1);
    PlacesBeside(&at, self->mAngles.y - 0x400, 250, places);
    zone = PlaceZoneAt(places[0]);
    other = PlaceZoneAt(places[1]);
    if (zone != NULL) {
        zone->mFlags |= 0x10;
    }
    if (other != NULL) {
        other->mFlags |= 0x10;
    }
    if (self->mCard > ItemCount(kCardItem)) {
        ZoneDoorSet(&self->mZoneDoor, places[0], places[1], &self->mPosition, self->mAngles.y - 0x400, 0xC00, 0);
        ZoneDoorAdd(&self->mZoneDoor);
        self->mFlags |= kInZones;
    }
}

static void DoorSend(s32 to, s32 count, s32 word1, s32 word2) {
    Message message;
    s32 words[2];

    message.mTo = to;
    words[0] = word1;
    words[1] = word2;
    message.mWords = words;
    message.mWordCount = count;
    MessageSend(&message);
}

static void DoorTell(SlidingDoor* self, s32 what, s32 much) {
    s32 i;

    for (i = 0; i < self->mNameCount; i++) {
        if (self->mNames[i] > 0) {
            DoorSend(self->mNames[i], 2, what, much);
        }
    }
}


static void DoorSoundRefused(const Vec4* at);
static s32 IsSnake(u32 name);
static s32 MessageWord(Message* message, s32 word, s32 other);

/* Takes the messages of one kind; returns how many came or went for whom it opens. */
static s32 DoorTakeMessages(SlidingDoor* self, Message* message, s32 left, s32 what) {
    s32 users = 0;

    while (left > 0) {
        s32 isUser = 0;

        if (message->mWords[0] == what) {
            s32 who = MessageWord(message, 1, 0);

            if (what == kSetFree) {
                self->mFlags |= kFree;
                if (self->mFlags & kInZones) {
                    self->mFlags &= ~kInZones;
                    ZoneDoorRemove(&self->mZoneDoor);
                }
            } else if (what == kComes) {
                if (IsSnake(who)) {
                    s32 isFree = 0;

                    self->mFlags |= kSnakeIsAt;
                    if ((self->mFlags & kFreeInAlarm) && gState->x13e_ == 1) {
                        isFree = 1;
                    }
                    if (isFree || self->mCard > ItemCount(kCardItem)) {
                        if (self->mState != kShut) {
                            isUser = 1;
                        } else {
                            self->mFlags |= kSnakeWaits;
                            DoorSoundRefused(&self->mPosition);
                            DoorTell(self, kTellRefuses, 90);
                        }
                    } else {
                        isUser = 1;
                    }
                } else if (self->mCard <= ItemCount(kCardItem) || (self->mFlags & kFree)) {
                    isUser = 1;
                }
            } else if (what == kGoes) {
                if (IsSnake(who)) {
                    self->mFlags &= ~kSnakeIsAt;
                    if (self->mFlags & kSnakeWaits) {
                        self->mFlags &= ~kSnakeWaits;
                    } else {
                        isUser = 1;
                    }
                } else if (self->mCard <= ItemCount(kCardItem) || (self->mFlags & kFree)) {
                    isUser = 1;
                }
            } else if (what == kLock) {
                self->mCard = 9999;
                DoorSetZones(self);
                WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags & ~kWallPassed);
                WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags & ~kWallPassed);
            }
            if (isUser) {
                users++;
            }
        }
        message++;
        left--;
    }
    return users;
}


static void DoorSoundRefused(const Vec4* at) {
    SoundPlay(SoundPanAt(at, 1), 0x3F, 0x23);
}

static s32 IsSnake(u32 name) {
    if (gSnakeControl != NULL && gSnakeControl->mName == name) {
        return 1;
    }
    return 0;
}

static s32 MessageWord(Message* message, s32 word, s32 other) {
    if (message->mWordCount >= word + 1) {
        return message->mWords[word];
    }
    return other;
}

static s32 HasMessage(Message* message, s32 count, s32 what) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (message->mWords[0] == what) {
            return 1;
        }
        message++;
    }
    return 0;
}

static s32 MessageValue(Message* message, s32 count, s32 what) {
    s32 i;

    for (i = 0; i < count; i++) {
        s32* words = message->mWords;

        if (words[0] == what) {
            return words[1];
        }
        message++;
    }
    return 0;
}

static void DoorRunScript(SlidingDoor* self, s32 what) {
    ScriptArgs args;
    s32 value;

    if (self->mScript != NULL) {
        value = what;
        args.mCount = 1;
        args.mValues = &value;
        ScriptRun(self->mScript, &args);
    }
}

static void DoorIsShut(SlidingDoor* self) {
    self->mAt = 0.0f;
    if (self->mState != kShut) {
        switch (self->mSound) {
        case 0:
            SoundPlayAt(0x45, &self->mPosition, 0);
            break;
        case 2:
            if (fn_80051BB0(self->mVoice, 0, 0)) {
                fn_80050B54(self->mVoice, 3);
                self->mVoice = 0;
            }
            SoundPlayAt(0x835, &self->mPosition, 1);
            break;
        case 3:
            SoundPlayAt(0x888, &self->mPosition, 1);
            break;
        case 4:
            SoundPlayAt(0x45, &self->mPosition, 1);
            break;
        }
    }
    self->mState = kShut;
    DoorRunScript(self, 0);
}

static void DoorIsOpen(SlidingDoor* self) {
    self->mAt = self->mWay;
    if (self->mState != kOpen) {
        switch (self->mSound) {
        case 0:
            SoundPlayAt(0x46, &self->mPosition, 0);
            break;
        case 2:
            if (fn_80051BB0(self->mVoice, 0, 0)) {
                fn_80050B54(self->mVoice, 3);
                self->mVoice = 0;
            }
            SoundPlayAt(0x835, &self->mPosition, 1);
            break;
        case 3:
            SoundPlayAt(0x887, &self->mPosition, 1);
            break;
        case 4:
            SoundPlayAt(0x46, &self->mPosition, 1);
            break;
        }
    }
    self->mState = kOpen;
}

static void CornerAdd(s32* to, const s32* a, const s32* b) {
    to[0] = a[0] + b[0];
    to[1] = a[1] + b[1];
    to[2] = a[2] + b[2];
    to[3] = a[3];
}

#define MOVE_WALL(wall, from, to, by)                 \
    if ((wall) != NULL) {                             \
        CornerAdd(from, (wall)->mStart[0], by);       \
        CornerAdd(to, (wall)->mStart[1], by);         \
        fn_7F10BB20(wall, from, to);                  \
    }

static void SlidingDoorUpdate(SlidingDoor* self) {
    Vec4 move;
    Vec4 wallWay, wallMove;
    s32 by[4];
    s32 from[4], to[4];
    Message* messages;
    s32 count;
    s32 before;

    switch (self->mState) {
    case kShut:
        break;
    case kOpen:
        break;
    case kOpens:
        self->mAt += self->mStep;
        if (self->mStep > 0.0f) {
            if (self->mAt >= self->mWay) {
                DoorIsOpen(self);
            }
        } else {
            if (self->mAt <= self->mWay) {
                DoorIsOpen(self);
            }
        }
        break;
    case kShuts:
        self->mAt -= self->mStep;
        if (self->mStep > 0.0f) {
            if (self->mAt <= 0.0f) {
                DoorIsShut(self);
            }
        } else {
            if (self->mAt >= 0.0f) {
                DoorIsShut(self);
            }
        }
        break;
    }

    before = self->mUsers;
    count = MessagesFor(self->mName, &messages);
    if (count > 0) {
        DoorTakeMessages(self, messages, count, kLock);
        DoorTakeMessages(self, messages, count, kSetFree);
        self->mUsers += DoorTakeMessages(self, messages, count, kComes);
        self->mUsers -= DoorTakeMessages(self, messages, count, kGoes);
        if (HasMessage(messages, count, kShow)) {
            self->mBody.mObject->mFlags &= ~(kObjectNotIn * 3);
        }
        if (HasMessage(messages, count, kHide)) {
            self->mBody.mObject->mFlags |= kObjectNotIn * 3;
        }
        if (HasMessage(messages, count, kSetCard)) {
            self->mCard = MessageWord(messages, 2, 0);
            if (self->mFlags & kInZones) {
                self->mFlags &= ~kInZones;
                ZoneDoorRemove(&self->mZoneDoor);
            }
        }
        if (HasMessage(messages, count, kHideIn)) {
            self->mBody.mObject->mFlags &= ~(kObjectNotIn * 3);
            self->mBody.mObject->mFlags |= MessageValue(messages, count, kHideIn);
        }
        if (HasMessage(messages, count, kOpenNow)) {
            self->mAt = self->mWay;
            self->mState = kOpen;
            if (self->mUsers == 0) {
                self->mUsers = 1;
            }
        }
    }

    if (self->mFlags & kSnakeWaits) {
        s32 isFree = (self->mFlags & kFreeInAlarm) && gState->x13e_ == 1;

        if (self->mState != kShut && !(self->mFlags & kFree)) {
            self->mFlags &= ~kSnakeWaits;
            self->mUsers++;
        } else if (!isFree && SnakeItemInUse() == kCardItem && self->mCard <= ItemCount(kCardItem)) {
            self->mFlags &= ~kSnakeWaits;
            self->mUsers++;
        }
    }

    if (before != self->mUsers) {
        if (self->mUsers > 0) {
            if (self->mState == kShut) {
                DoorRunScript(self, 1);
            }
            if (self->mState == kShut || self->mState == kShuts) {
                switch (self->mSound) {
                case 0:
                    SoundPlayAt(0x44, &self->mPosition, 0);
                    break;
                case 2:
                    if (fn_80051BB0(self->mVoice, 0, 0)) {
                        SoundPlayAt(0x837, &self->mPosition, 1);
                    } else if (!fn_80051BB0(self->mVoice, 0, 0)) {
                        self->mVoice = SoundStartWith(0x836, 0x3F, NULL, 0x24, 0);
                    }
                    break;
                case 3:
                    SoundPlayAt(0x889, &self->mPosition, 1);
                    break;
                case 4:
                    SoundPlayAt(0x44, &self->mPosition, 1);
                    break;
                }
                DoorTell(self, kTellOpens, 0);
            }
            if (self->mState != kOpen) {
                self->mState = kOpens;
            }
        } else {
            if (self->mState != kShuts && self->mState != kShut) {
                switch (self->mSound) {
                case 0:
                    SoundPlayAt(0x44, &self->mPosition, 0);
                    break;
                case 2:
                    SoundPlayAt(0x837, &self->mPosition, 1);
                    break;
                case 3:
                    SoundPlayAt(0x889, &self->mPosition, 1);
                    break;
                case 4:
                    SoundPlayAt(0x44, &self->mPosition, 1);
                    break;
                }
                DoorTell(self, kTellShuts, 0);
            }
            self->mState = kShuts;
        }
    }

    TransformMake(&self->mPosition, &self->mAngles);
    if (self->mIsVertical == 1) {
        move.x = 0.0f;
        move.y = self->mAt;
        move.z = 0.0f;
    } else {
        move.x = self->mAt;
        move.y = 0.0f;
        move.z = 0.0f;
    }
    if (self->mIsVertical == 1) {
        wallMove.x = 0.0f;
        wallMove.y = self->mWidth * (self->mAt * (f32)self->mSide) / self->mWay;
        wallMove.z = 0.0f;
    } else {
        wallMove.x = self->mWidth * (self->mAt * (f32)self->mSide) / self->mWay;
        wallMove.y = 0.0f;
        wallMove.z = 0.0f;
    }
    TransformDirections(&wallMove, &wallWay, 1);
    FloatsToInts(&wallWay.x, by, 3);
    if (self->mShape == 0) {
        MOVE_WALL(self->mWalls[0], from, to, by)
        MOVE_WALL(self->mWalls[1], from, to, by)
    } else if (self->mShape == 1) {
        MOVE_WALL(self->mGateWalls[0], from, to, by)
        MOVE_WALL(self->mGateWalls[1], from, to, by)
        MOVE_WALL(self->mGateWalls[2], from, to, by)
        MOVE_WALL(self->mGateWalls[3], from, to, by)
    }
    if (self->mFlags & kHasSecond) {
        MOVE_WALL(self->mSecond->mWalls[0], from, to, by)
        MOVE_WALL(self->mSecond->mWalls[1], from, to, by)
    }
    TransformMake(&self->mPosition, &self->mAngles);
    TransformMove(&move);
    TransformToObject(self->mBody.mObject);

    if (self->mFlags & kHasSecond) {
        DoorHalf* second = self->mSecond;
        Vec4 way;
        s32 wayBy[4];
        s32 wayFrom[4], wayTo[4];

        way.x = second->mWidth * (self->mAt / self->mWay);
        way.y = way.z = 0.0f;
        TransformMake(&self->mPosition, &self->mAngles);
        TransformMove(&way);
        TransformToObject(second->mBody.mObject);
        TransformDirections(&way, &way, 1);
        FloatsToInts(&way.x, wayBy, 3);
        MOVE_WALL(second->mWalls[2], wayFrom, wayTo, wayBy)
        MOVE_WALL(second->mWalls[3], wayFrom, wayTo, wayBy)
    }
    if ((self->mState == kShut || self->mState == kOpen) && !(self->mFlags & kSnakeWaits)) {
        ActorWait(self, self->mName);
    }
}

static void SlidingDoorEnd(SlidingDoor* self) {
    s32 i;

    if (fn_80051BB0(self->mVoice, 0, 0)) {
        fn_80050B54(self->mVoice, 1);
        self->mVoice = 0;
    }
    fn_7F042AAC(&self->mBody);
    if (self->mCaster != NULL) {
        fn_7F042AAC(self->mCaster);
        MemoryFreeLater(self->mCaster);
    }
    if (self->mSecond != NULL) {
        fn_7F042AAC(&self->mSecond->mBody);
        MemoryFreeLater(self->mSecond);     /* its walls are still read from it: the memory goes at the end of the frame */
        for (i = 0; i < 4; i++) {
            fn_7F10C3F0(self->mSecond->mWalls[i]);
        }
    }
    if (self->mShape == 0) {
        fn_7F10C3F0(self->mWalls[0]);
        fn_7F10C3F0(self->mWalls[1]);
    } else if (self->mShape == 1) {
        fn_7F10C3F0(self->mGateWalls[0]);
        fn_7F10C3F0(self->mGateWalls[1]);
        fn_7F10C3F0(self->mGateWalls[2]);
        fn_7F10C3F0(self->mGateWalls[3]);
    }
    if (self->mFlags & kInZones) {
        ZoneDoorRemove(&self->mZoneDoor);
    }
}

static s32 RoundTo5(s32 x);

/* The corners of a half's two sides, in the world. */
#define HALF_CORNERS(object, corners, whole)                                        \
    corners[0].x = (object)->mModel->mMin.x;                                        \
    corners[1].x = (object)->mModel->mMax.x;                                        \
    corners[1].y = corners[0].y = (object)->mModel->mMin.y;                         \
    corners[1].z = corners[0].z = (object)->mModel->mMax.z;                         \
    corners[2] = corners[0];                                                        \
    corners[3] = corners[1];                                                        \
    corners[2].z = corners[3].z = (object)->mModel->mMin.z;                         \
    TransformSet(&(object)->mMatrix);                                               \
    TransformPoints(corners, corners, 4);                                           \
    corners[2].w = corners[3].w = corners[0].w = corners[1].w =                     \
        (object)->mModel->mMax.y - (object)->mModel->mMin.y;                        \
    FloatsToInts(&corners[0].x, whole[0], 16);

/* The options: m the model, p its place, d its angles, c the card's level, v 1: goes up, o which way, s how far, t in how many frames,
 * h how wide its walls are, b two maps, x the shape, l its shadow's group, A who is told, w a second half and how far it goes, e a script,
 * a an alarm opens it, z the sounds, N goes into its walls' flags, r two places. */
static s32 SlidingDoorInit(SlidingDoor* self, s32 name, s32 map) {
    s32 whole[8][4];
    Vec4 corners[4];
    Vec4 halfCorners[4];
    s32 halfWhole[4][4];
    Vec4 position;
    s32 numbers[3];
    Vec4 middle;
    Angles angles;
    u32 bits[2];
    s32 model;
    u32 ground, other;
    s32 sort, distance, time, i;
    u32 left;
    s32 count;
    char* at;

    self->mName = name;
    self->mSound = ScriptNumber('z', 0);
    sort = ScriptNumber('N', 0) << 28;
    model = ScriptNumber('m', 0);
    if (model != 0) {
        fn_7F04272C(&self->mBody, model, 0x19);
    } else {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        position.x = numbers[0];
        position.y = numbers[1];
        position.z = numbers[2];
    } else {
        position = lbl_7F493220;
    }
    at = ScriptFind('d');
    if (at != NULL) {
        ScriptShorts(at, &angles.x);
    } else {
        angles = gNoAngles;
    }
    self->mPosition = position;
    self->mAngles = angles;
    self->mCard = ScriptNumber('c', 0);
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        self->mPlaces[0].x = numbers[0];
        self->mPlaces[0].y = numbers[1];
        self->mPlaces[0].z = numbers[2];
        ScriptInts(ScriptMore(), numbers);
        self->mPlaces[1].x = numbers[0];
        self->mPlaces[1].y = numbers[1];
        self->mPlaces[1].z = numbers[2];
        self->mFlags |= kHasPlaces;
    }
    DoorSetZones(self);
    self->mSide = ScriptNumber('o', 1);
    self->mIsVertical = ScriptNumber('v', -1);
    distance = ScriptNumber('s', 1000);
    time = ScriptNumber('t', 20);
    self->mShape = ScriptNumber('x', 0);
    self->mStep = (f32)self->mSide * ((f32)distance / (f32)time);
    self->mWay = (f32)distance * (f32)self->mSide;
    self->mWidth = distance;
    self->mScript = (char*)ScriptNumber('e', 0);
    self->mAt = 0.0f;
    self->mUsers = 0;
    self->mState = kShut;
    TransformMake(&position, &angles);
    TransformToObject(self->mBody.mObject);
    middle = position;
    middle.x += self->mBody.mObject->mModel->mCenter.x;
    middle.y += self->mBody.mObject->mModel->mCenter.y;
    middle.z += self->mBody.mObject->mModel->mCenter.z;
    TransformMake(&middle, &angles);
    if (ScriptNumber('a', 0) != 0) {
        self->mFlags |= kFreeInAlarm;
    }

    corners[0].x = self->mBody.mObject->mModel->mMin.x;
    corners[0].y = self->mBody.mObject->mModel->mMin.y;
    corners[0].z = self->mBody.mObject->mModel->mMax.z;
    corners[1].x = self->mBody.mObject->mModel->mMax.x;
    corners[1].y = self->mBody.mObject->mModel->mMax.y;
    corners[1].z = self->mBody.mObject->mModel->mMax.z;
    corners[2].x = self->mBody.mObject->mModel->mMin.x;
    corners[2].y = self->mBody.mObject->mModel->mMin.y;
    corners[2].z = self->mBody.mObject->mModel->mMin.z;
    corners[3].x = self->mBody.mObject->mModel->mMax.x;
    corners[3].y = self->mBody.mObject->mModel->mMax.y;
    corners[3].z = self->mBody.mObject->mModel->mMin.z;
    if (ScriptFind('h') != NULL) {
        corners[0].x = corners[2].x = 0.0f;
        self->mWidth = corners[1].x = corners[3].x = ScriptNextNumber();
    }
    TransformPoints(corners, corners, 4);
    FloatsToInts(&corners[0].x, whole[0], 16);
    whole[2][1] = whole[0][1];
    whole[0][3] = whole[1][3] = whole[2][3] = whole[3][3] = whole[1][1] - whole[0][1];
    whole[3][1] = whole[1][1] = whole[0][1];
    for (i = 0; i < 4; i++) {
        whole[i][0] = RoundTo5(whole[i][0]);
        whole[i][1] = RoundTo5(whole[i][1]);
        whole[i][2] = RoundTo5(whole[i][2]);
        whole[i][3] = RoundTo5(whole[i][3]);
    }

    count = 0;
    if (ScriptFind('b') != NULL) {
        s32 maps, more;

        maps = MapBitOfName(ScriptNextNumber());
        ground = MapsGrounds(maps);
        more = MapBitOfName(ScriptNextNumber());
        other = MapsGrounds(more);
        maps |= more;
        ObjectUseTextures(self->mBody.mObject, maps);
        self->mBody.mTextureSet = maps;
    } else {
        left = MapsGrounds(map);
        bits[0] = bits[1] = 0;
        for (; left != 0 && count < 2; count++) {
            bits[count] = MapBit(MapNumber(left));
            left &= ~bits[count];
        }
        ground = bits[0];
        other = bits[1] != 0 ? bits[1] : bits[0];
        ObjectUseTextures(self->mBody.mObject, map);
        self->mBody.mTextureSet = map;
    }

    if (self->mShape == 0) {
        self->mWalls[0] = fn_7F10C1C8(ground, whole[0], whole[1], sort | kDoorWall);
        WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags & ~kWallNot);
        if (ground != other) {
            self->mWalls[1] = fn_7F10C1C8(other, whole[2], whole[3], sort | kDoorWall);
            WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags & ~kWallNot);
        } else {
            self->mWalls[1] = fn_7F10C1C8(ground, whole[2], whole[3], sort | kDoorWall);
            WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags & ~kWallNot);
        }
    } else if (self->mShape == 1) {
        whole[5][3] = whole[6][3] = whole[7][3] = whole[4][3] = whole[0][3];
        whole[1][2] = whole[2][2] = whole[3][2] = whole[4][2] = whole[5][2] = whole[6][2] = whole[7][2] = whole[0][2];
        whole[3][0] = whole[4][0] = whole[0][0];
        whole[5][0] = whole[0][0] + 500;
        whole[2][0] = whole[7][0] = whole[1][0];
        whole[6][0] = whole[1][0] - 500;
        whole[2][1] = whole[0][1];
        whole[2][3] = whole[0][3] = 4000;
        whole[4][1] = whole[5][1] = whole[6][1] = whole[7][1] = whole[0][1] + 4000;
        whole[5][3] = whole[6][3] = whole[7][3] = whole[4][3] = 200;
        whole[3][1] = whole[1][1] = whole[0][1] + 4200;
        whole[3][3] = whole[4][3] = 800;
        self->mGateWalls[0] = fn_7F10C1C8(ground, whole[0], whole[2], sort | kDoorWall);
        WallSetFlags(self->mGateWalls[0], self->mGateWalls[0]->mFlags & ~kWallNot);
        self->mGateWalls[1] = fn_7F10C1C8(ground, whole[4], whole[5], sort | kDoorWall);
        WallSetFlags(self->mGateWalls[1], self->mGateWalls[1]->mFlags & ~kWallNot);
        self->mGateWalls[2] = fn_7F10C1C8(ground, whole[6], whole[7], sort | kDoorWall);
        WallSetFlags(self->mGateWalls[2], self->mGateWalls[2]->mFlags & ~kWallNot);
        self->mGateWalls[3] = fn_7F10C1C8(ground, whole[3], whole[1], sort | kDoorWall);
        WallSetFlags(self->mGateWalls[3], self->mGateWalls[3]->mFlags & ~kWallNot);
    }
    if (self->mFlags & kFreeInAlarm) {
        ActorLink(self, NewDoorAlarm(self, ground, other, whole));
    }
    if (self->mCard > ItemCount(kCardItem)) {
        WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags & ~kWallPassed);
        WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags & ~kWallPassed);
    }
    if (ScriptFind('l') != NULL) {
        s32 group = ScriptNextNumber();

        if (group != 0) {
            Body* caster = self->mCaster = GV_AllocMemory(sizeof(Body));

            MemClear(caster, sizeof(Body));
            fn_7F04272C(caster, model, 0x2000090);
            fn_7F042B74(caster, &self->mBody, 0);
            caster->mObject->mShadowGroup = group;
        }
    }
    if (ScriptFind('A') != NULL) {
        self->mNameCount = 0;
        while (ScriptMore() != NULL) {
            self->mNames[self->mNameCount] = ScriptNextNumber();
            if (++self->mNameCount >= kNames) {
                break;
            }
        }
    }
    if (ScriptFind('w') != NULL) {
        s32 secondModel, width;
        DoorHalf* second;

        self->mFlags |= kHasSecond;
        secondModel = ScriptNextNumber();
        width = ScriptNextNumber();
        second = self->mSecond = GV_AllocMemory(sizeof(DoorHalf));
        MemClear(second, sizeof(DoorHalf));
        fn_7F04272C(&second->mBody, secondModel, 0x19);
        second->mBody.mTextureSet = self->mBody.mTextureSet;
        ObjectUseTextures(second->mBody.mObject, self->mBody.mTextureSet);
        second->mWidth = width;
        TransformMake(&position, &angles);
        TransformToObject(second->mBody.mObject);
        WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags | kWallNot);
        WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags | kWallNot);

        HALF_CORNERS(self->mBody.mObject, halfCorners, halfWhole)
        second->mWalls[0] = fn_7F10C1C8(MapBit(self->mWalls[0]->mMap), halfWhole[0], halfWhole[1], kSecondWall);
        WallSetFlags(second->mWalls[0], second->mWalls[0]->mFlags & ~kWallNot);
        second->mWalls[1] = fn_7F10C1C8(MapBit(self->mWalls[1]->mMap), halfWhole[2], halfWhole[3], kSecondWall);
        WallSetFlags(second->mWalls[1], second->mWalls[1]->mFlags & ~kWallNot);

        HALF_CORNERS(second->mBody.mObject, halfCorners, halfWhole)
        second->mWalls[2] = fn_7F10C1C8(MapBit(self->mWalls[0]->mMap), halfWhole[0], halfWhole[1], kSecondWall);
        WallSetFlags(second->mWalls[2], second->mWalls[2]->mFlags & ~kWallNot);
        second->mWalls[3] = fn_7F10C1C8(MapBit(self->mWalls[1]->mMap), halfWhole[2], halfWhole[3], kSecondWall);
        WallSetFlags(second->mWalls[3], second->mWalls[3]->mFlags & ~kWallNot);
    }
    self->mMap = map;
    return 0;
}

static s32 RoundTo5(s32 x) {
    return (x + (x < 0 ? -2 : 2)) / 5 * 5;
}

void* NewSlidingDoor(s32 name, s32 map) {
    SlidingDoor* self = ActorNew(6, 0x2000, sizeof(SlidingDoor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SlidingDoorUpdate, (ActorFunc)SlidingDoorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SlidingDoorInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void WallUse(MovingWall* wall);

static void DoorAlarmUpdate(DoorAlarm* self) {
    if (gState->x13e_ == 1) {
        if (self->mIsOn == 0) {
            if (self->mDoor->mFlags & kSnakeIsAt) {
                WallOff(self->mWalls[0]);
                WallOff(self->mWalls[1]);
            } else {
                WallUse(self->mWalls[0]);
                WallUse(self->mWalls[1]);
                self->mIsOn = 1;
            }
        }
    } else if (self->mIsOn == 1) {
        WallOff(self->mWalls[0]);
        WallOff(self->mWalls[1]);
        self->mIsOn = 0;
    }
    if (self->mIsOn == 1) {
        if (self->mDoor->mState == kShut) {
            WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags & ~kWallShut);
            WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags & ~kWallShut);
        } else {
            WallSetFlags(self->mWalls[0], self->mWalls[0]->mFlags | kWallShut);
            WallSetFlags(self->mWalls[1], self->mWalls[1]->mFlags | kWallShut);
        }
    }
}

static void WallUse(MovingWall* wall) {
    wall->mFlags = wall->mFlags = wall->mFlags & ~kWallOff;
}

static void DoorAlarmEnd(DoorAlarm* self) {
    fn_7F10C3F0(self->mWalls[0]);
    fn_7F10C3F0(self->mWalls[1]);
}

static void* NewDoorAlarm(SlidingDoor* door, s32 ground, s32 other, s32 (*corners)[4]) {
    DoorAlarm* self = ActorNew(6, 0x2000, sizeof(DoorAlarm), 0);

    ActorSetFuncs(self, (ActorFunc)DoorAlarmUpdate, (ActorFunc)DoorAlarmEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mWalls[0] = fn_7F10C1C8(ground, corners[0], corners[1], kAlarmWall);
    self->mWalls[1] = fn_7F10C1C8(ground, corners[2], corners[3], kAlarmWall);
    WallOff(self->mWalls[0]);
    WallOff(self->mWalls[1]);
    self->mDoor = door;
    self->mIsOn = 0;
    return self;
}
