#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/EffectMath.h"
#include "Game/Ground.h"
#include "Game/HotSpot.h"
#include "Game/Map.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

typedef struct HotLight {
    Vec4 mPlace;                    /* 0x00 */
    f32 mSpeed;                     /* 0x10 */
    u8 x14_[4];
    s32 mAlpha;                     /* 0x18 */
    s32 mLeft;                      /* 0x1C */
    f32 mFacing;                    /* 0x20  HotSpot.mFacing when it was made */
    s32 mLife;                      /* 0x24 */
    struct HotLight* mNext;        /* 0x28 */
} HotLight;
CHECK_SIZEOF(HotLight, 0x2C);

typedef struct HotSpot {
    Actor mActor;                   /* 0x00 */
    HotLight* mLights;             /* 0x30 */
    HotLight* mFirst;              /* 0x34  the ones that are seen */
    HotLight* mFree;               /* 0x38 */
    s32 mCount;                     /* 0x3C  of those that are seen */
    Prim* mPrim;                    /* 0x40  the lights */
    Prim* mGlow;                    /* 0x44  three squares, one over the other */
    u8 x48_[4];
    Matrix mMatrix;                 /* 0x4C */
    Vec4 mPlace;                    /* 0x8C */
    Vec4 mPlaceBefore;              /* 0x9C */
    s16 mTime;                      /* 0xAC  5 less each frame; -1000: no end */
    s16 mPerSize;                   /* 0xAE  lights for each tenth of the size */
    s16 mGroups;                    /* 0xB0 */
    s16 mInGroup;                   /* 0xB2 */
    f32 mSize;                      /* 0xB4 */
    u8 xb8_[4];
    f32 mSpeed;                     /* 0xBC */
    u32 mColor;                     /* 0xC0 */
    u8 mIsOn;                       /* 0xC4 */
    u8 mHitsWalls;                  /* 0xC5 */
    f32 mFacing;                    /* 0xC8  0 to 1: how much it looks at the camera */
    u8 xcc_[0x10];
    s32 mFadeTime;                  /* 0xDC  5 less each frame */
    s32 mFadeLength;                /* 0xE0 */
    s32 mFadeTo, mFadeFrom;         /* 0xE4 */
    s32 mAlpha;                     /* 0xEC */
    s32 mNumber;                    /* 0xF0  of the last light made */
    Vec4 mGoal;                     /* 0xF4 */
    Vec4 mUp;                       /* 0x104  the direction it looks in, or that of the wall it met */
    s32 mWanted;                    /* 0x114 */
    Vec4 mCorners[4];               /* 0x118 */
    f32 mReach;                     /* 0x158 */
    f32 mHigher;                    /* 0x15C */
} HotSpot;
CHECK_SIZEOF(HotSpot, 0x160);

static const f32 kNone = 0.0f;       /* from a header of the original */

#define kAlways -1000
enum { kLightsInGroup = 32, kGlowSquares = 3 };

static f32 sSizes[21] = {0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 2.0f, 2.1f, 2.2f, 2.3f, 2.4f, 2.6f,
                         0.0f};
static f32 sParts[21] = {0.8f, 0.9f, 1.0f, 0.7f, 0.425f, 0.375f, 0.425f, 0.4f, 0.375f, 0.35f, 0.325f, 0.3f, 0.275f, 0.25f, 0.225f, 0.2f, 0.175f,
                         0.15f, 0.125f, 0.1f, 0.0f};

static void HotSpotDraw(HotSpot* self) {
    Vec4* corner;
    HotLight* light;
    HotLight* before = NULL;
    s32 count = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    s32 square;
    f32 scale;
    s32 all, left;
    HotLight* next;
    PrimVertex* vertex;
    s32 alpha, i;
    f32 part, size;

    light = self->mFirst;
    left = all = self->mCount;
    if (light != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (light != NULL) {
        next = light->mNext;
        part = (f32)(all - left) / (f32)all;
        size = CurveAt(sSizes, part);
        CurveAt(sParts, part + (1.0f - light->mFacing));
        if (self->mIsOn == 1) {
            Vec4 way;

            EffectSubtract(&way, &self->mGoal, &self->mPlace);
            EffectScale(&way, &way, 1.3f);
            EffectScale(&light->mPlace, &way, (f32)(count + 1) / (f32)self->mNumber);
            EffectAdd(&light->mPlace, &light->mPlace, &self->mPlace);
            *point = light->mPlace;
            point++;
            sprite->r = self->mColor;
            sprite->g = self->mColor >> 8;
            sprite->b = self->mColor >> 16;
            sprite->a = self->mAlpha / 4.0f;
            sprite->mWidth = self->mSize * size;
            sprite->mHeight = self->mSize * size;
            sprite++;
        } else {
            *point = lbl_7F493220;
            point++;
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
            light->mLeft = -1;
        }
        if (light->mLeft < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = light->mNext;
            }
            light->mNext = self->mFree;
            self->mFree = light;
            self->mCount--;
        } else {
            before = light;
        }
        light = next;
        count++;
        left--;
    }
    if (count != 0) {
        while (count < self->mGroups * self->mInGroup) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite++;
            *point = lbl_7F493220;
            point++;
            count++;
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
        self->mNumber = 0;
    }

    self->mGlow->mBuffer ^= 1;
    corner = self->mGlow->mPoints[self->mGlow->mBuffer];
    vertex = self->mGlow->mVertices[self->mGlow->mBuffer];
    if (self->mIsOn == 1) {
        Vec4 up;
        Matrix at;
        Vec4 side, stretch;

        alpha = 6.0f * self->mFacing < kNone ? kNone : 2.0f * (self->mAlpha * self->mFacing);
        if (alpha > 0xFF) {
            alpha = 0xFF;
        }
        up.x = kNone;
        up.y = 1.0f;
        up.z = kNone;
        up.w = 1.0f;
        EffectCross(&side, &up, &self->mUp);
        EffectCross(&self->mUp, &side, &up);
        at.mRow[0] = side;
        at.mRow[1] = up;
        at.mRow[2] = self->mUp;
        at.mRow[3] = self->mGoal;
        TransformSet(&at);
        scale = 0.77f + (self->mPlace.y - self->mGoal.y) / 2000.0f / 3.0f;
        stretch.x = scale;
        stretch.y = 1.0f;
        stretch.z = scale;
        stretch.w = 1.0f;
        TransformScale(&stretch);
        for (square = 0; square < kGlowSquares; square++) {
            TransformPoints(self->mCorners, corner, 4);
            corner += 4;
            for (i = 0; i < 4; i++) {
                vertex->r = self->mColor;
                vertex->g = self->mColor >> 8;
                vertex->b = self->mColor >> 16;
                vertex->a = i == 2 || i == 3 ? alpha >> 1 : alpha;
                vertex++;
            }
        }
        self->mGlow->mFlags &= ~kPrimHidden;
    } else {
        self->mGlow->mFlags |= kPrimHidden;
    }
}

static void HotSpotAdd(HotSpot* self) {
    Vec4 start, facing, way, step;
    Camera* camera;
    f32 look;
    s32 i;
    HotLight* light;

    if (self->mPerSize == 0) {
        return;
    }
    camera = ViewGet(0);
    facing.x = camera->mEye.x - camera->mTarget.x;
    facing.y = camera->mEye.y - camera->mTarget.y;
    facing.z = camera->mEye.z - camera->mTarget.z;
    facing.w = 1.0f;
    EffectDirection(&facing, &facing);
    way = self->mMatrix.mRow[2];
    EffectDirection(&way, &way);
    look = PSVECDotProduct(&way, &facing);
    if (look < kNone) {
        look = (1.0f + look) / 2.0f;
    } else {
        look = look / 2.0f + 0.5f;
    }
    self->mFacing = look;
    for (i = self->mNumber; i < self->mWanted; i++) {
        light = self->mFree;
        if (light == NULL) {
            break;
        }
        self->mFree = light->mNext;
        light->mNext = self->mFirst;
        self->mFirst = light;
        start = lbl_7F493220;
        EffectSubtract(&step, &self->mPlace, &start);
        EffectScale(&light->mPlace, &step, (f32)(i + 1) / (f32)self->mWanted);
        EffectAdd(&light->mPlace, &light->mPlace, &start);
        light->mSpeed = self->mSpeed;
        light->mAlpha = self->mAlpha / 2;
        light->mLeft = light->mLife = 5.0f * (1.0f + light->mAlpha / light->mSpeed);
        light->mFacing = look;
        self->mCount++;
    }
    self->mNumber = self->mWanted;
}

static void HotSpotUpdate(HotSpot* self) {
    f32 lights;

    if (self->mFadeTime > 0) {
        self->mAlpha = self->mFadeFrom + (self->mFadeTo - self->mFadeFrom) * ((f32)(self->mFadeLength - self->mFadeTime) / self->mFadeLength);
        self->mFadeTime -= 5;
    } else {
        self->mFadeTime = 0;
    }
    self->mUp = self->mMatrix.mRow[2];
    EffectDirection(&self->mUp, &self->mUp);
    EffectScale(&self->mUp, &self->mUp, self->mReach);
    EffectAdd(&self->mGoal, &self->mUp, &self->mPlace);
    self->mGoal.y += self->mHigher;
    if (self->mHitsWalls == 1) {
        if (fn_7F10B744(MapsGrounds(gTextureSet), &self->mPlace, &self->mGoal, 3, 0, 0)) {
            ControlWall wall;
            Vec4 normal, hit;
            s32 kinds;

            fn_7F10B784(&wall, &kinds);
            fn_7F10B7A4(&normal);
            fn_7F10B7C4(&hit);
            self->mGoal = hit;
            self->mUp = normal;
            self->mGoal.y += 50.0f;
        }
    }
    EffectDirection(&self->mUp, &self->mUp);
    lights = EffectDistance(&self->mPlace, &self->mGoal);
    self->mWanted = self->mPerSize * (lights / (0.1f * self->mSize));
    if (self->mTime < 0 && self->mTime != kAlways) {
        self->mTime = -1;
    } else {
        HotSpotAdd(self);
        if (self->mTime != kAlways) {
            self->mTime -= 5;
        }
    }
    HotSpotDraw(self);
}

static void HotSpotEnd(HotSpot* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mGlow != NULL) {
        self->mGlow = fn_7F1C6BB4(self->mGlow);
    }
    if (self->mLights != NULL) {
        MemoryFreeLater(self->mLights);
    }
}

static void LightsJoin(HotLight* light, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        light->mNext = light + 1;
        light++;
    }
    light->mNext = NULL;
}

static void HotSpotFill(Prim* prim, Texture* texture, s32 count) {
    s32 i;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];
    s32 k;

    for (i = 0; i < count / kLightsInGroup; i++) {
        for (k = 0; k < kLightsInGroup; k++) {
            sprite0->r = sprite1->r = 0;
            sprite0->g = sprite1->g = 0;
            sprite0->b = sprite1->b = 0;
            sprite0->a = sprite1->a = 0;
            sprite0->u0 = sprite1->u0 = 0;
            sprite0->v0 = sprite1->v0 = 0;
            sprite0->u1 = sprite1->u1 = 0x1000;
            sprite0->v1 = sprite1->v1 = 0x1000;
            sprite0->mWidth = sprite1->mWidth = 0;
            sprite0->mHeight = sprite1->mHeight = 0;
            sprite0++;
            sprite1++;
            *point0++ = lbl_7F493220;
            *point1++ = lbl_7F493220;
        }
    }
}

/* one corner in both buffers */
#define CORNER(n, tu, tv, flags)                            \
    vertex0[n].u = tu;                                      \
    vertex1[n].u = tu;                                      \
    vertex0[n].v = tv;                                      \
    vertex1[n].v = tv;                                      \
    vertex0[n].q = 0x1000;                                  \
    vertex1[n].q = 0x1000;                                  \
    vertex0[n].mFlags = flags;                              \
    vertex1[n].mFlags = flags;                              \
    vertex0[n].r = 0;                                       \
    vertex1[n].r = 0;                                       \
    vertex0[n].g = 0;                                       \
    vertex1[n].g = 0;                                       \
    vertex0[n].b = 0;                                       \
    vertex1[n].b = 0;                                       \
    vertex0[n].a = 0x24;                                    \
    vertex1[n].a = 0x24

static s32 HotSpotInit(HotSpot* self) {
    Texture* texture;
    Prim* prim;
    Texture* glowTexture;
    Vec4* point0;
    Vec4* point1;
    PrimVertex* vertex0;
    PrimVertex* vertex1;
    s32 square, i;

    texture = TextureFind(NameHash("hotspot00_msk"));
    if (self->mGroups * self->mInGroup < 2) {
        return -1;
    }
    self->mLights = GV_AllocMemory(sizeof(HotLight) * self->mGroups * self->mInGroup);
    if (self->mLights == NULL) {
        return -1;
    }
    LightsJoin(self->mLights, self->mGroups * self->mInGroup);
    self->mFirst = NULL;
    self->mFree = self->mLights;
    self->mCount = 0;
    prim = self->mPrim = PrimNew(0xB0004, self->mGroups, self->mInGroup, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    HotSpotFill(prim, texture, self->mGroups * self->mInGroup);
    glowTexture = TextureFind(NameHash("hotspot00_msk"));
    self->mGlow = PrimNew(0xB0002, 1, kGlowSquares * 4, 0);
    if (self->mGlow == NULL) {
        return -1;
    }
    self->mGlow->mFlags |= 0x3000;
    self->mGlow->mFlags |= 0xE000;
    PrimSetTexture(self->mGlow, glowTexture);
    self->mGlow->mAlpha = 0x48;
    point0 = self->mGlow->mPoints[0];
    point1 = self->mGlow->mPoints[1];
    vertex0 = self->mGlow->mVertices[0];
    vertex1 = self->mGlow->mVertices[1];
    for (square = 0; square < kGlowSquares; square++) {
        CORNER(0, 0, 0, 0x8FFF);
        CORNER(1, 0x1000, 0, 0x8FFF);
        CORNER(2, 0, 0x1000, 0xFFF);
        CORNER(3, 0x1000, 0x1000, 0xFFF);
        vertex0 += 4;
        vertex1 += 4;
        for (i = 0; i < 4; i++) {
            *point0++ = lbl_7F493220;
            *point1++ = lbl_7F493220;
        }
    }
    return 0;
}

static s32 HotSpotMessage(HotSpot* self, s32 message, s32 value) {
    s32* from = (s32*)value;

    switch (message) {
    case 0:
        self->mPerSize = 1;
        self->mSize = from[1] / 100.0f;
        self->mCorners[0].x = 3.0f * -self->mSize;
        self->mCorners[0].y = kNone;
        self->mCorners[0].z = 5.0f * -self->mSize;
        self->mCorners[0].w = 1.0f;
        self->mCorners[1].x = 3.0f * self->mSize;
        self->mCorners[1].y = kNone;
        self->mCorners[1].z = 5.0f * -self->mSize;
        self->mCorners[1].w = 1.0f;
        self->mCorners[2].x = 3.0f * -self->mSize;
        self->mCorners[2].y = kNone;
        self->mCorners[2].z = 5.0f * self->mSize;
        self->mCorners[2].w = 1.0f;
        self->mCorners[3].x = 3.0f * self->mSize;
        self->mCorners[3].y = kNone;
        self->mCorners[3].z = 5.0f * self->mSize;
        self->mCorners[3].w = 1.0f;
        self->mTime = 1;
        self->mSpeed = from[2] / 100.0f;
        self->mReach = from[3];
        self->mHigher = from[4];
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 3:
        if (from[1] == 1) {
            self->mIsOn = 1;
        } else {
            self->mIsOn = 0;
        }
        break;
    case 4:
        if (from[1] == 1) {
            self->mHitsWalls = 1;
        } else {
            self->mHitsWalls = 0;
        }
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        self->mPlaceBefore = self->mPlace;
        self->mPlace = self->mMatrix.mRow[3];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewHotSpot(Matrix* at, s32 count, u32 color) {
    HotSpot* self = ActorNew(9, kActorNoLowMemory, sizeof(HotSpot), 0);

    if (self != NULL) {
        self->mTime = -1;
        self->mGroups = (count + kLightsInGroup - 1) / kLightsInGroup;
        self->mInGroup = kLightsInGroup;
        self->mMatrix = *at;
        self->mColor = color;
        self->mFadeFrom = self->mFadeTo = self->mAlpha = self->mColor >> 24;
        self->mFadeTime = 0;
        self->mFadeLength = 0;
        self->mPlace = lbl_7F493220;
        self->mPlaceBefore = lbl_7F493220;
        self->mIsOn = 0;
        self->mHitsWalls = 1;
        self->mNumber = 0;
        self->mReach = kNone;
        self->mHigher = kNone;
        ActorSetFuncs(self, (ActorFunc)HotSpotUpdate, (ActorFunc)HotSpotEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HotSpotInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)HotSpotMessage);
    }
    return self;
}
