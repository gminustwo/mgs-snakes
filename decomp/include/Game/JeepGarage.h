#ifndef GAME_JEEPGARAGE_H
#define GAME_JEEPGARAGE_H

#include "Engine/Actor.h"
#include "Game/JeepChase.h"

/* The jeep before the chase (Game/JeepGarage.c): Meryl or Otacon starts it while Snake stands behind its gun and keeps the guards off,
 * then it goes back, turns, and leaves. The chase itself has others (Game/Jeep.h). What happens there is partly a guess. */

/* What its driver is told, as JeepChase.mDriver, with two more bits: */
enum {
    kDriverLooks = 0x2000,          /* at Snake */
    kDriverIsNew = 0x1000           /* nobody asks for it */
};
extern s32 gGarageDriver;           /* 80559678 */

/* Game/JeepGarageDriver.c. matrix isn't used */
void* NewGarageDriver(Control* jeep, Matrix* matrix, s32 isOtacon);             /* 7F0AEFE0 */

/* Game/JeepGarageGun.c: Snake behind the gun */
void* NewGarageGun(Control* jeep, Matrix* matrix);                              /* 7F0B01C8 */

#endif
