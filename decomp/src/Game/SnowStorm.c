#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/SmokePlume.h"
#include "Game/SnowStorm.h"
#include "Game/Wind.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Falling snow around what a view shows. Each layer is a prim of 64 flakes that go with the wind, turn about it and come back at the
   other side of a box when they leave it. The first layer is near the camera and made of sprites, the others are farther off and made of
   dots. A second set follows the first: its layers are copies, moved a little. */

enum { kFlakes = 64, kMostLayers = 24 };

enum {                              /* mKind */
    kSnowOfScript = 0,
    kSnowOfScene = 2                /* listens to no messages; its boxes stay the same */
};

typedef struct SnowLayer {
    u8 mAlpha;                      /* 0x00 */
    Vec4 mWind;                     /* 0x04  its own, follows the stage's slowly */
    Prim* mPrim;                    /* 0x14 */
} SnowLayer;
CHECK_SIZEOF(SnowLayer, 0x18);

typedef struct SnowStorm {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mScript;                    /* 0x034 */
    u8 x38_[8];
    s32 x40_;                       /* 0x040  -1 */
    s32 x44_;                       /* 0x044  x40_ of the last frame */
    s32 mNearMode;                  /* 0x048  where mNearAt is. 0: below the view's target, 1: mNearDistance before the eye, 2: it stays */
    s32 mFarMode;                   /* 0x04C  the same for mFarAt */
    s32 mNearDistance;              /* 0x050 */
    s32 mFarDistance;               /* 0x054 */
    s32 mIsShown[2];                /* 0x058  by channel */
    u8 x60_[4];
    Vec4 mNearAt;                   /* 0x064 */
    Vec4 mFarAt;                    /* 0x074 */
    Vec4 mNearMax, mNearMin;        /* 0x084  the boxes, from there */
    Vec4 mFarMax, mFarMin;          /* 0x0A4 */
    f32 mPartFrom, mPartTo;         /* 0x0C4  how many of the flakes are seen, 0 to 1 */
    f32 mPart;                      /* 0x0CC */
    s32 mPartTime;                  /* 0x0D0 */
    s32 mPartLength;                /* 0x0D4  frames that a change takes */
    u8 xd8_[4];
    s32 xdc_;                       /* 0x0DC  option 'c', 24; 94 for a scene. Never read */
    s32 mLayerCount;                /* 0x0E0  of each set */
    s32 mPrimCount;                 /* 0x0E4  both */
    Vec4 xe8_;                      /* 0x0E8  the last row of the camera's matrix; never read */
    s32 mIsFirst;                   /* 0x0F8  it set lbl_8057F43C */
    s32 mGust;                      /* 0x0FC  counts down: how fast the layers take the wind */
    s32 mIsHidden;                  /* 0x100 */
    s32 mPlace;                     /* 0x104  1 to 5: heights where flakes outside the box live on, by stage (a guess) */
    s32 x108_;                      /* 0x108 */
    f32 x10c_;                      /* 0x10C */
    f32 mSway[kFlakes + 1];         /* 0x110  what sFall changes by; [0] isn't used */
    s32 mKind;                      /* 0x214 */
    s32 mView;                      /* 0x218 */
    s32 mBeginsAgain;               /* 0x21C  1: all flakes get new places */
    SnowLayer mLayers[1];           /* 0x220  mPrimCount */
} SnowStorm;
CHECK_OFFSETOF(SnowStorm, mSway, 0x110);
CHECK_OFFSETOF(SnowStorm, mLayers, 0x220);

#define SNOW_SIZE(layers) ((layers) * (2 * sizeof(SnowLayer)) + (sizeof(SnowStorm) - sizeof(SnowLayer)))

static f32 sFall[kFlakes + 1] = {   /* how fast the flakes of the far layers fall; [0] isn't used */
    0.0f, 24.0f, 28.0f, 32.0f, 36.0f, 4e+01f, 38.0f, 34.0f,
    26.0f, 24.0f, 28.0f, 32.0f, 36.0f, 4e+01f, 38.0f, 34.0f,
    26.0f, 28.0f, 3e+01f, 32.0f, 34.0f, 4e+01f, 4e+01f, 4e+01f,
    4e+01f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f,
    42.0f, 26.0f, 26.0f, 26.0f, 26.0f, 26.0f, 26.0f, 26.0f,
    26.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f,
    32.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f,
    38.0f, 28.0f, 28.0f, 28.0f, 28.0f, 28.0f, 28.0f, 28.0f,
    28.0f
};
static f32 sNearFall[kFlakes] = {   /* and those of the near ones */
    3e+01f, 3e+01f, 3e+01f, 3e+01f, 3e+01f, 3e+01f, 3e+01f, 3e+01f,
    1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f,
    12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f,
    14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f,
    2e+01f, 2e+01f, 2e+01f, 2e+01f, 2e+01f, 2e+01f, 2e+01f, 2e+01f,
    14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f,
    12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f,
    1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f, 1e+01f
};
static f32 sSway[kFlakes + 1] = {
    0.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f,
    4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f,
    4.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f,
    6.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f,
    7.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f,
    4.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f,
    5.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f,
    6.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f,
    7.0f
};

extern s32 lbl_8057F43C;            /* 1: there is a snow storm */
extern u64 lbl_8057F528;            /* one bit for each number in sNearFall: it goes up */

static s32 SnowStormMessage(void* actor, s32 message, s32 value);

static void SnowStormReadMessages(SnowStorm* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            SnowStormMessage(self, 1, 0);
            break;
        case 1:
            SnowStormMessage(self, 0, 0);
            break;
        case 2:
            ActorEnd(self);
            break;
        case 3:
            self->mNearMode = 0;
            break;
        case 4:
            self->mNearMode = 1;
            self->mNearDistance = message->mWords[1];
            break;
        case 5:
            self->mNearMode = 2;
            self->mNearAt.x = message->mWords[1];
            self->mNearAt.y = message->mWords[2];
            self->mNearAt.z = message->mWords[3];
            break;
        case 6:
            self->mNearMax.x = message->mWords[1];
            self->mNearMax.y = message->mWords[2];
            self->mNearMax.z = message->mWords[3];
            self->mNearMin.x = message->mWords[4];
            self->mNearMin.y = message->mWords[5];
            self->mNearMin.z = message->mWords[6];
            break;
        case 7:
            self->mFarMode = 0;
            break;
        case 8:
            self->mFarMode = 1;
            self->mFarDistance = message->mWords[1];
            break;
        case 9:
            self->mFarMode = 2;
            self->mFarAt.x = message->mWords[1];
            self->mFarAt.y = message->mWords[2];
            self->mFarAt.z = message->mWords[3];
            break;
        case 10:
            self->mFarMax.x = message->mWords[1];
            self->mFarMax.y = message->mWords[2];
            self->mFarMax.z = message->mWords[3];
            self->mFarMin.x = message->mWords[4];
            self->mFarMin.y = message->mWords[5];
            self->mFarMin.z = message->mWords[6];
            break;
        case 11:
            self->mPlace = message->mWords[1];
            self->mBeginsAgain = 1;
            break;
        case 12:
            self->mPartFrom = self->mPart;
            self->mPartTo = message->mWords[1] / 100.0f;
            self->mPartTime = 0;
            self->mPartLength = message->mWords[2];
            if (self->mPartLength == 0) {
                self->mPartLength = 1;
            }
            break;
        case 13: {
            s32 channel = message->mWords[1];

            self->mIsShown[channel] = message->mWords[2];
            if (self->mIsShown[channel] == 0) {
                SnowLayer* near;
                SnowLayer* far;
                s32 i;

                far = self->mLayers;
                near = far;
                far += self->mLayerCount;
                for (i = 0; i < self->mLayerCount; near++, far++, i++) {
                    near->mPrim->mHidden |= 0x1000 << channel;
                    far->mPrim->mHidden |= 0x1000 << channel;
                }
            }
            break;
        }
        }
        message--;
    }
}

/* From the eye to the target, but so long. */
#define VIEW_WAY(way, view, length)                                 \
    PSVEC4Subtract(&view->mTarget, &view->mEye, &way);              \
    if (way.x != 0.0f || way.y != 0.0f || way.z != 0.0f) {          \
        VecNormalize(&way, &way);                                   \
        PSVECScale(&way, &way, length);                             \
    }

#define FAR_BOX(max, min)           \
    max.x = max.z = 8000.0f;        \
    max.y = 5000.0f;                \
    min.x = min.z = -8000.0f;       \
    min.y = -600.0f

#define NEAR_BOX(max, min)          \
    max.y = max.x = max.z = 2500.0f; \
    min.y = min.x = min.z = -2500.0f

/* A flake moves on when it is in the box, or at a height that counts in this stage. */
#define STAYS(from, half)                                                                       \
    (self->mBeginsAgain == 0                                                                    \
        && (!(way.x > AbsF(half.x) || way.x < -AbsF(half.x) || way.y > AbsF(half.y)             \
                || way.y < -AbsF(half.y) || way.z > AbsF(half.z) || way.z < -AbsF(half.z))      \
            || (self->mPlace == 1 && from->y > 0.0f && from->y < 7000.0f)                       \
            || (self->mPlace == 2 && from->y > 0.0f) || (self->mPlace == 3 && from->y > 44000.0f) \
            || (self->mPlace == 4 && from->y > -7400.0f) || (self->mPlace == 5 && from->y > 12000.0f)))

/* The matrix that turns about unit. */
#define MAKE_TURN(cosine)                               \
    rest = 1.0f - cosine;                               \
    xy = unit.x * unit.y;                               \
    xz = unit.x * unit.z;                               \
    yz = unit.y * unit.z;                               \
    xs = unit.x * sine;                                 \
    ys = unit.y * sine;                                 \
    zs = unit.z * sine;                                 \
    m00 = unit.x * (rest * unit.x) + cosine;            \
    m01 = rest * xy - zs;                               \
    m02 = ys + rest * xz;                               \
    m10 = zs + rest * xy;                               \
    m11 = unit.y * (rest * unit.y) + cosine;            \
    m12 = rest * yz - xs;                               \
    m20 = rest * xz - ys;                               \
    m21 = xs + rest * yz;                               \
    m22 = unit.z * (rest * unit.z) + cosine

#define TURN(to, sceneMiddle, middle)                       \
    {                                                       \
        Vec4 out;                                           \
        Vec4 turned = {0.0f, 0.0f, 0.0f, 1.0f};             \
                                                            \
        if (self->mKind == kSnowOfScene) {                  \
            PSVEC4Subtract(to, &sceneMiddle, &out);         \
        } else {                                            \
            PSVEC4Subtract(to, &middle, &out);              \
        }                                                   \
        turned.x = m00 * out.x + m01 * out.y + m02 * out.z; \
        turned.y = m10 * out.x + m11 * out.y + m12 * out.z; \
        turned.z = m20 * out.x + m21 * out.y + m22 * out.z; \
        if (self->mKind == kSnowOfScene) {                  \
            PSVEC4Add(&turned, &sceneMiddle, to);           \
        } else {                                            \
            PSVEC4Add(&turned, &middle, to);                \
        }                                                   \
        to->w = 1.0f;                                       \
    }

/* A new place anywhere in the box. */
#define NEW_PLACE(to, max, min)                     \
    PSVEC4Subtract(&min, &max, &size);              \
    part.x = 1.0f + Random01();                     \
    part.y = 1.0f + Random01();                     \
    part.z = 1.0f + Random01();                     \
    fn_7F115684(&place, &part, &size);              \
    PSVEC4Add(&place, &twice, to);                  \
    to->w = 1.0f

#define TAKE_WIND(layer, amount)                                         \
    share = amount;                                                      \
    layer->mWind.x = layer->mWind.x + share * (wind.x - layer->mWind.x); \
    layer->mWind.z = layer->mWind.z + share * (wind.z - layer->mWind.z)

/* What the flakes of a layer turn about. */
#define TURN_AXIS(layer)        \
    axis = layer->mWind;        \
    axis.y = 100.0f;            \
    VecNormalize(&axis, &unit)

static void SnowStormUpdate(SnowStorm* self) {
    s32 n;
    PrimSprite* sprites;
    PrimVertex* dots;
    Vec4* to;
    SnowLayer* near;
    s32 k;
    SnowLayer* far;
    s32 flake;
    Vec4* from;
    s32 i;
    u64 bit;
    s32 shown;
    SnowLayer* layer;
    s32 number, buffer, k2;
    f32 yz, rest, xz, m00, m01, m02, m10, m11, m12, gust, xy, share, before, m20, m21, sine, cosine2, xs, ys, cosine, zs, m22;
    Vec4 drift[kMostLayers - 1] = {
        {-9e+01f, 0.0f, 9e+01f, 0.0f}, {-8e+01f, 0.0f, 8e+01f, 0.0f},
        {-5e+01f, 0.0f, 5e+01f, 0.0f}, {-4e+01f, 0.0f, 4e+01f, 0.0f},
        {3e+01f, 0.0f, 1e+02f, 0.0f}, {3e+01f, 0.0f, 8e+01f, 0.0f},
        {1e+02f, 0.0f, 3e+01f, 0.0f}, {8e+01f, 0.0f, 1e+01f, 0.0f},
        {7e+01f, 0.0f, 7e+01f, 0.0f}, {2e+01f, 0.0f, 2e+01f, 0.0f},
        {1e+01f, 0.0f, 1e+01f, 0.0f}, {-5e+01f, 0.0f, -5e+01f, 0.0f},
        {-3e+01f, 0.0f, -7e+01f, 0.0f}, {8e+01f, 0.0f, -3e+01f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f}, {-8e+01f, 0.0f, 4e+01f, 0.0f},
        {7e+01f, 0.0f, 2e+01f, 0.0f}, {2e+01f, 0.0f, 3e+01f, 0.0f},
        {4e+01f, 0.0f, 1e+01f, 0.0f}, {-55.0f, 0.0f, 3e+01f, 0.0f},
        {15.0f, 0.0f, 15.0f, 0.0f}, {2e+01f, 0.0f, 2e+01f, 0.0f},
        {5.0f, 0.0f, -5.0f, 0.0f}
    };
    f32 most[kFlakes + 1] = {
        0.0f, 44.0f, 52.0f, 6e+01f, 36.0f, 4e+01f, 38.0f, 34.0f,
        56.0f, 44.0f, 52.0f, 6e+01f, 36.0f, 4e+01f, 38.0f, 34.0f,
        56.0f, 52.0f, 6e+01f, 6e+01f, 34.0f, 4e+01f, 4e+01f, 4e+01f,
        4e+01f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f, 42.0f,
        42.0f, 46.0f, 46.0f, 46.0f, 46.0f, 46.0f, 46.0f, 46.0f,
        46.0f, 6e+01f, 6e+01f, 6e+01f, 6e+01f, 6e+01f, 6e+01f, 6e+01f,
        6e+01f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f,
        38.0f, 52.0f, 52.0f, 52.0f, 52.0f, 52.0f, 52.0f, 52.0f,
        52.0f
    };
    f32 sceneTurns[kMostLayers] = {
        0.04f, 0.06f, 0.04f, 0.005f, 0.009f, 0.015f, 0.01f, 0.05f,
        0.02f, 0.06f, 0.04f, 0.009f, 0.0095f, 0.03f, 0.035f, 0.05f,
        0.03f, 0.05f, 0.02f, 0.008f, 0.007f, 0.035f, 0.045f, 0.011f
    };
    f32 turns[kMostLayers] = {
        0.008f, 0.014f, 0.016f, 0.0065f, 0.0089f, 0.0055f, 0.008f, 0.011f,
        0.006f, 0.01f, 0.008f, 0.0049f, 0.00495f, 0.007f, 0.0075f, 0.013f,
        0.007f, 0.009f, 0.011f, 0.0085f, 0.0047f, 0.0075f, 0.0085f, 0.0051f
    };
    Vec4 farMax, farMin, sceneMax, sceneMin, max, min;
    f32 camera[4];
    Vec4 step, move;
    Vec4 farMiddle, farHalf, twice, look, farTwice, sum, half, middle, way, place, part, size, sceneFar, sceneNear, wind, unit, axis;

    if (self->mKind == kSnowOfScript) {
        SnowStormReadMessages(self);
        if (self->mIsHidden == 1) {
            return;
        }
    }
    *(Vec4*)camera = gChannels[kChannelMain].mView.mRow[3];
    self->xe8_ = *(Vec4*)camera;
    if (self->mKind != kSnowOfScene) {
        Camera* view = ViewGet(self->mView);

        switch (self->mNearMode) {
        case 0:
            self->mNearAt = view->mTarget;
            self->mNearAt.y -= 500.0f;
            break;
        case 1: {
            Vec4 ahead;

            VIEW_WAY(ahead, view, self->mNearDistance);
            PSVEC4Add(&view->mEye, &ahead, &self->mNearAt);
            break;
        }
        }
        PSVEC4Add(&self->mNearAt, &self->mNearMax, &max);
        PSVEC4Add(&self->mNearAt, &self->mNearMin, &min);
        switch (self->mFarMode) {
        case 0:
            self->mFarAt = view->mTarget;
            self->mFarAt.y -= 500.0f;
            break;
        case 1: {
            Vec4 ahead;

            VIEW_WAY(ahead, view, self->mFarDistance);
            PSVEC4Add(&view->mEye, &ahead, &self->mFarAt);
            break;
        }
        }
        PSVEC4Add(&self->mFarAt, &self->mFarMax, &farMax);
        PSVEC4Add(&self->mFarAt, &self->mFarMin, &farMin);
    } else {
        Camera* view;

        FAR_BOX(farMax, farMin);
        view = ViewGet(self->mView);
        sceneFar = view->mTarget;
        sceneFar.y -= 500.0f;
        PSVEC4Add(&sceneFar, &farMax, &farMax);
        PSVEC4Add(&sceneFar, &farMin, &farMin);
        NEAR_BOX(sceneMax, sceneMin);
        VIEW_WAY(look, view, 2700.0f);
        PSVEC4Add(&view->mEye, &look, &sceneNear);
        PSVEC4Add(&sceneNear, &sceneMax, &sceneMax);
        PSVEC4Add(&sceneNear, &sceneMin, &sceneMin);
    }
    buffer = 1 - self->mLayers[0].mPrim->mBuffer;
    if (--self->mGust < 0) {
        self->mGust = (Random() & 31) + 16;
    }
    gust = 0.01f * self->mGust / self->mLayerCount / 48.0f;
    far = self->mLayers;
    near = far;
    far += self->mLayerCount;
    PSVEC4Add(&farMax, &farMax, &farTwice);
    PSVEC4Subtract(&farTwice, &farMin, &farTwice);
    PSVEC4Add(&farMax, &farMin, &sum);
    PSVEC4Subtract(&farMax, &farMin, &half);
    PSVECScale(&sum, &farMiddle, 0.5f);
    PSVECScale(&half, &farHalf, 0.5f);
    PSVECScale(&lbl_7F47ED28, &wind, 0.5f);
    {
        Vec4 sceneSteps[2] = {{0.0f, 0.0f, 0.0f, 0.0f}, {100.0f, 0.0f, 80.0f, 0.0f}};
        Vec4 steps[2] = {{5.0f, 0.0f, -5.0f, 0.0f}, {10.0f, 0.0f, -8.0f, 0.0f}};
        Vec4 fall, go;
        /* the first layer */
        near->mPrim->mBuffer ^= 1;
        far->mPrim->mBuffer ^= 1;
        from = near->mPrim->mPoints[1 - buffer];
        to = near->mPrim->mPoints[buffer];
        if (self->mKind == kSnowOfScene) {
            max = sceneMax;
            min = sceneMin;
        }
        PSVEC4Add(&max, &min, &sum);
        PSVEC4Subtract(&max, &min, &half);
        PSVECScale(&sum, &middle, 0.5f);
        PSVECScale(&half, &half, 0.5f);
        PSVEC4Add(&max, &max, &twice);
        PSVEC4Subtract(&twice, &min, &twice);
        bit = 1;
        /* TAKE_WIND in other steps: only so do the registers come out as the game's */
        share = self->mLayerCount - 1;
        share = 0.01f + share * gust;
        before = near->mWind.x;
        near->mWind.x = before + share * (wind.x - before);
        before = near->mWind.z;
        near->mWind.z = before + share * (wind.z - before);
        TURN_AXIS(near);
        PSVEC4Scale(&unit, &unit, lbl_7F47E5D0);
        if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
            cosine = cosf(0.002f);
            sine = sinf(0.002f);
        } else if (self->mKind == kSnowOfScene) {
            cosine = cosf(sceneTurns[0]);
            sine = sinf(sceneTurns[0]);
        } else {
            cosine = cosf(turns[0]);
            sine = sinf(turns[0]);
        }
        MAKE_TURN(cosine);
        if (self->mKind == kSnowOfScene) {
            PSVEC4Subtract(&sceneSteps[0], &near->mWind, &fall);
        } else {
            PSVEC4Subtract(&steps[0], &near->mWind, &fall);
        }
        for (k = kFlakes - 1; k >= 0; k--) {
            PSVEC4Subtract(from, &middle, &way);
            if (STAYS(from, half)) {
                if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
                    if (lbl_8057F528 & bit) {
                        fall.y = 16.0f;
                    } else {
                        fall.y = 8.0f;
                    }
                } else {
                    fall.y = sNearFall[k];
                }
                if (lbl_8057F528 & bit) {
                    sNearFall[k] += 4.0f;
                } else {
                    sNearFall[k] -= 4.0f;
                }
                if (sNearFall[k] <= 2.0f) {
                    lbl_8057F528 |= bit;
                    sNearFall[k] += 4.0f;
                } else if (sNearFall[k] >= most[k + 1]) {
                    lbl_8057F528 &= ~bit;
                }
                PSVEC4Scale(&fall, &go, lbl_7F47E5D0);
                PSVEC4Subtract(from, &go, to);
                TURN(to, sceneNear, self->mNearAt);
            } else {
                NEW_PLACE(to, max, min);
            }
            bit <<= 1;
            from++;
            to++;
        }

        /* the first one of the second set: slower to take the wind, but turned as the other */
        from = far->mPrim->mPoints[1 - buffer];
        to = far->mPrim->mPoints[buffer];
        i = self->mLayerCount >> 1;
        TAKE_WIND(far, 0.01f + i * gust);
        TURN_AXIS(far);
        if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
            if (self->mKind == kSnowOfScene) {
                PSVEC4Subtract(&sceneSteps[0], &far->mWind, &fall);
            } else {
                PSVEC4Subtract(&steps[0], &far->mWind, &fall);
            }
        } else {
            if (self->mKind == kSnowOfScene) {
                PSVEC4Subtract(&sceneSteps[1], &far->mWind, &fall);
            } else {
                PSVEC4Subtract(&steps[1], &far->mWind, &fall);
            }
        }
        bit = 1;
        for (k2 = kFlakes - 1; k2 >= 0; k2--) {
            PSVEC4Subtract(from, &middle, &way);
            if (STAYS(from, half)) {
                if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
                    if (lbl_8057F528 & bit) {
                        fall.y = 24.0f;
                    } else {
                        fall.y = 8.0f;
                    }
                } else {
                    fall.y = sNearFall[k2];
                }
                PSVEC4Scale(&fall, &go, lbl_7F47E5D0);
                PSVEC4Subtract(from, &go, to);
                TURN(to, sceneNear, self->mNearAt);
            } else {
                NEW_PLACE(to, max, min);
            }
            bit <<= 1;
            from++;
            to++;
        }
        near++;
        far++;
    }
    if (self->mKind == kSnowOfScene) {
        max = farMax;
        min = farMin;
    }
    middle = farMiddle;
    half = farHalf;
    twice = farTwice;
    for (i = 1; i < self->mLayerCount; i++) {
        near->mPrim->mBuffer ^= 1;
        far->mPrim->mBuffer ^= 1;
        from = near->mPrim->mPoints[1 - buffer];
        to = near->mPrim->mPoints[buffer];
        TAKE_WIND(near, 0.01f + i * gust);
        TURN_AXIS(near);
        PSVEC4Scale(&unit, &unit, lbl_7F47E5D0);
        if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
            cosine2 = cosf(0.002f);
            sine = sinf(0.002f);
        } else if (self->mKind == kSnowOfScene) {
            cosine2 = cosf(sceneTurns[i]);
            sine = sinf(sceneTurns[i]);
        } else {
            cosine2 = cosf(turns[i]);
            sine = sinf(turns[i]);
        }
        MAKE_TURN(cosine2);
        if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
            PSVEC4Subtract(&drift[22], &near->mWind, &step);
        } else {
            PSVEC4Subtract(&drift[i - 1], &near->mWind, &step);
        }
        for (flake = kFlakes; flake > 0; flake--) {
            PSVEC4Subtract(from, &middle, &way);
            if (STAYS(from, half)) {
                if (self->mPlace == 1 && self->mKind != kSnowOfScene) {
                    step.y = 32.0f + self->mSway[flake];
                } else {
                    step.y = sFall[flake];
                }
                if (i == 1) {
                    sFall[flake] += self->mSway[flake];
                    if (sFall[flake] < 0.0f) {
                        self->mSway[flake] = -self->mSway[flake];
                        sFall[flake] += self->mSway[flake];
                    } else if (AbsF(sFall[flake] - most[flake]) > 80.0f) {
                        self->mSway[flake] = -self->mSway[flake];
                    }
                }
                PSVEC4Scale(&step, &move, lbl_7F47E5D0);
                PSVEC4Subtract(from, &move, to);
                TURN(to, sceneFar, self->mFarAt);
            } else {
                NEW_PLACE(to, farMax, farMin);
            }
            from++;
            to++;
        }
        memcpy(far->mPrim->mPoints[buffer], near->mPrim->mPoints[buffer], kFlakes * sizeof(Vec4));
        to = far->mPrim->mPoints[buffer];
        for (k = kFlakes; k > 0; k--) {
            to->x += 600.0f;
            to->y += 1000.0f;
            to++;
        }
        near++;
        far++;
    }
    if (self->mKind != kSnowOfScene) {
        number = 0;
        self->mPartTime += gFrameTicks + 1;
        if (self->mPartTime >= self->mPartLength) {
            self->mPartTime = self->mPartLength;
        }
        self->mPart = self->mPartFrom + (self->mPartTo - self->mPartFrom) * ((f32)self->mPartTime / (f32)self->mPartLength);
        shown = self->mPart * (self->mPrimCount * kFlakes);
        layer = self->mLayers;
        sprites = layer->mPrim->mVertices[buffer];
        for (n = 0; n < kFlakes; n++) {
            if (number >= shown) {
                sprites[n].a = 0;
            } else {
                sprites[n].a = layer->mAlpha;
            }
            number++;
        }
        layer++;
        for (i = 1; i < self->mLayerCount; i++) {
            dots = layer->mPrim->mVertices[buffer];
            for (n = 0; n < kFlakes; n++) {
                if (number >= shown) {
                    dots[n].a = 0;
                } else {
                    dots[n].a = layer->mAlpha;
                }
                number++;
            }
            layer++;
        }
        sprites = layer->mPrim->mVertices[buffer];
        for (k = 0; k < kFlakes; k++) {
            if (number >= shown) {
                sprites[k].a = 0;
            } else {
                sprites[k].a = layer->mAlpha;
            }
            number++;
        }
        layer++;
        for (i = self->mLayerCount + 1; i < self->mPrimCount; i++) {
            dots = layer->mPrim->mVertices[buffer];
            for (n = 0; n < kFlakes; n++) {
                if (number >= shown) {
                    dots[n].a = 0;
                } else {
                    dots[n].a = layer->mAlpha;
                }
                number++;
            }
            layer++;
        }
    }
    self->x44_ = self->x40_;
    lbl_8057F440 = self->x40_;
    self->mBeginsAgain = 0;
}

static void SnowStormEnd(SnowStorm* self) {
    s32 i;

    for (i = 0; i < self->mPrimCount; i++) {
        self->mLayers[i].mPrim = fn_7F1C6BB4(self->mLayers[i].mPrim);
    }
    if (self->mIsFirst == 1) {
        lbl_8057F43C = 0;
        self->mIsFirst = 0;
    }
}

static void SnowStormReadOptions(SnowStorm* self) {
    self->xdc_ = 24;
    if (ScriptFind('c') != NULL) {
        self->xdc_ = ScriptNextNumber();
    }
}

#define SOMEWHERE(point, max, min)                              \
    point.x = max.x + (min.x - max.x) * Random01();             \
    point.y = max.y + (min.y - max.y) * Random01();             \
    point.z = max.z + (min.z - max.z) * Random01();             \
    point.w = 1.0f

#define FLAKE(sprite, left, top, right, bottom) \
    sprite.r = 0x7F;                            \
    sprite.g = 0x7F;                            \
    sprite.b = 0x7F;                            \
    sprite.a = 0x20;                            \
    sprite.mWidth = 12;                         \
    sprite.mHeight = 12;                        \
    sprite.u0 = left;                           \
    sprite.v0 = top;                            \
    sprite.u1 = right;                          \
    sprite.v1 = bottom

static s32 SnowStormInit(SnowStorm* self, s32 count) {
    Texture* texture1;
    Texture* texture0;
    Texture* texture3;
    PrimPiece* piece0;
    Texture* texture2;
    s32 n;
    PrimVertex* dots;
    s32 low;
    Prim* prim;
    PrimPiece* piece1;
    s32 i;
    Texture* texture;
    Vec4* points;
    s32 quarter, k, middle;
    Camera* view;
    PrimSprite* sprites;
    s32 last;
    Vec4 ahead, farMax, farMin, max, min, at, look, middleAt;

    low = 0;
    self->x108_ = 0;
    self->x10c_ = lbl_80575D68;
    self->mIsHidden = 0;
    self->mGust = 0;
    if (self->mKind == kSnowOfScript) {
        if (ScriptFind('r') != NULL) {
            low = ScriptNextNumber();
        }
    }
    self->mSway[0] = 0.0f;
    for (n = 1; n < kFlakes + 1; n++) {
        if (low < sSway[n]) {
            self->mSway[n] = sSway[n] - low;
        } else {
            self->mSway[n] = 1.0f;
        }
    }
    if (self->mKind != kSnowOfScene) {
        self->mPartFrom = 1.0f;
        self->mPartTo = 1.0f;
        self->mPart = 1.0f;
        self->mPartTime = 1;
        self->mPartLength = 1;
    }
    self->mLayerCount = count;
    self->mPrimCount = count * 2;
    if (lbl_8057F43C == 0) {
        lbl_8057F43C = 1;
        self->mIsFirst = 1;
    } else {
        self->mIsFirst = 0;
    }
    texture0 = TextureFind(0x68CB18);
    texture1 = TextureFind(0x68CB19);
    texture2 = TextureFind(0x68CB1A);
    texture3 = TextureFind(0x68CB1B);
    if (self->mKind == kSnowOfScript) {
        SnowStormReadOptions(self);
    } else {
        self->xdc_ = 94;
    }
    if (self->mKind == kSnowOfScene) {
        FAR_BOX(farMax, farMin);
        view = ViewGet(self->mView);
        at = view->mTarget;
        at.y -= 500.0f;
        PSVEC4Add(&at, &farMax, &farMax);
        PSVEC4Add(&at, &farMin, &farMin);
    } else {
        view = ViewGet(self->mView);
        self->mNearMode = 1;
        self->mNearDistance = 2700;
        VIEW_WAY(ahead, view, self->mNearDistance);
        PSVEC4Add(&view->mEye, &ahead, &self->mNearAt);
        self->mNearMax.x = self->mNearMax.z = self->mNearMax.y = 2500.0f;
        self->mNearMin.x = self->mNearMin.z = self->mNearMin.y = -2500.0f;
        PSVEC4Add(&self->mNearAt, &self->mNearMax, &max);
        PSVEC4Add(&self->mNearAt, &self->mNearMin, &min);
        self->mFarMode = 0;
        self->mFarAt = view->mTarget;
        self->mFarAt.y -= 500.0f;
        FAR_BOX(self->mFarMax, self->mFarMin);
        PSVEC4Add(&self->mFarAt, &self->mFarMax, &farMax);
        PSVEC4Add(&self->mFarAt, &self->mFarMin, &farMin);
    }

#define SPRITES(number, texture, l, t, r, b)                                \
    prim = self->mLayers[number].mPrim = PrimNew(0x1B0004, 1, kFlakes, 0);  \
    if (prim == NULL) {                                                     \
        return -1;                                                          \
    }                                                                       \
    PSVECScale(&lbl_7F47ED28, &self->mLayers[number].mWind, 0.5f);          \
    prim->mHidden |= 0xE000;                                                \
    PrimSetTexture(prim, texture);                                          \
    prim->mAlpha = 0x48;                                                    \
    if (self->mKind == kSnowOfScene) {                                      \
        NEAR_BOX(max, min);                                                 \
        VIEW_WAY(look, view, 2700.0f);                                      \
        PSVEC4Add(&view->mEye, &look, &middleAt);                           \
        PSVEC4Add(&middleAt, &max, &max);                                   \
        PSVEC4Add(&middleAt, &min, &min);                                   \
    }                                                                       \
    points = prim->mPoints[0];                                              \
    sprites = prim->mVertices[0];                                           \
    if (self->mKind != kSnowOfScene) {                                      \
        self->mLayers[number].mAlpha = 0x20;                                \
    }                                                                       \
    for (k = 0; k < kFlakes / 2; k++) {                                     \
        SOMEWHERE(points[k], max, min);                                     \
        FLAKE(sprites[k], l, t, r, b);                                      \
    }                                                                       \
    for (k = kFlakes / 2; k < kFlakes; k++) {                               \
        SOMEWHERE(points[k], max, min);                                     \
        FLAKE(sprites[k], r, t, l, b);                                      \
    }                                                                       \
    memcpy(prim->mPoints[1], prim->mPoints[0], kFlakes * sizeof(Vec4));     \
    memcpy(prim->mVertices[1], prim->mVertices[0], kFlakes * sizeof(PrimSprite))

    SPRITES(0, texture2, 0, 0, 0x1000, 0x1000);
    SPRITES(count, texture1, 0x1000, 0x1000, 0, 0);

#define DOTS(number, first, second, third, fourth, bits, scene, script)                       \
    prim = self->mLayers[number].mPrim = PrimNew(0x1B001C, 1, kFlakes, 0);  \
    if (prim == NULL) {                                                     \
        return -1;                                                          \
    }                                                                       \
    PSVECScale(&lbl_7F47ED28, &self->mLayers[number].mWind, 0.5f);          \
    prim->mHidden |= 0xE000;                                                \
    if (number <= quarter) {                                                \
        texture = first; \
    } else if (number <= middle) {                                          \
        texture = second; \
    } else if (number <= last) {                                            \
        texture = third; \
    } else {                                                                \
        texture = fourth; \
    }                                                                       \
    PrimSetTexture(prim, texture);                                          \
    prim->mAlpha = 0x48;                                                    \
    points = prim->mPoints[0];                                              \
    dots = prim->mVertices[0];                                              \
    if (self->mKind == kSnowOfScene) {                                      \
        dots[0].a = alpha = (Random() & 31) + 8;                            \
    } else {                                                                \
        self->mLayers[number].mAlpha = (Random() & 31) + 8;                 \
        dots[0].a = self->mLayers[number].mAlpha;                           \
    }                                                                       \
    for (k = 0; k < kFlakes; k++) {                                         \
        SOMEWHERE(points[k], farMax, farMin);                               \
        dots[k].u = 0;                                                      \
        dots[k].v = 0;                                                      \
        dots[k].mFlags = 0x8FFF;                                            \
        dots[k].q = 0x1000;                                                 \
        dots[k].r = 0xFF;                                                   \
        dots[k].g = 0xFF;                                                   \
        dots[k].b = 0xFF;                                                   \
        dots[k].a = self->mKind == kSnowOfScene ? alpha : self->mLayers[number].mAlpha; \
    }                                                                       \
    piece0 = prim->mPieces[0];                                              \
    piece1 = prim->mPieces[1];                                              \
    if (self->mKind == kSnowOfScene) {                                      \
        piece0->mDotSize = piece1->mDotSize = (Random() & bits) + scene;    \
    } else {                                                                \
        piece0->mDotSize = piece1->mDotSize = (Random() & bits) + script;   \
    }                                                                       \
    memcpy(prim->mPoints[1], prim->mPoints[0], kFlakes * sizeof(Vec4));     \
    memcpy(prim->mVertices[1], prim->mVertices[0], kFlakes * sizeof(PrimVertex))

    quarter = count >> 2;
    middle = count >> 1;
    last = quarter + middle;
    for (i = 1; i < count; i++) {
        u8 alpha;

        DOTS(i, texture0, texture1, texture2, texture3, 15, 24, 20);
    }
    quarter += count;
    middle += count;
    last += count;
    for (i = self->mLayerCount + 1; i < self->mPrimCount; i++) {
        u8 alpha;

        DOTS(i, texture1, texture0, texture3, texture2, 31, 16, 12);
    }
    {
        SnowLayer* near;
        SnowLayer* far;

        far = self->mLayers;
        near = far;
        far += self->mLayerCount;
        for (n = 0; n < self->mLayerCount; near++, far++, n++) {
            near->mPrim->mHidden &= ~0x3000;
            far->mPrim->mHidden &= ~0x3000;
        }
    }
    self->x40_ = -1;
    self->x44_ = -1;
    self->mBeginsAgain = 0;
    self->mIsShown[0] = 1;
    self->mIsShown[1] = 1;
    return 0;
}

void* NewSnowStorm(s32 name, s32 script) {
    SnowStorm* self;
    s32 count = 0;

    if (ScriptFind('n') != NULL) {
        count = ScriptNextNumber();
        if (count > kMostLayers) {
            count = kMostLayers;
        }
    }
    self = ActorNew(9, kActorNoLowMemory, SNOW_SIZE(count), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SnowStormUpdate, (ActorFunc)SnowStormEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mScript = script;
        self->mPlace = 0;
        self->mKind = kSnowOfScript;
        if (ScriptFind('C') != NULL) {
            self->mView = ScriptNextNumber();
        } else {
            self->mView = 0;
        }
        if (SnowStormInit(self, count) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* 0: it is seen, 1: it is hidden and stands still */
static s32 SnowStormMessage(void* actor, s32 message, s32 value) {
    SnowStorm* self = actor;
    s32 i, k;
    SnowLayer* near;
    SnowLayer* far;

    switch (message) {
    case 0:
        for (k = 0; k < 2; k++) {
            if (self->mIsShown[k] != 0) {
                far = self->mLayers;
                near = far;
                far += self->mLayerCount;
                for (i = 0; i < self->mLayerCount; near++, far++, i++) {
                    near->mPrim->mHidden &= ~(0x1000 << k);
                    far->mPrim->mHidden &= ~(0x1000 << k);
                }
            }
        }
        self->mIsHidden = 0;
        break;
    case 1:
        far = self->mLayers;
        near = far;
        far += self->mLayerCount;
        for (i = 0; i < self->mLayerCount; near++, far++, i++) {
            near->mPrim->mHidden |= 0x3000;
            far->mPrim->mHidden |= 0x3000;
        }
        self->mIsHidden = 1;
        break;
    default:
        return ActorDefaultMessage(actor, message, value);
    }
    return 0;
}

void* NewSceneSnowStorm(s32 count) {
    SnowStorm* self;
    s32 layers = count;

    if (count > kMostLayers) {
        layers = kMostLayers;
    }
    self = ActorNew(9, kActorNoLowMemory, SNOW_SIZE(layers), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SnowStormUpdate, (ActorFunc)SnowStormEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mKind = kSnowOfScene;
        if (SnowStormInit(self, layers) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, SnowStormMessage);
    }
    return self;
}
