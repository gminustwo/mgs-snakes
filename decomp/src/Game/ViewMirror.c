#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Game/AxisTurn.h"
#include "Game/HudFlags.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

/* A mirror that is a picture of its own: the second channel looks at the world from behind the plane, and is drawn before the first. */
typedef struct ViewMirror {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20 */
    s32 mMap;                       /* 0x24 */
    s32 mAxis;                      /* 0x28  0: x, 1: y, 2: z */
    Vec4 mAt;                       /* 0x2C  a point of the plane */
    Vec4 mPlane;                    /* 0x3C  the way it faces; w: how far it is, below 0 */
    s32 mIsOn;                      /* 0x4C  what is wanted, */
    s32 mIsShown;                   /* 0x50  and what is */
    s32 x54_;                       /* 0x54  the first channel's x3a8_ without the mirror */
    s32 mMoves;                     /* 0x58  the plane goes with mPart */
    s32 x5c_;                       /* 0x5C  the script's "c" */
    Matrix* mPart;                  /* 0x60  nothing here sets it */
    Vec4 mPartAt;                   /* 0x64  mAt and mPlane, seen from there */
    u8 x74_[0x1C];
    Vec4 mPartWay;                  /* 0x90 */
} ViewMirror;
CHECK_SIZEOF(ViewMirror, 0xA0);

extern ViewMirror* lbl_80580C80;    /* the last one, NULL: none */

static void ViewMirrorUpdate(ViewMirror* self) {
    Matrix camera;
    Matrix view;
    Vec4 at;
    Message* message;
    s32 i, count;

    fn_7F2D2EE0();
    if (gPause == 0) {
        count = MessagesFor(self->mName, &message);
        if (count > 0) {
            for (i = 0; i < count; i++) {
                switch (message->mWords[0]) {
                case 0:
                    self->mIsOn = 0;
                    break;
                case 1:
                    self->mIsOn = 1;
                    break;
                }
                message++;
            }
        }
    }
    if (self->mMoves) {
        MatrixApply(self->mPart, &self->mPartAt, &self->mAt);
        MatrixApply(self->mPart, &self->mPartWay, &self->mPlane);
        VecNormalize(&self->mPlane, &self->mPlane);
        self->mPlane.w = -PSVECDotProduct(&self->mPlane, &self->mAt);
    }
    if (self->mIsOn) {
        f32 x;                      /* how far along the plane's normal */

        camera = gChannels[kChannelMain].mCamera;
        x = camera.mRow[3].x * self->mPlane.x + camera.mRow[3].y * self->mPlane.y + camera.mRow[3].z * self->mPlane.z + camera.mRow[3].w * self->mPlane.w;
        camera.mRow[3].x -= 2.0f * x * self->mPlane.x;
        camera.mRow[3].y -= 2.0f * x * self->mPlane.y;
        camera.mRow[3].z -= 2.0f * x * self->mPlane.z;
        x = camera.mRow[0].x * self->mPlane.x + camera.mRow[0].y * self->mPlane.y + camera.mRow[0].z * self->mPlane.z;
        camera.mRow[0].x -= 2.0f * x * self->mPlane.x;
        camera.mRow[0].y -= 2.0f * x * self->mPlane.y;
        camera.mRow[0].z -= 2.0f * x * self->mPlane.z;
        x = camera.mRow[1].x * self->mPlane.x + camera.mRow[1].y * self->mPlane.y + camera.mRow[1].z * self->mPlane.z;
        camera.mRow[1].x -= 2.0f * x * self->mPlane.x;
        camera.mRow[1].y -= 2.0f * x * self->mPlane.y;
        camera.mRow[1].z -= 2.0f * x * self->mPlane.z;
        x = camera.mRow[2].x * self->mPlane.x + camera.mRow[2].y * self->mPlane.y + camera.mRow[2].z * self->mPlane.z;
        camera.mRow[2].x -= 2.0f * x * self->mPlane.x;
        camera.mRow[2].y -= 2.0f * x * self->mPlane.y;
        camera.mRow[2].z -= 2.0f * x * self->mPlane.z;
        MatrixInvert(&camera, &view);
        gChannels[kChannelSecond].mCamera = camera;
        gChannels[kChannelSecond].mView = view;
        if (self->mMoves) {
            MatrixApply(&gChannels[kChannelMain].mView, &self->mAt, &at);
            MatrixApply(&gChannels[kChannelMain].mProjection, &at, &at);
            MakeProjection(&gChannels[kChannelSecond].mProjection, gChannels[kChannelMain].mZoom, 1.0f,
                           1.1666666f * gChannels[kChannelMain].mWidth / gChannels[kChannelMain].mHeight, 0.0f, 0.0f, 0.0f, -1.0f, -at.w,
                           gViewFar);
        } else {
            gChannels[kChannelSecond].mProjection = gChannels[kChannelMain].mProjection;
        }
        gChannels[kChannelSecond].mNearProjection = gChannels[kChannelMain].mNearProjection;
        gChannels[kChannelSecond].mZoom = gChannels[kChannelMain].mZoom;
        PSMTX44Concat(&view, &gChannels[kChannelSecond].mProjection, &gChannels[kChannelSecond].mWorldToScreen);
        PSMTX44Concat(&view, &gChannels[kChannelSecond].mNearProjection, &gChannels[kChannelSecond].mWorldToNear);
        MatrixTurned(&gChannels[kChannelSecond].mView, &gChannels[kChannelSecond].mViewTurned);
        MatrixTurned(&gChannels[kChannelSecond].mNearProjection, &gChannels[kChannelSecond].mNearProjectionTurned);
        MatrixTurned(&gChannels[kChannelSecond].mWorldToNear, &gChannels[kChannelSecond].mWorldToNearTurned);
        if (!self->mIsShown) {
            ChannelSetScreen(&gChannels[kChannelSecond], gChannels[kChannelMain].mX, gChannels[kChannelMain].mY,
                             gChannels[kChannelMain].mWidth, gChannels[kChannelMain].mHeight);
            gChannels[kChannelSecond].mGroups = (s32)CurrentTexture(self->mMap);
            gChannels[kChannelSecond].mFlags = kChannelOn;
            ChannelsSetSwapped(1);
            self->x54_ = gChannels[kChannelMain].x3a8_;
            gChannels[kChannelMain].x3a8_ = 0;
            self->mIsShown = 1;
            ChannelSetMirrored(&gChannels[kChannelSecond], 1);
            HudFlagsSet(0x20);
        }
        gChannels[kChannelSecond].mGroups = (s32)CurrentTexture(self->mMap);
    } else if (self->mIsShown) {
        gChannels[kChannelSecond].mFlags = 0;
        ChannelSetMirrored(&gChannels[kChannelSecond], 0);
        ChannelsSetSwapped(0);
        gChannels[kChannelMain].x3a8_ = self->x54_;
        self->mIsShown = 0;
        HudFlagsClear(0x20);
    }
}

static void ViewMirrorEnd(ViewMirror* self) {
    lbl_80580C80 = NULL;
}

static s32 ViewMirrorInit(ViewMirror* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    lbl_80580C80 = self;
    if (ScriptFind('p') != NULL) {
        self->mAt.x = ScriptNextNumber();
        self->mAt.y = ScriptNextNumber();
        self->mAt.z = ScriptNextNumber();
        self->mAt.w = 1.0f;
    }
    self->mPlane.z = self->mPlane.y = self->mPlane.x = 0.0f;
    if (ScriptFind('a') != NULL) {
        self->mAxis = ScriptNextNumber();
        switch (self->mAxis) {
        case 0:
            self->mPlane.x = 1.0f;
            break;
        case 1:
            self->mPlane.y = 1.0f;
            break;
        case 2:
            self->mPlane.z = 1.0f;
            break;
        }
    }
    if (ScriptFind('n') != NULL) {
        self->mPlane.x = ScriptNextNumber();
        self->mPlane.y = ScriptNextNumber();
        self->mPlane.z = ScriptNextNumber();
        VecNormalize(&self->mPlane, &self->mPlane);
    }
    if (ScriptFind('e') != NULL) {
        self->mIsOn = 1;
    }
    self->mMoves = 0;
    self->x5c_ = 0;
    if (ScriptFind('s') != NULL) {
        self->mMoves = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        self->x5c_ = ScriptNextNumber();
    }
    self->mPlane.w = -PSVECDotProduct(&self->mPlane, &self->mAt);
    return 0;
}

void* NewViewMirror(s32 name, s32 map) {
    ViewMirror* self = ActorNew(10, 0x2000, sizeof(ViewMirror), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ViewMirrorUpdate, (ActorFunc)ViewMirrorEnd);
        if (ViewMirrorInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* A pass of the mirrored channel, one of the last (sPasses in Engine/Channel.c): writes only depth, over the whole plane, so that what is
   drawn later is kept behind it (a guess). */
void fn_7F2C9350(Channel* channel, s32 buffer) {
    Mtx view;
    Matrix projection;

    if (channel->mNumber != kChannelSecond || !(channel->mFlags & kChannelMirrored)) {
        return;
    }
    MTX44Transpose(&gChannels[kChannelMain].mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    MatrixToMtx(&gChannels[kChannelMain].mView, view);
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
    GXClearVtxDesc();
    GXSetNumTevStages(1);
    GXSetNumTexGens(0);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorIn(0, 15, 15, 15, 12);
    GXSetTevAlphaIn(0, 7, 7, 7, 6);
    GXSetColorUpdate(0);
    GXSetAlphaUpdate(0);
    DrawSetCull(0, 0);
    if (lbl_80580C80 != NULL) {
        ViewMirror* mirror = lbl_80580C80;
        Vec4 at = mirror->mAt;
        Vec4 size = {0.0f, 0.0f, 0.0f, 0.0f};

        if (!mirror->mPlane.x) {
            size.x = 10000.0f;
        }
        if (!mirror->mPlane.y) {
            size.y = 10000.0f;
        }
        if (!mirror->mPlane.z) {
            size.z = 10000.0f;
        }
        GXSetVtxDesc(9, 1);
        GXSetVtxDesc(13, 1);
        GXSetZMode(1, 6, 1);
        GXSetBlendMode(1, 1, 0, 0);
        GXSetDither(1);
        GXSetAlphaCompare(7, 0, 0, 7, 0);
        GXSetTevColor(1, (GXColor){255, 255, 255, 255});
        GXBegin(kGXQuads, 3, 4);
        GXPosition3s16(at.x - size.x + 500.0f, at.y - size.y, at.z - size.z);
        GXTexCoord2s16(0, 0);
        GXPosition3s16(at.x - size.x + 500.0f, at.y - size.y, at.z + size.z);
        GXTexCoord2s16(0, 0);
        GXPosition3s16(at.x - size.x + 500.0f, at.y + size.y, at.z + size.z);
        GXTexCoord2s16(0, 0);
        GXPosition3s16(at.x - size.x + 500.0f, at.y + size.y, at.z - size.z);
        GXTexCoord2s16(0, 0);
        GXEnd();
        GXSetZMode(1, 3, 1);
    }
}
