#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/GlowTail.h"
#include "Game/Particles.h"
#include "Game/PutTools.h"
#include "Game/RayGlow.h"
#include "Game/SceneCharge.h"
#include "Runtime/String.h"

/* A glow that flies: a row of sprites as its tail, a light, and smoke along the way it came. */

#define PI 3.1415927f

enum { kSprites = 32 };

typedef struct GlowTail {
    Actor mActor;                   /* 0x000 */
    Matrix mNext;                   /* 0x030  what it was told last */
    Matrix mAt;                     /* 0x070 */
    Matrix mBefore;                 /* 0x0B0  a frame ago */
    u8 r, g, b;                     /* 0x0F0 */
    f32 mSize;                      /* 0x0F4 */
    f32 mLength;                    /* 0x0F8  the tail's */
    void* mSmoke;                   /* 0x0FC */
    Texture* mTexture;              /* 0x100 */
    Prim* mPrim;                    /* 0x104 */
    Phases mPhases;                 /* 0x108  0: off, 1: on */
} GlowTail;
CHECK_SIZEOF(GlowTail, 0x11C);

/* A cloud, and whether it moves with the glow. */
typedef struct SmokeSetup {
    CloudSetup mCloud;              /* 0x0 */
    u8 mFollows;                    /* 0xC */
} SmokeSetup;

static u8 GlowTailRun(GlowTail* self);
static void GlowTailFree(GlowTail* self);
static void GlowTailBegin(void* data);
static u8 GlowTailFrame(void* data);

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {GlowTailBegin, GlowTailFrame}};
static SmokeSetup sSmoke = {{17, 40, 1}, 0};

static void GlowTailUpdate(GlowTail* self) {
    if (!GlowTailRun(self)) {
        ActorEnd(self);
    }
}

static void GlowTailEnd(GlowTail* self) {
    GlowTailFree(self);
}

static void GlowTailMove(GlowTail* self, const Matrix* to);

static u8 GlowTailRun(GlowTail* self) {
    GlowTailMove(self, &self->mNext);
    PhasesRun(&self->mPhases);
    return 1;
}

static void GlowTailShow(GlowTail* self) {
    SpriteCloudShow(self->mSmoke, 1);
    self->mPrim->mFlags &= ~0x3000;
    PhasesBegin(&self->mPhases, 1);
}

static void GlowTailHide(GlowTail* self) {
    SpriteCloudClear(self->mSmoke);
    SpriteCloudShow(self->mSmoke, 0);
    self->mPrim->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, 0);
}

static void GlowTailMove(GlowTail* self, const Matrix* to) {
    self->mBefore = self->mAt;
    self->mAt = *to;
    if (sSmoke.mFollows) {
        SpriteCloudPlace(self->mSmoke, &self->mAt);
    }
}

static u8 GlowTailMake(GlowTail* self) {
    SmokeSetup* setup = &sSmoke;

    self->mSmoke = NewSpriteCloud(setup->mCloud.mKind, setup->mCloud.mCount, setup->mCloud.mBlend);
    if (self->mSmoke == NULL) {
        return 0;
    }
    if (setup->mFollows) {
        SpriteCloudPlace(self->mSmoke, &self->mNext);
    }
    SpriteCloudRun(self->mSmoke, 1);
    SpriteCloudShow(self->mSmoke, 0);
    self->mPrim = PrimNew(0xA0004, 1, kSprites, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0xA80643);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    memset(self->mPrim->mPoints[0], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mVertices[0], 0, kSprites * sizeof(PrimSprite));
    memset(self->mPrim->mVertices[1], 0, kSprites * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0x3000;
    return 1;
}

static void GlowTailFree(GlowTail* self) {
    if (self->mSmoke != NULL) {
        SpriteCloudFree(self->mSmoke);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static void GlowTailBegin(void* data) {
}

static u8 GlowTailFrame(void* data) {
    GlowTail* self = data;
    Vec4* point;
    PrimSprite* sprite;
    s32 buffer, count, shown, number, i, left;
    f32 start[4];
    Vec4 end;
    Vec4 back;
    Vec4 place;
    Vec4 size;
    Vec4 speed;
    Vec4 at;
    Vec4 from;
    Vec4 way;
    Vec4 middle;
    f32 time, wide;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    at = self->mAt.mRow[3];
    from = self->mBefore.mRow[3];
    VecBetween(&way, &at, &from);
    count = LengthOf(&way) / (0.5f * self->mSize);
    if (count < 1) {
        count = 1;
    }
    for (i = 0; i < count; i++) {
        f32 part = (f32)i / (f32)count;

        place.x = way.x + (at.x - way.x * part);
        place.y = way.y + (at.y - way.y * part);
        place.z = way.z + (at.z - way.z * part);
        wide = self->mSize * (4.0f + Random01());
        size.x = wide;
        size.y = wide;
        number = SpriteCloudAdd(self->mSmoke, &place, &size, 16);
        if (number >= 0) {
            speed = lbl_7F493220;
            SpriteCloudSetSpeed(self->mSmoke, number, &speed);
            SpriteCloudSetColor(self->mSmoke, number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSmoke, number, -16.0f / (15.0f / time));
            SpriteCloudSetTurn(self->mSmoke, number, 2.0f * PI * Random01());
            wide *= -0.5f / (15.0f / time);
            size.x = wide;
            size.y = wide;
            SpriteCloudSetGrowth(self->mSmoke, number, &size);
            SpriteCloudSetSpin(self->mSmoke, number, PI / 18.0f * Random01() - PI / 36.0f);
        }
    }
    LightAddPoint(&at, 500.0f, 1000.0f, self->r << 24 | self->g << 16 | self->b << 8, 0x300);
    *(Vec4*)start = at;
    VecNormalize(&self->mAt.mRow[2], &back);
    back.x *= -self->mLength;
    back.y *= -self->mLength;
    back.z *= -self->mLength;
    Vec4Add(&end, &at, &back);
    wide = 0.5f * self->mSize;
    shown = self->mLength / (0.3f * self->mSize);
    if (shown < 1) {
        shown = 1;
    } else if (shown > kSprites) {
        shown = kSprites;
    }
    middle = lbl_7F493220;
    for (i = 0; i < shown; i++) {
        f32 part = (f32)i / (f32)(shown - 1);

        point->x = part * (end.x - start[0]) + start[0];
        point->y = part * (end.y - start[1]) + start[1];
        point->z = part * (end.z - start[2]) + start[2];
        middle.x += point->x;
        middle.y += point->y;
        middle.z += point->z;
        sprite->mWidth = wide;
        sprite->mHeight = wide;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 4096;
        sprite->v1 = 4096;
        sprite->r = self->r;
        sprite->g = self->g;
        sprite->b = self->b;
        sprite->a = 255;
        point++;
        sprite++;
    }
    left = kSprites - shown;
    if (shown > 0) {
        middle.x /= (f32)shown;
        middle.y /= (f32)shown;
        middle.z /= (f32)shown;
    }
    for (i = 0; i < left; i++) {
        *point = middle;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0;
        sprite->v1 = 0;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        point++;
        sprite++;
    }
    return 1;
}

static s32 GlowTailInit(GlowTail* self, const Matrix* at, s32 color, f32 size, f32 length) {
    self->mNext = *at;
    self->mAt = *at;
    self->mBefore = *at;
    self->r = color;
    self->g = color >> 8 & 0xFF;
    self->b = color >> 16 & 0xFF;
    self->mSize = size;
    self->mLength = length;
    self->mSmoke = NULL;
    self->mTexture = NULL;
    self->mPrim = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!GlowTailMake(self)) {
        return -1;
    }
    GlowTailMove(self, at);
    return 0;
}

static s32 GlowTailMessage(GlowTail* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        GlowTailShow(self);
        break;
    case 1:
        GlowTailHide(self);
        break;
    case 0x8000:
        self->mNext = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewGlowTail(const Matrix* at, s32 color, f32 size, f32 length) {
    GlowTail* self = ActorNew(6, kActorNoLowMemory, sizeof(GlowTail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlowTailUpdate, (ActorFunc)GlowTailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GlowTailInit(self, at, color, size, length) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)GlowTailMessage);
    }
    return self;
}
