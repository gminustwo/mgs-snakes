#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/DataFiles.h"
#include "Game/Scene.h"
#include "Game/SceneTasks.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Game/StreamSound.h"
#include "Game/Unpack.h"
#include "Runtime/String.h"
#include "Sdk/VI.h"
#include "Sound/Playing.h"
#include "Sound/Stream.h"
#include "Sound/Voice.h"

/* Plays a cutscene (Game/Scene.h): takes its frames from the stream, keeps to the time of its sound, and skips frames when it is late. */

enum { kSceneData = 0x28000, kSceneStream = 2 };

/* A block of the stream, if it is a part of one packed stream. Else it is packed by itself, or plain. */
typedef struct PackedFrame {
    u32 mUnpackedSize;              /* 0x0 */
    u32 mSize;                      /* 0x4 */
    u8 mBytes[2];                   /* 0x8 */
} PackedFrame;

typedef struct ScenePlayer {
    Actor mActor;                   /* 0x00000 */
    Scene mScene;                   /* 0x00030 */
    s32 mName;                      /* 0x025D0 */
    s32 mMap;                       /* 0x025D4 */
    s32 mTime;                      /* 0x025D8  1/300 s */
    u8 x25dc_[4];
    s32 mStart;                     /* 0x025E0  the count of vertical blanks */
    s32 mStream;                    /* 0x025E4  its number */
    PackedFrame* mBlock;            /* 0x025E8  what is played, or NULL */
    struct StreamBuffer* mBuffer;   /* 0x025EC */
    Stream* mSource;                /* 0x025F0 */
    s32 mFrameWait;                 /* 0x025F4  gFrameWait before it */
    s32 mWait;                      /* 0x025F8  frames until it begins */
    s32 mFunction;                  /* 0x025FC  the script function told when it begins, or 0 */
    s32 mFlags;                     /* 0x02600  1: nothing is shown until it begins */
    u32 mVoice;                     /* 0x02604  stays 0 */
    StreamClock mClock;             /* 0x02608 */
    Unpack mUnpack;                 /* 0x02610 */
    u8 mData[kSceneData];           /* 0x0263C  the frame's blocks */
    u8 mMemory[kUnpackMemory];      /* 0x2A63C */
    s32 mIsPacked;                  /* 0x35894  all blocks are one packed stream */
    s32 mFrames;                    /* 0x35898 */
    s32 mIsQuiet;                   /* 0x3589C  the sound waits for the picture (a guess) */
} ScenePlayer;
CHECK_SIZEOF(ScenePlayer, 0x358A0);
CHECK_OFFSETOF(ScenePlayer, mMemory, 0x2A63C);

#define BLOCK_HEAD(block) ((StreamBlockHead*)(block) - 1)

extern s32 lbl_8057350C;            /* the script's "c" */


static ScenePlayer* sPlayer;        /* 805732D8 */
s8 lbl_805732DC;
s32 lbl_805732E4;               /* 805732E4 */
s32 lbl_805732E8;

void ScenePlayerUpdate(ScenePlayer* self);

/* zlib's uncompress() with memory of the caller's */
static s32 UnpackAll(void* memory, u8* to, u32* size, u8* from, u32 fromSize) {
    Unpack unpack;
    s32 how;

    unpack.mFrom = from;
    unpack.mFromLeft = fromSize;
    unpack.mTo = to;
    unpack.mToLeft = *size;
    unpack.mData = memory;
    how = inflateInit_(&unpack, "1.1.3", sizeof(Unpack));
    if (how != kUnpackOk) {
        return how;
    }
    how = inflate(&unpack, kUnpackFinish);
    if (how != kUnpackDone) {
        inflateEnd(&unpack);
        return how == kUnpackOk ? kUnpackNoRoom : how;
    }
    *size = unpack.mToDone;
    return inflateEnd(&unpack);
}

static void UnpackMore(Unpack* unpack, void* memory, u8* to, u32* size, u8* from, u32 fromSize) {
    unpack->mFrom = from;
    unpack->mFromLeft = fromSize;
    unpack->mTo = to;
    unpack->mToLeft = *size;
    inflate(unpack, 0);
    *size = unpack->mToDone;
}

/* 0x78 0x9C is how packed data begins. */
static void ScenePlayerUnpack(ScenePlayer* self) {
    PackedFrame* block = self->mBlock;
    u8* from = (u8*)block;
    s32 size;

    if (block != NULL) {
        size = BLOCK_HEAD(block)->mSize - 0x10;
        if (self->mIsPacked || (block->mBytes[0] == 0x78 && block->mBytes[1] == 0x9C)) {
            u32 room = block->mUnpackedSize;

            if (!self->mIsPacked) {
                self->mIsPacked = 1;
                self->mUnpack.mFrom = NULL;
                self->mUnpack.mFromLeft = 0;
                self->mUnpack.mData = self->mMemory;
                inflateInit_(&self->mUnpack, "1.1.3", sizeof(Unpack));
            }
            UnpackMore(&self->mUnpack, self->mMemory, self->mData, &room, block->mBytes, block->mSize);
        } else if (from[0] == 0x78 && from[1] == 0x9C) {
            u32 room = kSceneData;

            UnpackAll(self->mMemory, self->mData, &room, from, size);
        } else {
            memcpy(self->mData, from, size);
        }
    }
}

static void ScenePlayerNext(ScenePlayer* self) {
    if (self->mBlock != NULL) {
        fn_7F0FEBD4(self->mBuffer, self->mBlock);
    }
    self->mBlock = fn_7F0FEA64(self->mBuffer, kSceneStream);
    ScenePlayerUnpack(self);
}

void ScenePlayerUpdate(ScenePlayer* self) {
    s32 isDone = 0;
    s32 time = -1;
    s32 late = 0;

    if (self->mWait == 1 && self->mVoice && fn_80051AA0(self->mVoice) == 0) {
        return;
    }
    MapSetCurrent(self->mMap);
    if (self->mWait > 0) {
        if (self->mWait == 1) {
            while (self->mBlock == NULL) {
                ScenePlayerNext(self);
            }
            SceneRead(&self->mScene, (SceneBlock*)self->mData, 1);
            if (self->mVoice) {
                fn_80051A5C(self->mVoice);
            }
        }
        fn_7F39AD54(&self->mClock, 0);
        self->mStart = gVBlankTotal;
        self->mWait--;
        self->mTime = gVBlankTotal;
        self->mFrames = 0;
        if (self->mWait > 0) {
            return;
        }
    }
    self->mFrames++;
    if (StreamSoundsCount() && fn_800569E4()) {
        self->mTime = fn_80051AF0(StreamSoundVoice(), 0) * 300 / 1000;
        if (self->mTime < 0) {
            self->mTime = 0;
        }
    } else if (self->mVoice) {
        self->mTime = fn_7F39ADA8(&self->mClock);
    } else {
        self->mTime = (gVBlankTotal - self->mStart) * 5;
    }
    lbl_805732E4 = 0;
    gFrameTicks = 0;
    while (!isDone && !self->mScene.mIsOver) {
        if (self->mBlock != NULL) {
            time = BLOCK_HEAD(self->mBlock)->mTime;
        }
        ScenePlayerNext(self);
        if (!self->mIsQuiet && time != -1 && self->mTime >= time + 75) {
            s32 voice = StreamSoundVoice();

            self->mIsQuiet = 1;
            fn_80051688(voice, 3, 10, 0);
        }
        if (self->mBlock == NULL) {
            PauseSet(8);
            return;
        }
        PauseClear(8);
        time = BLOCK_HEAD(self->mBlock)->mTime;
        if (self->mTime >= BLOCK_HEAD(self->mBlock)->mTime + 5) {
            late = 1;
        }
        if (late > 0) {
            isDone = 0;
            late--;
            gFrameTicks++;
        } else {
            isDone = 1;
        }
        SceneRead(&self->mScene, (SceneBlock*)self->mData, isDone);
    }
    if (self->mIsQuiet && self->mTime < time + 5) {
        fn_80051688(StreamSoundVoice(), 5, 30, 0);
        self->mIsQuiet = 0;
    }
    if (self->mScene.mIsOver) {
        lbl_7F4934CC = 0x7FFF0000;
        ActorEnd(self);
    }
}

static void ScenePlayerWait(ScenePlayer* self) {
}

/* The stream's first block of a scene is there: it begins. */
static void* ScenePlayerTake(Stream* stream, s32 kind) {
    if (sPlayer != NULL) {
        ActorSetUpdate(sPlayer, (ActorFunc)ScenePlayerUpdate);
        sPlayer->mBuffer = stream->mBuffer;
        sPlayer->mSource = stream;
        PauseClear(1);
        if (sPlayer->mFlags & 1) {
            lbl_7F4934CC = 2;
        }
        if (sPlayer->mFunction) {
            ScriptCall(sPlayer->mFunction, NULL);
        }
    }
    return (void*)1;
}

static StreamKind sKind = {NULL, 0, ScenePlayerTake};

static void ScenePlayerAddKind(void) {
    fn_7F018020(&sKind, kSceneStream);
}

static void ScenePlayerRemoveKind(void) {
    StreamRemoveKind(&sKind);
}

static void ScenePlayerEnd(ScenePlayer* self) {
    s32 i;

    lbl_805732DC = 0;
    if (self->mIsQuiet) {
        fn_80051688(StreamSoundVoice(), 5, 30, 0);
        self->mIsQuiet = 0;
    }
    if (self->mVoice) {
        fn_80050B54(self->mVoice, 3);
    }
    if (self->mBlock != NULL) {
        fn_7F0FEBD4(self->mBuffer, self->mBlock);
    }
    for (i = 0; i < self->mScene.mPoseCount; i++) {
        MemoryFreeLater(self->mScene.mPoses[i].mPose);
    }
    ActorSendToChildren(self, 0xFF01, 0);
    sPlayer = NULL;
    gFrameWait = self->mFrameWait;
    gFrameTicks = 0;
    ScenePlayerRemoveKind();
    lbl_7F4934CC = 0x7FFF0000;
    SceneNamesClear();
    if (self->mIsPacked) {
        inflateEnd(&self->mUnpack);
    }
}

static s32 ScenePlayerInit(ScenePlayer* self, s32 name, s32 r5) {
    s32 i;

    self->mFrames = 0;
    self->mVoice = 0;
    self->mIsQuiet = 0;
    self->mName = name;
    self->mScene.mActor = self;
    self->mBlock = NULL;
    self->mWait = 2;
    self->mFrameWait = gFrameWait;
    gFrameWait = 1;
    gFrameTicks = 0;
    self->mScene.mIsChanged = 0;
    i = gSceneNameCount;
    while (--i >= 0) {
        if (gSceneNamesFrom[i] & 0x80000000) {
            self->mScene.mIsChanged = 1;
            break;
        }
    }
    self->mScene.mPoseCount = 0;
    if (ScriptFind('S') == NULL) {
        GameStatusSet(0x10000000);
    }
    if (ScriptFind('E') != NULL) {
        SceneNamesRead('e');
    }
    if (ScriptFind('K') != NULL) {
        SceneNamesRead('k');
    }
    if (ScriptFind('p') != NULL) {
        for (i = 0; ScriptMore() != NULL && i < 64; i++) {
            self->mScene.mNumbers[i] = ScriptNextNumber();
        }
    }
    lbl_805732E8 = 0;
    lbl_805732E4 = 0;
    SceneListClear();
    return 0;
}

static ScenePlayer* NewScenePlayer(s32 name, s32 r4, s32 r5) {
    ScenePlayer* self;

    if (sPlayer != NULL) {
        return sPlayer;
    }
    self = ActorNew(1, 0x2000, sizeof(ScenePlayer), 0xF4);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScenePlayerWait, (ActorFunc)ScenePlayerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScenePlayerInit(self, name, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sPlayer = self;
    return self;
}

Scene* fn_7F197F08(void) {
    if (sPlayer == NULL) {
        return NULL;
    }
    return &sPlayer->mScene;
}

static s32 SceneStream(s32 place, s32 flags);
static s32 SceneStreamAlone(s32 place, s32 flags);

/* The options: "i" its place in demo.dat, "b" and "n" the functions told when it begins and ends, "u" mFlags. */
static void* SceneStart(s32 name, s32 map) {
    ScenePlayer* self;
    s32 place, function, stream, count;
    s32 flags = 0;

    lbl_805732DC = 1;
    SceneScriptsRead();
    if (ScriptFind('i') == NULL) {
        return NULL;
    }
    place = ScriptNextNumber();
    function = ScriptNumber('b', 0);
    if (ScriptFind('n') != NULL) {
        s32 end = ScriptNextNumber() << 8 | kStreamCalls;

        flags = end;
    }
    fn_7F397FE8(ScriptNumber('T', 0) & 0xFFFF);
    self = NewScenePlayer(name, 0, 1);
    if (self == NULL) {
        return NULL;
    }
    self->mFunction = function;
    self->mFlags = ScriptNumber('u', 3);
    if (self->mFlags & 1) {
        lbl_7F4934CC = 0x7FFF0000;
        PauseSet(1);
    }
    self->mMap = map;
    ScenePlayerAddKind();
    /* waits for sounds to end (a guess) */
    count = 0;
    for (;;) {
        if (SoundStreamsCount() <= 4 && !fn_800569E4()) {
            if (count > 0) {
                fn_8004C388();
            }
            break;
        }
        VIWaitForRetrace();
        if (++count == 60) {
            fn_80050B98(3);
        }
        fn_800510B4(0, 0);
    }
    if (place & 0x60000000) {
        stream = SceneStreamAlone(place, flags);
    } else {
        stream = SceneStream(place, flags);
    }
    self->mStream = stream;
    ActorLink(StreamIsThere(stream), self);
    gScript.mResult = stream;
    lbl_8057350C = ScriptNumber('c', 0);
    return self;
}

static s32 SceneStream(s32 place, s32 flags) {
    s32 at = DataFilePlace(kDataFileDemo, place);

    if (at < 0) {
        return -1;
    }
    return NewStream((struct StreamBuffer*)at, lbl_7F46B400 / 2, flags, place);
}

/* with all of the memory for streams */
static s32 SceneStreamAlone(s32 place, s32 flags) {
    s32 at = DataFilePlace(kDataFileDemo, place);

    if (at < 0) {
        return -1;
    }
    return NewStream((struct StreamBuffer*)at, lbl_7F46B400, flags, place);
}

void* fn_7F1981B0(s32 name, s32 map) {
    return SceneStart(name, map);
}
