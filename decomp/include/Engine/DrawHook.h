#ifndef ENGINE_DRAWHOOK_H
#define ENGINE_DRAWHOOK_H

#include "Engine/Channel.h"

/* Kinds of things with a drawing function of their own. The channels' pass DrawHooksRun stands several times among the others: each time
   it calls the hooks that asked for that stage. */

typedef void (*DrawHookFunc)(Channel* channel, s32 buffer, DrawList* list, s32 stage);      /* stage: the bit of mStages */

typedef struct DrawHook {
    struct DrawHook* mPrev;         /* 0x00 */
    struct DrawHook* mNext;         /* 0x04 */
    s32 mFlags;                     /* 0x08  1: it has a list; 0x10 << channel: drawn there */
    s32 mName;                      /* 0x0C */
    s32 mStages;                    /* 0x10  1 << how many times DrawHooksRun ran before in this channel */
    s32 mOrder;                     /* 0x14  they are sorted by it */
    DrawList* mList;                /* 0x18 */
    DrawHookFunc mDraw;             /* 0x1C */
} DrawHook;
CHECK_SIZEOF(DrawHook, 0x20);

void DrawHooksInit(void);
void DrawHookInit(DrawHook* hook, s32 name, s32 flags, s32 stages, s32 order, DrawHookFunc draw, s32 capacity);
void DrawHookAdd(DrawHook* hook);
void DrawHooksBegin(Channel* channel, s32 buffer);  /* the first pass of a channel */
void DrawHooksEnd(Channel* channel, s32 buffer);    /* and one of the last */
void DrawHooksRun(Channel* channel, s32 buffer);

#endif
