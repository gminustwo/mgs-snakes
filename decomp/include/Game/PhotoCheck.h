#ifndef GAME_PHOTOCHECK_H
#define GAME_PHOTOCHECK_H

#include "types.h"

/* What Snake sees through the held camera. The script says what it wants to know about: squares in the room and parts of objects; its functions
   are told what became of each. */

struct HeldCamera;                  /* Game/HeldCamera.h */

enum { kPhotoPrepare = 0, kPhotoLook = 1 };     /* first a line goes to each of them; what was in the way is known in the next frame.
                                                   Nobody calls it with the second one any more */

extern s32 lbl_80580950;            /* how many squares */
extern s32 lbl_80580954;            /* how many parts */
extern s32 lbl_80580958;            /* a script's function for the end, 0: none */

void PhotoCheck(struct HeldCamera* camera, s32 step);       /* 7F243224 */

#endif
