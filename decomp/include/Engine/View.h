#ifndef ENGINE_VIEW_H
#define ENGINE_VIEW_H

#include "Engine/Channel.h"
#include "Sdk/GX.h"

/* A channel's camera, and the fog that all channels share. */

extern GXColor gFogColor;           /* also what the screen is cleared to */
extern f32 gFogStart, gFogEnd;      /* the range now */
extern f32 gFogStartSet, gFogEndSet;            /* and the one it goes back to */
extern f32 gViewNear, gViewFar;

void FogSetColor(s32 r, s32 g, s32 b);
void FogGetColor(s32* r, s32* g, s32* b);
void FogSetRange(f32 start, f32 end);           /* both the range now and the one it goes back to */
void FogSetRangeNow(f32 start, f32 end);
void ViewSetDepth(f32 nearest, f32 farthest);   /* from the next ViewSetup on */
void ViewReset(void);
void MatrixLookAt(Matrix* to, Vec4* eye, Vec4* target);     /* world to camera */
void ViewSetup(Channel* channel, const Matrix* view, f32 zoom);
void MakeProjection(Matrix* to, f32 zoom, f32 scaleX, f32 scaleY, f32 x, f32 y, f32 depth, f32 depthScale, f32 nearest, f32 farthest);

void fn_7F1DED48(s32 on);                       /* the graphics chip's fog, for what is drawn from now on (Game/FogFade.c) */
extern s32 gFogIsOn, gFogIsOff;                 /* what it has set up last. Both 0: it must do it again */

#endif
