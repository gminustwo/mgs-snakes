#ifndef SDK_DSP_H
#define SDK_DSP_H

#include "Sdk/OS.h"

/* The sound processor: the mails to and from it, and the list of its tasks (programs that take turns). */

enum { kDspTaskStart, kDspTaskRuns, kDspTaskWaits, kDspTaskDone };      /* mState */
enum { kDspTaskAdded = 1, kDspTaskCanceled = 2 };                       /* mFlags */

struct DSPTask;
typedef void (*DSPCallback)(struct DSPTask* task);

typedef struct DSPTask {
    u32 mState;                     /* 0x00 */
    u32 mPriority;                  /* 0x04  the lowest number runs first */
    u32 mFlags;                     /* 0x08 */
    u32 mCode;                      /* 0x0C */
    u32 mCodeLength;                /* 0x10 */
    u32 mCodeAddress;               /* 0x14  in the sound processor */
    u32 mData;                      /* 0x18 */
    u32 mDataLength;                /* 0x1C */
    u32 mDataAddress;               /* 0x20 */
    u16 mInitVector;                /* 0x24 */
    u16 mResumeVector;              /* 0x26 */
    DSPCallback mOnInit;            /* 0x28 */
    DSPCallback mOnResume;          /* 0x2C */
    DSPCallback mOnDone;            /* 0x30 */
    DSPCallback mOnRequest;         /* 0x34 */
    struct DSPTask* mNext;          /* 0x38 */
    struct DSPTask* mPrev;          /* 0x3C */
    s64 mTimeContext;               /* 0x40 */
    s64 mTimeTask;                  /* 0x48 */
} DSPTask;
CHECK_OFFSETOF(DSPTask, mOnInit, 0x28);
CHECK_SIZEOF(DSPTask, 0x50);

u32 DSPCheckMailToDSP(void);                    /* whether the last one still waits */
u32 DSPCheckMailFromDSP(void);
u32 DSPReadMailFromDSP(void);
void DSPSendMailToDSP(u32 mail);
void DSPInit(void);
s32 DSPCheckInit(void);                         /* whether DSPInit has run */
DSPTask* DSPAddTask(DSPTask* task);
DSPTask* DSPAssertTask(DSPTask* task);          /* it wants its turn now; NULL: one with a lower number runs */

/* Between the library's own two files */
void DSPDebugPrintf(const char* format, ...);   /* prints nothing */
void DSPInterrupt(s16 interrupt, OSContext* context);
void DSPSwitchTask(DSPTask* from, DSPTask* to); /* from: NULL to forget its data */
void DSPBootTask(DSPTask* task);
void DSPInsertTask(DSPTask* task);
void DSPRemoveTask(DSPTask* task);

extern s32 gDspSwitchPending;                   /* another task asked for its turn */
extern DSPTask* gDspSwitchTo;
extern DSPTask* gDspTemporaryTask;
extern DSPTask* gDspLastTask;
extern DSPTask* gDspFirstTask;
extern DSPTask* gDspTask;                       /* runs now */

#endif
