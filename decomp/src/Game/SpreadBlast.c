#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SpreadBlast.h"

/* A blast in a scene: puffs and streaks burst out in the first frame, then sprites rise and fall back for two thirds of its time. The same as
   Game/SparkFountain.c, but it waits for a message and can start again. */

#define PI 3.1415927f
#define RADIANS(degrees) ((degrees) * PI / 180.0f)

typedef struct SpreadBlast {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Matrix mTurned;                 /* 0x70  the same place, turned another way. Nobody reads it */
    u8 r, g, b, a;                  /* 0xB0 */
    s32 mFrames;                    /* 0xB4 */
    f32 mSize;                      /* 0xB8 */
    f32 mSpread;                    /* 0xBC  radians */
    s32 mCount;                     /* 0xC0  streaks */
    f32 mSpeed;                     /* 0xC4 */
    void* mPuffs;                   /* 0xC8 */
    void* mStreaks;                 /* 0xCC */
    Phases mPhases;                 /* 0xD0 */
} SpreadBlast;
CHECK_SIZEOF(SpreadBlast, 0xE4);

static u8 SpreadBlastRun(SpreadBlast* self);

static void SpreadBlastUpdate(SpreadBlast* self) {
    if (!SpreadBlastRun(self)) {
        ActorEnd(self);
    }
}

static void SpreadBlastEnd(SpreadBlast* self) {
    if (self->mPuffs != NULL) {
        SpriteCloudFree(self->mPuffs);
    }
    if (self->mStreaks != NULL) {
        StreakCloudFree(self->mStreaks);
    }
}

static u8 SpreadBlastRun(SpreadBlast* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void SpreadBlastStart(SpreadBlast* self, const Matrix* at, const Matrix* turned, s32 time, s32 size, s32 spread, s32 count, s32 speed) {
    self->mAt = *at;
    self->mTurned = *turned;
    self->mFrames = time * 60 / 300;
    self->mSize = (f32)size / 100.0f;
    self->mSpread = PI * (f32)spread / 180.0f;
    self->mCount = count;
    self->mSpeed = speed;
    PhasesBegin(&self->mPhases, 1);
}

static void SpreadBlastStop(SpreadBlast* self) {
    SpriteCloudClear(self->mPuffs);
    SpriteCloudShow(self->mPuffs, 0);
    StreakCloudClear(self->mStreaks);
    StreakCloudShow(self->mStreaks, 0);
    PhasesBegin(&self->mPhases, 0);
}

static void SpreadBlastMoved(SpreadBlast* self) {
}

static void SpreadBlastBegin(void* data) {
    SpreadBlast* self = data;

    SpreadBlastMoved(self);
    SpriteCloudShow(self->mPuffs, 1);
    StreakCloudShow(self->mStreaks, 1);
}

static u8 SpreadBlastFrame(void* data) {
    s32 i, count, number, other, k;
    Matrix matrix;
    Vec4 at;
    s32 step;
    Vec4 size;
    Vec4 growth;
    Vec4 speed;
    Vec4 faster;
    Vec4 way;
    Angles turn;
    f32 time = FrameTime();
    s32 third = ((SpreadBlast*)data)->mFrames / 3;
    SpreadBlast* self = data;
    f32 scale, length, fall, angle;

    matrix = self->mAt;
    matrix.mRow[3].x = 0.0f;
    matrix.mRow[3].y = 0.0f;
    matrix.mRow[3].z = 0.0f;
    TransformSet(&matrix);
    if (PhasesFrames(&self->mPhases) == 0) {
        for (i = 0; i < 32; i++) {
            at = self->mAt.mRow[3];
            size.y = size.x = self->mSize * (300.0f + 50.0f * Random01());
            number = SpriteCloudAdd(self->mPuffs, &at, &size, 32);
            if (number >= 0) {
                angle = RADIANS(300.0f) + RADIANS(120.0f) * Random01();
                length = time * (self->mSize * (3.0f + 2.0f * Random01()));
                speed.x = length * sinf(angle);
                speed.y = time * (self->mSize * (6.0f * Random01() - 3.0f));
                speed.z = length * cosf(angle);
                TransformPoints(&speed, &speed, 1);
                SpriteCloudSetSpeed(self->mPuffs, number, &speed);
                faster.x = 0.0f;
                faster.y = 0.0f;
                faster.z = 0.0f;
                SpriteCloudSetPull(self->mPuffs, number, &faster);
                growth.x = 2.0f;
                growth.y = 2.0f;
                SpriteCloudSetGrowth(self->mPuffs, number, &growth);
                SpriteCloudSetColor(self->mPuffs, number, self->r, self->g, self->b);
                SpriteCloudSetAlpha(self->mPuffs, number, self->a * 32 / 255);
            }
        }
        count = self->mCount;
        at = self->mAt.mRow[3];
        for (k = 0; k < count; k++) {
            size.x = self->mSize * (270.0f + 54.0f * Random01());
            size.y = 60.0f * self->mSize;
            other = StreakCloudAdd(self->mStreaks, &at, &size, self->a * 128 / 255);
            if (other >= 0) {
                angle = self->mSpread;
                angle = TurnWithin(angle * Random01() - 0.5f * angle);
                length = time * (self->mSize * (20.0f + 40.0f * Random01()));
                speed.x = length * sinf(angle);
                speed.y = time * (10.0f * Random01() - 5.0f);
                speed.z = length * cosf(angle);
                TransformPoints(&speed, &speed, 1);
                StreakCloudSetSpeed(self->mStreaks, other, &speed);
                StreakCloudSetColor(self->mStreaks, other, self->r, self->g, self->b);
            }
        }
    }
    count = 1;
    if (PhasesTime(&self->mPhases) < third + third) {
        if (PhasesTime(&self->mPhases) < third) {
            scale = self->mSize;
        } else {
            scale = self->mSize * (1.0f - (PhasesTime(&self->mPhases) - third) / third);
        }
        if ((scale >= 0.0f ? scale : -scale) < 0.0001f) {
            step = 5;
        } else {
            step = 5.0f - 6.0f * scale;
        }
        if (step < 1) {
            step = 1;
            count = 4.0f * self->mSize;
        }
        if ((s32)PhasesTime(&self->mPhases) % step == 0) {
            at = self->mAt.mRow[3];
            fall = -2.0f * (time * time);
            for (i = 0; i < count; i++) {
                size.y = size.x = self->mSize * (50.0f + 20.0f * Random01());
                number = SpriteCloudAdd(self->mPuffs, &at, &size, self->a);
                if (number >= 0) {
                    angle = RADIANS(350.0f) + RADIANS(20.0f) * Random01();
                    length = time * (self->mSpeed * (0.9f + 0.1f * Random01()));
                    speed.x = length * sinf(angle);
                    speed.y = time * (5.0f + 5.0f * Random01());
                    speed.z = length * cosf(angle);
                    TransformPoints(&speed, &speed, 1);
                    SpriteCloudSetSpeed(self->mPuffs, number, &speed);
                    faster.x = 0.0f;
                    faster.y = fall;
                    faster.z = 0.0f;
                    SpriteCloudSetPull(self->mPuffs, number, &faster);
                    SpriteCloudSetSpin(self->mPuffs, number, RADIANS(12.0f) * Random01() - RADIANS(6.0f));
                    SpriteCloudSetColor(self->mPuffs, number, self->r, self->g, self->b);
                }
            }
        }
        at = self->mAt.mRow[3];
        fall = -0.4f * (time * time);
        for (i = 0; i < 2; i++) {
            size.y = size.x = self->mSize * (100.0f + 60.0f * Random01());
            number = SpriteCloudAdd(self->mPuffs, &at, &size, self->a * 64 / 255);
            if (number >= 0) {
                growth.y = growth.x = 2.0f * self->mSize;
                SpriteCloudSetGrowth(self->mPuffs, number, &growth);
                length = time * (self->mSize * (20.0f + 10.0f * Random01()));
                way.x = 0.0f;
                way.y = 0.0f;
                way.z = 1.0f;
                turn.x = (Random() & 0x3FF) + 0xE00;
                turn.y = (Random() & 0x3FF) + 0xE00;
                turn.z = 0;
                TransformMake(&lbl_7F493220, &turn);
                TransformPoints(&way, &way, 1);
                speed.x = way.x * length;
                speed.y = way.y * length;
                speed.z = way.z * length;
                TransformPoints(&speed, &speed, 1);         /* meant for the matrix from above, but gets the last one again */
                SpriteCloudSetSpeed(self->mPuffs, number, &speed);
                faster.x = 0.0f;
                faster.y = fall;
                faster.z = 0.0f;
                SpriteCloudSetPull(self->mPuffs, number, &faster);
                SpriteCloudSetTurn(self->mPuffs, number, 2.0f * PI * Random01());
                SpriteCloudSetSpin(self->mPuffs, number, RADIANS(16.0f) * Random01() - RADIANS(8.0f));
                SpriteCloudSetColor(self->mPuffs, number, self->r, self->g, self->b);
            }
        }
    }
    if (PhasesTime(&self->mPhases) >= self->mFrames - 1) {
        SpreadBlastStop(self);
        return 0;
    }
    return 1;
}

f32 PhasesTime(Phases* phases) {
    return phases->mTime;
}

u32 PhasesFrames(Phases* phases) {
    return phases->mFrames;
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {SpreadBlastBegin, SpreadBlastFrame}};
static CloudSetup sSprites = {2, 300, 2};
static CloudSetup sStreaks = {1, 100, 2};

static s32 SpreadBlastInit(SpreadBlast* self, const Matrix* at, u32 color) {
    self->mAt = *at;
    color = ColorBrightened(color);
    self->r = color & 0xFF;
    self->g = color >> 8 & 0xFF;
    self->b = color >> 16 & 0xFF;
    self->a = (s32)(color >> 24) * 255 / 128;
    self->mSize = 1.0f;
    self->mSpread = PI;
    self->mCount = 60;
    self->mSpeed = 30.0f;
    self->mPuffs = NULL;
    self->mStreaks = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    self->mPuffs = NewSpriteCloud(sSprites.mKind, sSprites.mCount, sSprites.mBlend);
    if (self->mPuffs == NULL) {
        return -1;
    }
    SpriteCloudRun(self->mPuffs, 1);
    SpriteCloudShow(self->mPuffs, 0);
    self->mStreaks = NewStreakCloud(sStreaks.mKind, sStreaks.mCount, sStreaks.mBlend);
    if (self->mStreaks == NULL) {
        return -1;
    }
    StreakCloudRun(self->mStreaks, 1);
    StreakCloudShow(self->mStreaks, 0);
    SpreadBlastMoved(self);
    return 0;
}

static s32 SpreadBlastMessage(SpreadBlast* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case kBlastStart: {
        Matrix turned;
        Vec4 place;
        Angles turn;

        place = self->mAt.mRow[3];
        turn.x = 40 * 4096 / 360;
        turn.y = 270 * 4096 / 360;
        turn.z = 0;
        TransformMake(&place, &turn);
        TransformGet2(&turned);
        SpreadBlastStart(self, &self->mAt, &turned, values[1], values[2], values[3], values[4], values[5]);
        break;
    }
    case kBlastStop:
        SpreadBlastStop(self);
        break;
    case kBlastPlace:
        self->mAt = *(Matrix*)value;
        SpreadBlastMoved(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSpreadBlast(const Matrix* place, u32 color) {
    SpreadBlast* self;

    if (!EffectsAreFull()) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(SpreadBlast), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpreadBlastUpdate, (ActorFunc)SpreadBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SpreadBlastInit(self, place, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SpreadBlastMessage);
    }
    return self;
}
