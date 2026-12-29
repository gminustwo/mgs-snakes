#include "Game/BoxFallen.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/EffectTools.h"
#include "Game/Fire.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MarkList.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* The cardboard box without Snake: it falls to the ground, and there its four sides sink down, each with a flap that bends
 * when it touches something. One that was electrified burns meanwhile. */

enum { kBoxFalls, kBoxOpens, kBoxLies };                    /* mState; NewFire looks at it */
enum { kBoxParts = 32, kSides = 4, kOpenFrames = 300, kNotShown = 0x3000 };

typedef struct BoxFallen {
    Actor mActor;                   /* 0x000 */
    s32 mMaps;                      /* 0x030 */
    s32 mTime;                      /* 0x034  frames left while it opens */
    s32 mState;                     /* 0x038 */
    s32 mModel;                     /* 0x03C */
    s32 mPartCount;                 /* 0x040 */
    s32 mIsBent[kSides];            /* 0x044  the side's flap has touched something */
    s32 mShown;                     /* 0x054  a bit for each part */
    s32 mGoes;                      /* 0x058 */
    u8 x5c_[4];
    s32 mBurns;                     /* 0x060 */
    f32 mGround;                    /* 0x064 */
    f32 mPart;                      /* 0x068  grows while it opens: how fast the sides sink */
    f32 mSpeed;                     /* 0x06C  mm a frame */
    Angles mSlope;                  /* 0x070  the ground's */
    Body mBody;                     /* 0x078 */
    Vec4 mPlaces[33];               /* 0x0A4  the first is where it lies; whether the others are places isn't known */
    Vec4 mTurns[kBoxParts];         /* 0x2B4  radians */
    Lighting mLighting;             /* 0x4B4 */
    Matrix mMatrix;                 /* 0x534 */
} BoxFallen;
CHECK_OFFSETOF(BoxFallen, mTurns, 0x2B4);
CHECK_SIZEOF(BoxFallen, 0x574);

#define kPi 3.1415937f
#define kBoxHeight 220.0f           /* of its middle above the ground */

extern struct MeshStain* lbl_8058038C;      /* the box's own */

static void BoxFindGround(BoxFallen* self) {
    ControlWall floors[2];
    Vec4 normal;
    Vec4 at;
    f32 heights[2];
    s32 kinds[2];

    at = self->mMatrix.mRow[3];
    at.y += kBoxHeight;
    if (fn_7F106A30(MapsGrounds(self->mMaps), &at, 1, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        normal.x = floors[0].mNormalX;
        normal.y = floors[0].mNormalZ;
        normal.z = floors[0].mNormalY;
        fn_7F1C6BF4(&lbl_7F493220, &normal, &self->mSlope);
        self->mGround = kBoxHeight + heights[0];
    } else {
        self->mSlope.x = 0;
        self->mSlope.y = 0;
        self->mSlope.z = 0;
        self->mGround = -32000.0f;
    }
}

#define EDGE(part, x0, y0, z0, x1, y1, z1)                              \
    ends[0].x = x0;                                                     \
    ends[0].y = y0;                                                     \
    ends[0].z = z0;                                                     \
    ends[1].x = x1;                                                     \
    ends[1].y = y1;                                                     \
    ends[1].z = z1;                                                     \
    TransformSet(&self->mBody.mObject->mParts[part].mMatrix);           \
    TransformPoints(ends, ends, 2)

/* Whether the outer edge of a side (0 to 3) or of its flap (4 to 7) runs into something. */
static s32 BoxEdgeTouches(BoxFallen* self, u32 edge) {
    Vec4 ends[2];

    switch (edge) {
    case 0:
        EDGE(5, 30.0f, 800.0f, 450.0f, 30.0f, 800.0f, -450.0f);
        break;
    case 1:
        EDGE(7, -30.0f, 800.0f, 450.0f, -30.0f, 800.0f, -450.0f);
        break;
    case 2:
        EDGE(9, 350.0f, 800.0f, 30.0f, -350.0f, 800.0f, 30.0f);
        break;
    case 3:
        EDGE(11, 350.0f, 800.0f, -30.0f, -350.0f, 800.0f, -30.0f);
        break;
    case 4:
        EDGE(6, -350.0f, 30.0f, 450.0f, -350.0f, 30.0f, -450.0f);
        break;
    case 5:
        EDGE(8, 350.0f, 30.0f, 450.0f, 350.0f, 30.0f, -450.0f);
        break;
    case 6:
        EDGE(10, 350.0f, 30.0f, -200.0f, -350.0f, 30.0f, -200.0f);
        break;
    case 7:
        EDGE(12, 350.0f, 30.0f, 200.0f, -350.0f, 30.0f, 200.0f);
        break;
    }
    return fn_7F10B744(MapsGrounds(self->mMaps), &ends[0], &ends[1], 4, 0x10, 0x10);
}

/* The sides sink; a burning box shakes. */
static void BoxOpen(BoxFallen* self) {
    s32 burns = self->mBurns;
    f32 part, rest;

    self->mPart += 0.0015f;
    part = self->mPart;
    rest = 1.0f - part;
    if (!BoxEdgeTouches(self, 0)) {
        self->mTurns[5].z = self->mTurns[5].z * rest - 0.48f * kPi * part;
        if (burns) {
            self->mTurns[5].x = RandomBothWays();
        }
        if (!BoxEdgeTouches(self, 4)) {
            if (!self->mIsBent[0]) {
                self->mTurns[6].z = self->mTurns[6].z * rest - 0.48f * kPi * part;
                if (burns) {
                    self->mTurns[6].x = RandomBothWays();
                }
            }
        } else {
            self->mIsBent[0] = 1;
            self->mTurns[6].z += 0.004f * kPi;
        }
    } else {
        self->mTurns[6].z = self->mTurns[6].z * rest + 0.25f * kPi * part;
    }
    part = self->mPart;
    rest = 1.0f - part;
    if (!BoxEdgeTouches(self, 1)) {
        self->mTurns[7].z = self->mTurns[7].z * rest + 0.48f * kPi * part;
        if (burns) {
            self->mTurns[7].x = RandomBothWays();
        }
        if (!BoxEdgeTouches(self, 5)) {
            if (!self->mIsBent[1]) {
                self->mTurns[8].z = self->mTurns[8].z * rest + 0.48f * kPi * part;
                if (burns) {
                    self->mTurns[8].x = RandomBothWays();
                }
            }
        } else {
            self->mIsBent[1] = 1;
            self->mTurns[8].z -= 0.004f * kPi;
        }
    } else {
        self->mTurns[8].z = self->mTurns[8].z * rest - 0.25f * kPi * part;
    }
    part = 0.7f * self->mPart;
    rest = 1.0f - part;
    if (!BoxEdgeTouches(self, 2)) {
        self->mTurns[9].x = self->mTurns[9].x * rest + 0.48f * kPi * part;
        if (burns) {
            self->mTurns[9].z = RandomBothWays();
        }
        if (!BoxEdgeTouches(self, 6)) {
            if (!self->mIsBent[2]) {
                self->mTurns[10].x = self->mTurns[10].x * rest + 0.48f * kPi * part;
                if (burns) {
                    self->mTurns[10].z = RandomBothWays();
                }
            }
        } else {
            self->mIsBent[2] = 1;
            self->mTurns[10].x -= 0.004f * kPi;
        }
    } else {
        self->mTurns[10].x = self->mTurns[10].x * rest - 0.25f * kPi * part;
    }
    part = 0.7f * self->mPart;
    rest = 1.0f - part;
    if (!BoxEdgeTouches(self, 3)) {
        self->mTurns[11].x = self->mTurns[11].x * rest - 0.48f * kPi * part;
        if (burns) {
            self->mTurns[11].z = RandomBothWays();
        }
        if (!BoxEdgeTouches(self, 7)) {
            if (!self->mIsBent[3]) {
                self->mTurns[12].x = self->mTurns[12].x * rest - 0.48f * kPi * part;
                if (burns) {
                    self->mTurns[12].z = RandomBothWays();
                }
            }
        } else {
            self->mIsBent[3] = 1;
            self->mTurns[12].x += 0.004f * kPi;
        }
    } else {
        self->mTurns[12].x = self->mTurns[12].x * rest + 0.25f * kPi * part;
    }
}

static void BoxFallenUpdate(BoxFallen* self) {
    Angles now, turn;
    s32 last, i, first;
    s32 crackles;

    if (!GameStatus(0x10000000) && gIsCleaning) {
        self->mGoes = 1;
    }
    if (self->mGoes && MarkBoxAt(&self->mMatrix.mRow[3]) >= 0) {
        ActorEnd(self);
        return;
    }
    switch (self->mState) {
    case kBoxFalls:
        self->mSpeed -= 4.0f;
        if (self->mSpeed < -100.0f) {
            self->mSpeed = -100.0f;
        }
        self->mMatrix.mRow[3].y += self->mSpeed;
        if (self->mMatrix.mRow[3].y < self->mGround) {
            self->mState = kBoxOpens;
            self->mMatrix.mRow[3].y = self->mGround;
            if (self->mBurns) {
                crackles = 0;
                first = self->mBody.mObject->mModel->mSkeleton;
                last = first + 12;
                for (i = first + 5; i <= last; i++) {
                    if (i == 11) {
                        crackles = 1;
                    }
                    NewFire(&self->mBody.mObject->mParts[self->mBody.mObject->mParts[i].mModel->x42_ - 1].mMatrix,
                            &self->mBody.mObject->mParts[i].mMax, &self->mBody.mObject->mParts[i].mMin, &self->mState, crackles);
                }
            }
        }
        TransformSet(&self->mMatrix);
        fn_7F0427FC(&self->mBody);
        BOX_LIES_DOWN(&self->mMatrix, &self->mSlope, 0.5f);
        self->mTime = kOpenFrames;
        self->mPart = 0.0f;
        self->mPlaces[0] = self->mMatrix.mRow[3];
        break;
    case kBoxOpens:
        if (self->mTime > 0) {
            if (self->mBurns && self->mTime == kOpenFrames - 5) {
                self->mBody.mObject->mFlags |= kNotShown;
            }
            self->mTime--;
            BoxOpen(self);
        } else {
            self->mState = kBoxLies;
            if (self->mBurns) {
                ActorEnd(self);
            }
        }
        TransformSet(&self->mMatrix);
        fn_7F0427FC(&self->mBody);
        BOX_LIES_DOWN(&self->mMatrix, &self->mSlope, 0.5f);
        break;
    case kBoxLies:
    default:
        ObjectUseTextures(self->mBody.mObject, gTextureSet);
        break;
    }
}

static void BoxFallenEnd(BoxFallen* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 BoxFallenInit(BoxFallen* self) {
    ObjectPart* part;
    s32 i;
    s32 shown;

    self->mGoes = 0;
    self->mIsBent[0] = 0;
    self->mIsBent[1] = 0;
    self->mIsBent[2] = 0;
    self->mIsBent[3] = 0;
    self->mState = kBoxFalls;
    BoxFindGround(self);
    self->mSpeed = 0.0f;
    fn_7F04272C(&self->mBody, self->mModel, 2);
    if (lbl_8058038C != NULL) {
        MeshStainSetObject(lbl_8058038C, self->mBody.mObject);
    }
    fn_7F042C1C(&self->mBody, self->mTurns);
    LightsAt(&self->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
    fn_7F042B20(&self->mBody, &self->mLighting);
    TransformSet(&self->mMatrix);
    TransformToObject(self->mBody.mObject);
    part = self->mBody.mObject->mParts;
    shown = self->mShown;
    for (i = 0; i < self->mPartCount; i++) {
        if (!(shown & 1)) {
            part->mFlags |= kNotShown;
        } else {
            part->mFlags &= ~kNotShown;
        }
        shown >>= 1;
        part++;
    }
    self->mBurns = lbl_80573028;
    lbl_80573028 = 0;
    return 0;
}

void* NewBoxFallen(s32 model, Matrix* place, Vec4* turns, s32 parts, s32 shown, s32 maps) {
    BoxFallen* self = ActorNew(6, kActorNoLowMemory, sizeof(BoxFallen), 0);
    s32 i;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoxFallenUpdate, (ActorFunc)BoxFallenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMaps = maps;
        self->mMatrix = *place;
        self->mModel = model;
        self->mPartCount = parts;
        self->mShown = shown;
        for (i = 0; i < self->mPartCount; i++) {
            self->mTurns[i] = turns[i];
        }
        if (BoxFallenInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
