#ifndef GAME_GROUND_H
#define GAME_GROUND_H

#include "Engine/Math.h"

/* A box of a map's ground. Guards find their ways from one to the next. */
typedef struct MapZone {
    f32 x, z, y;                    /* 0x00  its middle; mind the order */
    f32 mHalfX, mHalfZ;             /* 0x0C  from there to its sides */
    s16 mFlags;                     /* 0x14  1: for hiding or the like (a guess), 0x10: a door is there,
                                             0x20: lower than others, 0x8000: it leads to another map */
    u8 mNext[6];                    /* 0x16  zones next to it, 0xFF: no more. With 0x8000 the last one is the zone in the other map */
    u8 mNextLengths[6];             /* 0x1C  how far it is to them */
    u8 mNextFlags[6];               /* 0x22  who can't go there (ZoneDoor). With 0x8000 the last one is the other map's number */
    u8 mSeenFrom[4];                /* 0x28  zones around it to wait in for somebody who hides there (a guess), 0xFF: no more */
    u8 mSeenFromLengths[4];         /* 0x2C  how far it is there, in 0.5 m */
    s32 mSeenFromFlags[4];          /* 0x30 */
} MapZone;
CHECK_SIZEOF(MapZone, 0x40);

/* A corner of a wall or floor, seen from its cell. */
typedef struct GroundPoint {
    s16 x, y, z;                    /* 0x0 */
    s16 w;                          /* 0x6  a wall: how high it is there; a floor's first three: its normal's x, y, z */
} GroundPoint;
CHECK_SIZEOF(GroundPoint, 8);

/* A row of walls, each from one point to the next, or several floors. */
typedef struct GroundPart {
    s16 mMin[3];                    /* 0x00  x, y, z */
    s16 mPointCount;                /* 0x06 */
    s16 mMax[3];                    /* 0x08 */
    s16 mCorners;                   /* 0x0E  floors: how many points each has, 3 or 4 */
    GroundPoint* mPoints;           /* 0x10 */
    s32 mFlags;                     /* 0x14  1: a floor that is a box, 2: a level one; 4, 8, 0x40000, ...: not for everybody */
    u32 mBlocks;                    /* 0x18  mPoints' size in 16 bytes. This and the next are made when the map is loaded */
    void* mMore;                    /* 0x1C  WallMore or FloorMore, see Game/MapLoad.h */
} GroundPart;
CHECK_SIZEOF(GroundPart, 0x20);

/* One box of the grid that a map's ground is cut into. The second lists are for those that ask for them. */
typedef struct GroundCell {
    s32 mX, mZ, mY;                 /* 0x00  mind the order */
    u8 x0c_[8];
    u16 mWallCount;                 /* 0x14 */
    u16 mFloorCount;                /* 0x16 */
    u16 mWallCount2;                /* 0x18 */
    u16 mFloorCount2;               /* 0x1A */
    u16 mBoxCount;                  /* 0x1C */
    u16 x1e_;                       /* 0x1E  copied to WallMore: the cell's number (a guess) */
    GroundPart* mWalls;             /* 0x20 */
    GroundPart* mFloors;            /* 0x24 */
    GroundPart* mWalls2;            /* 0x28 */
    GroundPart* mFloors2;           /* 0x2C */
    void* mBoxes;                   /* 0x30  NamedBox, see Game/MapBoxes.h */
} GroundCell;
CHECK_SIZEOF(GroundCell, 0x34);

/* A wall that moves: whole millimeters, x, y, z and the height there (Game/Walls.h has what makes them). */
typedef struct MovingWall {
    s32 mFlags;                     /* 0x00  as GroundPart's */
    struct MovingWall* mNext;       /* 0x04 */
    struct Rider* mRiders;          /* 0x08  who is told when it moves (Game/MovingWalls.h) */
    void* xc_;                      /* 0x0C */
    s32 mSort;                      /* 0x10  2 */
    s32 x14_;                       /* 0x14  -1 */
    s32 mNumber;                    /* 0x18  on the list */
    s32 mMap;                       /* 0x1C  whose ground it is on */
    s32 mFrom[4];                   /* 0x20 */
    s32 mTo[4];                     /* 0x30 */
    s32 mMin[4];                    /* 0x40  the box around it */
    s32 mMax[4];                    /* 0x50 */
    s32 mStart[2][4];               /* 0x60  the ends that mMatrix moves */
    Matrix mMatrix;                 /* 0x80 */
    Matrix mBefore;                 /* 0xC0  one move earlier */
} MovingWall;
CHECK_SIZEOF(MovingWall, 0x100);

/* The same for a floor. */
typedef struct MovingFloor {
    s32 mFlags;                     /* 0x00 */
    struct MovingFloor* mNext;      /* 0x04 */
    struct Rider* mRiders;          /* 0x08 */
    void* xc_;                      /* 0x0C */
    s32 mCorners;                   /* 0x10  3 or 4 */
    s32 x14_;                       /* 0x14  -1 */
    s32 mNumber;                    /* 0x18 */
    s32 mMap;                       /* 0x1C */
    s32 mHasFour;                   /* 0x20  corners */
    s32 mIsBox;                     /* 0x24  mFlags 1 */
    s32 mIsLevel;                   /* 0x28  mFlags 2 */
    s32 x2c_;
    s32 mLow, mHigh;                /* 0x30 */
    s32 x38_[2];
    s32 mPoints[4][4];              /* 0x40  the fourth numbers of the first three: its normal */
    s32 mMin[4];                    /* 0x80 */
    s32 mMax[4];                    /* 0x90 */
    s32 mStart[4][4];               /* 0xA0 */
    Matrix mMatrix;                 /* 0xE0 */
    Matrix mBefore;                 /* 0x120 */
} MovingFloor;
CHECK_SIZEOF(MovingFloor, 0x160);

typedef struct GroundMoving {
    MovingWall* mWalls;             /* 0x00 */
    MovingFloor* mFloors;           /* 0x04 */
    struct WideBox* mBoxes;         /* 0x08  see Game/MapBoxes.h */
    u32 mWallCount;                 /* 0x0C */
    u32 mFloorCount;                /* 0x10 */
    s32 mBoxCount;                  /* 0x14  a guess; set to 0 with the others (7F101258) */
    s32 x18_[2];
} GroundMoving;
CHECK_SIZEOF(GroundMoving, 0x20);

/* A zone that leads to another map. */
typedef struct ZoneGate {
    u8 x0_;
    u8 mZone;                       /* 0x1 */
} ZoneGate;

typedef struct Ground {
    s32 mFacedBoxCount;             /* 0x00 */
    s32 mZoneCount;                 /* 0x04 */
    struct FacedBox* mFacedBoxes;   /* 0x08  see Game/MapBoxes.h */
    MapZone* mZones;                /* 0x0C */
    s32 mGateCount;                 /* 0x10 */
    ZoneGate* mGates;               /* 0x14 */
    u8* mSteps;                     /* 0x18  how many zones lie between each two, made when the map is loaded */
    s32* mApart;                    /* 0x1C  a bit for each two zones: one doesn't see into the other (fn_7F1328E4) */
    u8 x20_[4];
    u16* mLengths[4];               /* 0x24  how far it is from each zone to each other: a table for each kind of walker */
    s32 mX, mY, mZ;                 /* 0x34  where its grid begins */
    s32 mSizeX, mSizeY, mSizeZ;     /* 0x40  of a cell */
    u8 mCountX, mCountY, mCountZ;   /* 0x4C  cells that way */
    u8 x4f_;
    u16 mCellCount;                 /* 0x50  0: no grid */
    u8 x52_[2];
    GroundCell* mCells;             /* 0x54  x by x, then z by z, then y by y */
    GroundMoving* mMoving;          /* 0x58 */
} Ground;
CHECK_SIZEOF(Ground, 0x5C);
CHECK_OFFSETOF(Ground, mCells, 0x54);

/* Points that figures walk to one after the other. */
typedef struct PatrolPoint {
    f32 x, z, y;                    /* 0x00 */
    f32 mX2, mZ2, mY2;              /* 0x0C  a second place that goes with it */
    s16 mCommand;                   /* 0x18  what to do there (a guess) */
    s16 x1a_;                       /* 0x1A */
    s16 mYaw;                       /* 0x1C  where to look there (7F09E8FC) */
    s16 x1e_;                       /* 0x1E */
    s32 x20_;                       /* 0x20 */
    s32 mMap;                       /* 0x24  its number */
} PatrolPoint;
CHECK_SIZEOF(PatrolPoint, 0x28);

typedef struct Patrol {
    s16 mCount;                     /* 0x0 */
    PatrolPoint* mPoints;           /* 0x4 */
    s32 x8_;
} Patrol;
CHECK_SIZEOF(Patrol, 0xC);

/* The same by map (Game/Watcher.h). */
typedef struct MapRoutePoint {
    f32 x, z, y;                    /* 0x00 */
    f32 mX2, mZ2, mY2;              /* 0x0C */
    s16 mCommand;                   /* 0x18 */
    s16 x1a_;                       /* 0x1A */
    s16 mYaw;                       /* 0x1C */
    s16 x1e_;                       /* 0x1E */
    s32 mMap;                       /* 0x20 */
} MapRoutePoint;
CHECK_SIZEOF(MapRoutePoint, 0x24);

typedef struct MapRoute {
    s16 mCount;                     /* 0x0 */
    u8 x2_[0xA];
    MapRoutePoint* mPoints;         /* 0xC */
} MapRoute;
CHECK_SIZEOF(MapRoute, 0x10);

typedef struct MapRoutes {
    Vec4 mMin, mMax;                /* 0x00  the box around it */
    u8 x20_[4];
    u16 x24_;                       /* 0x24  WatcherRaid.mTurns */
    u16 mCount;                     /* 0x26 */
    MapRoute* mRoutes;              /* 0x28 */
    s32 x2c_;
} MapRoutes;
CHECK_SIZEOF(MapRoutes, 0x30);

typedef struct MapWays {
    u8 x00_[2];
    u16 mGroundCount;               /* 0x02 */
    u16 mPatrolCount;               /* 0x04 */
    u16 mRoutesCount;               /* 0x06 */
    u8 x08_[0x20];
    Patrol* mPatrols;               /* 0x28  these are places in the file until it is loaded */
    void* x2c_;                     /* 0x2C */
    MapRoutes* mRoutes;             /* 0x30  by map */
    void* x34_;                     /* 0x34 */
    void* x38_;                     /* 0x38 */
    Ground* mGrounds;               /* 0x3C  the same as Maps.mGrounds */
} MapWays;
CHECK_OFFSETOF(MapWays, mGrounds, 0x3C);

typedef struct Maps {
    MapWays* mWays;                 /* 0x0 */
    Ground* mGrounds;               /* 0x4  by map */
    GroundCell* mCells;             /* 0x8  these two: the first map's */
    u8* mSteps;                     /* 0xC */
    u32 x10_;                       /* 0x10  the file's id. RexLook looks for walls in these grounds (fn_7F0A1994) */
    void* mMemory;                  /* 0x14  what GroundPart.mMore points to */
    s16 x18_;                       /* 0x18  1 */
    s16 x1a_[3];
} Maps;
CHECK_SIZEOF(Maps, 0x20);
extern Maps* gMaps;                 /* 8056B448 */

MapZone* ZoneAt(s32 map, s32 zone);                 /* 7F01A118 */
Ground* MapGround(s32 map);                         /* 7F01A150 */
s32 PlaceZone(s32 place);                           /* 7F01A16C  the smaller one of its zones */
s32 fn_7F0F7714(s32 place);                         /* and the greater one */
s32 PlaceMap(s32 place);                            /* 7F01A174 */
s32 SnakeZone(void);                                /* 7F3A7D6C  PlaceZone of Snake's place */
extern s32 lbl_80580B20;                            /* Snake's place */
extern s32 lbl_80580AA8;                            /* and the bit of his map */
MapZone* PlaceZoneAt(s32 place);                    /* 7F01A17C */
s32 PlaceMake(s32 map, s32 zone1, s32 zone2);       /* 7F01A1C8 */
s32 MapNumber(u32 bit);                             /* 7F01A1F0  a map's number from its bit */
Maps* fn_7F039A44(void);                            /* gMaps */
MapZone* fn_7F033764(s32 bit, s32 zone);             /* ZoneAt, */
Ground* fn_7F03379C(s32 bit);                       /* MapGround and */
s32 fn_7F0337D4(s32 bit, s32 zone1, s32 zone2);     /* PlaceMake with a map's bit */
s32 fn_7F103FC0(s32 maps, const Vec4* at, s32* zone);       /* the zone a point is in; returns its map's bit */
s32 fn_7F10377C(s32 map, const Vec4* at, s32 zone);         /* 1: the point is in it */
void fn_7F103FE4(const Vec4* at, s32* map, s32* zone);      /* the same among all maps, with the map's number */
s32 fn_7F1025F8(u32 map, const Vec4* at, s32 place);        /* the place of a point, near an earlier one */
void PlacesBeside(Vec4* position, s32 yaw, s32 distance, s32* places);      /* 7F104024  the two on both sides of something, that far from its middle */
s32 fn_7F1027E8(s32 place, s32 next);                       /* how far it is (a guess); 0 or less: can't be reached */
s32 ZoneBelow(s32 map, const Vec4* at);                     /* the highest zone under a point, -1: none. map: its bit */
s32 fn_7F1029CC(s32 from, s32 to, const Vec4* at);          /* the first place on the way */
s32 fn_7F10B744(u32 grounds, const Vec4* from, const Vec4* to, s32 kinds, s32 wallMask, s32 floorMask);     /* 1: something is between them */
s32 fn_7F101B2C(s32 flags);                                 /* MapZone.mNextFlags: 1: nobody can go that way now */
void ZonesSetWalker(s32 flags);                     /* 7F101B5C  for whom the ways are from now on: 2, 4 or both */
void ZonesResetWalker(s32 flags);                   /* 7F101BB4  for anybody; flags isn't used */
s32 fn_7F102D94(s32 map, s32 from, s32 to);                 /* the next zone on the way */
s32 fn_7F102E6C(u32 from, u32 to);                          /* the next place on the way */
s32 ZoneNeighborsOf(s32 map, s32 zone, s32* out);           /* 7F1037B4  their places, up to six; how many */
s32 ZoneAwayFromTwo(s32 map, s32 from, s32 to, s32 other, s32* length);     /* 7F1038EC  the neighbor farthest from two zones (a guess) */
s32 fn_7F1037F8(s32 map, s32 from, s32 to, s32* length);    /* the neighbor farthest from a zone; length: how far it is from there */
s32 ZoneFlaggedOnWay(u32 from, u32 to, s32 flags);          /* 7F1045B4  the first zone on the way with one of these mFlags, -1: none */
s32 ZoneWayOutOfSight(s32 from, s32 to, s32 length);        /* 7F1035D8 */
s32 fn_7F103A48(s32 map, s32 from, s32 to);                 /* how far it is from zone to zone */
s32 fn_7F103AB8(s32 from, s32 to);                          /* and from place to place */
s32 ZoneWayLength(s32 from, s32 to);                        /* 7F10321C  how long the way is from place to place */
s32 fn_7F103E28(s32 grounds, const Vec4* at, s32* zone, s32 further);       /* the ground under a point */
void GroundMakeSteps(Ground* ground, u8* out);              /* 7F104884  Ground.mSteps */
void* fn_7F10431C(s32* map, const Vec4* at, void* passage, s32* place);     /* which map a point is in */
void* fn_7F104430(s32* map, const Vec4* before, const Vec4* now, void* passage, s32* place);        /* the same after a step */
s32* fn_7F10876C(Ground* ground, const Vec4* at, s32 radius, s32* count);   /* the numbers of the grid's cells with walls near a point */
extern s32 gAllGrounds;                                    /* 8056B450  of all the stage's maps */
extern s32 gShownGrounds;                                  /* 8056B44C  the grounds of the maps that are shown (GroundsSetShown) */

#endif
