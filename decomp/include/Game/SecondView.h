#ifndef GAME_SECONDVIEW_H
#define GAME_SECONDVIEW_H

#include "types.h"

/* The small picture in the corner with somebody else's view. See Game/Effects.h for fn_7F22ED88, which hides it. */

void* NewSecondView(s32 name, s32 script);                  /* 7F22EC9C  a command of the script's; there is only one */
void SecondViewUncover(void);                               /* 7F22EDEC  fn_7F22ED88 undone */
s32 SecondViewShows(void);                                  /* 7F22EF5C  for the script */

struct Vec4;
void* fn_7F22EEB8(struct Vec4* eye, struct Vec4* target, s32 frames, s32 x4c, f32 zoom, f32 zoomEnd, f32 zoomStep, s32 map);

#endif
