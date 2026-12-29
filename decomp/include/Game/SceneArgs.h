#ifndef GAME_SCENEARGS_H
#define GAME_SCENEARGS_H

#include "Engine/Math.h"

struct Actor;
struct Body;
struct Control;
struct Object;

/* What a cut scene gives to the actors that it makes by name (gAllActors): the second argument of their functions. Read from what the
   functions in Game/SceneStarts.c take; the names are guesses. */
typedef struct SceneArgs {
    s32 mWhat;                      /* 0x00  a figure of the scene, or a kind */
    s32 x04_[7];
    Vec4 mVectors[2];               /* 0x20  angles (radians), a place, sizes: what the actor takes them for */
    s32 mNumbers[6];                /* 0x40 */
} SceneArgs;
CHECK_SIZEOF(SceneArgs, 0x58);

/* The figures of the scene. */
void* fn_7F19943C(s32 what);                    /* the actor of one, NULL: none */
struct Control* fn_7F19945C(void* figure);      /* what one answers, NULL of NULL: its control, */
struct Body* fn_7F199494(void* figure);         /* its body, */
struct Object* fn_7F1994CC(void* figure);       /* its object, */
Matrix* fn_7F199504(void* figure, s32 part);    /* that part's matrix; -1: the object's */

#endif
