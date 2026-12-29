#ifndef ENGINE_DRAWCALL_H
#define ENGINE_DRAWCALL_H

#include "types.h"

/* A function that an actor has called every frame while the channels are drawn, for what is neither an object nor a prim. (The names are
   guesses.) */

typedef void (*DrawCallFunc)(void* data);

enum {
    kDrawCallWorld = 1,             /* called for all channels but the last */
    kDrawCallLast = 2,              /* called for channel 4 */
    kDrawCallNotIn = 0x10,          /* << channel: not there */
    kDrawCallAlways = 0x8000        /* in channel 4 also while lbl_8058A898 is set */
};

typedef struct DrawCall {
    s32 mFlags;                     /* 0x0  DrawCallNew adds the bits 0xC0 */
    s16 mStages;                    /* 0x4  1, 2, 4, 8: which of the four times in a channel (Engine/DrawHook.h) */
    s16 mOrder;                     /* 0x6  0 to 255: the lowest is called first */
    DrawCallFunc mDraw;             /* 0x8  or NULL */
    void* mData;                    /* 0xC */
} DrawCall;
CHECK_SIZEOF(DrawCall, 0x10);

struct Surface;

void DrawCallsInit(void);                                               /* 7F3BA130 */
DrawCall* DrawCallNew(s32 flags, s32 stages, s32 order);                /* 7F3BA1AC */
DrawCall* DrawCallNewMiddle(s32 flags, s32 stages);                     /* 7F3BA210  order 128 */
void DrawCallFree(DrawCall* call);                                      /* 7F3BA234  hide it first */
void DrawCallSet(DrawCall* call, DrawCallFunc draw, void* data);        /* 7F3BA254 */
s32 DrawCallShow(DrawCall* call);                                       /* 7F3BA260  every frame from now on; -1: no room */
void DrawCallHide(DrawCall* call);                                      /* 7F3BA300 */
s32 fn_7F234510(s32 kind);                                              /* an order by its number, 0 to 3 */

void SurfaceSwapPoints(struct Surface* surface);                        /* 7F3BA340  its other set is drawn */
extern s32 lbl_8058A898;                                                /* fn_7F3AED60 sets it */

#endif
