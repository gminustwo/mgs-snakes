#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A box with four flaps that hang from it and swing when they are shot. All its sides keep the holes of the bullets. */

enum { kFlaps = 4, kSides = 9, kHoles = 128, kHolePieces = 8, kHoleCorners = 4 };

/* the weapons that make a hole */
#define kHoleKinds 0x800000004801ELL

#define kHalfTurn 3.1415937f
#define kWholeTurn (2.0f * kHalfTurn)

typedef struct HungFlaps {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mMap;                       /* 0x0034 */
    s32 mShake;                     /* 0x0038  frames */
    Target mTarget;                 /* 0x0040  all of it; its parts are the sides */
    Target mSides[kSides];          /* 0x0100  the flaps first */
    Vec4 mPlaces[kSides];           /* 0x07C0  of the sides, seen from what they hang on */
    Angles mAngles[kSides];         /* 0x0850 */
    Vec4 mTurns[kSides];            /* 0x0898  the model's parts, in radians; the flaps are 1 to 4 */
    Matrix mMatrices[kSides];       /* 0x0928  where the sides are */
    Matrix mPlace;                  /* 0x0B68  without the shaking */
    f32 mRest[kFlaps];              /* 0x0BA8  the angle a flap hangs at */
    f32 mPhases[kFlaps];            /* 0x0BB8 */
    f32 mSwings[kFlaps];            /* 0x0BC8  how far they swing */
    s32 mIsHit[kFlaps];             /* 0x0BD8 */
    Object* mObject;                /* 0x0BE8 */
    Lighting mLighting;             /* 0x0BEC */
    s32 mHoleCount;                 /* 0x0C6C */
    s32 mNextHole;                  /* 0x0C70  the oldest one is replaced */
    s32 mHoleSides[kHoles];         /* 0x0C74  which side each one is in */
    Vec4 mHoles[kHoles][kHoleCorners];      /* 0x0E74  seen from that side */
    Prim* mPrim;                    /* 0x2E74 */
    s32 mHasNoAngles;               /* 0x2E78  the script didn't say how the flaps hang */
} HungFlaps;
CHECK_OFFSETOF(HungFlaps, mPrim, 0x2E74);
CHECK_SIZEOF(HungFlaps, 0x2E80);

#define SET_CORNER(corner, a, b, c) \
    (corner).x = (a);               \
    (corner).y = (b);               \
    (corner).z = (c)

#define COUNT_HOLE(self)                    \
    self->mNextHole++;                      \
    if (self->mNextHole >= kHoles) {        \
        self->mNextHole = 0;                \
    }                                       \
    self->mHoleCount++;                     \
    if (self->mHoleCount >= kHoles) {       \
        self->mHoleCount = kHoles;          \
    }

/* Every hit makes a hole on both faces of a side. */
static void HungFlapsHit(Target* attack, Target* target, void* data) {
    HungFlaps* self = data;
    s32 i;
    s32 isHit = 0;
    s32 number;
    Vec4* hole;
    Matrix matrix;
    Vec4 at;

    if (target->mHit & 1) {
        for (i = 0; i < kSides; i++) {
            if (&self->mSides[i] == target && (target->mKind & kHoleKinds)) {
                isHit = 1;
                SoundPlayAt(0x21B, &target->x80_, 1);
                MatrixInvertTo(&matrix, &self->mMatrices[i]);
                TransformSet(&matrix);
                TransformPoints(&target->x80_, &at, 1);
                number = self->mNextHole;
                self->mHoleSides[number] = i;
                hole = self->mHoles[number];
                SET_CORNER(hole[0], at.x, 30.0f + at.y, at.z - 30.0f);
                SET_CORNER(hole[1], at.x, 30.0f + at.y, 30.0f + at.z);
                SET_CORNER(hole[2], at.x, at.y - 30.0f, at.z - 30.0f);
                SET_CORNER(hole[3], at.x, at.y - 30.0f, 30.0f + at.z);
                COUNT_HOLE(self);
                /* the game's mistake: hole goes past the end after the last one */
                self->mHoleSides[self->mNextHole] = i;
                if (at.x > 0.0f) {
                    SET_CORNER(hole[4], at.x - 14.0f, 30.0f + at.y, at.z - 30.0f);
                    SET_CORNER(hole[5], at.x - 14.0f, 30.0f + at.y, 30.0f + at.z);
                    SET_CORNER(hole[6], at.x - 14.0f, at.y - 30.0f, at.z - 30.0f);
                    SET_CORNER(hole[7], at.x - 14.0f, at.y - 30.0f, 30.0f + at.z);
                } else {
                    SET_CORNER(hole[4], 14.0f + at.x, 30.0f + at.y, at.z - 30.0f);
                    SET_CORNER(hole[5], 14.0f + at.x, 30.0f + at.y, 30.0f + at.z);
                    SET_CORNER(hole[6], 14.0f + at.x, at.y - 30.0f, at.z - 30.0f);
                    SET_CORNER(hole[7], 14.0f + at.x, at.y - 30.0f, 30.0f + at.z);
                }
                COUNT_HOLE(self);
                if (i < kFlaps) {
                    self->mPhases[i] = kWholeTurn * Random01();
                    self->mSwings[i] = kHalfTurn * RandomBothWays();
                    self->mIsHit[i] = 1;
                }
            }
        }
    }
    if (isHit) {
        self->mShake = 4;
    }
}

#define SET_BOX(a, b, c, d, e, f)   \
    size.x = a;                     \
    size.y = b;                     \
    size.z = c;                     \
    offset.x = d;                   \
    offset.y = e;                   \
    offset.z = f

static void HungFlapsInitTargets(HungFlaps* self) {
    s32 i;
    Vec4 size;
    Vec4 offset;

    SET_BOX(1000.0f, 350.0f, 1000.0f, 0.0f, 350.0f, 0.0f);
    TargetInit(&self->mTarget, 0x2061001, 0, 3, &size, &offset);
    TargetAdd(&self->mTarget);
    for (i = 0; i < kSides; i++) {
        switch (i) {
        case 0:
            SET_BOX(7.0f, 107.0f, 232.0f, -3.5f, -125.0f, 0.0f);
            break;
        case 4:
            SET_BOX(7.0f, 107.0f, 232.0f, 3.5f, -175.0f, 0.0f);
            break;
        case 1:
            SET_BOX(7.0f, 107.0f, 232.0f, -3.5f, -125.0f, 0.0f);
            break;
        case 5:
            SET_BOX(7.0f, 107.0f, 232.0f, 3.5f, -175.0f, 0.0f);
            break;
        case 2:
            SET_BOX(7.0f, 82.0f, 482.0f, -3.5f, -100.0f, 0.0f);
            break;
        case 6:
            SET_BOX(7.0f, 107.0f, 482.0f, 3.5f, -175.0f, 0.0f);
            break;
        case 3:
            SET_BOX(7.0f, 82.0f, 482.0f, -3.5f, -100.0f, 0.0f);
            break;
        case 7:
            SET_BOX(7.0f, 107.0f, 482.0f, 3.5f, -175.0f, 0.0f);
            break;
        case 8:
            SET_BOX(7.0f, 232.0f, 482.0f, -3.5f, 0.0f, 0.0f);
            break;
        }
        TargetInit(&self->mSides[i], 0x2015001, 0, 3, &size, &offset);
        TargetSetFunc(&self->mSides[i], HungFlapsHit, self);
    }
    TargetAddParts(&self->mTarget, self->mSides, kSides, 0);
}

#define WRAP(angle)                 \
    if (angle > kHalfTurn) {        \
        angle -= kWholeTurn;        \
    }

static void HungFlapsUpdate(HungFlaps* self) {
    f32* swing;
    s32 i;
    f32* phase;
    Matrix* place;
    Vec4* turn;
    Vec4* offset;
    Angles* angles;
    Matrix* part;
    f32* rest;
    Target* side;
    Vec4* hole;
    Vec4* point;
    s32 isHit;
    f32 angle;
    Matrix matrix;
    Vec4 move;
    Angles shake;

    self->mPrim->mBuffer ^= 1;
    LightsAt(&self->mObject->mMatrix.mRow[3], &self->mLighting, &self->mObject->mLights);
    swing = self->mSwings;
    for (i = 0; i < kFlaps; i++) {
        if (0.0f != *swing) {
            break;
        }
        swing++;
    }
    if (i == kFlaps) {
        return;
    }
    if (self->mShake > 0) {
        TransformSet(&self->mPlace);
        move.x = 5.0f * RandomBothWays();
        move.y = 10.0f * Random01();
        move.z = 5.0f * RandomBothWays();
        shake.x = (Random() & 0xF) - 8;
        shake.y = (Random() & 0xF) - 8;
        shake.z = (Random() & 0xF) - 8;
        TransformMove(&move);
        TransformTurn(&shake);
        TransformGet2(&matrix);
        self->mShake--;
    } else {
        matrix = self->mPlace;
    }
    self->mObject->mMatrix = matrix;
    self->mObject->mParts[0].mMatrix = matrix;
    TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap = self->mMap);
    isHit = 0;
    for (i = 0; i < kFlaps; i++) {
        if (self->mIsHit[i]) {
            isHit = 1;
            break;
        }
    }
    if (isHit) {
        phase = self->mPhases;
        swing = self->mSwings;
        for (i = 0; i < kFlaps; i++) {
            if (self->mIsHit[i]) {
                self->mIsHit[i] = 0;
            } else {
                *phase = kWholeTurn * Random01();
                *swing = 0.6f * (kHalfTurn * RandomBothWays());
            }
            phase++;
            swing++;
        }
    }
    phase = self->mPhases;
    swing = self->mSwings;
    rest = self->mRest;
    place = self->mMatrices;
    offset = self->mPlaces;
    angles = self->mAngles;
    side = self->mSides;
    turn = &self->mTurns[1];
    part = &self->mObject->mParts[1].mMatrix;
    for (i = 0; i < kSides; i++) {
        if (i < kFlaps) {
            angle = *swing * cosf(*phase) + *rest;
            if (angle < 0.0f) {
                angle = 0.0f;
                *phase = kWholeTurn - *phase;
                *swing *= 0.8f;
            } else if (angle > kWholeTurn) {
                angle = kWholeTurn;
                *phase = kWholeTurn - *phase;
                *swing *= 0.8f;
            }
            if (i == 0) {
                turn->x = kWholeTurn - angle;
                WRAP(turn->x);
            } else if (i == 1) {
                turn->x = angle;
                WRAP(turn->x);
            } else if (i == 2) {
                turn->z = kWholeTurn - angle;
                WRAP(turn->z);
            } else if (i == 3) {
                turn->z = angle;
                WRAP(turn->z);
            }
            *phase += kHalfTurn / 16.0f;
            *swing *= 0.95f;
            TransformSet(part);
            swing++;
            rest++;
            phase++;
            turn++;
            part = (Matrix*)((ObjectPart*)part + 1);
        } else {
            TransformSet(&matrix);
        }
        TransformMove(offset);
        TransformTurn(angles);
        TransformGet2(place);
        TargetSetMatrix(side, place, gCurrentMap = self->mMap);
        offset++;
        angles++;
        place++;
        side++;
    }
    hole = self->mHoles[0];
    i = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[i];
    if (self->mHoleCount) {
        for (i = 0; i < self->mHoleCount; i++) {
            TransformSet(&self->mMatrices[self->mHoleSides[i]]);
            TransformPoints(hole, point, kHoleCorners);
            hole += kHoleCorners;
            point += kHoleCorners;
        }
    }
}

static void HungFlapsEnd(HungFlaps* self) {
    s32 i;

    self->mPrim = fn_7F1C6BB4(self->mPrim);
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (&self->mTarget != NULL) {
        TargetEnd(&self->mTarget);
    }
    for (i = 0; i < kSides; i++) {
        if (&self->mSides[i] != NULL) {
            TargetEnd(&self->mSides[i]);
        }
    }
}

#define CLEAR_POINT(n)          \
    point[n].x = 0.0f;          \
    point[n].y = 0.0f;          \
    point[n].z = 0.0f;          \
    other[n] = point[n]

#define SET_VERTEX(n, tu, tv, flags)                    \
    vertex[n].u = otherVertex[n].u = tu;                \
    vertex[n].v = otherVertex[n].v = tv;                \
    vertex[n].q = otherVertex[n].q = 0x1000;            \
    vertex[n].mFlags = otherVertex[n].mFlags = flags;   \
    vertex[n].r = otherVertex[n].r = 0x40;              \
    vertex[n].g = otherVertex[n].g = 0x40;              \
    vertex[n].b = otherVertex[n].b = 0x40;              \
    vertex[n].a = otherVertex[n].a = 0x80

static s32 HungFlapsMakePrim(HungFlaps* self, Prim* prim, Texture* texture) {
    Vec4* point; Vec4* other;
    PrimVertex* vertex; PrimVertex* otherVertex;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    other = prim->mPoints[1];
    for (i = 0; i < kHolePieces; i++) {
        for (k = 0; k < kHoles / kHolePieces; k++) {
            CLEAR_POINT(0);
            CLEAR_POINT(1);
            CLEAR_POINT(2);
            CLEAR_POINT(3);
            point += kHoleCorners;
            other += kHoleCorners;
        }
    }
    vertex = prim->mVertices[0];
    otherVertex = prim->mVertices[1];
    for (i = 0; i < kHolePieces; i++) {
        for (k = 0; k < kHoles / kHolePieces; k++) {
            SET_VERTEX(0, 0, 0, 0x8FFF);
            SET_VERTEX(1, 0x1000, 0, 0x8FFF);
            SET_VERTEX(2, 0, 0x1000, 0xFFF);
            SET_VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex += kHoleCorners;
            otherVertex += kHoleCorners;
        }
    }
    return 1;
}

#define SET_SIDE(n, a, b, c, d, e, f)   \
    self->mPlaces[n].x = a;             \
    self->mPlaces[n].y = b;             \
    self->mPlaces[n].z = c;             \
    self->mAngles[n].x = d;             \
    self->mAngles[n].y = e;             \
    self->mAngles[n].z = f

static s32 HungFlapsInit(HungFlaps* self, s32 name, s32 map) {
    s32 i;
    f32* swing;
    char* at;
    Texture* texture;
    Prim* prim;
    Ints4 numbers;
    Vec4 place;
    Angles angles;

    self->mName = name;
    self->mMap = map;
    swing = self->mSwings;
    for (i = 0; i < kFlaps; i++) {
        *swing++ = 0.0001f;
    }
    at = ScriptFind('p');
    if (at != NULL) {
        ScriptInts(at, &numbers.x);
        place.x = numbers.x;
        place.y = numbers.y;
        place.z = numbers.z;
    } else {
        return -1;
    }
    at = ScriptFind('r');
    if (at != NULL) {
        ScriptShorts(at, &angles.x);
    } else {
        return -1;
    }
    self->mHasNoAngles = 0;
    if (ScriptFind('a') != NULL) {
        self->mRest[0] = kWholeTurn * ScriptNextNumber() / 4096.0f;
        self->mRest[1] = kWholeTurn * ScriptNextNumber() / 4096.0f;
        self->mRest[2] = kWholeTurn * ScriptNextNumber() / 4096.0f;
        self->mRest[3] = kWholeTurn * ScriptNextNumber() / 4096.0f;
    } else {
        self->mHasNoAngles = 1;
        self->mRest[0] = 1.5f * kHalfTurn;
        self->mRest[1] = 1.5f * kHalfTurn;
        self->mRest[2] = 1.5f * kHalfTurn;
        self->mRest[3] = 1.5f * kHalfTurn;
    }
    self->mObject = ObjectNew(ResourceGet(ResourceId(0x3591CF, 'k')), 1, 0);
    self->mObject->mTurns = (Angles*)self->mTurns;
    ObjectShow(self->mObject);
    ObjectUseTextures(self->mObject, map);
    TransformMake(&place, &angles);
    TransformGet2(&self->mPlace);
    TransformToObject(self->mObject);
    LightsAt(&place, &self->mLighting, &self->mObject->mLights);
    ObjectSetLighting(self->mObject, &self->mLighting);
    self->mObject->mFlags &= ~(3 * kObjectNotIn);
    SET_SIDE(0, 0.0f, 0.0f, 0.0f, 0, 0x400, 0);
    SET_SIDE(1, 0.0f, 0.0f, 0.0f, 0, 0xC00, 0);
    SET_SIDE(2, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    SET_SIDE(3, 0.0f, 0.0f, 0.0f, 0, 0x800, 0);
    SET_SIDE(4, 0.0f, 300.0f, 500.0f, 0, 0x400, 0);
    SET_SIDE(5, 0.0f, 300.0f, -500.0f, 0, 0xC00, 0);
    SET_SIDE(6, -250.0f, 300.0f, 0.0f, 0, 0, 0);
    SET_SIDE(7, 250.0f, 300.0f, 0.0f, 0, 0x800, 0);
    SET_SIDE(8, 0.0f, 7.0f, 0.0f, 0, 0, 0x400);
    for (i = 0; i < kFlaps; i++) {
        self->mIsHit[i] = 0;
    }
    HungFlapsInitTargets(self);
    self->mNextHole = 0;
    self->mHoleCount = 0;
    texture = TextureFind(0xE2882B);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimStrip | 0x10000, kHolePieces, kHoles / kHolePieces * kHoleCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    HungFlapsMakePrim(self, prim, texture);
    self->mShake = 0;
    return 0;
}

void* NewHungFlaps(s32 name, s32 map) {
    HungFlaps* self = ActorNew(6, kActorNoLowMemory, sizeof(HungFlaps), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HungFlapsUpdate, (ActorFunc)HungFlapsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HungFlapsInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
