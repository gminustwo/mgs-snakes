#ifndef GAME_STORMTOOLS_H
#define GAME_STORMTOOLS_H

#include "Game/Ground.h"
#include "Game/StormSquad.h"

/* What the guards of Game/StormSquad.h share: how to begin the hunt, zones and ways, looking and shooting. Most names are guesses.
 * A "place" is that of Game/Ground.h. */

void fn_7F379204(WatcherWork* work);                                        /* he begins, or begins again */
void fn_7F37928C(WatcherWork* work);                                        /* he goes for Snake */
void fn_7F3794EC(WatcherWork* work);                                        /* the same, or the raid (Game/WatcherRaid.h) */
void fn_7F379550(WatcherWork* work);                                        /* he comes to himself, likewise (a guess) */
s32 fn_7F3795F0(s32 map, s32 from, s32 to);                                 /* how far it is from place to place */
s32 fn_7F379734(MapZone* zone, Vec4* at, f32 more);             /* 1: the point is in the zone, "more" wider on all sides */
void fn_7F37979C(WatcherWork* work);                                        /* brings his goal into the zone he is in */
void fn_7F379A0C(const MapZone* zone, Vec4* to);                            /* its middle; w isn't set */
void fn_7F379A28(WatcherWork* work, Vec4* at);                        /* his goal is there */
s32 fn_7F379AB8(WatcherWork* work);                                         /* 1: he is on his feet and not busy (a guess) */
s32 fn_7F379B2C(WatcherWork* work);                                         /* 1: he is the farthest one who is ready (a guess) */
s32 fn_7F379B3C(WatcherWork* work);                                         /* 1: he goes with another one, whom he sees */
s32 fn_7F379C54(WatcherWork* work);                                         /* 0: a door keeps him from his next zone; else he may wait in the middle */
s32 fn_7F379D3C(WatcherWork* work);                                         /* the same, and nothing is changed */
void fn_7F379E04(WatcherWork* work);                                        /* how he goes: by the angle between Snake and his way */
s32 fn_7F379FC0(s32 from, s32 to);                                          /* the short way between two angles */
s32 fn_7F379FDC(s32 map, s32 from, s32 to);                                 /* the place next to one that lies most aside of another; map isn't used */
s32 fn_7F37A12C(s32 place);                                                 /* 1: its zone has the flag 2; no zone: Snake's */
void fn_7F37A194(WatcherWork* work);                                        /* may he throw something (StormMember.mFlags 8, 0x10, 0x400)? */
WatcherWork* fn_7F37A734(WatcherWork* work, s32 order);                     /* the one of his group with that mOrder, or NULL */
s32 fn_7F37A798(s32 place, s32 other);                                      /* a place two zones away from both */
void fn_7F37A954(Vec4* at, s32 range);                                      /* moves a point by up to that in each direction */
void fn_7F37AAC0(WatcherWork* work, const Vec4* at, s32 flags);             /* he shoots now and then; at NULL: straight on */
void fn_7F37ABD8(WatcherWork* work);                                        /* the same at Snake, the worse the farther he is */
s32 fn_7F37AD0C(const WatcherLook* look, WatcherWork* work, const Vec4* at);      /* 1: the point is in what he looks at */
s32 fn_7F37ADF4(WatcherWork* work);                                         /* 1: he notices a Nikita missile */
void fn_7F37AE88(WatcherPoint* to, WatcherSquad* squad);                    /* where everybody goes, or where Snake is */
void fn_7F37AFA8(WatcherWork* work, s32 sound, s32 r5);                     /* he says that, if nobody has spoken for 20 seconds */

#endif
