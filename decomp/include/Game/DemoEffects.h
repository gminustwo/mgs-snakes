#ifndef GAME_DEMOEFFECTS_H
#define GAME_DEMOEFFECTS_H

#include "Engine/Math.h"

/* Actors that cutscenes start and little else uses; see also Game/SceneActors.h. NULL: no memory. (The names are guesses.) */

struct Object;
struct Control;

void* NewDemoSparks(const Matrix* at, Vec4* color);             /* 7F1A612C  bits that fly off, by messages */
/* 7F1A6340  message 0 with a second word starts a shape around that figure (NewLimbSnowOn); the rest is passed on to that */
void* NewDemoFigureGlow(struct Object* object, struct Control* control, s16 r5, s16 r6, s16 r7, s16 r8, s32 r9, f32 f1, f32 f2, u32 color,
                        u32 color2, s32 rsc, s32 rs10);
/* 7F1A7588  the last picture is drawn over the new one, again and again. Times: 300 a second. period: how often a new picture is taken,
   fadeColor: in how long it fades (0: not), fadeAlpha: only counted; both and r7 0: a NewStutter instead */
void* NewPictureTrail(s32 time, s32 period, s32 fadeColor, s32 fadeAlpha, s32 r7);
s32 PictureFadeIsOn(void);                                       /* 7F1A769C  one of these needs the picture's memory */
void* NewCamcorder(void);                                       /* 7F1B08E0  see Game/Camcorder.c */
void* NewDemoSight(void);                                       /* 7F1A8A5C  the display of a sight over the picture; 0 shows, 1 hides */

#endif
