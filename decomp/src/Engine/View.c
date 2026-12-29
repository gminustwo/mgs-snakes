#include "Engine/Matrix.h"
#include "Engine/GameState.h"
#include "Engine/Texture.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"

/* The camera of a channel: all the matrices that follow from it. And the fog. */

GXColor gFogColor = {0, 0, 0, 0};
f32 gFogStart = 50.0f;
f32 gFogEnd = 1310720.0f;
f32 gFogStartSet = 50.0f;
f32 gFogEndSet = 1310720.0f;
f32 gViewNear = 50.0f;
f32 gViewFar = 1310720.0f;
static Vec4 sFirstEye = {0.0f, 0.0f, 0.0f, 1.0f};
static Vec4 sFirstTarget = {0.0f, 0.0f, 1.0f, 1.0f};

void FogSetColor(s32 r, s32 g, s32 b) {
    if (r != gFogColor.r || g != gFogColor.g || b != gFogColor.b) {
        gFogIsOn = 0;
    }
    gFogColor.r = r;
    gFogColor.g = g;
    gFogColor.b = b;
}

void FogGetColor(s32* r, s32* g, s32* b) {
    *r = gFogColor.r;
    *g = gFogColor.g;
    *b = gFogColor.b;
}

void FogSetRange(f32 start, f32 end) {
    if (gFogStart != start || gFogEnd != end) {
        gFogIsOn = 0;
    }
    gFogStart = gFogStartSet = start;
    gFogEnd = gFogEndSet = end;
}

void FogSetRangeNow(f32 start, f32 end) {
    if (gFogStart != start || gFogEnd != end) {
        gFogIsOn = 0;
    }
    gFogStart = start;
    gFogEnd = end;
}

void ViewSetDepth(f32 nearest, f32 farthest) {
    gViewNear = nearest;
    gViewFar = farthest;
}

void ViewReset(void) {
    TextureArchivesForget();
    FogSetColor(0, 0, 0);
    FogSetRange(1310720.0f, 1376256.0f);
    ViewSetDepth(50.0f, 1310720.0f);
    lbl_8059F24C = 0;
    SetCameraLookAt(&gChannels[kChannelMain], &sFirstEye, &sFirstTarget, 2.0f);
    SetCameraLookAt(&gChannels[kChannelSecond], &sFirstEye, &sFirstTarget, 2.0f);
}

/* An eye at 0, 0, 0 is put just behind the target. */
void MatrixLookAt(Matrix* to, Vec4* eye, Vec4* target) {
    Mtx view;
    Vec up = {0.0f, 1.0f, 0.0f};
    Vec4 behind;

    if (0.0f == eye->x && 0.0f == eye->y && 0.0f == eye->z) {
        behind = *target;
        behind.z += 1.0f;
        eye = &behind;
    }
    C_MTXLookAt(view, (Vec*)eye, &up, (Vec*)target);
    fn_7F114E84(view, to);
}

void ViewSetup(Channel* channel, const Matrix* view, f32 zoom) {
    channel->mZoom = zoom;
    channel->mView = *view;
    MatrixInvert(&channel->mView, &channel->mCamera);
    MatrixTurned(&channel->mView, &channel->mViewTurned);
    MakeProjection(&channel->mProjection, channel->mZoom, 1.0f, 1.1666666f * channel->mWidth / channel->mHeight, 0.0f, 0.0f, 0.0f,
                   -1.0f, gViewNear, gViewFar);
    ChannelTurnCamera(channel, 0);
    MakeProjection(&channel->mProjection4096, channel->mZoom * (channel->mWidth / 2), 1.0f, 1.1666666f, 2048.0f, 2048.0f, 4096.0f,
                   16773120.0f, gViewNear, gViewFar);
    MakeProjection(&channel->mNearProjection, channel->mZoom, 1.0f, 1.1666666f * channel->mWidth / channel->mHeight, 0.0f, 0.0f, 0.0f,
                   -1.0f, 0.05f + gViewNear, gViewFar);
    MatrixToMtx(&channel->mNearProjection, (f32(*)[4])&channel->mNearProjectionTurned);
    MakeProjection(&channel->mNearProjection4096, channel->mZoom * (channel->mWidth / 2), 1.0f, 1.1666666f, 2048.0f, 2048.0f, 4096.0f,
                   16773120.0f, 0.05f + gViewNear, gViewFar);
    PSMTX44Concat(&channel->mView, &channel->mProjection, &channel->mWorldToScreen);
    PSMTX44Concat(&channel->mView, &channel->mProjection4096, &channel->mWorldTo4096);
    PSMTX44Concat(&channel->mView, &channel->mNearProjection, &channel->mWorldToNear);
    PSMTX44Concat(&channel->mView, &channel->mNearProjection4096, &channel->mWorldToNear4096);
    MatrixTurned(&channel->mWorldToNear, &channel->mWorldToNearTurned);
    MatrixTurned(&channel->mWorldToNear4096, &channel->mWorldToNear4096Turned);
}
