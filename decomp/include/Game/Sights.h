#ifndef GAME_SIGHTS_H
#define GAME_SIGHTS_H

#include "types.h"

/* The displays over the picture while Snake looks through something: files of pictures (Game/Layout.h). NULL: no memory. A cutscene calls the
   first one without its argument (Game/SceneEffects.c). */

void* NewScopeDisplay(f32 size);                            /* 7F252798  the item SCOPE */
void* NewPsg1Sight(s32 name);                               /* 7F2539E8  name: what messages it gets, 0: it stands higher */
void* NewNightVision(void);                                 /* 7F255688  the item N.V.G */

#endif
