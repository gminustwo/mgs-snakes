#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/ExhaustJet.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/Math.h"
#include "Runtime/String.h"

/* A jet of hot gas: one puff of smoke in each frame, blown along the z of its matrix. After message 3 it blows harder for half a second,
   and fire comes with the smoke. */

#define PI 3.1415927f
#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

#define SOME_TURN (2.0f * PI * Random01())
#define SOME_SPIN (0.17453294f * Random01() - 0.08726647f)          /* 5 degrees to each side */

/* The random numbers in the game's order: the spin, the turn, then the size. Its compiler works arguments out from the last to the
   first, and uses other registers when the first two are locals (in JetFrame it doesn't). */
#ifdef __MWERKS__
#define BURST_ADD(kind, size, growth, r, g, b, a, life)                                                         \
    JetAdd(self, kind, &at, &speed, &pull, size, growth, SOME_TURN, SOME_SPIN, r, g, b, a, life)
#else
#define BURST_ADD(kind, size, growth, r, g, b, a, life)                                                         \
    do {                                                                                                        \
        f32 spin = SOME_SPIN;                                                                                   \
        f32 turn = SOME_TURN;                                                                                   \
        JetAdd(self, kind, &at, &speed, &pull, size, growth, turn, spin, r, g, b, a, life);                     \
    } while (0)
#endif

enum { kSmoke = 0, kFire = 1, kKinds = 2 };
enum { kPuffs = 96 };

typedef struct JetPuff {
    u8 mIsOn;                       /* 0x00 */
    Vec4 mAt;                       /* 0x04 */
    Vec4 mSpeed;                    /* 0x14 */
    Vec4 mPull;                     /* 0x24 */
    f32 mSize;                      /* 0x34 */
    f32 mGrowth;                    /* 0x38 */
    f32 mTurn;                      /* 0x3C */
    f32 mSpin;                      /* 0x40 */
    u8 r, g, b, a;                  /* 0x44 */
    s32 mLife;                      /* 0x48 */
    f32 mAge;                       /* 0x4C */
} JetPuff;
CHECK_SIZEOF(JetPuff, 0x50);

typedef struct ExhaustJet {
    Actor mActor;                   /* 0x0000 */
    Matrix mPlace;                  /* 0x0030 */
    u8 r, g, b, a;                  /* 0x0070 */
    f32 mSize;                      /* 0x0074 */
    Texture* mTextures[kKinds];     /* 0x0078 */
    Prim* mPrims[kKinds];           /* 0x0080 */
    u8 mBursts;                     /* 0x0088 */
    s32 mBurstTime;                 /* 0x008C */
    JetPuff mPuffs[kKinds][kPuffs]; /* 0x0090 */
    Phases mPhases;                 /* 0x3C90 */
} ExhaustJet;
CHECK_SIZEOF(ExhaustJet, 0x3CA4);

typedef struct JetKind {
    u32 mTexture;
    s32 mBlend;
} JetKind;

static u8 JetRun(ExhaustJet* self);
static void JetBurstFrame(ExhaustJet* self);
static s32 JetAdd(ExhaustJet* self, s32 kind, const Vec4* at, const Vec4* speed, const Vec4* pull, f32 size, f32 growth, f32 turn, f32 spin,
                  u8 r, u8 g, u8 b, u8 a, s32 life);
static void JetDraw(ExhaustJet* self);

static void JetUpdate(ExhaustJet* self) {
    if (!JetRun(self)) {
        ActorEnd(self);
    }
}

static void JetEnd(ExhaustJet* self) {
    s32 i;

    for (i = 0; i < kKinds; i++) {
        if (self->mPrims[i] != NULL) {
            self->mPrims[i] = fn_7F1C6BB4(self->mPrims[i]);
        }
    }
}

static u8 JetRun(ExhaustJet* self) {
    PhasesRun(&self->mPhases);
    JetBurstFrame(self);
    JetDraw(self);
    return 1;
}

static void JetBegin(ExhaustJet* self) {
    PhasesBegin(&self->mPhases, 1);
}

static void JetHide(ExhaustJet* self) {
    s32 i;

    for (i = 0; i < kKinds; i++) {
        self->mPrims[i]->mFlags |= 0x3000;
    }
    PhasesBegin(&self->mPhases, 0);
}

static void JetSetLook(ExhaustJet* self, s32 size, s32 r, s32 g, s32 b, s32 a) {
    self->r = r;
    self->g = g;
    self->b = b;
    self->a = a * 255 / 128;
    self->mSize = size / 100.0f;
}

static void JetBurst(ExhaustJet* self) {
    self->mBursts = 1;
    self->mBurstTime = 0;
}

static void JetPlaced(ExhaustJet* self) {
}

static void JetShow(ExhaustJet* self) {
    s32 i;

    JetPlaced(self);
    for (i = 0; i < kKinds; i++) {
        self->mPrims[i]->mFlags &= ~0x3000;
    }
}

static u8 JetFrame(ExhaustJet* self) {
    Vec4 at;
    Vec4 speed;
    Vec4 pull;
    f32 time, length;
    f32 turn, spin;

    time = FrameTime();
    at = self->mPlace.mRow[3];
    length = time * (self->mSize * (80.0f + 40.0f * Random01()));
    speed.x = self->mPlace.mRow[2].x * length;
    speed.y = self->mPlace.mRow[2].y * length;
    speed.z = self->mPlace.mRow[2].z * length;
    pull.x = 0.0f;
    pull.y = 0.0f;
    pull.z = 0.0f;
    spin = SOME_SPIN;
    turn = SOME_TURN;
    JetAdd(self, kSmoke, &at, &speed, &pull, self->mSize * (150.0f + 150.0f * Random01()), 5.0f * self->mSize * time,
           turn, spin, self->r, self->g, self->b, self->a * 40 / 255, 40);
    return 1;
}

static void JetBurstFrame(ExhaustJet* self) {
    Vec4 at;
    Vec4 speed;
    Vec4 pull;
    Angles way;
    f32 time, length;
    s32 i;

    time = FrameTime();
    if (self->mBursts) {
        if (self->mBurstTime < 10) {
            for (i = 0; i < 2; i++) {
                at = self->mPlace.mRow[3];
                length = time * (self->mSize * (70.0f + 50.0f * Random01()));
                speed.x = self->mPlace.mRow[2].x * length;
                speed.y = self->mPlace.mRow[2].y * length;
                speed.z = self->mPlace.mRow[2].z * length;
                way.x = (u32)Random() % 227 - 113;          /* 10 degrees to each side */
                way.y = (u32)Random() % 227 - 113;
                way.z = 0;
                TransformMake(&lbl_7F493220, &way);
                TransformPoints(&speed, &speed, 1);
                pull.x = 0.0f;
                pull.y = 0.0f;
                pull.z = 0.0f;
                BURST_ADD(kFire, self->mSize * (250.0f + 200.0f * Random01()), 8.0f * self->mSize * time,
                          255, 80, 32, self->a * 64 / 255, 20);
            }
        }
        at = self->mPlace.mRow[3];
        length = time * (self->mSize * (120.0f + 60.0f * Random01()));
        speed.x = self->mPlace.mRow[2].x * length;
        speed.y = self->mPlace.mRow[2].y * length;
        speed.z = self->mPlace.mRow[2].z * length;
        way.x = (u32)Random() % 68 - 34;                    /* 3 degrees */
        way.y = (u32)Random() % 68 - 34;
        way.z = 0;
        TransformMake(&lbl_7F493220, &way);
        TransformPoints(&speed, &speed, 1);
        pull.x = 0.0f;
        pull.y = 0.0f;
        pull.z = 0.0f;
        BURST_ADD(kSmoke, self->mSize * (200.0f + 180.0f * Random01()), 10.0f * self->mSize * time,
                  self->r, self->g, self->b, self->a * 140 / 255, 40);
        self->mBurstTime++;
        if (self->mBurstTime >= 30) {
            self->mBursts = 0;
        }
    }
}

static void JetReset(ExhaustJet* self) {
    JetPuff* puff;
    s32 i, k;

    for (i = 0; i < kKinds; i++) {
        puff = self->mPuffs[i];
        for (k = 0; k < kPuffs; k++) {
            puff->mIsOn = 0;
            puff->mAt = lbl_7F493220;
            puff->mSpeed = lbl_7F493220;
            puff->mPull = lbl_7F493220;
            puff->mSize = 0.0f;
            puff->mGrowth = 0.0f;
            puff->mTurn = 0.0f;
            puff->mSpin = 0.0f;
            puff->r = 255;
            puff->g = 255;
            puff->b = 255;
            puff->a = 255;
            puff->mLife = 0;
            puff->mAge = 0.0f;
            puff++;
        }
    }
}

/* Gives the new puff's number, or -1. */
static s32 JetAdd(ExhaustJet* self, s32 kind, const Vec4* at, const Vec4* speed, const Vec4* pull, f32 size, f32 growth, f32 turn, f32 spin,
                  u8 r, u8 g, u8 b, u8 a, s32 life) {
    JetPuff* puff = self->mPuffs[kind];
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        if (!puff->mIsOn) {
            puff->mIsOn = 1;
            puff->mAt = *at;
            puff->mSpeed = *speed;
            puff->mPull = *pull;
            puff->mSize = size;
            puff->mGrowth = growth;
            puff->mTurn = turn;
            puff->mSpin = spin;
            puff->r = r;
            puff->g = g;
            puff->b = b;
            puff->a = a;
            puff->mAge = 0.0f;
            puff->mLife = life;
            return i;
        }
        puff++;
    }
    return -1;
}

static void JetDraw(ExhaustJet* self) {
    s32 buffer;
    Vec4* point;
    PrimSprite* sprite;
    s32 count;
    JetPuff* puff;
    s32 i, alpha, k, left, fadeIn, fadeOut;
    f32 time, drag, half;
    Vec4 middle;

    time = FrameTime();
    for (i = 0; i < kKinds; i++) {
        count = 0;
        self->mPrims[i]->mBuffer ^= 1;
        puff = self->mPuffs[i];
        buffer = self->mPrims[i]->mBuffer;
        point = self->mPrims[i]->mPoints[buffer];
        sprite = self->mPrims[i]->mVertices[buffer];
        middle = lbl_7F493220;
        for (k = 0; k < kPuffs; k++) {
            if (puff->mIsOn) {
                if (ABS(time - 0.5f) < 0.0001f) {           /* 0.8 to the power of the frame's length */
                    drag = sqrtf(0.8f);
                } else if (ABS(time - 2.0f) < 0.0001f) {
                    drag = 0.8f * 0.8f;
                } else {
                    drag = 0.8f;
                }
                puff->mAt.x += puff->mSpeed.x;
                puff->mAt.y += puff->mSpeed.y;
                puff->mAt.z += puff->mSpeed.z;
                puff->mSpeed.x *= drag;
                puff->mSpeed.y *= drag;
                puff->mSpeed.z *= drag;
                puff->mSpeed.x += puff->mPull.x;
                puff->mSpeed.y += puff->mPull.y;
                puff->mSpeed.z += puff->mPull.z;
                puff->mSize += puff->mGrowth;
                puff->mTurn = TurnWithin(puff->mTurn + puff->mSpin);
                fadeIn = 0.2f * puff->mLife;
                fadeOut = puff->mLife - fadeIn;
                if (puff->mAge < fadeIn) {
                    alpha = (u8)(puff->a * puff->mAge / (fadeIn - 1));
                } else {
                    alpha = puff->a - (s32)(puff->a * (puff->mAge - fadeIn) / (fadeOut - 1));
                }
                if (puff->mAge >= puff->mLife - 1) {
                    puff->mIsOn = 0;
                    continue;                               /* the next turn looks at the same one: the game's mistake */
                }
                puff->mAge += time;
                *point = puff->mAt;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                half = 0.5f * puff->mSize;
                sprite->mWidth = half * cosf(puff->mTurn);
                sprite->mHeight = half * sinf(puff->mTurn);
                point++;
                count++;
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 4096;
                sprite->v1 = 4096;
                sprite->r = puff->r;
                sprite->g = puff->g;
                sprite->b = puff->b;
                sprite->a = alpha;
                sprite++;
            }
            puff++;
        }
        left = kPuffs - count;
        if (count > 0) {
            middle.x /= (f32)count;
            middle.y /= (f32)count;
            middle.z /= (f32)count;
        }
        memset((PrimSprite*)self->mPrims[i]->mVertices[buffer] + count, 0, left * sizeof(PrimSprite));
        for (k = 0; k < left; k++) {
            *point = middle;
            point++;
        }
    }
}

static PhaseFuncs sPhases[2] = {
    {NULL, NULL},
    {(void*)JetShow, (void*)JetFrame},
};

static JetKind sKinds[kKinds] = {
    {0x9695E3, 0},
    {0xEEEF64, 1},
};

static s32 JetInit(ExhaustJet* self, const Matrix* place) {
    s32 i;

    self->mPlace = *place;
    self->r = 32;
    self->g = 32;
    self->b = 32;
    self->a = 255;
    self->mSize = 1.0f;
    for (i = 0; i < kKinds; i++) {
        self->mPrims[i] = NULL;
    }
    PhasesInit(&self->mPhases, self, sPhases, 2);
    for (i = 0; i < kKinds; i++) {
        self->mPrims[i] = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, 6, kPuffs / 6, 0);
        if (self->mPrims[i] == NULL) {
            return 0;
        }
        self->mTextures[i] = TextureFind(sKinds[i].mTexture);
        self->mPrims[i]->mPriority = 0;
        PrimSetTexture(self->mPrims[i], self->mTextures[i]);
        self->mPrims[i]->mAlpha = BlendMode(sKinds[i].mBlend);
        memset(self->mPrims[i]->mPoints[0], 0, kPuffs * sizeof(f32));          /* only a quarter of them: the game's mistake */
        memset(self->mPrims[i]->mPoints[1], 0, kPuffs * sizeof(f32));
        memset(self->mPrims[i]->mVertices[0], 0, kPuffs * sizeof(PrimSprite));
        memset(self->mPrims[i]->mVertices[1], 0, kPuffs * sizeof(PrimSprite));
        self->mPrims[i]->mFlags |= 0x3000;
    }
    JetPlaced(self);
    JetReset(self);
    return 0;
}

static s32 JetMessage(ExhaustJet* self, s32 message, s32 value) {
    switch (message) {
    case kJetBegin:
        JetBegin(self);
        break;
    case kJetHide:
        JetHide(self);
        break;
    case kJetLook: {
        ExhaustLook* look = (ExhaustLook*)value;

        JetSetLook(self, look->mSize, look->r, look->g, look->b, look->a);
        break;
    }
    case kJetBurst:
        JetBurst(self);
        break;
    case kJetPlace:
        self->mPlace = *(Matrix*)value;
        JetPlaced(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewExhaustJet(const Matrix* place) {
    ExhaustJet* self;

    self = ActorNew(6, kActorNoLowMemory, sizeof(ExhaustJet), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JetUpdate, (ActorFunc)JetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (JetInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)JetMessage);
    }
    return self;
}
