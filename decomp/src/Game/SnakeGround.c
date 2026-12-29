#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/MapBoxes.h"
#include "Game/MerylAlly.h"
#include "Game/QuickChange.h"
#include "Game/ScriptPlace.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* Snake's actor, a part of its file: the walls and floors around him, how he lies on them, and how he looks round in the first person.
 * The parts before and after this one are other units. */

#define PI 3.1415937f
#define ABS(x) ((x) < 0.0f ? -(x) : (x))

enum { kBones = 21, kLift = 22, kLift2 = 23 };      /* of SnakeActor.mTurns */
enum { kReachFront = 1, kReachBack = 2, kReachNoRoom = 4, kReachUneven = 0xF0 };

extern u32 lbl_7F485DC8[3];         /* boxes: names */
extern Vec4 lbl_7F485DD4[3];        /* where he leans to: right, left, up */
extern s32 lbl_80556DF0;            /* how many of the map's boxes hurt him (a guess) */
extern s32 lbl_80580A20;            /* how he moves (a guess) */


f32 fn_7F29594C(Vec4* at, s32 yaw, Vec4* min, Vec4* max, Vec4* to) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    Angles angles;
    f32 x, z;
    f32 length;

    angles.x = angles.z = 0;
    angles.y = yaw;
    TransformMake(at, &angles);
    TransformDirections(&way, &way, 1);
    x = z = -1.0f;
    if (way.x != 0.0f) {
        f32 low = (min->x - at->x) / way.x;
        f32 high = (max->x - at->x) / way.x;

        if (low * high >= 0.0f) {
            x = fn_7F030A40(low) > fn_7F030A40(high) ? fn_7F030A40(low) : fn_7F030A40(high);
        } else if (low < 0.0f) {
            x = high;
        } else {
            x = low;
        }
    }
    if (way.z != 0.0f) {
        f32 low = (min->z - at->z) / way.z;
        f32 high = (max->z - at->z) / way.z;

        if (low * high >= 0.0f) {
            z = fn_7F030A40(low) > fn_7F030A40(high) ? fn_7F030A40(low) : fn_7F030A40(high);
        } else if (low < 0.0f) {
            z = high;
        } else {
            z = low;
        }
    }
    if (x < 0.0f) {
        length = way.z = z * way.z;
        if (length < 0.0f) {
            length = -length;
        }
    } else if (z < 0.0f) {
        length = way.x = x * way.x;
        if (length < 0.0f) {
            length = -length;
        }
    } else if (x < z) {
        way.x = x * way.x;
        way.z = x * way.z;
        length = VecLength(&way);
    } else {
        way.x = z * way.x;
        way.z = z * way.z;
        length = VecLength(&way);
    }
    if (to != NULL) {
        to->x = way.x;
        to->z = way.z;
        to->y = 0.0f;
    }
    return length;
}

f32 fn_7F295BFC(SnakeActor* self, s32 way, Vec4* to) {
    Vec4 at;
    FacedBox* box = lbl_80580B64->mFacedBox;

    if (box == NULL) {
        return 1.0f;
    }
    at.x = self->mControl.mPosition.x;
    at.z = self->mControl.mPosition.z;
    at.y = self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
    return fn_7F29594C(&at, way == 0 ? self->mControl.mRotation.y - 0x400 : self->mControl.mRotation.y + 0x400, &box->mMin, &box->mMax, to);
}

s32 fn_7F295C88(SnakeActor* self, s32 way, f32 length) {
    return fn_7F295CC8(self, way, length, self->xf40_ == 0 ? 1248.0f : 748.0f);
}

s32 fn_7F295CC8(SnakeActor* self, s32 way, f32 length, f32 height) {
    Vec4 at = self->mControl.mPosition;
    Vec4 from;
    Angles angles = self->mControl.mRotation;
    s32 kinds;
    s32 mask;

    if (lbl_80580B64->mLeanWall != NULL) {
        angles.y = lbl_80580B64->mLeanYaw + 0x800;
    }
    at.y = self->mControl.mGround + height;
    from.y = from.z = 0.0f;
    if (way == 0) {
        from.x = -(10.0f + length);
    } else {
        from.x = 10.0f + length;
    }
    if (self->mControl.mGroundKinds[0] & 2) {
        kinds = 0xC;
        mask = 0x100410;
    } else {
        kinds = 0xF;
        mask = 0x100410;
        if (self->mControl.mGroundKinds[0] & 0x8000) {
            mask &= ~0x400;
        }
    }
    return SnakeFindWall(self->mControl.mMap, &at, &from, &angles, kinds, mask, 0x10, -500.0f);
}

s32 fn_7F295DD0(SnakeActor* self, s32 way) {
    Vec4 at;
    Vec4 side;
    Vec4 to;

    side.y = side.z = 0.0f;
    if (way == 0) {
        side.x = -750.0f;
    } else {
        side.x = 750.0f;
    }
    at = self->mControl.mPosition;
    at.y = self->mControl.mGround + lbl_7F485D54[0];
    TransformMake(&at, &self->mControl.mRotation);
    TransformPoints(&side, &to, 1);
    return fn_7F10B744(self->mControl.mMap, &at, &to, 0xC, 0x10, 0x10);
}

void fn_7F295E98(SnakeActor* self, Vec4* way, s32 side, f32 length) {
    Vec4 step;

    if (!SnakeSharedHas(0x40000000000LL)) {
        self->xb20_.w = 0.0f;
        return;
    }
    if (SnakeSharedHas(0x10)) {
        VecSetLength(way, &self->xb20_, length, 600.0f + length);
        step.x = step.y = 0.0f;
        if (side == 0) {
            if (SnakeSharedHas(0x2000000000LL)) {
                step.z = -230.0f;
            } else {
                step.z = -330.0f;
            }
        } else {
            step.z = 450.0f;
        }
    } else {
        VecSetLength(way, &self->xb20_, length, 550.0f + length);
        step.x = step.y = 0.0f;
        if (side == 0) {
            step.z = 350.0f;
        } else {
            step.z = 630.0f;
        }
    }
    PSVEC4Add(&self->xb20_, &self->mControl.mPosition, &self->xb20_);
    TransformMake(&lbl_7F493220, &self->mControl.mRotation);
    TransformDirections(&step, &step, 1);
    PSVEC4Add(&self->xb20_, &step, &self->xb20_);
    self->xb20_.w = 1.0f;
}

s32 fn_7F296054(SnakeActor* self) {
    ControlWall* wall = lbl_80580B64->mLeanWall;
    f32 top;
    f32 part;
    f32 height;

    if (wall == NULL) {
        return 1;
    }
    top = 1248.0f + self->mControl.mGround;
    /* as high all along; mNormalX and mNormalZ are its heights */
    if (AbsF(wall->y0 - wall->y1) < 0.1f && AbsF(lbl_80580B64->mLeanWall->mNormalX - lbl_80580B64->mLeanWall->mNormalZ) < 0.1f) {
        return lbl_80580B64->mLeanWall->y0 + lbl_80580B64->mLeanWall->mNormalX < top ? 1 : 0;
    }
    if (AbsF(lbl_80580B64->mLeanWall->x1 - lbl_80580B64->mLeanWall->x0) < 0.1f) {
        part = (self->mControl.mPosition.z - lbl_80580B64->mLeanWall->z0) / (lbl_80580B64->mLeanWall->z1 - lbl_80580B64->mLeanWall->z0);
    } else {
        part = (self->mControl.mPosition.x - lbl_80580B64->mLeanWall->x0) / (lbl_80580B64->mLeanWall->x1 - lbl_80580B64->mLeanWall->x0);
    }
    height = part * (lbl_80580B64->mLeanWall->mNormalZ - lbl_80580B64->mLeanWall->mNormalX) + lbl_80580B64->mLeanWall->mNormalX;
    part = part * (lbl_80580B64->mLeanWall->y1 - lbl_80580B64->mLeanWall->y0) + lbl_80580B64->mLeanWall->y0;
    return part + height < top ? 1 : 0;
}

s32 SnakeInMapBox(SnakeActor* self, u32 name) {
    u32* names = self->mBoxes;
    s32 count = self->mBoxCount;

    name &= 0xFFFFFF;
    while (--count >= 0) {
        if ((*names & 0xFFFFFF) == name) {
            return *names;
        }
        names++;
    }
    return 0;
}

void fn_7F296240(SnakeActor* self) {
    GroundCell* cell;
    NamedBox* box;
    s32 bits;
    u32* names;
    s32 count;
    u32 map;

    lbl_80556DF0 = 0;
    bits = ControlInBoxes(&self->mControl, lbl_7F485DC8, 3, 0);
    if (bits & 1) {
        lbl_80556DF0++;
    }
    if (bits & 2) {
        SnakeSharedSet(0x8000000000LL);
    }
    if (bits & 4) {
        fn_7F07AA5C(0, 0x8000000000004000ULL);
    }
    count = self->mBoxCount;
    map = self->mControl.mMap;
    names = self->mBoxes;
    while (--count >= 0) {
        if (MapBoxFind(map, *names, &cell, &box)) {
            lbl_80556DF0 += box->mFlags >> 4 & 0xF;
        }
        names++;
    }
    if (lbl_80556DF0 > 0) {
        SnakeSharedSet(0x4000000000LL);
    }
}

s32 fn_7F296350(SnakeActor* self) {
    s32 isLow;
    f32 a, b;

    if (lbl_80580B64->mMotions[2] == 0x173) {
        return 0;
    }
    if (SnakeWeaponFlags(self) & 0x8000000) {
        b = a = 750.0f;
    } else {
        a = 950.0f;
        b = 750.0f;
    }
    isLow = SnakeFindWallAhead(self, 1, 0x10, 0x10, 0, 0xF, a, b);
    if (!SnakeSharedHas(3) && fn_7F2958C0(self, 0, 0.0f, 750.0f)) {
        SnakeOwnSet(0x800000);
    }
    return isLow;
}

void fn_7F296440(SnakeActor* self, s32 kind) {
    if (self->xf40_ != 0 || lbl_80580B64->mMotions[2] == 0x173) {
        SnakeSetHighMotion(self, -1, 6, 0x1FFE);
    } else if (kind == 1) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[2], 0, 6);
    } else if (kind != 3 || self->mUpperAct == NULL) {
        if (self->mHighMotion != lbl_80580B64->mMotions[6] && self->mHighMotion != lbl_80580B64->mMoreMotions[2]) {
            if (self->mAct == SnakeStandAct) {
                SnakeChangeHighMotion(self, lbl_80580B64->mMotions[2], 6, 0x1FFE);
            } else {
                SnakeChangeHighMotion(self, lbl_80580B64->mMotions[6], 6, 0x1FFE);
            }
        }
    }
}

void fn_7F296518(SnakeActor* self) {
    if (self->mHighMotion == lbl_80580B64->mMotions[2] || self->mHighMotion == lbl_80580B64->mMotions[6]) {
        SnakeSetHighMotion(self, -1, 6, 0x1FFE);
    }
}

void SnakeAskTriggers(SnakeActor* self) {
    SnakeTrigger* trigger;

    trigger = &lbl_80580AD4;    /* only the head: its own function isn't asked */
    while ((trigger = trigger->mNext) != NULL) {
        if (trigger->mAsk(self)) {
            break;
        }
    }
}

void fn_7F2965CC(SnakeActor* self) {
    if (SnakeSharedHas(0x40)) {
        WeaponKindsBar(0x60);
        ItemKindsBar(0x2C);
        if (self->mWeapon != 13) {
            WeaponBar(13);
        }
    }
    if (SnakeSharedHas(0x22)) {
        if (!SnakeSharedHas(0x400)) {
            WeaponBar(7);
            ItemKindsBar(8);
        }
        if (!SnakeHasRoomAbove(self, 2000.0f)) {
            if (self->mWeapon == 13) {
                SnakeOwnSet(0x100);
                SnakeSharedSet(0x2000000);
            } else {
                WeaponBar(13);
            }
        }
    }
    if (SnakeSharedHas(2)) {
        if (self->mWeapon != 13) {
            WeaponBar(13);
        }
        WeaponBar(4);
        WeaponBar(19);
    }
    if (SnakeSharedHas(0x4000)) {
        WeaponKindsBar(0x60);
    }
    if (SnakeSharedHas(0x8000000000000LL)) {
        ItemBar(16);
        ItemBar(22);
        ItemBar(23);
        ItemBar(26);
        ItemAllow(self->mItem);
    }
}

void ItemAllow(s32 item) {
    gItemsBarred &= ~(1ULL << item);
}

void ItemBar(s32 item) {
    gItemsBarred |= 1ULL << item;
}

void WeaponBar(s32 weapon) {
    gWeaponsBarred |= 1ULL << weapon;
}

void ItemKindsBar(s32 flags) {
    gItemFlagsBarred |= flags;
}

void WeaponKindsBar(s32 flags) {
    gWeaponFlagsBarred |= flags;
}

void SnakeQuickReload(SnakeActor* self) {
    s32 rounds;

    if (!SnakeSharedHas(1) || SnakeOwnHas(0x80000000000LL) || self->mUpperAct != NULL) {
        self->xfd8_ = 0;
        return;
    }
    if (!(gWeaponFlags[self->mWeapon] & 0x1000)) {
        self->xfd8_ = 0;
        return;
    }
    rounds = lbl_80580938;
    if (rounds < lbl_80580934 && (self->mPad->mPressed & kPadR2)) {
        if (gFrames - self->xfd8_ < 12) {
            MagazineFill(self->mWeapon, 0);
            if (lbl_80580938 > rounds) {
                SoundPlay(0x20, 0x3F, 0x14);
            }
        }
        self->xfd8_ = gFrames;
    }
}

void fn_7F2969B0(SnakeActor* self) {
    ControlWall wall;
    Vec4 at;
    Vec4 way = {0.0f, 0.0f, -300.0f, 0.0f};
    Angles angles;
    f32 length;
    s32 rounded;

    angles = (Angles){0, lbl_80580B64->mLeanYaw + 0x800, 0, 0};
    length = 10000000.0f;
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
    TransformMake(&at, &angles);
    TransformPoints(&way, &way, 1);
    if (fn_7F10B744(self->mControl.mMap, &at, &way, 0x4C, 4, 0)) {
        fn_7F10B784(&wall, NULL);
        if (!(wall.mFlags & 0x1000000) || !(wall.mFlags & 0x10)) {
            fn_7F10B7A4(&way);
            length = VecLength(&way);
        }
    }
    rounded = ((s32)length + 5) / 10 * 10;
    if (length < 249.0f) {
        self->xf44_ = 498 - rounded;
    } else {
        self->xf44_ = 249;
    }
}

void SnakeSetMotionByPose(SnakeActor* self, s32 stand, s32 squat, s32 lie) {
    switch (self->xf40_) {
        case 0:
            SnakeSetMotion(self, stand, 0, 6);
            if (self->mHighMotion >= 0) {
                SnakeSetHighMotion(self, -1, 6, 0x1FFE);
            }
            break;
        case 2:
        case 3:
            SnakeSetMotion(self, lie, 0, 6);
            if (self->mHighMotion >= 0) {
                SnakeSetHighMotion(self, -1, 6, 0x1FFE);
            }
            break;
        case 1:
            if (squat >= 0) {
                SnakeSetMotion(self, squat, 0, 6);
                if (self->mHighMotion >= 0) {
                    SnakeSetHighMotion(self, -1, 6, 0x1FFE);
                }
            } else {
                SnakeSetMotion(self, SnakePoseMotion(1), 0, 6);
                if (self->mHighMotion != stand) {
                    SnakeSetHighMotion(self, stand, 6, 0x1FFE);
                }
            }
            break;
    }
}

s32 TargetIsAhead(Vec4* at, s32 yaw, s32 angle, s32 kinds, f32 range) {
    AimTarget* target;
    Vec4 place;

    if (kinds == 0) {
        kinds = 2;
    }
    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if ((target->mFlags & kinds) && !(target->mFlags & 8)) {
            MatrixGetPlace(target->mMatrix, &place);
            if (AngleBetween(yaw, YawTo(at, &place)) < angle && VecDistance(&place, at) < range) {
                return 1;
            }
        }
    }
    return 0;
}

s32 fn_7F296D0C(SnakeActor* self) {
    return SnakeStatus(0, 0x8000000000020000ULL) != 0;
}

void fn_7F296D54(SnakeActor* self, f32 height) {
    fn_7F29800C(self, height);
}

void fn_7F296D74(SnakeActor* self, f32 height, f32 least) {
    fn_7F297DBC(self, height, least);
}

/* x isn't looked at: the mask was right for the PlayStation 2, where w was up there. */
s32 AnglesAreZero(Angles* angles) {
    return (*(u64*)angles & 0xFFFFFFFFFFFFLL) ? 0 : 1;
}

void fn_7F296DD4(SnakeActor* self) {
    Motion* motion = self->mBody.mMotion;
    Angles* turns = self->mTurns;
    s32 i;
    s32 bones = motion->mTurnedBones;
    s32 left = 0;

    MemClear(self->mTurnGoals, sizeof(self->mTurnGoals));
    for (i = 0; i < kBones; i++) {
        if ((bones & 1) && !AnglesAreZero(&turns[i])) {
            left |= 1 << i;
        }
        bones >>= 1;
    }
    motion->mTurnedBones = left;
}

void fn_7F296E58(SnakeActor* self) {
    Vec4 turn;
    Motion* motion = self->mBody.mMotion;
    Angles* turns = self->mTurns;
    Angles* goals = self->mTurnGoals;
    s32 i;
    s32 bones = motion->mTurnedBones;
    Object* object;

    for (i = 0; i < kBones; i++) {
        if (bones & 1) {
            if (SnakeOwnHas2(0x4000) && i >= 13) {
                EaseAnglesBy8(&turns[i], &goals[i], 3);
            } else {
                EaseAnglesBy4(&turns[i], &goals[i], 3);
            }
            if (turns[i].y != 0) {
                AnglesToTurn(&turns[i], &turn);
            } else {
                AnglesToTurnPitch(&turns[i], &turn);
            }
            motion->mTurns[i] = turn;
        }
        bones >>= 1;
    }
    object = self->mBody.mObject;
    turns[kLift].y = EaseBy8(turns[kLift].y, goals[kLift].y);
    turns[kLift2].y = EaseBy8(turns[kLift2].y, goals[kLift2].y);
    if (turns[kLift].y != 0 || turns[kLift2].y != 0) {
        f32 lift = turns[kLift].y + turns[kLift2].y;

        object->mMatrix.mRow[3].y += lift;
        for (i = 0; i < kBones; i++) {
            object->mParts[i].mMatrix.mRow[3].y += lift;
        }
    }
    SnakeOwnClear2(0x4000);
}

void fn_7F296FF4(SnakeActor* self, Vec4* by) {
    Object* object = self->mBody.mObject;
    s32 i;

    object->mMatrix.mRow[3].x += by->x;
    object->mMatrix.mRow[3].z += by->z;
    for (i = 0; i < kBones; i++) {
        object->mParts[i].mMatrix.mRow[3].x += by->x;
        object->mParts[i].mMatrix.mRow[3].z += by->z;
    }
}

void fn_7F297054(SnakeActor* self, Control* from, Vec4* to) {
    Vec4 by;

    PSVEC4Subtract(to, &from->mPosition, &by);
    fn_7F296FF4(self, &by);
}

void fn_7F297094(SnakeActor* self, Vec4* by) {
    Object* object;
    s32 i;

    fn_7F296FF4(self, by);
    object = self->mBody.mObject;
    object->mMatrix.mRow[3].y += by->y;
    for (i = 0; i < kBones; i++) {
        object->mParts[i].mMatrix.mRow[3].y += by->y;
    }
}

void fn_7F297100(SnakeActor* self, Angles* angles, s32 bone) {
    self->mTurnGoals[bone] = *angles;
    self->mBody.mMotion->mTurnedBones |= 1 << bone;
}

void fn_7F297134(SnakeActor* self, s32 height) {
    self->mTurnGoals[kLift].y = height;
}

f32 fn_7F29713C(ControlWall* floor, f32 height) {
    f32 highest = floor->y0;

    if (highest < floor->y1) {
        highest = floor->y1;
    }
    if (highest < floor->y2) {
        highest = floor->y2;
    }
    if (highest < floor->y3) {
        highest = floor->y3;
    }
    height = highest - height;
    if (height < 250.0f) {
        return height;
    }
    return 250.0f;
}

s32 fn_7F29718C(SnakeActor* self) {
    return !(self->mControl.mGroundKinds[0] & 0x8000) ? 1 : fn_7F29713C(self->mControl.mFloor, self->mControl.mGround) < 250.0f;
}

s32 fn_7F2971E0(SnakeActor* self, s32 yaw, f32 length) {
    Vec4 at;
    Vec4 way;
    Angles angles;
    f32 height;
    s32 slope;

    if (self->mControl.mFloor == NULL || (self->xf48_ & 2)) {
        return 0;
    }
    angles.x = 0;
    angles.y = yaw;
    angles.z = 0;
    TransformMake(&self->mControl.mPosition, &angles);
    at.x = at.y = 0.0f;
    at.z = length;
    TransformPoints(&at, &at, 1);
    fn_7F1070C0(&height, &at, self->mControl.mFloor);
    way.x = height - self->mControl.mGround;
    way.z = length;
    slope = VecYaw(&way);
    slope = -slope;
    if (slope < -0x800) {
        slope += 0x1000;
    }
    return slope;
}

s32 fn_7F2972BC(SnakeActor* self, Angles* angles, f32 right, f32 left, f32 height) {
    Vec4 at;
    Vec4 place;
    Vec4 way;
    Angles turn;
    f32 length;
    s32 found = 0;

    at = self->mControl.mPosition;
    at.y = self->mControl.x38_[1] + height;
    turn.x = turn.z = 0;
    turn.y = (angles->y + 0x400) & 0xFFF;
    if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &turn, 0xC, 0x10, 0, right)) {
        fn_7F10B7A4(&way);
        fn_7F10B7C4(&place);
        length = VecLength(&way);
        self->mSideLengths[1] = length;
        if (length < right) {
            found |= 1;
            VecSetLength(&way, &way, 0.0f, 1.0f + right);
            PSVEC4Subtract(&place, &way, &place);
            PSVEC4Subtract(&place, &at, &self->mSidePushes[1]);
            self->mSidePushes[1].y = 0.0f;
        }
    }
    turn.y = (angles->y - 0x400) & 0xFFF;
    if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &turn, 0xC, 0x10, 0, left)) {
        fn_7F10B7A4(&way);
        fn_7F10B7C4(&place);
        length = VecLength(&way);
        self->mSideLengths[0] = length;
        if (length < left) {
            found |= 2;
            VecSetLength(&way, &way, 0.0f, 1.0f + left);
            PSVEC4Subtract(&place, &way, &place);
            PSVEC4Subtract(&place, &at, &self->mSidePushes[0]);
            self->mSidePushes[0].y = 0.0f;
        }
    }
    return found;
}

s32 fn_7F2974BC(SnakeActor* self, s32 yaw, f32 most, f32 front, f32 back, f32 height) {
    Vec4 toWall;
    Vec4 at;
    Vec4 place;
    Vec4 way;
    Angles angles;
    f32 frontLength, backLength;
    s32 found = 0;

    frontLength = backLength = 1.0f + most;
    at = self->mControl.mPosition;
    at.y = self->mControl.x38_[1] + height;
    if (self->mControl.mGroundKinds[0] & 0x8000) {
        at.y += 250.0f;
    }
    angles.z = 0;
    if (yaw < 0) {
        angles.x = self->mControl.mRotation.x + self->mTurns[0].x;
        angles.y = self->mControl.mRotation.y;
    } else {
        angles.x = self->xf40_ == 2 ? (s16)(self->mControl.mRotation.x + self->mTurns[0].x) : (s16)fn_7F2971E0(self, yaw, 500.0f);
        angles.y = yaw;
    }
    way.y = way.x = 0.0f;
    way.z = front;
    TransformMake(&at, &angles);
    TransformPoints(&way, &self->mReach[0], 1);
    if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &angles, 0xC, 0x10, 0x4010, most)) {
        fn_7F10B7A4(&toWall);
        fn_7F10B7C4(&place);
        if (!fn_7F10B744(self->mControl.mMap, &at, &place, 3, 0, 0x4010)) {
            frontLength = self->mReachLengths[0] = VecLength(&toWall);
            if (frontLength < front) {
                found |= kReachFront;
                VecSetLength(&toWall, &toWall, 0.0f, 1.0f + front);
                PSVEC4Subtract(&place, &toWall, &place);
                PSVEC4Subtract(&place, &at, &self->mPushes[0]);
                self->mPushes[0].y = 0.0f;
                self->mReach[0] = place;
            }
        }
    }
    if (self->xf40_ == 2) {
        angles.x += self->mTurns[13].x;
    }
    angles.x = -angles.x;
    angles.y += 0x800;
    way.y = way.x = 0.0f;
    way.z = back;
    TransformMake(&at, &angles);
    TransformPoints(&way, &self->mReach[1], 1);
    if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &angles, 0xC, 0x10, 0x4010, most)) {
        fn_7F10B7A4(&toWall);
        fn_7F10B7C4(&place);
        if (!fn_7F10B744(self->mControl.mMap, &at, &place, 3, 0, 0x4010)) {
            backLength = self->mReachLengths[1] = VecLength(&toWall);
            if (backLength < back) {
                found |= kReachBack;
                VecSetLength(&toWall, &toWall, 0.0f, 1.0f + back);
                PSVEC4Subtract(&place, &toWall, &place);
                PSVEC4Subtract(&place, &at, &self->mPushes[1]);
                self->mPushes[1].y = 0.0f;
                self->mReach[1] = place;
            }
        }
    }
    if (frontLength + backLength < most) {
        found |= kReachNoRoom;
    }
    return found;
}

s32 fn_7F29789C(SnakeActor* self, Vec4* front, Vec4* back) {
    ControlWall floors[2];
    Vec4 frontAt;
    Vec4 backAt;
    Vec4 at;
    f32 heights[2];
    s32 kinds[2];
    s32 frontKinds, backKinds, found = 0;
    f32 ground;
    f32 frontY, backY;
    f32 frontStep, backStep;

    at = self->mControl.mPosition;
    at.y += self->mTurns[kLift].y + self->mTurns[kLift2].y;
    frontAt = *front;
    if (fn_7F10B744(self->mControl.mMap, &at, &frontAt, 0xF, 0x10, 0x4010)) {
        fn_7F10B7C4(&frontAt);
    }
    backAt = *back;
    if (fn_7F10B744(self->mControl.mMap, &at, &backAt, 0xF, 0x10, 0x4010)) {
        fn_7F10B7C4(&backAt);
    }
    ground = self->mControl.mGround;
    frontKinds = 0;
    heights[0] = -1000000.0f;
    if (fn_7F106A30(gShownGrounds, &frontAt, 0xF, 0x4010) & 1) {
        fn_7F106FC0(heights);
        fn_7F106DDC(floors, kinds);
        frontKinds = kinds[0];
    }
    frontY = heights[0];
    backKinds = 0;
    heights[0] = -1000000.0f;
    if (fn_7F106A30(gShownGrounds, &backAt, 0xF, 0x4010) & 1) {
        fn_7F106FC0(heights);
        fn_7F106DDC(floors, kinds);
        backKinds = kinds[0];
    }
    backY = heights[0];
    frontStep = ground - frontY;
    if (AbsF(frontStep) > 2000.0f) {
        found |= 0x10;
    }
    backStep = ground - backY;
    if (AbsF(backStep) > 2000.0f) {
        found |= 0x20;
    }
    if (frontStep > 100.0f && backStep > 100.0f && !((frontKinds | backKinds) & 0x8000)) {
        found |= 0x40;
    }
    if (frontStep < -100.0f && backStep < -100.0f && !((frontKinds | backKinds) & 0x8000)) {
        found |= 0x80;
    }
    return found;
}

s32 fn_7F297B24(SnakeActor* self, Angles* angles, f32 length) {
    f32 front, back;
    f32 most;
    s32 found;

    if (self->xf40_ == 2) {
        SnakeReach(self, &front, &back);
        front += 50.0f;
        back += 50.0f;
        most = front + back;
        if (most < length) {
            most = length;
        }
    } else {
        front = 900.0f;
        back = 1100.0f;
        most = length;
    }
    found = fn_7F2974BC(self, angles->y & 0xFFF, most, front, back, 248.0f);
    if (found == 0) {
        found = fn_7F29789C(self, &self->mReach[0], &self->mReach[1]);
    }
    return found;
}

s32 fn_7F297C04(SnakeActor* self, Angles* angles) {
    s32 found = fn_7F2974BC(self, angles->y & 0xFFF, 1999.0f, 800.0f, 1100.0f, 248.0f);

    if (found == 0) {
        found |= fn_7F29789C(self, &self->mReach[0], &self->mReach[1]);
    }
    return found;
}

s32 fn_7F297C78(SnakeActor* self) {
    Angles turn;
    Angles angles;
    Angles best;
    s32 yaw;
    s32 isFound;
    s32 way;
    s32 found;

    turn.x = self->mSlope;
    turn.y = self->mControl.mTurn.y;
    turn.z = 0;
    turn.y = turn.y / 0x400 * 0x400 & 0xFFF;
    angles = turn;
    if (fn_7F297B24(self, &angles, 2400.0f) == 0) {
        return angles.y & 0xFFF;
    }
    yaw = turn.y;
    angles.y = yaw + 0x400;
    if (fn_7F297B24(self, &angles, 2400.0f) == 0) {
        return angles.y & 0xFFF;
    }
    isFound = 0;
    for (way = 0x40; way < 0x800; way += 0x40) {
        angles.y = yaw + way;
        found = fn_7F297B24(self, &angles, 2400.0f);
        if ((found & kReachNoRoom) || (found & 3) == 3) {
            continue;
        }
        if (found == 0) {
            return angles.y & 0xFFF;
        }
        best = angles;
        isFound = 1;
    }
    if (isFound) {
        return best.y & 0xFFF;
    }
    return -1;
}

s32 fn_7F297DBC(SnakeActor* self, f32 height, f32 least) {
    f32 front, back;
    f32 most;
    s32 found;

    SnakeReach(self, &front, &back);
    front += 50.0f;
    back += 50.0f;
    most = front + back;
    if (most < least) {
        most = least;
    }
    found = fn_7F2974BC(self, self->mControl.mRotation.y & 0xFFF, most, front, back, height);
    if (found == 0) {
        found |= fn_7F29789C(self, &self->mReach[0], &self->mReach[1]);
    }
    if ((found & kReachNoRoom) || (found & 3) == 3 || (found & kReachUneven)) {
        self->mControl.mTurn.y = self->x522_;
    } else if (found & kReachFront) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mPushes[0]);
    } else if (found & kReachBack) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mPushes[1], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mPushes[1]);
    }
    return found;
}

s32 fn_7F297F08(SnakeActor* self, f32 height, f32 front, f32 back, f32 most) {
    s32 found;

    if (self->mCrawls == 1) {
        f32 swap = front;

        front = back;
        back = swap;
    }
    found = fn_7F2974BC(self, -1, most, front, back, height);
    if (found == 0) {
        found |= fn_7F29789C(self, &self->mReach[0], &self->mReach[1]);
    }
    if ((found & kReachNoRoom) || (found & 3) == 3 || (found & kReachUneven)) {
        self->mControl.mTurn.y = self->x522_;
    } else if (found & kReachFront) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mPushes[0]);
    } else if (found & kReachBack) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mPushes[1], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mPushes[1]);
    }
    return found;
}

void fn_7F29800C(SnakeActor* self, f32 height) {
    ControlWall floors[2];
    Matrix matrix;
    Vec4 at;
    Vec4 to;
    Vec4 bodyWay;
    Vec4 toFront;
    Vec4 toBody;
    Vec4 way;
    Vec4 toWall;
    s32 kinds[2];
    f32 heights[2];
    Angles angles;
    Angles legs;
    f32 front, back;
    u32 map;
    s32 slopes;
    s32 isShort;
    s32 crawls;
    s32 meets, meetsBack;
    f32 ground, lift, reach, frontHeight, backHeight, length;

    bodyWay.x = bodyWay.y = 0.0f;
    bodyWay.z = 650.0f;
    bodyWay.w = 1.0f;
    PSMTX44Identity(&matrix);
    MatrixTurnX(&matrix, &matrix, -1.5707964f);
    PSMTX44Concat(&matrix, &self->mBody.mObject->mParts[0].mMatrix, &matrix);
    MatrixApply(&matrix, &bodyWay, &bodyWay);
    crawls = self->mCrawls;
    map = self->mControl.mMap;
    slopes = 0;
    lift = 0.0f;
    angles = self->mControl.mRotation;
    angles.x = angles.z = 0;
    ground = self->mControl.mGround;
    SnakeReach(self, &front, &back);
    self->mSlope = 0;
    if (front + back > 1200.0f) {
        isShort = 0;
    } else {
        if (!(self->mBody.mHeight < height)) {
            return;
        }
        isShort = 1;
    }
    if (self->mControl.mGroundKinds[0] & 0x8000) {
        slopes = 1;
        lift = fn_7F29713C(self->mControl.mFloor, ground);
    }
    if (crawls == 1) {
        angles.y += 0x800;
    }
    at = self->mControl.mPosition;
    TransformMake(&at, &angles);
    to.x = to.y = 0.0f;
    to.z = 650.0f;
    TransformPoints(&to, &to, 1);
    PSVEC4Subtract(&to, &at, &toFront);
    PSVEC4Subtract(&bodyWay, &at, &toBody);
    VecNormalize(&toFront, &toFront);
    VecNormalize(&toBody, &toBody);
    length = PSVECDotProduct(&toBody, &toFront);
    PSVEC4Subtract(&to, &at, &way);
    PSVEC4Scale(&way, &way, length);
    PSVEC4Add(&at, &way, &way);
    to = way;
    meets = fn_7F10B744(map, &at, &to, 0xF, 0x10, 0x10);
    if (meets && fn_7F10B7E4() == 1) {
        meets = 0;
        fn_7F10B7A4(&to);
        length = VecLength(&to);
        if (length > 2.0f) {
            VecSetLength(&to, &to, length, length - 2.0f);
        }
        PSVEC4Add(&at, &to, &to);
    }
    if (meets) {
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 2)) {
            goto none;
        }
    } else {
        if (!(fn_7F106A30(gShownGrounds, &to, 0x2F, 0x4010) & 1)) {
            goto none;
        }
    }
    fn_7F106DDC(floors, kinds);
    fn_7F106FC0(heights);
    frontHeight = meets ? heights[1] : heights[0];
    if ((meets ? kinds[1] : kinds[0]) & 0x8000) {
        slopes |= 2;
        frontHeight += fn_7F29713C(meets ? &floors[1] : &floors[0], frontHeight);
        if (!(slopes & 1)) {
            lift = 125.0f;
        }
    }
    to.x = to.y = 0.0f;
    to.z = -850.0f;
    TransformPoints(&to, &to, 1);
    meetsBack = fn_7F10B744(map, &at, &to, 0xF, 0x10, 0x10);
    if (meetsBack && fn_7F10B7E4() == 1) {
        meetsBack = 0;
        fn_7F10B7A4(&to);
        length = VecLength(&to);
        if (length > 2.0f) {
            VecSetLength(&to, &to, length, length - 2.0f);
        }
        PSVEC4Add(&at, &to, &to);
    }
    reach = 850.0f;
    if (meetsBack) {
        fn_7F10B7A4(&toWall);
        if (VecLength(&toWall) < 450.0f) {
            to.x = to.y = 0.0f;
            to.z = -450.0f;
            TransformPoints(&to, &to, 1);
            reach = 450.0f;
        }
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 2)) {
            goto none;
        }
    } else {
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 1)) {
            goto none;
        }
    }
    fn_7F106DDC(floors, kinds);
    fn_7F106FC0(heights);
    backHeight = meetsBack ? heights[1] : heights[0];
    if ((meetsBack ? kinds[1] : kinds[0]) & 0x8000) {
        slopes |= 4;
        backHeight += fn_7F29713C(meetsBack ? &floors[1] : &floors[0], backHeight);
        if (!(slopes & 1)) {
            lift = 125.0f;
        }
    }
    if (slopes) {
        ground += lift;
        fn_7F297134(self, (s32)lift);
    }
    angles = legs = gNoAngles;
    lift = frontHeight - ground;
    if (AbsF(lift) < 1000.0f || ((slopes & 3) && AbsF(lift) < 4000.0f)) {
        angles.x = -(s32)(2048.0f * Atan2F(lift, 650.0f) / PI);
        if (crawls == 1) {
            angles.x = -angles.x;
        }
    }
    fn_7F297100(self, &angles, 0);
    if (!isShort) {
        lift = backHeight - ground;
        if (AbsF(lift) < 1000.0f || ((slopes & 5) && AbsF(lift) < 4000.0f)) {
            legs.x = 2048.0f * Atan2F(lift, reach) / PI;
            if (crawls == 1) {
                legs.x = -legs.x;
            }
            legs.x -= angles.x;
        }
        fn_7F297100(self, &legs, 13);
        fn_7F297100(self, &legs, 17);
    }
    self->mSlope = self->mTurnGoals[0].x;
none:
    return;
}

s32 fn_7F298744(SnakeActor* self) {
    ControlWall floors[2];
    Vec4 at;
    Vec4 to;
    s32 kinds[2];
    f32 heights[2];
    Angles angles;
    s32 slopes;
    u32 map;
    s32 meets;
    f32 height, lift, back, steep;

    self->mSlope = 0;
    map = self->mControl.mMap;
    slopes = 0;
    angles = self->mControl.mRotation;
    lift = 0.0f;
    angles.x = angles.z = 0;
    if (self->mControl.mGroundKinds[0] & 0x8000) {
        slopes = 1;
        lift = fn_7F29713C(self->mControl.mFloor, self->mControl.mGround);
    }
    at = self->mControl.mPosition;
    TransformMake(&at, &angles);
    to.x = to.y = 0.0f;
    to.z = 250.0f;
    TransformPoints(&to, &to, 1);
    meets = fn_7F10B744(map, &at, &to, 0xF, 0x10, 0x4010);
    if (meets) {
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 2)) {
            goto none;
        }
    } else {
        if (!(fn_7F106A30(gShownGrounds, &to, 0x2F, 0x4010) & 1)) {
            goto none;
        }
    }
    fn_7F106DDC(floors, kinds);
    fn_7F106FC0(heights);
    height = meets ? heights[1] : heights[0];
    if ((meets ? kinds[1] : kinds[0]) & 0x8000) {
        return 2;
    }
    to.x = to.y = 0.0f;
    to.z = -250.0f;
    TransformPoints(&to, &to, 1);
    meets = fn_7F10B744(map, &at, &to, 0xF, 0x10, 0x4010);
    if (meets) {
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 2)) {
            goto none;
        }
    } else {
        if (!(fn_7F106A30(gShownGrounds, &to, 0xF, 0x4010) & 1)) {
            goto none;
        }
    }
    fn_7F106DDC(floors, kinds);
    fn_7F106FC0(heights);
    back = meets ? heights[1] : heights[0];
    if ((meets ? kinds[1] : kinds[0]) & 0x8000) {
        return 2;
    }
    height = back - height;
    angles = gNoAngles;
    steep = AbsF(height);
    if (steep > 0.1f && steep < 1000.0f) {
        angles.x = 2048.0f * Atan2F(height, 500.0f) / PI;
    }
    if (slopes) {
        fn_7F297134(self, (s32)lift);
    }
    fn_7F297100(self, &angles, 0);
    self->mSlope = self->mTurns[0].x;
    return 0;
none:
    return 1;
}

void fn_7F298A9C(SnakeActor* self) {
    if (SnakeOwnHas(2)) {
        return;
    }
    if (gState->mFlags & 0x8000) {
        if (self->mPad->mPressed & kPadR1) {
            if (SnakeSharedHas(1)) {
                SnakeEyesOff(self);
                self->mLook.x = self->mSlope;
            } else {
                SnakeEyesOn(self);
            }
        }
        if (SnakeSharedHas(1) && lbl_805577E8 != 0) {
            self->x9c0_ = &self->mBody;
        }
    } else if ((self->mPad->mButtons & kPadR1) && lbl_805577E8 == 0) {
        if (!SnakeSharedHas(1)) {
            SnakeEyesOn(self);
        }
    } else if (SnakeSharedHas(1)) {
        SnakeEyesOff(self);
    }
}

s32 fn_7F298BF8(Vec4* at) {
    f32 range = 1000.0f;
    AimTarget* target;

    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if (!(target->mFlags & kAimTargetOff) || (target->mFlags & 0x10)) {
            if (VecDistance(&target->mMatrix->mRow[3], at) < range) {
                return 1;
            }
        }
    }
    return 0;
}

/* a trigger's way, 0 to 1 in steps of 4 */
void fn_7F298C88(SnakeActor* self, s32 buttons) {
    Vec4 goal;
    Vec4 way;
    Vec4 way2;
    Vec4 to;
    Vec4 at;
    Vec4 at2;
    Vec4 to2;
    Vec4 back;
    Pad* pad;
    s32 kinds = 0xF;
    s32 floors = 0x10;
    s32 meets, meets2;
    s32 pulled;     /* how hard the shoulder button is pressed, in steps */
    f32 length, length2;

    at = self->mEye;
    if (SnakeOwnHas(8)) {
        TransformMake(&at, &self->mLook);
    } else {
        TransformMake(&at, &self->mControl.mTurn);
    }
    if ((SnakeOwnHas(0x8000) || self->xf42_ != 0) && (buttons & 3) != 3) {
        if (self->xf42_ != 0 && SnakeOwnHas(0x8000)) {
            /* nothing: the game asks and doesn't use the answer */
        }
        return;
    }
    buttons &= 3;
    pad = self->mPad;
    if (buttons == 2) {
        way = lbl_7F485DD4[0];
        pulled = pad->mPressures[11] + 1;
        if (pulled > 160) {
            pulled = 160;
        }
        way.x *= (f32)(pulled / 4 * 4) / 160.0f;
        TransformPoints(&way, &goal, 1);
        way.x -= self->mControl.x40_;
        TransformPoints(&way, &to, 1);
    } else if (buttons == 1) {
        way = lbl_7F485DD4[1];
        pulled = pad->mPressures[10] + 1;
        if (pulled > 160) {
            pulled = 160;
        }
        way.x *= (f32)(pulled / 4 * 4) / 160.0f;
        TransformPoints(&way, &goal, 1);
        way.x += self->mControl.x40_;
        TransformPoints(&way, &to, 1);
    } else {
        s32 pressure;

        if (SnakeSharedHas(0x2000000000LL)) {
            lbl_7F485DD4[2].y = 450.0f;
        } else {
            lbl_7F485DD4[2].y = 700.0f;
        }
        way = lbl_7F485DD4[2];
        pressure = pad->mPressures[11];
        if (pressure < pad->mPressures[10]) {
            pressure = pad->mPressures[10];
        }
        pulled = pressure + 1;
        if (pulled > 160) {
            pulled = 160;
        }
        way.y *= (f32)(pulled / 4 * 4) / 160.0f;
        PSVEC4Add(&at, &way, &goal);
        way.y += self->mControl.x40_;
        PSVEC4Add(&at, &way, &to);
        self->mControl.mStep.y = 0.0f;
        SnakeOwnSet(0x40000020);
        kinds |= 0x80;
        floors = 0;
    }
    at2 = at;
    to2 = to;
    at2.y += self->mControl.x38_[1] + lbl_7F485D54[self->xf40_] - at.y;
    to2.y += self->mControl.x38_[1] + lbl_7F485D54[self->xf40_] - to.y;
    if (fn_7F10B744(self->mControl.mMap, &at, &to, kinds, 0x10, floors)) {
        fn_7F10B7A4(&way);
        length = VecLength(&way);
        meets = 1;
    } else {
        back.y = back.x = 0.0f;
        back.z = 60.0f;
        TransformDirections(&back, &back, 1);
        PSVEC4Add(&back, &at, &at);
        PSVEC4Add(&back, &to, &to);
        if (fn_7F10B744(self->mControl.mMap, &at, &to, kinds, 0x10, floors)) {
            fn_7F10B7A4(&way);
            length = VecLength(&way);
            meets = 1;
        } else {
            meets = 0;
            length = 100000.0f;
            way = lbl_7F493220;
        }
    }
    if (fn_7F10B744(self->mControl.mMap, &at2, &to2, kinds, 0x10, floors)) {
        fn_7F10B7A4(&way2);
        length2 = VecLength(&way2);
        meets2 = 1;
    } else {
        back.y = back.x = 0.0f;
        back.z = 60.0f;
        TransformDirections(&back, &back, 1);
        PSVEC4Add(&back, &at2, &at2);
        PSVEC4Add(&back, &to2, &to2);
        if (fn_7F10B744(self->mControl.mMap, &at2, &to2, kinds, 0x10, floors)) {
            fn_7F10B7A4(&way2);
            length2 = VecLength(&way2);
            meets2 = 1;
        } else {
            meets2 = 0;
            length2 = 100000.0f;
            way2 = lbl_7F493220;
        }
    }
    if (!meets && !meets2) {
        self->mLeanEye = goal;
    } else if (length < length2) {
        if (length - self->mControl.x40_ > 0.0f) {
            VecSetLength(&way, &way, length, length - self->mControl.x40_);
        } else {
            way = lbl_7F493220;
        }
        PSVEC4Add(&way, &at, &self->mLeanEye);
    } else {
        if (length2 - self->mControl.x40_ > 0.0f) {
            VecSetLength(&way2, &way2, length2, length2 - self->mControl.x40_);
        } else {
            way2 = lbl_7F493220;
        }
        PSVEC4Add(&way2, &at2, &self->mLeanEye);
        self->mLeanEye.y -= at2.y - at.y;
    }
    if (fn_7F298BF8(&self->mLeanEye)) {
        self->mLeanEye = self->mEye;
    }
    SnakeOwnSet(4);
}

/* as far as he can look up or down, on ground of this slope and with the long rifles when he lies */
#define LIMIT_LOOK(x)                                                                                   \
    if ((x) < low + slope) {                                                                            \
        (x) = low + slope;                                                                              \
    } else if ((x) > high + slope) {                                                                    \
        (x) = high + slope;                                                                             \
    }

#define LIMIT_LOOK_LYING(x)                                                                             \
    if ((x) < -0x3FF) {                                                                                 \
        (x) = -0x3FF;                                                                                   \
    } else if ((x) > 0x3FF) {                                                                           \
        (x) = 0x3FF;                                                                                    \
    }                                                                                                   \
    if (self->xf40_ == 2 && (!SnakeSharedHas(1) || !SnakeSharedHas(2)) && self->mWeapon != kPsg1             \
            && self->mWeapon != kPsg1Tranquilizer) {                                                    \
        if (slope != 0) {                                                                               \
            if ((x) > slope + 8) {                                                                      \
                (x) = slope + 8;                                                                        \
            }                                                                                           \
        } else if ((x) > slope + 0x80) {                                                                \
            (x) = slope + 0x80;                                                                         \
        }                                                                                               \
    }

void fn_7F2994D4(SnakeActor* self) {
    f32 y;
    f32 speedY, speedX;
    f32 x;
    f32 partX, partY;
    s32 highest, high, low, left, right;
    Pad* pad;
    s32 buttons;
    s32 turn;
    s32 slope;
    s32 pitch;

    speedY = lbl_7F4860D4 >= 0 ? (f32)lbl_7F4860D4 : (f32)lbl_7F4860BC;
    speedX = lbl_7F4860D8 >= 0 ? (f32)lbl_7F4860D8 : (f32)lbl_7F4860C0[0];
    if (lbl_7F4860DC > 0.0f) {
        CameraSetZoom(self->mEyeCameras[0], lbl_7F4860DC);
        CameraSetZoom(self->mEyeCameras[2], lbl_7F4860DC);
        lbl_7F4860DC = -1.0f;
    } else {
        CameraSetZoom(self->mEyeCameras[0], 2.0f);
        CameraSetZoom(self->mEyeCameras[2], 2.0f);
    }
    if (SnakeSharedHas(0x1000000000LL)) {
        speedY *= 0.5f;
        speedX *= 0.5f;
    }
    pad = self->mPad;
    buttons = self->mPad->mButtons;
    if (!SnakeOwnHas(0x2000) && (buttons & (kPadL2 | kPadR2))) {
        fn_7F298C88(self, buttons);
    }
    slope = self->mSlope;
    x = y = 0.0f;
    if (self->mPad->mSticks & 4) {
        x = -((f32)self->mPad->mLeftX - 128.0f);
        x += x > 0.0f ? -1.0f : 1.0f;
        y = (f32)self->mPad->mLeftY - 128.0f;
        y += y > 0.0f ? -1.0f : 1.0f;
    } else {
        if (buttons & kPadUp) {
            y = -(252.0f / 255.0f * pad->mPressures[2]);
        } else if (buttons & kPadDown) {
            y = 252.0f / 255.0f * pad->mPressures[3];
        }
        if (buttons & kPadLeft) {
            x = 252.0f / 255.0f * pad->mPressures[1];
        } else if (buttons & kPadRight) {
            x = -(252.0f / 255.0f * pad->mPressures[0]);
        }
        if (y < -126.0f) {
            y = -126.0f;
        } else if (y > 126.0f) {
            y = 126.0f;
        }
        if (x < -126.0f) {
            x = -126.0f;
        } else if (x > 126.0f) {
            x = 126.0f;
        }
    }
    fn_7F28F58C(&y, NULL);
    if (self->mUpperAct == fn_7F2AB418 || (SnakeWeaponFlags(self) & 0x40) || (SnakeItemFlags(self) & 4)) {
        if (x != 0.0f) {
            self->mLookFrames[0] += 8;
            if (self->mLookFrames[0] > 0x100) {
                self->mLookFrames[0] = 0x100;
            }
        } else {
            self->mLookFrames[0] = 0;
        }
        if (y != 0.0f) {
            self->mLookFrames[1] += 8;
            if (self->mLookFrames[1] > 0x100) {
                self->mLookFrames[1] = 0x100;
            }
        } else {
            self->mLookFrames[1] = 0;
        }
        partY = self->mLookFrames[1];
        partX = self->mLookFrames[0];
        x = x * partX / 256.0f;
        y = y * partY / 256.0f;
        if (GameStatus(0x40000000)) {
            switch (lbl_80580A20) {
                case 1:
                    speedY *= 1.5f;
                    speedX *= 1.5f;
                    break;
                case 2:
                    speedY *= 2.4f;
                    speedX *= 2.4f;
                    break;
            }
        } else {
            speedY *= 2.4f;
            speedX *= 2.4f;
        }
    } else {
        speedY *= 2.4f;
        speedX *= 2.4f;
        self->mLookFrames[0] = self->mLookFrames[1] = 0;
    }
    highest = lbl_7F4860C4[0] ? lbl_7F4860C4[0] : lbl_7F4860AC[0];
    low = lbl_7F4860C4[1] ? lbl_7F4860C4[1] : lbl_7F4860AC[1];
    left = lbl_7F4860CC[0] ? lbl_7F4860CC[0] : lbl_7F4860B4[0];
    right = lbl_7F4860CC[1] ? lbl_7F4860CC[1] : lbl_7F4860B4[1];
    if (SnakeSharedHas(2) && SnakeSharedHas(1)) {
        high = 0x3FF;
    } else {
        high = highest;
    }
    if ((buttons & (kPadUp | kPadDown)) && !SnakeOwnHas(0x300000000LL)) {
        turn = speedY * y / 126.0f;
        if (turn == 0 && speedY != 0.0f && y != 0.0f) {
            turn = y > 0.0f ? 1 : -1;
        }
        turn += self->mLook.x;
        LIMIT_LOOK(turn)
        LIMIT_LOOK_LYING(turn)
        self->mLook.x = turn;
    } else if (!SnakeOwnHas(0x200000000000LL)) {
        pitch = FirstPersonPitch[0].x;
        LIMIT_LOOK(pitch)
        self->mLook.x = pitch;
    }
    if ((buttons & (kPadLeft | kPadRight)) && !SnakeOwnHas(0x80000000)) {
        if (SnakeOwnHas(8)) {
            turn = speedX * x / 126.0f;
            if (turn == 0 && speedX != 0.0f && x != 0.0f) {
                turn = x > 0.0f ? 1 : -1;
            }
            self->mLook.y += turn;
            if (right < 0 && AngleWay(self->mLook.w, self->mLook.y) < right) {
                self->mLook.y = self->mLook.w + right;
            } else if (left > 0 && AngleWay(self->mLook.w, self->mLook.y) > left) {
                self->mLook.y = self->mLook.w + left;
            }
        } else {
            turn = speedX * x / 126.0f;
            if (turn == 0 && speedX != 0.0f && x != 0.0f) {
                turn = x > 0.0f ? 1 : -1;
            }
            self->mControl.mTurn.y += turn;
        }
        pitch = self->mLook.x;
        if (pitch < low + slope) {
            pitch = low + slope;
        }
        if (pitch > high + slope) {
            pitch = high + slope;
        }
        LIMIT_LOOK_LYING(pitch)
        self->mLook.x = pitch;
    } else if (!SnakeOwnHas(0x200000000000LL)) {
        SnakeStopTurning(self);
    }
    if (lbl_80558EF4 == 0) {
        if (fn_7F03C214(&self->mControl, 0x6BA998)) {
            lbl_80580780 = 1;
            lbl_80580784 = 0;
        } else if (SnakeSharedHas(2) && SnakeSharedHas(1) && (gPads[0].mButtons & kPadSquare)) {
            if (self->mLook.x > 0xA0) {
                lbl_80580780 = 1;
                lbl_80580784 = 0;
            } else {
                lbl_80580780 = 0;
                lbl_80580784 = 1;
            }
        } else {
            lbl_80580780 = 0;
            lbl_80580784 = 0;
        }
    }
}

void fn_7F29A03C(SnakeActor* self) {
    s32 yaw;

    if (lbl_80580B64->mGoalYaw >= 0) {
        yaw = self->mControl.mTurn.y;
        if (AngleWay(yaw, lbl_80580B64->mGoalYaw) != 0) {
            yaw = AngleNear(yaw, lbl_80580B64->mGoalYaw);
            self->mControl.mTurn.y = EaseStep(yaw, lbl_80580B64->mGoalYaw, 0x20);
        }
    }
}

s32 fn_7F29A0C4(SnakeActor* self, s32 isSure, Message* message) {
    s32 always;

    if (isSure == 0) {
        always = 0;
        if (message->mWords[5] & 0x2000) {
            always = 1;
        }
        if (SnakeOwnHas(0x8000000000LL) || SnakeSharedHas(0x10018080)) {
            return 0;
        }
        if (SnakeSharedHas(0x1000) && !always) {
            return 0;
        }
        if (message->mWords[4] == 4) {
            if (!always && SnakeInMapBox(self, 0x91D6AE)) {
                return 0;
            }
            if (message->mWordCount < 9 && !always && !(self->mControl.mOnGround & 1)) {
                return 0;
            }
            if (SnakeStatus(0, 0x8000000000000002ULL)) {
                return 0;
            }
        }
    }
    return 1;
}

s32 fn_7F29A220(SnakeActor* self, Message* message) {
    Vec4 at;
    s32 flags;

    if (!fn_7F29A0C4(self, 0, message)) {
        if (SnakeOwnHas(0x10000000000000LL)) {
            SnakeSharedClear(0x2000);
        }
        fn_7F290FD0(self, 0);
        return 0;
    }
    flags = message->mWords[5] & 0x7FFFFFFF;
    if (message->mWords[5] & 0x2000) {
        SnakeSharedClear(0x1000);
        SnakeOwnClear(0x40);
        flags &= ~0x2000;
        if (SnakeSharedHas(0x2000000000LL)) {
            gState->mGripCount += 9;
        }
        fn_7F2B5BF8(self);
        SoundPlayAt(0x54, &self->mControl.mPosition, 1);
        SoundPlayAt(0x3E, &self->mControl.mPosition, 1);
    }
    if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
        return -1;
    }
    lbl_80580B64->x420_ = message->mWords[1];
    lbl_80580B64->x428_ = message->mWords[2];
    lbl_80580B64->x42c_ = message->mWords[3];
    lbl_80580B64->x430_ = message->mWords[4];
    lbl_80580B64->x434_ = flags;
    if (lbl_80580B64->x424_ < 2) {
        lbl_80580B64->x424_ = 1;
    }
    if (lbl_80580B64->x430_ == 4) {
        SnakeSharedSet(0x1000);
        lbl_80580B64->x434_ |= 0x200;
    }
    lbl_80580B64->x434_ &= ~0x800;
    if (message->mWordCount >= 7) {
        at.x = message->mWords[6];
        at.z = message->mWords[7];
        at.y = message->mWordCount >= 9 ? (f32)message->mWords[8] : self->mControl.mPosition.y;
        fn_7F024198(&self->mControl, &at, 0);
        if (message->mWordCount >= 9) {
            lbl_80580B64->x434_ |= 0x800;
        }
    }
    SnakeSharedClear(0x600);
    SnakeLeanReset(self);
    SnakeSetUnhurt(self, 0);
    SnakeLetGo(self);
    SnakeOwnClear(0x80);
    SnakeOwnSet(0x40);
    SnakeSharedSet(0x2000);
    SnakeBeginAct(self, fn_7F2B466C);
    SnakeBeginUpperAct(self, NULL);
    self->mBody.mMotion->mLayers[0].mFlags &= ~2;
    return 1;
}
