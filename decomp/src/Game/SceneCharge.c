#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SceneCharge.h"
#include "Game/SceneFx.h"
#include "Runtime/String.h"

/* A weapon of light in a cutscene (a guess): streaks from all around gather at a place, then balls with a tail are shot from there along z. */

#define PI 3.1415927f
#define RADIANS(degrees) ((degrees) * PI / 180.0f)

enum { kBalls = 4, kTail = 32 };

/* A ball that flies. */
typedef struct ChargeBall {
    u8 mIsOn;                       /* 0x00 */
    Vec4 mPlace;                    /* 0x04 */
    Vec4 mSpeed;                    /* 0x14 */
    f32 mGone;                      /* 0x24  how far it has come */
    f32 mRange;                     /* 0x28  and how far it may go */
    f32 mWidth;                     /* 0x2C */
    f32 mLength;                    /* 0x30  of its tail, at most */
    f32 x34_;                       /* 0x34 */
} ChargeBall;
CHECK_SIZEOF(ChargeBall, 0x38);

typedef struct SceneCharge {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    u8 r, g, b;                     /* 0x70 */
    s32 mFrames;                    /* 0x74  how long it gathers, 0: until it is told */
    f32 mSize;                      /* 0x78 */
    f32 mSpeed;                     /* 0x7C  the next ball's: these four */
    f32 mRange;                     /* 0x80 */
    f32 mWidth;                     /* 0x84 */
    f32 mLength;                    /* 0x88 */
    void* mGlows[3];                /* 0x8C  where it gathers, along the balls' way, and where they start */
    void* mStreaks;                 /* 0x98 */
    ChargeBall mBalls[kBalls];      /* 0x9C */
    Texture* mTexture;              /* 0x17C */
    Prim* mPrim;                    /* 0x180  the tails */
    Phases mPhases;                 /* 0x184 */
} SceneCharge;
CHECK_SIZEOF(SceneCharge, 0x198);

/* a cloud, and whether it goes along with the place */
typedef struct ChargeSetup {
    s32 mKind;                      /* 0x0 */
    s32 mCount;                     /* 0x4 */
    s32 mBlend;                     /* 0x8 */
    u8 mIsPlaced;                   /* 0xC */
} ChargeSetup;

enum { kChargeOff, kChargeGathers, kChargeEnds, kChargeShoots, kChargeWaits };

static u8 ChargeRun(SceneCharge* self);
static void ChargeStop(SceneCharge* self);
static void ChargeFree(SceneCharge* self);
static u8 ChargeAddBall(SceneCharge* self, Matrix* at, f32 speed, f32 range, f32 width, f32 length);
static void ChargeMoveBalls(SceneCharge* self);

static void ChargeUpdate(SceneCharge* self) {
    if (!ChargeRun(self)) {
        ActorEnd(self);
    }
}

static void ChargeEnd(SceneCharge* self) {
    ChargeFree(self);
}

static u8 ChargeRun(SceneCharge* self) {
    PhasesRun(&self->mPhases);
    ChargeMoveBalls(self);
    return 1;
}

/* time: 300 a second, size: in percent */
static void ChargeStart(SceneCharge* self, Matrix* at, s32 time, s32 size) {
    s32 i;

    self->mAt = *at;
    self->mFrames = time * 60 / 300;
    self->mSize = size / 100.0f;
    for (i = 0; i < 3; i++) {
        SpriteCloudShow(self->mGlows[i], 1);
    }
    StreakCloudShow(self->mStreaks, 1);
    self->mPrim->mFlags &= ~0x3000;
    PhasesBegin(&self->mPhases, kChargeGathers);
}

static void ChargeStop(SceneCharge* self) {
    s32 i;

    for (i = 0; i < 3; i++) {
        SpriteCloudClear(self->mGlows[i]);
        SpriteCloudShow(self->mGlows[i], 0);
    }
    StreakCloudClear(self->mStreaks);
    StreakCloudShow(self->mStreaks, 0);
    self->mPrim->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, kChargeOff);
}

static void ChargeShoot(SceneCharge* self, s32 speed, s32 range, s32 width, s32 length) {
    self->mSpeed = (s32)(f32)speed * 60 / 60;
    self->mRange = range;
    self->mWidth = width > 0 ? width : 1.0f;
    self->mLength = width > 0 ? length : 1.0f;      /* a mistake: the length isn't looked at */
    PhasesBegin(&self->mPhases, kChargeShoots);
}

static void ChargeClearBalls(SceneCharge* self) {
    ChargeBall* ball = self->mBalls;
    s32 i;

    for (i = 0; i < kBalls; i++) {
        ball->mIsOn = 0;
        ball++;
    }
    SpriteCloudClear(self->mGlows[1]);
}

static ChargeSetup sGlows[3];
static CloudSetup sStreaks;

static void ChargePlace(SceneCharge* self, Matrix* at) {
    Matrix place;
    s32 i;

    self->mAt = *at;
    place = kIdentity;
    place.mRow[3] = at->mRow[3];
    for (i = 0; i < 3; i++) {
        if (sGlows[i].mIsPlaced) {
            SpriteCloudPlace(self->mGlows[i], &place);
        }
    }
    StreakCloudPlace(self->mStreaks, &place);
}

static u8 ChargeMake(SceneCharge* self) {
    s32 i;

    for (i = 0; i < 3; i++) {
        self->mGlows[i] = NewSpriteCloud(sGlows[i].mKind, sGlows[i].mCount, sGlows[i].mBlend);
        if (self->mGlows[i] == NULL) {
            return 0;
        }
        if (sGlows[i].mIsPlaced) {
            SpriteCloudPlace(self->mGlows[i], &self->mAt);
        }
        SpriteCloudRun(self->mGlows[i], 1);
        SpriteCloudShow(self->mGlows[i], 0);
    }
    self->mStreaks = NewStreakCloud(sStreaks.mKind, sStreaks.mCount, sStreaks.mBlend);
    if (self->mStreaks == NULL) {
        return 0;
    }
    StreakCloudPlace(self->mStreaks, &self->mAt);
    StreakCloudRun(self->mStreaks, 1);
    StreakCloudShow(self->mStreaks, 0);
    self->mPrim = PrimNew(0xA0004, kBalls, kTail, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0xA80643);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    memset(self->mPrim->mPoints[0], 0, kBalls * kTail * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kBalls * kTail * sizeof(Vec4));
    memset(self->mPrim->mVertices[0], 0, kBalls * kTail * sizeof(PrimSprite));
    memset(self->mPrim->mVertices[1], 0, kBalls * kTail * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0x3000;
    return 1;
}

static void ChargeFree(SceneCharge* self) {
    s32 i;

    for (i = 0; i < 3; i++) {
        if (self->mGlows[i] != NULL) {
            SpriteCloudFree(self->mGlows[i]);
        }
    }
    if (self->mStreaks != NULL) {
        StreakCloudFree(self->mStreaks);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static void GatherBegin(void* self) {
}

/* Streaks from all sides that slow down on their way to the middle, and glows around it. */
static u8 GatherFrame(void* data) {
    SceneCharge* self = data;
    s32 i, count, glows, number;
    s32 r, g, b;
    Vec4 at;
    Vec4 size;
    Vec4 speed;
    Vec4 pull;
    Vec4 way;
    Angles turn;
    f32 time, distance, scale, frames, fast;

    time = FrameTime();
    count = 3.0f * time;
    if (count < 1) {
        count = 1;
    }
    for (i = 0; i < count; i++) {
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = 1.0f;
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&way, &way, 1);
        scale = 0.7f + 0.3f * self->mSize;
        distance = 300.0f * scale;
        at.x = way.x * distance;
        at.y = way.y * distance;
        at.z = way.z * distance;
        size.x = self->mSize * (100.0f + 50.0f * Random01());
        size.y = 30.0f * self->mSize;
        number = StreakCloudAdd(self->mStreaks, &at, &size, 80);
        if (number >= 0) {
            fast = 2.0f * scale * time;
            speed.x = -way.x * fast;
            speed.y = -way.y * fast;
            speed.z = -way.z * fast;
            StreakCloudSetSpeed(self->mStreaks, number, &speed);
            frames = 30.0f / time;
            fast = -(2.0f * (distance - fast * frames)) / (frames * frames);
            pull.x = way.x * fast;
            pull.y = way.y * fast;
            pull.z = way.z * fast;
            StreakCloudSetPull(self->mStreaks, number, &pull);
            StreakCloudSetColor(self->mStreaks, number, self->r, self->g, self->b);
        }
    }
    glows = 2.0f * time;
    if (glows < 1) {
        glows = 1;
    }
    for (i = 0; i < glows; i++) {
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = 1.0f;
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&way, &way, 1);
        distance = self->mSize * (45.0f * Random01());
        at.x = way.x * distance;
        at.y = way.y * distance;
        at.z = way.z * distance;
        size.y = size.x = self->mSize * (20.0f + 50.0f * Random01());
        number = SpriteCloudAdd(self->mGlows[0], &at, &size, 128);
        if (number >= 0) {
            r = self->r + (s32)((u32)Random() % 48) - 24;
            g = self->g + (s32)((u32)Random() % 48) - 24;
            b = self->b + (s32)((u32)Random() % 48) - 24;
            if (r < 0) {
                r = 0;
            } else if (r > 255) {
                r = 255;
            }
            if (g < 0) {
                g = 0;
            } else if (g > 255) {
                g = 255;
            }
            if (b < 0) {
                b = 0;
            } else if (b > 255) {
                b = 255;
            }
            SpriteCloudSetColor(self->mGlows[0], number, r, g, b);
        }
    }
    LightAddPoint(&self->mAt.mRow[3], 500.0f * self->mSize, 1000.0f * self->mSize, self->r << 24 | self->g << 16 | self->b << 8,
                  0x300);
    if (self->mFrames > 0 && PhasesFrames(&self->mPhases) >= self->mFrames - 1) {
        ChargeStop(self);
        return 0;
    }
    return 1;
}

static void EndBegin(void* self) {
}

static u8 EndFrame(void* data) {
    SceneCharge* self = data;

    if (PhasesFrames(&self->mPhases) >= 29) {
        ChargeStop(self);
        return 0;
    }
    return 1;
}

static void ShootBegin(void* self) {
}

/* A ball starts, with smoke of light behind it. */
static u8 ShootFrame(void* data) {
    SceneCharge* self = data;
    s32 number, i;
    Vec4 way;
    Vec4 size;
    Vec4 speed;
    Vec4 pull;
    Angles turn;
    f32 time, width, length, back;

    time = FrameTime();
    ChargeAddBall(self, &self->mAt, self->mSpeed, self->mRange, self->mWidth, self->mLength);
    for (i = 0; i < 12; i++) {
        width = self->mWidth * (8.0f + 4.0f * Random01());
        size.x = width;
        size.y = width;
        number = SpriteCloudAdd(self->mGlows[2], &self->mAt.mRow[3], &size, 16);
        if (number >= 0) {
            VecNormalize(&self->mAt.mRow[2], &way);
            turn.x = (u16)((u32)Random() % 1365 + 1365) % 4096;
            turn.y = (u16)((u32)Random() % 1365 + 1365) % 4096;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (18.0f + 7.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mGlows[2], number, &speed);
            back = -length;
            back = 0.8f * (back / (length = 30.0f / time));
            pull.x = way.x * back;
            pull.y = way.y * back;
            pull.z = way.z * back;
            SpriteCloudSetPull(self->mGlows[2], number, &pull);
            SpriteCloudSetColor(self->mGlows[2], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mGlows[2], number, -16.0f / length);
            SpriteCloudSetTurn(self->mGlows[2], number, 2.0f * PI * Random01());
            width *= -0.5f / length;
            size.x = width;
            size.y = width;
            SpriteCloudSetGrowth(self->mGlows[2], number, &size);
            SpriteCloudSetSpin(self->mGlows[2], number, RADIANS(10.0f) * Random01() - RADIANS(5.0f));
        }
    }
    PhasesBegin(&self->mPhases, kChargeWaits);
    return 1;
}

static void WaitBegin(void* self) {
}

static u8 WaitFrame(void* self) {
    return 1;
}

static void ChargeInitBalls(SceneCharge* self) {
    ChargeBall* ball = self->mBalls;
    s32 i;

    for (i = 0; i < kBalls; i++) {
        ball->mIsOn = 0;
        ball->mPlace = lbl_7F493220;
        ball->mSpeed = lbl_7F493220;
        ball->mGone = 0.0f;
        ball->mRange = 0.0f;
        ball->mWidth = 0.0f;
        ball->mLength = 0.0f;
        ball->x34_ = 0.0f;
        ball++;
    }
}

/* 0: all are in use */
static u8 ChargeAddBall(SceneCharge* self, Matrix* at, f32 speed, f32 range, f32 width, f32 length) {
    f32 time = FrameTime();
    ChargeBall* ball = self->mBalls;
    s32 i;

    for (i = 0; i < kBalls; i++) {
        if (!ball->mIsOn) {
            ball->mIsOn = 1;
            ball->mPlace = at->mRow[3];
            ball->mSpeed = at->mRow[2];
            VecNormalize(&ball->mSpeed, &ball->mSpeed);
            speed *= time;
            ball->mSpeed.x *= speed;
            ball->mSpeed.y *= speed;
            ball->mSpeed.z *= speed;
            ball->mGone = 0.0f;
            ball->mRange = range;
            ball->mWidth = width;
            ball->mLength = length;
            ball->x34_ = 0.0f;
            return 1;
        }
        ball++;
    }
    return 0;
}

static void ChargeMoveBalls(SceneCharge* self) {
    Vec4* point;
    PrimSprite* sprite;
    ChargeBall* ball;
    s32 count, number, i, k, filled, left;
    Vec4 from;
    Vec4 to;
    Vec4 way;
    Vec4 at;
    Vec4 size;
    Vec4 speed;
    Vec4 middle;
    f32 time, frames, width, tail, length;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    ball = self->mBalls;
    for (i = 0; i < kBalls; i++) {
        if (ball->mIsOn) {
            Vec4Add(&ball->mPlace, &ball->mPlace, &ball->mSpeed);
            length = LengthOf(&ball->mSpeed);
            ball->mGone += length;
            if (ball->mGone >= ball->mRange) {
                ball->mIsOn = 0;
                continue;                   /* a mistake: the next round looks at this one again */
            }
            count = length / (0.7f * ball->mWidth);
            if (count < 1) {
                count = 1;
            }
            for (k = 0; k < count; k++) {
                f32 part = (f32)k / (f32)count;

                at.x = ball->mSpeed.x + (ball->mPlace.x - ball->mSpeed.x * part);
                at.y = ball->mSpeed.y + (ball->mPlace.y - ball->mSpeed.y * part);
                at.z = ball->mSpeed.z + (ball->mPlace.z - ball->mSpeed.z * part);
                width = ball->mWidth * (4.0f + Random01());
                size.x = width;
                size.y = width;
                number = SpriteCloudAdd(self->mGlows[1], &at, &size, 16);
                if (number >= 0) {
                    speed = lbl_7F493220;
                    SpriteCloudSetSpeed(self->mGlows[1], number, &speed);
                    SpriteCloudSetColor(self->mGlows[1], number, self->r, self->g, self->b);
                    SpriteCloudSetFade(self->mGlows[1], number, -16.0f / (frames = 15.0f / time));
                    SpriteCloudSetTurn(self->mGlows[1], number, 2.0f * PI * Random01());
                    width *= -0.5f / frames;
                    size.x = width;
                    size.y = width;
                    SpriteCloudSetGrowth(self->mGlows[1], number, &size);
                    SpriteCloudSetSpin(self->mGlows[1], number, RADIANS(10.0f) * Random01() - RADIANS(5.0f));
                }
            }
            LightAddPoint(&ball->mPlace, 500.0f, 1000.0f, self->r << 24 | self->g << 16 | self->b << 8, 0x300);
            tail = DistanceBetween(&self->mAt.mRow[3], &ball->mPlace);
            if (tail >= ball->mLength) {
                tail = ball->mLength;
            }
            from = ball->mPlace;
            VecNormalize(&ball->mSpeed, &way);
            way.x *= -tail;
            way.y *= -tail;
            way.z *= -tail;
            Vec4Add(&to, &ball->mPlace, &way);
            width = 0.5f * ball->mWidth;
            filled = tail / (0.3f * ball->mWidth);
            if (filled < 1) {
                filled = 1;
            } else if (filled > kTail) {
                filled = kTail;
            }
            middle = lbl_7F493220;
            for (k = 0; k < filled; k++) {
                f32 part = (f32)k / (f32)(filled - 1);

                point->x = part * (to.x - ((Vec*)&from)->x) + ((Vec*)&from)->x;
                point->y = part * (to.y - ((Vec*)&from)->y) + ((Vec*)&from)->y;
                point->z = part * (to.z - ((Vec*)&from)->z) + ((Vec*)&from)->z;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                sprite->mWidth = width;
                sprite->mHeight = width;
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
            left = kTail - filled;
            if (filled > 0) {
                middle.x /= (f32)filled;
                middle.y /= (f32)filled;
                middle.z /= (f32)filled;
            }
            for (k = 0; k < left; k++) {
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
        } else {
            for (k = 0; k < kTail; k++) {
                *point = lbl_7F493220;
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
        }
        ball++;
    }
}

void Vec4Add(Vec4* to, const Vec4* a, const Vec4* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
}

static PhaseFuncs sPhases[5] = {
    {NULL, NULL}, {GatherBegin, GatherFrame}, {EndBegin, EndFrame}, {ShootBegin, ShootFrame}, {WaitBegin, WaitFrame}
};
static ChargeSetup sGlows[3] = {{7, 100, 1, 1}, {17, 200, 1, 0}, {16, 100, 1, 0}};
static CloudSetup sStreaks = {3, 100, 1};

static s32 ChargeInit(SceneCharge* self, Matrix* at, u32 color) {
    s32 i;

    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->mFrames = 0;
    self->mSize = 1.0f;
    self->mSpeed = 0.0f;
    self->mRange = 0.0f;
    self->mWidth = 0.0f;
    self->mLength = 0.0f;
    for (i = 0; i < 3; i++) {
        self->mGlows[i] = NULL;
    }
    self->mStreaks = NULL;
    self->mTexture = NULL;
    self->mPrim = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 5);
    if (!ChargeMake(self)) {
        return -1;
    }
    ChargePlace(self, at);
    ChargeInitBalls(self);
    return 0;
}

/* value: a list of numbers, the first isn't looked at, or a matrix (0x8000) */
static s32 ChargeMessage(SceneCharge* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        ChargeStart(self, &self->mAt, values[1], values[2]);
        break;
    case 1:
        ChargeStop(self);
        break;
    case 2:
        ChargeShoot(self, values[1], values[2], values[3], values[4]);
        break;
    case 3:
        ChargeClearBalls(self);
        break;
    case 0x8000:
        ChargePlace(self, (Matrix*)value);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneCharge(Matrix* at, u32 color) {
    SceneCharge* self = ActorNew(6, kActorNoLowMemory, sizeof(SceneCharge), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ChargeUpdate, (ActorFunc)ChargeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ChargeInit(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ChargeMessage);
    }
    return self;
}
