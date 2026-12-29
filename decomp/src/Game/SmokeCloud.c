#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/SmokeCloud.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A cloud of colored smoke ("bombgas1") that bursts out of a place: 32 puffs, soon slowed down, that turn, grow and fade. */

enum { kPuffs = 32 };

typedef struct SmokeCloud {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mVelocity[kPuffs];         /* 0x034 */
    f32 mAngle[kPuffs];             /* 0x234  1 is a full turn */
    f32 mTurn[kPuffs];              /* 0x2B4 */
    f32 mSize[kPuffs];              /* 0x334 */
    f32 mGreen[kPuffs];             /* 0x3B4  what its color goes to */
    s32 mColor[3];                  /* 0x434  red, green, blue */
    s32 mDarkens;                   /* 0x440 */
    s32 mTime;                      /* 0x444 */
} SmokeCloud;
CHECK_SIZEOF(SmokeCloud, 0x448);

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

static void SmokeCloudUpdate(SmokeCloud* self) {
    PrimSprite* sprite;
    PrimSprite* old;
    s32 buffer, i;
    Vec4* point;
    Vec4* before;
    Vec4* velocity;
    s32 gone;

    self->mPrim->mBuffer ^= 1;
    velocity = self->mVelocity;
    gone = 0;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mVertices[1 - buffer];       /* never moves on: all go by the first one */
    for (i = 0; i < kPuffs; i++) {
        PSVEC4Add(before, velocity, point);
        if (self->mTime < 2) {
            PSVEC4Scale(velocity, velocity, 0.3f);
        } else {
            PSVEC4Scale(velocity, velocity, 0.92f);
        }
        point++;
        before++;
        velocity++;
        self->mAngle[i] += self->mTurn[i];
        if (self->mAngle[i] >= 1.0f) {
            self->mAngle[i] -= 1.0f;
        } else if (self->mAngle[i] < 0.0f) {
            self->mAngle[i] = 1.0f + self->mAngle[i];
        }
        sprite->mWidth = self->mSize[i] * COS(2.0f * PI_GAME * self->mAngle[i]);
        sprite->mHeight = self->mSize[i] * SinFolded(2.0f * PI_GAME * self->mAngle[i]);
        if (old->a >= 3) {
            sprite->a = old->a - 3;
            if (self->mTime > 10) {
                if (old->r != 0) {
                    if (self->mDarkens) {
                        sprite->g = 0.8f * old->g + 0.2f * self->mGreen[i];
                        sprite->b = 0.8f * old->b;
                    }
                } else {
                    sprite->r = 0;
                    sprite->g = 0;
                    sprite->b = 0;
                    gone++;
                }
            }
        } else {
            sprite->a = 0;
            gone++;
        }
        self->mSize[i] *= 1.006f;
        sprite++;
    }
    if (++self->mTime >= 180 || gone >= kPuffs) {
        ActorEnd(self);
    }
}

static void SmokeCloudEnd(SmokeCloud* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 SmokeCloudMakePrim(SmokeCloud* self, const Vec4* at, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    Vec4* velocity;
    PrimSprite* sprite;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    velocity = self->mVelocity;
    for (i = 0; i < kPuffs; i++) {
        f32 across, up, bright, yaw, speed;

        *point = *at;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        self->mAngle[i] = 2.0f * PI_GAME * RandomBothWays();        /* radians here, turns above */
        self->mSize[i] = 800.0f;
        sprite->mWidth = self->mSize[i] * COS(self->mAngle[i]);
        sprite->mHeight = self->mSize[i] * SinFolded(self->mAngle[i]);
        speed = 150.0f * RandomBothWays() + 350.0f;
        up = 2.0f * PI_GAME * RandomBothWays();
        across = COS(up);
        up = SinFolded(up);
        yaw = 2.0f * PI_GAME * RandomBothWays();
        velocity->x = speed * across * COS(yaw);
        velocity->y = speed * up;
        velocity->z = speed * across * SinFolded(yaw);
        if (velocity->y > 0.0f) {
            velocity->y *= 1.2f;
        }
        if (speed < 0.0f) {
            speed = -speed;
        }
        bright = (500.0f - speed) / 500.0f;
        sprite->r = self->mColor[0];
        sprite->g = self->mColor[1] * bright;
        sprite->b = self->mColor[2] * bright;
        sprite->a = 128.0f * (0.2f * RandomBothWays() + 0.8f);
        self->mGreen[i] = 16.0f * RandomBothWays() + 32.0f;
        self->mTurn[i] = -0.004f * across;
        point++;
        sprite++;
        velocity++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 SmokeCloudInit(SmokeCloud* self, const Vec4* at) {
    Prim* prim;
    Texture* texture;

    self->mTime = 0;
    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("bombgas1_alp"));
    SmokeCloudMakePrim(self, at, prim, texture);
    return 0;
}

void* fn_7F181458(const Vec4* at, s32 red, s32 green, s32 blue, s32 darkens) {
    SmokeCloud* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeCloud), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeCloudUpdate, (ActorFunc)SmokeCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mColor[0] = red;
        self->mColor[1] = green;
        self->mColor[2] = blue;
        self->mDarkens = darkens;
        if (SmokeCloudInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
