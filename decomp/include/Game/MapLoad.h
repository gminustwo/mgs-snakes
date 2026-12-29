#ifndef GAME_MAPLOAD_H
#define GAME_MAPLOAD_H

#include "Game/Ground.h"

/* A stage's map files (letter 'h'): their pointers are made from places in the file, and what isn't in it is worked out. Most lists are
   described in Game/Ground.h. */

/* What a wall gets on top, */
typedef struct WallMore {
    s32 mPointCount;                /* 0x0 */
    s32 x4_;                        /* 0x4  GroundCell.x1e_ */
    s32 mNumber;                    /* 0x8  in its cell's list, | 0x400: in the second one */
    s32 mMap;                       /* 0xC */
} WallMore;
CHECK_SIZEOF(WallMore, 0x10);

/* and a floor. */
typedef struct FloorMore {
    s32 mPointCount;                /* 0x00 */
    s32 x4_;                        /* 0x04 */
    s32 mNumber;                    /* 0x08 */
    s32 mMap;                       /* 0x0C */
    s32 mHasFour;                   /* 0x10  corners */
    s32 mIsBox;                     /* 0x14  GroundPart.mFlags 1 */
    s32 mIsLevel;                   /* 0x18  2 */
    s32 x1c_;                       /* 0x1C  0 */
    s32 mLow, mHigh;                /* 0x20 */
    s32 x28_[2];
} FloorMore;
CHECK_SIZEOF(FloorMore, 0x30);

/* Where one map touches the next. */
typedef struct MapCrossing {
    s32 mMap1, mMap2;               /* 0x00  their bits */
    s32 mZone1, mZone2;             /* 0x08 */
    Vec4 mMin, mMax;                /* 0x10  x, z, then the lowest and the highest y; the last two are the same in both */
    u8 x30_[0x24];
    s32 x54_, x58_;                 /* 0x54  0 */
    s32 x5c_;
} MapCrossing;
CHECK_SIZEOF(MapCrossing, 0x60);

/* They return 0; the loader calls one for each kind of thing in the file, perhaps to turn its bytes round on another machine. */
s32 fn_7F105DB4(void* box);                         /* a NamedBox */
s32 fn_7F105DBC(GroundCell* cell);
s32 fn_7F105DC4(MapRoutes* routes);
s32 fn_7F105DCC(MapRoute* route);
s32 fn_7F105DD4(MapWays* file);
s32 fn_7F105DDC(Ground* ground);
s32 fn_7F105DE4(Patrol* patrol);
s32 fn_7F105DEC(GroundPart* part);

extern MapCrossing* gCrossings;     /* 8056B484 */
extern s32 gCrossingCount;          /* 8056B488 */
extern s32 gJoinedMaps[];           /* 7F47A738  bits of the maps that go with each; the script and a few actors change them */

void MapFilesInit(void);                            /* 7F100618 */
void MapFilesClear(void);                           /* 7F100520  the traps and what the script joined */
void MapFilesReset(void);                           /* 7F100548  frees the maps */
struct Actor* BoxSwitcherInit(void);            /* 7F10033C  the actor that switches boxes */
s32 BoxSwitchLater(s32 name, s32 isOn);         /* 7F1003E8  at the next frame; 0: no memory */
u32 MapsJoined(u32 maps);                       /* 7F100764  these and the ones that go with them */
Maps* MapFileFind(u32 id);                      /* 7F1008C4  without the letter; NULL: not loaded */
s32 MapFileLoad(MapWays* file, u32 id);         /* 7F1019D4  becomes gMaps; returns 1 */
s32 MapFileLoadMore(MapWays* file, u32 id);     /* 7F101A14 */
void MapFilesFreeMore(void);                    /* 7F101A44  all but the first */

#endif
