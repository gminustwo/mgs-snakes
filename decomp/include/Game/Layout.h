#ifndef GAME_LAYOUT_H
#define GAME_LAYOUT_H

#include "types.h"

/* Files of pictures for the screen that move together, frame by frame. Up to 32 are open at a time, each known by a number. The
   results below 0 are errors. (The names are guesses.) */

struct MantisPicture;                                       /* Game/MantisBoss.h: any picture on the screen */

s32 fn_7F2E4AE4(s32 name, s32 r4, s32 r5, s32 r6);          /* opens one; its number */
s32 fn_7F2E4BD0(s32 layout);                                /* how many movements it has */
s32 fn_7F2E4DE4(s32 layout, s32 frame);                     /* starts the movement with this number; not while another one runs */
s32 fn_7F2E4F04(s32 layout);                                /* closes it */
struct MantisPicture* fn_7F2E4FB0(s32 layout, s32 name);    /* one of its pictures, or NULL */
s32 fn_7F2E50A0(s32 layout);                                /* 0: nothing moves, kLayoutMoves: a movement runs */
enum { kLayoutMoves = -3 };

void fn_7F2E57A0(s32 layout, s32 isShown);                  /* shows or hides its root, the picture 0x2A4634 */

struct LayoutShape;                                         /* a piece that has colors */

s32 fn_7F2E4A7C(s32 name, s32 r4, s32 r5, s32 r6, s32 r7);  /* opens one; its number */
s32 fn_7F2E4A0C(s32 layout, s32 flags);                      /* sets flags of it, 0x2000: hidden (a guess), */
s32 fn_7F2E4A44(s32 layout, s32 flags);                      /* and clears them */
s32 fn_7F2E4C28(s32 layout);                                /* stops the movement that runs */
s32 fn_7F2E4C98(s32 layout, s32 name);                      /* starts one of its movements; not while another one runs */
struct LayoutShape* fn_7F2E5028(s32 layout, s32 name);      /* one of its shapes, or NULL */
s32 fn_7F2E5104(void* shape, s32 from, s32 to, f32 part);   /* what lies between two of its states, by their names */
s32 fn_7F2E4B08(s32 layout, void* data, void (*each)(void* data, s32 event, s32 value));     /* what is told of the events in its movements */
s32 fn_7F2E4B6C(s32 layout, void* data, void (*each)(void* data, s32 move));         /* another one that is told after every step of a track, with the
                                                               movement's name */
void* fn_7F2E58D8(void);                                    /* makes what runs them; every stage has one */
s32 fn_7F2E57F8(s32 layout);                                /* starts its first movement, 0x8A3FB */
struct MantisPicture* fn_7F2E20A8(struct MantisPicture* picture);           /* another one like it */
s32 fn_7F2E4330(s32 set);                                   /* gives back what fn_7F2E425C returned */
/* calls the function for a picture and for all that hang on it */
void fn_7F2E788C(void* data, struct MantisPicture* picture, void (*each)(void* data, struct MantisPicture* picture));

#endif
