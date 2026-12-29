#include "Engine/Display.h"
#include "Engine/ViewClear.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectPass.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* The usual way to point a camera, and the pass that clears a channel's part of the screen. */




void SetCameraLookAt(Channel* channel, Vec4* eye, Vec4* target, f32 zoom) {
    Matrix view, camera;

    MatrixLookAt(&view, eye, target);
    MatrixInvert(&view, &camera);
    MatrixTurnZ(&camera, &camera, eye->w);
    MatrixInvert(&camera, &view);
    ViewSetup(channel, &view, zoom);
}

void ChannelPassClear(Channel* channel, s32 buffer) {
    fn_8004D778(channel->mWidth, channel->mHeight, channel->mX, channel->mY);
    if (channel->x3a8_ != 0) {
        ScreenClear(channel->mWidth, channel->mHeight, channel->mX, channel->mY, channel->x3a8_);
    }
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
    GXSetZMode(1, 3, 1);
    if (channel->mNumber > 0) {
        fn_8004B460();
    }
    lbl_80561AB4.mState = -1;
}

/* A quad over the whole view, as far away as can be. */
void ScreenClear(s32 width, s32 height, s32 x, s32 y, s32 mode) {
    GXColor color = gFogColor;

    color.a = 0;
    fn_7F2EAFE0();
    fn_7F2EA8C0();
    fn_7F2EA944();
    GXSetAlphaUpdate(1);
    GXSetZMode(1, 7, 1);
    if (mode == 2) {
        GXSetColorUpdate(0);
    } else {
        GXSetColorUpdate(1);
    }
    GXSetBlendMode(1, 1, 0, 0);
    GXSetDither(1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetTevColor(1, color);
    GXBegin(kGXQuads, 3, 4);
    GXPosition3s16(0, 0, -0x7FFF);
    GXPosition2s16(0, 0);           /* the place in the picture */
    GXPosition3s16(0x2000, 0, -0x7FFF);
    GXPosition2s16(0, 0);
    GXPosition3s16(0x2000, 0x1C00, -0x7FFF);
    GXPosition2s16(0, 0);
    GXPosition3s16(0, 0x1C00, -0x7FFF);
    GXPosition2s16(0, 0);
    GXEnd();
    GXSetZMode(1, 3, 1);
}

void ChannelShowGroups(s32 channel, s32 groups) {
    gChannels[channel].mGroups |= groups;
}

void MapsShowAll(void) {
    gShowAllMaps = 1;
}

void MapsShowSome(void) {
    gShowAllMaps = 0;
}
