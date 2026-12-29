#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/DustSpurt.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* Sixteen puffs that shoot out one way and spread: one more flies off in each frame, or all at once (kDustBurst). They stop at walls, at the
   ground and at the water. */

#define PI 3.1415937f               /* the game's */

enum { kPuffs = 16 };

enum { kPuffStopped = 0x100 };      /* mFlags of a puff; the rest is its number */

typedef struct DustSpurt {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 mLife;                      /* 0x034 */
    s32 mFullLife;                  /* 0x038 */
    s16 mIsSideways;                /* 0x03C  mWay is nearly along x */
    s16 mCount;                     /* 0x03E  how many have flown off */
    f32 mSpeed;                     /* 0x040 */
    Vec4 mPlace;                    /* 0x044 */
    Vec4 mWay;                      /* 0x054 */
    Vec4 mVelocities[kPuffs];       /* 0x064  w: its speed */
    Vec4 mSizes[kPuffs];            /* 0x164  width, height; z and w are what they grow by */
    s16 mFlags[kPuffs];             /* 0x264 */
    Vec4 mPlaces[kPuffs];           /* 0x284 */
    s32 mKind;                      /* 0x384 */
} DustSpurt;
CHECK_SIZEOF(DustSpurt, 0x388);

/* 1: it met a wall, the ground or the water, and stands still from now on. */
static s32 PuffMeets(Vec4* at, Vec4* velocity, f32 square) {
    s32 isMet;
    Vec4 way;
    s32 found;
    ControlWall walls[2];
    ControlWall floors[2];
    s32 radius = sqrtf(square);
    s32 kinds[2];
    f32 heights[2];

    isMet = 0;
    if (fn_7F1081A8(MapsGrounds(gTextureSet), at, radius, 15, 16, radius)) {
        fn_7F108634(walls, kinds);
        fn_7F108740(&way);
        PSVEC4Add(at, &way, at);
        isMet = 1;
    }
    found = fn_7F106A30(MapsGrounds(gTextureSet), at, 15, 16) & 1;
    if (found) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        if (found && at->y < heights[0] + radius) {
            at->y = heights[0] + radius;
            isMet = 1;
        }
    }
    if (at->y > lbl_80556DEC - radius) {
        at->y = heights[1] - radius;                /* the game's mistake: the ceiling, if any was looked for */
        isMet = 1;
    }
    if (isMet) {
        velocity->x = 0.0f;
        velocity->y = 0.0f;
        velocity->z = 0.0f;
        velocity->w = 0.0f;
    }
    return isMet;
}

static void DustSpurtUpdate(DustSpurt* self) {
    Vec4* velocity;
    s16* flags;
    Vec4* place;
    s32 i;
    Vec4* point;
    PrimSprite* puff;
    Prim* prim = self->mPrim;
    Matrix matrix;
    Vec4 step;

    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    puff = prim->mVertices[prim->mBuffer];
    PSVEC4Scale(&self->mWay, &step, self->mSpeed);
    PSVEC4Add(&self->mPlace, &step, &self->mPlace);
    if (self->mSpeed > 0.4f) {
        self->mSpeed *= 0.8f;
    }
    if (self->mKind != 3 && self->mCount < kPuffs) {
        f32 angle, pitch, yaw;
        Vec4* to;

        angle = RandomBothWays();
        pitch = 0.333f * PI * angle;
        yaw = PI / 2.0f * RandomBothWays();
        angle *= PI;
        {
            Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};

            fn_7F22F204(&matrix, &self->mWay, &up, &lbl_7F493220);
        }
        if (self->mIsSideways & 1) {
            MatrixTurnY(&matrix, &matrix, yaw);
            MatrixTurnX(&matrix, &matrix, pitch);
        } else {
            MatrixTurnX(&matrix, &matrix, pitch);
            MatrixTurnY(&matrix, &matrix, yaw);
        }
        to = &self->mPlaces[self->mCount];
        *to = self->mPlace;
        to = &self->mVelocities[self->mCount];
        *to = matrix.mRow[2];
        if (self->mKind == 4) {
            self->mVelocities[self->mCount].w = self->mSpeed * (0.5f + 0.25f * Random01());
            self->mSizes[self->mCount].z = 2.0f * (0.8f * cosf(angle));
            self->mSizes[self->mCount].w = 2.0f * (0.8f * sinf(angle));
        } else {
            self->mSizes[self->mCount].z = 0.8f * cosf(angle);
            self->mSizes[self->mCount].w = 0.8f * sinf(angle);
            self->mVelocities[self->mCount].w = self->mSpeed * (1.0f + 0.5f * Random01());
        }
        puff[self->mCount].a = 0x10;
        self->mSizes[self->mCount].x = 0.0f;
        self->mSizes[self->mCount].y = 0.0f;
    }
    self->mCount++;
    TransformSet(&gChannels[0].mWorldToScreen);
    for (i = 0; i < kPuffs && self->mLife + i <= self->mFullLife; i++) {
        f32 near = 0.0f;
        f32 depth;
        f32 left;
        Vec4 at;

        flags = &self->mFlags[i];
        if (*flags & kPuffStopped) {
            *point = self->mPlaces[i];
        } else {
            self->mSizes[i].x += self->mSizes[i].z;
            self->mSizes[i].y += self->mSizes[i].w;
            velocity = &self->mVelocities[i];
            at = *velocity;
            at.w = 0.0f;
            PSVEC4Scale(&at, &at, self->mVelocities[i].w);
            place = &self->mPlaces[i];
            PSVEC4Add(place, &at, &at);
            if (i == self->mLife % 16) {
                if (PuffMeets(&at, velocity,
                              self->mSizes[i].x * self->mSizes[i].x + self->mSizes[i].y * self->mSizes[i].y)) {
                    *flags |= kPuffStopped;
                }
            }
            *place = at;
            *point = at;
            if (self->mVelocities[i].w > 3.0f) {
                self->mVelocities[i].w *= 0.6f;
            }
        }
        TransformPoints(point, &at, 1);
        depth = -at.w;
        if (depth > 51.0f) {
            near = 1.0f;
            if (depth < 1051.0f) {
                near = (depth - 51.0f) / 1051.0f;
            }
        }
        if (self->mLife < i + 64) {
            left = (self->mLife - i) / 4.0f;

            if (left < 0.0f) {
                left = 0.0f;
            }
            puff->a = 1.8f * (left * near);
        } else {
            puff->a = 1.8f * (16.0f * near);
        }
        puff->mWidth = self->mSizes[i].x;
        puff->mHeight = self->mSizes[i].y;
        point++;
        puff++;
    }
    if (--self->mLife < 0) {
        ActorEnd(self);
    }
}

static void DustSpurtEnd(DustSpurt* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 DustSpurtInit(DustSpurt* self, Vec4* place, Vec4* way, s32 kind, f32 speed) {
    Prim* prim;
    Vec4* point;
    PrimSprite* puff;
    s32 r, g, b;
    s32 i;
    Texture* texture;
    Matrix matrix;
    Vec4 forward;

    if (place->y > lbl_80556DEC) {
        return -1;
    }
    self->mSpeed = speed;
    self->mIsSideways = 0;
    self->mCount = 0;
    self->mKind = kind;
    texture = TextureFind(0xEE6F05);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    point = prim->mPoints[0];
    puff = prim->mVertices[0];
    if (kind != 0) {
        self->mFullLife = self->mLife = 100;
        if (kind == 1) {
            prim->mFlags |= kPrimFog;
            r = 0x20;
            g = 0x20;
            b = 0x20;
            prim->mAlpha = 0x42;
        } else if (kind == 2) {
            prim->mFlags |= kPrimFog;
            r = 0x1E;
            g = 0x14;
            b = 5;
            prim->mAlpha = 0x48;
        } else if (kind == 3) {
            self->mFullLife = self->mLife = 80;
            r = -0xFE;
            g = -0xD3;
            b = -0xD3;
            prim->mAlpha = 0x42;
        } else if (kind == 4) {
            self->mFullLife = self->mLife = 100;
            r = -0xFE;
            g = -0xD3;
            b = -0xD3;
            prim->mAlpha = 0x42;
        } else {
            r = 0;
            g = 0;
            b = 0;
        }
    } else {
        self->mFullLife = self->mLife = 500;
        r = -0xFE;
        g = -0xDD;
        b = -0xDD;
        prim->mAlpha = 0x42;
    }
    VecNormalize(way, &forward);
    forward.w = 0.0f;
    if ((f32)fn_7F030A40(PSVECDotProduct(&kIdentity, &forward)) >= 0.999f) {
        self->mIsSideways |= 1;
    }
    self->mWay = forward;
    self->mPlace = *place;
    for (i = 0; i < kPuffs; i++) {
        *point = lbl_7F493220;
        point++;
        puff->r = r & 0xFF;
        puff->g = g & 0xFF;
        puff->b = b & 0xFF;
        puff->a = 0;
        puff->u0 = 0;
        puff->v0 = 0;
        puff->u1 = 0x1000;
        puff->v1 = 0x1000;
        puff->mWidth = 0;
        puff->mHeight = 0;
        puff++;
        self->mFlags[i] = i;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    if (kind == 3) {
        s32 k;
        for (k = 0; k < kPuffs; k++) {
            s32 i = k;
            f32 angle = RandomBothWays();
            f32 pitch = 0.333f * PI * angle;
            f32 yaw = PI / 2.0f * RandomBothWays();

            angle *= PI;
            {
                Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};

                fn_7F22F204(&matrix, &self->mWay, &up, &lbl_7F493220);
            }
            if (self->mIsSideways & 1) {
                MatrixTurnY(&matrix, &matrix, yaw);
                MatrixTurnX(&matrix, &matrix, pitch);
            } else {
                MatrixTurnX(&matrix, &matrix, pitch);
                MatrixTurnY(&matrix, &matrix, yaw);
            }
            self->mPlaces[i] = self->mPlace;
            self->mVelocities[i] = matrix.mRow[2];
            self->mVelocities[i].w = self->mSpeed * (1.0f + 0.5f * Random01());
            puff[i].a = 0x10;       /* puff is at the end of the first buffer by now: the second one, if that follows it */
            self->mSizes[i].x = 0.0f;
            self->mSizes[i].y = 0.0f;
            self->mSizes[i].z = 1.5f * (0.8f * cosf(angle));
            self->mSizes[i].w = 1.5f * (0.8f * sinf(angle));
        }
    }
    return 0;
}

void* NewDustSpurt(Vec4* place, Vec4* way, s32 kind, f32 speed) {
    DustSpurt* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(9, 0x2000, sizeof(DustSpurt), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustSpurtUpdate, (ActorFunc)DustSpurtEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DustSpurtInit(self, place, way, kind, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
