#include "Game/CodecTools.h"

/* Who answers at which frequency of the codec: two lists that the stage's script fills. */

enum { kCalls = 16 };

typedef struct CodecCall {
    s32 mFrequency;                 /* 0x0  0: the entry is free */
    u32 mProc;                      /* 0x4 */
    s32 mValue;                     /* 0x8 */
} CodecCall;
CHECK_SIZEOF(CodecCall, 0xC);

static CodecCall sFirst[kCalls];    /* 805730F8 */
static CodecCall sUsual[kCalls];    /* 805731B8 */
static CodecCall* sLists[2] = {sFirst, sUsual};

void CodecCallsClear(void) {
    s32 i;

    for (i = 0; i < kCalls; i++) {
        sUsual[i].mFrequency = 0;
        sFirst[i].mFrequency = 0;
    }
}

void CodecCallsReset(void) {
    CodecCallsClear();
}

/* The entry of the frequency, or else the last free one */
static CodecCall* CallFind(CodecCall* list, s32 frequency) {
    s32 i;
    s32 found = -1;

    for (i = 0; i < kCalls; i++) {
        if (frequency == list[i].mFrequency) {
            found = i;
            break;
        }
        if (list[i].mFrequency == 0) {
            found = i;
        }
    }
    if (found < 0) {
        return NULL;
    }
    return &list[found];
}

static void CallSet(CodecCall* list, s32 frequency, s32 proc, s32 value) {
    CodecCall* call = CallFind(list, frequency);

    if (call == NULL) {
        return;
    }
    if (!(proc & kCodecCallRemove)) {
        call->mFrequency = frequency;
        call->mProc = proc;
        call->mValue = value;
    } else if ((proc & 0x7FFFFFFF) == call->mProc) {
        call->mFrequency = 0;
        call->mProc = 0;
        call->mValue = 0;
    }
}

void CodecCallSet(s32 frequency, s32 proc, s32 value) {
    CallSet(sUsual, frequency, proc, value);
}

void CodecCallSetFirst(s32 frequency, s32 proc) {
    CallSet(sFirst, frequency, proc, 0);
}

s32 CodecCallFind(s32 frequency, s32* value) {
    s32 i;

    for (i = 0; i < 2; i++) {
        CodecCall* call = CallFind(sLists[i], frequency);

        if (call != NULL && call->mFrequency == frequency) {
            *value = call->mValue;
            return call->mProc;
        }
    }
    return -1;
}
