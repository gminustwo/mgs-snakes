#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BloodPool.h"
#include "Game/BoxFallen.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/JeepSnake.h"
#include "Game/Map.h"
#include "Game/MarkList.h"
#include "Game/MerylAlly.h"
#include "Game/SmokePlume.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* A pool that spreads on the ground for three seconds, stays, and fades in its last three quarters. Yellow ones steam. */

typedef struct BloodPool {
    Actor mActor;                   /* 0x00 */
    s32 mMap;                       /* 0x30  -1: flat, and in all maps */
    Prim* mPrim;                    /* 0x34 */
    Angles mSlope;                  /* 0x38  the ground's */
    Angles mTurn;                   /* 0x40 */
    Vec4 mPlace;                    /* 0x48 */
    Vec4 mDrift;                    /* 0x58  goes back with the road while Snake is in the jeep */
    s32 mGrow;                      /* 0x68  frames until it has its size */
    s32 mGrowMost;                  /* 0x6C */
    s32 mTime;                      /* 0x70  frames left, 0: no end */
    s32 mTimeMost;                  /* 0x74 */
    u32 mColor;                     /* 0x78 */
    s32 mSteams;                    /* 0x7C */
    s32 mAvoidsBoxes;               /* 0x80  it ends when a corner is in one (MarkBoxAt) */
    f32 mSize;                      /* 0x84 */
    s32 mIsDark;                    /* 0x88 */
} BloodPool;
CHECK_SIZEOF(BloodPool, 0x8C);


static void BloodPoolMove(BloodPool* self, Vec4* corners);

/* 0: a corner is where it must not be */
static s32 BloodPoolPlace(BloodPool* self, Vec4* corners, Vec4* place, Angles* turn, Angles* slope, s32 avoidsBoxes, f32 half) {
    f32 height;
    Vec4* corner;

    if (slope->x > 0x800) {
        height = 1.0f;
    } else {
        height = -1.0f;
    }
    corners[0].x = -half;
    corners[0].y = half;
    corners[0].z = height;
    corners[1].x = half;
    corners[1].y = half;
    corners[1].z = height;
    corners[2].x = -half;
    corners[2].y = -half;
    corners[2].z = height;
    corners[3].x = half;
    corners[3].y = -half;
    corners[3].z = height;
    TransformMake(&lbl_7F493220, turn);
    TransformPoints(corners, corners, 4);
    TransformMake(place, slope);
    TransformPoints(corners, corners, 4);
    BloodPoolMove(self, corners);
    if (avoidsBoxes) {
        corner = corners;
        if (MarkBoxAt(corner++) >= 0) {
            return 0;
        }
        if (MarkBoxAt(corner++) >= 0) {
            return 0;
        }
        if (MarkBoxAt(corner++) >= 0) {
            return 0;
        }
        if (MarkBoxAt(corner) >= 0) {
            return 0;
        }
    }
    return 1;
}

#define ADD(n)                         \
    corners[n].x += self->mDrift.x;    \
    corners[n].y += self->mDrift.y;    \
    corners[n].z += self->mDrift.z

static void BloodPoolMove(BloodPool* self, Vec4* corners) {
    if (JeepSnakeIsThere()) {
        ADD(0);
        ADD(1);
        ADD(2);
        ADD(3);
    }
}

static void BloodPoolUpdate(BloodPool* self) {
    s32 buffer;
    s32 alpha;
    s32 fade;
    f32 grown;
    PrimVertex* vertex;

    if (JeepSnakeIsThere()) {
        Angles* step = JeepRoadStep();

        self->mDrift.x += step->x;
        self->mDrift.y += step->y;
        self->mDrift.z += step->z;
    }
    if (!GameStatus(0x10000000) && gIsCleaning != 0) {
        self->mAvoidsBoxes = 1;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mMap > 0) {
        PrimUseTexture(self->mPrim, self->mMap);
    } else {
        PrimUseTexture(self->mPrim, gTextureSet);
    }
    self->mPrim->mFlags &= ~0x3000;
    grown = (f32)self->mGrow / (f32)self->mGrowMost;
    grown *= grown;
    grown = 1.0f - grown;
    if (!BloodPoolPlace(self, self->mPrim->mPoints[buffer], &self->mPlace, &self->mTurn, &self->mSlope, self->mAvoidsBoxes,
                        0.25f * self->mSize + 0.75f * self->mSize * grown)) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
        return;
    }
    alpha = self->mColor & 0xFF;
    if (self->mTimeMost > 0) {
        fade = self->mTimeMost * 3 / 4;
        if (self->mTime < fade) {
            alpha = alpha * self->mTime / fade;
        }
    } else if (self->mIsDark) {
        alpha = 255;
    }
    vertex = self->mPrim->mVertices[buffer];
    vertex[0].a = alpha;
    vertex[1].a = alpha;
    vertex[2].a = alpha;
    vertex[3].a = alpha;
    if (self->mTime > 0) {
        self->mTime--;
        if (self->mTime <= 0) {
            ActorEnd(self);
        }
    }
    self->mGrow--;
    if (self->mGrow <= 0) {
        self->mGrow = 0;
    }
    if (self->mGrow == 0) {
        if (gSnakeStatus & 0x20) {
            Vec4 way;
            Vec4 at;

            at.x = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].x;
            at.y = 0.0f;
            at.z = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].z;
            at.w = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].w;
            VecSubtract(&at, &self->mPlace, &way);
            if (VecLength(&way) > 320.0f) {
                SnakeStatusClear(0, 0x8000000000200000LL);
            } else {
                fn_7F07AA5C(0, 0x8000000000200000LL);
            }
        } else {
            SnakeStatusClear(0, 0x8000000000200000LL);
        }
    }
}

static void BloodPoolEnd(BloodPool* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define CORNER(n, uu, vv, flags) \
    vertex[n].u = uu;            \
    vertex[n].v = vv;            \
    vertex[n].q = 0x1000;        \
    vertex[n].mFlags = flags;    \
    vertex[n].r = r;             \
    vertex[n].g = g;             \
    vertex[n].b = b;             \
    vertex[n].a = 0

static s32 BloodPoolMakePrim(BloodPool* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    u8 r, g, b;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    r = (self->mColor & 0xFF000000) >> 24;
    g = (self->mColor & 0xFF0000) >> 16;
    b = (self->mColor & 0xFF00) >> 8;
    prim->mPriority = -60000;
    vertex = prim->mVertices[0];
    CORNER(0, 0, 0, 0x8FFF);
    CORNER(1, 0x1000, 0, 0x8FFF);
    CORNER(2, 0, 0x1000, 0xFFF);
    CORNER(3, 0x1000, 0x1000, 0xFFF);
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodPoolInit(BloodPool* self) {
    ControlWall floors[2];
    Matrix matrix;
    Vec4 way;
    f32 heights[2];
    s32 kinds[2];
    Texture* texture;
    Prim* prim;
    u32 color;
    s32 time;
    s32 blue, alpha;

    self->mAvoidsBoxes = 0;
    self->mGrow = self->mGrowMost = 180;
    if (self->mMap > 0) {
        if (fn_7F106A30(MapsGrounds(self->mMap), &self->mPlace, 1, 0x10) & 1) {
            fn_7F106DDC(floors, kinds);
            if (!(kinds[0] & 0x8800)) {
                if (!IsOverEdge(&way, &self->mPlace, (Vec4*)&floors[0], self->mSize)) {
                    FloorAngles(&floors[0], &self->mSlope);
                    fn_7F106FC0(heights);
                    self->mPlace.y = 5.0f + heights[0];
                } else {
                    return -1;
                }
            } else {
                return -1;
            }
        } else {
            return -1;
        }
    } else {
        self->mSlope.x = 0x400;
        self->mSlope.y = 0;
        self->mSlope.z = 0;
    }
    texture = TextureFind(0x31AB0);
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimBlended | kPrimTextured | kPrimFog | 0x4010000, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodPoolMakePrim(self, prim, texture);
    self->mTurn.x = 0;
    self->mTurn.y = 0;
    self->mTurn.z = Random() & 0xFFF;
    BloodPoolPlace(self, self->mPrim->mPoints[0], &self->mPlace, &self->mTurn, &self->mSlope, 0, 0.25f * self->mSize);
    BloodPoolPlace(self, self->mPrim->mPoints[1], &self->mPlace, &self->mTurn, &self->mSlope, 0, 0.25f * self->mSize);
    if (self->mSteams) {
        time = 0.75 * self->mTimeMost;
        blue = 30.0f * Random01() + 140.0f;
        alpha = 4.0f * Random01() + 6.0f;
        color = (s8)alpha << 24 | (blue & 0xFF) << 16 | 0xAAAA;
        PSMTX44Identity(&matrix);
        matrix.mRow[3].x = self->mPlace.x;
        matrix.mRow[3].y = self->mPlace.y;
        matrix.mRow[3].z = self->mPlace.z;
        ActorSend(NewSmokePlumeSized(&matrix, time, color, 400, 400, 0, self->mMap > 0 ? self->mMap : gTextureSet), 0, 0);
    }
    return 0;
}

void* fn_7F1E1F58(Vec4* at, s32 frames, s32 steams, f32 size, s32 map) {
    BloodPool* self;

    if (!steams && (gState->mFlags & 8)) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodPool), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodPoolUpdate, (ActorFunc)BloodPoolEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mTime = self->mTimeMost = frames;
        self->mSize = size;
        self->mMap = map;
        self->mSteams = steams;
        if (steams) {
            self->mColor = 0x28280A80;
        } else {
            self->mColor = 0x100000FF;
        }
        if (BloodPoolInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewBloodPoolAtSnake(s32 name, s32 script) {
    BloodPool* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodPool), 0);

    if (self != NULL) {
        Vec4 at;

        ActorSetFuncs(self, (ActorFunc)BloodPoolUpdate, (ActorFunc)BloodPoolEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ScriptFind('n');
        at.x = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].x;
        at.y = 0.0f;
        at.z = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].z;
        at.w = lbl_80580B64->mBody.mObject->mParts[2].mMatrix.mRow[3].w;
        ScriptFind('l');
        self->mTimeMost = ScriptNextNumber();
        self->mTime = self->mTimeMost;
        self->mPlace = at;
        self->mSize = 350.0f;
        self->mSteams = 0;
        self->mIsDark = 1;
        self->mColor = 0x100000FF;
        if (BloodPoolInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F1E21D0(Vec4* at, s32 frames, s32 color, s32 steams, f32 size) {
    BloodPool* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodPool), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodPoolUpdate, (ActorFunc)BloodPoolEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mTime = self->mTimeMost = frames;
        self->mSize = size;
        self->mMap = -1;
        if (color != 0) {
            self->mColor = color;
        } else {
            self->mColor = 0x28280A80;
        }
        self->mSteams = steams;
        self->mIsDark = 0;
        if (BloodPoolInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
