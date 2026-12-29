#ifndef GAME_CASTSHADOWS_H
#define GAME_CASTSHADOWS_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* The shadows of everybody who walks about (Engine/Shadow.c draws them). */

/* What the light that makes Snake's shadow is. */
typedef struct ShadowLight {
    Vec4 mPosition;                 /* 0x00 */
    Vec4 mDirection;                /* 0x10  from there to him */
    s32 x20_;
    s32 mKind;                      /* 0x24  1: it shines in one direction */
    f32 mZoom;                      /* 0x28 */
    f32 mRadius;                    /* 0x2C */
} ShadowLight;
CHECK_SIZEOF(ShadowLight, 0x30);

extern ShadowLight* lbl_80580A18;   /* the lights */
extern s32 lbl_80580A1C;            /* and how many */

extern Mtx gShadowRampMatrix;            /* from the light's space to the ramp of its distance (a guess) */
GXTexObj* ShadowRamp(void);         /* 7F2CAE64  the ramp's texture; NULL: there are no shadows now */

void* NewCastShadows(s32 name, s32 map);                        /* 7F2CAEFC  from a script */
void* NewSceneCastShadows(s32 name, f32 distance, s32 dark);     /* 7F2CB23C  for a cutscene: each has the light that is brightest where it is */

#endif
