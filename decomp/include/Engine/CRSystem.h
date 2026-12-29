#ifndef ENGINE_CRSYSTEM_H
#define ENGINE_CRSYSTEM_H

#include "Sdk/DVD.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"
#include "Sdk/VI.h"

/* What CR_System.c keeps: the frames on their way through the graphics chip to the television. The game draws into a queue (FIFO) that
   the chip reads up to a breakpoint, the end of a frame; a finished frame is shown with the next picture. */

/* A frame that was drawn: 4 of them take turns. */
typedef struct CRFrame {
    void* volatile mEnd;            /* 0x00  where it ends in the queue, NULL: a free place */
    s32 mShow;                      /* 0x04  0: it is drawn, but the television doesn't get it */
    s32 mUntimed;                   /* 0x08  not 0: the bars leave it out */
    s32 mWaited;                    /* 0x0C  1: it took a place of CRSystem.mPlaces */
    s32 mStarted;                   /* 0x10  1: the chip works on it, -1: it is done */
    u8* mPixels;                    /* 0x14  the buffer it was drawn for */
} CRFrame;
CHECK_SIZEOF(CRFrame, 0x18);

enum { kCRFrames = 4, kCRBuffers = 3, kCRQuarters = 4, kCRAllQuarters = 4 };
enum { kCROffsetChanged = 8 };                      /* mFlags */
enum { kCRChipRuns, kCRChipRunsOn, kCRChipWaits };  /* mChip: up to a frame's end; into the frame that is being drawn; it stands */
enum { kCRNothing, kCRReady, kCRSent };             /* mShowState: a frame is ready for the television; it was sent there */

typedef struct CRSystem {
    s32 mPhase;                     /* 0x0000  0: a frame may begin, 1, 2: it is over, 3: from the start (a guess) */
    u32 mFlags;                     /* 0x0004 */
    struct GXRenderModeObj* mMode;  /* 0x0008 */
    u32 mModeNumber;                /* 0x000C */
    u32 mPictures;                  /* 0x0010  the television's, in a second: 50 or 60 */
    u8 x14_[0xC];
    DVDDiskID mDisk;                /* 0x0020  the one the game was started from */
    OSSemaphore mPlaces;            /* 0x0040  1 when no frame waits */
    OSSemaphore mRetraces;          /* 0x004C  the television's pictures */
    CRFrame mFrames[kCRFrames];     /* 0x0058 */
    void* mBreak;                   /* 0x00B8  the chip reads the queue up to there */
    volatile s32 mChip;             /* 0x00BC */
    OSThread xc0_;                  /* 0x00C0  not used, as far as is known */
    OSThread mThread;               /* 0x03D8  looks after the queue while the game waits */
    u8 mStack[0x1000];              /* 0x06F0 */
    s32 mFrameDrawn;                /* 0x16F0  which of mFrames: the next that is drawn, */
    s32 mFrameStarted;              /* 0x16F4  the next the chip gets, */
    s32 mFrameDone;                 /* 0x16F8  and the next it finishes */
    volatile s32 mShowState;            /* 0x16FC */
    u8* mShown;                     /* 0x1700  the television's buffer, */
    u8* mNext;                      /* 0x1704  and the one it gets next */
    s32 mBlack;                     /* 0x1708  pictures until it isn't black any more */
    u8* mBuffers[kCRBuffers];       /* 0x170C  the first and the last take turns; the one in the middle holds copies */
    s32 mClear[kCRBuffers][kCRQuarters];    /* 0x1718  what copies into them do afterwards, -1: nothing (a guess) */
    s32 mTaken[kCRBuffers][kCRQuarters];    /* 0x1748  1: kept for somebody */
    s32 mWritten[kCRBuffers][kCRQuarters];  /* 0x1778  a copy went there in this frame */
    u8* mDrawn;                     /* 0x17A8  the buffer that the frame is for */
    u32 mCopyBytes;                 /* 0x17AC  of a copy of the whole screen */
    u32 mBufferBytes;               /* 0x17B0  of a picture for the television */
    u32 mCopies;                    /* 0x17B4  that were asked for in this frame */
    s32 mPixelFormat;               /* 0x17B8 */
    u32 mViewX, mViewY;             /* 0x17BC */
    u32 mViewWidth, mViewHeight;    /* 0x17C4 */
    s32 mOffsetX, mOffsetY;         /* 0x17CC  the whole picture is moved by that (a guess) */
    volatile u32 mFramesShown;          /* 0x17D4 */
    u32 mFramesDrawn;               /* 0x17D8 */
    s32 mFifo;                      /* 0x17DC  which of mFifos */
    u32 mFifoBytes;                 /* 0x17E0 */
    void* mFifoMemory;              /* 0x17E4 */
    void* mFifoEnd;                 /* 0x17E8  where the last frame ended */
    struct GXFifoObj* mFifos[2];    /* 0x17EC */
    u32 mFaultAddress;              /* 0x17F4  after a crash */
    u32 mFaultCode;                 /* 0x17F8 */
    u8 mMessage[0x1000];            /* 0x17FC  512 x 64 dots, a bit each */
    s32 mDriveError;                /* 0x27FC  (a guess) */
    VIRetraceCallback mAfterRetrace;        /* 0x2800 */
    VIRetraceCallback mBeforeRetrace;       /* 0x2804 */
    s32 mSeenFrame;                 /* 0x2808  what the last look at the chip found: mFrameDone, */
    void* mSeenRead;                /* 0x280C  and where it read */
    u32 mStuck;                     /* 0x2810  pictures since it last moved, */
    u32 mStuckFrames;               /* 0x2814  and since a frame waits */
    s32 mUntimed;                   /* 0x2818  the frame that is drawn: CRFrame.mUntimed */
    s32 mChipTimed;                 /* 0x281C  1: the time between a picture and the chip's next start is taken */
    s32 mMessageShown;              /* 0x2820  1: the television shows mMessage */
    u8 x2824_[4];
} CRSystem;
CHECK_OFFSETOF(CRSystem, mThread, 0x3D8);
CHECK_OFFSETOF(CRSystem, mFrameDrawn, 0x16F0);
CHECK_OFFSETOF(CRSystem, mMessage, 0x17FC);
CHECK_SIZEOF(CRSystem, 0x2828);

extern CRSystem gSystem;            /* 8020BD48 */

s32 fn_8004CE60(const u8* from, u32 size, u8* to);      /* unpacks a message */
void fn_8004D098(void);
void fn_8004D21C(s32 width, s32 height);                /* shows the message */

/* the bars at the bottom of the screen that show how long things take (FrameBars.c) */

VIRetraceCallback fn_8004C3B8(VIRetraceCallback callback);      /* returns the last one */
s32 fn_8004DB9C(void);              /* the television's pictures in a second */
s32 fn_8004DCDC(void);              /* the frame is drawn once more (a guess) */

#endif
