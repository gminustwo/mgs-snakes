#ifndef GAME_STORMWORK_H
#define GAME_STORMWORK_H

#include "Game/StormSquad.h"
#include "Game/ZoneDoor.h"

/* What the guards of Game/StormSquad.h think: StormWork.c has what they decide with and the first of their steps, StormThink.c the other
 * steps and the frame. Most names are guesses. */

enum {                              /* WatcherWork.x308_, what he is about; x30c_ is the step of it */
    kStormAct = 7,                  /* one act, to its end */
    kStormGo = 8,
    kStormFight = 9,
    kStormThrow = 14,               /* throws something where Snake is thought to be */
    kStormBack = 15,                /* waits, then goes on with x3e_ and x3f_ */
    kStormHidden = 16,              /* Snake hides in a zone */
    kStormPost = 17,                /* stands at an end of the line in StormSquad.mBoxEnds */
    kStormWake = 18,                /* goes to WatcherWork.x1c4_ and wakes him */
    kStormHold = 19
};

/* StormWork.c: he goes on with another step. */
void fn_7F38A9EC(WatcherWork* work);                                        /* fights */
void fn_7F38AA98(WatcherWork* work);
void fn_7F38AABC(WatcherWork* work);                                        /* goes for Snake */
void fn_7F38AAD8(WatcherWork* work);
void fn_7F38AAF4(WatcherWork* work);
void fn_7F38AB10(WatcherWork* work);
void fn_7F38AB2C(WatcherWork* work, s8 way);                                /* way: xf4e_, 2 or 3: to one side */
void fn_7F38AB90(WatcherWork* work);                                        /* loads his gun */
void fn_7F38AC04(WatcherWork* work);                                        /* throws a grenade */
void fn_7F38AC58(WatcherWork* work, s32 time);                              /* waits */
void fn_7F38AC7C(WatcherWork* work, s32 time);
void fn_7F38ACA0(WatcherWork* work);
void fn_7F38ACC8(WatcherWork* work, s32 time, s32 state, s32 step);         /* waits, then does that */
void fn_7F38AD10(WatcherWork* work);                                        /* does it */
void fn_7F38AD38(WatcherWork* work, Vec4* at);                              /* goes there */
s32 fn_7F38ADF0(WatcherWork* work);                                         /* 0 */
void fn_7F38ADF8(WatcherWork* work);
void fn_7F38AE30(WatcherWork* work);
void fn_7F38AE78(WatcherWork* work);
void fn_7F38AEB8(WatcherWork* work);
void fn_7F38AEFC(WatcherWork* work);
void fn_7F38AFE0(WatcherWork* work);
void fn_7F38DDFC(WatcherWork* work);                                        /* Snake hides: he waits for the first one, */
void fn_7F38DE18(WatcherWork* work);                                        /* or goes there */

/* And what it decides with. */
s32 PlaceOnMapOf(s32 zone, s32 place);                                       /* that zone in the map of the place, as a place */
void fn_7F38A31C(WatcherWork* work);                                        /* mFlags 0x200: is he in the box? */
s32 fn_7F38A3A4(u32 from, u32 to);                                          /* 1: a door is on the way, or another map */
s32 fn_7F38A490(WatcherWork* work);                                         /* StormSquad.mFlags 0x40 */
s32 fn_7F38A4B4(WatcherWork* work);                                         /* 1: another one is at his place x294_ */
s32 fn_7F38A59C(WatcherWork* work);                                         /* 1: he can go there */
s32 fn_7F38A68C(WatcherWork* work, s32 place, Vec4* to);                    /* 1: he can't throw over into that zone; to: where to */
void fn_7F38A7C4(WatcherWork* work, Vec4* to);                              /* a corner of the first zone on Snake's way to him */
void fn_7F38A8C4(s32 map, s32 place, const Vec4* at, Vec4* to);             /* the point of a zone next to "at" */
s32 fn_7F38A9A0(s32 zone);                                                  /* that zone in Snake's map, as a place */
ZoneDoor* fn_7F38B04C(Vec4* to, s32* yaw);                                  /* the door of the zone Snake is in, NULL: none */
s32 fn_7F38B0E0(WatcherWork* work);                                         /* 1: he is the first, and goes to Snake's door */
s32 fn_7F38B164(WatcherWork* work, s32 r4);                                 /* aims at Snake if he looks that way: 0, else -1 */
void fn_7F38B1F4(WatcherWork* work);                                        /* aims at Snake, */
void fn_7F38B22C(WatcherWork* work);                                        /* at x194_ */
void fn_7F38B264(WatcherWork* work);                                        /* or at his goal */
s32 fn_7F38B298(WatcherWork* work);                                         /* 1: another one is in his line of fire: he goes to wait elsewhere */
s32 fn_7F38B4F4(WatcherWork* work, Vec4* to, f32 distance);     /* to[2]: points on both sides of him; their zones, a byte each */
s32 fn_7F38B8D4(WatcherWork* work, f32 distance);                           /* bits: on which sides others are */
s32 fn_7F38BA28(WatcherWork* work);                                         /* 1: there is a zone for him to wait in: StormMember.x14_ */
s32 fn_7F38BB70(const Vec4* at, s32 place);                                 /* the zone next to that one which is nearest to the point */
s32 fn_7F38BC34(WatcherWork* work, s32 isNear, s32 half);                   /* not 0: Snake faces him, by that angle; 1, 2: the side */
s32 fn_7F38BE6C(WatcherWork* work);                                         /* 1: Snake aims at him, or the like (a guess) */
void fn_7F38BF1C(WatcherWork* work);                                        /* counts in StormMember.x2e_ how long Snake aims at him */
s32 fn_7F38C2DC(WatcherWork* work);                                         /* 1: by the ground he stands on (Control.mGroundKinds) */
s32 fn_7F38C304(s32 place, s32 most, WatcherWork* work);                    /* the farthest place on the way there, up to "most" */
s32 fn_7F38C508(WatcherWork* work);                                         /* 1: another one is in his line of fire */
s32 fn_7F38C62C(WatcherWork* work);
s32 fn_7F38C674(WatcherWork* work);                                         /* 1: he dodges */
s32 fn_7F38C6D8(WatcherWork* work);
s32 fn_7F38C734(WatcherWork* work);
s32 fn_7F38C898(WatcherWork* work);                                         /* 1: he strikes */
void fn_7F38CA50(WatcherWork* work, s32 flags);                             /* he shoots, */
void fn_7F38CD54(WatcherWork* work);                                        /* in other ways */
void fn_7F38CE14(WatcherWork* work);                                        /* at Snake, if he looks that way */
void fn_7F38CF54(WatcherWork* work, const Vec4* at);
void fn_7F38D1A0(WatcherWork* work, s32 time);                              /* StormSquad.x208_ is at least that */
s32 fn_7F38B434(WatcherWork* work);                                         /* bits: the sides on which walls are near */
s32 fn_7F38B618(WatcherWork* work, f32 distance);                           /* bits: the sides to which he can go */
s32 fn_7F38D2B4(WatcherWork* work);
s32 fn_7F38D31C(WatcherWork* work);                                         /* 1: his magazine is empty */
void fn_7F38D34C(WatcherWork* work);                                        /* one with trait 8 whose magazine is out becomes the usual kind */
s32 fn_7F38D3C8(WatcherWork* work);                                         /* 1: he goes on to them */
void fn_7F38ECE8(WatcherWork* work);                                        /* he gives back his place in StormSquad.x284_ */

/* Its steps. */
void fn_7F38D8A0(WatcherWork* work);
void fn_7F38DE90(WatcherWork* work);
void fn_7F38E310(WatcherWork* work);
void fn_7F38E5AC(WatcherWork* work);
void fn_7F38E924(WatcherWork* work);
void fn_7F38ED10(WatcherWork* work);
void fn_7F38EED0(WatcherWork* work);
void fn_7F38F374(WatcherWork* work);
void fn_7F38F488(WatcherWork* work);
void fn_7F38F728(WatcherWork* work);
void fn_7F38F8A8(WatcherWork* work);
void fn_7F38FA40(WatcherWork* work);
void fn_7F38FC30(WatcherWork* work);
void fn_7F38FDE0(WatcherWork* work);

/* StormThink.c */
void fn_7F3959B8(WatcherWork* work);                                        /* a frame of all this */
void fn_7F395C20(WatcherWork* work);                                        /* he begins with it */
void fn_7F395E14(WatcherWork* work);                                        /* he comes to himself (a guess) */

#endif
