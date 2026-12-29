#include "Game/Tank.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GroundPrints.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/TankGrenade.h"
#include "Game/Walls.h"
#include "Runtime/DoubleBits.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"

/* The tank of the Tank Hangar, first part: how the script makes it. Its frame and its end are in Game/TankUpdate.c; one file in the
   original. */

enum { kTurretFloors = 13, kBodyFloors = 14 };

/* A side of the tank that others stand on or run into. */
typedef struct TankFloor {
    u8 mCorners[4];                 /* 0x0  in the list of points */
    u8 mPart;                       /* 0x4  of the model; found when it is made */
} TankFloor;

static Vec4 sTurretPoints[] = {
    {-1752.6667f, -10.925415f, 73.0636f, 0.0f},
    {1752.6667f, -10.925415f, 73.0636f, 0.0f},
    {-1562.4312f, 275.82886f, -3352.572f, 0.0f},
    {1548.2418f, 275.82886f, -3352.572f, 0.0f},
    {-1752.6667f, 939.8982f, 73.0636f, 0.0f},
    {1752.6667f, 939.8982f, 73.0636f, 0.0f},
    {-1562.4312f, 939.8982f, -3352.572f, 0.0f},
    {1548.2418f, 939.8982f, -3352.572f, 0.0f},
    {-1317.3953f, 838.063f, 1347.1423f, 0.0f},
    {-1301.4666f, 913.37866f, 72.416565f, 0.0f},
    {1321.387f, 906.4829f, 73.902466f, 0.0f},
    {1304.7347f, 852.2637f, 991.79535f, 0.0f},
    {-375.67657f, 835.6189f, 1945.4116f, 0.0f},
    {-1317.2438f, 858.55566f, 1347.6897f, 0.0f},
    {1304.6768f, 848.67114f, 991.91486f, 0.0f},
    {264.25934f, 830.22534f, 1970.1257f, 0.0f},
    {-803.2036f, 111.44336f, 2261.6394f, 0.0f},
    {-375.41687f, 839.9392f, 1931.7981f, 0.0f},
    {-1622.0192f, 119.24805f, 1737.3958f, 0.0f},
    {-1315.4073f, 832.1343f, 1343.7888f, 0.0f},
    {1332.4912f, 838.313f, 965.0334f, 0.0f},
    {264.01596f, 812.69556f, 1976.5217f, 0.0f},
    {1684.4514f, 66.297485f, 1307.741f, 0.0f},
    {618.86475f, 110.13342f, 2256.4062f, 0.0f},
    {-1618.0264f, 114.0448f, 1731.0823f, 0.0f},
    {-1317.4038f, 834.73584f, 1346.9458f, 0.0f},
    {-1695.2339f, -5.1243896f, 73.04022f, 0.0f},
    {-1301.4491f, 920.0327f, 72.81f, 0.0f},
    {-373.1154f, 344.07642f, 2405.7605f, 0.0f},
    {-373.11554f, 758.5737f, 2128.8716f, 0.0f},
    {221.38809f, 758.5737f, 2128.8716f, 0.0f},
    {221.38824f, 344.0763f, 2405.7605f, 0.0f},
    {-803.1117f, 108.480225f, 2254.6958f, 0.0f},
    {-375.60074f, 845.8655f, 1945.6853f, 0.0f},
    {264.10797f, 809.73267f, 1969.5781f, 0.0f},
    {618.681f, 116.05994f, 2270.2937f, 0.0f},
    {1321.3783f, 903.15576f, 73.70593f, 0.0f},
    {1304.7527f, 858.9177f, 992.1889f, 0.0f},
    {1706.4379f, -31.725952f, 72.47717f, 0.0f},
    {1623.7786f, 55.994385f, 1299.0823f, 0.0f},
};

static TankFloor sTurretFloors[kTurretFloors] = {
    {{4, 5, 7, 6}, 0}, {{1, 3, 7, 5}, 0}, {{3, 2, 6, 7}, 0}, {{2, 0, 4, 6}, 0},
    {{5, 4, 0, 1}, 0}, {{10, 9, 8, 11}, 0}, {{14, 13, 12, 15}, 0}, {{18, 16, 17, 19}, 0},
    {{20, 21, 23, 22}, 0}, {{26, 24, 25, 27}, 0}, {{30, 29, 28, 31}, 0}, {{34, 33, 32, 35}, 0},
    {{36, 37, 39, 38}, 0},
};

static Vec4 sBodyPoints[] = {
    {-1973.752f, -192.55406f, -3286.225f, 0.0f},
    {1954.4506f, -192.55406f, -3286.2253f, 0.0f},
    {-1973.752f, 105.533134f, -4440.812f, 0.0f},
    {1954.4506f, 105.53321f, -4440.8125f, 0.0f},
    {-1973.752f, 1047.8596f, -2506.509f, 0.0f},
    {1954.4506f, 1047.8596f, -2506.5098f, 0.0f},
    {-1973.752f, 1079.5884f, -4440.8125f, 0.0f},
    {1954.4506f, 1079.5884f, -4440.8125f, 0.0f},
    {-1973.7513f, -206.21999f, 3418.4915f, 0.0f},
    {1954.4518f, -206.21999f, 3418.491f, 0.0f},
    {-1973.7513f, 787.7913f, 3418.491f, 0.0f},
    {1954.4518f, 787.7913f, 3418.4902f, 0.0f},
    {-1973.752f, 343.95023f, 4153.7227f, 0.0f},
    {1954.4518f, 343.95023f, 4153.722f, 0.0f},
    {-1973.752f, 676.0674f, 4006.2563f, 0.0f},
    {1954.4518f, 676.0674f, 4006.2559f, 0.0f},
    {-1169.4081f, -560.4081f, -3286.2246f, 0.0f},
    {1159.7985f, -560.4081f, -3286.2253f, 0.0f},
    {-1169.4081f, 105.533134f, -4440.812f, 0.0f},
    {1159.7985f, 105.53321f, -4440.8125f, 0.0f},
    {-1169.4075f, -560.4065f, 1705.4916f, 0.0f},
    {1159.7997f, -560.4065f, 1705.491f, 0.0f},
    {-1169.4075f, -206.21999f, 3418.4915f, 0.0f},
    {1159.7997f, -206.21999f, 3418.491f, 0.0f},
    {-1169.4081f, 343.95023f, 4153.7227f, 0.0f},
    {1159.7997f, 343.95023f, 4153.722f, 0.0f},
};

static TankFloor sBodyFloors[kBodyFloors] = {
    {{4, 5, 7, 6}, 0}, {{12, 13, 15, 14}, 0}, {{1, 3, 7, 5}, 0}, {{3, 2, 6, 7}, 0},
    {{2, 0, 4, 6}, 0}, {{5, 4, 10, 11}, 0}, {{1, 5, 11, 9}, 0}, {{4, 0, 8, 10}, 0},
    {{9, 11, 15, 13}, 0}, {{11, 10, 14, 15}, 0}, {{10, 8, 12, 14}, 0}, {{16, 18, 19, 17}, 0},
    {{20, 21, 23, 22}, 0}, {{22, 23, 25, 24}, 0},
};

extern void* lbl_8057FFE4;                                  /* the next three: functions the gunner's actor is given (a guess) */

void fn_7F02BDB4(void);

static void TankMakeFloors(Tank* self) {
    s32 corners[4][4] = {0};
    s32 i;

    for (i = 0; i < kTurretFloors; i++) {
        self->x1030_[i] = fn_7F10D22C(self->mControl.mMap, corners[0], corners[1], corners[2], corners[3], 4, 0x20010);
    }
    for (i = 0; i < kBodyFloors; i++) {
        self->x1064_[i] = fn_7F10D22C(self->mControl.mMap, corners[0], corners[1], corners[2], corners[3], 4, 0x20010);
    }
}

static void FloorMove(Matrix* matrix, TankFloor* floor, Vec4* points, void* wall) {
    Vec4 at[4];
    s32 corners[4][4];

    at[0] = points[floor->mCorners[0]];
    at[1] = points[floor->mCorners[1]];
    at[2] = points[floor->mCorners[2]];
    at[3] = points[floor->mCorners[3]];
    TransformSet(matrix);
    TransformPoints(at, at, 4);
    Vec4ToInts(corners[0], &at[0].x);
    Vec4ToInts(corners[1], &at[1].x);
    Vec4ToInts(corners[2], &at[2].x);
    Vec4ToInts(corners[3], &at[3].x);
    if (corners[3][0] - corners[0][0] == 0) {
        corners[3][0]++;
    }
    if (corners[2][0] - corners[1][0] == 0) {
        corners[2][0]++;
    }
    fn_7F10CA3C(wall, corners[0], corners[1], corners[2], corners[3]);
}

void TankFloorsMove(Tank* self) {
    s32 i;

    for (i = 0; i < kTurretFloors; i++) {
        FloorMove(&self->mBody.mObject->mParts[sTurretFloors[i].mPart].mMatrix, &sTurretFloors[i], sTurretPoints, self->x1030_[i]);
    }
    for (i = 0; i < kBodyFloors; i++) {
        FloorMove(&self->mBody.mObject->mParts[sBodyFloors[i].mPart].mMatrix, &sBodyFloors[i], sBodyPoints, self->x1064_[i]);
    }
}

/* Four walls around a box. */
static void BoxMakeWalls(s32 map, s32 flags, TankPoint* min, TankPoint* max, void** walls) {
    TankPoint from, to;

    from.x = min->x;
    from.y = min->y;
    from.z = min->z;
    from.w = max->y - min->y;
    to.x = min->x;
    to.y = min->y;
    to.z = max->z;
    to.w = from.w;
    walls[0] = fn_7F10C1C8(map, &from.x, &to.x, flags);
    *(s32*)walls[0] &= ~0x800;
    from.x = max->x;
    from.z = max->z;
    walls[1] = fn_7F10C1C8(map, &from.x, &to.x, flags);
    *(s32*)walls[1] &= ~0x800;
    to.x = max->x;
    to.z = min->z;
    walls[2] = fn_7F10C1C8(map, &from.x, &to.x, flags);
    *(s32*)walls[2] &= ~0x800;
    from.x = min->x;
    from.z = min->z;
    walls[3] = fn_7F10C1C8(map, &from.x, &to.x, flags);
    *(s32*)walls[3] &= ~0x800;
}

/* Its top and its bottom. */
static void BoxMakeFloors(s32 map, s32 flags, TankPoint* min, TankPoint* max, void** floors) {
    TankPoint a, b, c, d;
    s32 bottom = min->y < max->y ? min->y : max->y;
    s32 top = min->y > max->y ? min->y : max->y;

    a.x = min->x;
    a.y = top;
    a.z = min->z;
    a.w = 0;
    b.x = min->x;
    b.y = top;
    b.z = max->z;
    b.w = 0;
    c.x = max->x;
    c.y = top;
    c.z = max->z;
    c.w = 0;
    d.x = max->x;
    d.y = top;
    d.z = min->z;
    d.w = 0;
    floors[1] = fn_7F10D22C(map, &a.x, &b.x, &c.x, &d.x, 4, flags);
    a.y = bottom;
    b.y = bottom;
    c.y = bottom;
    d.y = bottom;
    floors[0] = fn_7F10D22C(map, &a.x, &b.x, &c.x, &d.x, 4, flags);
}

/* A part of the tank was hit by what does nothing to it. */
static void TankHit(Target* attack, Target* target, void* data) {
    Tank* self = data;

    if (self->xeb4_[2] > 0) {
        return;
    }
    if (target->mPosition.y < -300.0f) {
        TargetForget(target);
    } else {
        self->xeb4_[2] = 120;
        SoundPlayVolume(&gSnakePosition, 0x60C, 63);
    }
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

enum { kFromAbove = 0x20000 };

/* A track was hit: the tank gets slower. */
static void TankTrackHit(Target* attack, Target* target, void* data) {
    Tank* self = data;
    Matrix inverse;
    Vec4 at;
    f32 height;
    s32 damage, life;
    Vec* links;
    u32 nearest;
    s32 hit, i;

    if (self->xe84_[3] > 0) {
        return;
    }
    if (self->xe84_[4] > 0) {
        return;
    }
    if (self->mSpeedLimit <= self->mSpeedMin && self->mPower <= self->mPowerMin) {
        return;
    }
    if (!(attack->mKind & (kFromAbove | 0x300))) {
        return;
    }
    MatrixInvert(&target->mMatrix, &inverse);
    MatrixApply(&inverse, &attack->mPosition, &at);
    height = attack->mKind & kFromAbove ? target->mPosition.y + target->mSize.y : at.y;
    if (!(at.y <= height)) {
        return;
    }
    life = target->mDamage->mLife;
    damage = life - TargetHurt(attack, target);
    if (damage == 0) {
        return;
    }
    nearest = 0xFFFFFFFF;
    self->xe84_[4] = 10;
    self->mSpeedLimit -= self->mSpeedLoss * damage / self->mHitsPart;
    self->mPower -= self->mPowerLoss * damage / self->mHitsPart;
    self->mSpeedLimit = MAX(self->mSpeedLimit, self->mSpeedMin);
    self->mPower = MAX(self->mPower, self->mPowerMin);
    TransformMake(&lbl_7F493220, &self->mControl.mRotation);
    if (target == &self->mTargets[4].mTarget) {
        links = self->mLeftLinks;
        gTank->mTrackSide = -1;
    } else {
        links = self->mRightLinks;
        gTank->mTrackSide = 1;
    }
    hit = 2;
    for (i = 2; i < kTankLinks; i += 2) {
        Vec4 way;
        u32 distance;

        way.x = links[i].x;
        way.y = links[i].y;
        way.z = links[i].z;
        way.w = 1.0f;
        PSVEC4Subtract(&way, &attack->mPosition, &way);
        distance = (s32)(way.z * way.z + (way.x * way.x + way.y * way.y));
        if (distance < nearest) {
            nearest = distance;
            hit = i;
        }
    }
    gTank->mTrackHit = (Vec4*)&links[hit];
    gTank->mTrackTime = 90;
    at.x = links[hit].x;
    at.y = 300.0f + links[hit].y;
    at.z = links[hit].z;
    ExplodeAt(&at);
    SoundPlayVolume(&self->mControl.mPosition, 0x5F4, self->mVolume);
}

/* The script's units: kilometers per hour to millimeters per frame, degrees to 4096ths of a turn. */
#define KMH(speed) ((speed) * 1000 / 60 * 100 / 60 * 10 / 60)
#define KMH2(speed) ((speed) * 1000000 / 60 / 60 / 60)
#define DEGREES(angle) ((angle) * 4096 / 360)

/* The option's next value, if there is one. */
#define NEXT(field, value)              \
    if ((at = ScriptMore()) != NULL) {  \
        field = value;                  \
    }

#define VALUE ScriptValue(at)

/* A part of the model is known by its name. */
#define PART(n)                                             \
    self->x1b1c_[n] = i;                                    \
    self->mParts[n] = &self->mBody.mObject->mParts[i]

void* NewTank(s32 name, s32 map) {
    Tank* self;
    char* at;
    s32 mapBit;
    s32 i, flags, count, k;
    s32 x, y, z;
    Vec4 place;
    Vec4 offset2, offset, size, size2;

    self = ActorNew(6, 0x2000, sizeof(Tank), 0);
    if (self == NULL) {
        return NULL;
    }
    lbl_8055770C = self;
    self->mIsFirst = 1;
    ActorSetFuncs(self, (ActorFunc)TankUpdate, (ActorFunc)TankEnd);
    self->mName = name;
    self->mMap = map;
    mapBit = MapBit(MapNumber(MapsGrounds(map)));
    if (fn_7F022FB4(&self->mControl, name, map, 0) < 0) {
        ActorEnd(self);
        return NULL;
    }
    fn_7F023F7C(&self->mControl, 500, 500, 500);
    fn_7F023FB4(&self->mControl, 500.0f, 0.0f);
    ((Matrix*)&self->mLighting)->mRow[0].w = 255.0f;
    ((Matrix*)&self->mLighting)->mRow[1].w = 255.0f;
    ((Matrix*)&self->mLighting)->mRow[2].w = 255.0f;
    if (ScriptFind('e')) {
        NEXT(self->mSpeedMost, KMH(VALUE))
        NEXT(self->mSpeedMax, VALUE / 60)
        NEXT(self->mSpeedLimit, KMH(VALUE))
        NEXT(self->mPower, VALUE / 60)
        NEXT(self->mBrake, VALUE / 60)
        self->mSpeedLimit = self->mSpeedMost;
        self->mPower = self->mSpeedMax;
        if ((at = ScriptMore()) != NULL) {
            self->xd34_ = VALUE * 60;
        } else {
            self->xd34_ = 120;
        }
        self->xd38_ = 0;
    }
    if (ScriptFind('d')) {
        self->mHitsPart = 1;
        NEXT(self->xc6c_, VALUE)
        NEXT(self->xc70_, VALUE)
        NEXT(self->xc74_, VALUE)
        NEXT(self->mSpeedLoss, KMH(VALUE))
        NEXT(self->mPowerLoss, VALUE / 60)
        NEXT(self->mHitsPart, VALUE)
        if (self->mHitsPart < 1) {
            self->mHitsPart = 1;
        }
        NEXT(self->mSpeedMin, KMH(VALUE))
        NEXT(self->mPowerMin, VALUE / 60)
        self->mStamina = self->xc70_;
        self->mHitsPart = 10;
    }
    if (ScriptFind('s')) {
        NEXT(self->mForceMost, VALUE)
        NEXT(self->mForce, VALUE)
        NEXT(self->xc94_, KMH(VALUE) / 128)
        NEXT(self->xc98_, KMH(VALUE) / 128)
        NEXT(self->xc9c_, VALUE)
        self->mForceOf = self->mForceMost - self->mForce;
        if ((self->mForcePart = self->xc94_ - self->xc98_) <= 0) {
            self->mForcePart = 1;
        }
    }
    if (ScriptFind('g')) {
        NEXT(self->mGunRange, VALUE)
        NEXT(self->mGunPause, VALUE)
        NEXT(self->mGunAngle, VALUE / 2)
        NEXT(self->mCameraDistance, VALUE)
        NEXT(self->mGunSpeed, KMH2(VALUE))
    }
    if (ScriptFind('c')) {
        NEXT(self->mShellPause, VALUE)
        NEXT(self->mShellRange, VALUE)
        NEXT(self->xcbc_, VALUE)
        NEXT(self->mWakeDistance, VALUE)
        NEXT(self->mShellSpeed, KMH2(VALUE))
    }
    if (ScriptFind('p')) {
        NEXT(self->mControl.mPosition.x, VALUE)
        NEXT(self->mControl.mPosition.y, VALUE)
        NEXT(self->mControl.mPosition.z, VALUE)
        NEXT(self->mControl.mTurn.x, DEGREES(VALUE))
        NEXT(self->mControl.mTurn.y, DEGREES(VALUE))
        NEXT(self->mControl.mTurn.z, DEGREES(VALUE))
        if ((at = ScriptMore()) != NULL) {
            place.x = 0.0f;
            place.y = 0.0f;
            place.z = 0.0f;
            TransformMake(&place, &self->mControl.mTurn);
            place.z = KMH2(VALUE) * 16;
            TransformPoints(&place, &place, 1);
            self->mVelocity.x = place.x;
            self->mVelocity.y = place.y;
            self->mVelocity.z = place.z;
        }
        NEXT(self->mStart.w, VALUE)
        NEXT(self->mStart.x, VALUE)
        NEXT(self->mStart.y, VALUE)
        NEXT(self->mStart.z, VALUE)
        NEXT(self->mStartAngles.w, VALUE)
        NEXT(self->mStartAngles.x, DEGREES(VALUE))
        NEXT(self->mStartAngles.y, DEGREES(VALUE))
        NEXT(self->mStartAngles.z, DEGREES(VALUE))
        NEXT(self->mStartTurret.w, VALUE)
        NEXT(self->mStartTurret.x, DEGREES(VALUE))
        NEXT(self->mStartTurret.y, DEGREES(VALUE))
        NEXT(self->mStartTurret.z, DEGREES(VALUE))
        NEXT(self->mStartGun.w, VALUE)
        NEXT(self->mStartGun.x, DEGREES(VALUE))
        NEXT(self->mStartGun.y, DEGREES(VALUE))
        NEXT(self->mStartGun.z, DEGREES(VALUE))
    }
    if (ScriptFind('w')) {
        NEXT(self->xd08_, KMH2(VALUE))
        NEXT(self->xd0c_, VALUE)
        NEXT(self->mLife, VALUE)
        NEXT(self->xd18_, VALUE)
        NEXT(self->xd1c_, VALUE)
        NEXT(self->xd20_, VALUE)
    }
    self->mLife = self->xc70_;
    if (ScriptFind('o')) {
        NEXT(self->xcf0_, VALUE)
        NEXT(self->xcf4_, VALUE)
        NEXT(self->mThrowAngle, DEGREES(VALUE) / 2)
        NEXT(self->mThrowDistance, VALUE)
        NEXT(self->xd00_, VALUE)
        NEXT(self->xd04_, VALUE)
    } else {
        self->xcf0_ = 2;
        self->xcf4_ = 4;
        self->mThrowAngle = 796;
        self->mThrowDistance = 12000;
        self->xd00_ = 2;
        self->xd04_ = 1;
    }
    if (ScriptFind('z')) {
        self->mScriptEnd = -1;
        self->mScriptBeaten = -1;
        NEXT(self->mScriptEnd, VALUE)
        NEXT(self->mScriptBeaten, VALUE)
    }
    self->x1c20_ = 0;
    if (ScriptFind('f')) {
        NEXT(self->x1c20_, VALUE)
    }
    if ((at = ScriptFind('t')) != NULL) {
        self->x1bcc_ = VALUE;
    }
    memset(self->mRightSway, 0, sizeof(self->mRightSway));
    memset(self->mLeftSway, 0, sizeof(self->mLeftSway));
    self->mControl.x30_ = 0;
    fn_7F024060(&self->mControl, 3);
    fn_7F023EA8(&self->mControl);

    fn_7F04272C(&self->mBody, 0x3750D1, 0x80000002);
    fn_7F042C1C(&self->mBody, self->mTurnsInRadians);
    fn_7F042B20(&self->mBody, &self->mLighting);
    ObjectUseTextures(self->mBody.mObject, map);
    self->mBody.mObject->mFlags |= 0x3000;
    fn_7F04272C(&self->mLeft[0], 0x1C8D92, 0x80000002);
    fn_7F042C1C(&self->mLeft[0], self->mLeftTurns);
    fn_7F042B20(&self->mLeft[0], &self->mLighting);
    ObjectUseTextures(self->mLeft[0].mObject, map);
    self->mLeft[0].mObject->mFlags |= 0x3000;
    self->x1bb4_ = HeapAlloc(2, NULL, self->mLeft[0].mObject->mModel->mTexCoordCount * 4, 16);
    if (self->x1bb4_ == NULL) {
        return NULL;
    }
    self->mLeft[0].mObject->mParts[0].xdc_[2] = self->x1bb4_;
    memcpy(self->mLeft[0].mObject->mParts[0].xdc_[2], self->mLeft[0].mObject->mModel->mTexCoords,
           self->mLeft[0].mObject->mModel->mTexCoordCount * 4);
    for (i = 0; i < self->mLeft[0].mObject->mPartCount; i++) {
        self->mLeft[0].mObject->mParts[i].xdc_[2] = self->mLeft[0].mObject->mParts[0].xdc_[2];
    }
    fn_7F04272C(&self->mRight[0], 0xF3B537, 0x80000002);
    fn_7F042C1C(&self->mRight[0], self->mRightTurns);
    fn_7F042B20(&self->mRight[0], &self->mLighting);
    ObjectUseTextures(self->mRight[0].mObject, map);
    self->mRight[0].mObject->mFlags |= 0x3000;
    ObjectWrapTextures(&self->mRight[0].mObject);
    ObjectWrapTextures(&self->mLeft[0].mObject);
    self->x1bb8_ = HeapAlloc(2, NULL, self->mRight[0].mObject->mModel->mTexCoordCount * 4, 16);
    if (self->x1bb8_ == NULL) {
        return NULL;
    }
    self->mRight[0].mObject->mParts[0].xdc_[2] = self->x1bb8_;
    memcpy(self->mRight[0].mObject->mParts[0].xdc_[2], self->mRight[0].mObject->mModel->mTexCoords,
           self->mRight[0].mObject->mModel->mTexCoordCount * 4);
    for (i = 0; i < self->mLeft[0].mObject->mPartCount; i++) {      /* the left one's count: the game's mistake */
        self->mRight[0].mObject->mParts[i].xdc_[2] = self->mRight[0].mObject->mParts[0].xdc_[2];
    }
    fn_7F04272C(&self->mRight[1], 0xCBB217, 0x80000002);
    fn_7F042C1C(&self->mRight[1], self->mRightTurns2);
    fn_7F042B20(&self->mRight[1], &self->mLighting);
    ObjectUseTextures(self->mRight[1].mObject, map);
    self->mRight[1].mObject->mFlags |= 0x3000;
    fn_7F04272C(&self->mLeft[1], 0x1B4D79, 0x80000002);
    fn_7F042C1C(&self->mLeft[1], self->mLeftTurns2);
    fn_7F042B20(&self->mLeft[1], &self->mLighting);
    ObjectUseTextures(self->mLeft[1].mObject, map);
    self->mLeft[1].mObject->mFlags |= 0x3000;

    self->mEngineSound = fn_80050158(fn_8004F994(0x5FB, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 1, 0, 0);
    self->mDriveSound = fn_80050158(fn_8004F994(0x5FC, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 1, 0, 0);
    self->xe7c_ = 0;
    self->mTrackSound = 0;
    count = self->mBody.mObject->mPartCount;
    memset(self->x1b1c_, -1, sizeof(self->x1b1c_));
    self->x1ba4_ = -1;
    for (i = 0; i < count; i++) {
        switch (self->mBody.mObject->mParts[i].mModel->mName) {
        case 0x62EC1B:
            self->mParts[0] = &self->mBody.mObject->mParts[i];
            self->x1b1c_[0] = i;
            self->mOuterBoxes[0][0].x = self->mBody.mObject->mParts[i].mModel->mMin.x - 5.0f;
            self->mOuterBoxes[0][0].y = self->mBody.mObject->mParts[i].mModel->mMin.y - 5.0f;
            self->mOuterBoxes[0][0].z = self->mBody.mObject->mParts[i].mModel->mMin.z - 5.0f;
            self->mOuterBoxes[0][1].x = 5.0f + self->mBody.mObject->mParts[i].mModel->mMax.x;
            self->mOuterBoxes[0][1].y = 5.0f + self->mBody.mObject->mParts[i].mModel->mMax.y;
            self->mOuterBoxes[0][1].z = 5.0f + self->mBody.mObject->mParts[i].mModel->mMax.z;
            for (k = 0; k < kBodyFloors; k++) {
                sBodyFloors[k].mPart = i;
            }
            break;
        case 0x55D1CF:
            self->mParts[1] = &self->mBody.mObject->mParts[i];
            self->x1b1c_[1] = i;
            break;
        case 0xE078CE:
            self->mParts[2] = &self->mBody.mObject->mParts[i];
            self->x1b1c_[2] = i;
            break;
        case 0xE181D:
            PART(3);
            break;
        case 0x418687:
            if (self->x1b1c_[4] == -1) {
                for (k = 0; k < kTurretFloors; k++) {
                    sTurretFloors[k].mPart = i;
                }
                PART(4);
            }
            break;
        case 0x8A5DCC:
            PART(5);
            break;
        case 0xC114B4:
            PART(6);
            break;
        case 0x3C0EC4:
            PART(8);
            break;
        case 0x3098F9:
            PART(9);
            break;
        case 0x3FA7A1:
            PART(10);
            break;
        case 0xA0035B:
            PART(11);
            break;
        case 0x3197D:
            PART(12);
            break;
        case 0xF84358:
            self->x1ba4_ = i;
            break;
        case 0x70771:
            PART(13);
            break;
        case 0xD54FDA:
            PART(15);
            break;
        case 0x86758E:
            PART(16);
            break;
        }
        memset(&self->mBody.mObject->mParts[i].mMatrix, 0, sizeof(Matrix));
    }
    self->mOuterBoxes[1][0].x = self->mLeft[0].mObject->mParts[0].mModel->mMin.x - 5.0f;
    self->mOuterBoxes[1][0].y = self->mLeft[0].mObject->mParts[0].mModel->mMin.y - 5.0f;
    self->mOuterBoxes[1][0].z = self->mLeft[0].mObject->mParts[0].mModel->mMin.z - 5.0f;
    self->mOuterBoxes[1][1].x = 5.0f + self->mLeft[0].mObject->mParts[0].mModel->mMax.x;
    self->mOuterBoxes[1][1].y = 5.0f + self->mLeft[0].mObject->mParts[0].mModel->mMax.y;
    self->mOuterBoxes[1][1].z = 5.0f + self->mLeft[0].mObject->mParts[0].mModel->mMax.z;
    self->mOuterBoxes[2][0].x = self->mRight[0].mObject->mParts[0].mModel->mMin.x - 5.0f;
    self->mOuterBoxes[2][0].y = self->mRight[0].mObject->mParts[0].mModel->mMin.y - 5.0f;
    self->mOuterBoxes[2][0].z = 5.0f + self->mRight[0].mObject->mParts[0].mModel->mMax.z;
    self->mOuterBoxes[2][1].x = 5.0f + self->mRight[0].mObject->mParts[0].mModel->mMax.x;
    self->mOuterBoxes[2][1].y = 5.0f + self->mRight[0].mObject->mParts[0].mModel->mMax.y;
    self->mOuterBoxes[2][1].z = self->mRight[0].mObject->mParts[0].mModel->mMin.z - 5.0f;
    self->xe84_[1] = self->mGunPause >> 1;
    self->xe84_[2] = self->mShellPause >> 1;
    self->mLinkLength = 125;
    self->mLeftPlace.x = (self->mLeft[0].mObject->mParts[0].mModel->mMax.x - self->mLeft[0].mObject->mParts[0].mModel->mMin.x) / 2.0f
                         + self->mLeft[0].mObject->mParts[0].mModel->mMin.x;
    self->mRightPlace.x =
        (self->mRight[0].mObject->mParts[0].mModel->mMax.x - self->mRight[0].mObject->mParts[0].mModel->mMin.x) / 2.0f
        + self->mRight[0].mObject->mParts[0].mModel->mMin.x;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformPoints(&self->mLeftPlace, &self->mLeftPlace, 1);
    TransformPoints(&self->mRightPlace, &self->mRightPlace, 1);

    if (self->xd0c_ > 0) {
        self->x1bd8_.x = 0.0f;
        self->x1bd8_.y = 200.0f;
        self->x1bd8_.z = 180.0f;
        self->x1bd8_.w = 0.0f;
        self->x1be8_ = 0.0f;
        self->x1bec_ = 0.0f;
        self->x1bf0_ = 0.0f;
        fn_7F249A20(self->x1bd8_, self->x1bec_, self->x1bf0_);
        self->mState = 1;
        lbl_8057FFE4 = fn_7F02BDB4;
        lbl_8057F958 = TankGrenadeUpdate;
        lbl_8057F95C = TankGrenadeHitMan;
        flags = 0x5D0;
    } else {                                    /* nobody is in it: it only stands there */
        self->mState = 6;
        if (self->mState == 6) {
            self->mOuterBoxes[0][0].y -= 500.0f;
            self->mOuterBoxes[1][0].y -= 500.0f;
            self->mOuterBoxes[2][0].y -= 500.0f;
        }
        if (self->mStart.w != 0.0f) {
            self->mControl.mPosition = self->mStart;
        }
        if (self->mStartAngles.w != 0) {
            self->mControl.mTurn = self->mStartAngles;
        }
        if (self->mStartTurret.w != 0) {
            self->mTurretYaw = self->mStartTurret.y - 0x400;
            self->mTurns[5].x = self->mStartTurret.x;
            self->mTurns[11].x = self->mStartGun.z;
        }
        if (self->mStartGun.w != 0) {
            place.y = self->mStartGun.y;
            place.y = MAX(place.y, -227.0f);
            place.y = MIN(place.y, 227.0f);
            self->mTurns[13].y = place.y;
            place.y = self->mStartGun.y - place.y;
            place.y = MAX(place.y, -341.0f);
            place.y = MIN(place.y, 1820.0f);
            self->mTurns[12].y = place.y;
            self->mTurns[13].x = self->mStartGun.x;
        }
        flags = 0x100;
    }

    x = self->mParts[0]->mModel->x20_.x;
    y = 500.0f + self->mParts[0]->mModel->x20_.y;
    z = self->mParts[0]->mModel->x20_.z;
    self->mBoxes[0][0].x = self->mParts[1]->mModel->mMin.x + x;
    self->mBoxes[0][0].y = self->mParts[1]->mModel->mMin.y + y;
    self->mBoxes[0][0].z = self->mParts[1]->mModel->mMin.z + z;
    self->mBoxes[0][1].x = self->mParts[1]->mModel->mMax.x + x;
    self->mBoxes[0][1].y = self->mParts[1]->mModel->mMax.y + y;
    self->mBoxes[0][1].z = self->mParts[1]->mModel->mMax.z + z;
    self->mBoxes[1][0].x = self->mParts[2]->mModel->mMin.x + x;
    self->mBoxes[1][0].y = self->mParts[2]->mModel->mMin.y + y;
    self->mBoxes[1][0].z = self->mParts[2]->mModel->mMin.z + z;
    self->mBoxes[1][1].x = self->mParts[2]->mModel->mMax.x + x;
    self->mBoxes[1][1].y = self->mParts[2]->mModel->mMax.y + y;
    self->mBoxes[1][1].z = self->mParts[2]->mModel->mMax.z + z;
    self->mBoxes[2][0].x = self->mLeft[0].mObject->mParts[0].mModel->mMin.x;
    self->mBoxes[2][0].y = self->mLeft[0].mObject->mParts[0].mModel->mMin.y;
    self->mBoxes[2][0].z = self->mLeft[0].mObject->mParts[0].mModel->mMin.z;
    self->mBoxes[2][1].x = self->mLeft[0].mObject->mParts[0].mModel->mMax.x;
    self->mBoxes[2][1].y = self->mLeft[0].mObject->mParts[0].mModel->mMax.y;
    self->mBoxes[2][1].z = self->mLeft[0].mObject->mParts[0].mModel->mMax.z;
    self->mBoxes[3][0].x = self->mRight[0].mObject->mParts[0].mModel->mMin.x;
    self->mBoxes[3][0].y = self->mRight[0].mObject->mParts[0].mModel->mMin.y;
    self->mBoxes[3][0].z = self->mRight[0].mObject->mParts[0].mModel->mMin.z;
    self->mBoxes[3][1].x = self->mRight[0].mObject->mParts[0].mModel->mMax.x;
    self->mBoxes[3][1].y = self->mRight[0].mObject->mParts[0].mModel->mMax.y;
    self->mBoxes[3][1].z = self->mRight[0].mObject->mParts[0].mModel->mMax.z;
    if (self->mBoxes[3][0].y < 600) {
        self->mBoxes[3][0].y = 600;
    }
    if (self->mBoxes[3][1].y < self->mBoxes[3][0].y) {
        self->mBoxes[3][1].y = self->mBoxes[3][0].y;
    }
    if (self->mState == 6) {
        self->mBoxes[1][0].x -= 250.0f;
        self->mBoxes[1][0].y -= 500.0f;
        self->mBoxes[2][0].y -= 500.0f;
        self->mBoxes[3][0].y -= 500.0f;
    }
    x += self->mParts[3]->mModel->x20_.x + self->mParts[4]->mModel->x20_.x;
    y += self->mParts[3]->mModel->x20_.y + self->mParts[4]->mModel->x20_.y;
    z += self->mParts[3]->mModel->x20_.z + self->mParts[4]->mModel->x20_.z;
    self->mBoxes[4][0].x = 400.0f + (self->mParts[4]->mModel->mMin.x + x);
    self->mBoxes[4][0].y = self->mParts[4]->mModel->mMin.y + y;
    self->mBoxes[4][0].z = self->mParts[4]->mModel->mMin.z + z;
    self->mBoxes[4][1].x = self->mParts[4]->mModel->mMax.x + x - 400.0f;
    self->mBoxes[4][1].y = self->mParts[4]->mModel->mMax.y + y - 200.0f;
    self->mBoxes[4][1].z = self->mParts[4]->mModel->mMax.z + z - 1000.0f;
    x += self->mParts[5]->mModel->x20_.x + self->mParts[15]->mModel->x20_.x;
    y += self->mParts[5]->mModel->x20_.y + self->mParts[15]->mModel->x20_.y;
    z += self->mParts[5]->mModel->x20_.z + self->mParts[15]->mModel->x20_.z;
    self->mHatchBox[0].x = self->mParts[15]->mModel->mMin.x + x;
    self->mHatchBox[0].y = self->mParts[15]->mModel->mMin.y + y;
    self->mHatchBox[0].z = self->mParts[15]->mModel->mMin.z + z;
    self->mHatchBox[1].x = self->mParts[15]->mModel->mMax.x + x;
    self->mHatchBox[1].y = self->mParts[15]->mModel->mMax.y + y;
    self->mHatchBox[1].z = self->mParts[15]->mModel->mMax.z + z;

    BoxMakeWalls(mapBit, flags, &self->mOuterBoxes[0][0], &self->mOuterBoxes[0][1], self->mWalls[0]);
    BoxMakeWalls(mapBit, flags, &self->mOuterBoxes[1][0], &self->mOuterBoxes[1][1], self->mWalls[1]);
    BoxMakeWalls(mapBit, flags, &self->mOuterBoxes[2][0], &self->mOuterBoxes[2][1], self->mWalls[2]);
    BoxMakeWalls(mapBit, flags, &self->mBoxes[4][0], &self->mBoxes[4][1], self->mWalls[3]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[0][0], &self->mBoxes[0][1], self->mFloors[0]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[1][0], &self->mBoxes[1][1], self->mFloors[1]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[4][0], &self->mBoxes[4][1], self->mFloors[2]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[2][0], &self->mBoxes[2][1], self->mFloors[3]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[3][0], &self->mBoxes[3][1], self->mFloors[4]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[0][0], &self->mBoxes[0][1], self->mFloorsBefore[0]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[1][0], &self->mBoxes[1][1], self->mFloorsBefore[1]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[4][0], &self->mBoxes[4][1], self->mFloorsBefore[2]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[2][0], &self->mBoxes[2][1], self->mFloorsBefore[3]);
    BoxMakeFloors(mapBit, 0x3FFE0, &self->mBoxes[3][0], &self->mBoxes[3][1], self->mFloorsBefore[4]);
    self->mControl.mRotation.x = self->mControl.mTurn.x;
    self->mControl.mRotation.y = self->mControl.mTurn.y;
    self->mControl.mRotation.z = self->mControl.mTurn.z;
    gTank = self;
    if (self->mState == 6) {
        return self;
    }

    self->mLeftWay = 999;
    self->mRightWay = 999;
    size.x = (self->mOuterBoxes[0][1].x - self->mOuterBoxes[0][0].x) / 2;
    size.y = (self->mOuterBoxes[0][1].y - self->mOuterBoxes[0][0].y) / 2;
    size.z = (self->mOuterBoxes[0][1].z - self->mOuterBoxes[0][0].z) / 2;
    size.w = 0.0f;
    offset.x = size.x + self->mOuterBoxes[0][0].x;
    offset.y = size.y + self->mOuterBoxes[0][0].y;
    offset.z = size.z + self->mOuterBoxes[0][0].z;
    offset.w = 0.0f;
    size.x -= 755.0f;
    size.y -= 5.0f;
    size.z -= 305.0f;
    TargetInit(&self->mTargets[6].mTarget, 0x1004005, map, 1, &size, &offset);
    TargetSetKind(&self->mTargets[6].mTarget, 0x203E0);
    TargetSetDamage(&self->mTargets[6].mTarget, &self->mTargets[6].mDamage, 1, 30, 0, 30, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[6].mTarget, TankHit, self);

    {
        ModelPart* track = self->mLeft[0].mObject->mParts[0].mModel;

        size.x = (track->mMax.x - track->mMin.x) / 2.0f;
        size.y = (track->mMax.y - track->mMin.y) / 2.0f;
        size.z = (track->mMax.z - track->mMin.z) / 2.0f;
        size.w = 0.0f;
        offset.x = size.x + track->mMin.x - 200.0f;
        offset.y = size.y + track->mMin.y;
        offset.z = size.z + track->mMin.z;
        offset.w = 0.0f;
    }
    size.x -= 100.0f;
    size.y -= 100.0f;
    size.z -= 100.0f;
    TargetInit(&self->mTargets[4].mTarget, 0x42004005, map, 2, &size, &offset);
    TargetSetKind(&self->mTargets[4].mTarget, 1);
    TargetSetDamage(&self->mTargets[4].mTarget, &self->mTargets[4].mDamage, 1, 10000, 0, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[4].mTarget, TankTrackHit, self);
    TargetAdd(&self->mTargets[4].mTarget);
    offset.x = -offset.x;
    TargetInit(&self->mTargets[5].mTarget, 0x42004005, map, 2, &size, &offset);
    TargetSetKind(&self->mTargets[5].mTarget, 1);
    TargetSetDamage(&self->mTargets[5].mTarget, &self->mTargets[5].mDamage, 1, 10000, 0, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[5].mTarget, TankTrackHit, self);
    TargetAdd(&self->mTargets[5].mTarget);

#define HALF_BOX(part)                                                  \
    {                                                                   \
        ModelPart* model = self->mParts[0]->mModel;                     \
                                                                        \
        size2.x = model->mMax.y - model->mMin.y;                        \
        model = self->mParts[part]->mModel;                             \
        size2.y = (model->mMax.y - model->mMin.y) / 2.0f;               \
        size2.z = (model->mMax.z - model->mMin.z) / 2.0f;               \
        size2.w = 0.0f;                                                 \
        offset2.x = 0.0f;                                               \
        offset2.y = size2.y + model->mMin.y;                            \
        offset2.z = size2.z + model->mMin.z;                            \
        offset2.w = 0.0f;                                               \
        size2.x -= 10.0f;                                               \
        size2.y -= 10.0f;                                               \
        size2.z -= 10.0f;                                               \
    }

    HALF_BOX(1)
    TargetInit(&self->mTargets[0].mTarget, 0x1004005, map, 1, &size2, &offset2);
    TargetSetKind(&self->mTargets[0].mTarget, 1);
    TargetSetDamage(&self->mTargets[0].mTarget, &self->mTargets[0].mDamage, 1, 30, 0, 30, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[0].mTarget, TankHit, self);
    HALF_BOX(2)
    TargetInit(&self->mTargets[1].mTarget, 0x1004005, map, 1, &size2, &offset2);
    TargetSetKind(&self->mTargets[1].mTarget, 1);
    TargetSetDamage(&self->mTargets[1].mTarget, &self->mTargets[1].mDamage, 1, 30, 0, 30, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[1].mTarget, TankHit, self);
    /* the next two have the damage of the one before: the game's mistake */
    offset.y = offset2.y;
    size.y = size2.y;
    TargetInit(&self->mTargets[2].mTarget, 0x1004005, map, 1, &size, &offset);
    TargetSetKind(&self->mTargets[2].mTarget, 1);
    TargetSetDamage(&self->mTargets[2].mTarget, &self->mTargets[1].mDamage, 1, 30, 0, 30, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[2].mTarget, TankHit, self);
    offset.x = -offset.x;
    TargetInit(&self->mTargets[3].mTarget, 0x1004005, map, 1, &size, &offset);
    TargetSetKind(&self->mTargets[3].mTarget, 1);
    TargetSetDamage(&self->mTargets[3].mTarget, &self->mTargets[1].mDamage, 1, 30, 0, 30, &lbl_7F493220);
    TargetSetFunc(&self->mTargets[3].mTarget, TankHit, self);

    place.y = 50.0f;
    fn_7F27E314(&self->mBar, "GUNNER 01", 16, 180, 3, self->xc70_, self->xc70_, 0, 30, 10);
    fn_7F27E4C4(&self->mBar, 2);
    fn_7F27E598(&self->mBar, self->mStamina, self->mStamina, 0, 30);
    fn_7F27E0C8(&self->mBar);
    fn_7F27E638(&self->mBar);
    self->x1bfc_ = 0;
    self->x1c00_ = 1;
    TankMakeFloors(self);
    self->mLeftDirection = 0x10;
    self->mRightDirection = 0x10;
    self->mHatchTime = 0;
    self->mHatchShown = 0;
    self->mTrackTime = 0;
    self->x1c04_ = fn_7F1F5448(&self->mLeft[0], &self->mControl, &self->mLeftDirection, 30);
    self->x1c08_ = fn_7F1F5448(&self->mRight[0], &self->mControl, &self->mRightDirection, 30);
    fn_7F1F5440((GroundPrints*)self->x1c04_, 1);
    fn_7F1F5440((GroundPrints*)self->x1c08_, 1);
    self->x1c14_ = fn_7F22DD68(self->mParts[12], &self->mTargets[6].mTarget, &self->mControl);
    self->x1c18_ = 0;
    place.y = 75.0f;
    place.x = 300.0f;
    place.z = 300.0f;
    TargetInit(&self->mTouch.mTarget, 0x42000011, self->mMap, 2, &place, &lbl_7F493220);
    TargetSetDamage(&self->mTouch.mTarget, &self->mTouch.mDamage, 1, self->mLife, self->mLife, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTouch.mTarget, TankGunnerHit, gTank->mMan);
    TargetAdd(&self->mTouch.mTarget);
    TargetSetName(&self->mTouch.mTarget, 0x1A0A);
    return self;
}

/* Inline functions of a header that weren't static: this file's copies serve the whole module. */

s32 RandomUnsigned(s32 range) {
    return (range - 1) & rand();
}

s32 RandomSigned(s32 range) {
    return (rand() & (range * 2 - 1)) - range;
}

#define PI 3.1415927f

s32 AngleCos(s32 angle) {
    return 4096.0f * cosf(2.0f * (PI * angle) / 4096.0f);
}

s32 AngleSin(s32 angle) {
    return 4096.0f * sinf(2.0f * (PI * angle) / 4096.0f);
}

s32 YawOf(s32 x, s32 z) {
    return 4096.0f * Atan2F(x, z) / PI / 2.0f;
}

void TargetAddFlags(Target* target, s32 flags) {
    target->mFlags |= flags;
}


f32 atanf(f32 x) {
    return (f32)atan(x);
}


#ifndef __MWERKS__
#define __frsqrte __builtin_ppc_frsqrte
#endif

f64 sqrt(f64 x) {
    if (x > 0.0) {
        f64 guess = __frsqrte(x);

        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        return x * guess;
    } else if (x == 0.0) {
        return 0.0;
    } else if (x) {
        return NOT_A_NUMBER;
    }
    return INFINITE;
}
