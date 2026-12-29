#include "Lib/SkStuff.h"
#include "Runtime/String.h"
#include "Sound/StreamMemory.h"
#include "Sound/StreamParts.h"

/* sd_ogg.c, the name from its messages: the thread that decodes a Vorbis stream. Only one can play at a time. */

#define FILE_NAME "sd_ogg.c"
#define kGuard 0x12345678
#define kStackSize 0x2000

OSMessageQueue gOggQueue;
static void* sMessages[72];
OSMessageQueue gOggBytesQueue;
static void* sBytesMessages[2];
static OSThread sThread;
static u8 sStack[kStackSize];
static s32 sIsPlaying;

static void OggBegin(OggPlay* play) {
    s32 channels;
    ScratchInit(0x2000);
    if (OggOpen(play, play->mFile) < 0) {
        ScratchEnd();
    } else {
        OggReadComments(play->mFile);
        OggGetFormat(play->mFile, &channels);
        if (channels == 1) StreamPairEnds(play);
    }
}

static void Silence(char* left, char* right, s32 size) {
    memset(left, 0, size);
    if (right != NULL) memset(right, 0, size);
}

/* Decodes some more into both sides, as long as they are not full; then sends itself a message to go on. */
static void OggFill(OggPlay* play, s32 first) {
    OggSide* left = play->mSides[0];
    OggSide* right = play->mSides[1];
    s32 size;
    char* toLeft;
    char* toRight;
    s32 got;

    if (first == 1) {
        left->mState = kSideUsed;
        if (right != NULL) right->mState = kSideUsed;
    }
    switch (left->mState) {
        case kSideEmpty:
            break;
        case kSidePart:
        case kSideUsed:
            if (right != NULL && right->mState != left->mState) break;
            toRight = NULL;
            size = kChunkSize - left->mFilled;
            toLeft = (char*)left->mData + left->mFilled;
            if (right != NULL) toRight = (char*)right->mData + right->mFilled;
            if (play->mOver) {
                Silence(toLeft, toRight, size);
                got = size;
            } else {
                if (toRight != NULL) size *= 2;
                got = OggRead(play->mFile, toLeft, toRight, size, NULL);
                if (toRight != NULL) {
                    got /= 2;
                    size /= 2;
                }
                if (got == 0) {
                    play->mLength = left->mAt + left->mFilled;
                    play->mOver = 1;
                    left->mState = kSideFull;
                    if (right != NULL) right->mState = kSideFull;
                    Silence(toLeft, toRight, size);
                    got = size;
                }
            }
            if (got < 0) {
                left->mState = kSideFailed;
                if (right != NULL) right->mState = kSideFailed;
            } else {
                left->mFilled += got;
                if (right != NULL) right->mFilled += got;
                if (left->mFilled == kChunkSize) {
                    left->mState = kSideFull;
                    if (right != NULL) right->mState = kSideFull;
                } else {
                    left->mState = kSidePart;
                    if (right != NULL) right->mState = kSidePart;
                }
            }
            break;
    }
    if (left->mState == kSidePart && (right == NULL || right->mState == left->mState) && !play->mGoOn.mWaiting) {
        StreamMessageSet(&play->mGoOn, play->mStream, NULL, kDecode);
        OSSendMessage(&gOggQueue, &play->mGoOn, 1);
    }
}

/* Gives a chunk the decoded sound of its side, if that is full. */
static s32 OggLend(StreamChunk* chunk, OggPlay* play) {
    OggSide* side = play->mSides[chunk->mSide];
    s32 result = 0;
    switch (side->mState) {
        case kSideEmpty:
        case kSidePart:
            break;
        case kSideFull:
            side->mState = kSideLent;
            result = 1;
            side->mChunk = chunk;
            chunk->mData = side->mData;
            break;
        case kSideLent:
        case kSideUsed:
            break;
    }
    return result;
}

static void* OggThread(void* argument) {
    OggPlay* play;
    s32 i;
    StreamMessage* message;
    SoundStream* stream;
    StreamPlay* streamPlay;
    StreamChunk* chunk;
    OggSide* side;

    while (OSReceiveMessage(&gOggQueue, (void**)&message, 1)) {
        stream = message->mStream;
        streamPlay = stream->mPlay;
        play = streamPlay->mOgg;
        switch (message->mKind) {
            case kStartVorbis:
                if (stream->mFormat == kStreamVorbis) {
                    OggBegin(play);
                    OggFill(play, 1);
                }
                message->mKind = kVorbisStarts;
                OSSendMessage(&gStreamQueue, message, 1);
                break;
            case kWantSound:
                chunk = message->mOf;
                side = play->mSides[chunk->mSide];
                if (side->mMessages[side->mWrite] == NULL) {
                    side->mMessages[side->mWrite] = message;
                    side->mWrite = (side->mWrite + 1) & 7;
                }
                break;
            case kCopied:
                chunk = message->mOf;
                if (play->mStops == kOggStops) {
                    message->mKind = kCancelled;
                    OSSendMessage(&gStreamQueue, message, 1);
                } else {
                    side = play->mSides[chunk->mSide];
                    side->mAt += side->mFilled;
                    side->mFilled = 0;
                    side->mState = kSideUsed;
                    message->mKind = kDecodedUsed;
                    OSSendMessage(&gStreamQueue, message, 1);
                    OggFill(play, 0);
                }
                break;
            case kDecode:
                message->mWaiting = 0;
                if (!(streamPlay->mFlags & kPlayStops)) OggFill(play, 0);
                break;
            case kStop:
                side = play->mSides[stream->mFormat == kStreamVorbisPair];
                if (side != NULL) {
                    side->mStop = message;
                    play->mStops = kOggStops;
                } else {
                    message->mKind = kStopped;
                    OSSendMessage(&gStreamQueue, message, 1);
                }
                break;
        }
        for (i = 0; i < 2; i++) {
            OggSide* side = play->mSides[i];
            if (side != NULL) {
                StreamMessage* asked;
                s32 done;
                while ((asked = side->mMessages[side->mRead]) != NULL) {
                    done = 0;
                    if (play->mStops == kOggStopped) {
                    } else if (play->mStops == kOggStops) {
                        asked->mKind = kCancelled;
                        OSSendMessage(&gStreamQueue, asked, 1);
                        done = 1;
                    } else {
                        switch (asked->mKind) {
                            case kWantSound:
                                if (OggLend(asked->mOf, play)) {
                                    asked->mKind = kHere;
                                    OSSendMessage(&gStreamQueue, asked, 1);
                                    done = 1;
                                }
                                break;
                        }
                    }
                    if (!done) break;
                    side->mMessages[side->mRead] = NULL;
                    side->mRead = (side->mRead + 1) & 7;
                }
            }
        }
        if (play->mStops == kOggStops) {
            OggSide* left = play->mSides[0];
            OggSide* right = play->mSides[1];
            if (!play->mGoOn.mWaiting && !play->mWant.mWaiting && left->mStop != NULL && (right == NULL || right->mStop != NULL)) {
                if (ScratchIsOpen()) OggClose(play->mFile);
                play->mStops = kOggStopped;
                OSSendMessage(&gStreamFileQueue, left->mStop, 1);
                left->mStop = NULL;
                if (right != NULL) {
                    OSSendMessage(&gStreamFileQueue, right->mStop, 1);
                    right->mStop = NULL;
                }
                break;
            }
        }
    }
    return NULL;
}

static void OggThreadStart(void) {
    OSInitMessageQueue(&gOggQueue, sMessages, 72);
    OSInitMessageQueue(&gOggBytesQueue, sBytesMessages, 2);
    if (OSCreateThread(&sThread, OggThread, NULL, sStack + kStackSize, kStackSize, 11, 1)) {
        OSResumeThread(&sThread);
    }
}

/* What the decoder reads its file with (ov_callbacks): asks the files' thread and waits. */
u32 OggReadBytes(void* to, u32 size, u32 count, void* source) {
    OggPlay* play = source;
    StreamMessage* message = &play->mWant;
    u32 got = 0;

    play->mBytes = NULL;
    play->mCount = 0;
    play->mWanted = size * count;
    StreamMessageSet(message, play->mStream, play, kWantBytes);
    OSSendMessage(&gStreamFileQueue, message, 1);
    OSReceiveMessage(&gOggBytesQueue, (void**)&message, 1);
    play = message->mStream->mPlay->mOgg;
    switch (message->mKind) {
        case kHere:
            got = play->mCount;
            if (got != 0) {
                memcpy(to, play->mBytes, got);
                DCFlushRange(to, got);
                play->mUsedAt = play->mAt;
                play->mAt += got;
            }
            break;
        case kCancelled:
            got = 0;
            break;
    }
    if (got != 0) {
        message->mKind = kBytesUsed;
        OSSendMessage(&gStreamFileQueue, message, 1);
        OSReceiveMessage(&gOggBytesQueue, (void**)&message, 1);
    }
    message->mWaiting = 0;
    return got;
}

int OggCloseBytes(void* source) {
    ScratchEnd();
    return 0;
}

long OggTellBytes(void* source) {
    return -1;
}

static void OggSetPlaying(s32 playing) {
    sIsPlaying = playing;
}

s32 fn_800569E4(void) {
    return sIsPlaying;
}

OggPlay* OggStart(SoundStream* stream) {
    s32 channels = (stream->mPair != NULL) + 1;
    OggPlay* play = SoundAllocClear(1, sizeof(OggPlay), FILE_NAME, 959, 1);

    OggSetPlaying(1);
    if (play != NULL) {
        play->mStream = stream;
        play->mFile = OggNew();
        play->mLength = 0;
        play->mSides[0] = SoundAllocClear(1, sizeof(OggSide), FILE_NAME, 969, 1);
        if (play->mSides[0] != NULL) {
            play->mSides[0]->mAt = 0;
            play->mSides[0]->mFilled = 0;
            play->mSides[0]->mState = kSideEmpty;
            play->mSides[0]->mGuard = kGuard;
        }
        if (channels == 2) {
            play->mSides[1] = SoundAllocClear(1, sizeof(OggSide), FILE_NAME, 984, 1);
            if (play->mSides[1] != NULL) {
                play->mSides[1]->mAt = 0;
                play->mSides[1]->mFilled = 0;
                play->mSides[1]->mState = kSideEmpty;
                play->mSides[1]->mGuard = kGuard;
            }
        } else {
            play->mSides[1] = NULL;
        }
    }
    if (play != NULL) {
        OggThreadStart();
    } else {
        OggSetPlaying(0);
    }
    return play;
}

void OggEnd(OggPlay* play) {
    SoundFree(play->mSides[0], FILE_NAME, 1032);
    play->mSides[0] = NULL;
    if (play->mSides[1] != NULL) {
        SoundFree(play->mSides[1], FILE_NAME, 1037);
        play->mSides[1] = NULL;
    }
    SoundFree(play->mFile, FILE_NAME, 1041);
    play->mFile = NULL;
    SoundFree(play, FILE_NAME, 1044);
    SoundFreeOwned(2);
    OggSetPlaying(0);
}
