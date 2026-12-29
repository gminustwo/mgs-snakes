#include "Engine/DrawHook.h"

/* The first and the last hook of the chain. They never draw. */
typedef struct DrawHookEnds {
    DrawHook mHead;
    DrawHook mTail;
} DrawHookEnds;

extern s32 gDrawHookStage;
extern DrawHookEnds gDrawHooks;

void DrawHooksInit(void) {
    DrawHook* head = &gDrawHooks.mHead;
    DrawHook* tail = &gDrawHooks.mTail;

    head->mPrev = NULL;
    head->mNext = tail;
    tail->mPrev = head;
    tail->mNext = NULL;
}

void DrawHookInit(DrawHook* hook, s32 name, s32 flags, s32 stages, s32 order, DrawHookFunc draw, s32 capacity) {
    hook->mFlags = flags;
    hook->mName = name;
    hook->mStages = stages;
    hook->mOrder = order;
    hook->mDraw = draw;
    if (flags & 1) {
        hook->mList = DrawListNew(capacity, name);
    } else {
        hook->mList = NULL;
    }
}

void DrawHookAdd(DrawHook* hook) {
    DrawHook* tail;
    DrawHook* next;
    DrawHook* before;

    before = &gDrawHooks.mHead;
    next = before;
    tail = &gDrawHooks.mTail;

    while ((next = next->mNext) != tail) {
        if (next->mOrder > hook->mOrder) {
            break;
        }
        before = next;
    }
    hook->mPrev = before;
    hook->mNext = before->mNext;
    hook->mPrev->mNext = hook;
    hook->mNext->mPrev = hook;
}

void DrawHooksBegin(Channel* channel, s32 buffer) {
    gDrawHookStage = 1;
}

void DrawHooksEnd(Channel* channel, s32 buffer) {
    gDrawHookStage = 0;
}

void DrawHooksRun(Channel* channel, s32 buffer) {
    DrawHook* tail = &gDrawHooks.mTail;
    DrawHook* hook = &gDrawHooks.mHead;
    s32 where = 0x10 << channel->mNumber;

    while ((hook = hook->mNext) != tail) {
        if (hook->mStages & gDrawHookStage && hook->mFlags & where) {
            hook->mDraw(channel, buffer, hook->mList, gDrawHookStage);
        }
    }
    gDrawHookStage <<= 1;
}
