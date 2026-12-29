#ifndef GAME_MAP_H
#define GAME_MAP_H

#include "Engine/Actor.h"
#include "Game/Control.h"

/* The maps of a stage, up to 31. A map has a bit of its own, which actors and drawings carry (gCurrentMap); bits for what is drawn along
 * with it; and the bit of the ground it stands on, which several maps may share. */

enum { kMaps = 31 };

typedef struct Map {
    s32 mName;                      /* 0x00  0: not used */
    s32 mBit;                       /* 0x04 */
    s32 mGroups;                    /* 0x08  Object.mGroups, Prim.mGroups */
    s32 mGround;                    /* 0x0C */
    void* mLights;                  /* 0x10  its file of lights */
} Map;
CHECK_SIZEOF(Map, 0x14);

extern Map gMapList[kMaps];         /* 805569D8 */
extern s32 gMapCount;               /* 80556C44 */

s32 MapBit(s32 number);                             /* 7F01C018 */
u32 MapBitAgain(s32 number);                        /* 7F01B034  the same */
s32 MapNumberAgain(s32 bit);                        /* 7F01B054  MapNumber */
s32 GroundsMaps(s32 grounds);                       /* 7F01B120  the maps that stand on one of these */
s32 ChannelMaps(s32 channel);                       /* 7F01B16C  the maps it shows */
s32 MapsGrounds(s32 maps);                          /* 7F01B1CC */
Actor* MapsInit(void);                              /* 7F01B5E0 */
Map* MapOfBits(s32 maps);                           /* 7F01B710  the first of them */
Map* MapFind(u32 name);                             /* 7F01B74C */
s32 MapBitOfName(u32 name);                         /* 7F01B788  0: no such map */
s32 MapNameOfBits(s32 maps);                        /* 7F01B7CC */
void ControlSetGround(Control* control, u32 ground);        /* 7F01B9FC  puts it in the first map there */
void ControlSetMaps(Control* control, s32 maps);            /* 7F01BA5C */
s32 MapsAt(s32 maps, const Vec4* at);               /* 7F01BADC  those of them with ground under a point; 0: of all */
void MapsShow(void);                                /* 7F01BB48  every channel's maps, by ChannelSetMaps and the doors */
void ChannelSetOn(s32 channel, s32 flags);          /* 7F01BC6C */
s32 ControlPass(Control* control, const Vec4* before);      /* 7F01BCA8  goes to another map where a passage is. 1: it did */
extern s32 gAllMaps;                                /* 8055690C  the bits of all that are loaded */
extern s32 gActorMap;                               /* 805567D0  see MapSetCurrent */

#endif
