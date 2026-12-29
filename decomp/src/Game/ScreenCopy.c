#include "Game/ScreenCopy.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

typedef struct ScreenPoint {
    f32 u, v;
} ScreenPoint;

static void ScreenCopySetCorners(ScreenCopy* self) {
    Vec4 corners[4] = {
        {-256.0f, 224.0f, 0.0f, 0.0f},
        {-256.0f, -224.0f, 0.0f, 0.0f},
        {256.0f, 224.0f, 0.0f, 0.0f},
        {256.0f, -224.0f, 0.0f, 0.0f},
    };
    s32 i;

    for (i = 0; i < 4; i++) {
        self->mCorners[i].x = corners[i].x;
        self->mCorners[i].y = corners[i].y;
        self->mCorners[i].z = corners[i].z;
    }
}

void ScreenCopyDraw(ScreenCopy* self) {
    GXTexObj texture;
    ScreenPoint points[4] = {{1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}};
    Vec normals[4] = {{1.0f, 1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}};
    Mtx textureMatrix;
    f32 projection[4][4];
    Mtx unused;
    Mtx view;
    Matrix place;
    s32 i;
    void* copy;

    C_MTXOrtho(projection, 224.0f, -224.0f, -256.0f, 256.0f, 1.0f, 3000.0f);
    GXSetProjection(projection, 1);
    copy = fn_8004C3D0();
    GXSetTexCopySrc(0, 0, 512, 448);
    if (copy != NULL) {
        fn_8004B588(4, 1);
        GXSetTexCopyDst(512, 448, kGXRgba8, 0);
        GXInitTexObj(&texture, copy, 512, 448, kGXRgba8, 0, 0, 0);
    } else {
        copy = fn_8004C6F0();
        fn_8004B784(4, 0);
        GXSetTexCopyDst(512, 448, 4, 0);
        GXInitTexObj(&texture, copy, 512, 448, 4, 0, 0, 0);
    }
    GXCopyTex(copy, 0);
    GXPixModeSync();
    GXSetZMode(1, 3, 1);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 8, 2, 15);
    GXLoadTexObj(&texture, 0);
    PSMTXIdentity(textureMatrix);
    GXLoadTexMtxImm(textureMatrix, kGXTexMtx0, 0);
    GXSetTexCoordGen(0, 1, 4, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    {
        GXColor white = {255, 255, 255, 255};

        GXSetTevColor(1, white);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(10, 1);
    GXSetVtxDesc(13, 1);
    GXSetBlendMode(0, 4, 7, 0);
    PSMTX44Identity(&place);
    place.mRow[3].z = -1.0f;
    PSMTXIdentity(unused);
    MatrixToMtx(&place, view);
    GXLoadPosMtxImm(view, 0);
    GXLoadNrmMtxImm(view, 0);
    fn_8004D870();
    GXBegin(kGXTriangleStrip, 2, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(self->mCorners[i].x, self->mCorners[i].y, self->mCorners[i].z);
        GXColor4u8(255, 255, 255, 255);
        GXNormal3f32(normals[i].x, normals[i].y, normals[i].z);
        GXTexCoord2f32(points[i].u, points[i].v);
    }
    GXEnd();
    fn_8004D990();
    GXSetZMode(1, 3, 1);
}

void ScreenCopyUpdate(ScreenCopy* self) {
}

void ScreenCopyEnd(ScreenCopy* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 ScreenCopyInit(ScreenCopy* self) {
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 140);
    if (self->mDraw == NULL) {
        return -1;
    }
    ScreenCopySetCorners(self);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)ScreenCopyDraw, self);
    self->mDraw->mFlags |= kDrawCallNotIn;
    return 0;
}

s32 ScreenCopyMessage(ScreenCopy* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

ScreenCopy* NewScreenCopy(Matrix* matrix) {
    ScreenCopy* self = ActorNew(6, 0x2000, sizeof(ScreenCopy), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScreenCopyUpdate, (ActorFunc)ScreenCopyEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ScreenCopyInit(self) != 0) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetMessage(self, (ActorMessageFunc)ScreenCopyMessage);
    return self;
}
