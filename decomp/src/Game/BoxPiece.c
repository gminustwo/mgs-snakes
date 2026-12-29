#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/BoxFallen.h"
#include "Game/Effects.h"
#include "Game/EffectTools.h"
#include "Game/Map.h"
#include "Game/MarkList.h"
#include "Game/StageReset.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* A piece torn off the cardboard box: it falls and stays on the ground. */

enum { kPieceParts = 4 };

typedef struct BoxPiece {
    Actor mActor;                   /* 0x000 */
    s32 mMaps;                      /* 0x030 */
    s32 mGoes;                      /* 0x034 */
    s32 mModel;                     /* 0x038 */
    s32 mIsStained;                 /* 0x03C  it may get stains */
    s32 x40_;                       /* 0x040 */
    f32 mGround;                    /* 0x044 */
    f32 mSpeed;                     /* 0x048  mm a frame */
    Angles mSlope;                  /* 0x04C  the ground's */
    Body mBody;                     /* 0x054 */
    Vec4 mTurns[kPieceParts];       /* 0x080  of its parts, radians */
    Lighting mLighting;             /* 0x0C0 */
    Matrix mMatrix;                 /* 0x140 */
    struct MeshStain* mStain;       /* 0x180  or NULL */
} BoxPiece;
CHECK_SIZEOF(BoxPiece, 0x184);

#define kPi 3.1415937f


static void BoxPieceFindGround(BoxPiece* self) {
    ControlWall floors[2];
    Vec4 normal;
    f32 heights[2];
    s32 kinds[2];

    if (fn_7F106A30(MapsGrounds(self->mMaps), &self->mMatrix.mRow[3], 1, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        normal.x = floors[0].mNormalX;
        normal.y = floors[0].mNormalZ;
        normal.z = floors[0].mNormalY;
        fn_7F1C6BF4(&lbl_7F493220, &normal, &self->mSlope);
        self->mGround = 40.0f + heights[0];
    } else {
        self->mSlope.x = 0;
        self->mSlope.y = 0;
        self->mSlope.z = 0;
        self->mGround = -32000.0f;
    }
}

static void BoxPieceUpdate(BoxPiece* self) {
    Angles now, turn;

    if (!GameStatus(0x10000000) && gIsCleaning) {
        self->mGoes = 1;
    }
    if (self->mGoes && MarkBoxAt(&self->mMatrix.mRow[3]) >= 0) {
        ActorEnd(self);
        return;
    }
    TransformSet(&self->mMatrix);
    fn_7F0427FC(&self->mBody);
    BOX_LIES_DOWN(&self->mMatrix, &self->mSlope, 0.3f);
    if (self->mStain != NULL) {
        MeshStainAdd(self->mStain, 0, &self->mMatrix.mRow[3], 300.0f);
    }
    self->mSpeed -= 1.0f;
    if (self->mSpeed < -100.0f) {
        self->mSpeed = -100.0f;
    }
    self->mMatrix.mRow[3].y += self->mSpeed;
    if (self->mMatrix.mRow[3].y < self->mGround) {
        self->mMatrix.mRow[3].y = self->mGround;
    }
}

static void BoxPieceEnd(BoxPiece* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 BoxPieceInit(BoxPiece* self) {
    self->mGoes = 0;
    BoxPieceFindGround(self);
    self->mSpeed = 0.0f;
    fn_7F04272C(&self->mBody, self->mModel, 2);
    fn_7F042C1C(&self->mBody, self->mTurns);
    LightsAt(&self->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
    fn_7F042B20(&self->mBody, &self->mLighting);
    if (lbl_80575948 && self->mIsStained) {
        self->mStain = NewMeshStain(self->mBody.mObject, self->mModel);
    }
    return 0;
}

void* NewBoxPiece(Matrix* place, Vec4* turn, s32 model, s32 maps, s32 isStained, s32 x40) {
    BoxPiece* self = ActorNew(6, kActorNoLowMemory, sizeof(BoxPiece), 0);
    Vec4 back;
    s32 i;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoxPieceUpdate, (ActorFunc)BoxPieceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *place;
        self->mMatrix.mRow[3] = lbl_7F493220;
        if ((Random() >> 8) & 1) {
            MatrixTurnX(&self->mMatrix, &self->mMatrix, kPi * (0.2f + 0.1f * Random01()));
        } else {
            MatrixTurnX(&self->mMatrix, &self->mMatrix, -kPi * (0.2f + 0.1f * Random01()));
        }
        self->mMatrix.mRow[3] = place->mRow[3];
        for (i = 0; i < kPieceParts; i++) {
            self->mTurns[i] = lbl_7F493220;
        }
        back = *turn;
        back.x = -back.x;
        back.y = -back.y;
        back.z = -back.z;
        self->mTurns[1] = back;
        self->mModel = model;
        self->mMaps = maps;
        self->mIsStained = isStained;
        self->x40_ = x40;
        if (BoxPieceInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
