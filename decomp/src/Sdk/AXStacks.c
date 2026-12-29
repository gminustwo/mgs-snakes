#include "Sdk/AX.h"
#include "Sdk/OS.h"

/* The voices, one list for each priority with the newest first. List 0 has the free ones and only a head. */
static AXVoice* sHeads[kAxPriorities];
static AXVoice* sTails[kAxPriorities];
static AXVoice* sStopped;

AXVoice* AXGetStackHead(u32 priority) { return sHeads[priority]; }

static AXVoice* PopStopped(void);
static void Unlink(AXVoice* voice);

void AXCallStopped(void) {
    AXVoice* voice;
    for (voice = PopStopped(); voice != NULL; voice = PopStopped()) {
        if (voice->mPriority != 0) {
            if (voice->mCallback != NULL) voice->mCallback(voice);
            Unlink(voice);
            AXPushFree(voice);
        }
    }
}

void AXInitStacks(void) {
    u32 i;
    sStopped = NULL;
    for (i = 0; i < kAxPriorities; i++) {
        sHeads[i] = sTails[i] = NULL;
    }
}

void AXPushFree(AXVoice* voice) {
    voice->mNext = sHeads[0];
    sHeads[0] = voice;
    voice->mPriority = 0;
}

static inline AXVoice* PopFree(void) {
    AXVoice* voice = sHeads[0];
    if (voice != NULL) sHeads[0] = voice->mNext;
    return voice;
}

void AXPushStopped(AXVoice* voice) {
    voice->mNextStopped = sStopped;
    sStopped = voice;
}

static AXVoice* PopStopped(void) {
    AXVoice* voice = sStopped;
    if (voice != NULL) sStopped = voice->mNextStopped;
    return voice;
}

static void Unlink(AXVoice* voice) {
    AXVoice* head;
    AXVoice* tail;
    u32 priority = voice->mPriority;
    head = sHeads[priority];
    tail = sTails[priority];
    if (head == tail) {
        sHeads[priority] = sTails[priority] = NULL;
    } else if (voice == head) {
        sHeads[priority] = voice->mNext;
        sHeads[priority]->mPrev = NULL;
    } else if (voice == tail) {
        sTails[priority] = voice->mPrev;
        sTails[priority]->mNext = NULL;
    } else {
        AXVoice* prev = voice->mPrev;
        AXVoice* next = voice->mNext;
        prev->mNext = next;
        next->mPrev = prev;
    }
}

static inline void Push(AXVoice* voice, u32 priority) {
    voice->mNext = sHeads[priority];
    voice->mPrev = NULL;
    if (voice->mNext != NULL) {
        sHeads[priority]->mPrev = voice;
        sHeads[priority] = voice;
    } else {
        sHeads[priority] = sTails[priority] = voice;
    }
    voice->mPriority = priority;
}

static inline AXVoice* PopOldest(u32 priority) {
    AXVoice* voice = NULL;
    if (sHeads[priority] != NULL) {
        if (sHeads[priority] == sTails[priority]) {
            voice = sHeads[priority];
            sHeads[priority] = sTails[priority] = NULL;
        } else if (sTails[priority] != NULL) {
            voice = sTails[priority];
            sTails[priority] = voice->mPrev;
            sTails[priority]->mNext = NULL;
        }
    }
    return voice;
}

void AXFreeVoice(AXVoice* voice) {
    s32 enabled = OSDisableInterrupts();
    Unlink(voice);
    if (voice->mParams.mState == kAxPlay) voice->mDepop = 1;
    AXClearVoice(voice);
    AXPushFree(voice);
    OSRestoreInterrupts(enabled);
}

AXVoice* AXAcquireVoice(u32 priority, AXVoiceCallback lost, void* user) {
    s32 enabled;
    AXVoice* voice;
    u32 i;
    enabled = OSDisableInterrupts();
    voice = PopFree();
    if (voice == NULL) {
        for (i = 1; i < priority; i++) {
            voice = PopOldest(i);
            if (voice != NULL) {
                if (voice->mParams.mState == kAxPlay) voice->mDepop = 1;
                if (voice->mCallback != NULL) voice->mCallback(voice);
                break;
            }
        }
    }
    if (voice != NULL) {
        Push(voice, priority);
        voice->mCallback = lost;
        voice->mUser = user;
        AXClearVoice(voice);
    }
    OSRestoreInterrupts(enabled);
    return voice;
}
