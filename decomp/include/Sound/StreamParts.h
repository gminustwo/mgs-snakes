#ifndef SOUND_STREAMPARTS_H
#define SOUND_STREAMPARTS_H

#include "Sdk/AR.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"
#include "Sound/Stream.h"

/* What sd_stream.c, sd_stream2.c and sd_ogg.c share. Four threads work on a stream: the main one hands every message on, the voices' one
   copies into the sound memory and starts the voice, the files' one reads, and one decodes Vorbis. */

struct SoundStream;
struct OggPlay;

/* mKind: a question, or the answer to it */
enum {
    kStartAdpcm = 1, kAdpcmStarts,
    kStartPcm, kPcmStarts,
    kStartVorbis, kVorbisStarts,
    kWantSound,                     /* a chunk */
    kWantBytes,                     /* the decoder */
    kHere,
    kDecode,                        /* the decoder to itself: go on */
    kCopied,                        /* the chunk is in the sound memory */
    kBytesUsed,
    kSoundUsed, kDecodedUsed,
    kCancelled,
    kStop, kStopped
};

typedef struct StreamMessage {
    struct SoundStream* mStream;    /* 0x0 */
    void* mOf;                      /* 0x4  a StreamChunk or an OggPlay */
    s32 mKind;                      /* 0x8 */
    s8 mWaiting;                    /* 0xC  it is on its way */
} StreamMessage;
CHECK_SIZEOF(StreamMessage, 0x10);

#define kChunkSize 0x2000
#define kChunks 8

/* mFlags */
enum { kChunkCopies = 1, kChunkReady = 2, kChunkHeld = 4, kChunkRepeats = 8, kChunkSilent = 0x10 };

/* One of the eight pieces of sound memory that a stream plays in a circle. Places in it are in the voice's own units: half bytes for ADPCM,
   16 bits for the others. */
typedef struct StreamChunk {
    struct SoundStream* mStream;    /* 0x00 */
    StreamMessage mMessage;         /* 0x04 */
    ARQRequest mCopy;               /* 0x14 */
    struct StreamChunk* mNext;      /* 0x34 */
    struct StreamChunk* mPrevious;  /* 0x38 */
    volatile u32 mEnd;              /* 0x3C  where the sound ends, 0: not in this one */
    volatile u32 mPlace;            /* 0x40  where the voice was */
    u32 mMemory;                    /* 0x44  in the sound memory, in bytes */
    volatile u32 mFirst;            /* 0x48 */
    volatile u32 mLast;             /* 0x4C */
    volatile u32 mLoopEnd;          /* 0x50  0: not in this one */
    volatile u32 mOffset;           /* 0x54  in the file, in bytes */
    volatile u32 mLoopStart;        /* 0x58 */
    u8* mData;                      /* 0x5C */
    volatile u32 mFlags;            /* 0x60 */
    u16 mPredictor;                 /* 0x64  the first byte: what ADPCM begins with */
    volatile s8 mUsed;              /* 0x66 */
    s8 mSide;                       /* 0x67  1: the right one of a Vorbis stream */
} StreamChunk;
CHECK_SIZEOF(StreamChunk, 0x68);

/* What the game (Game/StreamSound.c) is asked to fill. */
typedef struct StreamRequest {
    u8* mTo;                        /* 0x00 */
    volatile u32 mSize;             /* 0x04 */
    volatile u32 mAt;               /* 0x08 */
    volatile u32 mFilled;           /* 0x0C */
    struct StreamFile* mFile;       /* 0x10 */
    volatile s8 mSide;              /* 0x14 */
    s8 mBusy;                       /* 0x15 */
    volatile u8 mLast;              /* 0x16 */
    u8 mState;                      /* 0x17  1: wanted, 3: no more */
    struct StreamRequest* mNext;    /* 0x18 */
} StreamRequest;
CHECK_SIZEOF(StreamRequest, 0x1C);

typedef struct StreamSource {
    OSMessageQueue* mQueue;         /* 0x00 */
    StreamRequest mRequests[3];     /* 0x04  for the two buffers and the end */
} StreamSource;
CHECK_SIZEOF(StreamSource, 0x58);

#define kFileBuffer 0x8000

/* StreamFile::mStates */
enum { kBufferEmpty = 1, kBufferReads, kBufferFull, kBufferNone };

/* StreamFile::mFlags */
enum {
    kFileOnDisk = 1,
    kFileReadsHead = 2,
    kFileHasHead = 4,
    kFileOver = 0x10,
    kFileStops = 0x20,
    kFileStopped = 0x40
};

/* Reads a stream into two buffers by turns. */
typedef struct StreamFile {
    char mPath[0x34];               /* 0x00 */
    struct SoundStream* mStream;    /* 0x34 */
    StreamSource* mSource;          /* 0x38  NULL: it comes from the disk */
    DVDFileInfo mInfo;              /* 0x3C */
    u8* mBuffers[2];                /* 0x78 */
    u32 mFrom[2];                   /* 0x80  which part of the file they hold */
    u32 mTo[2];                     /* 0x88 */
    u32 mUsedTo[2];                 /* 0x90 */
    u32 mBufferSize;                /* 0x98 */
    u32 mHeadSize;                  /* 0x9C  before the sound itself */
    u32 mLength;                    /* 0xA0 */
    u32 mLoopEnd;                   /* 0xA4  0: it does not repeat */
    u32 mLoopStart;                 /* 0xA8 */
    StreamMessage* mStop;           /* 0xAC */
    StreamMessage* mMessages[8];    /* 0xB0  a circle of what waits for something */
    u16 mRead, mWrite;              /* 0xD0 */
    volatile s8 mStates[2];         /* 0xD4 */
    volatile s8 mFlags;             /* 0xD6 */
    volatile s8 mBusy;              /* 0xD7  it reads */
    s8 mUsed;                       /* 0xD8 */
    s8 mNext;                       /* 0xD9  the buffer whose turn it is */
    s8 mBufferCount;                /* 0xDA */
} StreamFile;
CHECK_SIZEOF(StreamFile, 0xDC);
CHECK_OFFSETOF(StreamFile, mMessages, 0xB0);

/* mFlags of StreamPlay */
enum { kPlayStops = 1, kPlayStopped = 2 };

typedef struct StreamPlay {
    u8 x0_[0x10];
    struct OggPlay* mOgg;           /* 0x10  NULL: the format needs no decoder */
    volatile u32 mFlags;            /* 0x14 */
    s8 mUsed;                       /* 0x18 */
} StreamPlay;
CHECK_SIZEOF(StreamPlay, 0x1C);

/* The head of an ADPCM file. */
typedef struct AdpcmHead {
    u32 mSamples;                   /* 0x00 */
    u32 mNibbles;                   /* 0x04 */
    u32 mRate;                      /* 0x08 */
    u16 mLoops;                     /* 0x0C */
    u16 mFormat;                    /* 0x0E */
    u32 mLoopStart;                 /* 0x10  in half bytes */
    u32 mLoopEnd;                   /* 0x14 */
    u32 mCurrent;                   /* 0x18 */
    u16 mCoefficients[8][2];        /* 0x1C */
    u16 mGain;                      /* 0x3C */
    u16 mPredictor;                 /* 0x3E */
    u16 mLast1, mLast2;             /* 0x40 */
    u16 mLoopPredictor;             /* 0x44 */
    u16 mLoopLast1, mLoopLast2;     /* 0x46 */
    u8 x4a_[0x16];
} AdpcmHead;
CHECK_SIZEOF(AdpcmHead, 0x60);

/* mState of SoundStream */
enum {
    kStreamFree,
    kStreamTaken,
    kStreamPrepared,
    kStreamOpened,
    kStreamStarts,
    kStreamFills,
    kStreamFull,                    /* waits for the other one of the pair */
    kStreamBothFull,                /* waits for the linked one */
    kStreamReady,
    kStreamPlays,
    kStreamStops,
    kStreamStopped
};

/* mFlags of SoundStream */
enum {
    kStreamWait = 2,
    kStreamVoiceEnds = 4,
    kStreamVoiceEnded = 8,
    kStreamStop = 0x10,
    kStreamWaits = 0x20,
    kStreamChosen = 0x40,           /* StreamsChoose: this one plays on, */
    kStreamPassedOver = 0x80,       /* or it does not */
    kStreamNoLoop = 0x100,
    kStreamLinked = 0x200,
    kStreamUnlinked = 0x400,        /* a linked one that has no partner yet */
    kStreamHalf = 0x800,
    kStreamIn3D = 0x1000
};

typedef struct SoundStream {
    u32 mId;                        /* 0x00 */
    s32 mSource;                    /* 0x04 */
    s32 mFormat;                    /* 0x08 */
    StreamFile* mFile;              /* 0x0C */
    StreamPlay* mPlay;              /* 0x10 */
    AdpcmHead* mHead;               /* 0x14 */
    struct SoundStream* mPair;      /* 0x18  the other channel */
    struct SoundStream* mLinked;    /* 0x1C  begins with this one */
    SoundVoice mVoice;              /* 0x20 */
    StreamChunk* mChunks[kChunks];  /* 0xB8 */
    StreamChunk* mPlaying;          /* 0xD8 */
    volatile u32 mState;            /* 0xDC */
    volatile u32 mFlags;            /* 0xE0 */
    StreamMessage mStartMessage;    /* 0xE4 */
    StreamMessage mStopMessage;     /* 0xF4 */
    u16 mNumber;                    /* 0x104 */
    s8 mChannel;                    /* 0x106  0: the only one, 1: left, 2: right */
    u8 mPercent;                    /* 0x107 */
    s8 mWhy;                        /* 0x108  it was stopped; see SoundStreamStop's callers */
} SoundStream;
CHECK_SIZEOF(SoundStream, 0x10C);
CHECK_OFFSETOF(SoundStream, mChunks, 0xB8);

#define kStreams 8

extern OSMessageQueue gStreamFileQueue;         /* 802137A4 */
extern OSMessageQueue gStreamVoiceQueue;        /* 802137C4 */
extern OSMessageQueue gStreamQueue;             /* 802137E4 */

/* sd_stream2.c */
SoundStream* SoundStreamFind(u32 id);
void SoundStreamStop(SoundStream* stream, s32 why);
void StreamPairEnds(struct OggPlay* play);      /* the file turned out to have one channel */
void StreamMessageSet(StreamMessage* message, SoundStream* stream, void* of, s32 kind);

/* sd_ogg.c */

/* OggSide::mState */
enum { kSideEmpty, kSidePart, kSideFull, kSideLent, kSideUsed, kSideFailed };

/* One channel's decoded sound, a chunk at a time. */
typedef struct OggSide {
    u8 mData[kChunkSize];           /* 0x0000 */
    u32 mGuard;                     /* 0x2000  0x12345678; nothing looks at it */
    u32 mAt;                        /* 0x2004  in bytes from the start */
    u32 mFilled;                    /* 0x2008 */
    StreamChunk* mChunk;            /* 0x200C  that copies it */
    StreamMessage* mStop;           /* 0x2010 */
    StreamMessage* mMessages[8];    /* 0x2014 */
    u16 mRead, mWrite;              /* 0x2034 */
    u8 mState;                      /* 0x2038 */
} OggSide;
CHECK_SIZEOF(OggSide, 0x203C);

/* OggPlay::mStops */
enum { kOggPlays, kOggStops, kOggStopped };

typedef struct OggPlay {
    StreamMessage mWant;            /* 0x00  the bytes that the decoder reads */
    StreamMessage mGoOn;            /* 0x10 */
    SoundStream* mStream;           /* 0x20 */
    struct OggVorbis_File* mFile;   /* 0x24 */
    OggSide* mSides[2];             /* 0x28 */
    u32 mUsedAt;                    /* 0x30 */
    u8* mBytes;                     /* 0x34 */
    u32 mCount;                     /* 0x38 */
    u32 mAt;                        /* 0x3C  in the file */
    u32 mWanted;                    /* 0x40 */
    u32 mLength;                    /* 0x44  of the decoded sound, 0: not known yet */
    u8 mStops;                      /* 0x48 */
    u8 mOver;                       /* 0x49 */
} OggPlay;
CHECK_SIZEOF(OggPlay, 0x4C);

extern OSMessageQueue gOggQueue;                /* 8027B918 */
extern OSMessageQueue gOggBytesQueue;           /* 8027BA58  the answers to mWant */

OggPlay* OggStart(SoundStream* stream);
void OggEnd(OggPlay* play);

#endif
