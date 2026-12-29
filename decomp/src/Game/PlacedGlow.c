#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Particles.h"
#include "Game/PlacedGlow.h"
#include "Runtime/String.h"

/* A single sprite that shines at a place while it is on. */

typedef struct PlacedGlow {
    Actor mActor;                   /* 0x00 */
    Phases mPhases;                 /* 0x30  0: off, 1: on */
    Matrix mAt;                     /* 0x44 */
    f32 mSize;                      /* 0x84 */
    u8 r, g, b, a;                  /* 0x88 */
    s32 mTextureName;               /* 0x8C */
    s32 x90_;                       /* 0x90  only stored */
    Texture* mTexture;              /* 0x94 */
    Prim* mPrim;                    /* 0x98 */
} PlacedGlow;
CHECK_SIZEOF(PlacedGlow, 0x9C);

static u8 PlacedGlowRun(PlacedGlow* self);
static void PlacedGlowBegin(void* data);
static u8 PlacedGlowFrame(void* data);

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {PlacedGlowBegin, PlacedGlowFrame}};

static void PlacedGlowUpdate(PlacedGlow* self) {
    if (!PlacedGlowRun(self)) {
        ActorEnd(self);
    }
}

static void PlacedGlowEnd(PlacedGlow* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static u8 PlacedGlowRun(PlacedGlow* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void PlacedGlowShow(PlacedGlow* self, const Matrix* at) {
    self->mAt = *at;
    self->mPrim->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, 1);
}

static void PlacedGlowHide(PlacedGlow* self) {
    PhasesBegin(&self->mPhases, 0);
    self->mPrim->mFlags |= 0x3000;
}

static void PlacedGlowPlace(PlacedGlow* self) {
    MatrixTurned(&self->mAt, &self->mPrim->mMatrix);
}

static u8 PlacedGlowMakePrim(PlacedGlow* self) {
    PrimSprite* sprite;

    self->mPrim = PrimNew(0xA0004, 1, 1, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(self->mTextureName);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    sprite = self->mPrim->mVertices[0];
    memset(self->mPrim->mPoints[0], 0, sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, sizeof(Vec4));
    sprite->mWidth = 0;
    sprite->mHeight = 0;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 4096;
    sprite->v1 = 4096;
    sprite->r = self->r;
    sprite->g = self->g;
    sprite->b = self->b;
    sprite->a = self->a;
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], sizeof(PrimSprite));
    self->mPrim->mFlags |= 0x3000;
    return 1;
}

static void PlacedGlowBegin(void* data) {
    PlacedGlow* self = data;

    PlacedGlowPlace(self);
    self->mPrim->mFlags &= ~0x3000;
}

static u8 PlacedGlowFrame(void* data) {
    PlacedGlow* self = data;
    PrimSprite* sprite;
    Vec4* point;
    s32 buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    *point = lbl_7F493220;
    sprite->mWidth = self->mSize;
    sprite->mHeight = self->mSize;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 4096;
    sprite->v1 = 4096;
    sprite->r = self->r;
    sprite->g = self->g;
    sprite->b = self->b;
    sprite->a = self->a;
    return 1;
}

static s32 PlacedGlowInit(PlacedGlow* self, const Matrix* at, u32 color, f32 size, s32 texture, s32 x90) {
    self->mAt = *at;
    self->mSize = size;
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->a = color >> 24;
    self->mTextureName = texture;
    self->x90_ = x90;
    self->mTexture = NULL;
    self->mPrim = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!PlacedGlowMakePrim(self)) {
        return -1;
    }
    PlacedGlowPlace(self);
    return 0;
}

static s32 PlacedGlowMessage(PlacedGlow* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        PlacedGlowShow(self, &self->mAt);
        break;
    case 1:
        PlacedGlowHide(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        PlacedGlowPlace(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewPlacedGlow(const Matrix* at, u32 color, f32 size, s32 texture, s32 x90) {
    PlacedGlow* self = ActorNew(6, kActorNoLowMemory, sizeof(PlacedGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PlacedGlowUpdate, (ActorFunc)PlacedGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PlacedGlowInit(self, at, color, size, texture, x90) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)PlacedGlowMessage);
    }
    return self;
}
