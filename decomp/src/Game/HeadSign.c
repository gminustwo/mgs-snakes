#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/HeadSign.h"
#include "Game/SprayTarget.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The signs over heads: sprites that go through the frames of a texture, each driven by a program of bytes. */

enum { kLoops = 4, kSignOps = 14 };

/* Where a sprite's program is. */
typedef struct SignRun {
    s32 mWait;                      /* 0x00  frames until it goes on */
    s32 mFrame;                     /* 0x04  of the texture */
    Vec4 mVelocity;                 /* 0x08 */
    u8 x18_[3];
    u8 mLoop;                       /* 0x1B  the innermost loop, 0xFF: none */
    u8* mStart;                     /* 0x1C */
    u8* mAt;                        /* 0x20 */
    s16 mLeft[kLoops];              /* 0x24  how often a loop still runs */
    u8* mLoops[kLoops];             /* 0x2C  where it begins */
} SignRun;
CHECK_SIZEOF(SignRun, 0x3C);

typedef struct HeadSign {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix* mPart;                  /* 0x34  the head; NULL: it stands by itself */
    Texture* mTexture;              /* 0x38 */
    s32 mX, mY;                     /* 0x3C  of the texture in its bigger picture */
    s32 mWidth, mHeight;            /* 0x44  of one frame */
    s16 mFullWidth, mFullHeight;    /* 0x4C  of the bigger picture */
    s16 mFrames;                    /* 0x50 */
    s16 mColumns;                   /* 0x52 */
    s16 mPriority;                  /* 0x54 */
    s16 mDraw;                      /* 0x56 */
    s32 mFlags;                     /* 0x58 */
    s16 x5c_;
    s16 x5e_;                       /* 0x5E */
    SignRun mRun;                   /* 0x60 */
    Vec4 mPlace;                    /* 0x9C */
    Vec4* mSize;                    /* 0xAC  only kept here */
    Vec4* mPlaceOut;                /* 0xB0  gets the place as well, or NULL */
} HeadSign;
CHECK_SIZEOF(HeadSign, 0xB4);

typedef s32 (*SignOp)(HeadSign* self, Vec4* place, PrimSprite* sprite);     /* not 0: that's all for this frame */

/* A number of two bytes, the high one signed. */
#define NEXT_BYTE(self) (*(self)->mRun.mAt++)
#define READ_SHORT(self, to)               \
    to = (s8)NEXT_BYTE(self) << 8;         \
    to += NEXT_BYTE(self)

static s32 SignSetFrame(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    u8 frame;

    self->mRun.mAt++;
    frame = *self->mRun.mAt++;
    if (frame == 0xFF) {
        self->mRun.mFrame++;
        if (self->mRun.mFrame >= self->mFrames) {
            self->mRun.mFrame = 0;
        }
    } else if (frame == 0xFE) {
        self->mRun.mFrame = rand() % self->mFrames;
    } else {
        self->mRun.mFrame = frame;
    }
    return 0;
}

static s32 SignWait(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    self->mRun.mAt++;
    self->mRun.mWait = *self->mRun.mAt++ << 8;
    self->mRun.mWait += *self->mRun.mAt++;
    return 1;
}

static s32 SignSetPlace(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 value;

    self->mRun.mAt++;
    READ_SHORT(self, value);
    place->x = value;
    READ_SHORT(self, value);
    place->y = value;
    READ_SHORT(self, value);
    place->z = value;
    return 0;
}

static s32 SignMove(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 value;

    self->mRun.mAt++;
    READ_SHORT(self, value);
    place->x += value;
    READ_SHORT(self, value);
    place->y += value;
    READ_SHORT(self, value);
    place->z += value;
    return 0;
}

static s32 SignSetVelocity(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 value;

    self->mRun.mAt++;
    READ_SHORT(self, value);
    self->mRun.mVelocity.x = value;
    READ_SHORT(self, value);
    self->mRun.mVelocity.y = value;
    READ_SHORT(self, value);
    self->mRun.mVelocity.z = value;
    return 0;
}

static s32 SignPush(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 value;

    self->mRun.mAt++;
    READ_SHORT(self, value);
    self->mRun.mVelocity.x += value;
    READ_SHORT(self, value);
    self->mRun.mVelocity.y += value;
    READ_SHORT(self, value);
    self->mRun.mVelocity.z += value;
    return 0;
}

static s32 SignAddAlpha(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    self->mRun.mAt++;
    sprite->a += *self->mRun.mAt++;
    return 0;
}

static s32 SignAddColor(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    self->mRun.mAt++;
    sprite->r += *self->mRun.mAt++;
    sprite->g += *self->mRun.mAt++;
    sprite->b += *self->mRun.mAt++;
    return 0;
}

static s32 SignLight(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 reach;

    self->mRun.mAt++;
    reach = 256.0f * (f32)NEXT_BYTE(self);
    reach += NEXT_BYTE(self);
    LightAddPoint(place, reach / 2.0f, reach, 0x608090, 0x300);
    return 0;
}

static s32 SignGrow(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    f32 width, height;

    self->mRun.mAt++;
    READ_SHORT(self, width);
    READ_SHORT(self, height);
    sprite->mWidth += (s32)(width / 2.0f);
    sprite->mHeight += (s32)(height / 2.0f);
    return 0;
}

static s32 SignLoop(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    SignRun* run = &self->mRun;
    s16 count;

    run->mAt++;
    count = *run->mAt << 8;
    run->mAt++;
    count += *run->mAt;
    run->mAt++;
    run->mLoop++;
    run->mLeft[run->mLoop] = count;
    run->mLoops[run->mLoop] = run->mAt;
    return 0;
}

static s32 SignLoopEnd(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    SignRun* run;
    s32 loop;
    s32 left;

    run = &self->mRun;
    loop = run->mLoop;
    left = --run->mLeft[loop];
    if (left > 0) {
        run->mAt = run->mLoops[loop];
    } else if (left == 0) {
        run->mLoop--;
        run->mAt++;
    } else {
        run->mAt = run->mLoops[loop];
    }
    return 0;
}

/* It goes and tells its owner. */
#define SIGN_END(self)                                                                            \
    if (!((self)->mActor.mFlags & 0x80) || (self)->mActor.mFlags & kActorIsChild) {                \
        ActorSendToOwner(self, 0xFF02, (s32)(self));                                               \
    }                                                                                              \
    ActorEnd(self)

static s32 SignEnd(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    self->mPrim->mFlags |= 0x3000;
    SIGN_END(self);
    return 1;
}

static s32 SignEndToo(HeadSign* self, Vec4* place, PrimSprite* sprite) {
    self->mPrim->mFlags |= 0x3000;
    SIGN_END(self);
    return 1;
}

static SignOp sSignOps[kSignOps] = {
    SignSetFrame, SignWait, SignSetPlace, SignMove, SignSetVelocity, SignPush, SignAddAlpha,
    SignAddColor, SignLight, SignGrow, SignLoop, SignLoopEnd, SignEnd, SignEndToo
};

static void HeadSignUpdate(HeadSign* self) {
    Prim* prim = self->mPrim;
    Vec4 at;
    Vec4 place;
    PrimSprite sprite;
    s32 op;
    f32 left, top;
    f32 u0, v0, u1, v1;

    PrimUseTexture(prim, gTextureSet);
    if (self->mPart != NULL) {
        at = self->mPlace;
    } else {
        at = *prim->mPoints[prim->mBuffer];
    }
    place = at;
    sprite = *(PrimSprite*)prim->mVertices[prim->mBuffer];
    prim->mFlags &= ~0x3000;
    if (self->mRun.mWait <= 0) {
        do {
            op = *self->mRun.mAt & 0x7F;
            if (op <= 0 || op >= kSignOps + 1) {
                SIGN_END(self);
                break;
            }
        } while (sSignOps[op - 1](self, &place, &sprite) == 0);
    }
    self->mRun.mWait--;
    place.x += self->mRun.mVelocity.x;
    place.y += self->mRun.mVelocity.y;
    place.z += self->mRun.mVelocity.z;
    place.w = 1.0f;
    left = self->mWidth * (self->mRun.mFrame % self->mColumns);
    top = self->mHeight * (self->mRun.mFrame / self->mColumns);
    u0 = (0.5f + ((f32)self->mX + left)) / self->mFullWidth;
    v0 = (0.5f + ((f32)self->mY + top)) / self->mFullHeight;
    u1 = ((f32)self->mWidth + ((f32)self->mX + left) - 0.5f) / self->mFullWidth;
    v1 = ((f32)self->mHeight + ((f32)self->mY + top) - 0.5f) / self->mFullHeight;
    sprite.u0 = 4096.0f * u0;
    sprite.v0 = 4096.0f * v0;
    sprite.u1 = 4096.0f * u1;
    sprite.v1 = 4096.0f * v1;
    if (gSnakeStatus & 1 && self->mFlags & kSignUnseen) {
        self->mPrim->mFlags |= 0x3000;
    } else {
        self->mPrim->mFlags &= ~0x3000;
    }
    if (self->mPart != NULL) {
        if (self->mFlags & kSignUnturned) {
            self->mPlace = place;
            PSVECAdd(&place, &self->mPart->mRow[3], &place);
        } else {
            self->mPlace = place;
            TransformSet(self->mPart);
            TransformPoints(&place, &place, 1);
        }
    }
    if (self->mPlaceOut != NULL) {
        *self->mPlaceOut = place;
    }
    {
        PrimSprite* sprites;
        Vec4* points;

        prim->mBuffer ^= 1;
        sprites = prim->mVertices[prim->mBuffer];
        points = prim->mPoints[prim->mBuffer];
        *points = place;
        *sprites = sprite;
    }
}

static void HeadSignEnd(HeadSign* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

/* Reads where the programs begin and takes the one that the start wants. */
static s32 HeadSignSetProgram(HeadSign* self, SignKind* kind) {
    u8* programs[6];
    u8* start = kind->mPrograms;
    u8* at;
    SignStart* first;
    s32 i, count;

    count = (s8)start[2];
    at = start + 3;
    for (i = 0; i < count; i++) {
        programs[i] = start + ((s8)at[0] << 8) + (s8)at[1];
        at += 2;
    }
    first = kind->mStart;
    self->mRun.mAt = programs[first->mProgram];
    self->mRun.mStart = programs[first->mProgram];
    return 0;
}

static void HeadSignSet(HeadSign* self, SignKind* kind, Matrix* part, Vec4* place, Vec4* size) {
    SignStart* start;

    self->mPart = part;
    self->mFrames = kind->mFrames;
    self->mColumns = kind->mColumns;
    self->mPriority = kind->mPriority;
    self->mDraw = kind->mDraw;
    self->mFlags = kind->mFlags;
    self->x5e_ = 0;
    start = kind->mStart;
    self->mRun.mWait = 0;
    self->mRun.mFrame = start->mFrame;
    self->mRun.mVelocity = start->mVelocity;
    self->mRun.mLoop = 0xFF;
    self->mSize = size;
    self->mPlaceOut = place;
}

static s32 HeadSignInit(HeadSign* self, s32 r4, SignKind* kind, Matrix* part, Vec4* place, Vec4* size) {
    Texture* texture;
    Prim* prim;
    s32 flags = kPrimBlended | kPrimTextured | kPrimSprites;

    if (self->mDraw & kSignFog) {
        flags |= kPrimFog;
    }
    prim = PrimNew(flags, 1, 1, 0);
    self->mPrim = prim;
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(kind->mTexture);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mPriority = kind->mPriority;
    HeadSignSet(self, kind, part, place, size);
    switch (self->mDraw & kSignBlend) {
    case 0:
        prim->mAlpha = 0x48;
        break;
    case 1:
        prim->mAlpha = 0x42;
        break;
    case 2:
        prim->mAlpha = 0x44;
        break;
    }
    TextureSize(&self->mWidth, &self->mHeight, &self->mX, &self->mY, texture);
    self->mWidth /= self->mColumns;
    self->mHeight /= self->mFrames / self->mColumns;
    self->mFullWidth = 1 << (s32)((texture->mTex0 >> 26) & 0xF);
    self->mFullHeight = 1 << (s32)((texture->mTex0 >> 30) & 0xF);
    {
        SignStart* start = kind->mStart;
        Vec4* points0 = prim->mPoints[0];
        Vec4* points1 = prim->mPoints[1];
        PrimSprite* sprite0;
        PrimSprite* sprite1;
        f32 u0, v0, u1, v1;

        *points0 = start->mPlace;
        *points1 = *points0;
        self->mPlace = *points0;
        sprite0 = prim->mVertices[0];
        sprite1 = prim->mVertices[1];
        sprite0->mWidth = kind->mWidth / 2;
        sprite0->mHeight = kind->mHeight / 2;
        sprite0->r = kind->mGray;
        sprite0->g = kind->mGray;
        sprite0->b = kind->mGray;
        sprite0->a = 0x80;
        u0 = (0.5f + self->mX) / self->mFullWidth;
        v0 = (0.5f + self->mY) / self->mFullHeight;
        u1 = ((self->mX + self->mWidth) - 0.5f) / self->mFullWidth;
        v1 = ((self->mY + self->mHeight) - 0.5f) / self->mFullHeight;
        sprite0->u0 = 4096.0f * u0;
        sprite0->v0 = 4096.0f * v0;
        sprite0->u1 = 4096.0f * u1;
        sprite0->v1 = 4096.0f * v1;
        *sprite1 = *sprite0;
    }
    prim->mFlags |= 0x3000;
    return HeadSignSetProgram(self, kind) < 0 ? -1 : 0;
}

void* NewHeadSign(Matrix* part, s32 r4, SignKind* kind) {
    HeadSign* self = ActorNew(8, kActorNoLowMemory, sizeof(HeadSign), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeadSignUpdate, (ActorFunc)HeadSignEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeadSignInit(self, r4, kind, part, NULL, NULL) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewHeadSignHit(Matrix* part, s32 r4, SignKind* kind, Target* target, Vec4* place, Vec4* size) {
    HeadSign* self = ActorNew(8, kActorNoLowMemory, sizeof(HeadSign), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeadSignUpdate, (ActorFunc)HeadSignEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeadSignInit(self, r4, kind, part, place, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The kinds, with the starts that aren't given here. */
extern SignKind lbl_7F47F944, lbl_7F47F9C0, lbl_7F47FA3C, lbl_7F47FCA0, lbl_7F47FD1C, lbl_7F47FD84, lbl_7F47FDEC, lbl_7F480050, lbl_7F4802B4,
    lbl_7F480518, lbl_7F48077C, lbl_7F4809E0, lbl_7F480B2C, lbl_7F480D90, lbl_7F480FF4, lbl_7F481258, lbl_7F4813E4, lbl_7F481C68,
    lbl_7F481D78, lbl_7F481D98, lbl_7F481DB8, lbl_7F481DD8, lbl_7F481DF8, lbl_7F481E60, lbl_7F481E80, lbl_7F481EA0, lbl_7F481F04,
    lbl_7F481F24;

enum { kSignTexture1 = 0x2A0983, kSignTexture2 = 0x2B0983, kSignTexture3 = 0xDC83F6, kNoticedMost = 30000 };

/* A guess: how often Snake was noticed, for the end of the play. */
#define COUNT_NOTICED()                            \
    if (++gState->x15b8_[2] > kNoticedMost) {     \
        gState->x15b8_[2] = kNoticedMost;         \
    }

/* What a sign looks like, by its number: the low half is the picture (8: a heart), the upper half goes by who it is over (a guess). start
 * becomes the kind's. */
static SignKind* HeadSignKind(SignStart* start, s32 what) {
    SignKind* kind;

    memset(start, 0, sizeof(SignStart));
    switch (what & 0xBFFF) {
    case 0:
        kind = &lbl_7F480D90;
        kind->mTexture = kSignTexture1;
        COUNT_NOTICED();
        break;
    case 1:
        kind = &lbl_7F4809E0;
        break;
    case 4:
        kind = &lbl_7F48077C;
        break;
    case 5:
        kind = &lbl_7F480050;
        break;
    case 6:
        kind = &lbl_7F4813E4;
        break;
    case 8:
        kind = &lbl_7F480D90;
        kind->mTexture = kSignTexture3;
        start->mPlace.y = 400.0f;
        COUNT_NOTICED();
        break;
    case 0xA:
        kind = &lbl_7F481E80;
        break;
    case 0xB:
        kind = &lbl_7F481EA0;
        break;
    case 0xE:
        kind = &lbl_7F481E60;
        break;
    case 0xC:
        kind = &lbl_7F480B2C;
        break;
    case 0x10:
        kind = &lbl_7F480FF4;
        kind->mTexture = kSignTexture1;
        COUNT_NOTICED();
        break;
    case 0x11:
        kind = &lbl_7F47F9C0;
        break;
    case 0x14:
        kind = &lbl_7F481258;
        break;
    case 0x18:
        kind = &lbl_7F480FF4;
        kind->mTexture = kSignTexture3;
        start->mPlace.y = 300.0f;
        COUNT_NOTICED();
        break;
    case 0x15:
        kind = &lbl_7F480518;
        break;
    case 0x16:
        kind = &lbl_7F47FD84;
        start->mPlace.y = 300.0f;
        break;
    case 0x20:
        start->mPlace.y = 800.0f;
        kind = &lbl_7F47FA3C;
        kind->mTexture = kSignTexture1;
        COUNT_NOTICED();
        break;
    case 0x21:
        kind = &lbl_7F47FA3C;
        start->mPlace.y = 800.0f;
        kind->mTexture = kSignTexture2;
        break;
    case 0x24:
        kind = &lbl_7F47FD1C;
        start->mPlace.y = 800.0f;
        kind->mTexture = kSignTexture1;
        break;
    case 0x25:
        kind = &lbl_7F47FD1C;
        start->mPlace.y = 800.0f;
        kind->mTexture = kSignTexture2;
        break;
    case 0x26:
        kind = &lbl_7F47FDEC;
        start->mPlace.y = 600.0f;
        break;
    case 0x27:
        start->mPlace.y = 600.0f;
        kind = &lbl_7F47FCA0;
        kind->mTexture = kSignTexture1;
        COUNT_NOTICED();
        break;
    case 0x28:
        start->mPlace.y = 600.0f;
        kind = &lbl_7F47FCA0;
        kind->mTexture = kSignTexture2;
        COUNT_NOTICED();
        break;
    case 0x29:
        start->mPlace.y = 600.0f;
        kind = &lbl_7F4802B4;
        kind->mTexture = kSignTexture1;
        COUNT_NOTICED();
        break;
    case 0x2A:
        start->mPlace.y = 600.0f;
        kind = &lbl_7F4802B4;
        kind->mTexture = kSignTexture2;
        COUNT_NOTICED();
        break;
    default:
        kind = &lbl_7F47F944;
        start->mPlace.y = 600.0f;
        kind->mTexture = 0;
        break;
    }
    kind->mStart = start;
    return kind;
}

/* a second sprite that goes with the first; it starts at the matrix itself */
enum { kSignSecond = 0x4000 };

void* fn_7F219808(Matrix* part, s32 what) {
    SignStart start;
    SignKind* kind;

    PSVECScale(&part->mRow[3], &part->mRow[3], part->mRow[3].w);
    if (what & kSignSecond) {
        memset(&start, 0, sizeof(start));
        if (what & 1) {
            if (what & 0xF0) {
                kind = &lbl_7F481DF8;
            } else if ((what & 0xF) == 0xB) {
                kind = &lbl_7F481F24;
            } else {
                kind = &lbl_7F481D98;
            }
            kind->mStart = &start;
            return NewHeadSign(part, 0, kind);
        } else {
            if (what & 0xF0) {
                kind = &lbl_7F481DD8;
            } else if ((what & 0xF) == 6) {
                kind = &lbl_7F481DB8;
            } else if ((what & 0xF) == 0xA) {
                kind = &lbl_7F481F04;
            } else if ((what & 0xF) == 0xC) {
                kind = &lbl_7F481D78;
            } else {
                kind = &lbl_7F481C68;
            }
            kind->mStart = &start;
            return NewHeadSign(part, 0, kind);
        }
    } else {
        return NewHeadSign(part, 0, HeadSignKind(&start, what));
    }
}

void* NewHeadSignLow(Matrix* part, s32 what) {
    SignStart start;
    SignKind* kind;

    PSVECScale(&part->mRow[3], &part->mRow[3], part->mRow[3].w);
    kind = HeadSignKind(&start, what);
    start.mPlace.y *= 2.0f / 3.0f;
    return NewHeadSign(part, 0, kind);
}

void* fn_7F2199B8(Matrix* part, s32 what, Target* target, Vec4* place, Vec4* size) {
    SignStart start;
    SignKind* kind;
    void* sign;
    s32 which;
    s32 first, second;

    PSVECScale(&part->mRow[3], &part->mRow[3], part->mRow[3].w);
    which = what & 0xF;
    if (which == 6) {
        first = 32;
        second = 41;
        size->x = 80.0f;
        size->y = 160.0f;
        size->z = 80.0f;
    } else {
        first = 6;
        second = 52;
        size->y = 200.0f;
        if (which == 8) {
            size->x = 400.0f;
            size->z = 200.0f;
        } else if (what & 1) {
            size->x = 200.0f;
            size->z = 200.0f;
        } else {
            size->x = 100.0f;
            size->z = 100.0f;
        }
    }
    if ((what & 0xF0) == 0x10) {
        PSVECScale(size, size, 0.5f);
    } else if ((what & 0xF0) == 0x20) {
        PSVECScale(size, size, 2.0f);
    }
    kind = HeadSignKind(&start, what);
    sign = NewHeadSignHit(part, 0, kind, target, place, size);
    if (sign != NULL) {
        if (which == 6) {
            ActorLink(sign, NewSprayTarget(target, place, size, first, second, 0));
        } else {
            ActorLink(sign, NewSprayTarget(target, place, size, first, second, which));
        }
    }
    return sign;
}
