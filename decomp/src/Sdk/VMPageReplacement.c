#include "Engine/BootPager.h"
#include "Sdk/OS.h"
#include "Sdk/VM.h"

/* Which place in main memory (a frame) is given to the next page. All three ways first fill the empty ones in turn. */

enum { kPolicyLeastUsed = 0, kPolicyRandom = 1 };       /* any other: in turn */

static s32 sFilling = 1;                /* some have never been used */
static s32 sPolicy = kPolicyRandom;
static u32 sNext;

static u32 TakeLeastUsed(void);
static u32 TakeRandom(void);
static u32 TakeInTurn(void);

void VMSetPolicy(s32 policy) {
    sPolicy = policy;
}

u32 VMTakeFrame(void) {
    if (sPolicy == kPolicyLeastUsed) return TakeLeastUsed();
    if (sPolicy == kPolicyRandom) return TakeRandom();
    return TakeInTurn();
}

/* Goes round once: best is a page neither used since the last time nor written to; else one written to, one used, and any at all. */
static u32 TakeLeastUsed(void) {
    u32 start = sNext;
    u32 frame = 0;
    s32 written = -1;
    s32 used = -1;
    s32 any = -1;
    u32 page;
    s32 wasUsed, wasWritten;
    if (!sFilling) {
        for (;;) {
            page = VMPageInFrame(sNext);
            if (page != 0 && VMPageIsMapped(page)) {
                wasUsed = VMPageWasUsed(page);
                wasWritten = VMPageWasWritten(page);
                if (!wasUsed && !wasWritten && !VMFrameIsLocked(sNext)) {
                    frame = sNext;
                    break;
                }
                if (!wasUsed && wasWritten) {
                    if (written < 0 && !VMFrameIsLocked(sNext)) written = sNext;
                } else if (wasUsed && !wasWritten) {
                    if (used < 0 && !VMFrameIsLocked(sNext)) used = sNext;
                } else {
                    if (any < 0 && !VMFrameIsLocked(sNext)) any = sNext;
                }
                if (wasUsed) VMSetPageUsed(page, 0);
                if (start == sNext) {
                    if (written >= 0) {
                        frame = written;
                    } else if (used >= 0) {
                        frame = used;
                    } else if (any >= 0) {
                        frame = any;
                    }
                    break;
                }
                sNext++;
                if (sNext >= VMGetFrameCount()) sNext = 0;
            } else {
                frame = sNext;
                break;
            }
        }
    } else {
        frame = start;
    }
    sNext++;
    if (sNext >= VMGetFrameCount()) {
        sFilling = 0;
        sNext = 0;
    }
    return frame;
}

static u32 TakeRandom(void) {
    u32 frame, count;
    do {
        if (sFilling) {
            frame = sNext++;
            if (sNext >= VMGetFrameCount()) {
                sFilling = 0;
                sNext = 0;
            }
        } else {
            count = VMGetFrameCount();
            frame = OSGetTick() % count;
        }
    } while (VMFrameIsLocked(frame));
    return frame;
}

static u32 TakeInTurn(void) {
    u32 frame;
    do {
        frame = sNext++;
        if (sNext >= VMGetFrameCount()) {
            sFilling = 0;
            sNext = 0;
        }
    } while (VMFrameIsLocked(frame));
    return frame;
}
