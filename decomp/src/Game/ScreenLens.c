#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/CurveTools.h"
#include "Game/ScreenLens.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

/* A round lens that lies flat (across x and z) at a place in the world: a disk that shows a copy of the picture, of a wider circle than its own. */

enum { kLensPoints = 20 };          /* the middle, then the edge */

typedef struct ScreenLens {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    Matrix* mAt;                    /* 0x034 */
    Vec4 mPoints[kLensPoints];      /* 0x038 */
    Vec4 mSeen[kLensPoints];        /* 0x178  the place whose picture each point shows */
    Mtx mView;                      /* 0x2B8 */
    Matrix mProjection;             /* 0x2E8  as the graphics library has it */
    f32 mSize;                      /* 0x328 */
} ScreenLens;
CHECK_SIZEOF(ScreenLens, 0x32C);

static void ScreenLensMove(ScreenLens* self) {
    Mtx place, scale, view;
    u16 angle, turned;
    f32 x, y, z;
    s32 i;

    angle = 0;
    for (i = 0; i < kLensPoints; i++) {
        if (i != 0) {
            x = self->mSize * SinDegrees(&angle);
            y = 0.0f;
            turned = angle + 90;
            z = self->mSize * SinDegrees(&turned);
            angle += 20;
        } else {
            z = y = x = 0.0f;
        }
        self->mPoints[i].x = x + self->mAt->mRow[3].x;
        self->mPoints[i].y = y + self->mAt->mRow[3].y;
        self->mPoints[i].z = z + self->mAt->mRow[3].z;
        self->mSeen[i].x = 1.25f * x + self->mAt->mRow[3].x;
        self->mSeen[i].y = y + self->mAt->mRow[3].y;
        self->mSeen[i].z = 1.25f * z + self->mAt->mRow[3].z;
    }
    PSMTXIdentity(place);
    PSMTXIdentity(scale);
    PSMTXScale(scale, 1.0f, 1.0f, 1.0f);
    PSMTXConcat(place, scale, place);
    place[0][3] = 0.0f;
    place[1][3] = 0.0f;
    place[2][3] = 0.0f;
    PSMTXIdentity(place);
    MatrixToMtx(&gChannels[0].mView, view);
    PSMTXConcat(view, place, self->mView);
    MTX44Transpose(&gChannels[0].mProjection, &self->mProjection);
}

static void ScreenLensDraw(ScreenLens* self) {
    Mtx scale;
    GXTexObj texture;
    f32 projection[7];
    f32 viewport[6];
    f32 u, v, depth;
    void* copy;
    s32 i;

    GXSetProjection((f32(*)[4])&self->mProjection, 0);
    GXGetProjectionv(projection);
    GXGetViewportv(viewport);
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
    PSMTXIdentity(scale);
    PSMTXScale(scale, 1.0f, 1.0f, 1.0f);
    GXLoadTexMtxImm(scale, 30, 0);
    GXSetTexCoordGen(0, 1, 4, 30);
    {
        GXColor white = {255, 255, 255, 255};

        GXSetTevColor(1, white);
    }
    GXSetTevOrder(0, 0, 0, 4);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(13, 1);
    GXSetBlendMode(1, 4, 7, 0);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXLoadPosMtxImm(self->mView, 0);
    GXLoadNrmMtxImm(self->mView, 0);
    fn_8004D870();
    GXBegin(0xA0, 2, kLensPoints);
    for (i = 0; i < kLensPoints; i++) {
        GXProject(self->mSeen[i].x, self->mSeen[i].y, self->mSeen[i].z, self->mView, projection, viewport, &u, &v, &depth);
        GXPosition3f32(self->mPoints[i].x, self->mPoints[i].y, self->mPoints[i].z);
        GXColor4u8(255, 255, 255, 255);
        u /= 512.0f;
        if (u < 0.0f) {
            u = 0.0f;
        } else if (u > 1.0f) {
            u = 1.0f;
        }
        v /= 448.0f;
        if (v < 0.0f) {
            v = 0.0f;
        } else if (v > 1.0f) {
            v = 1.0f;
        }
        GXTexCoord2f32(u, v);
    }
    GXEnd();
    fn_8004D990();
    GXSetZMode(1, 3, 1);
}

static void ScreenLensUpdate(ScreenLens* self) {
    ScreenLensMove(self);
}

static void ScreenLensEnd(ScreenLens* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 ScreenLensSet(ScreenLens* self, Matrix* at, f32 size) {
    self->mAt = at;
    self->mSize = size;
    return 1;
}

static s32 ScreenLensInit(ScreenLens* self) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 140);
    if (self->mDraw == NULL) {
        return -1;
    }
    ScreenLensMove(self);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)ScreenLensDraw, self);
    return 0;
}

/* 0: it is shown, 1: hidden, 2: another size */
static s32 ScreenLensMessage(ScreenLens* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 2:
        self->mSize = words[1];
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewScreenLens(Matrix* at, f32 size) {
    ScreenLens* self = ActorNew(6, 0x2000, sizeof(ScreenLens), 0);

    if (self == NULL) {
        return NULL;
    }
    if (!ScreenLensSet(self, at, size)) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScreenLensUpdate, (ActorFunc)ScreenLensEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ScreenLensInit(self)) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetMessage(self, (ActorMessageFunc)ScreenLensMessage);
    return self;
}
