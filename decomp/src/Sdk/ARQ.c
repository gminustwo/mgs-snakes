#include "Sdk/AR.h"
#include "Sdk/OS.h"

static const char* sVersion = "<< Dolphin SDK - ARQ\trelease build: Apr 17 2003 12:33:56 (0x2301) >>";
static ARQRequest* sHigh;
static ARQRequest* sHighLast;
static ARQRequest* sLow;
static ARQRequest* sLowLast;
static ARQRequest* sHighRuns;
static ARQRequest* sLowRuns;
static ARQCallback sHighCallback;
static ARQCallback sLowCallback;
static u32 sChunk;              /* bytes copied at once for a request of low priority */
static s32 sInitialized;

/* The type says which of the two addresses is the main memory's. */
#define COPY(request, bytes)                                                                   \
    if ((request)->mType == kArToSoundMemory) {                                                \
        ARStartDMA((request)->mType, (request)->mSource, (request)->mDest, bytes);             \
    } else {                                                                                   \
        ARStartDMA((request)->mType, (request)->mDest, (request)->mSource, bytes);             \
    }

void ARQServeLow(void) {
    if (sLowRuns == NULL && sLow != NULL) {
        sLowRuns = sLow;
        sLow = sLow->mNext;
    }
    if (sLowRuns != NULL) {
        if (sLowRuns->mLength <= sChunk) {
            COPY(sLowRuns, sLowRuns->mLength);
            sLowCallback = sLowRuns->mCallback;
        } else {
            COPY(sLowRuns, sChunk);
        }
        sLowRuns->mLength -= sChunk;
        sLowRuns->mSource += sChunk;
        sLowRuns->mDest += sChunk;
    }
}

static inline void ServeHigh(void) {
    if (sHigh != NULL) {
        COPY(sHigh, sHigh->mLength);
        sHighCallback = sHigh->mCallback;
        sHighRuns = sHigh;
        sHigh = sHigh->mNext;
    }
}

static void NoCallback(ARQRequest* request) {}

static void ARQInterrupt(void) {
    if (sHighCallback != NULL) {
        sHighCallback(sHighRuns);
        sHighRuns = NULL;
        sHighCallback = NULL;
    } else if (sLowCallback != NULL) {
        sLowCallback(sLowRuns);
        sLowRuns = NULL;
        sLowCallback = NULL;
    }
    ServeHigh();
    if (sHighRuns == NULL) ARQServeLow();
}

void ARQInit(void) {
    if (sInitialized == 1) return;
    OSRegisterVersion(sVersion);
    sHigh = sLow = NULL;
    sChunk = 0x1000;
    ARRegisterDMACallback(ARQInterrupt);
    sHighRuns = NULL;
    sLowRuns = NULL;
    sHighCallback = NULL;
    sLowCallback = NULL;
    sInitialized = 1;
}

void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, u32 source, u32 dest, u32 length, ARQCallback callback) {
    s32 enabled;
    request->mNext = NULL;
    request->mOwner = owner;
    request->mType = type;
    request->mSource = source;
    request->mDest = dest;
    request->mLength = length;
    if (callback != NULL) {
        request->mCallback = callback;
    } else {
        request->mCallback = NoCallback;
    }

    enabled = OSDisableInterrupts();
    switch ((s32)priority) {
    case kArqLow:
        if (sLow != NULL) {
            sLowLast->mNext = request;
        } else {
            sLow = request;
        }
        sLowLast = request;
        break;
    case kArqHigh:
        if (sHigh != NULL) {
            sHighLast->mNext = request;
        } else {
            sHigh = request;
        }
        sHighLast = request;
        break;
    }
    if (sHighRuns == NULL && sLowRuns == NULL) {
        ServeHigh();
        if (sHighRuns == NULL) ARQServeLow();
    }
    OSRestoreInterrupts(enabled);
}
