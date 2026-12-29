#include "Engine/Actor.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SightWatch.h"
#include "Sdk/MTX.h"

/* Watches whether anything of the map stands between two points that move: a piece of the way each frame. */

typedef struct SightWatch {
    Actor mActor;                   /* 0x00 */
    s32 mMaps;                      /* 0x30 */
    Vec4* mFrom;                    /* 0x34 */
    Vec4* mTo;                      /* 0x38 */
    s32 mKinds;                     /* 0x3C  these three: for fn_7F10B744 */
    s32 mWallMask;                  /* 0x40 */
    s32 mFloorMask;                 /* 0x44 */
    s32* mResult;                   /* 0x48  1: free for so many frames, -1: something was there in each of them, 0: neither */
    f32 x4c_;                       /* 0x4C  above 0; nobody reads it */
    s32 mFrames;                    /* 0x50 */
    s32 mPieces;                    /* 0x54  that the way is cut into */
    s32 mFrame;                     /* 0x58 */
    s32 mPiece;                     /* 0x5C  the next one to look at */
    s32 mBlocked;                   /* 0x60  a bit for each of the last frames */
    s32 mPiecesBlocked;             /* 0x64  a bit for each piece, the last one looked at is the lowest */
} SightWatch;
CHECK_SIZEOF(SightWatch, 0x68);

#define LOW_BITS(n) (~(-1 << (n)))

static void SightWatchPiece(SightWatch* self, Vec4* start, Vec4* end) {
    Vec4 way;

    PSVEC4Subtract(self->mTo, self->mFrom, &way);
    PSVECScale(&way, start, (f32)self->mPiece / (f32)self->mPieces);
    PSVECScale(&way, end, (f32)(self->mPiece + 1) / (f32)self->mPieces);
    PSVEC4Add(start, self->mFrom, start);
    PSVEC4Add(end, self->mFrom, end);
    if (!BoxHolds(end, self->mFrom, self->mTo)) {
        *end = *self->mTo;
    }
}

static void SightWatchUpdate(SightWatch* self) {
    Vec4 start;
    Vec4 end;
    s32 blocked;
    s32 all;

    SightWatchPiece(self, &start, &end);
    blocked = fn_7F10B744(MapsGrounds(self->mMaps), &start, &end, self->mKinds, self->mWallMask, self->mFloorMask);
    self->mPiecesBlocked = self->mPiecesBlocked << 1 | ((blocked & 3) != 0);
    self->mBlocked = self->mBlocked << 1 | ((self->mPiecesBlocked & LOW_BITS(self->mPieces)) != 0);
    all = LOW_BITS(self->mFrames);
    blocked = self->mBlocked & all;
    if (blocked == 0) {
        *self->mResult = 1;
    } else if (blocked == all) {
        *self->mResult = -1;
    } else {
        *self->mResult = 0;
    }
    if (++self->mPiece >= self->mPieces) {
        self->mPiece = 0;
    }
    if (++self->mFrame >= self->mFrames) {
        self->mFrame = 0;
    }
}

static void SightWatchEnd(SightWatch* self) {
}

static s32 SightWatchInit(SightWatch* self, s32 maps, Vec4* from, Vec4* to, s32 kinds, s32 wallMask, s32 floorMask, s32* result, f32 x4c,
                          s32 frames, s32 pieces) {
    self->mMaps = maps;
    if (from == NULL) {
        return -1;
    }
    if (to == NULL) {
        return -1;
    }
    if (result == NULL) {
        return -1;
    }
    if (x4c <= 0.0f) {
        return -1;
    }
    self->mFrom = from;
    self->mTo = to;
    self->mKinds = kinds;
    self->mWallMask = wallMask;
    self->mFloorMask = floorMask;
    self->mResult = result;
    self->mFrames = frames;
    self->mPieces = pieces;
    self->x4c_ = x4c;
    self->mFrame = 0;
    self->mPiece = 0;
    self->mBlocked = -1;
    self->mPiecesBlocked = -1;
    return 1;
}

void* NewSightWatch(s32 maps, Vec4* from, Vec4* to, s32 kinds, s32 wallMask, s32 floorMask, s32* result, f32 x4c, s32 frames,
                    s32 pieces) {
    SightWatch* self = ActorNew(6, kActorNoLowMemory, sizeof(SightWatch), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SightWatchUpdate, (ActorFunc)SightWatchEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (SightWatchInit(self, maps, from, to, kinds, wallMask, floorMask, result, x4c, frames, pieces) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
