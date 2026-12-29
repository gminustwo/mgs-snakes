#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BeamTarget.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SceneThings.h"
#include "Runtime/String.h"

/* A cutscene's beam between its place and a target (Game/BeamTarget.c): first streaks gather at the target, then there is a line of sprites
   with sparks at both ends. Much of it is the same as Game/RayGlow.c. Its owner tells it by messages what to do. */

#define PI 3.1415927f

enum { kSprites = 6 * 32 };

enum {
    kBeamShow = 0,                  /* its width, the target's number */
    kBeamHide = 1,
    kBeamFade = 2,                  /* how long */
    kBeamCharge = 3,                /* its strength in percent, the target's number */
    kBeamPlace = 0x8000             /* a matrix */
};

typedef struct ChargeBeam {
    Actor mActor;                   /* 0x00 */
    Phases mPhases;                 /* 0x30  0: nothing, 1: the beam, 2: it charges */
    Matrix mPlace;                  /* 0x44 */
    Vec4 mGoal;                     /* 0x84  the target's place */
    Matrix mGoalMatrix;             /* 0x94 */
    u8 r, g, b;                     /* 0xD4 */
    f32 mWidth;                     /* 0xD8 */
    s32 mTarget;                    /* 0xDC */
    f32 mLeft;                      /* 0xE0  frames until it has faded, 0: it doesn't */
    s32 mFade;                      /* 0xE4  of how many */
    f32 mStrength;                  /* 0xE8  1: usual */
    s32 mGlow;                      /* 0xEC  its number in the third cloud */
    f32 mGlowSize;                  /* 0xF0 */
    Texture* mTexture;              /* 0xF4 */
    Prim* mPrim;                    /* 0xF8 */
    void* mSparks[3];               /* 0xFC  at the beam's place, at the target, the glow there */
    void* mStreaks[1];              /* 0x108 */
} ChargeBeam;
CHECK_SIZEOF(ChargeBeam, 0x10C);

static u8 ChargeBeamRun(ChargeBeam* self);
static void ChargeBeamAim(ChargeBeam* self);

static void ChargeBeamUpdate(ChargeBeam* self) {
    if (!ChargeBeamRun(self)) {
        ActorEnd(self);
    }
}

static void ChargeBeamEnd(ChargeBeam* self) {
    s32 i;

    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    for (i = 0; i < 3; i++) {
        if (self->mSparks[i] != NULL) {
            SpriteCloudFree(self->mSparks[i]);
            self->mSparks[i] = NULL;
        }
    }
    for (i = 0; i < 1; i++) {
        if (self->mStreaks[i] != NULL) {
            StreakCloudFree(self->mStreaks[i]);
            self->mStreaks[i] = NULL;
        }
    }
}

static u8 ChargeBeamRun(ChargeBeam* self) {
    ChargeBeamAim(self);
    PhasesRun(&self->mPhases);
    return 1;
}

static void ChargeBeamShow(ChargeBeam* self, s32 width, s32 target) {
    self->mWidth = width;
    self->mTarget = target;
    PhasesBegin(&self->mPhases, 1);
}

static void ChargeBeamHide(ChargeBeam* self) {
    s32 i;

    PhasesBegin(&self->mPhases, 0);
    self->mPrim->mFlags |= 0x3000;
    for (i = 0; i < 3; i++) {
        SpriteCloudShow(self->mSparks[i], 0);
    }
    StreakCloudShow(self->mStreaks[0], 0);
    SpriteCloudShow(self->mSparks[2], 0);
}

static s32 ChargeBeamFade(ChargeBeam* self, s32 time) {
    if (PhasesNow(&self->mPhases) == 1) {
        self->mFade = time * 60 / 300;
        self->mLeft = self->mFade;
        return 1;
    }
    return 0;
}

u16 PhasesNow(Phases* phases) {
    return phases->mPhase;
}

static void ChargeBeamCharge(ChargeBeam* self, s32 strength, s32 target) {
    self->mStrength = strength / 100.0f;
    self->mTarget = target;
    PhasesBegin(&self->mPhases, 2);
}

static void ChargeBeamAim(ChargeBeam* self) {
    BeamTargetPlace(&self->mGoal, self->mTarget);
    BeamTargetMatrix(&self->mGoalMatrix, self->mTarget);
}

static void ChargeBeamBegin(void* data) {
    ChargeBeam* self = data;
    s32 i;
    Vec4 size;

    self->mLeft = 0.0f;
    self->mPrim->mFlags &= ~0x3000;
    for (i = 0; i < 3; i++) {
        SpriteCloudShow(self->mSparks[i], 1);
    }
    StreakCloudShow(self->mStreaks[0], 0);
    SpriteCloudShow(self->mSparks[2], 1);
    self->mGlowSize = 40.0f * self->mWidth;
    size.y = size.x = self->mGlowSize;
    SpriteCloudSetSize(self->mSparks[2], self->mGlow, &size);
}

static u8 ChargeBeamFrame(ChargeBeam* self) {
    PrimSprite* sprite;
    s32 buffer, count, filled;
    u8 glow;
    s32 alpha;
    f32 width;
    Vec4* point;
    s32 sparks;
    f32 time;
    Vec4 from;
    s32 number, haze;
    u8 fade;
    Vec4 to, middle, size, speed;
    s32 i;
    Vec4 way;
    Angles turn;
    s32 left, faint;
    f32 length;

    time = FrameTime();
    if (self->mLeft > 0.0f) {
        fade = 255.0f * self->mLeft / self->mFade;
        self->mLeft -= time;
        if (self->mLeft <= 0.0f) {
            ChargeBeamHide(self);
            return 0;
        }
    } else {
        fade = 255;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    from = self->mGoal;
    to = self->mPlace.mRow[3];
    width = self->mWidth * (0.7f + 0.3f * Random01());
    count = DistanceBetween(&from, &to) / (0.3f * width);
    if (count < 1) {
        count = 1;
    } else if (count > kSprites) {
        count = kSprites;
    }
    middle = lbl_7F493220;
    alpha = fade * 255 / 255;
    filled = 0;
    for (i = 0; i < count; i++) {
        f32 part = (f32)i / (f32)(count - 1);

        point->x = part * (to.x - from.x) + from.x;
        point->y = part * (to.y - from.y) + from.y;
        point->z = part * (to.z - from.z) + from.z;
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
        sprite->a = alpha;
        point++;
        sprite++;
        filled++;
    }
    left = kSprites - filled;
    if (filled > 0) {
        middle.x /= (f32)filled;
        middle.y /= (f32)filled;
        middle.z /= (f32)filled;
    }
    memset(sprite, 0, left * sizeof(PrimSprite));
    for (i = 0; i < left; i++) {
        *point = middle;
        point++;
    }

    faint = fade * 16 / 255;
    count = 4.0f * time;
    for (i = 0; i < count; i++) {
        size.y = size.x = self->mWidth * (8.0f + 2.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &self->mGoal, &size, faint);
        if (number >= 0) {
            way.x = to.x - from.x;
            way.y = to.y - from.y;
            way.z = to.z - from.z;
            VecNormalize(&way, &way);
            turn.x = (u16)((u32)Random() % 910 + 3640) % 4096;
            turn.y = (u16)((u32)Random() % 910 + 3640) % 4096;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (20.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -(f32)faint / (20.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    faint = fade * 32 / 255;
    sparks = 2.0f * time;
    for (i = 0; i < sparks; i++) {
        size.y = size.x = self->mWidth * (2.0f + 10.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &self->mGoal, &size, faint);
        if (number >= 0) {
            way.x = to.x - from.x;
            way.y = to.y - from.y;
            way.z = to.z - from.z;
            VecNormalize(&way, &way);
            length = time * (80.0f + 20.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -(f32)faint / (30.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    for (i = 0; i < count; i++) {
        size.y = size.x = 0.5f * self->mWidth * (0.6f + 0.4f * Random01());
        number = SpriteCloudAdd(self->mSparks[0], &to, &size, alpha);
        if (number >= 0) {
            way.x = from.x - to.x;
            way.y = from.y - to.y;
            way.z = from.z - to.z;
            VecNormalize(&way, &way);
            turn.x = (u32)Random() % 910 - 455;
            turn.y = (u32)Random() % 910 - 455;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (40.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[0], number, &speed);
            SpriteCloudSetColor(self->mSparks[0], number, self->r, self->g, self->b);
        }
    }
    haze = fade * 24 / 255;
    for (i = 0; i < count; i++) {
        size.y = size.x = self->mWidth * (5.0f + 2.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &to, &size, haze);
        if (number >= 0) {
            way.x = from.x - to.x;
            way.y = from.y - to.y;
            way.z = from.z - to.z;
            VecNormalize(&way, &way);
            turn.x = (u32)Random() % 910 - 455;
            turn.y = (u32)Random() % 910 - 455;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (25.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -(f32)haze / (15.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    if (PhasesTime(&self->mPhases) < 30.0f) {
        glow = 80 - (s32)(80.0f * PhasesTime(&self->mPhases) / 29.0f);
    } else {
        SpriteCloudShow(self->mSparks[2], 0);
    }
    SpriteCloudSetAlpha(self->mSparks[2], self->mGlow, glow);       /* never set after half a second: nobody sees it then */
    SpriteCloudMove(self->mSparks[2], self->mGlow, &self->mGoal);
    return 1;
}

static void ChargeBeamChargeBegin(void* data) {
    ChargeBeam* self = data;
    s32 i;
    Vec4 size;

    self->mPrim->mFlags |= 0x3000;
    for (i = 0; i < 3; i++) {
        SpriteCloudShow(self->mSparks[i], 0);
    }
    StreakCloudShow(self->mStreaks[0], 1);
    SpriteCloudShow(self->mSparks[2], 1);
    self->mGlowSize = 400.0f * self->mStrength;
    size.y = size.x = self->mGlowSize;
    SpriteCloudSetSize(self->mSparks[2], self->mGlow, &size);
}

static u8 ChargeBeamChargeFrame(void* data) {
    ChargeBeam* self = data;
    s32 i, count, number;
    u8 alpha;
    f32 time, distance, scale, speed, frames, pull;
    Vec4 at;
    Vec4 size;
    Vec4 step;
    Vec4 faster;
    Vec4 way;
    Angles turn;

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
        scale = 0.3f * self->mStrength + 0.7f;
        distance = 300.0f * scale;
        at.x = way.x * distance;
        at.y = way.y * distance;
        at.z = way.z * distance;
        size.x = self->mStrength * (50.0f * Random01() + 100.0f);
        size.y = 30.0f * self->mStrength;
        number = StreakCloudAdd(self->mStreaks[0], &at, &size, 80);
        if (number >= 0) {
            speed = 2.0f * scale * time;
            step.x = -way.x * speed;
            step.y = -way.y * speed;
            step.z = -way.z * speed;
            StreakCloudSetSpeed(self->mStreaks[0], number, &step);
            frames = 30.0f / time;      /* it gets to the middle in half a second */
            pull = -(2.0f * (distance - speed * frames)) / (frames * frames);
            faster.x = way.x * pull;
            faster.y = way.y * pull;
            faster.z = way.z * pull;
            StreakCloudSetPull(self->mStreaks[0], number, &faster);
            StreakCloudSetColor(self->mStreaks[0], number, self->r, self->g, self->b);
        }
    }
    StreakCloudPlace(self->mStreaks[0], &self->mGoalMatrix);
    if (PhasesTime(&self->mPhases) < 60.0f) {
        alpha = 128.0f * PhasesTime(&self->mPhases) / 59.0f * (0.3f * Random01() + 0.7f);
    } else {
        alpha = 128.0f * (0.3f * Random01() + 0.7f);
    }
    SpriteCloudSetAlpha(self->mSparks[2], self->mGlow, alpha);
    SpriteCloudMove(self->mSparks[2], self->mGlow, &self->mGoal);
    return 1;
}

static PhaseFuncs sPhases[3] = {{NULL, NULL}, {ChargeBeamBegin, (u8 (*)(void*))ChargeBeamFrame}, {ChargeBeamChargeBegin, ChargeBeamChargeFrame}};
static CloudSetup sSparks[3] = {{15, 150, 1}, {16, 300, 1}, {18, 1, 1}};
static CloudSetup sStreaks[1] = {{3, 100, 1}};

static s32 ChargeBeamInit(const Matrix* at, ChargeBeam* self, u32 color) {
    s32 i;

    self->mPlace = *at;
    self->mGoal = lbl_7F493220;
    self->mGoalMatrix = kIdentity;
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->mWidth = 200.0f;
    self->mTarget = 0;
    self->mLeft = 0.0f;
    self->mFade = 0;
    self->mStrength = 1.0f;
    self->mGlow = -1;
    self->mGlowSize = 0.0f;
    self->mTexture = NULL;
    self->mPrim = NULL;
    for (i = 0; i < 3; i++) {
        self->mSparks[i] = NULL;
    }
    for (i = 0; i < 1; i++) {
        self->mStreaks[i] = NULL;
    }
    PhasesInit(&self->mPhases, self, sPhases, 3);
    self->mPrim = PrimNew(0xA0004, 6, 32, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    memset(self->mPrim->mPoints[0], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mVertices[0], 0, kSprites * sizeof(PrimSprite));
    memset(self->mPrim->mVertices[1], 0, kSprites * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0x3000;
    for (i = 0; i < 3; i++) {
        self->mSparks[i] = NewSpriteCloud(sSparks[i].mKind, sSparks[i].mCount, sSparks[i].mBlend);
        if (self->mSparks[i] == NULL) {
            return -1;
        }
        SpriteCloudRun(self->mSparks[i], 1);
        SpriteCloudShow(self->mSparks[i], 0);
    }
    for (i = 0; i < 1; i++) {
        self->mStreaks[i] = NewStreakCloud(sStreaks[i].mKind, sStreaks[i].mCount, sStreaks[i].mBlend);
        if (self->mStreaks[i] == NULL) {
            return -1;
        }
        StreakCloudRun(self->mStreaks[i], 1);
        StreakCloudShow(self->mStreaks[i], 0);
    }
    {
        Vec4 place;
        Vec4 size;

        size = place = lbl_7F493220;
        self->mGlow = SpriteCloudAdd(self->mSparks[2], &place, &size, 0);
    }
    return 0;
}

static s32 ChargeBeamMessage(ChargeBeam* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case kBeamShow:
        ChargeBeamShow(self, words[1], words[2]);
        break;
    case kBeamHide:
        ChargeBeamHide(self);
        break;
    case kBeamFade:
        ChargeBeamFade(self, words[1]);
        break;
    case kBeamCharge:
        ChargeBeamCharge(self, words[1], words[2]);
        break;
    case kBeamPlace:
        self->mPlace = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewChargeBeam(const Matrix* at, s32 color) {
    ChargeBeam* self = ActorNew(6, kActorNoLowMemory, sizeof(ChargeBeam), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ChargeBeamUpdate, (ActorFunc)ChargeBeamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ChargeBeamInit(at, self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ChargeBeamMessage);
    }
    return self;
}
