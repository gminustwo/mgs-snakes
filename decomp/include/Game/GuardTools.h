#ifndef GAME_GUARDTOOLS_H
#define GAME_GUARDTOOLS_H

#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"

/* Game/GuardTools.c: small functions that the guards' files share. Game/Effects.h, Game/Control.h, Game/Motion.h and Game/Watcher.h
 * declare the others. */

extern Vec4 gFromHead;              /* 7F47C538  0, 600, 200: from the part of the head */
extern s32 gZoneLengths[7][7];      /* 80572F58  how far it is from one zone to the other, 0: not known. WatcherHelp.c fills it, fn_7F17465C reads it */

void fn_7F173514(void);                                     /* counts an alarm in GameState.x16a_ (a guess) */
void fn_7F1735CC(void);                                     /* one more in GameState.x15ba_, 30000 at most */
f32 fn_7F1736F0(Vec4* at, s32 map, s32 r5, s32 r6);         /* how high the ground is there, -1000000: none */
s32 fn_7F173760(Vec4* at);                                  /* how far from the camera, by its zoom */
s32 fn_7F1738C8(MotionLayer* layer);                        /* its frame */
s32 fn_7F173918(s32 maps1, s32 maps2);                      /* 1: they have a map in common, or both are shown now */
s32 fn_7F173A34(Control* control, f32 length);              /* the slope of the ground in front of it */
void fn_7F173AF0(void** actor);                             /* ends it, and clears the pointer */
s32 fn_7F1742B4(const Vec4* from, const Vec4* to);          /* how far it is, seen from above */
s32 fn_7F1743E8(s32 a, s32 b);                              /* AngleBetween */
s32 fn_7F174404(const Vec4* a, const Vec4* b);              /* how far it is */
s32 fn_7F17443C(const Vec4* a, const Vec4* b, s32 range);   /* 1: near each other, whatever their heights */
void fn_7F174790(s32 name, ScriptArgs* args);               /* ScriptCall, 0: nothing */
s32 fn_7F17465C(s32 count, s32* order);                     /* the shortest way through all of gZoneLengths */
s32 fn_7F174860(Vec4* to);                                  /* reads an option's points; how many there are */
s32 fn_7F174920(Vec4* to, s32* maps);                       /* the same with their maps' bits */
s32 fn_7F174A24(void);                                      /* calls all functions that an option names; how many */

#endif
