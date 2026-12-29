#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MerylAlly.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A cloud around something that leaks: four big sprites that drift in a box, drawn over everything. Snake notices when he is in it. There is one
 * only; when another is wanted it goes there and begins anew. */

enum { kPuffs = 4, kCloudFrames = 452, kFadesFrom = 196, kStill = 32, kMostAlpha = 32 };

#define kTurn (2.0f * 3.1415937f)
#define kHalfX 2000.0f
#define kHalfY 1500.0f
#define kHalfZ 2000.0f

typedef struct LeakCloud {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    u8 x34_[4];
    s32 mTime;                      /* 0x38 */
    Vec4 mHigh, mLow;               /* 0x3C  the box */
    f32 mAlphas[kPuffs];            /* 0x5C */
    Vec4 mPlace;                    /* 0x6C */
    Vec4 mVelocities[kPuffs];       /* 0x7C */
    Vec4 mPoints[kPuffs];           /* 0xBC  mPrim has them as they are seen */
} LeakCloud;
CHECK_SIZEOF(LeakCloud, 0xFC);

static LeakCloud* sCloud;           /* 8057F858 */

static void LeakCloudUpdate(LeakCloud* self) {
    Vec4 high, low, way;
    f32 strength, scaleX, scaleY;
    s32 i;
    s32 buffer;
    Vec4* velocity;
    Vec4* point;
    Vec4* seen;
    PrimSprite* sprite;
    f32* alpha;

    if (++self->mTime > kCloudFrames) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    high = self->mHigh;
    low = self->mLow;
    if (BoxHolds(&gSnakePosition, &high, &low)) {
        gState->x12e_ = 120;
        fn_7F07AA5C(0, 0x8000000000000080ULL);
    }
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPoints;
    velocity = self->mVelocities;
    alpha = self->mAlphas;
    /* seen and sprite are stepped in the first loop too, where nobody reads them */
    seen = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    scaleX = 51.0f / gChannels[0].mZoom;
    scaleY = 51.0f / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / gChannels[0].mZoom;
    PSVECSubtract(&gChannels[0].mCamera.mRow[3], &self->mPlace, &way);
    strength = 1.0f - SqrtAbs(PSVECSquareMag(&way)) / 14000.0f;
    if (strength < 0.0f) {
        strength = 0.0f;
    }
    for (i = 0; i < kPuffs; i++) {
        if (self->mTime > kStill) {
            if (self->mTime > kFadesFrom) {
                *alpha -= 1.0f;
                if (*alpha < 0.0f) {
                    *alpha = 0.0f;
                }
            } else if (BoxHolds(point, &high, &low)) {
                if (*alpha < kMostAlpha) {
                    *alpha += 1.0f;
                }
            } else if (*alpha > 1.0f) {
                *alpha -= 1.0f;
            } else {
                point->x = kHalfX * RandomBothWays();
                point->y = kHalfY * RandomBothWays();
                point->z = kHalfZ * RandomBothWays();
                PSVECAdd(point, &self->mPlace, point);
                *alpha = 0.0f;
            }
        }
        PSVECAdd(point, velocity, point);
        velocity++;
        point++;
        alpha++;
        sprite++;
        seen++;
    }
    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(self->mPoints, self->mPrim->mPoints[buffer], kPuffs);
    seen = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    alpha = self->mAlphas;
    for (i = 0; i < kPuffs; i++) {
        if (seen->z >= 2.0f * seen->w) {
            seen->w = AbsF(seen->w);
            sprite->a = *alpha * strength;
            sprite->mWidth = 72;
            sprite->mHeight = 72;
            seen->z = -51.0f;
            seen->x = scaleX * seen->x / seen->w;
            seen->y = scaleY * seen->y / seen->w;
        } else {
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->a = 0;
            *seen = lbl_7F493220;
        }
        seen++;
        sprite++;
        alpha++;
    }
}

static void LeakCloudEnd(LeakCloud* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    sCloud = NULL;
}

static void LeakCloudMake(LeakCloud* self, Texture* texture) {
    s32 i;
    s16 us[2];
    s16 vs[2];
    Vec4* velocity;
    Vec4* point;
    s32 n;
    f32 pitch;
    s32 v, u;
    f32 yaw, speed;
    PrimSprite* sprite;

    point = self->mPrim->mPoints[0];
    sprite = self->mPrim->mVertices[0];
    velocity = self->mVelocities;
    us[0] = 0;
    vs[0] = 0;
    us[1] = 4096;
    vs[1] = 4096;
    self->mHigh.x = kHalfX;
    self->mHigh.y = kHalfY;
    self->mHigh.z = kHalfZ;
    self->mLow.x = -kHalfX;
    self->mLow.y = -kHalfY;
    self->mLow.z = -kHalfZ;
    PSVECAdd(&self->mPlace, &self->mHigh, &self->mHigh);
    PSVECAdd(&self->mPlace, &self->mLow, &self->mLow);
    for (n = 0; n < 1; n++) {   /* one bunch only; LeakStream.c has the same loop with several */
        for (i = 0; i < kPuffs; i++) {
            yaw = kTurn * Random01();
            pitch = kTurn * Random01();
            speed = 6.0f + 8.0f * Random01();
            velocity->x = speed * cosf(pitch) * cosf(yaw);
            velocity->y = speed * sinf(pitch);
            velocity->z = speed * cosf(pitch) * sinf(yaw);
            point->x = kHalfX * RandomBothWays();
            point->y = kHalfY * RandomBothWays();
            point->z = kHalfZ * RandomBothWays();
            PSVECAdd(&self->mPlace, point, point);
            u = Random() & 1;
            v = Random() & 1;
            sprite->u0 = us[u];
            sprite->v0 = vs[v];
            sprite->u1 = us[1 - u];
            sprite->v1 = vs[1 - v];
            sprite->r = 255;
            sprite->g = 255;
            sprite->b = 255;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            self->mAlphas[n * kPuffs + i] = i % 8;
            sprite->a = (f32)(i % 8);
            sprite++;
            point++;
            velocity++;
        }
    }
    memcpy(self->mPoints, self->mPrim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kPuffs * sizeof(PrimSprite));
}

static s32 LeakCloudInit(LeakCloud* self, const Vec4* at) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0x88909E);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0404, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mPriority = 0xFFF;
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    self->mTime = 0;
    self->mPlace = *at;
    LeakCloudMake(self, texture);
    sCloud = self;
    return 0;
}

void* fn_7F22B074(const Vec4* at) {
    LeakCloud* self;

    if (sCloud != NULL) {
        sCloud->mTime = 0;
        sCloud->mPlace = *at;
        sCloud->mHigh.x = kHalfX;
        sCloud->mHigh.y = kHalfY;
        sCloud->mHigh.z = kHalfZ;
        sCloud->mLow.x = -kHalfX;
        sCloud->mLow.y = -kHalfY;
        sCloud->mLow.z = -kHalfZ;
        PSVECAdd(at, &sCloud->mHigh, &sCloud->mHigh);
        PSVECAdd(at, &sCloud->mLow, &sCloud->mLow);
        return sCloud;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(LeakCloud), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LeakCloudUpdate, (ActorFunc)LeakCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakCloudInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
