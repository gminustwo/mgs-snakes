#include "Game/Strap.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/LightColor.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Something Snake carries that hangs on a band (which weapon isn't known): two models, one held to his part 2 and turned to the weapon,
 * the other hung on the first, and a textured strip from there to the weapon. */

typedef struct Strap {
    Actor mActor;                   /* 0x000 */
    Body mClasp;                    /* 0x030  on the holder */
    Body mBuckle;                   /* 0x05C  on mClasp */
    Prim* mBand;                    /* 0x088 */
    Body* mHolder;                  /* 0x08C */
    Matrix* mHolderPart;            /* 0x090 */
    Matrix* mWeapon;                /* 0x094 */
    Lighting* mLight;               /* 0x098 */
    Vec4 mPoints[4];                /* 0x09C  of the band: two on mBuckle, two on the weapon */
    Vec4 mCorners[4];               /* 0x0DC  the same, seen from those */
    Vec4 mClaspOffset;              /* 0x11C */
    Angles mClaspTurn;              /* 0x12C */
    Vec4 mBuckleOffset;             /* 0x134 */
    Angles mBuckleTurn;             /* 0x144 */
    s32 x14c_;
} Strap;
CHECK_SIZEOF(Strap, 0x150);


static void StrapPoint(Matrix* matrix, Vec4* from, Vec4* to) {
    TransformSet(matrix);
    TransformPoints(from, to, 1);
}

static void StrapPlace(Body* body, Matrix* matrix, Vec4* offset, Angles* turn) {
    TransformSet(matrix);
    TransformMove(offset);
    TransformTurn(turn);
    TransformToObject(body->mObject);
}

static void StrapLight(Prim* prim, Lighting* light) {
    PrimVertex* vertex;
    u8 color[4];
    s32 i;

    LitColor(color, light, NULL);
    vertex = prim->mVertices[prim->mBuffer];
    for (i = 0; i < 4; i++) {
        vertex->r = color[0];
        vertex->g = color[1];
        vertex->b = color[2];
        vertex++;
    }
}

static void StrapMove(Strap* self) {
    Matrix matrix;
    Vec4 at;
    Vec4 way;

    TransformSet(self->mHolderPart);
    TransformMove(&self->mClaspOffset);
    TransformGet2(&matrix);
    MatrixReadPlace(&matrix, &at);
    PSVEC4Subtract(&at, &self->mPoints[2], &way);
    fn_7F174234(&way, &self->mClaspTurn);
    TransformMake(&at, &self->mClaspTurn);
    TransformToObject(self->mClasp.mObject);
    StrapPlace(&self->mBuckle, &self->mClasp.mObject->mMatrix, &self->mBuckleOffset, &self->mBuckleTurn);
    StrapPoint(&self->mBuckle.mObject->mMatrix, &self->mCorners[0], &self->mPoints[0]);
    StrapPoint(&self->mBuckle.mObject->mMatrix, &self->mCorners[1], &self->mPoints[1]);
    StrapPoint(self->mWeapon, &self->mCorners[2], &self->mPoints[2]);
    StrapPoint(self->mWeapon, &self->mCorners[3], &self->mPoints[3]);
    memcpy(self->mBand->mPoints[self->mBand->mBuffer], self->mPoints, sizeof(self->mPoints));
}

/* It is seen when its holder is, on the same map. */
static void StrapShow(Strap* self) {
    if (self->mHolder->mObject->mFlags & 0x3000) {
        self->mClasp.mObject->mFlags |= 0x3000;
        self->mBuckle.mObject->mFlags |= 0x3000;
        self->mBand->mFlags |= 0x3000;
    } else {
        self->mClasp.mObject->mFlags &= ~0x3000;
        self->mBuckle.mObject->mFlags &= ~0x3000;
        self->mBand->mFlags &= ~0x3000;
    }
    fn_7F173C6C(&self->mClasp, self->mHolder->mTextureSet);
    fn_7F173C6C(&self->mBuckle, self->mHolder->mTextureSet);
    PrimUseTexture(self->mBand, self->mHolder->mTextureSet);
}

static void StrapUpdate(Strap* self) {
    StrapShow(self);
    self->mBand->mBuffer ^= 1;
    StrapMove(self);
    StrapLight(self->mBand, self->mLight);
}

static void StrapEnd(Strap* self) {
    fn_7F042AAC(&self->mClasp);
    fn_7F042AAC(&self->mBuckle);
    PrimDelete(self->mBand);
}

#define VERTEX(n, tu, tv, flags)    \
    vertices[n].u = tu;             \
    vertices[n].v = tv;             \
    vertices[n].q = 0x1000;         \
    vertices[n].mFlags = flags;     \
    vertices[n].r = 0x80;           \
    vertices[n].g = 0x80;           \
    vertices[n].b = 0x80;           \
    vertices[n].a = 0x80

static void StrapInitBand(Prim* prim, Texture* texture) {
    PrimVertex* vertices = prim->mVertices[0];

    VERTEX(0, 0, 0, 0x8FFF);
    VERTEX(1, 0x1000, 0, 0x8FFF);
    VERTEX(2, 0, 0x1000, 0xFFF);
    VERTEX(3, 0x1000, 0x1000, 0xFFF);
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
}

static s32 StrapInit(Strap* self, Body* holder, Body* weapon, Vec4* claspOffset, Vec4* buckleOffset, Vec4* corners, Lighting* light) {
    Texture* texture;
    Prim* prim;
    s32 i;

    fn_7F04272C(&self->mClasp, 0xBEBDCC, 0x12);
    ObjectSetLighting(self->mClasp.mObject, holder->mObject->mLight);
    fn_7F04272C(&self->mBuckle, 0xBEBDCD, 0x12);
    ObjectSetLighting(self->mBuckle.mObject, holder->mObject->mLight);
    self->mHolder = holder;
    self->mHolderPart = &holder->mObject->mParts[2].mMatrix;
    self->mWeapon = &weapon->mObject->mMatrix;
    self->mLight = light;
    self->mClaspOffset = *claspOffset;
    self->mClaspTurn = gNoAngles;
    self->mBuckleOffset = *buckleOffset;
    self->mBuckleTurn = gNoAngles;
    for (i = 0; i < 4; i++) {
        self->mCorners[i] = *corners++;
    }
    prim = self->mBand = PrimNew(0x70002, 1, 4, 0);
    texture = TextureFind(0xBEBDCE);
    PrimSetTexture(prim, texture);
    StrapInitBand(prim, texture);
    StrapMove(self);
    self->x14c_ = 0;
    return 0;
}

static void* StrapNew(Body* holder, Body* weapon, Vec4* claspOffset, Vec4* buckleOffset, Vec4* corners, Lighting* light) {
    Strap* self = ActorNew(8, 0x4000, sizeof(Strap), 0x60);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StrapUpdate, (ActorFunc)StrapEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StrapInit(self, holder, weapon, claspOffset, buckleOffset, corners, light) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewStrap(Body* holder, Body* weapon, Lighting* light) {
    Vec4 corners[4];
    Vec4 claspOffset;
    Vec4 buckleOffset;

    claspOffset.x = 0.0f;
    claspOffset.y = 70.0f;
    claspOffset.z = 176.0f;
    buckleOffset.x = 0.0f;
    buckleOffset.y = -55.0f;
    buckleOffset.z = 0.0f;
    corners[0].x = 0.0f;
    corners[0].y = -46.0f;
    corners[0].z = 13.0f;
    corners[1].x = 0.0f;
    corners[1].y = -46.0f;
    corners[1].z = -13.0f;
    corners[2].x = 45.0f;
    corners[2].y = -60.0f;
    corners[2].z = 102.0f;
    corners[3].x = 45.0f;
    corners[3].y = -60.0f;
    corners[3].z = 76.0f;
    return StrapNew(holder, weapon, &claspOffset, &buckleOffset, corners, light);
}
