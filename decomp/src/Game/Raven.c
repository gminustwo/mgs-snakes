#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/Mist.h"
#include "Game/Ocelot.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* Vulcan Raven: the actor with his body, his gun and the pack on his back, the targets on them, and the belt of cartridges that hangs between
 * the pack and the gun. */


typedef struct RavenPart {
    Vec4 mSize;                     /* 0x00  w: the part's number */
    Vec4 mOffset;                   /* 0x10 */
} RavenPart;

/* the direction from "to" to "from" as a yaw */
static s32 RavenYawTo(Vec4* to, Vec4* from) {
    Vec4 way;

    VecSubtract(from, to, &way);
    return YawOf(way.x, way.z) & 0xFFF;
}

static void RavenNothing(Raven* self, s32 what) {
}

static void RavenNothingToEnd(Raven* self) {
}

static void RavenMakeFront(Raven* self) {
    Control* control = &self->mControl;
    Vec4 front[2];

    front[0].x = -500.0f;
    front[0].y = 0.0f;
    front[0].z = -1000.0f;
    front[1].x = 500.0f;
    front[1].y = 0.0f;
    front[1].z = -1000.0f;
    TransformMake(&control->mPosition, &control->mRotation);
    TransformPoints(front, front, 2);
    self->x15f0_.mFrom.y = 500;
    self->x15f0_.mFrom.x = 1500;
    self->x15f0_.mTo.y = 500;
    self->x15f0_.mTo.x = 1500;
    self->x15f0_.mFrom.x = front[0].x;
    self->x15f0_.mTo.x = front[1].x;
    self->x15f0_.mFrom.z = front[0].z;
    self->x15f0_.mTo.z = front[1].z;
    fn_7F0688B4(&self->x15f0_, &self->x15f0_);
}

static void RavenReadInts(char* at, s32* to) {
    s32 i = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        to[i++] = ScriptValue(at);
    }
}

static void RavenMakeMark(Raven* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x400, 15000.0f, 1);
}

static Vec4 sFrontCorners[2] = {
    {500.0f, 0.0f, 1000.0f, 0.0f},
    {-500.0f, 0.0f, 1000.0f, 0.0f},
};

static void RavenMakeCorners(Raven* self) {
    Matrix matrix = lbl_7F471C90;
    Vec4 corners[2];

    /* the angles are read as if they were radians, and what follows them too: a mistake of the game's */
    MatrixTurnZ(&matrix, &matrix, ((Vec*)&self->mRotation)->z);
    MatrixTurnY(&matrix, &matrix, ((Vec*)&self->mRotation)->y);
    MatrixTurnX(&matrix, &matrix, ((Vec*)&self->mRotation)->x);
    TransformSet(&matrix);
    TransformPoints(sFrontCorners, corners, 2);
    self->mCorners[0][0] = self->mPlace.x + corners[0].x;
    self->mCorners[3][0] = self->mPlace.x - corners[0].x;
    self->mCorners[0][2] = self->mPlace.z + corners[0].z;
    self->mCorners[3][2] = self->mPlace.z - corners[0].z;
    self->mCorners[1][0] = self->mPlace.x + corners[1].x;
    self->mCorners[2][0] = self->mPlace.x - corners[1].x;
    self->mCorners[1][2] = self->mPlace.z + corners[1].z;
    self->mCorners[2][2] = self->mPlace.z - corners[1].z;
    self->mCorners[0][1] = self->mCorners[1][1] = self->mCorners[2][1] = self->mCorners[3][1] =
        self->mPlace.y - self->mControl.mHeight;
}

static void RavenCallScript(Raven* self) {
    if (self->mLife <= 0) {
        gState->x16c_++;
    }
    if (self->mLife <= 0 || self->mStamina <= 0) {
        ScriptCall(self->mScript, NULL);
    }
}

static void RavenStopSounds(Raven* self);
static void RavenMoveTargets(Raven* self);
static void RavenMoveBelt(Raven* self);

void RavenUpdate(Raven* self) {
    Control* control;
    s32 i, k;

    if (self->mSoundTime != 0) {
        self->mSoundTime--;
    }
    if (gFrames % 4 == 0) {
        fn_7F0688AC(&self->mBody.mObject->mParts[12].mMatrix);
    }
    if (self->mKind != 2) {
        control = &self->mControl;
        MapSetCurrent(self->mMap);
        RavenFrame(self);
        if (self->mDeath == 0) {
            fn_7F04291C(&self->mBody);
            fn_7F023170(control);
            fn_7F0429C4(&self->mBody);
            for (i = 0; i < self->mPack.mBody.mObject->mPartCount; i++) {
                ObjectPart* part = &self->mPack.mBody.mObject->mParts[i];

                for (k = 0; k < self->mBody.mObject->mPartCount; k++) {
                    ObjectPart* own = &self->mBody.mObject->mParts[i];      /* a mistake of the game's: k was meant */

                    if (own->mModel->mName == part->mModel->mName) {
                        part->mMatrix = own->mMatrix;
                    }
                }
            }
            RavenMoveBelt(self);
            RavenMoveTargets(self);
            fn_7F03F67C(self->mWalls, &self->mBody.mObject->mMatrix);
            LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
            LightsAt(&control->mPosition, &self->mGunLighting, &self->mGunBody.mObject->mLights);
            LightsAt(&control->mPosition, &self->mPack.mLighting, &self->mPack.mBody.mObject->mLights);
        }
    }
    gRavenPlace = self->mControl.mPosition;
    if (gState->mLife > 0 && gPlayStopWait == 0) {
        if (self->mDeath == 1) {
            self->mDeath = 2;
        }
        if (self->mDeath == 2) {
            RavenStopSounds(self);
            self->mDeath = 3;
            self->mEndTime = 30;
            if (self->mHidden == 0) {
                HudFlagsSet(0x7033F);
                GameStatus2Set(0x200);
                fn_7F1F3158(0, 255, 255, 255, 1, 0, 20, -1, &lbl_7F493220);
            }
        }
        if (self->mDeath == 3 && self->mEndTime-- < 0) {
            gRavenIsBeaten = self->mDeath;
            ActorEnd(self);
        }
    }
    RavenNothingToEnd(self);
    RavenMakeFront(self);
    if (AngleBetween(self->mControl.mRotation.y, RavenYawTo(&self->mControl.mPosition, &lbl_80580A90)) < 0x400) {
        RavenNothing(self, 0xDF0);
    } else {
        RavenNothing(self, 0xDB0);
    }
}

static s32 RavenMakeControl(Control* control, s32 name, s32 map) {
    s32 result = fn_7F022FB4(control, name, map, 0);

    if (result >= 0) {
        control->x38_[0] = 750.0f;
        control->mHeight = 1049.0f;
        fn_7F023F7C(control, 1200, 450, 500);
        fn_7F023FEC(control);
        fn_7F024034(control);
        fn_7F023FDC(control);
        fn_7F023FCC(control);
        control->x9c_ |= 0x20;
        control->mFlags |= 4;
        control->xb4_ |= 0x2000000;
        fn_7F024060(control, 4);
    }
    return result;
}

static s32 RavenMake(Raven* self, s32 name, s32 map) {
    Control* control;
    Body* body;
    Body* gun;
    char* at;
    s32 values[16];
    s32 i, k;

    self->mMap = map;
    MapSetCurrent(self->mMap);
    self->mVoice = 0;
    self->mSoundTime = 0;
    self->mHidden = ScriptNumber('b', 0);
    at = ScriptFind('s');
    if (at != NULL) {
        self->mKind = ScriptValue(at);
    } else {
        self->mKind = 1;
    }
    if (self->mKind != 2) {
        control = &self->mControl;
        body = &self->mBody;
        if (RavenMakeControl(control, name, map) < 0) {
            return -1;
        }
        fn_7F024060(control, 3);
        fn_7F023F7C(control, 1200, 450, 500);
        fn_7F0688B0(control, 4);
        fn_7F023FEC(control);
        at = ScriptFind('h');
        if (at != NULL) {
            self->mMaxLife = ScriptValue(at);
        } else {
            self->mMaxLife = 90;
        }
        self->mLife = self->mMaxLife;
        self->mMaxStamina = ScriptNumber('f', 50);
        self->mStamina = self->mMaxStamina;
        for (i = 0; i < kRavenGrid; i++) {
            for (k = 0; k < kRavenGrid; k++) {
                self->mGrid[k][i].x = k * 7000 - 10500;
                self->mGrid[k][i].z = i * 6000 - 7500;
            }
        }
        at = ScriptFind('p');
        if (at != NULL) {
            RavenReadInts(at, values);
        }
        self->mAt.x = values[0];
        self->mAt.z = values[1];
        self->mControl.mPosition.x = self->mGrid[self->mAt.x][self->mAt.z].x;
        self->mControl.mPosition.y = 3000.0f;
        self->mControl.mPosition.z = self->mGrid[self->mAt.x][self->mAt.z].z;
        at = ScriptFind('q');
        if (at != NULL) {
            RavenReadInts(at, values);
        }
        self->mTo.x = values[0];
        self->mTo.z = values[1];
        self->mPlace = self->mControl.mPosition;
        self->mRotation = self->mControl.mRotation;
        at = ScriptFind('n');
        if (at != NULL) {
            self->mScript = ScriptValue(at);
        }
        at = ScriptFind('i');
        if (at != NULL) {
            self->x152c_ = ScriptValue(at);
        }
        fn_7F04272C(body, 0xF13B76, 0x1000122);
        fn_7F023E5C(control, body);
        fn_7F042C1C(body, self->mBoneTurns);
        fn_7F042C2C(body, 0, 0xF06949, 0x20000);
        fn_7F042B6C(body, &control->mStep);
        fn_7F042B20(body, &self->mLighting);
        gun = &self->mGunBody;
        fn_7F04272C(gun, 0xF1497E, 0x1000002);
        fn_7F042B20(gun, &self->mGunLighting);
        fn_7F042B74(gun, body, 6);
        fn_7F042C1C(gun, self->mGunTurns);
        ObjectAttach(body->mObject, gun->mObject);
        fn_7F04272C(&self->mPack.mBody, 0xB44798, 0x1000022);
        fn_7F042B20(&self->mPack.mBody, &self->mPack.mLighting);
        fn_7F042B74(&self->mPack.mBody, body, 2);
        ObjectAttach(body->mObject, self->mPack.mBody.mObject);
        RavenStart(self);
        fn_7F04272C(&self->mBelt, 0x6EC254, 0x81000022);
        fn_7F042B20(&self->mBelt, &self->mPack.mLighting);
        RavenMakeCorners(self);
        self->mShadow = ObjectNew(ResourceGet(ResourceId(0x418366, 'k')), 0x20, 0);
        ObjectSetShadow(self->mBody.mObject, self->mShadow);
        MistAddWalker(&self->mControl.mPosition, self->mControl.x40_);
    }
    RavenNothing(self, 0xDF0);
    RavenMakeMark(self);
    return 0;
}

static void RavenStopSounds(Raven* self) {
    if (fn_80051BB0(self->mGunSound, 0, 0)) {
        fn_80050B54(self->mGunSound, 3);
        self->mGunSound = 0;
    }
    if (fn_80051BB0(self->mVoice, 0, 0)) {
        fn_80050B54(self->mVoice, 3);
        self->mVoice = 0;
    }
}

static void RavenPackEnd(RavenPack* pack) {
    TargetEnd(&pack->mTarget);
}

void RavenEnd(Raven* self) {
    u32 i;

    fn_7F2F6F10(&self->mBody);
    RavenStopSounds(self);
    RadarRemove(&self->mMark);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mGunBody);
    fn_7F042AAC(&self->mBelt);
    fn_7F042AAC(&self->mPack.mBody);
    fn_7F27E1C0(&self->mBar);
    AimTargetRemove(&self->mAimTarget);
    TargetEnd(&self->mTarget);
    RavenCallScript(self);
    for (i = 0; i < 4; i++) {
        if (self->mWalls[i] != NULL) {
            fn_7F10C3F0(self->mWalls[i]);
        }
    }
    RavenNothingToEnd(self);
    RavenPackEnd(&self->mPack);
}

static f32 sPackAngle = 0.75f;

static void RavenPackMoveTarget(RavenPack* pack, s32 map) {
    PSMTXRotRad(pack->mMatrix, 'z', sPackAngle);
    PSMTXConcat(pack->mMatrix, (void*)&pack->mBody.mObject->mParts[2].mMatrix, pack->mMatrix);
    pack->mPlace = pack->mBody.mObject->mParts[2].mMatrix.mRow[3];
    TargetSetMatrix(&pack->mTarget, pack->mMatrix, map);
}

static void RavenNothingToMove(Raven* self);

static void RavenMoveTargets(Raven* self) {
    RavenHit* hit = self->mHits;
    Target* target = self->mPartTargets;
    s32 i;

    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    for (i = 0; i < kRavenParts; i++, target++, hit++) {
        TargetSetMatrix(target, hit->mPart, gCurrentMap);
    }
    RavenPackMoveTarget(&self->mPack, self->mMap);
    RavenNothingToMove(self);
}

static void RavenMakeAimTarget(Raven* self) {
    AimTargetSet(&self->mAimTarget, &self->mBody.mObject->mParts[2].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAimTarget, &self->mTarget);
    AimTargetAdd(&self->mAimTarget);
}

static Vec4 sPackSize = {330.0f, 540.0f, 300.0f, 0.0f};
static Vec4 sPackOffset = {30.0f, -30.0f, -500.0f, 0.0f};

static s32 RavenPackMakeTarget(Raven* self, s32 name, u32 map) {
    Target* target = &self->mPack.mTarget;

    TargetInit(target, 0x2014011, map, 2, &sPackSize, &sPackOffset);
    TargetSetDamage(target, &self->mPack.mDamage, 1, self->mMaxLife, self->mMaxStamina, 0, &lbl_7F493220);
    TargetSetFunc(target, RavenPackHitFunc, &self->mPack);
    TargetAdd(target);
    return 0;
}

static void RavenNothingToMove(Raven* self) {
}

static s32 RavenReturn1(Raven* self) {
    return 1;
}

static RavenPart sRavenParts[kRavenParts] = {
    {{96.0f, 126.0f, 96.0f, 12.0f}, {0.0f, 0.0f, 50.0f, 0.0f}},
    {{50.0f, 65.0f, 165.0f, 2.0f}, {100.0f, 100.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 4.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 275.0f, 65.0f, 5.0f}, {0.0f, -160.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 8.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 275.0f, 65.0f, 9.0f}, {0.0f, -160.0f, 0.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 13.0f}, {-10.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 14.0f}, {-20.0f, -250.0f, -20.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 17.0f}, {-10.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 18.0f}, {-20.0f, -250.0f, -20.0f, 0.0f}},
    {{210.0f, 350.0f, 150.0f, 1.0f}, {0.0f, 50.0f, 0.0f, 0.0f}},
};
static Vec4 sBodySize = {450.0f, 920.0f, 450.0f, 0.0f};
static Vec4 sBodyOffset = {0.0f, -180.0f, 0.0f, 0.0f};

static s32 RavenMakeTargets(Raven* self, s32 name, s32 map) {
    RavenHit* hit;
    Target* target = &self->mTarget;
    Target* targets;
    RavenPart* part = sRavenParts;
    s32 i;

    TargetInit(target, 0x2250215, map, 2, &sBodySize, &sBodyOffset);
    TargetSetDamage(target, &self->mDamage, 1, self->mMaxLife, self->mMaxStamina, 0, &lbl_7F493220);
    TargetSetFunc(target, RavenHitFunc, &self->mHits[kRavenParts - 1]);
    TargetAdd(target);
    RavenReturn1(self);
    targets = self->mPartTargets;
    hit = self->mHits;
    TargetAddParts(target, targets, kRavenParts, 0);
    for (i = 0; i < kRavenParts; i++, targets++, part++, hit++) {
        hit->mPart = &self->mBody.mObject->mParts[(s32)part->mSize.w];
        hit->mRaven = self;
        hit->mNumber = part->mSize.w;
        TargetInit(targets, 0x2014011, map, 2, &part->mSize, &part->mOffset);
        TargetSetKind(targets, 0);
        TargetSetDamage(targets, &self->mDamage, 1, self->mMaxLife, self->mMaxStamina, 0, &lbl_7F493220);
        TargetSetFunc(targets, RavenPartHitFunc, hit);
    }
    return 0;
}

static void RavenMakeWalls(Raven* self, s32 map);

static s32 RavenInitTargets(Raven* self, s32 name, s32 map) {
    s32 result = RavenMakeTargets(self, name, map);

    RavenPackMakeTarget(self, name, map);
    RavenMakeAimTarget(self);
    RavenMakeWalls(self, map);
    return result;
}

static s32 RavenInit(Raven* self, s32 name, s32 map) {
    gRavenIsBeaten = 0;
    return RavenMake(self, name, map) < 0 ? -1 : 0;
}

void* NewRaven(s32 name, s32 map) {
    Raven* self = ActorNew(5, 0x2000, sizeof(Raven), 0);
    Vec4 at;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RavenUpdate, (ActorFunc)RavenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RavenInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (RavenInitTargets(self, name, map) < 0) {
            return NULL;
        }
    }
    at.x = 0.0f;
    at.y = -30.0f;
    at.z = 130.0f;
    at.w = 1.0f;
    fn_7F2C5C9C(self, 0x3A63D5, &self->mBody, 12, &at, 200, 0);
    return self;
}

s32 RavenSetGun(Raven* self, s32 gun) {
    s32 before = self->mGun;

    self->mGun = gun;
    return before;
}

/* Four walls around his feet: one on each side. */
static void RavenMakeWalls(Raven* self, s32 map) {
    s32 from[4], to[4];
    s32 grounds = MapsGrounds(map);

    from[1] = -825;
    from[3] = 1550;
    to[1] = -825;
    to[3] = 1550;
    from[0] = -150;
    from[2] = 150;
    to[0] = 150;
    to[2] = 150;
    self->mWalls[0] = fn_7F10C1C8(grounds, from, to, 0x37EE0);
    from[0] = -150;
    from[2] = 150;
    to[0] = -150;
    to[2] = -150;
    self->mWalls[1] = fn_7F10C1C8(grounds, from, to, 0x37EE0);
    from[0] = -150;
    from[2] = -150;
    to[0] = 150;
    to[2] = -150;
    self->mWalls[2] = fn_7F10C1C8(grounds, from, to, 0x37EE0);
    from[0] = 150;
    from[2] = -150;
    to[0] = 150;
    to[2] = 150;
    self->mWalls[3] = fn_7F10C1C8(grounds, from, to, 0x37EE0);
    fn_7F03F67C(self->mWalls, &self->mBody.mObject->mMatrix);
}

static void VecBetween(Vec4* from, Vec4* to, Vec4* out, f32 share) {
    out->x = (to->x - from->x) * share + from->x;
    out->y = (to->y - from->y) * share + from->y;
    out->z = (to->z - from->z) * share + from->z;
}

/* A point of the curve that begins at "from" towards "by1" and comes to "to" from "by2". */
static void CurvePoint(Vec4* from, Vec4* to, Vec4* by1, Vec4* by2, Vec4* out, f32 share) {
    Vec4 a, b, c;

    VecBetween(from, by1, &a, share);
    VecBetween(by2, to, &b, share);
    VecBetween(by1, by2, &c, share);
    VecBetween(&a, &c, &a, share);
    VecBetween(&c, &b, &b, share);
    VecBetween(&a, &b, out, share);
    out->w = 1.0f;
}

static Vec4 sBeltFromPack = {-700.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sBeltFromGun = {-1000.0f, -800.0f, 800.0f, 0.0f};
static Vec4 sBeltPack = {150.0f, -400.0f, -250.0f, 0.0f};
static Vec4 sBeltGun = {-375.0f, -300.0f, -575.0f, 0.0f};
static Vec4 sBeltHand = {-600.0f, 0.0f, -200.0f, 0.0f};
static f32 sBeltPull = 300.0f;
static s32 sBeltParts = 17;

/* Two curves side by side; the parts of the belt lie on the first one and look at the second. */
static void RavenMoveBelt(Raven* self) {
    Mtx turn, matrix, inverse;
    Vec4 hand;
    Vec4 sideFrom;
    Vec4 sideTo;
    Vec4 sideBy1, sideBy2, side;
    Vec4 from;
    Vec4 to;
    Vec4 at, next;
    Vec4 by1, by2;
    Vec up;
    Vec way;
    f32 length, low;
    s32 i;

    from = sBeltPack;
    to = sBeltGun;
    sideFrom = from;
    sideTo = to;
    sideFrom.z += 200.0f;
    sideTo.x += 200.0f;
    sideTo.y += 200.0f;
    TransformSet(&self->mBody.mObject->mParts[15].mMatrix);
    TransformPoints(&sBeltHand, &hand, 1);
    by1.x = sBeltFromPack.x + sBeltPack.x;
    by1.y = sBeltFromPack.y + sBeltPack.y;
    by1.z = sBeltFromPack.z + sBeltPack.z;
    by2.x = sBeltFromGun.x + sBeltGun.x;
    by2.y = sBeltFromGun.y + sBeltGun.y;
    by2.z = sBeltFromGun.z + sBeltGun.z;
    sideBy1.x = sBeltFromPack.x + sideFrom.x;
    sideBy1.y = sBeltFromPack.y + sideFrom.y;
    sideBy1.z = sBeltFromPack.z + sideFrom.z;
    sideBy2.x = sBeltFromGun.x + sideTo.x;
    sideBy2.y = sBeltFromGun.y + sideTo.y;
    sideBy2.z = sBeltFromGun.z + sideTo.z;
    TransformSet(&self->mBody.mObject->mParts[6].mMatrix);
    TransformPoints(&by1, &by1, 1);
    TransformPoints(&from, &from, 1);
    TransformPoints(&sideBy1, &sideBy1, 1);
    TransformPoints(&sideFrom, &sideFrom, 1);
    TransformSet(&self->mPack.mBody.mObject->mParts[2].mMatrix);
    TransformPoints(&by2, &by2, 1);
    TransformPoints(&to, &to, 1);
    TransformPoints(&sideBy2, &sideBy2, 1);
    TransformPoints(&sideTo, &sideTo, 1);
    way.x = hand.x - to.x;
    way.y = hand.y - to.y;
    way.z = hand.z - to.z;
    length = SqrtAbs(way.x * way.x + way.y * way.y + way.z * way.z);
    way.x /= length;
    way.y /= length;
    way.z /= length;
    way.x *= sBeltPull;
    way.y *= sBeltPull;
    way.z *= sBeltPull;
    by2.x += way.x;
    by2.y += way.y;
    by2.z += way.z;
    sideBy2.x += way.x;
    sideBy2.y += way.y;
    sideBy2.z += way.z;
    low = to.y - 768.0f;
    by1.y -= low;
    sideBy1.y -= low;
    PSMTXRotRad(turn, 'Y', 1.5707964f);
    for (i = 0; i <= sBeltParts; i++) {
        CurvePoint(&from, &to, &by1, &by2, &at, (f32)i / (f32)sBeltParts);
        CurvePoint(&from, &to, &by1, &by2, &next, (f32)(i + 1) / (f32)sBeltParts);
        CurvePoint(&sideFrom, &sideTo, &sideBy1, &sideBy2, &side, (f32)i / (f32)sBeltParts);
        up.x = side.x - at.x;
        up.y = side.y - at.y;
        up.z = side.z - at.z;
        if (0.0f != up.x || 0.0f != up.y || 0.0f != up.z) {
            C_MTXLookAt(matrix, (Vec*)&at, &up, (Vec*)&next);
            PSMTXInverse(matrix, inverse);
            PSMTXConcat(inverse, turn, matrix);
            fn_7F114E84(matrix, &self->mBelt.mObject->mParts[sBeltParts - i].mMatrix);
        } else {
            self->mBelt.mObject->mParts[sBeltParts - i].mMatrix.mRow[3].x = at.x;
            self->mBelt.mObject->mParts[sBeltParts - i].mMatrix.mRow[3].y = at.y;
            self->mBelt.mObject->mParts[sBeltParts - i].mMatrix.mRow[3].z = at.z;
        }
    }
}

s32 RavenSay(s32 unused, s32 volume, s32 sound) {
    return SoundStartWith(sound, volume, NULL, 0, 0);
}
