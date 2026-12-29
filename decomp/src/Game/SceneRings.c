#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SceneFx.h"
#include "Runtime/String.h"

/* Electricity around a place in a cutscene (a guess): bent bands of light that open like rings, a glow at the end of each, and now and
   then a shower of lines. */

#define PI 3.1415927f
#define RADIANS(degrees) ((degrees) * PI / 180.0f)

enum { kRings = 16, kRingPoints = 20, kStrips = 11, kStripPoints = 64, kAllPoints = kStrips * kStripPoints };

typedef struct Ring {
    u8 mIsOn;                       /* 0x00 */
    Vec4 mPlace;                    /* 0x04 */
    f32 mAngle;                     /* 0x14  about z, in radians */
    f32 mLength;                    /* 0x18  how far it goes */
    f32 mGone;                      /* 0x1C  and how far it has come: its width */
    Vec4 mPoints[kRingPoints];      /* 0x20  along its middle */
} Ring;
CHECK_SIZEOF(Ring, 0x160);

typedef struct SceneRings {
    Actor mActor;                   /* 0x00 */
    Phases mPhases;                 /* 0x30 */
    Matrix mAt;                     /* 0x44 */
    f32 mSize;                      /* 0x84  the longest a ring gets */
    s32 mWait;                      /* 0x88  frames to the next ring */
    s32 mBoltWait;                  /* 0x8C  and to the next shower */
    s32 mBoltState;                 /* 0x90  0: waits, 1: a shower now */
    s32 mBoltCount;                 /* 0x94  lines in it */
    Texture* mTexture;              /* 0x98 */
    Prim* mPrim;                    /* 0x9C  the bands */
    Texture* mDotTexture;           /* 0xA0 */
    Prim* mDotPrim;                 /* 0xA4  the glows */
    Ring mRings[kRings];            /* 0xA8 */
    void* mBolts;                   /* 0x16A8  a cloud of lines */
} SceneRings;
CHECK_SIZEOF(SceneRings, 0x16AC);

enum { kRingsOff, kRingsOn };

static void RingsFree(SceneRings* self);
static u8 RingsRun(SceneRings* self);
static void RingsBegin(void* data);
static u8 RingsFrame(void* data);
static void RingsReset(SceneRings* self);
static u8 RingAdd(SceneRings* self, Vec4* at, f32 angle, f32 length);
static void RingsMove(SceneRings* self);
static void RingsClear(SceneRings* self);

static void RingsUpdate(SceneRings* self) {
    if (!RingsRun(self)) {
        ActorEnd(self);
    }
}

static void RingsEnd(SceneRings* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mDotPrim != NULL) {
        self->mDotPrim = fn_7F1C6BB4(self->mDotPrim);
    }
    if (self->mBolts != NULL) {
        LineCloudFree(self->mBolts);
    }
}

static u8 RingsRun(SceneRings* self) {
    PhasesRun(&self->mPhases);
    RingsMove(self);
    return 1;
}

static void RingsStart(SceneRings* self, const Matrix* at) {
    self->mAt = *at;
    self->mPrim->mFlags |= 0x3000;
    LineCloudShow(self->mBolts, 0);
    PhasesBegin(&self->mPhases, kRingsOn);
}

static void RingsStop(SceneRings* self) {
    PhasesBegin(&self->mPhases, kRingsOff);
    self->mPrim->mFlags |= 0x3000;
    self->mDotPrim->mFlags |= 0x3000;
    LineCloudClear(self->mBolts);
    LineCloudShow(self->mBolts, 0);
    RingsClear(self);
}

static void RingsPlace(SceneRings* self) {
    MatrixTurned(&self->mAt, &self->mPrim->mMatrix);
    MatrixTurned(&self->mAt, &self->mDotPrim->mMatrix);
    LineCloudPlace(self->mBolts, &self->mAt);
}

static u8 RingsMake(SceneRings* self) {
    PrimVertex* vertex;
    s32 count, i;

    self->mPrim = PrimNew(0xA0002, kStrips, kStripPoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    vertex = self->mPrim->mVertices[0];
    count = 0;
    memset(self->mPrim->mPoints[0], 0, kAllPoints * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kAllPoints * sizeof(Vec4));
    for (i = 0; i < kAllPoints; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
        count++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], count * sizeof(PrimVertex));
    self->mPrim->mFlags |= 0x3000;
    self->mDotPrim = PrimNew(0xA0005, 1, kRings, 0);
    if (self->mDotPrim == NULL) {
        return 0;
    }
    self->mDotTexture = TextureFind(0xA80643);
    self->mDotPrim->mPriority = 0;
    PrimSetTexture(self->mDotPrim, self->mDotTexture);
    self->mDotPrim->mAlpha = BlendMode(1);
    memset(self->mDotPrim->mPoints[0], 0, kRings * sizeof(Vec4));
    memset(self->mDotPrim->mPoints[1], 0, kRings * sizeof(Vec4));
    memset(self->mDotPrim->mPoints[0], 0, kRings * sizeof(Vec4));       /* a mistake: it should be the vertices */
    memset(self->mDotPrim->mPoints[1], 0, kRings * sizeof(Vec4));
    self->mDotPrim->mFlags |= 0x3000;
    self->mBolts = NewLineCloud(60);
    if (self->mBolts == NULL) {
        return -1;                          /* a mistake: that isn't 0 */
    }
    LineCloudRun(self->mBolts, 1);
    LineCloudShow(self->mBolts, 0);
    return 1;
}

static void RingsBegin(void* data) {
    SceneRings* self = data;

    RingsPlace(self);
    self->mPrim->mFlags &= ~0x3000;
    self->mDotPrim->mFlags &= ~0x3000;
    LineCloudShow(self->mBolts, 1);
}

/* Now and then a new ring, and a shower of lines. */
static u8 RingsFrame(void* data) {
    SceneRings* self = data;
    s32 i;
    f32 most, least, angle, length;
    Vec4 at;
    Vec4 speed;
    Vec4 push;
    Vec4 way;
    Angles turn;

    most = self->mSize;
    least = 0.3f * most;
    FrameTime();
    if (self->mWait <= 0) {
        angle = 2.0f * PI * Random01();
        at.x = 10.0f * cosf(angle);
        at.y = 10.0f * sinf(angle);
        at.z = 0.0f;
        at.w = 1.0f;
        RingAdd(self, &at, angle, least + (most - least) * Random01());
        self->mWait = 10.0f + 40.0f * Random01();
    }
    self->mWait--;
    switch (self->mBoltState) {
    case 0:
        if (self->mBoltWait <= 0) {
            self->mBoltState = 1;
            self->mBoltCount = (Random() & 7) + 16;
        } else {
            self->mBoltWait--;
        }
        break;
    case 1:
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 0.0f;
        for (i = 0; i < self->mBoltCount; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            turn.x = (u16)((u32)Random() % 341 + 3868) % 4096;
            turn.y = (u16)((u32)Random() % 341 + 3925) % 4096;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = 30.0f + 10.0f * Random01();
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            push.x = 0.0f;
            push.y = -1.5f;
            push.z = 0.0f;
            LineCloudAdd(self->mBolts, &at, &speed, &push, 20, 255, 128, 64, 255);
        }
        self->mBoltState = 0;
        self->mBoltWait = (u32)Random() % 50 + 20;
        break;
    }
    return 1;
}

static void RingsReset(SceneRings* self) {
    Ring* ring = self->mRings;
    s32 i, k;

    for (i = 0; i < kRings; i++) {
        ring->mIsOn = 0;
        ring->mPlace = lbl_7F493220;
        ring->mAngle = 0.0f;
        ring->mLength = 0.0f;
        ring->mGone = 0.0f;
        for (k = 0; k < kRingPoints; k++) {
            ring->mPoints[k] = lbl_7F493220;
        }
        ring++;
    }
}

/* 0: all are in use */
static u8 RingAdd(SceneRings* self, Vec4* at, f32 angle, f32 length) {
    Ring* ring = self->mRings;
    s32 i;

    for (i = 0; i < kRings; i++) {
        if (!ring->mIsOn) {
            ring->mIsOn = 1;
            ring->mPlace = *at;
            ring->mAngle = angle;
            ring->mLength = length;
            ring->mGone = 0.0f;
            return 1;
        }
        ring++;
    }
    return 0;
}

/* The rings get wider, tremble, and are written to the prims. */
static void RingsMove(SceneRings* self) {
    f32 wobble, drift, rise;
    s32 n;
    f32 time;
    PrimVertex* vertex;
    f32 a;
    Ring* other;
    s32 count;
    f32 length;
    Ring* ring;
    s32 buffer;
    Vec4* point;
    f32 width;
    s32 i;
    f32 step, angle;
    s32 k;
    PrimSprite* sprite;
    s32 filled;
    Vec4 middle;
    Angles turn;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    middle = lbl_7F493220;
    ring = self->mRings;
    step = 8.0f * time;
    filled = 0;
    for (i = 0; i < kRings; i++) {
        if (ring->mIsOn) {
            angle = PI + PI * (50.0f / 180.0f) * Random01();
            for (k = 0; k < kRingPoints; k++) {
                width = 0.5f * ring->mGone;
                a = TurnWithin(PI + angle * (k + 1) / 20.0f);
                wobble = 4.0f * Random01() - 2.0f;
                ring->mPoints[k].x = width * cosf(a) + width + wobble;
                ring->mPoints[k].y = 12.0f * Random01() - 6.0f;
                drift = 12.0f * Random01() - 6.0f;
                rise = sinf(PI * (k + 1) / 20.0f);
                ring->mPoints[k].z = (150.0f + 50.0f * Random01()) * rise + drift;
                ring->mPoints[k].w = 1.0f;
            }
            turn.x = 0;
            turn.y = 0;
            turn.z = 4096.0f * ring->mAngle / (2.0f * PI);
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(ring->mPoints, ring->mPoints, kRingPoints);
            for (k = 0; k < kRingPoints; k++) {
                ring->mPoints[k].x += ring->mPlace.x;
                ring->mPoints[k].y += ring->mPlace.y;
                ring->mPoints[k].z += ring->mPlace.z;
            }
            ring->mGone += step;
            if (ring->mGone >= ring->mLength) {
                ring->mIsOn = 0;
                continue;                   /* a mistake: the next round looks at this one again */
            }
            for (k = 0; k < kRingPoints; k++) {
                if (k == 0) {
                    point->x = ring->mPlace.x;
                    point->y = ring->mPlace.y - 2.0f;
                    point->z = ring->mPlace.z;
                    middle.x += point->x;
                    middle.y += point->y;
                    middle.z += point->z;
                    vertex->u = 0;
                    vertex->v = 0x800;
                    vertex->q = 0x1000;
                    vertex->mFlags = 0xFFF;
                    vertex->r = 128;
                    vertex->g = 128;
                    vertex->b = 255;
                    vertex->a = 255;
                    point++;
                    vertex++;
                    filled++;
                    *point = point[-1];
                    *vertex = vertex[-1];
                    middle.x += point->x;
                    middle.y += point->y;
                    middle.z += point->z;
                    point++;
                    vertex++;
                    filled++;
                    point->x = ring->mPlace.x;
                    point->y = 2.0f + ring->mPlace.y;
                    point->z = ring->mPlace.z;
                    middle.x += point->x;
                    middle.y += point->y;
                    middle.z += point->z;
                    vertex->u = 0x1000;
                    vertex->v = 0x800;
                    vertex->q = 0x1000;
                    vertex->mFlags = 0xFFF;
                    vertex->r = 128;
                    vertex->g = 128;
                    vertex->b = 255;
                    vertex->a = 255;
                    point++;
                    vertex++;
                    filled++;
                }
                point->x = ring->mPoints[k].x;
                point->y = ring->mPoints[k].y - 2.0f;
                point->z = ring->mPoints[k].z;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                vertex->u = 0;
                vertex->v = 0x800;
                vertex->q = 0x1000;
                vertex->mFlags = 0xFFF;
                vertex->r = 128;
                vertex->g = 128;
                vertex->b = 255;
                vertex->a = 255;
                point++;
                vertex++;
                filled++;
                point->x = ring->mPoints[k].x;
                point->y = 2.0f + ring->mPoints[k].y;
                point->z = ring->mPoints[k].z;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                vertex->u = 0x1000;
                vertex->v = 0x800;
                vertex->q = 0x1000;
                vertex->mFlags = 0xFFF;
                vertex->r = 128;
                vertex->g = 128;
                vertex->b = 255;
                vertex->a = 255;
                point++;
                vertex++;
                filled++;
                if (k == kRingPoints - 1) {
                    *point = point[-1];
                    *vertex = vertex[-1];
                    point++;
                    vertex++;
                    filled++;
                }
            }
        }
        ring++;
    }
    if (filled > 0) {
        middle.x /= (f32)filled;
        middle.y /= (f32)filled;
        middle.z /= (f32)filled;
    }
    for (i = 0; i < kAllPoints - filled; i++) {     /* a mistake: filled counts too, half of them are left */
        *point = middle;
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        point++;
        vertex++;
        filled++;
    }
    self->mDotPrim->mBuffer ^= 1;
    buffer = self->mDotPrim->mBuffer;
    point = self->mDotPrim->mPoints[buffer];
    sprite = self->mDotPrim->mVertices[buffer];
    count = 0;
    other = self->mRings;
    for (n = 0; n < kRings; n++) {
        if (other->mIsOn) {
            *point = other->mPoints[kRingPoints - 1];
            length = 0.5f * (40.0f + 20.0f * Random01());
            angle = 2.0f * PI * Random01();
            sprite->r = 128;
            sprite->g = 128;
            sprite->b = 255;
            sprite->a = 255;
            sprite->mWidth = length * cosf(angle);
            sprite->mHeight = length * sinf(angle);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 4096;
            sprite->v1 = 4096;
            point++;
            sprite++;
            count++;
        }
        other++;
    }
    memset((PrimSprite*)self->mDotPrim->mVertices[buffer] + count, 0, (kRings - count) * sizeof(PrimSprite));
    for (i = 0; i < kRings - count; i++) {
        *point = lbl_7F493220;
        point++;
    }
}

static void RingsClear(SceneRings* self) {
    Ring* ring = self->mRings;
    s32 i;

    for (i = 0; i < kRings; i++) {
        ring->mIsOn = 0;
        ring++;
    }
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {RingsBegin, RingsFrame}};

static s32 RingsInit(SceneRings* self, const Matrix* at, f32 size) {
    self->mAt = *at;
    self->mSize = size;
    self->mWait = 0;
    self->mBoltWait = 0;
    self->mBoltState = 0;
    self->mBoltCount = 0;
    self->mTexture = NULL;
    self->mPrim = NULL;
    self->mDotTexture = NULL;
    self->mDotPrim = NULL;
    self->mBolts = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!RingsMake(self)) {
        return -1;
    }
    RingsPlace(self);
    RingsReset(self);
    return 0;
}

static s32 RingsMessage(SceneRings* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        RingsStart(self, &self->mAt);
        break;
    case 1:
        RingsStop(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        RingsPlace(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneRings(const Matrix* at, f32 size) {
    SceneRings* self = ActorNew(6, kActorNoLowMemory, sizeof(SceneRings), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RingsUpdate, (ActorFunc)RingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RingsInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)RingsMessage);
    }
    return self;
}
