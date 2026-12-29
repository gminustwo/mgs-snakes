#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Jeep.h"
#include "Game/JeepChase.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Raven.h"
#include "Game/RoadGate.h"
#include "Game/StreamPlayer.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* The tunnel that Snake flees through: 16 pieces of 4000 mm that come towards him, those that are behind him are put in front again. The
 * tunnel bends: each piece is slanted, and its walls and floors for shots are made anew in every frame. */

enum {
    kPieces = 16,
    kPieceLength = 4000,
    kPieceKinds = 11,
    kPieceFar = 10,                 /* the simple model that the first kind has far away */
    kWallsMost = 48,
    kFloorsMost = 24,
    kSlots = 5                      /* pieces with walls */
};

/* A piece's flags */
enum {
    kPieceTurned = 2                /* bent when it was put in front: its floors need their direction worked out */
};

/* What the stage's file has of a piece: rectangles of floor, walls from one point to another. */
typedef struct FloorShape {
    Angles mCorners[2];             /* 0x00  not angles: places */
    u8 x10_[0x10];
} FloorShape;
CHECK_SIZEOF(FloorShape, 0x20);

typedef struct WallShape {
    Angles mBottom;                 /* 0x00  only y is used, */
    Angles mTop;                    /* 0x08  and here */
    Angles* mEnds;                  /* 0x10  two */
    s32 mKinds[3];                  /* 0x14  from the first one on: two for each wall */
} WallShape;
CHECK_SIZEOF(WallShape, 0x20);

typedef struct PieceShape {
    u8 x00_[0x14];
    u16 mWallCount;                 /* 0x14 */
    u16 mFloorCount;                /* 0x16 */
    u8 x18_[8];
    WallShape* mWalls;              /* 0x20 */
    FloorShape* mFloors;            /* 0x24 */
} PieceShape;

typedef struct PieceGround {
    u8 x00_[0x54];
    PieceShape* mShape;             /* 0x54 */
} PieceGround;

typedef struct PieceFile {
    u8 x00_[0x3C];
    PieceGround* mGround;           /* 0x3C */
} PieceFile;

typedef struct PieceKind {
    Model* mModel;                  /* 0x00 */
    LightResource* mLights;         /* 0x04 */
    PieceFile* mFile;               /* 0x08 */
    PieceGround* mGround;           /* 0x0C */
    Object* mObject;                /* 0x10  never shown (a guess: so that the model is ready) */
    s32 x14_, x18_;
} PieceKind;
CHECK_SIZEOF(PieceKind, 0x1C);

typedef struct Piece {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mBend;                     /* 0x10  half of how far its end is off its middle; z: -2000 */
    Vec4 mSlant;                    /* 0x20  the same for its matrix, 4096 is 45 degrees */
    Object* mObject;                /* 0x30 */
    LightResource* mLights;         /* 0x34 */
    PieceGround* mGround;           /* 0x38 */
    s32 mFlags;                     /* 0x3C */
    s32 mEvent;                     /* 0x40 */
    s32 mEventToo;                  /* 0x44 */
} Piece;
CHECK_SIZEOF(Piece, 0x48);

/* A wall or floor that shots can hit, and the numbers it is made from. */
typedef struct RoadFloor {
    u8 x00_[0x40];
    Ints4 mCorners[4];              /* 0x40  the first three's w: where it faces, 256 is 1 */
    Ints4 mMin;                     /* 0x80 */
    Ints4 mMax;                     /* 0x90 */
    u8 xa0_[0xC0];
} RoadFloor;
CHECK_SIZEOF(RoadFloor, 0x160);

typedef struct RoadWall {
    u8 x00_[0x20];
    Ints4 mEnds[2];                 /* 0x20  w: its height */
    u8 x40_[0xC0];
} RoadWall;
CHECK_SIZEOF(RoadWall, 0x100);

typedef struct RoadSlot {
    u8 mIsUsed;                     /* 0x0 */
    MovingWall* mWall;              /* 0x4 */
} RoadSlot;
CHECK_SIZEOF(RoadSlot, 0x8);

/* How the tunnel goes on. */
typedef struct RoadPart {
    s16 mKind;                      /* 0x0  of its pieces, -1: from the start again */
    s16 mCount;                     /* 0x2  below 0: until Liquid was beaten as often as it takes */
    s16 mBendX, mBendY;             /* 0x4 */
    s16 mStepX, mStepY;             /* 0x8  so much more each piece */
    s16 mEventAt;                   /* 0xC  after so many pieces */
    s16 mEvent;                     /* 0xE */
} RoadPart;
CHECK_SIZEOF(RoadPart, 0x10);

typedef struct NextPiece {
    s32 mKind;                      /* 0x0 */
    s32 mBendX, mBendY;             /* 0x4 */
    s32 mEvent;                     /* 0xC */
} NextPiece;

typedef struct JeepRoad {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    s32 mMap;                       /* 0x0020 */
    s32 mName;                      /* 0x0024 */
    Matrix x28_;                    /* 0x0028  0 */
    PieceKind mKinds[kPieceKinds];  /* 0x0068 */
    Piece mPieces[kPieces];         /* 0x019C */
    Object* mFar[kPieces];          /* 0x061C  the simple model for each piece */
    struct RoadGround* mGround;     /* 0x065C */
    RoadFloor* mFloorNext;          /* 0x0660 */
    u8 x664_[0xC];
    RoadFloor mFloorData[24];       /* 0x0670 */
    RoadWall* mWallNext;            /* 0x2770 */
    u8 x2774_[0xC];
    RoadWall mWallData[48];         /* 0x2780 */
    s32 mLightsBefore;              /* 0x5780 */
    u64* mLightCount;               /* 0x5784  the lights come after it */
    s32 mBendX, mBendY;             /* 0x5788 */
    s32 mPartLeft;                  /* 0x5790  pieces */
    s32 mEventLeft;                 /* 0x5794  pieces */
    RoadPart* mPart;                /* 0x5798 */
    s32 x579c_, x57a0_, x57a4_;
    s32 mLast;                      /* 0x57A8  the piece that was put in front last */
    s32 mScript1;                   /* 0x57AC  functions of the stage's script, called when the road says so */
    s32 mScript2;                   /* 0x57B0 */
    s32 mScriptEnd;                 /* 0x57B4 */
    s32 x57b8_;
    s32 mFileNames[kPieceKinds];    /* 0x57BC */
    RoadSlot mWalls[kSlots][kWallsMost];        /* 0x57E8 */
    RoadSlot mFloors[kSlots][kFloorsMost];      /* 0x5F68 */
    s32 mSecondWay;                 /* 0x6328 */
    s32 mScript3;                   /* 0x632C */
} JeepRoad;
CHECK_OFFSETOF(JeepRoad, mPieces, 0x19C);
CHECK_OFFSETOF(JeepRoad, mFloorData, 0x670);
CHECK_OFFSETOF(JeepRoad, mWallNext, 0x2770);
CHECK_OFFSETOF(JeepRoad, mFileNames, 0x57BC);
CHECK_OFFSETOF(JeepRoad, mFloors, 0x5F68);
CHECK_SIZEOF(JeepRoad, 0x6330);

/* Maps (Game/Ground.h) of a file, as far as it is used here. */
typedef struct RoadGround {
    s32 x0_;
    struct {
        u8 x00_[0x58];
        struct {
            u8 x00_[0xC];
            s32 xc_, x10_;
        }* x58_;
    }* mGrounds;                    /* 0x4 */
} RoadGround;


void fn_7F0DC234(void);

static s32 PieceFileId(s32 name);
static void RoadLoad(JeepRoad* self);
static Object* RoadObjectNew(s32 kind, JeepRoad* self);
static void RoadObjectEnd(Object* object);
static void RoadFreeWalls(JeepRoad* self, s32 slot);
static void RoadFreeFloors(JeepRoad* self, s32 slot);
static void RoadMakeGround(JeepRoad* self, Piece* piece, s32 withWalls, s32 slot);
static void RoadPieceBegins(JeepRoad* self, s32 event, Piece* piece);
static void RoadPieceNear(JeepRoad* self, s32 kind, Piece* piece);
static void RoadClear(void);
static void RoadCross(const Vec4* a, const Vec4* b, Vec4* to);
static s32 RoadUnit(const Vec4* v, Angles* to);

static s32 sFileNames[kPieceKinds] = {
    0xF86208, 0x8833F2, 0x8833F3, 0x8837F2, 0x8837F3, 0x8837F4, 0x883BF2, 0x883BF3, 0x883BF4, 0x883FF2, 0x883FF3
};

/* kind, count, bend, step, when and which event */
static RoadPart sFirstWay[] = {
    {0, 10, 0, 1000, 0, 200, 0, 0},
    {0, 10, 1000, 1000, 100, 200, 0, 0},
    {0, 4, -1000, 1000, 100, 0, 0, 0},
    {0, 10, 0, 0, 100, 100, 2, 1},
    {1, 1, 0, 0, 0, 0, 1, 10},
    {2, 1, 0, 0, 0, 0, 1, 2},
    {0, 10, 0, 1000, 0, 100, 0, 0},
    {0, 10, 0, 0, 0, 100, 1, 3},
    {1, 1, 0, 0, 0, 0, 1, 10},
    {2, 1, 0, 0, 0, 0, 1, 4},
    {0, 10, 0, 1000, 0, 100, 0, 0},
    {0, 10, 0, 1000, 0, 100, 0, 0},
    {0, 10, 0, 1000, 0, 100, 0, 0},
    {0, 1, 0, 1000, 0, 50, 1, 5}
};

static RoadPart sSecondWay[] = {
    {0, 1, 0, 1000, 0, 50, 1, 6},
    {0, -8, 0, 1000, 0, 0, 5, 7},
    {3, 1, 0, 1000, 0, 0, 1, 11},
    {4, -8, 0, 1000, 0, 0, 0, 16},
    {5, 1, 0, 1000, 0, 0, 1, 13},
    {0, -8, 0, 1000, 0, 0, 5, 8},
    {6, 1, 0, 1000, 0, 0, 1, 12},
    {7, -8, 0, 1000, 0, 0, 0, 0},
    {8, 1, 0, 1000, 0, 0, 1, 14},
    {0, -16, 0, 1000, 0, 0, 11, 9},
    {9, 1, 0, 1000, 0, 0, 0, 0},
    {10, 1, 0, 1000, 0, 0, 0, 0},
    {10, 1, 0, 1000, 0, 0, 0, 0},
    {10, 8, 0, 1000, 0, 0, 0, 15},
    {10, 10, 0, 1000, 0, 0, 0, 0},
    {10, 10, 0, 1000, 0, 0, 0, 0},
    {10, 10, 0, 1000, 0, 0, 0, 0},
    {-1, 0, 0, 1000, 100, 200, 0, 0}
};

static RoadPart* sFirstWayAt = sFirstWay;
static RoadPart* sSecondWayAt = sSecondWay;

/* What bends a piece; the third row is set for each one. */
static Matrix sSlant = {
    {{0.5f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.5f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}
};

static JeepRoad* sRoad;

void fn_7F09199C(Matrix* matrix, const Vec4* by) {
    matrix->mRow[0].x *= by->x;
    matrix->mRow[1].x *= by->x;
    matrix->mRow[2].x *= by->x;
    matrix->mRow[0].y *= by->y;
    matrix->mRow[1].y *= by->y;
    matrix->mRow[2].y *= by->y;
    matrix->mRow[0].z *= by->z;
    matrix->mRow[1].z *= by->z;
    matrix->mRow[2].z *= by->z;
}

/* 4096 is 1 */
static void RoadSquare(Angles* v) {
    v->x = v->x * v->x >> 12;
    v->y = v->y * v->y >> 12;
    v->z = v->z * v->z >> 12;
}

void fn_7F091A64(const Vec4* from, Vec4* to) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

void fn_7F091A80(const Vec4* from, Angles* to) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

s32 fn_7F091AC8(void) {
    return sRoad->mSecondWay;
}

static s16* RoadMix(const Matrix* by, const Angles* parts, Angles* to) {
    to->x = (by->mRow[0].x * parts->x + by->mRow[0].y * parts->y + by->mRow[0].z * parts->z) / 4096.0f;
    to->y = (by->mRow[1].x * parts->x + by->mRow[1].y * parts->y + by->mRow[1].z * parts->z) / 4096.0f;
    to->z = (by->mRow[2].x * parts->x + by->mRow[2].y * parts->y + by->mRow[2].z * parts->z) / 4096.0f;
    return (s16*)to;
}

/* A curve from a to c that goes towards b: one point to a column. */
static void RoadCurve(const Angles* a, const Angles* b, const Angles* c, Matrix* to) {
    to->mRow[0].x = a->x;
    to->mRow[0].y = b->x;
    to->mRow[0].z = c->x;
    to->mRow[1].x = a->y;
    to->mRow[1].y = b->y;
    to->mRow[1].z = c->y;
    to->mRow[2].x = a->z;
    to->mRow[2].y = b->z;
    to->mRow[2].z = c->z;
}

/* Its point at t, 0 to 4096. */
static void RoadCurveAt(s32 t, const Matrix* curve, Angles* to) {
    s32 rest = 0x1000 - t;
    Angles parts;
    Angles squares;

    squares.x = rest;
    squares.z = t;
    RoadSquare(&squares);
    t *= rest;
    parts.x = squares.x;
    parts.y = t >> 11;
    parts.z = squares.z;
    RoadMix(curve, &parts, to);
}

/* Chooses the next piece in front. */
static void RoadNext(JeepRoad* self, NextPiece* next) {
    RoadPart* part = self->mPart;

    self->mBendX = EaseStep(self->mBendX, part->mBendX, part->mStepX);
    self->mBendY = EaseStep(self->mBendY, part->mBendY, part->mStepY);
    next->mKind = part->mKind;
    next->mBendX = self->mBendX;
    next->mBendY = self->mBendY;
    next->mEvent = part->mEvent;
    if (self->mPartLeft > 0) {
        if (--self->mEventLeft == 0) {
            gJeepChase.mEvent = part->mEvent;
        } else {
            gJeepChase.mEvent = 0;
        }
        if (--self->mPartLeft == 0) {
            part = self->mPart + 1;
            self->mPart = part;
            if (part->mKind == -1) {
                part = sFirstWay;
                self->mPart = part;
            }
            self->mPartLeft = part->mCount;
            self->mEventLeft = part->mEventAt;
        }
    } else {
        gJeepChase.mEvent = 0;
        if (gJeepChase.mBeaten != 0) {
            gJeepChase.mBeaten--;
            self->mPartLeft = -self->mPartLeft;
        }
    }
}

static void RoadBegin(JeepRoad* self) {
    if (self->mSecondWay != 0) {
        self->mPart = sSecondWayAt;
        fn_7F0DC244(1);
    } else {
        self->mPart = sFirstWayAt;
    }
    self->mPartLeft = self->mPart->mCount;
    self->mEventLeft = self->mPart->mEventAt;
}

/* Shows the pieces around, with their lights, walls and floors. What piece is at the start isn't used. */
static void RoadShow(JeepRoad* self, Piece* piece, PointLight* to) {
    s32 i, ahead, n, count, k, m;
    LightSet* set;
    s32 slot;
    PointLight* light;

    for (i = 0; i < kPieces; i++) {
        piece = &self->mPieces[i];
        ahead = i - self->mLast & 15;
        if (ahead > 3 && ahead < 12) {
            TransformMake(&piece->mPlace, &gNoAngles);
            TransformToObject(piece->mObject);
            sSlant.mRow[2].x = piece->mSlant.x / 4096.0f;
            sSlant.mRow[2].y = piece->mSlant.y / 4096.0f;
            PSMTX44Concat(&sSlant, &piece->mObject->mMatrix, &piece->mObject->mMatrix);
            TransformSet(&piece->mObject->mMatrix);
            self->mFar[i]->mParent = &piece->mObject->mMatrix;
            if (piece->mObject->mModel == self->mKinds[0].mModel && (piece->mPlace.z < 0.0f ? -piece->mPlace.z : piece->mPlace.z) > 6000.0f) {
                self->mFar[i]->mFlags &= ~0x3000;
                piece->mObject->mFlags |= 0x3000;
            } else {
                piece->mObject->mFlags &= ~0x3000;
                self->mFar[i]->mFlags |= 0x3000;
            }
            count = piece->mLights->mSetCount;
            set = piece->mLights->mSets;
            for (k = 0; k < count; k++) {
                n = set->mCount;
                if (n > 0) {
                    light = set->mLights;
                }
                for (m = 0; m < n; m++) {
                    Vec4 at;

                    TransformPoints(&light->mPlace, &at, 1);
                    to->mPlace = at;
                    to->mRadius = light->mRadius / 2.0f;
                    to->mReach = light->mReach / 2.0f;
                    to->mColor = light->mColor;
                    LightAddPoint(&to->mPlace, to->mRadius, to->mReach, (u32)to->mColor.c.r / 2 << 24 | (u32)to->mColor.c.g / 2 << 16 | (u32)to->mColor.c.b / 2 << 8, 0x100);
                    (*self->mLightCount)++;
                    light++;
                }
                set++;
            }
            if (ahead >= 5 && ahead <= 9) {
                slot = ahead % 5;
                RoadFreeWalls(self, slot);
                RoadFreeFloors(self, slot);
                RoadMakeGround(self, piece, 1, slot);
            } else {
                slot = ahead % 5;
                RoadFreeFloors(self, slot);
                RoadMakeGround(self, piece, 0, slot);
            }
            piece->mFlags &= ~kPieceTurned;
        } else {
            piece->mObject->mFlags |= 0x3000;
            self->mFar[i]->mFlags |= 0x3000;
        }
        piece->mFlags &= ~1;
    }
}

static void RoadUpdate(JeepRoad* self) {
    NextPiece next;
    s32 i;
    Piece* piece;
    PointLight* lights;
    u64* count;

    MapSetCurrent(self->mMap);
    gJeepChase.mStepBefore = gJeepChase.mStep;
    count = self->mLightCount;
    *count = 0;
    lights = (PointLight*)(count + 1);
    self->mFloorNext = self->mFloorData;
    self->mWallNext = self->mWallData;
    self->mGround->mGrounds->x58_->xc_ = 0;
    self->mGround->mGrounds->x58_->x10_ = 0;
    for (i = 0; i < kPieces; i++) {
        s32 z;

        piece = &self->mPieces[i];
        z = (s32)piece->mPlace.z + gJeepChase.mStepBefore.z;
        if (z >= 32000) {
            s32 other, bend;
            Piece* before;

            RoadNext(self, &next);
            bend = next.mBendX;
            piece->mBend.x = bend / 2;
            piece->mSlant.x = -bend * 2048 / kPieceLength;
            bend = next.mBendY;
            piece->mBend.y = bend / 2;
            piece->mSlant.y = -bend * 2048 / kPieceLength;
            piece->mFlags = 3;
            piece->mEvent = next.mEvent;
            other = i + 1 & 15;
            before = &self->mPieces[other];
            piece->mPlace.x = before->mPlace.x + before->mBend.x;
            piece->mPlace.y = before->mPlace.y + before->mBend.y;
            piece->mPlace.x += piece->mBend.x;
            piece->mPlace.y += piece->mBend.y;
            if (other < i) {
                piece->mPlace.x -= gJeepChase.mStepBefore.x;
                piece->mPlace.y -= gJeepChase.mStepBefore.y;
            }
            self->mLast = i;
            RoadObjectEnd(piece->mObject);
            piece->mObject = RoadObjectNew(next.mKind, self);
            piece->mLights = self->mKinds[next.mKind].mLights;
            piece->mGround = self->mKinds[next.mKind].mGround;
            piece->mEventToo = next.mEvent;
            piece->mPlace.z = (s16)(z - kPieces * kPieceLength);
            piece->mPlace.x += gJeepChase.mStepBefore.x;
            piece->mPlace.y += gJeepChase.mStepBefore.y;
            RoadPieceBegins(self, next.mEvent, piece);
            RoadPieceNear(self, next.mKind, piece);
        } else {
            piece->mPlace.z = (s16)z;
            piece->mPlace.x += gJeepChase.mStepBefore.x;
            piece->mPlace.y += gJeepChase.mStepBefore.y;
        }
    }
    RoadShow(self, piece, lights);
    if (gJeepChase.mEvent == 9 && gPlayStopWait == 0 && self->mScriptEnd != 0) {
        ScriptCall(self->mScriptEnd, NULL);
        self->mScriptEnd = 0;
    }
    gJeepChase.xb8_.x += gJeepChase.mStepBefore.x;
    gJeepChase.xb8_.y += gJeepChase.mStepBefore.y;
    gJeepChase.xb8_.z += gJeepChase.mStepBefore.z;
}

static void RoadEnd(JeepRoad* self) {
    s32 i;

    for (i = 0; i < kPieces; i++) {
        RoadObjectEnd(self->mFar[i]);
    }
    for (i = 0; i < kPieces; i++) {
        RoadObjectEnd(self->mPieces[i].mObject);
    }
    for (i = 0; i < kPieceKinds; i++) {
        ObjectFree(self->mKinds[i].mObject);
    }
    MapFilesFreeMore();
    for (i = 0; i < kSlots; i++) {
        RoadFreeWalls(self, i);
        RoadFreeFloors(self, i);
    }
    gJeepChase.x80_ = 0;
    *self->mLightCount = self->mLightsBefore;
}

s32 ScriptReadLines(char texts, char voices, s32* to, s32* to2, s32 count) {
    s32* out = to;
    s32 n;
    s32 i;
    char* at;

    n = 0;
    for (i = 0; i < 2; i++) {
        if (ScriptFind(i ? voices : texts) != NULL) {
            while ((at = ScriptMore()) != NULL) {
                out[n++] = ScriptValue(at);
            }
        }
        out = to2;
        n = 0;
    }
    return 0;
}

void JeepChaseSay(s32 line) {
    JeepChase* chase = &gJeepChase;

    if ((u32)(chase->mVoice = fn_800501FC(chase->mVoices[line] & 0xFFFF, 100, NULL, 0, 0, 0, 0xB, 0, 0, 0)) != 0) {
        StreamPlayVoice(chase->mTexts[line], 0, 0x10);
    }
}

s32 JeepChaseSpeaks(void) {
    if (fn_80051BB0(gJeepChase.mVoice, 0, 0) || fn_80051BB0(0, 0x790, 0) || fn_80051BB0(0, 0x793, 0)) {
        return 1;
    }
    return 0;
}

static s32 RoadInit(JeepRoad* self, s32 name, s32 map) {
    u64 count = 50;                 /* the game's mistake: mLightCount goes on pointing here, and RoadUpdate writes to it */
    s32 i;
    Piece* piece;
    s32 k, m, n;
    Object** far;

    RoadClear();
    MapSetCurrent(map);
    self->mMap = map;
    self->mName = name;
    self->x57a4_ = 0;
    self->x28_ = lbl_7F471C90;
    RoadLoad(self);
    self->mLightCount = &count;
    self->mLightsBefore = *self->mLightCount;
    gJeepChase.mIsOtacon = ScriptNumber('c', 0);
    self->x57a0_ = 0;
    self->mLast = 0;
    gJeepChase.mStepBefore = gJeepChase.mStep = gNoAngles;
    gJeepChase.mPlace.x = gJeepChase.mPlace.y = gJeepChase.mPlace.z = 0.0f;
    piece = self->mPieces;
    for (i = 0; i < kPieces; i++) {
        piece->mObject = RoadObjectNew(0, self);
        piece->mLights = self->mKinds[0].mLights;
        piece->mGround = self->mKinds[0].mGround;
        piece->mSlant.x = 0.0f;
        piece->mSlant.z = 0.0f;
        piece->mBend.x = 0.0f;
        piece->mBend.y = 0.0f;
        piece->mBend.z = -2000.0f;
        piece->mPlace.x = 0.0f;
        piece->mPlace.y = 0.0f;
        piece->mPlace.z = (i - 8) * kPieceLength + 500;
        piece->mFlags = 1;
        piece->mEvent = 0;
        gJeepChase.x38_ = piece->mPlace;
        if (gJeepChase.x38_.z < 16000.0f) {
            RoadPieceNear(self, 0, piece);
        }
        piece++;
    }
    far = self->mFar;
    for (k = kPieces; k > 0; k--) {
        *far = RoadObjectNew(kPieceFar, self);
        (*far)->mFlags |= 0x3000;
        far++;
    }
    self->mGround = (RoadGround*)MapFileFind(self->mFileNames[0]);
    sRoad = self;
    if (ScriptFind('e') != NULL) {
        self->mScript1 = ScriptValue(ScriptMore());
        self->mScript2 = ScriptValue(ScriptMore());
        self->mScriptEnd = ScriptValue(ScriptMore());
    }
    if (ScriptFind('l') != NULL) {
        self->mSecondWay = ScriptValue(ScriptMore());
    }
    if (ScriptFind('x') != NULL) {
        self->mScript3 = ScriptValue(ScriptMore());
    }
    ScriptReadLines('i', 'a', gJeepChase.mTexts, gJeepChase.mVoices, 16);
    gJeepChase.x80_ = 0x800;
    gJeepChase.x88_ = kIdentity;
    NewJeep(0x10D698, map);
    fn_7F0DC234();
    RoadBegin(self);
    for (k = 0; k < kSlots; k++) {
        for (m = 0; m < kWallsMost; m++) {
            self->mWalls[k][m].mIsUsed = 0;
            self->mWalls[k][m].mWall = NULL;
        }
        for (n = 0; n < kFloorsMost; n++) {
            self->mFloors[k][n].mIsUsed = 0;
            self->mFloors[k][n].mWall = NULL;
        }
    }
    return 0;
}

void* NewJeepRoad(s32 name, s32 map) {
    JeepRoad* self = ActorNew(4, 0x2000, sizeof(JeepRoad), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RoadUpdate, (ActorFunc)RoadEnd);
        if (RoadInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static s32 PieceFileId(s32 name) {
    return (name & 0xFFFFFF) | 0x7000000;
}

static void RoadLoad(JeepRoad* self) {
    s32 i;
    Model* model;
    PieceKind* kind = self->mKinds;
    PieceFile* file;
    s32 id;

    for (i = 0; i < kPieceKinds; i++) {
        model = ResourceGet(ResourceId(sFileNames[i], 'k'));
        kind->mModel = model;
        if ((kind->mLights = ResourceGet(ResourceId(sFileNames[i], 'l'))) == NULL) {
            kind->mLights = self->mKinds[0].mLights;
        }
        file = ResourceGet(ResourceId(sFileNames[i], 'r'));
        id = PieceFileId(sFileNames[i]);
        self->mFileNames[i] = id;
        MapFileLoadMore((MapWays*)file, id);
        kind->mFile = file;
        kind->mGround = kind->mFile->mGround;
        kind->mObject = ObjectNew(model, 0x11, 0);
        kind->mObject->mFlags |= 0x3000;
        kind++;
    }
}

static Object* RoadObjectNew(s32 kind, JeepRoad* self) {
    Object* object = ObjectNew(self->mKinds[kind].mModel, 0x11, 0);

    TransformSet(&lbl_7F471C90);
    TransformToObject(object);
    ObjectShow(object);
    return object;
}

static void RoadObjectEnd(Object* object) {
    ObjectHide(object);
    object->mParts[0].xf0_ = NULL;
    ObjectFree(object);
}

/* The numbers of a floor from its corners. */
static void RoadSetFloor(Piece* piece, Vec4* corners, RoadFloor* to, s32 isTurned) {
    Vec4 b, a, cross;
    Angles unit;

    to->mCorners[0].x = corners[0].x;
    to->mCorners[0].y = corners[0].y;
    to->mCorners[0].z = corners[0].z;
    to->mCorners[1].x = corners[1].x;
    to->mCorners[1].y = corners[1].y;
    to->mCorners[1].z = corners[1].z;
    to->mCorners[2].x = corners[2].x;
    to->mCorners[2].y = corners[2].y;
    to->mCorners[2].z = corners[2].z;
    to->mCorners[3].x = corners[3].x;
    to->mCorners[3].y = corners[3].y;
    to->mCorners[3].z = corners[3].z;
    if (to->mCorners[0].z > to->mCorners[3].z) {
        to->mCorners[0].z = to->mCorners[1].z = to->mCorners[2].z = to->mCorners[3].z = piece->mPlace.z;
    }
    if (isTurned) {
        a.x = corners[1].x - corners[0].x;
        a.y = corners[1].y - corners[0].y;
        a.z = corners[1].z - corners[0].z;
        b.x = corners[2].x - corners[1].x;
        b.y = corners[2].y - corners[1].y;
        b.z = corners[2].z - corners[1].z;
        RoadCross(&b, &a, &cross);
        RoadUnit(&cross, &unit);
        to->mCorners[0].w = unit.x >> 4;
        to->mCorners[1].w = unit.z >> 4;
        to->mCorners[2].w = unit.y >> 4;
    }
    to->mMin.z = piece->mPlace.z - 2000.0f;
    to->mMax.z = piece->mPlace.z + 2000.0f;
    to->mMin.x = piece->mPlace.x - 8000.0f;
    to->mMax.x = piece->mPlace.x + 8000.0f;
    to->mMin.y = piece->mPlace.y - 8000.0f;
    to->mMax.y = piece->mPlace.y + 8000.0f;
    to->mMin.w = 0;
}

static void RoadSetWall(const Vec4* ends, RoadWall* to) {
    to->mEnds[0].x = ends[0].x;
    to->mEnds[0].y = ends[0].y;
    to->mEnds[0].z = ends[0].z;
    to->mEnds[0].w = ends[0].w;
    to->mEnds[1].x = ends[1].x;
    to->mEnds[1].y = ends[1].y;
    to->mEnds[1].z = ends[1].z;
    to->mEnds[1].w = ends[1].w;
    fn_7F0688B4(to, to);
}

static void RoadFreeWalls(JeepRoad* self, s32 slot) {
    s32 i;

    for (i = 0; i < kWallsMost; i++) {
        if (self->mWalls[slot][i].mIsUsed) {
            fn_7F10C3F0(self->mWalls[slot][i].mWall);
            self->mWalls[slot][i].mIsUsed = 0;
        }
    }
}

static void RoadFreeFloors(JeepRoad* self, s32 slot) {
    s32 i;

    for (i = 0; i < kFloorsMost; i++) {
        if (self->mFloors[slot][i].mIsUsed) {
            fn_7F10D51C(self->mFloors[slot][i].mWall);
            self->mFloors[slot][i].mIsUsed = 0;
        }
    }
}

/* Walls and floors where the piece is now. Each floor comes twice: on the ground, and 2 m above it. */
static void RoadMakeGround(JeepRoad* self, Piece* piece, s32 withWalls, s32 slot) {
    Vec4 points[4];
    PieceShape* shape;
    FloorShape* floor;
    WallShape* wall;
    u32 map;
    s32* kinds2;
    s32* kinds;
    s32 i;
    MovingWall* moving;
    WallShape* walls;

    TransformSet(&piece->mObject->mMatrix);
    shape = piece->mGround->mShape;
    floor = shape->mFloors;
    for (i = shape->mFloorCount; i > 0; i--) {
        if (shape->mFloorCount < kFloorsMost) {
            points[0].x = floor->mCorners[0].x;
            points[0].y = 0.0f;
            points[0].z = floor->mCorners[0].z;
            points[0].w = 1.0f;
            points[2].x = floor->mCorners[1].x;
            points[2].y = 0.0f;
            points[2].z = floor->mCorners[1].z;
            points[2].w = 1.0f;
            points[1].x = points[0].x;
            points[1].y = 0.0f;
            points[1].z = points[2].z;
            points[1].w = 1.0f;
            points[3].x = points[2].x;
            points[3].y = 0.0f;
            points[3].z = points[0].z;
            points[3].w = 1.0f;
            TransformPoints(points, points, 4);
            RoadSetFloor(piece, points, self->mFloorNext, piece->mFlags & kPieceTurned);
            map = (u32)MapsGrounds(self->mMap);
            moving = fn_7F10D22C(map, &self->mFloorNext->mCorners[0].x, &self->mFloorNext->mCorners[1].x, &self->mFloorNext->mCorners[2].x,
                                 &self->mFloorNext->mCorners[3].x, 4, 0x2EC0);
            moving->mRiders = NULL;
            moving->mFlags = 0;
            self->mFloors[slot][i].mWall = moving;
            self->mFloors[slot][i].mIsUsed = 1;
            self->mFloorNext++;
            points[0].y += 2000.0f;
            points[1].y += 2000.0f;
            points[2].y += 2000.0f;
            points[3].y += 2000.0f;
            RoadSetFloor(piece, points, self->mFloorNext, piece->mFlags & kPieceTurned);
            moving = fn_7F10D22C(map, &self->mFloorNext->mCorners[0].x, &self->mFloorNext->mCorners[1].x, &self->mFloorNext->mCorners[2].x,
                                 &self->mFloorNext->mCorners[3].x, 4, 0x2EC0);
            moving->mRiders = NULL;
            moving->mFlags = 0;
            self->mFloors[slot][i + 1].mWall = moving;
            self->mFloors[slot][i + 1].mIsUsed = 1;
            floor++;
        }
    }
    if (withWalls) {
        shape = piece->mGround->mShape;
        walls = shape->mWalls;
        i = shape->mWallCount;
        wall = walls;
        kinds = walls->mKinds;
        kinds2 = &walls->mKinds[(u16)i];
        for (; i > 0; i--) {
            if (shape->mWallCount < kWallsMost) {
                if (wall->mEnds[0].y > 0) {
                    wall->mBottom.y = 2750;
                    wall->mTop.y = 3375;
                } else {
                    s32 height = wall->mTop.y - wall->mBottom.y;

                    wall->mBottom.y = 0;
                    wall->mTop.y = height;
                }
                points[0].x = wall->mEnds[0].x;
                points[0].y = wall->mBottom.y;
                points[0].z = wall->mEnds[0].z;
                points[0].w = 1.0f;
                points[1].x = wall->mEnds[1].x;
                points[1].y = wall->mBottom.y;
                points[1].z = wall->mEnds[1].z;
                points[1].w = 1.0f;
                TransformPoints(points, points, 2);
                points[0].w = wall->mTop.y - wall->mBottom.y;
                points[1].w = wall->mTop.y - wall->mBottom.y;
                RoadSetWall(points, self->mWallNext);
                map = (u32)MapsGrounds(self->mMap);
                moving = fn_7F10C1C8(map, &self->mWallNext->mEnds[0].x, &self->mWallNext->mEnds[1].x, *kinds + (*kinds2 << 8));
                moving->mRiders = NULL;
                self->mWalls[slot][i].mWall = moving;
                self->mWalls[slot][i].mIsUsed = 1;
                moving->mFlags = 0xF3FFF0;
                moving->mFlags &= ~0x40;
                moving->mFlags &= ~0x200;
                moving->mFlags &= ~0x100;
                self->mWallNext++;
                wall++;
                kinds++;
                kinds2++;
            }
        }
    }
}

/* The road's middle at z. */
void fn_7F093820(s32 z, s16* to) {
    Matrix curve;
    Angles from, middle, end, place;
    Piece* piece;
    Piece* other;
    s32 at;
    s32 steps = (z - (s32)(sRoad->mPieces[sRoad->mLast].mPlace.z - 2000.0f)) / kPieceLength;

    at = sRoad->mLast + steps;
    piece = &sRoad->mPieces[at & 15];
    if (piece->mPlace.z > z) {
        at = steps + 15;
        at = sRoad->mLast + at;
        other = &sRoad->mPieces[at & 15];
    } else {
        other = piece;
        at = steps + 1;
        at = sRoad->mLast + at;
        piece = &sRoad->mPieces[at & 15];
    }
    from = gNoAngles;
    FloatsToShorts(&piece->mBend.x, &middle.x);
    end.x = middle.x + other->mBend.x;
    end.y = middle.y + other->mBend.y;
    end.z = -kPieceLength;
    RoadCurve(&from, &middle, &end, &curve);
    RoadCurveAt(((s32)piece->mPlace.z - z << 12) / kPieceLength, &curve, (Angles*)to);
    FloatsToShorts(&piece->mPlace.x, &place.x);
    ShortsAdd(to, &place.x, to);
}

/* The event of the piece that is at z, or so far behind it. */
s32 fn_7F0939F8(s32 z, s32 behind) {
    s32 steps = (z - (s32)(sRoad->mPieces[sRoad->mLast].mPlace.z - 2000.0f) - behind) / kPieceLength;
    Piece* piece = &sRoad->mPieces[sRoad->mLast + steps & 15];

    return piece->mEvent;
}

/* A new piece is in front, and the way says that something happens. */
static void RoadPieceBegins(JeepRoad* self, s32 kind, Piece* piece) {
    ScriptArgs args;
    Angles before;
    Angles at;
    s32 event = gJeepChase.mEvent;

    gJeepChase.x38_ = piece->mPlace;
    FloatsToShorts(&piece->mPlace.x, &at.x);
    ShortsSubtract(&at.x, &gJeepChase.mStepBefore.x, &before.x);
    ShortsToFloats(&at.x, &piece->mPlace.x);
    if (event == 2) {
        gJeepChase.x84_ = 0;
        fn_7F0BAE78(1, &before, 0);
        fn_7F0BAE78(1, &before, 1);
        fn_7F0BA528(2, &before, 0);
        fn_7F0BA528(2, &before, 1);
        fn_7F0BA528(2, &before, 2);
        fn_7F0BA528(2, &before, 3);
        fn_7F0BA528(2, &before, 4);
        fn_7F0BA528(2, &before, 5);
        if (self->mScript1 != 0) {
            args.mCount = 0;
            args.mValues = NULL;
            ScriptCall(self->mScript1, &args);
        }
    } else if (event == 4) {
        gJeepChase.x84_ = 0;
        fn_7F0BAE78(1, &before, 0);
        fn_7F0BAE78(1, &before, 1);
        fn_7F0BA528(2, &before, 0);
        fn_7F0BA528(2, &before, 1);
        fn_7F0BA528(2, &before, 2);
        fn_7F0BA528(2, &before, 3);
        fn_7F0BA528(2, &before, 4);
        fn_7F0BA528(2, &before, 5);
        if (self->mScript2 != 0) {
            args.mCount = 0;
            args.mValues = NULL;
            ScriptCall(self->mScript2, &args);
        }
    } else if (event == 1) {
        gJeepChase.x114_ = 2;
    } else if (event == 3) {
        gJeepChase.x114_ = 3;
    } else if (event == 6) {
        NewLiquidJeep(0xD2FBD7, gCurrentMap);
    } else if (event == 5) {
        args.mCount = 0;
        args.mValues = NULL;
        ScriptCall(self->mScript3, &args);
    }
}

/* What is left of something: nobody gets the result. */
static void RoadPieceNear(JeepRoad* self, s32 kind, Piece* piece) {
    Angles before;
    Angles at;

    FloatsToShorts(&gJeepChase.x38_.x, &at.x);
    ShortsSubtract(&at.x, &gJeepChase.mStepBefore.x, &before.x);
}

static void RoadClear(void) {
    MemClear(&gJeepChase, sizeof(JeepChase));
}

/* The cross product, a 4096th */
static void RoadCross(const Vec4* a, const Vec4* b, Vec4* to) {
    s32 p, q;

    p = a->y * b->z;
    q = a->z * b->y;
    to->x = p - q >> 12;
    p = a->z * b->x;
    q = a->x * b->z;
    to->y = p - q >> 12;
    p = a->x * b->y;
    q = a->y * b->x;
    to->z = p - q >> 12;
}

/* The same direction with the length 4096; returns the square of the length it had. */
static s32 RoadUnit(const Vec4* v, Angles* to) {
    f32 xx = v->x * v->x;
    f32 yy = v->y * v->y;
    f32 zz = v->z * v->z;
    s32 square = xx + yy + zz;
    f32 length = sqrt((f32)square);

    if (length < 0.1f) {
        to->x = 0;
        to->y = 0;
        to->z = 0;
    } else {
        to->x = 4096.0f * v->x / length;
        to->y = 4096.0f * v->y / length;
        to->z = 4096.0f * v->z / length;
    }
    return square;
}

void fn_7F093F54(Matrix* matrix) {
    matrix->mRow[3].x += gJeepChase.mStepBefore.x;
    matrix->mRow[3].y += gJeepChase.mStepBefore.y;
    matrix->mRow[3].z += gJeepChase.mStepBefore.z;
}
