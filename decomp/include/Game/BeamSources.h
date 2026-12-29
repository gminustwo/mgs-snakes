#ifndef GAME_BEAMSOURCES_H
#define GAME_BEAMSOURCES_H

#include "Engine/Math.h"

/* Lights whose beam somebody can stand in: each is known by the address of its place, and has the angles it shines at. What is added in one
 * frame is on the list in the next. 7F205810 makes a shadow of Snake's parts in the beam (a guess). */

enum { kBeamSources = 64 };

/* the list of this frame, without gaps; NULL after the last one */
extern const Angles* lbl_8057594C[kBeamSources];
extern const Vec4* lbl_80575A4C[kBeamSources];
extern s32 lbl_80575D4C;                    /* how many */
/* and what is known for the next one, NULL: free */
extern const Angles* lbl_80575B4C[kBeamSources];
extern const Vec4* lbl_80575C4C[kBeamSources];

void BeamSourceRemove(const Vec4* place);                       /* 7F1F7CE4 */
void BeamSourceAdd(const Vec4* place, const Angles* angles);    /* 7F1F7D28  not twice; starts the actor that makes the list */

#endif
