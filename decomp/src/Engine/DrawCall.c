#include "Engine/DrawCall.h"
#include "Engine/DrawHook.h"
#include "Engine/Memory.h"
#include "Engine/Surface.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"

enum { kDrawCallName = 0x49AAAB, kDrawCalls = 64, kLastChannel = 4 };

static s32 sReady;                  /* 8059BF00 */
static DrawHook sHook;              /* 8059BF04 */


void DrawCallsRun(Channel* channel, s32 buffer, DrawList* list, s32 stage);

void DrawCallsInit(void) {
    if (!sReady) {
        DrawHookInit(&sHook, kDrawCallName, 0x1F1, 15, 0, DrawCallsRun, kDrawCalls);
        DrawHookAdd(&sHook);
        sReady = 1;
        lbl_8058A898 = 0;
    }
}

DrawCall* DrawCallNew(s32 flags, s32 stages, s32 order) {
    DrawCall* call = GV_AllocMemory(sizeof(DrawCall));

    if (call == NULL) {
        return NULL;
    }
    MemClear(call, sizeof(DrawCall));
    call->mFlags = flags | 0xC0;
    call->mStages = stages;
    call->mOrder = order;
    return call;
}

DrawCall* DrawCallNewMiddle(s32 flags, s32 stages) {
    return DrawCallNew(flags, stages, 0x80);
}

void DrawCallFree(DrawCall* call) {
    GV_FreeMemory(call);
}

void DrawCallSet(DrawCall* call, DrawCallFunc draw, void* data) {
    call->mDraw = draw;
    call->mData = data;
}

s32 DrawCallShow(DrawCall* call) {
    s32 i;
    DrawList* list;
    DrawCall** at;

    if (!sReady) {
        return -1;
    }
    list = sHook.mList;
    if (call == NULL) {
        return -1;
    }
    if (list->mCount >= list->mCapacity) {
        return -1;
    }
    i = list->mCount - 1;
    at = (DrawCall**)&list->mItems[i];
    for (; i >= 0; i--) {
        if (at[0]->mOrder <= call->mOrder) {
            break;
        }
        at[1] = at[0];
        at--;
    }
    at[1] = call;
    list->mCount++;
    return 0;
}

void DrawCallHide(DrawCall* call) {
    if (sReady) {
        DrawListRemoveFrom(sHook.mList, call);
    }
}

void SurfaceSwapPoints(Surface* surface) {
    surface->mSet = 1 - surface->mSet;
}

void DrawCallsRun(Channel* channel, s32 buffer, DrawList* list, s32 stage) {
    s32 where;
    DrawCall* call;
    DrawCall** at;
    s32 left, hidden;

    left = list->mCount;
    if (left == 0) {
        return;
    }
    hidden = kDrawCallNotIn << channel->mNumber;
    where = kDrawCallLast;
    if (channel->mNumber != kLastChannel) {
        where = kDrawCallWorld;
    }
    at = (DrawCall**)list->mItems;
    for (; left > 0; left--) {
        call = *at++;
        if (call->mFlags & where && !(call->mFlags & hidden)) {
            if (channel->mNumber == kLastChannel && lbl_8058A898 && !(call->mFlags & kDrawCallAlways)) {
                continue;
            }
            if (call->mStages & stage && call->mDraw != NULL) {
                fn_7F1DED48(0);
                fn_7F2EAFE0();
                call->mDraw(call->mData);
                fn_7F1DED48(1);
            }
        }
    }
}
