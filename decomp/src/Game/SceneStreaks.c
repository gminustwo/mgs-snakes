#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SceneFx.h"

/* A flash in a cutscene: a few glows in front of a place, and streaks of light that shoot out to both sides, all in one frame. It lasts
   half a second and can be started again. */

#define PI 3.1415927f

typedef struct SceneStreaks {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    u8 r, g, b, a;                  /* 0x70 */
    f32 mSize;                      /* 0x74 */
    void* mGlows;                   /* 0x78 */
    void* mStreaks;                 /* 0x7C */
    Phases mPhases;                 /* 0x80  0: nothing, 1: it is on */
} SceneStreaks;
CHECK_SIZEOF(SceneStreaks, 0x94);

static u8 StreaksRun(SceneStreaks* self);

static void StreaksUpdate(SceneStreaks* self) {
    if (!StreaksRun(self)) {
        ActorEnd(self);
    }
}

static void StreaksEnd(SceneStreaks* self) {
    if (self->mGlows != NULL) {
        SpriteCloudFree(self->mGlows);
    }
    if (self->mStreaks != NULL) {
        StreakCloudFree(self->mStreaks);
    }
}

static u8 StreaksRun(SceneStreaks* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

/* size: in percent */
static void StreaksStart(SceneStreaks* self, const Matrix* at, s32 size) {
    self->mAt = *at;
    self->mSize = size / 100.0f;
    PhasesBegin(&self->mPhases, 1);
}

static void StreaksStop(SceneStreaks* self) {
    SpriteCloudClear(self->mGlows);
    SpriteCloudShow(self->mGlows, 0);
    StreakCloudClear(self->mStreaks);
    StreakCloudShow(self->mStreaks, 0);
    PhasesBegin(&self->mPhases, 0);
}

static void StreaksPlace(SceneStreaks* self) {
    SpriteCloudPlace(self->mGlows, &self->mAt);
    SpriteCloudShow(self->mGlows, 1);
    StreakCloudPlace(self->mStreaks, &self->mAt);
    StreakCloudShow(self->mStreaks, 1);
}

static void StreaksBegin(void* self) {
    StreaksPlace(self);
}

static u8 StreaksFrame(void* data) {
    SceneStreaks* self = data;
    s32 other, streak, glow;
    s32 count, back;            /* how many streaks to the front and to the back */
    s32 i;
    Vec4 at, size, growth, speed;
    f32 angle, length;

    if (PhasesFrames(&self->mPhases) == 0) {
        for (i = 0; i < 10; i++) {
            at.x = 0.0f;
            at.y = 0.0f;
            at.z = 150.0f;
            size.y = size.x = self->mSize * (100.0f + 20.0f * Random01());
            glow = SpriteCloudAdd(self->mGlows, &at, &size, self->a * 64 / 255);
            if (glow >= 0) {
                angle = 2.0f * PI * Random01();
                length = self->mSize * (2.0f + 2.0f * Random01()) * FrameTime();
                speed.x = length * cosf(angle);
                speed.y = length * sinf(angle);
                speed.z = 0.0f;
                SpriteCloudSetSpeed(self->mGlows, glow, &speed);
                growth.y = growth.x = self->mSize;
                SpriteCloudSetGrowth(self->mGlows, glow, &growth);
                SpriteCloudSetColor(self->mGlows, glow, self->r, self->g, self->b);
            }
        }
        count = 12.0f * self->mSize;
        back = 6.0f * self->mSize;
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 150.0f;
        for (i = 0; i < count; i++) {
            size.x = self->mSize * (200.0f + 40.0f * Random01());
            size.y = 30.0f * self->mSize;
            streak = StreakCloudAdd(self->mStreaks, &at, &size, self->a * 128 / 255);
            if (streak >= 0) {
                speed.x = self->mSize * (20.0f + 30.0f * Random01()) * FrameTime();
                speed.y = 15.0f * Random01() - 7.5f;
                speed.z = 15.0f * Random01() - 7.5f;
                StreakCloudSetSpeed(self->mStreaks, streak, &speed);
                StreakCloudSetColor(self->mStreaks, streak, self->r, self->g, self->b);
            }
        }
        for (i = 0; i < back; i++) {
            size.x = 200.0f + 40.0f * Random01();
            size.y = 30.0f;
            other = StreakCloudAdd(self->mStreaks, &at, &size, self->a * 128 / 255);
            if (other >= 0) {
                speed.x = -(self->mSize * (10.0f + 10.0f * Random01()) * FrameTime());
                speed.y = 5.0f * Random01() - 2.5f;
                speed.z = 5.0f * Random01() - 2.5f;
                StreakCloudSetSpeed(self->mStreaks, other, &speed);
                StreakCloudSetColor(self->mStreaks, other, self->r, self->g, self->b);
            }
        }
    }
    if (PhasesTime(&self->mPhases) >= 29.0f) {
        StreaksStop(self);
        return 0;
    }
    return 1;
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {StreaksBegin, StreaksFrame}};
static CloudSetup sGlows = {3, 300, 2};
static CloudSetup sStreaks = {2, 150, 2};

static s32 StreaksInit(SceneStreaks* self, const Matrix* at, u32 color) {
    color = ColorBrightened(color);
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->a = (s32)(color >> 24) * 255 / 128;
    self->mSize = 1.0f;
    self->mGlows = NULL;
    self->mStreaks = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    self->mGlows = NewSpriteCloud(sGlows.mKind, sGlows.mCount, sGlows.mBlend);
    if (self->mGlows == NULL) {
        return -1;
    }
    SpriteCloudRun(self->mGlows, 1);
    SpriteCloudShow(self->mGlows, 0);
    SpriteCloudPlace(self->mGlows, &self->mAt);
    self->mStreaks = NewStreakCloud(sStreaks.mKind, sStreaks.mCount, sStreaks.mBlend);
    if (self->mStreaks == NULL) {
        return -1;
    }
    StreakCloudRun(self->mStreaks, 1);
    StreakCloudShow(self->mStreaks, 0);
    StreakCloudPlace(self->mStreaks, &self->mAt);
    self->mAt = *at;
    StreaksPlace(self);
    return 0;
}

/* value: a list of numbers, the first isn't looked at, or a matrix (0x8000) */
static s32 StreaksMessage(SceneStreaks* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        StreaksStart(self, &self->mAt, ((s32*)value)[1]);
        break;
    case 1:
        StreaksStop(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        StreaksPlace(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneStreaks(const Matrix* at, u32 color) {
    SceneStreaks* self;

    if (!EffectsAreFull()) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(SceneStreaks), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreaksUpdate, (ActorFunc)StreaksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StreaksInit(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)StreaksMessage);
    }
    return self;
}
