#ifndef GAME_RAPPEL_H
#define GAME_RAPPEL_H

#include "Engine/Actor.h"

/* Snake on a rope at the outside of the tower: he climbs, walks along the wall and kicks himself off it. */

void* fn_7F0B357C(s32 name, s32 map);       /* NewRappel: from the script */
s32 fn_7F0B3544(void);                      /* RappelIsFirstPerson: 1 while he looks through his own eyes */

struct Rappel;
extern struct Rappel* lbl_8055969C;          /* NULL: he isn't there; 7F2C70C8 reads it, too */

#endif
