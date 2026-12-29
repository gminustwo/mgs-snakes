#ifndef GAME_CONTROL_H
#define GAME_CONTROL_H

#include "Engine/Math.h"

struct Message;
struct Object;

/* What moves an object through a map: where it is, where it goes, and what of the map it touches. */
typedef struct Control {
    Vec4 mPosition;                 /* 0x00 */
    Vec4 mStep;                     /* 0x10  added every frame */
    Angles mRotation;               /* 0x20 */
    Angles mTurn;                   /* 0x28  where mRotation goes */
    s32 x30_;
    f32 mHeight;                    /* 0x34  above the ground */
    f32 x38_[2];                    /* 0x38  how high it stands of the first and the ground there; -32767: not used (a guess) */
    s16 x40_, x42_;                 /* 0x40  how far it stays from walls; how far away they are looked for */
    u16 mFlags;                     /* 0x44 */
    u16 mMessageCount;              /* 0x46  see MessagesFor (Engine/Message.h) */
    struct Message* mMessages;      /* 0x48 */
    u32 mName;                      /* 0x4C  unsigned: compared so (7F00EC9C, 7F00DA1C) */
    f32 mProbeUp;                   /* 0x50  walls are looked for that much higher too, see fn_7F02407C */
    s16 mMotion;                    /* 0x54  waits for the end of this one to take mHeight from the next, -1: doesn't */
    s16 x56_;
    s32 mWallFlags[2];              /* 0x58  the flags of those it touches */
    Vec4 mToWalls[2];               /* 0x60  the way to those it touches */
    struct ControlWall* mWalls;     /* 0x80  those two, NULL: it isn't kept off walls */
    struct ControlWall* mStopWall;  /* 0x84  the third and fourth (a guess) */
    struct ControlWall* mFloor;     /* 0x88 */
    struct ControlWall* mCeiling;   /* 0x8C */
    f32 mGround;                    /* 0x90  how high the ground is, */
    f32 mAbove;                     /* 0x94  and what is above */
    u8 mWallKinds[2];               /* 0x98 */
    s8 mOnGround;                   /* 0x9A  1; 2: it touches what is above */
    s8 mWallCount;                  /* 0x9B  how many it touches */
    s32 x9c_;                       /* 0x9C  bits, set by fn_7F023FC0 */
    s32 mMapBit;                    /* 0xA0  the map it is in, as actors have it */
    s32 mMap;                       /* 0xA4  its bit */
    s32 mGroups;                    /* 0xA8  Map.mGroups */
    s32 mPlace;                     /* 0xAC  see Game/Ground.h */
    Vec4* mPlaceAt;                 /* 0xB0  where mPlace is looked for, NULL: at its feet */
    s32 xb4_;                       /* 0xB4  the same */
    s32 mGroundKinds[2];            /* 0xB8  a guess */
    s32 xc0_;                       /* 0xC0  bits: what of the map stops it */
    u32 mFound;                     /* 0xC4  1: ground below, 2: something above */
    Vec4* mBoxOffset;               /* 0xC8  or NULL: the boxes are looked up that far from it */
    void* mPassage;                 /* 0xCC  a guess: the door or the like it is in */
    struct Body* mBody;             /* 0xD0 */
    s32 mMode;                      /* 0xD4  2: no walls and ground, 0x1000: two walls count as one where one hides the other;
                                             0x10000000, 0x20000000: it ran into something */
    u8 xd8_[8];
} Control;
CHECK_SIZEOF(Control, 0xE0);
CHECK_OFFSETOF(Control, mOnGround, 0x9A);
CHECK_OFFSETOF(Control, mPlaceAt, 0xB0);
CHECK_OFFSETOF(Control, mMode, 0xD4);

/* A control and the BoxWatch (Game/BoxWatch.h) that some owners keep behind it. */
typedef struct ControlZones {
    Control mControl;               /* 0x00 */
    u8 xe0_[0x14];
    u16 mCount;                     /* 0xF4 */
    u16 xf6_;
    u32 mNames[1];                  /* 0xF8  as many as mCount; the boxes it is in; the top byte is something else */
} ControlZones;
CHECK_OFFSETOF(ControlZones, mNames, 0xF8);

/* A control with room for its BoxWatch behind it. */
typedef struct PlaceControl {
    Control mControl;               /* 0x00 */
    u8 xe0_[0xB0];
} PlaceControl;
CHECK_SIZEOF(PlaceControl, 0x190);

extern Control* gSnakeControl;      /* 80580B60 */
extern Vec4 gSnakePosition;         /* 80580B34 */
extern Vec4 lbl_80580A90;           /* another place of his */
s32 SnakeStance(void);              /* 7F2BB4A0 */
extern s8 lbl_80580A24;             /* what Snake does (a guess) */
void ObjectShowInView(struct Object* object, s32 view);
void ObjectHideInView(struct Object* object, s32 view);
extern struct Body* SnakeActorPtr;  /* 8055780C */
extern Control* gControls[];        /* 80556FF0  all there are */
extern s32 gControlCount;           /* 805575F0 */

s32 fn_7F022FB4(Control* control, s32 name, s32 map, s32 flags);            /* sets it up; map 0: the current one. < 0: no */
void fn_7F023170(Control* control);                                         /* its frame */
void fn_7F023E10(Control* control);                                         /* its end */
void fn_7F023F7C(Control* control, s32 height, s32 x40, s32 x42);
void fn_7F023E5C(Control* control, struct Body* body);                      /* sets what it moves */
void fn_7F023EA8(Control* control);                                         /* finds the map and zone it is in */
void fn_7F023FC0(Control* control, s32 x9c, s32 xb4);                       /* sets these */
void fn_7F023FB4(Control* control, f32 x38, f32 x3c);                       /* sets them */
void fn_7F023FCC(Control* control);                                         /* mFlags &= ~0x3000: goes to other maps, and mPlace is kept up */
void fn_7F023FDC(Control* control);                                         /* mFlags &= ~0x2000: mPlace is kept up */
void fn_7F023FEC(Control* control);                                         /* mFlags &= ~0x10: the map's boxes notice it */
void fn_7F024034(Control* control);                                         /* mFlags &= ~0x20: it gets messages */
void fn_7F024060(Control* control, s32 xd4);                                /* sets it */
void fn_7F0242F4(Control* control, char* position, char* rotation);         /* read from a script's options; each may be NULL */
Control* ControlFind(u32 name);                                             /* 7F022AEC  NULL: none */
void ControlsInit(void);                                                    /* 7F022F94 */
void ControlPlace(Control* control, const Vec4* position, const Angles* rotation);      /* 7F023F1C */
void fn_7F024050(Control* control);                                         /* clears a bit of what notices the boxes */
void fn_7F024068(Control* control, f32 f1, f32 f2);                         /* does nothing */
void fn_7F02406C(Control* control);                                         /* mFlags &= ~0x40 */
void fn_7F02407C(Control* control, f32 up);                                 /* for one frame walls push it that much higher too */
void ControlSetPosition(Control* control, const Vec4* position);            /* 7F024090  and looks for the ground there */
void fn_7F024198(Control* control, const Vec4* at, s32 map);                /* puts it there; 0: finds the map */
s32 ControlInBoxes(Control* control, const u32* names, u32 count, s32 isWhole);     /* 7F02421C  a bit for each box it is in; 24 bits
                                                                               of the names count, or all */
s32 ControlIsNowhere(const Control* control);                               /* 7F024294  higher or lower than any map */
void ControlAwaitMotion(Control* control);                                  /* 7F0242D0  mHeight comes from the next motion */
s32 fn_7F024358(s32 bit);                                                   /* MapNumber */
s32 fn_7F173A00(Control* control, s32 name);                                /* 1: it is in the area of that name (a guess) */
s32 fn_7F03C214(Control* control, u32 name);                                /* 1: it is in the zone of that name (a guess), 24 bits */
void fn_7F0688B0(Control* control, s32 r4);                                  /* empty */
extern s32 lbl_8058093C;                                                    /* damage that Snake still has to take (a guess) */
s32 fn_7F12A86C(Control* control, f32 length);                               /* the slope of the ground in front of it */

/* Somebody lies as the ground slopes. */
INLINE void ControlLieOnSlope(Control* control) {
    control->mTurn.x = fn_7F12A86C(control, 1000.0f);
}

#endif
