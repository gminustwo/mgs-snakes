#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/EffectMath.h"
#include "Game/SpreadEffects.h"

/* Long thin pictures that fly out from a place, turned toward the camera about their own length. */

#define PI 3.1415927f
#define DEGREES(x) ((x) * 2048 / 180.0f)            /* 4096 a turn */

/* The lower half of a number that an s16 may not hold. C leaves that open: the game's compiler cuts it off, clang goes on with all of it. */
#ifdef __MWERKS__
#define LOWER_HALF(x) (x)
#else
#define LOWER_HALF(x) (s32)(x)
#endif

typedef struct Ray {
    Vec4 mCorners[4];               /* 0x00 */
    Vec4 mVelocity;                 /* 0x40 */
    u8 x50_[4];
    Vec4 mPlace;                    /* 0x54  where it began */
    s32 mLife;                      /* 0x64  1/300 s */
    s32 mFullLife;                  /* 0x68 */
    struct Ray* mNext;              /* 0x6C */
} Ray;
CHECK_SIZEOF(Ray, 0x70);

typedef struct LightRays {
    Actor mActor;                   /* 0x00 */
    Ray* mRays;                     /* 0x30 */
    Ray* mUsed;                     /* 0x34 */
    Ray* mUnused;                   /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mAt;                     /* 0x44 */
    s16 mTime;                      /* 0x84  as long as it is 0 or more, new ones come; -1: none */
    s16 mPerFrame;                  /* 0x86 */
    s16 mPieces;                    /* 0x88 */
    s16 mPoints;                    /* 0x8A  of a piece */
    f32 mDistance;                  /* 0x8C  from the place to where they begin, and 0 to 40 % less */
    s16 mLife;                      /* 0x90 */
    f32 mSpeed;                     /* 0x94  the same */
    s32 mPitch;                     /* 0x98  degrees from here on; the two are added */
    s32 mYaw;                       /* 0x9C */
    s32 mPitchMore;                 /* 0xA0 */
    s32 mPitchRandom;               /* 0xA4 */
    s32 mYawMore;                   /* 0xA8 */
    s32 mYawRandom;                 /* 0xAC */
    f32 mLength;                    /* 0xB0  half of it */
    f32 mWidth;                     /* 0xB4 */
    u32 mColor;                     /* 0xB8 */
    u8 mIsOn;                       /* 0xBC */
} LightRays;
CHECK_SIZEOF(LightRays, 0xC0);

/* How bright a ray is during its life. */
static f32 sBrightness[21] = {0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f,
    0.2f, 0.1f, 0.0f};

static void LightRaysMove(LightRays* self) {
    Ray* ray = self->mUsed;
    Ray* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    Ray* next;
    s32 r, g, b, a;
    s32 i;
    f32 part;

    if (ray != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (ray != NULL) {
        next = ray->mNext;
        part = CurveAt(sBrightness, (f32)(ray->mFullLife - ray->mLife) / ray->mFullLife);
        r = self->mColor & 0xFF;
        g = self->mColor >> 8 & 0xFF;
        b = self->mColor >> 16 & 0xFF;
        a = self->mColor >> 24 & 0xFF;
        if (self->mIsOn == 1) {
            if (ray->mLife > 0) {
                ray->mCorners[0].x += ray->mVelocity.x * EffectSpeed();
                ray->mCorners[0].y += ray->mVelocity.y * EffectSpeed();
                ray->mCorners[0].z += ray->mVelocity.z * EffectSpeed();
                ray->mCorners[1].x += ray->mVelocity.x * EffectSpeed();
                ray->mCorners[1].y += ray->mVelocity.y * EffectSpeed();
                ray->mCorners[1].z += ray->mVelocity.z * EffectSpeed();
                ray->mCorners[2].x += ray->mVelocity.x * EffectSpeed();
                ray->mCorners[2].y += ray->mVelocity.y * EffectSpeed();
                ray->mCorners[2].z += ray->mVelocity.z * EffectSpeed();
                ray->mCorners[3].x += ray->mVelocity.x * EffectSpeed();
                ray->mCorners[3].y += ray->mVelocity.y * EffectSpeed();
                ray->mCorners[3].z += ray->mVelocity.z * EffectSpeed();
            }
            r = r * part;
            g = g * part;
            b = b * part;
            a = a * part;
            for (i = 0; i < 4; i++) {
                *point++ = ray->mCorners[i];
                vertex->r = r;
                vertex->g = g;
                vertex->b = b;
                vertex->a = a;
                vertex++;
            }
        } else {
            for (i = 0; i < 4; i++) {
                *point++ = lbl_7F493220;
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
            }
        }
        ray->mLife -= 5.0f * EffectSpeed();
        if (!self->mIsOn || ray->mLife < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = ray->mNext;
            }
            ray->mNext = self->mUnused;
            self->mUnused = ray;
        } else {
            before = ray;
        }
        ray = next;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPoints / 4; count++) {
            for (i = 0; i < 4; i++) {
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
                *point++ = lbl_7F493220;
            }
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

static void LightRaysAdd(LightRays* self) {
    Vec4 way;
    Vec4 at;
    Vec4 along;
    Vec4 length;
    Vec4 look;
    Vec4 side;
    Angles angles;
    s32 i;
    Ray* ray;
    Camera* camera;
    f32 distance, speed, yaw;

    for (i = 0; i < self->mPerFrame; i++) {
        ray = self->mUnused;
        if (ray == NULL) {
            break;
        }
        self->mUnused = ray->mNext;
        ray->mNext = self->mUsed;
        self->mUsed = ray;
        distance = self->mDistance;
        distance = 0.6f * distance + 0.4f * distance * Random01();
        speed = self->mSpeed;
        speed = 0.6f * speed + 0.4f * speed * Random01();
        yaw = Atan2F(self->mAt.mRow[2].x, self->mAt.mRow[2].z);
        angles.x = LOWER_HALF(DEGREES(self->mPitchRandom) * Random01() + (DEGREES(self->mPitch) + DEGREES(self->mPitchMore)));
        angles.y = LOWER_HALF(2048.0f * yaw / PI + DEGREES(self->mYaw));
        if (angles.x < 0x400 || angles.x > 0xC00) {
            angles.y = angles.y - (DEGREES(self->mYawRandom) * Random01() + DEGREES(self->mYawMore));
        } else {
            angles.y = angles.y + (DEGREES(self->mYawRandom) * Random01() + DEGREES(self->mYawMore));
        }
        angles.z = 0;
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = speed;
        way.w = 1.0f;
        TransformMake(&lbl_7F493220, &angles);
        TransformPoints(&way, &ray->mVelocity, 1);
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = distance;
        way.w = 1.0f;
        angles.x = DEGREES(10) * Random01() + angles.x;
        at = self->mAt.mRow[3];
        TransformMake(&at, &angles);
        TransformPoints(&way, &ray->mPlace, 1);
        EffectDirection(&along, &ray->mVelocity);
        EffectScale(&along, &along, self->mLength);
        EffectAdd(&ray->mCorners[0], &ray->mPlace, &along);
        EffectScale(&along, &along, -1.0f);
        EffectAdd(&ray->mCorners[3], &ray->mPlace, &along);
        camera = ViewGet(0);
        EffectSubtract(&look, &camera->mTarget, &camera->mEye);
        EffectSubtract(&length, &ray->mCorners[0], &ray->mCorners[3]);
        EffectDirection(&look, &look);
        EffectDirection(&length, &length);
        EffectCross(&side, &length, &look);
        EffectDirection(&side, &side);
        EffectScale(&side, &side, self->mWidth);
        EffectAdd(&ray->mCorners[1], &ray->mPlace, &side);
        EffectScale(&side, &side, -1.0f);
        EffectAdd(&ray->mCorners[2], &ray->mPlace, &side);
        ray->mLife = ray->mFullLife = self->mLife;
    }
}

void EffectCross(Vec4* to, Vec4* a, Vec4* b) {
    to->x = a->y * b->z - a->z * b->y;
    to->y = a->z * b->x - a->x * b->z;
    to->z = a->x * b->y - a->y * b->x;
    to->w = 1.0f;
}

void EffectSubtract(Vec4* to, Vec4* a, Vec4* b) {
    to->x = a->x - b->x;
    to->y = a->y - b->y;
    to->z = a->z - b->z;
    to->w = 1.0f;
}

void EffectAdd(Vec4* to, Vec4* a, Vec4* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
    to->w = 1.0f;
}

static void LightRaysUpdate(LightRays* self) {
    if (self->mTime < 0) {
        self->mTime = -1;
    } else {
        LightRaysAdd(self);
    }
    self->mTime -= 5;
    LightRaysMove(self);
}

static void LightRaysEnd(LightRays* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mRays != NULL) {
        MemoryFreeLater(self->mRays);
    }
}

static void RaysLink(Ray* ray, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        ray->mNext = ray + 1;
        ray++;
    }
    ray->mNext = NULL;
}

/* One corner, the same in both buffers. */
#define SET_VERTEX(n, tu, tv, flags) \
    vertex0[n].u = tu;               \
    vertex1[n].u = tu;               \
    vertex0[n].v = tv;               \
    vertex1[n].v = tv;               \
    vertex0[n].q = 0x1000;           \
    vertex1[n].q = 0x1000;           \
    vertex0[n].mFlags = flags;       \
    vertex1[n].mFlags = flags;       \
    vertex0[n].r = 0;                \
    vertex1[n].r = 0;                \
    vertex0[n].g = 0;                \
    vertex1[n].g = 0;                \
    vertex0[n].b = 0;                \
    vertex1[n].b = 0;                \
    vertex0[n].a = 0x24;             \
    vertex1[n].a = 0x24

static void LightRaysMakePrim(Prim* prim, Texture* texture, s32 count) {
    s32 pieces = count / 128;
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];

    for (i = 0; i < pieces; i++) {
        for (k = 0; k < 32; k++) {
            SET_VERTEX(0, 0, 0, 0x8FFF);
            SET_VERTEX(1, 0x1000, 0, 0x8FFF);
            SET_VERTEX(2, 0, 0x1000, 0xFFF);
            SET_VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex0 += 4;
            vertex1 += 4;
        }
        *point0++ = lbl_7F493220;   /* once per piece, not once per point */
        *point1++ = lbl_7F493220;
    }
}

static s32 LightRaysInit(LightRays* self, u32 name, s32 blend) {
    Prim* prim;
    Texture* texture = TextureFind(name);

    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mRays = GV_AllocMemory(self->mPoints / 4 * (self->mPieces * sizeof(Ray)));
    if (self->mRays == NULL) {
        return -1;
    }
    RaysLink(self->mRays, self->mPieces * (self->mPoints / 4));
    self->mUsed = NULL;
    self->mUnused = self->mRays;
    prim = self->mPrim = PrimNew(0xB0002, self->mPieces, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = BlendOf(blend);
    LightRaysMakePrim(prim, texture, self->mPieces * self->mPoints);
    return 0;
}

static s32 LightRaysMessage(LightRays* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mDistance = values[1] / 100.0f;
        self->mPerFrame = values[2];
        self->mLife = values[3];
        self->mTime = values[4];
        self->mSpeed = values[5] / 100.0f;
        self->mPitch = values[6];
        self->mYaw = values[7];
        self->mPitchMore = values[8];
        self->mPitchRandom = values[9];
        self->mYawMore = values[10];
        self->mYawRandom = values[11];
        self->mLength = values[12] / 100.0f;
        self->mWidth = values[13] / 100.0f;
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewLightRays(const Matrix* at, s32 count, u32 color, u32 texture, s32 blend) {
    LightRays* self = ActorNew(9, kActorNoLowMemory, sizeof(LightRays), 0);

    if (self != NULL) {
        self->mTime = -1;
        self->mPieces = (count + 127) / 128;
        self->mPoints = 128;
        self->mAt = *at;
        self->mColor = color;
        self->mIsOn = 0;
        ActorSetFuncs(self, (ActorFunc)LightRaysUpdate, (ActorFunc)LightRaysEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LightRaysInit(self, texture, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)LightRaysMessage);
    }
    return self;
}
