#ifndef GAME_FIREWALL_H
#define GAME_FIREWALL_H

#include "Engine/Math.h"

/* A wall of fire for the cutscenes, 3.5 m wide, and its parts. Each copies the matrix. at NULL or no memory: NULL. */

/* The wall. Messages: 0 makes its fires and smokes, 1 turns them on, 2 off, 3 and 4: see kSpoutHold and kSpoutLetGo, 0x8000 is another matrix. */
void* NewFireWall(Matrix* at);                          /* 7F4195D8 */

/* What sends a cloud of puffs along the matrix's z every other frame. Off until message 0. */
void* NewSmokeSpout(Matrix* at);                        /* 7F419BC0 */
void* NewFireSpout(Matrix* at);                         /* 7F41A1E8 */

enum {
    kSpoutOn = 0,
    kSpoutOff = 1,
    kSpoutColor = 2,                /* r, g, b, a: up to 128 */
    kSpoutSize = 3,                 /* these three in percent */
    kSpoutSpeed = 4,
    kSpoutFrames = 5,
    kSpoutGoal = 6,                 /* x, y, z: a place for its clouds */
    kSpoutHold = 7,                 /* from now on its clouds get message 1 every frame */
    kSpoutLetGo = 8,                /* or 2 */
    kSpoutMatrix = 0x8000
};

/* An actor that does nothing itself but hand messages on to its children. */
void* NewActorGroup(Matrix* at);                        /* 7F41A370 */

#endif
