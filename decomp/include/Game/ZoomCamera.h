#ifndef GAME_ZOOMCAMERA_H
#define GAME_ZOOMCAMERA_H

#include "Engine/Pad.h"
#include "Game/Camera.h"

/* The camera that looks through a scope: the player zooms. (The names of the parameters are guesses.) */

/* An actor; NULL: no memory. *made: its camera. */
void* fn_7F27FF9C(Camera** made, Camera* from, Pad* pad, s32 r6, f32 least, f32 most, f32 step, s32 name);      /* the callers make name last */
void* fn_7F280274(Camera* camera);                          /* an actor that goes with it; NULL: a fixed zoom */
void fn_7F27FB98(f32 zoom);                                 /* sets lbl_805804A0 */
void fn_7F27FBA4(void);                                     /* sets it back */

#endif
