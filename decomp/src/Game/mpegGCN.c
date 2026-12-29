#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Refraction.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/DataFiles.h"
#include "Game/Movie.h"
#include "Game/MovieDecoder.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Game/StreamSound.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"
#include "Sound/Voice.h"

/* Movies: an actor of the script that shows one on rectangles or on a model, and the actor that takes its pictures out of the stream. The game
   calls the file mpegGCN.c; the decoder it uses says it is one for VP3.1. */

enum { kQuads = 10, kObjects = 10 };

/* What a movie is shown on. */
typedef struct ScreenQuad {
    s16 x0, y0, z0;                 /* 0x00  its upper left corner */
    s16 x06_;
    s16 x1, y1, z1;                 /* 0x08  its lower right one */
    s16 x0e_;
    GXColor mColor;                 /* 0x10 */
} ScreenQuad;
CHECK_SIZEOF(ScreenQuad, 0x14);

typedef struct ScreenObject {
    Object* mObject;                /* 0x00 */
    ModelMesh* mMesh;               /* 0x04  the one with the texture that the movie replaces */
    void* mPositions;               /* 0x08 */
    void* mTexCoords;               /* 0x0C */
    f32** mSkin;                    /* 0x10 */
    GXColor mColor;                 /* 0x14 */
} ScreenObject;
CHECK_SIZEOF(ScreenObject, 0x18);

typedef struct Screens {
    s32 mIsInWorld;                 /* 0x000  0: its places are pixels */
    s8 mQuadCount;                  /* 0x004 */
    s8 mObjectCount;                /* 0x005 */
    s16 mSound;                     /* 0x006  -1: none of its own */
    s32 mColumns, mRows;            /* 0x008  the quads share the picture */
    ScreenQuad mQuads[kQuads];      /* 0x010 */
    ScreenObject mObjects[kObjects];        /* 0x0D8 */
} Screens;
CHECK_SIZEOF(Screens, 0x1C8);

/* The first block of a movie. The others are pictures. */
typedef struct MovieHead {
    u8 x00_[0xC];
    s32 mFrames;                    /* 0x0C */
    u8 x10_[4];
    s32 mWidth, mHeight;            /* 0x14 */
    s32 x1c_, x20_;                 /* 0x1C */
    s32 mKind;                      /* 0x24 */
    s32 x28_;                       /* 0x28 */
} MovieHead;

enum { kStreamWaits, kStreamPaused, kStreamRuns, kStreamDone };

typedef struct MovieStream {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    s32 mKind;                      /* 0x038  of its blocks */
    Stream* mStream;                /* 0x03C */
    s32 mFlags;                     /* 0x040  1: takes no blocks; 6: one block after the other, else the last one that is due */
    s32 mState;                     /* 0x044 */
    s32 mTime;                      /* 0x048  the last block's */
    s32 mIsOpen;                    /* 0x04C  mDecoder has to be closed */
    MovieDecoder mDecoder;          /* 0x050 */
    s32 mFrame;                     /* 0x2C0 */
    s32 mFramesLeft;                /* 0x2C4 */
    u32 mVoice;                     /* 0x2C8  a sound that isn't in the stream, or 0 */
    StreamClock mClock;             /* 0x2CC */
    s32 x2d4_;
    s32 mSoundStart;                /* 0x2D8  the stream's sound, 1/300 s */
    s32 mSoundTime;                 /* 0x2DC */
} MovieStream;
CHECK_SIZEOF(MovieStream, 0x2E0);

enum { kMovieStarts, kMovieLoads, kMoviePlays, kMovieStops };

typedef struct MovieCorner {
    s16 x, y, z, w;
} MovieCorner;

typedef struct Movie {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    s32 mName;                      /* 0x038 */
    s32 mIsOn;                      /* 0x03C  0: it stands still */
    s32 mTurnsOn;                   /* 0x040  what mIsOn becomes, -1: stays */
    s32 mWidth, mHeight;            /* 0x044 */
    s32 mColumns, mRows;            /* 0x04C */
    s32 x54_, x58_;                 /* 0x054  the same */
    s32 mIsInWorld;                 /* 0x05C */
    s32 mQuadCount;                 /* 0x060 */
    MovieCorner mUpper[kQuads];     /* 0x064 */
    MovieCorner mLower[kQuads];     /* 0x0B4 */
    s32 mModel;                     /* 0x104  or 0: quads */
    s32 mTexture;                   /* 0x108 */
    s32 mAlpha;                     /* 0x10C */
    s32 mScript;                    /* 0x110  called at its end, or 0 */
    s32 mRepeats;                   /* 0x114 */
    s32 mIsLast;                    /* 0x118  it ends with the stream */
    u32 mButtons;                   /* 0x11C  these end it */
    s32 x120_;                      /* 0x120 */
    s32 mFile;                      /* 0x124  where it is in the file of movies */
    s32 x128_;
    s32 mOrder;                     /* 0x12C  its DrawCall's */
    s32 x130_;                      /* 0x130 */
    s32 mState;                     /* 0x134 */
    u8 mAnyPad;                     /* 0x138  the buttons of all pads count, and a new pad ends it too */
    u32 mPads;                      /* 0x13C  bits: those that are there */
    s32 x140_;                      /* 0x140 */
    s32 mStream;                    /* 0x144 */
    s16 mSound;                     /* 0x148 */
    s32 mIsStopped;                 /* 0x14C */
    s32 mNoButtons;                 /* 0x150 */
    DrawCall* mDraw;                /* 0x154 */
    u8* mPictures[2];               /* 0x158 */
    s8 mIsReady[2];                 /* 0x160 */
    s32 mBuffer;                    /* 0x164  the one that is made */
} Movie;
CHECK_SIZEOF(Movie, 0x168);

typedef struct ScreenPoint {
    s16 x, y, z;
} ScreenPoint;

typedef struct ScreenCoord {
    f32 u, v;
} ScreenCoord;

static s32 sUsers;                  /* 80580EA0  who wants movies in streams */
static Movie* sMovie;               /* 80580EA4 */
static MovieStream* sStream;        /* 80580EA8 */
static Screens sScreens;            /* 80580EAC */
static GXTexObj sTextures[3];       /* 80581074  brightness, then the two colors at half the size */
static void* sMemory[2];            /* 805810D4  the decoder's */
static ScreenCoord sCoords[4];      /* 805810E0 */
static ScreenPoint sPoints[4];      /* 80581100 */

static s32 MoviePlay(s32 movie, s32 flags);
static void ScreenAddObject(u32 name, Object* object, s16 sound, s32 alpha);

#define BLOCK_HEAD(block) ((StreamBlockHead*)(block) - 1)

/* The next block that is due, NULL: none. hasTime 0: whatever its time is. */
static u8* MovieNextBlock(MovieStream* self, s32 hasTime) {
    u8* block;
    u8* last;

    if (self->mFlags & 1) {
        return NULL;
    }
    last = NULL;
    for (;;) {
        block = fn_7F0FEA64(self->mStream->mBuffer, self->mKind);
        if (block == NULL) {
            return last;
        }
        if (BLOCK_HEAD(block)->mTime > self->mStream->mTime + 5 && hasTime) {
            fn_7F0FEB80(self->mStream->mBuffer, block);
            return last;
        }
        if (self->mFlags & 6) {
            return block;
        }
        if (last != NULL) {
            fn_7F0FEBD4(self->mStream->mBuffer, last);
        }
        last = block;
    }
}

static void MovieBlockDone(MovieStream* self, u8* block) {
    if (!(self->mFlags & 1)) {
        fn_7F0FEBD4(self->mStream->mBuffer, block);
    }
}

static void ScreenDrawMesh(s32 number) {
    s16* coords;
    s32 i;
    ModelMesh* mesh = sScreens.mObjects[number].mMesh;
    s32 k;

    coords = mesh->x14_;
    for (i = 0; i < mesh->mStripCount; i++) {
        ModelStrip* strip = &mesh->mStrips[i];

        for (k = 0; k < strip->mPointCount; k++) {
            GXLoadPosMtxIndx(strip->mVertices[((s16*)strip->x18_)[k]], k * 3);
        }
        GXBegin(kGXTriangleStrip, 3, strip->mPointCount);
        for (k = 0; k < strip->mPointCount; k++) {
            s16 position = strip->x0_[k];
            s16 coord = coords[strip->x4_[k]];

            GXMatrixIndex1x8(k * 3);
            GXPosition1x16(position);
            GXTexCoord1x16(coord);
        }
        GXEnd();
    }
}

/* Twice: the brightness and what red and blue have of the colors, then what has to be taken off green. -1: the quad in sPoints. */
static void ScreenDraw(s32 number) {
    s32 i;

    GXSetTevAlphaIn(0, 7, 7, 7, 6);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(1, 7, 7, 7, 6);
    GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(2, 7, 7, 7, 5);
    GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
    GXSetTexCoordGen(0, 0, 4, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTexCoordGen(1, 0, 4, kGXTexMtx0);
    GXSetTevOrder(1, 1, 1, 4);
    GXSetTexCoordGen(2, 0, 4, kGXTexMtx0);
    GXSetTevOrder(2, 2, 2, 4);
    GXSetTevDirect(0);
    GXSetTevDirect(1);
    GXSetTevDirect(2);
    GXSetTevKColorSel(0, 13);
    GXSetTevKColorSel(1, 14);
    GXSetTevKColorSel(2, 15);
    GXSetChanCtrl(4, 0, 0, 0, 0, 2, 2);
    GXSetChanAmbColor(4, (GXColor){1, 1, 1, 1});
    GXSetNumTexGens(3);
    GXSetNumTevStages(3);
    GXSetNumIndStages(0);
    GXSetNumChans(1);
    if (number == -1) {
        GXSetBlendMode(1, 1, 0, 15);
    } else {
        GXSetBlendMode(1, 4, 5, 15);
    }
    {
        GXColorS10 start = {-0x6F, 0, -0x8A, 0};
        GXColor scale0 = {0x94, 0, 0x94, 0};
        GXColor scale1 = {0, 0, 0xFF, 0};
        GXColor scale2 = {0xCB, 0, 0, 0};

        GXSetTevColorS10(1, start);
        GXSetTevKColor(1, scale0);
        GXSetTevKColor(2, scale1);
        GXSetTevKColor(3, scale2);
    }
    GXSetTevColorIn(0, 15, 8, 14, 2);
    GXSetTevColorOp(0, 0, 0, 0, 0, 0);
    GXSetTevColorIn(1, 15, 8, 14, 0);
    GXSetTevColorOp(1, 0, 0, 0, 0, 0);
    GXSetTevColorIn(2, 15, 8, 14, 0);
    GXSetTevColorOp(2, 0, 0, 1, 1, 0);
    if (number == -1) {
        GXBegin(kGXQuads, 7, 4);
        for (i = 0; i < 4; i++) {
            GXPosition3s16(sPoints[i].x, sPoints[i].y, sPoints[i].z);
            GXTexCoord2f32(sCoords[i].u, sCoords[i].v);
        }
        GXEnd();
    } else {
        ScreenDrawMesh(number);
    }
    if (number == -1) {
        GXSetBlendMode(1, 1, 1, 15);
    } else {
        GXSetBlendMode(1, 4, 1, 15);
    }
    {
        GXColorS10 start = {0, 0x44, 0, 0};
        GXColor scale0 = {0, 0x94, 0, 0};
        GXColor scale1 = {0, 0x32, 0, 0};
        GXColor scale2 = {0, 0x67, 0, 0};

        GXSetTevColorS10(1, start);
        GXSetTevKColor(1, scale0);
        GXSetTevKColor(2, scale1);
        GXSetTevKColor(3, scale2);
    }
    GXSetTevColorOp(1, 1, 0, 0, 0, 0);
    GXSetTevColorOp(2, 1, 0, 1, 1, 0);
    if (number == -1) {
        GXBegin(kGXQuads, 7, 4);
        for (i = 0; i < 4; i++) {
            GXPosition3s16(sPoints[i].x, sPoints[i].y, sPoints[i].z);
            GXTexCoord2f32(sCoords[i].u, sCoords[i].v);
        }
        GXEnd();
    } else {
        ScreenDrawMesh(number);
    }
}

static void ScreenBeginQuads(void) {
    f32 projection[4][4];
    Mtx view;

    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(13, 1);
    GXSetZMode(1, 3, 1);
    if (sScreens.mIsInWorld == 0) {
        C_MTXOrtho(projection, 0.0f, 448.0f, 0.0f, 512.0f, 0.0f, 32767.0f);
        GXSetProjection(projection, 1);
        PSMTXIdentity(view);
    } else {
        MTX44Transpose(&gChannels[0].mProjection, (Matrix*)projection);
        GXSetProjection(projection, 0);
        MatrixToMtx(&gChannels[0].mView, view);
    }
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
    DrawSetCull(2, 0);
    GXInvalidateTexAll();
    GXLoadTexObj(&sTextures[0], 0);
    GXLoadTexObj(&sTextures[1], 1);
    GXLoadTexObj(&sTextures[2], 2);
    GXLoadTexMtxImm(gIdentityMatrix, kGXTexMtx0, 0);
}

static void ScreenBeginObjects(void) {
    Mtx upsideDown = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    f32 projection[4][4];
    Mtx view;

    GXClearVtxDesc();
    GXSetVtxDesc(0, 1);
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(13, 3);
    GXSetZMode(1, 3, 1);
    MTX44Transpose(&gChannels[0].mProjection, (Matrix*)projection);
    GXSetProjection(projection, 0);
    MatrixToMtx(&gChannels[0].mView, view);
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
    DrawSetCull(2, 0);
    GXInvalidateTexAll();
    GXLoadTexObj(&sTextures[0], 0);
    GXLoadTexObj(&sTextures[1], 1);
    GXLoadTexObj(&sTextures[2], 2);
    GXLoadTexMtxImm(upsideDown, kGXTexMtx0, 0);
}

static void ScreensDraw(void) {
    f32 width, below, u, v;
    s32 i, row, buffer;

    width = 1.0f / sScreens.mColumns;
    below = 1.0f - 1.0f / sScreens.mRows;
    ScreenBeginQuads();
    for (i = 0; i < sScreens.mQuadCount; i++) {
        row = i / sScreens.mColumns;
        u = (f32)(i % sScreens.mColumns) / sScreens.mColumns;
        v = (f32)(row % sScreens.mRows) / sScreens.mRows;
        sPoints[1].z = sPoints[0].z = sScreens.mQuads[i].z0;
        sPoints[3].z = sPoints[2].z = sScreens.mQuads[i].z1;
        sPoints[3].x = sPoints[0].x = sScreens.mQuads[i].x0;
        sPoints[2].x = sPoints[1].x = sScreens.mQuads[i].x1;
        sPoints[2].y = sPoints[3].y = sScreens.mQuads[i].y1;
        sPoints[1].y = sPoints[0].y = sScreens.mQuads[i].y0;
        sCoords[0].u = u;
        sCoords[0].v = 1.0f - v;
        sCoords[1].u = u + width;
        sCoords[1].v = 1.0f - v;
        sCoords[2].u = u + width;
        sCoords[2].v = below - v;
        sCoords[3].u = u;
        sCoords[3].v = below - v;
        GXSetChanMatColor(4, sScreens.mQuads[i].mColor);
        ScreenDraw(-1);
    }
    ScreenBeginObjects();
    for (i = 0; i < sScreens.mObjectCount; i++) {
        buffer = gDrawBuffer;
        GXSetArray(9, sScreens.mObjects[i].mPositions, 6);
        GXSetArray(13, sScreens.mObjects[i].mTexCoords, 4);
        GXSetArray(0x15, sScreens.mObjects[i].mSkin[buffer], 0x30);
        GXSetChanMatColor(4, sScreens.mObjects[i].mColor);
        ObjectMakeSkin(sScreens.mObjects[i].mObject, 0);
        ObjectSkin(sScreens.mObjects[i].mObject, (f32(*)[4])&gChannels[0].mViewTurned, buffer, 0);
        ScreenDraw(i);
    }
}

static s32 MovieStreamIsOver(MovieStream* self) {
    return StreamIsOver(self->mStream);
}

/* script commands */
static s32 MovieGoOn(void) {
    sMovie->mIsOn = 1;
    return 0;
}

static s32 MovieHold(void) {
    sMovie->mIsOn = 0;
    return 0;
}

static void MovieReadMessages(void) {
    Message* message;
    s32 i, count;

    if (sMovie->mTurnsOn != -1) {
        sMovie->mIsOn = sMovie->mTurnsOn;
        sMovie->mTurnsOn = -1;
    }
    count = MessagesFor(sMovie->mName, &message);
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            if (sStream != NULL) {
                sStream->mState = kStreamPaused;
            }
            sMovie->mIsOn = 0;
            break;
        case 1:
            sMovie->mIsOn = 1;
            break;
        }
    }
}

static void MovieStreamUpdate(MovieStream* self) {
    s32 sizes[2];
    u8* block;
    MovieHead* head;

    switch (self->mState) {
    case kStreamWaits:
        if (self->mVoice != 0 && !fn_80051AA0(self->mVoice)) {
            break;
        }
        self->mStream->mTime = 0;
        head = (MovieHead*)MovieNextBlock(self, 0);
        if (head == NULL) {
            break;
        }
        if (self->mStream->mTime == 0) {
            s32 area;
            MovieCodec* decoder;
            s32 size;

            if (self->mVoice != 0) {
                fn_80051A5C(self->mVoice);
                fn_7F39AD54(&self->mClock, 0);
            }
            self->mTime = BLOCK_HEAD(head)->mTime;
            self->mDecoder.mWidth = head->mWidth;
            self->mDecoder.mHeight = head->mHeight;
            sMovie->mWidth = self->mDecoder.mWidth;
            sMovie->mHeight = self->mDecoder.mHeight;
            self->mDecoder.x1c_ = head->x1c_;
            self->mDecoder.xfc_ = head->x20_;
            self->mDecoder.x104_ = head->x28_;
            self->mDecoder.mKind = head->mKind;
            self->mFramesLeft = head->mFrames;
            size = self->mDecoder.mWidth * self->mDecoder.mHeight * 3 / 2;
            if (sMovie->mPictures[0] == NULL) {
                sMovie->mPictures[0] = GV_AllocMemory(size * 2);
                sMovie->mPictures[1] = sMovie->mPictures[0] + size;
                sMovie->mIsReady[0] = 0;
                sMovie->mIsReady[1] = 0;
            }
            sMovie->mBuffer = gDrawBuffer;
            area = self->mDecoder.mWidth * self->mDecoder.mHeight;
            if (area <= 320 * 240) {
                sizes[0] = 0xDE860;
                sizes[1] = 0x20;
            } else if (area <= 512 * 384) {
                sizes[0] = 0x1E6EE0;
                sizes[1] = 0x20;
            } else if (area <= 512 * 448) {
                sizes[0] = 0x22E4A0;
                sizes[1] = 0x20;
            } else if (area <= 640 * 480) {
                sizes[0] = 0x2D83A0;
                sizes[1] = 0x20;
            }
            sMemory[0] = GV_AllocMemory(sizes[0]);
            sMemory[1] = GV_AllocMemory(sizes[1]);
            MovieMemoryInit(sMemory, sizes, 2);
            MovieCodecAdd(&gVp3Codec);
            decoder = MovieCodecFind(self->mDecoder.mKind);
            if (decoder == NULL) {
                OSPanic("mpegGCN.c", 905, "");
            }
            if (MovieDecoderOpen(&self->mDecoder, decoder) < 0) {
                OSPanic("mpegGCN.c", 910, "");
            }
            self->mIsOpen = 1;
        }
        MovieBlockDone(self, (u8*)head);
        self->mState = kStreamRuns;
    case kStreamPaused: {
        s32 wasOn = sMovie->mIsOn;

        MovieReadMessages();
        if (wasOn == 0 && sMovie->mIsOn == 0) {
            break;
        }
        self->mState = kStreamRuns;
        if (StreamSoundsCount() != 0 && fn_800569E4() != 0) {
            self->mSoundStart = fn_80051AF0(StreamSoundVoice(), 0) * 300 / 1000;
            if (self->mSoundStart < 0) {
                self->mSoundStart = 0;
            }
        }
        self->mStream->mTime += 10;
        self->mFrame++;
        self->mFramesLeft--;
    }
    case kStreamRuns:
        if (self->mVoice != 0) {
            self->mStream->mTime = fn_7F39ADA8(&self->mClock);
        } else if (StreamSoundsCount() != 0 && fn_800569E4() != 0) {
            s32 time = fn_80051AF0(StreamSoundVoice(), 0) * 300 / 1000;

            self->mStream->mTime = time - self->mSoundStart;
            self->mSoundTime = time - self->mSoundStart;
        }
        block = MovieNextBlock(self, sMovie->mIsOn);
        if (block != NULL) {
            do {
                u8* picture;
                s32 time;
                s32 size;
                s32 used;

                size = BLOCK_HEAD(block)->mBytes;
                time = BLOCK_HEAD(block)->mTime;
                self->mFrame++;
                self->mFramesLeft--;
                self->mTime = BLOCK_HEAD(block)->mTime;
                picture = sMovie->mPictures[sMovie->mBuffer];
                if (size == 0) {
                    MovieBlockDone(self, block);
                }
                while (size > 0) {
                    used = MovieDecoderDecode(&self->mDecoder, picture, 0, block, size);
                    if (used < 0) {
                        OSPanic("mpegGCN.c", 1006, "");
                    }
                    MovieBlockDone(self, block);
                    block += used;
                    size -= used;
                }
                block = self->mSoundTime > time ? MovieNextBlock(self, 1) : NULL;
            } while (block != NULL);
            sMovie->mIsReady[sMovie->mBuffer] = 1;
            sMovie->mIsReady[1 - sMovie->mBuffer] = 0;
            sMovie->mBuffer ^= 1;
        }
        MovieReadMessages();
        if (sMovie->mIsOn == 0 && (sMovie->mIsReady[0] || sMovie->mIsReady[1])) {
            self->mState = kStreamPaused;
        } else {
            self->mState = kStreamRuns;
        }
        if (self->mFramesLeft < 0) {
            self->mState = kStreamDone;
        }
        break;
    case kStreamDone:
        if (MovieStreamIsOver(self)) {
            ActorEnd(self);
        }
        break;
    }
}

static void MovieStreamEnd(MovieStream* self) {
    if (self->mIsOpen) {
        MovieDecoderClose(&self->mDecoder);
    }
    if (self->mVoice != 0) {
        fn_80050B54(self->mVoice, 3);
    }
    if (sMemory[0] != NULL) {
        GV_FreeMemory(sMemory[0]);
        sMemory[0] = NULL;
    }
    if (sMemory[1] != NULL) {
        GV_FreeMemory(sMemory[1]);
        sMemory[1] = NULL;
    }
    sStream = NULL;
}

/* the DrawCall's */
static void MovieDraw(void* data) {
    u8* picture;
    u16 width, height;

    if (sMovie == NULL || sMovie->mPictures[0] == NULL || !sMovie->mIsReady[1 - sMovie->mBuffer] || sMovie->mIsOn == 0) {
        return;
    }
    picture = sMovie->mPictures[1 - sMovie->mBuffer];
    width = sMovie->mWidth;
    height = sMovie->mHeight;
    if (picture == NULL) {
        return;
    }
    GXInitTexObj(&sTextures[0], picture, width, height, 1, 0, 0, 0);
    picture += width * height;
    GXInitTexObj(&sTextures[1], picture, width >> 1, height >> 1, 1, 0, 0, 0);
    picture += width * height >> 2;
    GXInitTexObj(&sTextures[2], picture, width >> 1, height >> 1, 1, 0, 0, 0);
    GXInitTexObjLOD(&sTextures[0], 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXInitTexObjLOD(&sTextures[1], 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXInitTexObjLOD(&sTextures[2], 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    ScreensDraw();
}

static void MovieStreamInit(MovieStream* self, Stream* stream, s32 kind) {
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    sStream = self;
    self->mKind = kind;
    self->mStream = stream;
    self->mIsOpen = 0;
    self->mState = kStreamWaits;
    self->mFrame = 0;
    self->mFramesLeft = -1;
    if (sScreens.mSound != -1) {
        self->mVoice = fn_800501FC((u16)sScreens.mSound, 100, NULL, 0, 0, 0, 0x17, 0, 1, 0);
    }
}

static void* NewMovieStream(Stream* stream, s32 kind) {
    MovieStream* self = ActorNew(1, 0x8000, sizeof(MovieStream), 0xF2);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MovieStreamUpdate, (ActorFunc)MovieStreamEnd);
        MovieStreamInit(self, stream, kind);
        self->mFlags = 2;
    }
    return self;
}

static StreamKind sKind = {NULL, 0, NewMovieStream};

s32 fn_7F2DE764(void) {
    if (sStream == NULL) {
        return 0;
    }
    return (u32)sStream->mFlags >> 1 & 1;
}

static u8 MovieStreamWaits(void) {
    if (sStream == NULL) {
        return 1;
    }
    return sStream->mState != kStreamRuns;
}

void fn_7F2DE7C0(s32 unused) {
    if (sUsers++ == 0) {
        fn_7F018020(&sKind, 14);
    }
}

void fn_7F2DE808(void) {
    if (sUsers > 0) {
        if (--sUsers == 0) {
            StreamRemoveKind(&sKind);
        }
    }
}

/* 1: the player or somebody else stopped it */
static u8 MovieIsStopped(Movie* self) {
    u8 stops = 0;

    if (self->mIsStopped) {
        stops = 1;
        self->mIsStopped = 0;
    } else if (self->mNoButtons) {
        stops = 0;
    } else if (self->mAnyPad) {
        Pad* pad;
        s32 i;
        u32 pads;
        u32 pressed;

        pads = 0;
        pressed = 0;
        for (i = 0; i < kPads; i++) {
            pad = &GvPads[i];
            pads |= ((u32)pad->mFlags >> 14 & 1 ^ 1) << i;
            pressed |= pad->mPressed;
        }
        if ((pads & (pads ^ self->mPads)) || (pressed & self->mButtons)) {
            stops = 1;
        }
        self->mPads = pads;
    } else if (GvPads[0].mReleased & self->mButtons) {
        stops = 1;
    }
    if (stops) {
        StreamStop(self->mStream);
        self->mIsLast = 1;
    }
    return stops;
}

static void ScreenAddQuad(s32 isInWorld, s16 x0, s16 y0, s16 z0, s16 x1, s16 y1, s16 z1, s32 columns, s32 rows, s32 number, s32 sound,
                          GXColor color) {
    sScreens.mIsInWorld = isInWorld;
    sScreens.mQuads[sScreens.mQuadCount].x0 = x0;
    sScreens.mQuads[sScreens.mQuadCount].y0 = y0;
    sScreens.mQuads[sScreens.mQuadCount].z0 = z0;
    sScreens.mQuads[sScreens.mQuadCount].x1 = x1;
    sScreens.mQuads[sScreens.mQuadCount].y1 = y1;
    sScreens.mQuads[sScreens.mQuadCount].z1 = z1;
    sScreens.mQuads[sScreens.mQuadCount].mColor = color;
    sScreens.mQuadCount++;
    sScreens.mColumns = columns;
    sScreens.mRows = rows;
    sScreens.mSound = sound;
}

static s32 MovieFramesLeft(void) {
    if (sStream == NULL) {
        return -1;
    }
    return sStream->mFramesLeft;
}

static void MovieUpdate(Movie* self) {
    Message* message;
    s32 i, count, flags;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            if (sStream != NULL) {
                sStream->mState = kStreamPaused;
            }
            self->mTurnsOn = 0;
            break;
        case 1:
            self->mTurnsOn = 1;
            break;
        }
    }
    switch (self->mState) {
    case kMovieStarts:
        self->x140_ = 0;
        self->x120_ = 0;
        if (self->mScript > 0 && self->mRepeats == 0) {
            flags = self->mScript << 8 | kStreamCalls;
        } else {
            flags = 0;
        }
        self->mStream = MoviePlay(self->mFile, flags);
        self->mState = kMovieLoads;
        break;
    case kMoviePlays:
        if (MovieIsStopped(self)) {
            break;
        }
        if (fn_7F2DE764() && MovieFramesLeft() != 0) {
            if (self->x120_ == 0) {
                self->x120_ = 1;
            }
            break;
        }
        if (MovieStreamWaits()) {
            self->mState = kMovieStops;
        }
        break;
    case kMovieLoads:
        if (MovieIsStopped(self)) {
            break;
        }
    case kMovieStops:
        if (!MovieStreamWaits()) {
            self->mState = kMoviePlays;
            break;
        }
        if (self->mState == kMovieLoads || StreamState(self->mStream) != 3) {
            break;
        }
        if (self->mRepeats == 0) {
            self->mIsLast = 1;
        }
        if (self->mIsLast) {
            ActorEnd(self);
        } else {
            self->mState = kMovieStarts;
        }
        break;
    }
}

static s32 MoviePlay(s32 movie, s32 flags) {
    s32 place = DataFilePlace(kDataFileMovie, movie);

    if (place < 0) {
        return -1;
    }
    return NewStream((struct StreamBuffer*)place, lbl_7F46B400 / 2, flags, movie);
}

static void MovieEnd(Movie* self) {
    fn_7F2DE808();
    if (self->mRepeats != 0 && self->mScript != 0 && !ActorIsEndedByLevel(self)) {
        ScriptCall(self->mScript, NULL);
    }
    ActorSetFree(self, MemoryFreeLater);
    sMovie = NULL;
    ActorIsEndedByLevel(self);
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    if (self->mPictures[0] != NULL) {
        GV_FreeMemory(self->mPictures[0]);
    }
    fn_7F2DF4A4();
}

static s32 MovieInit(Movie* self) {
    Object* object;
    s32 i;

    self->x130_ = 0;
    self->mIsLast = 0;
    self->mState = kMovieStarts;
    self->mTurnsOn = -1;
    fn_7F2DE7C0(0);
    if (self->mFile < 0) {
        ActorEnd(self);
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
    }
    self->mIsStopped = 0;
    if (self->mDraw == NULL) {
        self->mDraw = DrawCallNew(kDrawCallWorld, 2, self->mOrder);
        DrawCallShow(self->mDraw);
        DrawCallSet(self->mDraw, MovieDraw, self);
    }
    if (self->mModel != 0) {
        object = ChannelFindObject(gChannels, self->mModel);
        ScreenAddObject(self->mTexture, object, self->mSound, self->mAlpha);
    } else {
        for (i = 0; i < self->mQuadCount; i++) {
            ScreenAddQuad(self->mIsInWorld, self->mUpper[i].x, self->mUpper[i].y, self->mUpper[i].z, self->mLower[i].x, self->mLower[i].y,
                          self->mLower[i].z, self->mColumns, self->mRows, i, self->mSound, (GXColor){0xFF, 0xFF, 0xFF, 0x80});
        }
    }
    return 0;
}

static void MovieReadOptions(Movie* self) {
    s32 i;

    if (ScriptFind('d') != NULL) {
        self->mColumns = self->x54_ = ScriptNextNumber();
        self->mRows = self->x58_ = ScriptNextNumber();
    }
    self->mIsOn = 1;
    self->mNoButtons = 0;
    if (ScriptFind('n') != NULL) {
        self->mNoButtons = 1;
    }
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    } else {
        self->mScript = 0;
    }
    if (ScriptFind('f') != NULL) {
        self->mFile = ScriptNextNumber();
    }
    self->mSound = -1;
    if (ScriptFind('a') != NULL) {
        self->mSound = ScriptNextNumber();
    }
    self->mQuadCount = 0;
    memset(self->mUpper, 0, sizeof(self->mUpper));
    memset(self->mLower, 0, sizeof(self->mLower));
    self->mIsInWorld = 1;
    if (ScriptFind('t') != NULL) {
        self->mIsInWorld = ScriptNextNumber();
    }
    if (ScriptFind('u') != NULL) {
        while (ScriptMore() != NULL) {
            self->mUpper[self->mQuadCount].x = ScriptNextNumber();
            self->mUpper[self->mQuadCount].y = ScriptNextNumber();
            self->mUpper[self->mQuadCount].z = ScriptNextNumber();
            self->mQuadCount++;
        }
    }
    if (ScriptFind('l') != NULL) {
        for (i = 0; ScriptMore() != NULL; i++) {
            self->mLower[i].x = ScriptNextNumber();
            self->mLower[i].y = ScriptNextNumber();
            self->mLower[i].z = ScriptNextNumber();
        }
    }
    if (ScriptFind('r') != NULL) {
        self->mRepeats = 1;
    } else {
        self->mRepeats = 0;
    }
    if (ScriptFind('x') != NULL) {
        self->mAnyPad = 1;
        self->mPads = -1;
        self->mButtons = 0xFFF;
        GameStatusSet(0x10000000);
    } else {
        self->mAnyPad = 0;
        if (self->mRepeats == 0) {
            self->mButtons = 0x100000 | kPadCircle;
            GameStatusSet(0x10000000);
        } else {
            self->mButtons = 0x100000 | kPadCircle;
        }
    }
    self->mModel = 0;
    self->mTexture = 0;
    if (ScriptFind('s') != NULL) {
        self->mModel = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        self->mTexture = ScriptNextNumber();
    }
    self->mAlpha = 0xFF;
    if (ScriptFind('o') != NULL) {
        self->mAlpha = ScriptNextNumber();
    }
    if (self->mAlpha > 0xFF) {
        self->mAlpha = 0xFF;
    }
    if (self->mAlpha < 0) {
        self->mAlpha = 30;
    }
    self->mOrder = ScriptNumber('R', 249);
}

void* NewMovie(s32 name) {
    Movie* self = ActorNew(3, 0x2000, sizeof(Movie), 0);

    sMovie = self;
    self->mName = name;
    if (self != NULL) {
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetFuncs(self, (ActorFunc)MovieUpdate, (ActorFunc)MovieEnd);
        MovieReadOptions(self);
        if (MovieInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The mesh of an object, or of its coarser ones, that has a texture. NULL: none. */
static ModelMesh* ObjectFindMesh(Object* object, Texture* texture) {
    ModelMesh* found;
    s32 count;
    ModelMesh* mesh;
    s32 i;
    ModelPart* part;
    s32 k;

    found = NULL;
    count = object->mPartCount;
    for (i = 0; i < count; i++) {
        part = object->mParts[i].mModel;
        for (k = 0; k < part->mMeshCount; k++) {
            mesh = &part->mMeshes[k];
            if (mesh->mTextures[0] == texture || mesh->mTextures[1] == texture || mesh->mTextures[2] == texture) {
                found = mesh;
                goto end;
            }
        }
    }
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            found = ObjectFindMesh(object->mLevels[i], texture);
            if (found != NULL) {
                break;
            }
        }
    }
end:
    return found;
}

static void ScreenAddObject(u32 name, Object* object, s16 sound, s32 alpha) {
    ModelMesh* mesh;
    Model* model;
    TextureArchive* archive;
    Texture* texture;
    s32 k;
    GXColor color;
    s32 i, set;

    model = object->mModel;
#ifndef __MWERKS__
    texture = (Texture*)object;     /* the game's mistake: without that texture it goes on with what the register held, the object */
#endif
    set = model->mTextureSet;
    for (i = 0; i < gTextureArchiveCount; i++) {
        archive = gTextureArchives[i];
        if (set == (s32)archive->mName) {
            texture = archive->mTextures;
            for (k = archive->mFile->mCount; k > 0; k--, texture++) {
                if (texture->mName == name) {
                    goto found;
                }
            }
        }
    }
found:
    mesh = ObjectFindMesh(object, texture);
    sScreens.mObjects[sScreens.mObjectCount].mObject = object;
    color = (GXColor){0xFF, 0xFF, 0xFF, 0};
    color.a = alpha;
    sScreens.mObjects[sScreens.mObjectCount].mMesh = mesh;
    sScreens.mObjects[sScreens.mObjectCount].mPositions = object->mModel->mPositions;
    sScreens.mObjects[sScreens.mObjectCount].mTexCoords = object->mModel->mTexCoords;
    sScreens.mObjects[sScreens.mObjectCount].mSkin = object->mSkin;
    sScreens.mObjects[sScreens.mObjectCount].mColor = color;
    sScreens.mObjectCount++;
    sScreens.mSound = sound;
}

void fn_7F2DF4A4(void) {
    memset(&sScreens, 0, sizeof(sScreens));
}

/* a script command */
static void MovieStop(void) {
    if (sMovie != NULL) {
        sMovie->mIsStopped = 1;
    }
}
