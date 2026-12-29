#include "Runtime/String.h"
#include "Sdk/AR.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"
#include "Lib/SkStuff.h"
#include "Sound/StreamMemory.h"
#include "Sound/StreamParts.h"

/* sd_stream2.c, the name from its messages: streams from the disk or from the game, in pieces through the sound memory. */

#define FILE_NAME "sd_stream2.c"
#define kStackSize 0x2000
#define kHeapSize 0x60120
#define kChunkPool 64
#define kNone 1                     /* as a message to the files' thread: just look at all files again */
#define ALIGNED __attribute__((aligned(32)))

static StreamChunk sChunks[kChunkPool] ALIGNED;
static u32 sSoundMemory;
OSMessageQueue gStreamFileQueue;
OSMessageQueue gStreamVoiceQueue;
OSMessageQueue gStreamQueue;
static void* sMessages[72];
static OSThread sThread;
static u8 sStack[kStackSize];
static void* sVoiceMessages[72];
static OSThread sVoiceThread;
static u8 sVoiceStack[kStackSize];
static void* sFileMessages[72];
static OSThread sFileThread;
static u8 sFileStack[kStackSize];
static SoundStream sStreams[kStreams];
static u8 sHeap[kHeapSize] ALIGNED;
static AdpcmHead sHeads[kStreams];
static StreamFile sFiles[kStreams];
static StreamPlay sPlays[kStreams];

static StreamChunk* ChunkTake(void) {
    StreamChunk* chunk = sChunks;
    s32 i;
    for (i = 0; i < kChunkPool; i++, chunk++) {
        if (!chunk->mUsed) {
            memset(chunk, 0, sizeof(StreamChunk));
            chunk->mMemory = sSoundMemory + i * kChunkSize;
            chunk->mUsed = 1;
            break;
        }
    }
    return chunk;
}

static void AskFor(StreamMessage* message) {
    SoundStream* stream = message->mStream;
    if (!(stream->mPlay->mFlags & kPlayStops)) {
        switch (stream->mFormat) {
            case kStreamAdpcm:
                OSSendMessage(&gStreamFileQueue, message, 1);
                break;
            case kStreamPcm:
                OSSendMessage(&gStreamFileQueue, message, 1);
                break;
            case kStreamVorbis:
            case kStreamVorbisPair:
                if (message->mKind == kWantSound) OSSendMessage(&gOggQueue, message, 1);
                break;
        }
    }
}

static void Answer(StreamMessage* message) {
    SoundStream* stream = message->mStream;
    StreamPlay* play = stream->mPlay;
    if (play->mFlags & kPlayStopped) {
        OSSendMessage(&gStreamVoiceQueue, message, 1);
    } else if (play->mFlags & kPlayStops) {
        message->mKind = kCancelled;
        OSSendMessage(&gStreamVoiceQueue, message, 1);
    } else {
        switch (stream->mFormat) {
            case kStreamAdpcm:
                OSSendMessage(&gStreamVoiceQueue, message, 1);
                break;
            case kStreamPcm:
                OSSendMessage(&gStreamVoiceQueue, message, 1);
                break;
            case kStreamVorbis:
            case kStreamVorbisPair:
                switch (message->mKind) {
                    case kSoundUsed:
                        OSSendMessage(&gOggQueue, message, 1);
                        break;
                    case kHere:
                        OSSendMessage(&gStreamVoiceQueue, message, 1);
                        break;
                    case kCancelled:
                        OSSendMessage(&gStreamVoiceQueue, message, 1);
                        break;
                }
                break;
        }
    }
}

static void AnswerVorbis(StreamMessage* message) {
    StreamPlay* play = message->mStream->mPlay;
    if (play->mFlags & kPlayStopped) {
        OSSendMessage(&gStreamVoiceQueue, message, 1);
    } else if (play->mFlags & kPlayStops) {
        message->mKind = kCancelled;
        OSSendMessage(&gStreamVoiceQueue, message, 1);
    } else {
        switch (message->mKind) {
            case kStartVorbis:
                OSSendMessage(&gStreamFileQueue, message, 1);
                break;
            case kVorbisStarts:
                OSSendMessage(&gStreamVoiceQueue, message, 1);
                break;
            case kDecodedUsed:
                OSSendMessage(&gStreamVoiceQueue, message, 1);
                break;
        }
    }
}

static void GiveBack(StreamMessage* message) {
    SoundStream* stream = message->mStream;
    if (stream->mPlay->mFlags & kPlayStops) {
        message->mKind = kCancelled;
        Answer(message);
    } else {
        switch (stream->mFormat) {
            case kStreamAdpcm:
                OSSendMessage(&gStreamFileQueue, message, 1);
                break;
            case kStreamPcm:
                OSSendMessage(&gStreamFileQueue, message, 1);
                break;
            case kStreamVorbis:
            case kStreamVorbisPair:
                OSSendMessage(&gOggQueue, message, 1);
                break;
        }
    }
}

static void PlayStop(StreamMessage* message) {
    SoundStream* stream = message->mStream;
    stream->mPlay->mFlags |= kPlayStops;
    switch (stream->mFormat) {
        case kStreamAdpcm:
        case kStreamPcm:
            OSSendMessage(&gStreamFileQueue, message, 1);
            break;
        case kStreamVorbis:
        case kStreamVorbisPair:
            OSSendMessage(&gOggQueue, message, 1);
            break;
    }
}

static void PlayStopped(StreamMessage* message) {
    message->mStream->mPlay->mFlags |= kPlayStopped;
    Answer(message);
}

/* Hands every message on to the thread that has to do with it. */
static void* StreamThread(void* argument) {
    StreamMessage* message;
    while (OSReceiveMessage(&gStreamQueue, (void**)&message, 1)) {
        switch ((u32)message->mKind) {
            case kStartAdpcm:
            case kStartPcm:
            case kWantSound:
                AskFor(message);
                break;
            case kAdpcmStarts:
            case kPcmStarts:
            case kHere:
            case kSoundUsed:
            case kCancelled:
                Answer(message);
                break;
            case kStartVorbis:
            case kVorbisStarts:
            case kDecodedUsed:
                AnswerVorbis(message);
                break;
            case kCopied:
                GiveBack(message);
                break;
            case kStop:
                PlayStop(message);
                break;
            case kStopped:
                PlayStopped(message);
                break;
        }
    }
    return NULL;
}

static void StreamThreadStart(void) {
    OSInitMessageQueue(&gStreamQueue, sMessages, 72);
    if (OSCreateThread(&sThread, StreamThread, NULL, sStack + kStackSize, kStackSize, 9, 1)) {
        OSResumeThread(&sThread);
    }
}

static void* VoiceThread(void* argument);

static void VoiceThreadStart(void) {
    OSInitMessageQueue(&gStreamVoiceQueue, sVoiceMessages, 72);
    if (OSCreateThread(&sVoiceThread, VoiceThread, NULL, sVoiceStack + kStackSize, kStackSize, 11, 1)) {
        OSResumeThread(&sVoiceThread);
    }
}

static void* FileThread(void* argument);

static void FileThreadStart(void) {
    OSInitMessageQueue(&gStreamFileQueue, sFileMessages, 72);
    if (OSCreateThread(&sFileThread, FileThread, NULL, sFileStack + kStackSize, kStackSize, 10, 1)) {
        OSResumeThread(&sFileThread);
    }
}

void SoundStreamsInit(void) {
    SoundStream* stream = sStreams;
    s32 i;
    s32 k;
    StreamChunk* before;

    SoundHeapInit(sHeap, kHeapSize, FILE_NAME, 730);
    StreamIdsInit();
    memset(sChunks, 0, sizeof(sChunks));
    sSoundMemory = ARAlloc(kChunkPool * kChunkSize);
    for (i = 0; i < kStreams; i++, stream++) {
        before = NULL;
        for (k = 0; k < kChunks; k++) {
            stream->mChunks[k] = ChunkTake();
            stream->mChunks[k]->mStream = stream;
            if (before != NULL) {
                stream->mChunks[k]->mPrevious = before;
                before->mNext = stream->mChunks[k];
            }
            before = stream->mChunks[k];
        }
        stream->mChunks[kChunks - 1]->mNext = stream->mChunks[0];
        stream->mChunks[0]->mPrevious = stream->mChunks[kChunks - 1];
        stream->mHead = &sHeads[i];
    }
    FileThreadStart();
    StreamThreadStart();
    VoiceThreadStart();
}

/* The game's own version looks at the old state in every case but does nothing with it: tests that were left out of it. */
static void StreamSetState(SoundStream* stream, u32 state) {
    s32 enabled = OSDisableInterrupts();
    if (stream->mFlags & kStreamStop) {
        if (state >= kStreamStops || state == kStreamFree) stream->mState = state;
    } else {
        switch (state) {
            case kStreamFree:
                if (stream->mState != kStreamStopped && stream->mState != kStreamTaken) {}
                break;
            case kStreamTaken:
                if (stream->mState != kStreamFree) {}
                break;
            case kStreamPrepared:
                if (stream->mState != kStreamTaken) {}
                break;
            case kStreamOpened:
                if (stream->mState != kStreamPrepared) {}
                break;
            case kStreamStarts:
                if (stream->mState != kStreamOpened) {}
                break;
            case kStreamFills:
                if (stream->mState != kStreamStarts) {}
                break;
            case kStreamFull:
                if (stream->mState != kStreamFills) {}
                break;
            case kStreamBothFull:
                if (stream->mState != kStreamFills && stream->mState != kStreamFull) {}
                break;
            case kStreamReady:
                if (stream->mState != kStreamBothFull) {}
                break;
            case kStreamPlays:
                if (stream->mState != kStreamReady) {}
                break;
            case kStreamStops:
            case kStreamStopped:
                break;
        }
        stream->mState = state;
    }
    OSRestoreInterrupts(enabled);
}

static SoundStream* StreamTake(s32 channels) {
    SoundStream* result = NULL;
    SoundStream* stream = sStreams;
    s32 enabled = OSDisableInterrupts();
    SoundStream* other;
    s32 i;
    for (i = 0; i < kStreams; i++, stream++) {
        if (stream->mState == kStreamFree) {
            result = stream;
            stream->mState = kStreamTaken;
            stream->mFlags = 0;
            stream->mChannel = 0;
            stream->mPair = NULL;
            stream->mPlaying = NULL;
            stream->mStartMessage.mWaiting = 0;
            stream->mStopMessage.mWaiting = 0;
            stream->mWhy = 0;
            if (channels == 2) {
                other = StreamTake(1);
                if (other != NULL) {
                    other->mPair = stream;
                    other->mChannel = 2;
                    stream->mPair = other;
                    stream->mChannel = 1;
                } else {
                    StreamSetState(stream, kStreamFree);
                    result = NULL;
                    break;
                }
            }
            stream->mId = StreamNextId();
            break;
        }
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static void FileFree(StreamFile* file) {
    s32 i;
    for (i = 0; i < 2; i++) {
        if (file->mBuffers[i] != NULL) SoundFree(file->mBuffers[i], FILE_NAME, 996);
    }
    if (file->mSource != NULL) SoundFree(file->mSource, FILE_NAME, 1002);
}

static void FileEnd(StreamFile* file, s32 source) {
    if (file != NULL && file->mUsed) {
        FileFree(file);
        file->mUsed = 0;
    }
}

static void PlayEnd(StreamPlay* play, s32 format) {
    if (play != NULL && play->mUsed) {
        if (play->mOgg != NULL) {
            if (format == kStreamVorbis) OggEnd(play->mOgg);
            play->mOgg = NULL;
        }
        play->mUsed = 0;
    }
}

static void ChunkSetFlags(StreamChunk* chunk, u32 set, u32 clear) {
    s32 enabled = OSDisableInterrupts();
    chunk->mFlags &= ~clear;
    chunk->mFlags |= set;
    OSRestoreInterrupts(enabled);
}

static void StreamEnd(SoundStream* stream) {
    s32 enabled = OSDisableInterrupts();
    PlayEnd(stream->mPlay, stream->mFormat);
    stream->mPlay = NULL;
    FileEnd(stream->mFile, stream->mSource);
    stream->mFile = NULL;
    if (stream->mPair != NULL) {
        stream->mPair->mPair = NULL;
        stream->mPair = NULL;
    }
    StreamSetState(stream, kStreamFree);
    OSRestoreInterrupts(enabled);
}

void StreamMessageSet(StreamMessage* message, SoundStream* stream, void* of, s32 kind) {
    s32 enabled = OSDisableInterrupts();
    message->mWaiting = 1;
    message->mStream = stream;
    message->mOf = of;
    message->mKind = kind;
    OSRestoreInterrupts(enabled);
}

void SoundStreamStop(SoundStream* stream, s32 why) {
    s32 enabled = OSDisableInterrupts();
    if (!(stream->mFlags & kStreamStop) && stream->mState != kStreamStops && stream->mState != kStreamStopped &&
        stream->mState != kStreamFree) {
        if (stream->mVoice.mVoice != NULL) MIXSetFader(stream->mVoice.mVoice, -960);
        stream->mFlags |= kStreamStop;
        stream->mWhy = why;
        OSRestoreInterrupts(enabled);
        StreamMessageSet(&stream->mStopMessage, stream, NULL, kStop);
        OSSendMessage(&gStreamVoiceQueue, &stream->mStopMessage, 1);
    } else {
        OSRestoreInterrupts(enabled);
    }
}

void StreamPairEnds(OggPlay* play) {
    SoundStream* stream = play->mStream;
    SoundStream* pair = stream->mPair;
    SoundFree(play->mSides[1], FILE_NAME, 1234);
    play->mSides[1] = NULL;
    pair->mPair = NULL;
    stream->mPair = NULL;
    stream->mChannel = 0;
    SoundStreamStop(pair, 6);
}

static void BufferFilled(StreamFile* file, s32 side) {
    if (file->mStates[side] != kBufferReads) {}
    file->mStates[side] = kBufferFull;
    file->mBusy = 0;
    OSSendMessage(&gStreamFileQueue, (void*)kNone, 1);
}

static void BufferRead(s32 result, DVDFileInfo* info, s32 side) {
    StreamFile* file = sFiles;
    s32 i;
    for (i = 0; i < kStreams; i++, file++) {
        if (&file->mInfo == info) {
            if (result <= 0) {
                if (file->mStream != NULL) SoundStreamStop(file->mStream, 5);
            } else {
                BufferFilled(file, side);
            }
            break;
        }
    }
}

void StreamRequestFilled(StreamRequest* request) {
    s32 enabled = OSDisableInterrupts();
    s32 side = request->mSide;
    StreamFile* file = request->mFile;
    request->mAt += request->mFilled;
    if ((s32)request->mLast == 1) {
        file->mLength = request->mAt;
        file->mFlags |= kFileOver;
    }
    request->mBusy = 0;
    OSRestoreInterrupts(enabled);
    BufferFilled(file, side);
}

/* Tells the game that no more is wanted. */
static void SourceStop(StreamFile* file) {
    StreamRequest* request = &file->mSource->mRequests[2];
    s32 enabled = OSDisableInterrupts();
    memset(request, 0, sizeof(StreamRequest));
    request->mBusy = 1;
    request->mFile = file;
    request->mState = 3;
    file->mBusy = 1;
    OSRestoreInterrupts(enabled);
    OSSendMessage(file->mSource->mQueue, request, 1);
}

void StreamRequestStopped(StreamRequest* request) {
    StreamFile* file = request->mFile;
    request->mBusy = 0;
    file->mBusy = 0;
    OSSendMessage(&gStreamFileQueue, (void*)kNone, 1);
}

static void FirstBufferRead(s32 result, DVDFileInfo* info) {
    BufferRead(result, info, 0);
}

static void SecondBufferRead(s32 result, DVDFileInfo* info) {
    BufferRead(result, info, 1);
}

static void HeadRead(s32 result, DVDFileInfo* info) {
    StreamFile* file = sFiles;
    s32 i;
    for (i = 0; i < kStreams; i++, file++) {
        if (&file->mInfo == info) {
            file->mFlags &= ~kFileReadsHead;
            file->mFlags |= kFileHasHead;
            file->mBusy = 0;
            OSSendMessage(&gStreamFileQueue, (void*)kNone, 1);
            break;
        }
    }
}

static s32 ChannelsOf(s32 format, u32 number) {
    s32 result = 0;
    switch (format) {
        case kStreamAdpcm:
        case kStreamPcm:
        case kStreamVorbis:
            if (gSoundKind != NULL) {
                result = gSoundKind(number);
            } else {
                result = 1;
            }
            break;
    }
    return result;
}

static StreamFile* FileTake(s32 source, s32 pairSource) {
    StreamFile* result = NULL;
    StreamFile* file = sFiles;
    s32 i;
    s32 k;
    for (i = 0; i < kStreams; i++, file++) {
        if (!file->mUsed) {
            result = file;
            memset(file, 0, sizeof(StreamFile));
            if (source == kStreamFromGame) {
                file->mBufferCount = 2;
            } else {
                file->mBufferCount = 1;
            }
            if (source != kStreamFromPair) {
                for (k = 0; k < file->mBufferCount; k++) {
                    file->mBuffers[k] = SoundAlloc(kFileBuffer, FILE_NAME, 1587, 1);
                    if (file->mBuffers[k] == NULL) {
                        FileFree(file);
                        result = NULL;
                        break;
                    }
                }
            }
            if (result != NULL && (source == kStreamFromGame || (source == kStreamFromPair && pairSource == kStreamFromGame))) {
                result->mSource = SoundAllocClear(1, sizeof(StreamSource), FILE_NAME, 1607, 1);
                if (result->mSource == NULL) {
                    FileFree(result);
                    result = NULL;
                }
            }
            break;
        }
    }
    if (result != NULL) result->mUsed = 1;
    return result;
}

static StreamPlay* PlayTake(SoundStream* stream) {
    StreamPlay* play = sPlays;
    StreamPlay* result = NULL;
    s32 i;
    for (i = 0; i < kStreams; i++, play++) {
        if (!play->mUsed) {
            result = play;
            memset(play, 0, sizeof(StreamPlay));
            if (stream->mFormat == kStreamVorbis) play->mOgg = OggStart(stream);
            play->mUsed = 1;
            break;
        }
    }
    return result;
}

static void FileStart(StreamFile* file, u32 headSize, s32 source) {
    file->mBufferSize = kFileBuffer;
    file->mFrom[0] = 0;
    file->mTo[0] = kFileBuffer;
    file->mFrom[1] = kFileBuffer;
    file->mTo[1] = 2 * kFileBuffer;
    file->mHeadSize = headSize;
    if (source == kStreamFromGame) {
        file->mLength = -1;
    } else {
        file->mLength = file->mInfo.mLength - file->mHeadSize;
    }
    file->mStates[0] = kBufferEmpty;
    file->mStates[1] = kBufferEmpty;
}

/* Where the chunks lie, in the units of the format. */
static void ChunksReset(StreamChunk* chunk, s32 format) {
    s32 i;
    for (i = 0; i < kChunks; i++) {
        if (chunk != NULL) {
            switch (format) {
                case kStreamAdpcm:
                    chunk->mFirst = chunk->mMemory * 2;
                    chunk->mLast = (chunk->mMemory + kChunkSize) * 2 - 1;
                    break;
                case kStreamPcm:
                case kStreamVorbis:
                    chunk->mFirst = chunk->mMemory / 2;
                    chunk->mLast = (chunk->mMemory + kChunkSize) / 2 - 1;
                    break;
            }
            chunk->mFlags = 0;
            chunk->mOffset = 0;
            chunk->mData = NULL;
            chunk->mEnd = 0;
            chunk->mMessage.mWaiting = 0;
            chunk->mPlace = 0;
        }
        chunk = chunk->mNext;
    }
}

/* The files' names: audio/stream/0123G, or 0123LPCM and 0123RPCM for the two halves of one in stereo. */
static s32 StreamPrepare(SoundStream* stream, Sound* sound) {
    char kind[16];
    s32 worked = 1;
    s32 i;
    SoundStream* pair;

    kind[0] = 0;
    pair = stream->mPair;
    switch (stream->mSource) {
        case kStreamFromDisk:
        case kStreamFromGame:
            stream->mFile = FileTake(stream->mSource, 0);
            if (stream->mFile == NULL) {
                worked = 0;
                break;
            }
            if (stream->mFile->mSource != NULL) stream->mFile->mSource->mQueue = sound->mQueue;
            stream->mFile->mStream = stream;
            if (pair != NULL) {
                pair->mFile = FileTake(pair->mSource, stream->mSource);
                if (pair->mFile == NULL) {
                    worked = 0;
                    break;
                }
                pair->mFile->mStream = pair;
                if (pair->mFile->mSource != NULL) pair->mFile->mSource->mQueue = sound->mQueue;
            }
            break;
    }
    if (worked) {
        switch (stream->mFormat) {
            case kStreamAdpcm:
            case kStreamPcm:
            case kStreamVorbis:
                stream->mPlay = PlayTake(stream);
                ChunksReset(stream->mChunks[0], stream->mFormat);
                if (pair != NULL) {
                    pair->mPlay = PlayTake(pair);
                    ChunksReset(pair->mChunks[0], stream->mFormat);
                    if (pair->mFormat == kStreamVorbisPair) pair->mPlay->mOgg = stream->mPlay->mOgg;
                }
                break;
        }
    }
    if (worked) {
        switch (stream->mFormat) {
            case kStreamAdpcm:
                strncpy(kind, "", 4);
                break;
            case kStreamPcm:
                strncpy(kind, "PCM", 4);
                break;
            case kStreamVorbis:
                strncpy(kind, "G", 4);
                for (i = 0; i < kChunks; i++) stream->mChunks[i]->mSide = 0;
                if (pair != NULL) {
                    for (i = 0; i < kChunks; i++) pair->mChunks[i]->mSide = 1;
                }
                break;
        }
        switch (stream->mSource) {
            case kStreamFromDisk:
                stream->mFile->mFlags |= kFileOnDisk;
                switch (stream->mFormat) {
                    case kStreamAdpcm:
                    case kStreamPcm:
                        if (pair != NULL) {
                            sprintf(stream->mFile->mPath, "%s%04dL%s", "audio/stream/", stream->mNumber, kind);
                            sprintf(pair->mFile->mPath, "%s%04dR%s", "audio/stream/", pair->mNumber, kind);
                            pair->mFile->mFlags |= kFileOnDisk;
                        } else if (sound->mFlags & 0x100) {
                            sprintf(stream->mFile->mPath, "%s%04dL%s", "audio/stream/", stream->mNumber, kind);
                        } else {
                            sprintf(stream->mFile->mPath, "%s%04d%s", "audio/stream/", stream->mNumber, kind);
                        }
                        break;
                    case kStreamVorbis:
                        sprintf(stream->mFile->mPath, "%s%04d%s", "audio/stream/", stream->mNumber, kind);
                        if (pair != NULL) pair->mFile->mPath[0] = 0;
                        break;
                }
                break;
            case kStreamFromGame:
                stream->mFile->mPath[0] = 0;
                if (pair != NULL) pair->mFile->mPath[0] = 0;
                break;
        }
    }
    if (worked) {
        StreamSetState(stream, kStreamPrepared);
        if (pair != NULL) StreamSetState(pair, kStreamPrepared);
    }
    return worked;
}

static void MessageStart(StreamMessage* message, SoundStream* stream, void* of, s32 kind) {
    if (!(stream->mFlags & kStreamStop) || kind == kStop) {
        StreamMessageSet(message, stream, of, kind);
        OSSendMessage(&gStreamQueue, message, 1);
    }
}

static s32 StreamOpen(Sound* sound, SoundStream* stream) {
    s32 worked = 1;
    SoundStream* pair = stream->mPair;
    s32 entry;

    switch (stream->mSource) {
        case kStreamFromDisk:
            entry = fn_8004F270(stream->mFile->mPath, 1);
            if (entry != -1 && DVDFastOpen(entry, &stream->mFile->mInfo)) {
                if (pair != NULL && pair->mFile->mPath[0] != 0) {
                    entry = fn_8004F270(pair->mFile->mPath, 1);
                    if (entry == -1 || !DVDFastOpen(entry, &pair->mFile->mInfo)) {
                        worked = 0;
                        DVDClose(&stream->mFile->mInfo);
                    }
                }
            } else {
                worked = 0;
            }
            break;
        case kStreamFromGame:
            break;
    }
    if (worked == 1) {
        switch (stream->mFormat) {
            case kStreamVorbisPair:
                break;
            case kStreamAdpcm:
                StreamSetState(stream, kStreamOpened);
                MessageStart(&stream->mStartMessage, stream, NULL, kStartAdpcm);
                if (pair != NULL) {
                    StreamSetState(pair, kStreamOpened);
                    MessageStart(&pair->mStartMessage, pair, NULL, kStartAdpcm);
                }
                break;
            case kStreamPcm:
                StreamSetState(stream, kStreamOpened);
                MessageStart(&stream->mStartMessage, stream, NULL, kStartPcm);
                if (pair != NULL) {
                    StreamSetState(pair, kStreamOpened);
                    MessageStart(&pair->mStartMessage, pair, NULL, kStartPcm);
                }
                break;
            case kStreamVorbis:
                StreamSetState(stream, kStreamOpened);
                MessageStart(&stream->mStartMessage, stream, NULL, kStartVorbis);
                if (pair != NULL) {
                    StreamSetState(pair, kStreamOpened);
                    MessageStart(&pair->mStartMessage, pair, NULL, kStartVorbis);
                }
                break;
        }
    }
    return worked;
}

u32 StreamStart(Sound* sound, s32 source, s32 format, s32* channels, u32 flags) {
    s32 count;
    SoundStream* stream;
    u32 result = 0;
    s32 worked;
    SoundStream* pair;

    if (source == kStreamFromGame || format == kStreamVorbis) {
        count = 2;
    } else {
        count = ChannelsOf(format, sound->mNumber);
        if (sound->mFlags & 0x100) {
            if (count == 1) {
                sound->mFlags &= ~0x100;
            } else {
                count = 1;
            }
        }
    }
    stream = StreamTake(count);
    if (stream != NULL) {
        pair = stream->mPair;
        worked = 0;
        stream->mNumber = sound->mNumber;
        stream->mPercent = sound->mPercent;
        stream->mFlags |= flags;
        stream->mSource = source;
        stream->mFormat = format;
        if (pair != NULL) {
            pair->mNumber = sound->mNumber;
            pair->mPercent = sound->mPercent;
            pair->mFlags |= flags;
            pair->mSource = source;
            pair->mFormat = format;
            if (format == kStreamVorbis) {
                pair->mFlags |= kStreamHalf;
                pair->mFormat = kStreamVorbisPair;
                pair->mSource = kStreamFromPair;
            }
        }
        if (StreamPrepare(stream, sound) && StreamOpen(sound, stream)) {
            result = stream->mId;
            worked = 1;
        }
        if (!worked) {
            StreamEnd(stream);
            if (pair != NULL) StreamEnd(pair);
        }
    }
    if (channels != NULL) *channels = count;
    return result;
}

void StreamsLink(u32 a, u32 b) {
    SoundStream* first = SoundStreamFind(a);
    SoundStream* second = SoundStreamFind(b);
    s32 enabled;
    if (first != NULL && second != NULL) {
        enabled = OSDisableInterrupts();
        first->mLinked = second;
        first->mFlags &= ~kStreamUnlinked;
        if (first->mPair != NULL) {
            first->mPair->mLinked = second;
            first->mPair->mFlags &= ~kStreamUnlinked;
        }
        second->mLinked = first;
        second->mFlags &= ~kStreamUnlinked;
        if (second->mPair != NULL) {
            second->mPair->mLinked = first;
            second->mPair->mFlags &= ~kStreamUnlinked;
        }
        OSRestoreInterrupts(enabled);
    }
}

static void VoiceStart(SoundStream* stream, AXAddress* address, AXAdpcm* adpcm) {
    s32 enabled = OSDisableInterrupts();
    u32 rate;
    s32 in3D;
    s32 level;
    stream->mVoice.mVoice = AXAcquireVoice(20, fn_8004F594, &stream->mVoice);
    if (stream->mVoice.mVoice != NULL) {
        rate = 32000;
        in3D = stream->mFlags & kStreamIn3D ? 1 : 0;
        AXSetVoiceType(stream->mVoice.mVoice, 1);
        AXSetVoiceAddress(stream->mVoice.mVoice, address);
        AXSetVoiceSrcType(stream->mVoice.mVoice, 0);
        if (adpcm != NULL) {
            AXSetVoiceAdpcm(stream->mVoice.mVoice, adpcm);
            rate = stream->mHead->mRate;
        } else if (stream->mFormat == kStreamVorbis || stream->mFormat == kStreamVorbisPair) {
            rate = OggGetFormat(stream->mPlay->mOgg->mFile, NULL);
            in3D = 0;
        }
        if (stream->mPair != NULL && fn_8004F028() != 4) in3D = 0;
        fn_8004F5D8(&stream->mVoice, rate, in3D);
        if (stream->mChannel == 1) {
            stream->mVoice.m3D.mAngleX = 4.712389f;
            stream->mVoice.m3D.mPan = 1;
            stream->mVoice.m3D.mSpan = 127;
            stream->mVoice.mPanning.mPan = 1;
            stream->mVoice.mPanning.mSpan = 127;
            MIXSetPan(stream->mVoice.mVoice, 1);
            MIXSetSPan(stream->mVoice.mVoice, 127);
        } else if (stream->mChannel == 2) {
            stream->mVoice.m3D.mAngleX = 1.5707964f;
            stream->mVoice.m3D.mPan = 126;
            stream->mVoice.m3D.mSpan = 127;
            stream->mVoice.mPanning.mPan = 126;
            stream->mVoice.mPanning.mSpan = 127;
            MIXSetPan(stream->mVoice.mVoice, 126);
            MIXSetSPan(stream->mVoice.mVoice, 127);
        }
        stream->mVoice.mFade.mValue = -960;
        level = StreamLevel(stream->mPercent);
        fn_800505A4(&stream->mVoice, level, 5, 0);
    }
    OSRestoreInterrupts(enabled);
}

static void AdpcmStart(SoundStream* stream) {
    AXAdpcm adpcm;
    AXAddress address;
    u32 current, loop, end;
    current = stream->mPlaying->mFirst + 2;
    end = stream->mPlaying->mLast;
    loop = stream->mPlaying->mNext->mFirst + 2;

    address.mLoops = 1;
    address.mFormat = kAxAdpcm;
    address.mLoopHigh = loop >> 16;
    address.mLoopLow = loop;
    address.mEndHigh = end >> 16;
    address.mEndLow = end;
    address.mCurrentHigh = current >> 16;
    address.mCurrentLow = current;
    memcpy(adpcm.mCoefficients, stream->mHead->mCoefficients, sizeof(adpcm.mCoefficients));
    adpcm.mGain = stream->mHead->mGain;
    adpcm.mPredictor = stream->mHead->mPredictor;
    adpcm.mLast1 = stream->mHead->mLast1;
    adpcm.mLast2 = stream->mHead->mLast2;
    VoiceStart(stream, &address, &adpcm);
}

static void PcmStart(SoundStream* stream) {
    AXAddress address;
    u32 current, loop, end;
    current = stream->mPlaying->mFirst;
    end = stream->mPlaying->mLast;
    loop = stream->mPlaying->mNext->mFirst;

    address.mLoops = 1;
    address.mFormat = kAxPcm16;
    address.mLoopHigh = loop >> 16;
    address.mLoopLow = loop;
    address.mEndHigh = end >> 16;
    address.mEndLow = end;
    address.mCurrentHigh = current >> 16;
    address.mCurrentLow = current;
    VoiceStart(stream, &address, NULL);
}

SoundStream* SoundStreamFind(u32 id) {
    SoundStream* result = NULL;
    SoundStream* stream;
    s32 i;
    if (id != 0) {
        stream = sStreams;
        for (i = 0; i < kStreams; i++, stream++) {
            if (stream->mId == id && stream->mState != kStreamFree) {
                result = stream;
                break;
            }
        }
    }
    return result;
}

void StreamStopById(u32 id) {
    SoundStream* stream = SoundStreamFind(id);
    if (stream != NULL) {
        if (stream->mPair != NULL) SoundStreamStop(stream->mPair, 1);
        SoundStreamStop(stream, 1);
    }
}

void StreamGoOn(u32 id) {
    SoundStream* stream = SoundStreamFind(id);
    SoundStream* pair;
    s32 enabled;
    if (stream != NULL) {
        pair = stream->mPair;
        enabled = OSDisableInterrupts();
        if (stream->mFlags & kStreamWait) {
            stream->mFlags &= ~kStreamWait;
            if (pair != NULL && (pair->mFlags & kStreamWait)) pair->mFlags &= ~kStreamWait;
            if (stream->mFlags & kStreamLinked) {
                if (stream->mLinked->mFlags & kStreamWait) stream->mLinked->mFlags &= ~kStreamWait;
                if (stream->mLinked->mPair != NULL && (stream->mLinked->mPair->mFlags & kStreamWait)) {
                    stream->mLinked->mPair->mFlags &= ~kStreamWait;
                }
            }
        }
        OSRestoreInterrupts(enabled);
    }
}

/* Asks for the sound of the chunks from one to another. */
static void ChunksFill(SoundStream* stream, StreamChunk* chunk, StreamChunk* end, u32 goesOn) {
    do {
        ChunkSetFlags(chunk, 0, kChunkReady);
        if (goesOn) chunk->mOffset = chunk->mPrevious->mOffset + kChunkSize;
        chunk->mLoopEnd = 0;
        chunk->mLoopStart = 0;
        if (stream->mFormat == kStreamAdpcm && stream->mHead->mLoops == 1) {
            if (chunk->mOffset >= stream->mFile->mLoopEnd) {
                u32 offset;
                goesOn = 1;
                chunk->mOffset = stream->mFile->mLoopStart;
                offset = chunk->mOffset * 2;
                chunk->mLoopStart = stream->mHead->mLoopStart - offset + chunk->mFirst;
            } else if (chunk->mOffset + kChunkSize >= stream->mFile->mLoopEnd) {
                u32 offset = chunk->mOffset * 2;
                chunk->mLoopEnd = stream->mHead->mLoopEnd - offset + chunk->mFirst;
            }
        }
        MessageStart(&chunk->mMessage, stream, chunk, kWantSound);
        chunk = chunk->mNext;
    } while (end != chunk);
}

static void ChunksFillFirst(SoundStream* stream) {
    StreamChunk* first;
    StreamChunk* chunk;
    u32 offset = 0;
    StreamSetState(stream, kStreamFills);
    first = stream->mChunks[0];
    chunk = first;
    do {
        chunk->mOffset = offset;
        offset += kChunkSize;
        chunk = chunk->mNext;
    } while (chunk != first);
    stream->mPlaying = first;
    ChunksFill(stream, first, chunk, 0);
}

static void ChunkCopied(u32 request) {
    StreamChunk* chunk = (StreamChunk*)((ARQRequest*)request)->mOwner;
    ChunkSetFlags(chunk, kChunkReady | kChunkHeld, kChunkCopies);
    MessageStart(&chunk->mMessage, chunk->mStream, chunk, kCopied);
}

static void ChunkCopy(StreamChunk* chunk) {
    ChunkSetFlags(chunk, kChunkCopies, 0);
    DCFlushRange(chunk->mData, kChunkSize);
    ARQPostRequest(&chunk->mCopy, (u32)chunk, kArToSoundMemory, kArqLow, (u32)chunk->mData, chunk->mMemory, kChunkSize,
                   (ARQCallback)ChunkCopied);
}

static void* VoiceThread(void* argument) {
    StreamMessage* message;
    SoundStream* stream;
    StreamChunk* chunk;
    u32 length;
    u32 end;

    while (OSReceiveMessage(&gStreamVoiceQueue, (void**)&message, 1)) {
        stream = message->mStream;
        if (stream->mState == kStreamStopped) {
            message->mWaiting = 0;
            continue;
        }
        switch ((u32)message->mKind) {
            case kAdpcmStarts:
                message->mWaiting = 0;
                if (!(stream->mFlags & kStreamStop)) {
                    StreamSetState(stream, kStreamStarts);
                    if (stream->mHead->mLoops == 1) {
                        stream->mFile->mLoopStart = stream->mHead->mLoopStart / 2 & ~31;
                        stream->mFile->mLoopEnd = (stream->mHead->mLoopEnd + 1) / 2;
                    }
                    ChunksFillFirst(stream);
                    AdpcmStart(stream);
                }
                break;
            case kPcmStarts:
                message->mWaiting = 0;
                if (!(stream->mFlags & kStreamStop)) {
                    StreamSetState(stream, kStreamStarts);
                    ChunksFillFirst(stream);
                    PcmStart(stream);
                }
                break;
            case kVorbisStarts:
                message->mWaiting = 0;
                if (!(stream->mFlags & kStreamStop)) {
                    StreamSetState(stream, kStreamStarts);
                    ChunksFillFirst(stream);
                    PcmStart(stream);
                }
                break;
            case kHere:
                chunk = message->mOf;
                length = 0;
                message->mWaiting = 0;
                if (!(stream->mFlags & kStreamStop)) {
                    switch (stream->mFormat) {
                        case kStreamAdpcm:
                            length = stream->mFile->mLength;
                            chunk->mPredictor = *chunk->mData;
                            break;
                        case kStreamPcm:
                            length = stream->mFile->mLength;
                            break;
                        case kStreamVorbis:
                        case kStreamVorbisPair:
                            length = stream->mPlay->mOgg->mLength;
                            break;
                    }
                    if (length != 0 && length <= chunk->mOffset + kChunkSize) {
                        { u32 o = length - chunk->mOffset; end = chunk->mMemory + o; }
                        switch (stream->mFormat) {
                            case kStreamAdpcm:
                                chunk->mEnd = end * 2;
                                break;
                            case kStreamPcm:
                            case kStreamVorbis:
                            case kStreamVorbisPair:
                                chunk->mEnd = end / 2;
                                break;
                        }
                    }
                    ChunkCopy(chunk);
                }
                break;
            case kSoundUsed:
            case kDecodedUsed:
                chunk = message->mOf;
                message->mWaiting = 0;
                if (!(stream->mFlags & kStreamStop)) ChunkSetFlags(chunk, 0, kChunkHeld);
                break;
            case kStop:
                StreamSetState(stream, kStreamStops);
                message->mWaiting = 0;
                MessageStart(message, stream, NULL, kStop);
                break;
            case kStopped:
                message->mWaiting = 0;
                StreamSetState(stream, kStreamStopped);
                break;
            case kCancelled:
                message->mWaiting = 0;
                break;
        }
    }
    return NULL;
}

static s32 ChunksReady(SoundStream* stream) {
    StreamChunk* chunk = stream->mPlaying;
    StreamChunk* first = chunk;
    s32 count = 0;
    do {
        if (chunk->mFlags & kChunkReady) count++;
        chunk = chunk->mNext;
    } while (chunk != first);
    return count;
}

void StreamsUpdate(void) {
    SoundStream* stream = sStreams;
    s32 i;
    s32 enabled;
    for (i = 0; i < kStreams; i++, stream++) {
        switch (stream->mState) {
            case kStreamFree:
            case kStreamTaken:
            case kStreamPrepared:
            case kStreamOpened:
            case kStreamStarts:
                break;
            case kStreamFills:
                if (ChunksReady(stream) != kChunks) break;
                if (stream->mPair != NULL) {
                    if (stream->mPair->mState == kStreamFull) {
                        StreamSetState(stream->mPair, kStreamBothFull);
                        StreamSetState(stream, kStreamBothFull);
                    } else {
                        StreamSetState(stream, kStreamFull);
                        break;
                    }
                } else {
                    StreamSetState(stream, kStreamBothFull);
                }
                /* fall through */
            case kStreamBothFull:
                if (stream->mFlags & kStreamUnlinked) break;
                if (stream->mFlags & kStreamLinked) {
                    if (stream->mLinked->mState != kStreamBothFull) break;
                    StreamSetState(stream, kStreamReady);
                    if (stream->mPair != NULL) StreamSetState(stream->mPair, kStreamReady);
                    StreamSetState(stream->mLinked, kStreamReady);
                    if (stream->mLinked->mPair != NULL) StreamSetState(stream->mLinked->mPair, kStreamReady);
                } else {
                    StreamSetState(stream, kStreamReady);
                    if (stream->mPair != NULL) StreamSetState(stream->mPair, kStreamReady);
                }
                /* fall through */
            case kStreamReady:
                if (stream->mFlags & kStreamWait) {
                    stream->mFlags |= kStreamWaits;
                    break;
                }
                enabled = OSDisableInterrupts();
                stream->mFlags &= ~kStreamWaits;
                if (stream->mVoice.mVoice != NULL) {
                    StreamSetState(stream, kStreamPlays);
                    fn_8004EAC8(&stream->mVoice, kVoiceStart);
                }
                if (stream->mPair != NULL && stream->mPair->mVoice.mVoice != NULL) {
                    StreamSetState(stream->mPair, kStreamPlays);
                    fn_8004EAC8(&stream->mPair->mVoice, kVoiceStart);
                }
                if (stream->mFlags & kStreamLinked) {
                    if (stream->mLinked->mVoice.mVoice != NULL) {
                        StreamSetState(stream->mLinked, kStreamPlays);
                        fn_8004EAC8(&stream->mLinked->mVoice, kVoiceStart);
                    }
                    if (stream->mLinked->mPair != NULL && stream->mLinked->mPair->mVoice.mVoice != NULL) {
                        StreamSetState(stream->mLinked->mPair, kStreamPlays);
                        fn_8004EAC8(&stream->mLinked->mPair->mVoice, kVoiceStart);
                    }
                }
                OSRestoreInterrupts(enabled);
                break;
            case kStreamStopped:
                if ((stream->mFlags & kStreamVoiceEnded) || stream->mVoice.mVoice == NULL) StreamEnd(stream);
                break;
        }
    }
}

static s32 ChunkIsLast(SoundStream* stream, StreamChunk* chunk, u32 place);

/* Follows the voices: the end of a chunk is where the voice jumps to the next one, if that is ready. */
void StreamsFrame(void) {
    s32 i;
    SoundStream* stream = sStreams;
    for (i = 0; i < kStreams; i++, stream++) {
        switch ((s32)stream->mState) {
            case kStreamFree:
                break;
            case kStreamPlays:
                if (stream->mVoice.mVoice == NULL && !(stream->mFlags & kStreamStop)) SoundStreamStop(stream, 2);
                if (stream->mVoice.mVoice != NULL && !(stream->mFlags & kStreamStop)) {
                    StreamChunk* chunk = stream->mPlaying;
                    StreamChunk* before = chunk;
                    StreamChunk* next;
                    s32 isOver = 0;
                    u32 loop;
                    u32 end;
                    if (!(chunk->mFlags & kChunkRepeats)) {
                        u32 place = *(u32*)&stream->mVoice.mVoice->mParams.mAddress.mCurrentHigh;
                        isOver = ChunkIsLast(stream, chunk, place);
                        while (place > chunk->mLast || place < chunk->mFirst) {
                            chunk = chunk->mNext;
                            if (ChunkIsLast(stream, chunk, place)) isOver = 1;
                        }
                        chunk->mPlace = place;
                    }
                    next = chunk->mNext;
                    if (!(next->mFlags & kChunkReady) && !(chunk->mFlags & kChunkSilent)) {
                        fn_800505A4(&stream->mVoice, -960, 3, 1);
                        chunk->mFlags |= kChunkSilent;
                    } else if ((next->mFlags & kChunkReady) && (chunk->mFlags & kChunkSilent)) {
                        fn_800505A4(&stream->mVoice, 0, 30, 1);
                        chunk->mFlags &= ~kChunkSilent;
                    }
                    if (isOver) {
                        SoundStreamStop(stream, 3);
                    } else if ((chunk != before && !(before->mFlags & kChunkHeld)) || (chunk->mFlags & kChunkRepeats)) {
                        next = chunk->mNext;
                        loop = next->mFirst;
                        end = chunk->mLast;
                        if (!(chunk->mFlags & kChunkReady)) {
                            if (!(chunk->mFlags & kChunkRepeats)) {
                                chunk->mFlags |= kChunkRepeats;
                                stream->mPlaying = chunk;
                                AXSetVoiceLoopAddress(stream->mVoice.mVoice, chunk->mFirst);
                                AXSetVoiceEndAddress(stream->mVoice.mVoice, end);
                                ChunksFill(stream, before, chunk, 1);
                            }
                        } else if (chunk->mFlags & kChunkRepeats) {
                            chunk->mFlags &= ~kChunkRepeats;
                            AXSetVoiceLoopAddress(stream->mVoice.mVoice, loop);
                        } else {
                            if (stream->mFormat == kStreamAdpcm) {
                                AXAdpcmLoop start;
                                if (chunk->mLoopEnd != 0) {
                                    start.mPredictor = chunk->mStream->mHead->mLoopPredictor;
                                    start.mLast1 = chunk->mStream->mHead->mLoopLast1;
                                    start.mLast2 = chunk->mStream->mHead->mLoopLast2;
                                    end = chunk->mLoopEnd;
                                } else {
                                    start.mPredictor = next->mPredictor;
                                    start.mLast1 = 0;
                                    start.mLast2 = 0;
                                }
                                if (next->mLoopStart != 0) {
                                    loop = next->mLoopStart;
                                } else {
                                    loop += 2;
                                }
                                AXSetVoiceAdpcmLoop(stream->mVoice.mVoice, &start);
                            }
                            stream->mPlaying = chunk;
                            AXSetVoiceLoopAddress(stream->mVoice.mVoice, loop);
                            AXSetVoiceEndAddress(stream->mVoice.mVoice, end);
                            ChunksFill(stream, before, chunk, 1);
                        }
                    }
                }
                break;
            case kStreamStops:
            case kStreamStopped:
                if (!(stream->mFlags & kStreamVoiceEnded)) {
                    if (stream->mFlags & kStreamVoiceEnds) {
                        fn_80050734(&stream->mVoice);
                        stream->mFlags &= ~kStreamVoiceEnds;
                        stream->mFlags |= kStreamVoiceEnded;
                    } else {
                        stream->mFlags |= kStreamVoiceEnds;
                    }
                }
                break;
        }
    }
}

static s32 ChunkIsLast(SoundStream* stream, StreamChunk* chunk, u32 place) {
    s32 result = 0;
    if (stream->mFile->mLoopEnd == 0 || (stream->mFlags & kStreamNoLoop)) {
        if (chunk->mEnd != 0 && place > chunk->mEnd) result = 1;
    }
    return result;
}

s32 SoundStreamsCount(void) {
    SoundStream* stream = sStreams;
    s32 count = 0;
    s32 i;
    for (i = 0; i < kStreams; i++, stream++) {
        if (stream->mState != kStreamFree) count++;
    }
    return count;
}

/* Starts to read into every empty buffer whose turn it is. */
static void FileRead(StreamFile* file) {
    s32 goesOn;
    s32 size;
    s32 i;
    s32 side;
    s32 enabled;
    StreamRequest* request;
    s32 from;

    if (file->mBusy) return;
    for (i = 0; i < file->mBufferCount; i++) {
        side = file->mNext;
        enabled = OSDisableInterrupts();
        file->mNext++;
        if (file->mNext == file->mBufferCount) file->mNext = 0;
        if (file->mStates[side] == kBufferEmpty) {
            from = file->mFrom[side] + file->mHeadSize;
            goesOn = !(file->mFlags & kFileOver);
            size = file->mBufferSize;
            file->mStates[side] = kBufferReads;
            if (file->mTo[side] >= file->mLength && goesOn) {
                memset(file->mBuffers[side], 0, file->mBufferSize);
                size = (file->mLength - file->mFrom[side] + 31) & ~31;
                if (file->mLoopEnd == 0 || (file->mStream->mFlags & kStreamNoLoop) || file->mTo[side] < file->mLoopEnd) {
                    file->mFlags |= kFileOver;
                }
            }
            OSRestoreInterrupts(enabled);
            if (goesOn) {
                switch (file->mStream->mSource) {
                    case kStreamFromDisk:
                        switch (side) {
                            case 0:
                                file->mBusy = 1;
                                while (!DVDReadAsyncPrio(&file->mInfo, file->mBuffers[side], size, from, FirstBufferRead, 2)) {}
                                break;
                            case 1:
                                file->mBusy = 1;
                                while (!DVDReadAsyncPrio(&file->mInfo, file->mBuffers[side], size, from, SecondBufferRead, 2)) {}
                                break;
                        }
                        break;
                    case kStreamFromGame:
                        request = &file->mSource->mRequests[side];
                        enabled = OSDisableInterrupts();
                        request->mBusy = 1;
                        request->mTo = file->mBuffers[side];
                        request->mSize = size;
                        request->mSide = side;
                        request->mFilled = 0;
                        request->mAt = from;
                        request->mFile = file;
                        request->mLast = 0;
                        request->mState = 1;
                        OSRestoreInterrupts(enabled);
                        OSSendMessage(file->mSource->mQueue, request, 1);
                        break;
                }
            } else {
                switch (file->mStream->mSource) {
                    case kStreamFromDisk: {
                        s32 held = OSDisableInterrupts();
                        memset(file->mBuffers[side], 0, file->mBufferSize);
                        file->mBusy = 1;
                        BufferRead(file->mBufferSize, &file->mInfo, side);
                        OSRestoreInterrupts(held);
                        break;
                    }
                    case kStreamFromGame:
                        BufferFilled(file, side);
                        break;
                }
            }
            if (file->mBusy == 1) break;
        } else {
            OSRestoreInterrupts(enabled);
        }
    }
}

/* Where a part of the file is in the buffers, and how much of it is in the same one. */
static s32 FileFind(StreamFile* file, u32 from, u32 size, u8** data, u32* count) {
    s32 result = 0;
    u32 end = from + size;
    s32 i, enabled;
    u8* at = NULL;
    u32 found = 0;
    for (i = 0; i < file->mBufferCount; i++) {
        if (file->mFrom[i] <= from && file->mTo[i] > from) {
            enabled = OSDisableInterrupts();
            switch (file->mStates[i]) {
                case kBufferFull:
                    at = file->mBuffers[i] + (from - file->mFrom[i]);
                    if (from > file->mLength) {
                        found = 0;
                    } else {
                        found = (file->mTo[i] < end ? file->mTo[i] : end) - from;
                    }
                    result = kBufferFull;
                    break;
                case kBufferEmpty:
                case kBufferReads:
                    result = file->mStates[i];      /* the game reads it, then answers 0 all the same */
                    result = 0;
                    break;
            }
            OSRestoreInterrupts(enabled);
            break;
        }
    }
    if (data != NULL) *data = at;
    if (count != NULL) *count = found;
    return result;
}

/* A part of the file is not needed any more; its buffer is read again when that was its last one. */
static void FileUsed(StreamFile* file, u32 from, u32 size) {
    u32* used;
    s32 i;
    u32 end = from + size;
    s32 before;
    s32 enabled;
    u32 next;
    for (i = 0; i < file->mBufferCount; i++) {
        if (file->mLoopEnd != 0 && !(file->mStream->mFlags & kStreamNoLoop) && end >= file->mLoopEnd && file->mTo[i] >= file->mLoopEnd &&
            file->mFrom[i] <= file->mLoopEnd) {
            end = file->mTo[i];
        }
        if (file->mTo[i] == end) {
            before = i == 0 ? file->mBufferCount - 1 : i - 1;
            used = (u32*)file + i;          /* 0x90 further on is mUsedTo[i] */
            enabled = OSDisableInterrupts();
            if (file->mLoopEnd != 0 && !(file->mStream->mFlags & kStreamNoLoop) && file->mTo[before] >= file->mLoopEnd) {
                next = file->mLoopStart;
            } else {
                next = file->mFrom[before] + kFileBuffer;
            }
            file->mFrom[i] = next;
            file->mTo[i] = next + kFileBuffer;
            used[0x90 / 4] = next;
            file->mStates[i] = kBufferEmpty;
            OSRestoreInterrupts(enabled);
            break;
        }
        if (file->mFrom[i] <= from && file->mTo[i] >= end) {
            file->mUsedTo[i] = end;
            break;
        }
    }
}

static void* FileThread(void* argument) {
    StreamMessage* message;
    StreamMessage* asked;
    s32 done;

    while (OSReceiveMessage(&gStreamFileQueue, (void**)&message, 1)) {
        StreamFile* file;
        s32 i;
        if (message != (StreamMessage*)kNone) {
            SoundStream* stream = message->mStream;
            StreamFile* file = stream->mFile;
            if (!(file->mFlags & kFileStops)) {
                switch ((u32)message->mKind) {
                    case kStartPcm:
                        FileStart(file, 0, stream->mSource);
                        message->mKind = kPcmStarts;
                        OSSendMessage(&gStreamQueue, message, 1);
                        break;
                    case kStartVorbis:
                        FileStart(file, 0, stream->mSource);
                        if (stream->mSource == kStreamFromPair) {
                            file->mStates[0] = kBufferNone;
                            file->mStates[1] = kBufferNone;
                        }
                        OSSendMessage(&gOggQueue, message, 1);
                        break;
                    case kStartAdpcm: {
                        s32 enabled;
                        FileStart(file, sizeof(AdpcmHead), stream->mSource);
                        enabled = OSDisableInterrupts();
                        file->mFlags &= ~kFileOnDisk;
                        file->mFlags |= kFileReadsHead;
                        file->mBusy = 1;
                        OSRestoreInterrupts(enabled);
                        while (!DVDReadAsyncPrio(&file->mInfo, stream->mHead, sizeof(AdpcmHead), 0, HeadRead, 2)) {}
                    }
                        /* fall through */
                    case kWantSound:
                    case kWantBytes:
                        if (file->mMessages[file->mWrite] == NULL) {
                            file->mMessages[file->mWrite] = message;
                            file->mWrite = (file->mWrite + 1) & 7;
                        }
                        break;
                    case kCopied: {
                        StreamChunk* chunk = message->mOf;
                        FileUsed(file, chunk->mOffset, kChunkSize);
                        message->mKind = kSoundUsed;
                        OSSendMessage(&gStreamQueue, message, 1);
                        break;
                    }
                    case kBytesUsed: {
                        OggPlay* play = message->mOf;
                        FileUsed(file, play->mUsedAt, play->mCount);
                        message->mKind = kSoundUsed;
                        OSSendMessage(&gOggBytesQueue, message, 1);
                        break;
                    }
                    case kStop: {
                        s32 enabled = OSDisableInterrupts();
                        file->mFlags |= kFileOver;
                        file->mFlags |= kFileStops;
                        OSRestoreInterrupts(enabled);
                        if (stream->mSource == kStreamFromGame) SourceStop(file);
                        file->mStop = message;
                        break;
                    }
                }
            }
        }
        for (file = sFiles, i = 0; i < kStreams; i++, file++) {
            if (file->mUsed && !(file->mFlags & kFileStopped)) {
                if (file->mFlags & kFileStops) {
                    if (!file->mBusy) {
                        while ((asked = file->mMessages[file->mRead]) != NULL) {
                            if (asked->mKind == kWantBytes) {
                                asked->mKind = kCancelled;
                                OSSendMessage(&gOggBytesQueue, asked, 1);
                            } else {
                                asked->mKind = kCancelled;
                                OSSendMessage(&gStreamQueue, asked, 1);
                            }
                            file->mMessages[file->mRead] = NULL;
                            file->mRead = (file->mRead + 1) & 7;
                        }
                        file->mFlags |= kFileStopped;
                        file->mStop->mKind = kStopped;
                        OSSendMessage(&gStreamQueue, file->mStop, 1);
                        file->mStop = NULL;
                    }
                } else {
                    FileRead(file);
                    while ((asked = file->mMessages[file->mRead]) != NULL) {
                        done = 0;
                        switch (asked->mKind) {
                            case kWantSound: {
                                u8* data = NULL;
                                u32 count;
                                StreamChunk* chunk = asked->mOf;
                                switch (FileFind(file, chunk->mOffset, kChunkSize, &data, &count)) {
                                    case kBufferFull:
                                        chunk->mData = data;
                                        asked->mKind = kHere;
                                        OSSendMessage(&gStreamQueue, asked, 1);
                                        done = 1;
                                        break;
                                    case 0:
                                    case kBufferEmpty:
                                    case kBufferReads:
                                        break;
                                }
                                break;
                            }
                            case kWantBytes: {
                                u8* data = NULL;
                                u32 count;
                                OggPlay* play = asked->mOf;
                                switch (FileFind(file, play->mAt, play->mWanted, &data, &count)) {
                                    case kBufferFull:
                                        play->mBytes = data;
                                        play->mCount = count;
                                        asked->mKind = kHere;
                                        OSSendMessage(&gOggBytesQueue, asked, 1);
                                        done = 1;
                                        break;
                                    case 0:
                                    case kBufferEmpty:
                                    case kBufferReads:
                                        break;
                                }
                                break;
                            }
                            case kStartAdpcm:
                                if (file->mFlags & kFileHasHead) {
                                    asked->mKind = kAdpcmStarts;
                                    OSSendMessage(&gStreamQueue, asked, 1);
                                    done = 1;
                                }
                                break;
                            case kHere:
                                break;
                        }
                        if (!done) break;
                        file->mMessages[file->mRead] = NULL;
                        file->mRead = (file->mRead + 1) & 7;
                    }
                }
            }
        }
    }
    return NULL;
}

s32 StreamGetPlace(u32 id) {
    SoundStream* stream = SoundStreamFind(id);
    StreamChunk* chunk;
    s32 result = -3;
    s32 enabled = OSDisableInterrupts();
    s32 at;
    u32 place;
    if (stream != NULL) {
        chunk = stream->mPlaying;
        if (chunk != NULL) {
            place = chunk->mPlace;
            switch (stream->mFormat) {
                case kStreamAdpcm:
                    at = place / 2 - chunk->mMemory;
                    break;
                case kStreamPcm:
                case kStreamVorbis:
                case kStreamVorbisPair:
                    at = place * 2 - chunk->mMemory;
                    break;
            }
            result = chunk->mOffset + at;
        } else {
            result = -4;
        }
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 StreamWaits(u32 id) {
    SoundStream* stream = SoundStreamFind(id);
    s32 result = -2;
    if (stream != NULL) {
        if (stream->mFlags & kStreamWaits) {
            result = 1;
        } else {
            result = 0;
        }
    }
    return result;
}

s32 StreamGetFormat(u32 id) {
    s32 result = 0;
    SoundStream* stream = SoundStreamFind(id);
    if (stream != NULL) result = stream->mFormat;
    return result;
}

void StreamSetFlags(u32 id, u32 set, u32 clear) {
    SoundStream* stream = SoundStreamFind(id);
    s32 enabled;
    if (stream != NULL) {
        enabled = OSDisableInterrupts();
        stream->mFlags |= set;
        stream->mFlags &= ~clear;
        if (stream->mPair != NULL) {
            stream->mPair->mFlags |= set;
            stream->mPair->mFlags &= ~clear;
        }
        OSRestoreInterrupts(enabled);
    }
}
