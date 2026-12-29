#include "Engine/Ease.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/Status.h"
#include "Game/WallPush.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* What moves figures through a map: every frame a control takes its step, stops at walls, stands on the ground and changes maps. */

enum { kSnake = 0x9B1527, kMaxControls = 0x180, kOwnNames = 0x80 };

#define kNoHeight -32767.0f
#define kNoGround -1000000.0f
#define kNothingAbove 1000000.0f

/* Control.mFlags */
enum {
    kGoesAnywhere = 1,              /* walls and pushes are left out */
    kKeepsHeight = 2,
    kLooksLevel = 4,                /* small steps up or down don't count when walls are looked for */
    kProbesUp = 8,                  /* walls are looked for higher too, once */
    kNoBoxes = 0x10,
    kNoMessages = 0x20,
    kPlacedByHeight = 0x80,
    kNotPushed = 0x100,
    kNewMotion = 0x200,             /* mHeight comes from the next motion */
    kDoesNotStop = 0x400,
    kNoPassing = 0x1000,            /* stays in its map */
    kNoPlace = 0x2000
};

/* Control.mMode */
enum { kNoWalls = 2, kHidesWalls = 0x1000, kRanIntoWall = 0x10000000, kRanIntoOther = 0x20000000 };

/* The boxes of the map that it is in come behind a control in its owner. */
#define BOXES(control) ((BoxWatch*)((control) + 1))

extern Control lbl_80556E60;        /* stands in for Snake's while there is none */

static void ControlTakeMessages(Control* self);
static void ControlStand(Control* self);
static void ControlPush(Control* self, s32 isStronger);
static void ControlStop(Control* self);
static void ControlFreeWalls(Control* self);

/* -1: too many */
static s32 ControlAdd(Control* control) {
    if (control->mName == kSnake) {
        gControls[0] = control;
    } else {
        s32 count = gControlCount;
        s32 more;

        if (count >= kMaxControls) {
            return -1;
        }
        more = count + 1;
        gControls[count] = control;
        gControlCount = more;
    }
    return 0;
}

static void ControlRemove(Control* control) {
    s32 count;
    Control** at;
    s32 i;

    at = gControls;
    count = gControlCount;
    for (i = 0; i < count; i++) {
        if (*at == control) {
            goto found;
        }
        at++;
    }
    return;
found:
    if (at != gControls) {
        count--;
        gControlCount = count;
        *at = gControls[count];
    } else {
        gControls[0] = &lbl_80556E60;
    }
}

Control* ControlFind(u32 name) {
    Control** at = gControls;
    s32 i;

    for (i = 0; i < gControlCount; i++) {
        Control* control = *at;

        if (control->mName == name) {
            return control;
        }
        at++;
    }
    return NULL;
}

/* 1: it went to another map */
static s32 ControlPassMaps(Control* self, const Vec4* before) {
    s32 map = self->mMap;
    Vec4 at;

    if (self->mPlaceAt == NULL) {
        at = self->mPosition;
        at.y = 25.0f + self->x38_[1];
    } else {
        at = *self->mPlaceAt;
    }
    self->mPassage = fn_7F10431C(&map, &at, self->mPassage, &self->mPlace);
    if ((u32)self->mMap != map) {
        ControlSetGround(self, map);
        return 1;
    }
    if (ControlPass(self, before)) {
        return 1;
    }
    if ((self->mPlace & 0xFF) != ((u32)self->mPlace >> 8 & 0xFF)) {
        self->mPassage = fn_7F104430(&map, before, &self->mPosition, self->mPassage, &self->mPlace);
        if ((u32)self->mMap != map) {
            ControlSetGround(self, map);
            return 1;
        }
    }
    return 0;
}

/* Leaves out walls that are behind others. */
static s32 WallsInSight(Control* self, ControlWall* walls, Vec4* ways, s32* flags, u8* kinds, s32 count) {
    s32 i;
    s32 all = count;

    for (i = 0; i < all; i++) {
        Vec4 to;
        Vec4 way = ways[i];

        way.y = 0.0f;
        PSVEC4Add(self, &way, &to);
        if (fn_7F10B744(self->mMap, &self->mPosition, &to, 3, 0, self->xb4_)) {
            count--;
            if (i == 0 && all == 2) {
                walls[0] = walls[1];
                ways[0] = ways[1];
                flags[0] = flags[1];
                kinds[0] = kinds[1];
            }
        }
    }
    return count;
}

/* The same as ControlPush higher up: what pushes it further counts. */
static s32 ControlPushAbove(Vec4* push, Control* self) {
    Vec4 more = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 to = self->mPosition;
    f32 y = self->mPosition.y;
    ControlWall walls[2];
    Vec4 ways[2];
    s32 flags[2];
    u8 kinds[2];
    s32 count;
    f32 length;

    self->mPosition.y = self->x38_[1] + self->mProbeUp;
    if (fn_7F10B744(self->mMap, &to, &self->mPosition, 3, 0, self->xb4_)) {
        fn_7F10B7C4(&self->mPosition);
        self->mPosition.y += 1.0f;
    }
    count = fn_7F1081A8(self->mMap, &self->mPosition, self->x42_, self->xc0_, self->x9c_, self->x40_);
    if (count > 0) {
        fn_7F1086D8(ways);
        fn_7F108724(kinds);
        fn_7F108634(walls, flags);
        count = WallsApart(count, &self->mPosition, (Vec4*)walls, ways, (s8*)kinds);
        if (self->mMode & kHidesWalls) {
            count = WallsInSight(self, walls, ways, flags, kinds, count);
        }
        WallsPush(&more, count, ways, self->x40_);
    }
    length = VecLength(&more);
    if (length > VecLength(push)) {
        self->mWallCount = count;
        push->x = more.x;
        push->z = more.z;
        fn_7F1086D8(self->mToWalls);
        fn_7F108724(self->mWallKinds);
        if (self->mWalls != NULL) {
            fn_7F108634(self->mWalls, self->mWallFlags);
        }
    }
    self->mPosition.y = y;
    return count;
}

void ControlsInit(void) {
    gControls[0] = &lbl_80556E60;
    gControlCount = 1;
}

s32 fn_7F022FB4(Control* self, s32 name, s32 map, s32 mode) {
    ControlWall* walls;

    if (map == 0) {
        map = gCurrentMap;
    }
    MemClear(self, sizeof(Control));
    ControlSetMaps(self, map);
    self->mName = name;
    self->mHeight = 850.0f;
    self->x38_[0] = kNoHeight;
    self->x40_ = self->x42_ = 450;
    self->x9c_ = 0;
    self->xb4_ = 0x4000;
    self->mFlags = kNoPassing | kNoPlace | kNoBoxes | kNoMessages;
    self->xc0_ = 0xF;
    self->mPlace = -1;
    self->mPlaceAt = NULL;
    self->mGround = kNoGround;
    self->mAbove = kNothingAbove;
    if (!(mode & kNoWalls)) {
        walls = GV_AllocMemory(4 * sizeof(ControlWall));
        if (walls == NULL) {
            return -1;
        }
        self->mWalls = &walls[0];
        self->mStopWall = &walls[1];
        self->mFloor = &walls[2];
        self->mCeiling = &walls[3];
    } else {
        self->mWalls = NULL;
        self->mStopWall = NULL;
        self->mFloor = NULL;
        self->mCeiling = NULL;
        self->mFlags |= kDoesNotStop | kKeepsHeight | kGoesAnywhere;
    }
    self->mMode = mode;
    self->mBoxOffset = NULL;
    self->mBody = NULL;
    self->mMotion = -1;
    if ((u32)name > kOwnNames && ControlAdd(self) < 0) {
        return -1;
    }
    return 0;
}

/* The next motion begins: its height above the ground is the control's from now on. */
static void ControlTakeHeight(Control* self) {
    f32 height, other;
    Motion* motion;
    Body* body;

    body = self->mBody;
    motion = body->mMotion;
    height = motion->mLayers->x3c_[3];
    motion->mHeight = height;
    motion->x44_ = height;
    body->mHeight = height;
    self->mHeight = height;
    self->x38_[1] = self->mPosition.y - height;
    other = motion->mLayers->x44_[3];
    motion->x50_ = other;
    motion->x4c_ = other;
    self->mStep.y = 0.0f;
}

void fn_7F023170(Control* self) {
    Vec4 step, before;
    s32 frames;
    s32 passes = 0;
    Vec4* position;
    f32 y;
    s32 isStronger, flags, isSecond, bit, hasStep;

    step = lbl_7F493220;
    isStronger = 0;
    gCurrentMap = self->mMapBit;
    hasStep = 0;
    flags = self->mFlags;
    before = self->mPosition;
    if (flags & kNewMotion && self->mMotion >= 0 && self->mMotion != self->mBody->mMotion->mLayers->mNumber) {
        ControlTakeHeight(self);
        self->mMotion = -1;
        self->mFlags &= ~kNewMotion;
    }
    for (;;) {
        s32 isStuck;

        if (!(flags & kGoesAnywhere)) {
            self->mWallCount = 0;
            if (AbsF(self->x38_[0] - kNoHeight) > 0.1f) {
                y = self->mPosition.y;
                self->mPosition.y = self->x38_[0] + self->x38_[1];
                self->mPosition.y = (s32)self->mPosition.y;
            } else {
                y = self->mPosition.y;
                self->mPosition.y = (s32)self->mPosition.y;
            }
            if (!(flags & kDoesNotStop)) {
                ControlStop(self);
            }
            self->mPosition.x += self->mStep.x;
            self->mPosition.z += self->mStep.z;
            if (!(flags & kNotPushed)) {
                ControlPush(self, isStronger);
            }
            self->mPosition.y = y;
        } else {
            self->mWallCount = 0;
            self->mPosition.x += self->mStep.x;
            self->mPosition.z += self->mStep.z;
        }
        if (!(flags & kKeepsHeight)) {
            if (flags & kPlacedByHeight) {
                self->x38_[1] = self->mPosition.y - self->mHeight;
                self->mFlags &= ~kPlacedByHeight;
            }
            ControlStand(self);
        } else {
            self->mPosition.y += self->mStep.y;
        }
        self->x38_[1] = self->mPosition.y - self->mHeight;
        if (!(flags & kNoPlace)) {
            Vec4 at;

            if (self->mPlaceAt == NULL) {
                at = self->mPosition;
                at.y = 25.0f + self->x38_[1];
            } else {
                at = *self->mPlaceAt;
            }
            self->mPlace = fn_7F1025F8(self->mMap, &at, self->mPlace);
        }
        if (flags & kNoPassing || !ControlPassMaps(self, &before)) {
            break;
        }
        /* once more in the new map, three times at most */
        isStuck = 0;
        if (passes == 1) {
            isStronger = 1;
        } else if (passes == 2) {
            isStronger = 0;
        } else if (passes >= 3) {
            isStuck = 1;
        }
        if (isStuck) {
            break;
        }
        MapSetCurrent(self->mMapBit);
        step = self->mStep;
        self->mStep = lbl_7F493220;
        before = self->mPosition;
        hasStep = 1;
        passes++;
    }
    if (hasStep) {
        self->mStep = step;
    }
    frames = self->x30_;
    if (frames == -1) {
        EaseAnglesBy32(&self->mRotation, &self->mTurn, 3);
    } else if (frames == 0) {
        EaseAnglesBy8(&self->mRotation, &self->mTurn, 3);
    } else {
        EaseAnglesInExactly(&self->mRotation, &self->mTurn, frames, 3);
        self->x30_ = frames - 1;
    }
    if (!(flags & kNoBoxes)) {
        bit = self->mMapBit;
        isSecond = 0;
        for (;;) {
            if (self->mBoxOffset != NULL && self->mPassage == NULL) {
                Vec4 at;

                position = BOXES(self)->mPosition;
                PSVEC4Add(self, self->mBoxOffset, &at);
                BOXES(self)->mPosition = &at;
                fn_7F105008(self->mMap, BOXES(self));
                BOXES(self)->mPosition = position;
            } else {
                fn_7F105008(self->mMap, BOXES(self));
            }
            if (isSecond || bit == self->mMapBit) {
                break;
            }
            isSecond = 1;
        }
    }
    if (!(flags & kNoMessages)) {
        ControlTakeMessages(self);
    }
    TransformMake(&self->mPosition, &self->mRotation);
}

static void ControlTakeMessages(Control* self) {
    s32 name = self->mName;

    if (name != 0) {
        self->mMessageCount = MessagesFor(name, &self->mMessages);
    }
}

/* Looks for the ground and what is above, and puts it on the one or under the other. */
static void ControlStand(Control* self) {
    f32 found[2];
    s32 stood;
    f32 y, rest;
    s32 was = self->mFound;
    s32 below;
    f32 height;
    s32 above;
    s32 moved = 0;
    f32 ground;
    s32 bits, side;

    self->mOnGround = 0;
    self->mFound = 0;
    if (AbsF(self->x38_[0] - kNoHeight) < 0.1f) {
        y = self->mPosition.y + self->mStep.y;
        rest = 0.0f;
        height = self->mHeight;
    } else {
        f32 feet;

        height = self->x38_[0];
        feet = height + self->x38_[1];
        y = feet + self->mStep.y;
        self->mPosition.y = feet;
        rest = self->mHeight - height;
    }
    ground = self->mGround;
    stood = was & 1;
again:
    bits = fn_7F106A30(self->mMap, &self->mPosition, self->xc0_, self->xb4_);
    if (bits != 0) {
        fn_7F106FC0(found);
        if (self->mFloor != NULL) {
            fn_7F106DDC(self->mFloor, self->mGroundKinds);
        }
    }
    below = bits & 1;
    if (!below) {
        found[0] = kNoGround;
    }
    above = bits & 2;
    if (!above) {
        found[1] = kNothingAbove;
    }
    /* it fell through a gap: is there ground a millimeter beside it? */
    if (!GameStatus(0x10000000) && moved == 0 && stood && (!below || (below && AbsF(ground - found[0]) > 2000.0f))) {
        side = 0;
        for (;;) {
            Vec4 a, b;
            f32 foundA[2], foundB[2];

            if (side == 0) {
                a = self->mPosition;
                a.x += 1.0f;
                b = self->mPosition;
                b.x -= 1.0f;
            } else {
                a = self->mPosition;
                a.z += 1.0f;
                b = self->mPosition;
                b.z -= 1.0f;
            }
            if (fn_7F106A30(self->mMap, &a, self->xc0_, self->xb4_) & 1) {
                fn_7F106FC0(foundA);
            } else {
                foundA[0] = kNoGround;
            }
            if (fn_7F106A30(self->mMap, &b, self->xc0_, self->xb4_) & 1) {
                fn_7F106FC0(foundB);
            } else {
                foundB[0] = kNoGround;
            }
            if (AbsF(foundA[0] - foundB[0]) < 10.0f && foundA[0] - found[0] > 100.0f) {
                self->mPosition = a;
                if (side == 0) {
                    moved = 1;
                } else {
                    moved = 2;
                }
                goto again;
            }
            if (side != 0) {
                break;
            }
            side = 1;
        }
    }
    if (moved != 0) {
        if (moved == 1) {
            self->mPosition.x -= 1.0f;
        } else {
            self->mPosition.z -= 1.0f;
        }
    }
    self->mFound = bits;
    if (below && y < height + found[0]) {
        y = height + found[0];
        self->mOnGround = 1;
    } else if (above && y > found[1] - height) {
        y = found[1] - height;
        self->mOnGround = 2;
    }
    self->mGround = found[0];
    self->mAbove = found[1];
    self->mPosition.y = y + rest;
}

/* Walls push it away. */
static void ControlPush(Control* self, s32 isStronger) {
    Vec4 push = {0.0f, 0.0f, 0.0f, 0.0f};
    s32 count = fn_7F1081A8(self->mMap, &self->mPosition, self->x42_, self->xc0_, self->x9c_, self->x40_);

    if (count > 0) {
        fn_7F1086D8(self->mToWalls);
        fn_7F108724(self->mWallKinds);
        if (self->mWalls != NULL) {
            fn_7F108634(self->mWalls, self->mWallFlags);
            count = WallsApart(count, &self->mPosition, (Vec4*)self->mWalls, self->mToWalls, (s8*)self->mWallKinds);
            if (self->mMode & kHidesWalls) {
                count = WallsInSight(self, self->mWalls, self->mToWalls, self->mWallFlags, self->mWallKinds, count);
            }
        }
        self->mWallCount = count;
        WallsPush(&push, count, self->mToWalls, self->x40_);
    }
    if (self->mFlags & kProbesUp) {
        ControlPushAbove(&push, self);
        self->mFlags &= ~kProbesUp;
    }
    if (isStronger) {
        push.x *= 3.0f;
        push.z *= 3.0f;
    }
    self->mPosition.x += push.x;
    self->mPosition.z += push.z;
}

/* A wall in its way: the step ends in front of it. */
static void ControlStop(Control* self) {
    Vec4 to;

    self->mMode &= ~(kRanIntoWall | kRanIntoOther);
    PSVEC4Add(self, &self->mStep, &to);
    if (self->mFlags & kLooksLevel && AbsF(self->mStep.y) < self->mHeight / 2) {
        to.y = self->mPosition.y;
    }
    if (fn_7F10B744(self->mMap, &self->mPosition, &to, self->xc0_, self->x9c_, self->xb4_)) {
        f32 back, length, left;

        self->mWallCount = 1;
        if (fn_7F10B7E4() == 1) {
            self->mMode |= kRanIntoWall;
        } else {
            self->mMode |= kRanIntoOther;
        }
        if (self->mFloor != NULL) {
            fn_7F10B784(self->mFloor, self->mGroundKinds);
        }
        fn_7F10B7A4(self->mToWalls);
        length = VecLength(self->mToWalls);
        left = length - self->x40_ / 2;
        if (left < 0.0f) {
            back = -left;
            if (AbsF(self->mStep.x) < 0.01f && AbsF(self->mStep.y) < 0.01f && AbsF(self->mStep.z) < 0.01f) {
                to = lbl_7F493220;
            } else {
                VecSetLength(&self->mStep, &to, length, back);
                PSVEC4Subtract(&lbl_7F493220, &to, &to);
            }
        } else {
            VecSetLength(self->mToWalls, &to, length, left);
        }
        self->mStep = to;
    }
}

void fn_7F023E10(Control* self) {
    if (self->mName > kOwnNames) {
        ControlRemove(self);
    }
    if (self->mWalls != NULL) {
        ControlFreeWalls(self);
    }
}

void fn_7F023E5C(Control* self, Body* body) {
    self->mBody = body;
}

static void ControlFreeWalls(Control* self) {
    GV_FreeMemory(self->mWalls);
    self->mWalls = NULL;
    self->mStopWall = NULL;
    self->mFloor = NULL;
    self->mCeiling = NULL;
}

void fn_7F023EA8(Control* self) {
    s32 zone = 0;

    self->mMap = fn_7F103FC0(0, &self->mPosition, &zone);
    self->mPlace = PlaceMake(MapNumber(self->mMap), zone, zone);
    ControlSetGround(self, self->mMap);
    MapSetCurrent(self->mMapBit);
}

void ControlPlace(Control* self, const Vec4* position, const Angles* rotation) {
    self->mPosition = *position;
    self->mRotation = *rotation;
    self->mTurn = *rotation;
    fn_7F023EA8(self);
}

void fn_7F023F7C(Control* self, s32 height, s32 x40, s32 x42) {
    self->mHeight = height;
    self->x40_ = x40;
    self->x42_ = x42;
}

void fn_7F023FB4(Control* self, f32 x38, f32 x3c) {
    self->x38_[0] = x38;
    self->x38_[1] = x3c;
}

void fn_7F023FC0(Control* self, s32 x9c, s32 xb4) {
    self->x9c_ = x9c;
    self->xb4_ = xb4;
}

void fn_7F023FCC(Control* self) {
    self->mFlags &= ~(kNoPassing | kNoPlace);
}

void fn_7F023FDC(Control* self) {
    self->mFlags &= ~kNoPlace;
}

void fn_7F023FEC(Control* self) {
    if (self->mName != 0) {
        self->mFlags &= ~kNoBoxes;
        BoxWatchInit(BOXES(self), self->mName, &self->mPosition, &self->mRotation);
    }
}

void fn_7F024034(Control* self) {
    if (self->mName != 0) {
        self->mFlags &= ~kNoMessages;
    }
}

void fn_7F024050(Control* self) {
    BOXES(self)->mFlags &= ~kWatchNotOnce;
}

void fn_7F024060(Control* self, s32 mode) {
    self->mMode = mode;
}

void fn_7F024068(Control* self, f32 f1, f32 f2) {
}

void fn_7F02406C(Control* self) {
    self->mFlags &= ~0x40;
}

void fn_7F02407C(Control* self, f32 up) {
    self->mFlags |= kProbesUp;
    self->mProbeUp = up;
}

void ControlSetPosition(Control* self, const Vec4* position) {
    self->mPosition = *position;
    if (AbsF(self->x38_[0] - kNoHeight) > 0.1f) {
        self->x38_[1] = position->y - self->mHeight;
        if (!(self->mFlags & kKeepsHeight)) {
            Vec4 at;
            s32 found;

            at.x = self->mPosition.x;
            at.z = self->mPosition.z;
            at.y = self->x38_[1] + self->x38_[0];
            found = fn_7F106A30(self->mMap, &at, self->xc0_, self->xb4_);
            if (found != 0) {
                fn_7F106FC0(&self->mGround);
                fn_7F106DDC(self->mFloor, self->mGroundKinds);
            }
            if (!(found & 1)) {
                self->mGround = kNoGround;
            }
            if (!(found & 2)) {
                self->mAbove = kNothingAbove;
            }
            self->mFound = found;
        }
    }
}

void fn_7F024198(Control* self, const Vec4* at, s32 map) {
    s32 number;
    s32 zone = -1;

    if (map == 0) {
        fn_7F103FE4(at, &number, &zone);
        map = MapBitAgain(number);
    }
    ControlSetGround(self, map);
    self->mPlace = fn_7F1025F8(map, at, zone);
    ControlSetPosition(self, at);
}

s32 ControlInBoxes(Control* self, const u32* names, u32 count, s32 isWhole) {
    u32 mask = ~0;
    s32 found;
    u32* name;
    u32 one, i;
    s32 n;

    if (!isWhole) {
        mask = 0xFFFFFF;
    }
    n = BOXES(self)->mCount;
    name = BOXES(self)->mNames;
    found = 0;
    while (--n >= 0) {
        one = *name & mask;
        for (i = 0; i < count; i++) {
            if (one == (names[i] & mask)) {
                found |= 1 << i;
            }
        }
        name++;
    }
    return found;
}

s32 ControlIsNowhere(const Control* self) {
    f32 y = self->mPosition.y;

    if (y <= kNoGround || y >= kNothingAbove) {
        return 1;
    }
    return 0;
}

void ControlAwaitMotion(Control* self) {
    self->mFlags |= kNewMotion;
    self->mMotion = self->mBody->mMotion->mLayers->mNumber;
}

void fn_7F0242F4(Control* self, char* position, char* rotation) {
    if (position != NULL) {
        ScriptFloats3(position, &self->mPosition.x);
    }
    if (rotation != NULL) {
        ScriptShorts(rotation, &self->mRotation.x);
    }
    self->mTurn = self->mRotation;
}

s32 fn_7F024358(s32 bit) {
    s32 number = MapNumber(bit);

    MapBit(number);
    return number;
}
