#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Game/CodecParts.h"
#include "Game/CodecTools.h"

/* A movie on the codec's screen, in place of the two faces. */

typedef struct CodecMovie {
    Actor mActor;                   /* 0x000 */
    void* mPicture;                 /* 0x030  a part of the screen's layout */
    u8 x34_[0x18];
    s32 mSide;                      /* 0x04C  one is shown while the other is made (a guess) */
    s32 mEnds;                      /* 0x050 */
    DrawCall* mDraw;                /* 0x054 */
    u8 x58_[0x100];
    s8 mIsShown : 1;                /* 0x158 */
    s8 mShows : 1;                  /* what mIsShown is to become */
    u8 x15c_[4];
} CodecMovie;
CHECK_SIZEOF(CodecMovie, 0x160);

extern CodecMovie* lbl_80573070;    /* the one there is */

s32 fn_7F2DE764(void);                                      /* 1: it has another picture (a guess) */
void fn_7F2DE7C0(s32 unused);                               /* streams may have a movie from now on */
void fn_7F2DE808(void);                                     /* and no longer */

void CodecMovieEnd(void) {
    if (lbl_80573070 != NULL) {
        lbl_80573070->mEnds = 1;
    }
}

void CodecMovieShow(s32 on) {
    CodecMovie* self = lbl_80573070;

    if (self != NULL) {
        self->mShows = on;
        self->mShows = 1;
    }
}

static void CodecMovieMakeDraw(CodecMovie* self) {
    DrawCall* draw = DrawCallNew(kDrawCallAlways | kDrawCallLast, 4, 200);

    draw->mFlags &= ~0x100;
    self->mDraw = draw;
    self->mShows = 0;
    self->mIsShown = 0;
}

static void CodecMovieUpdate(CodecMovie* self) {
    if (self->mIsShown != self->mShows) {
        if (self->mShows) {
            DrawCallShow(self->mDraw);
        } else {
            DrawCallHide(self->mDraw);
        }
        self->mIsShown = self->mShows;
    }
    if (fn_7F2DE764()) {
        self->mSide = 1 - self->mSide;
    }
    if (self->mEnds) {
        ActorSendToOwner(self, 3, 0);
        ActorEnd(self);
    }
}

static void CodecMovieFree(CodecMovie* self) {
    s32 i;

    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    for (i = 0; i < 2; i++) {
    }
    fn_7F2DE808();
    if (self == lbl_80573070) {
        lbl_80573070 = NULL;
    }
}

static s32 CodecMovieMessage(void* actor, s32 message, s32 value) {
    CodecMovie* self = actor;
    s32 result = 0;

    switch (message) {
    case 0x13:
        self->mEnds = 1;
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

static s32 CodecMovieInit(CodecMovie* self, void* picture) {
    s32 i;

    if (lbl_80573070 != NULL) {
        return -1;
    }
    self->mPicture = picture;
    self->mEnds = 0;
    self->mSide = 1;
    for (i = 0; i < 2; i++) {
    }
    fn_7F2DE7C0(1);
    CodecMovieMakeDraw(self);
    ActorSetMessage(self, CodecMovieMessage);
    lbl_80573070 = self;
    return 0;
}

void* NewCodecMovie(void* picture) {
    CodecMovie* self = CodecActorNew(1, sizeof(CodecMovie), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)CodecMovieUpdate, (ActorFunc)CodecMovieFree);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (CodecMovieInit(self, picture) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
