#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Game/SceneThings.h"
#include "Runtime/String.h"

/* A cutscene's effect: bent ribbons that grow out of a middle to all sides, each with a glow at its end, and sparks thrown forward. Its owner
   tells it by messages what to do. */

#define PI 3.1415927f
#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

enum {
    kArcs = 16,
    kArcSteps = 20,                 /* pairs of points along a ribbon */
    kStrips = 11,
    kStripPoints = 64
};

enum {
    kArcShow = 0,
    kArcHide = 1,
    kArcThrow = 2,                  /* how wide in degrees, how many, r, g, b, a, their speed in percent */
    kArcChange = 3,                 /* depth, speed in percent, height, r, g, b, a, arcs in percent */
    kArcPlace = 0x8000              /* a matrix */
};

typedef struct Arc {
    u8 mIsUsed;                     /* 0x000 */
    Vec4 mPlace;                    /* 0x004 */
    f32 mTurn;                      /* 0x014  about the way it all goes, radians */
    f32 mEnd;                       /* 0x018  it goes when it has grown so far */
    f32 mReach;                     /* 0x01C */
    Vec4 mPoints[kArcSteps][2];     /* 0x020  its two edges */
} Arc;
CHECK_SIZEOF(Arc, 0x2A0);

typedef struct ArcSparks {
    Actor mActor;                   /* 0x0000 */
    Phases mPhases;                 /* 0x0030  0: nothing, 1: it is on */
    Matrix mPlace;                  /* 0x0044 */
    f32 mReach;                     /* 0x0084  how far the arcs go at most */
    f32 mDepth;                     /* 0x0088  how far they bend forward */
    f32 mSpeed;                     /* 0x008C */
    f32 mHeight;                    /* 0x0090  of a ribbon */
    u8 r, g, b, a;                  /* 0x0094 */
    f32 mRate;                      /* 0x0098  the more, the more arcs there are */
    f32 mSpread;                    /* 0x009C  of the sparks, degrees */
    s32 mSparkCount;                /* 0x00A0 */
    u8 mSparkR, mSparkG, mSparkB, mSparkA;      /* 0x00A4 */
    f32 mSparkSpeed;                /* 0x00A8 */
    u8 mThrows;                     /* 0x00AC  1: sparks in the next frame */
    s32 mWait;                      /* 0x00B0  frames until the next arc */
    s32 xb4_;                       /* 0x00B4  only cleared */
    s32 xb8_;                       /* 0x00B8 */
    Texture* mTexture;              /* 0x00BC */
    Prim* mPrim;                    /* 0x00C0  the ribbons, all in one strip */
    Texture* mGlowTexture;          /* 0x00C4 */
    Prim* mGlow;                    /* 0x00C8 */
    Arc mArcs[kArcs];               /* 0x00CC */
    void* mSparks;                  /* 0x2ACC  a cloud of lines */
} ArcSparks;
CHECK_SIZEOF(ArcSparks, 0x2AD0);

static u8 ArcSparksRun(ArcSparks* self);
static void ArcSparksDraw(ArcSparks* self);
static void ArcSparksPlace(ArcSparks* self);
static s32 ArcSparksAdd(ArcSparks* self, Vec4* at, f32 turn, f32 end);
static void ArcSparksStop(ArcSparks* self);

static void ArcSparksUpdate(ArcSparks* self) {
    if (!ArcSparksRun(self)) {
        ActorEnd(self);
    }
}

static void ArcSparksEnd(ArcSparks* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mGlow != NULL) {
        self->mGlow = fn_7F1C6BB4(self->mGlow);
    }
    if (self->mSparks != NULL) {
        LineCloudFree(self->mSparks);
    }
}

static u8 ArcSparksRun(ArcSparks* self) {
    PhasesRun(&self->mPhases);
    ArcSparksDraw(self);
    return 1;
}

static void ArcSparksShow(ArcSparks* self, const Matrix* at) {
    self->mPlace = *at;
    self->mPrim->mFlags |= 0x3000;
    LineCloudShow(self->mSparks, 0);
    PhasesBegin(&self->mPhases, 1);
}

static void ArcSparksHide(ArcSparks* self) {
    PhasesBegin(&self->mPhases, 0);
    self->mPrim->mFlags |= 0x3000;
    self->mGlow->mFlags |= 0x3000;
    LineCloudClear(self->mSparks);
    LineCloudShow(self->mSparks, 0);
    ArcSparksStop(self);
}

static void ArcSparksThrow(ArcSparks* self, s32 spread, s32 count, s32 r, s32 g, s32 b, s32 a, s32 speed) {
    self->mSpread = spread;
    self->mSparkCount = count;
    self->mSparkR = r;
    self->mSparkG = g;
    self->mSparkB = b;
    self->mSparkA = a;
    self->mSparkSpeed = speed / 100.0f;
    self->mThrows = 1;
}

static void ArcSparksChange(ArcSparks* self, s32 depth, s32 speed, s32 height, s32 r, s32 g, s32 b, s32 a, s32 rate) {
    self->mDepth = depth;
    self->mSpeed = speed / 100.0f;
    self->mHeight = height;
    self->r = r;
    self->g = g;
    self->b = b;
    self->a = a * 255 / 128;
    self->mRate = rate / 100.0f;
}

static void ArcSparksPlace(ArcSparks* self) {
    MatrixTurned(&self->mPlace, &self->mPrim->mMatrix);
    MatrixTurned(&self->mPlace, &self->mGlow->mMatrix);
    LineCloudPlace(self->mSparks, &self->mPlace);
}

/* 0: no memory. When the cloud can't be made it returns -1 as a u8, which counts as success. */
static u8 ArcSparksMakePrims(ArcSparks* self) {
    PrimVertex* vertex;
    s32 i;

    self->mPrim = PrimNew(0xA0002, kStrips, kStripPoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    vertex = self->mPrim->mVertices[0];
    memset(self->mPrim->mPoints[0], 0, kStrips * kStripPoints * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kStrips * kStripPoints * sizeof(Vec4));
    for (i = 0; i < kStrips * kStripPoints; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kStrips * kStripPoints * sizeof(PrimVertex));
    self->mPrim->mFlags |= 0x3000;
    self->mGlow = PrimNew(0xA0005, 1, kArcs, 0);
    if (self->mGlow == NULL) {
        return 0;
    }
    self->mGlowTexture = TextureFind(0xA80643);
    self->mGlow->mPriority = 0;
    PrimSetTexture(self->mGlow, self->mGlowTexture);
    self->mGlow->mAlpha = BlendMode(1);
    memset(self->mGlow->mPoints[0], 0, kArcs * sizeof(Vec4));
    memset(self->mGlow->mPoints[1], 0, kArcs * sizeof(Vec4));
    memset(self->mGlow->mVertices[0], 0, kArcs * sizeof(PrimSprite));
    memset(self->mGlow->mVertices[1], 0, kArcs * sizeof(PrimSprite));
    self->mGlow->mFlags |= 0x3000;
    self->mSparks = NewLineCloud(60);
    if (self->mSparks == NULL) {
        return -1;
    }
    LineCloudRun(self->mSparks, 1);
    LineCloudShow(self->mSparks, 0);
    return 1;
}

static void ArcSparksBegin(void* data) {
    ArcSparks* self = data;

    ArcSparksPlace(self);
    self->mPrim->mFlags &= ~0x3000;
    self->mGlow->mFlags &= ~0x3000;
    LineCloudShow(self->mSparks, 1);
}

static u8 ArcSparksFrame(void* data) {
    ArcSparks* self = data;
    s32 spread;
    f32 most, least, turn, rate;
    f32 length;
    Vec4 at, speed, push;
    Angles angles;
    s32 i;
    Vec4 way;

    most = self->mReach;
    least = 0.3f * most;
    FrameTime();
    if (self->mWait <= 0) {
        turn = 2.0f * PI * Random01();
        at.x = 10.0f * cosf(turn);
        at.y = 10.0f * sinf(turn);
        at.z = 0.0f;
        at.w = 1.0f;
        ArcSparksAdd(self, &at, turn, (most - least) * Random01() + least);
        rate = self->mRate;
        if (ABS(rate) < 0.0001f) {
            rate = 1.0f;
        }
        self->mWait = (40.0f * Random01() + 10.0f) / rate;
    }
    self->mWait--;
    if (self->mThrows) {
        self->mThrows = 0;
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 0.0f;
        for (i = 0; i < self->mSparkCount; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            spread = (s16)(4096.0f * TurnWithin(self->mSpread) / 360.0f);      /* degrees, though it takes radians: a mistake of the game's */
            angles.x = (u16)((u32)Random() % spread + 0x1000 - spread / 2) % 4096;
            angles.y = (u16)((u32)Random() % spread + 0x1000 - spread / 2) % 4096;
            angles.z = 0;
            TransformMake(&lbl_7F493220, &angles);
            TransformPoints(&way, &way, 1);
            length = self->mSparkSpeed * (10.0f * Random01() + 30.0f);
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            push.x = 0.0f;
            push.y = -1.5f;
            push.z = 0.0f;
            LineCloudAdd(self->mSparks, &at, &speed, &push, 20, self->mSparkR, self->mSparkG, self->mSparkB, self->mSparkA);
        }
    }
    return 1;
}

static void ArcSparksClear(ArcSparks* self) {
    Arc* arc = self->mArcs;
    s32 i, k;

    for (i = 0; i < kArcs; i++) {
        arc->mIsUsed = 0;
        arc->mPlace = lbl_7F493220;
        arc->mTurn = 0.0f;
        arc->mEnd = 0.0f;
        arc->mReach = 0.0f;
        for (k = 0; k < kArcSteps; k++) {
            arc->mPoints[k][0] = lbl_7F493220;      /* not the other edge */
        }
        arc++;
    }
}

/* 0: all are in use */
static s32 ArcSparksAdd(ArcSparks* self, Vec4* at, f32 turn, f32 end) {
    Arc* arc = self->mArcs;
    s32 i;

    for (i = 0; i < kArcs; i++) {
        if (!arc->mIsUsed) {
            arc->mIsUsed = 1;
            arc->mPlace = *at;
            arc->mTurn = turn;
            arc->mEnd = end;
            arc->mReach = 0.0f;
            return 1;
        }
        arc++;
    }
    return 0;
}

#define COLOR(vertex)       \
    (vertex).r = self->r;   \
    (vertex).g = self->g;   \
    (vertex).b = self->b;   \
    (vertex).a = self->a

#define ADD(sum, point)     \
    (sum).x += (point).x;   \
    (sum).y += (point).y;   \
    (sum).z += (point).z

static void ArcSparksDraw(ArcSparks* self) {
    s32 shown;
    PrimVertex* vertex;
    s32 i;
    f32 turn;
    Vec4* point;
    Arc* arc;
    f32 half;
    f32 x, z;
    s32 used;
    f32 bend;
    s32 m;
    PrimSprite* sprite;
    Vec4 at;
    s32 buffer;
    Angles angles;
    s32 left;
    f32 time;
    s32 n;
    Arc* spark;
    f32 height, angle, size;
    s32 k;
    Vec4 middle;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    vertex = self->mPrim->mVertices[buffer];
    middle = lbl_7F493220;
    used = 0;
    arc = self->mArcs;
    for (i = 0; i < kArcs; i++) {
        if (arc->mIsUsed) {
            bend = 50.0f / 180.0f * PI * Random01() + PI;
            height = 0.5f * self->mHeight;
            for (k = 0; k < kArcSteps; k++) {
                half = 0.5f * arc->mReach;
                angle = TurnWithin(PI + bend * (k + 1) / 20.0f);
                x = 4.0f * Random01() - 2.0f;
                at.x = half * cosf(angle) + half + x;
                at.y = 12.0f * Random01() - 6.0f;
                z = 12.0f * Random01() - 6.0f;
                angle = sinf(PI * (k + 1) / 20.0f);
                at.z = self->mDepth * (((1.4f - 1.0f) * Random01() + 1.0f) * angle) + z;
                at.w = 1.0f;
                arc->mPoints[k][0] = at;
                arc->mPoints[k][0].x -= height;
                arc->mPoints[k][1] = at;
                arc->mPoints[k][1].x += height;
            }
            angles.x = 0;
            angles.y = 0;
            angles.z = 4096.0f * arc->mTurn / (2.0f * PI);
            TransformMake(&lbl_7F493220, &angles);
            TransformPoints(arc->mPoints[0], arc->mPoints[0], kArcSteps * 2);
            for (k = 0; k < kArcSteps; k++) {
                for (m = 0; m < 2; m++) {
                    arc->mPoints[k][m].x += arc->mPlace.x;
                    arc->mPoints[k][m].y += arc->mPlace.y;
                    arc->mPoints[k][m].z += arc->mPlace.z;
                }
            }
            arc->mReach += 8.0f * self->mSpeed * time;
            if (arc->mReach >= arc->mEnd) {
                arc->mIsUsed = 0;
                continue;           /* a mistake of the game's: arc stays, and the last ones aren't drawn in this frame */
            }
            for (k = 0; k < kArcSteps; k++) {
                if (k == 0) {
                    point[0].x = arc->mPlace.x;
                    point[0].y = arc->mPlace.y - height;
                    point[0].z = arc->mPlace.z;
                    ADD(middle, point[0]);
                    vertex[0].u = 0;
                    vertex[0].v = 0x800;
                    vertex[0].q = 0x1000;
                    vertex[0].mFlags = 0xFFF;
                    COLOR(vertex[0]);
                    point[1] = point[0];
                    vertex[1] = vertex[0];
                    ADD(middle, point[1]);
                    point[2].x = arc->mPlace.x;
                    point[2].y = arc->mPlace.y + height;
                    point[2].z = arc->mPlace.z;
                    ADD(middle, point[2]);
                    vertex[2].u = 0x1000;
                    vertex[2].v = 0x800;
                    vertex[2].q = 0x1000;
                    vertex[2].mFlags = 0xFFF;
                    COLOR(vertex[2]);
                    point += 3;
                    vertex += 3;
                    used += 3;
                }
                point[0].x = arc->mPoints[k][0].x;
                point[0].y = arc->mPoints[k][0].y;
                point[0].z = arc->mPoints[k][0].z;
                ADD(middle, point[0]);
                vertex[0].u = 0;
                vertex[0].v = 0x800;
                vertex[0].q = 0x1000;
                vertex[0].mFlags = 0xFFF;
                COLOR(vertex[0]);
                point[1].x = arc->mPoints[k][1].x;
                point[1].y = arc->mPoints[k][1].y + height;
                point[1].z = arc->mPoints[k][1].z;
                ADD(middle, point[1]);
                vertex[1].u = 0x1000;
                vertex[1].v = 0x800;
                vertex[1].q = 0x1000;
                vertex[1].mFlags = 0xFFF;
                COLOR(vertex[1]);
                point += 2;
                vertex += 2;
                used += 2;
                if (k == kArcSteps - 1) {
                    *point = point[-1];
                    *vertex = vertex[-1];
                    point++;
                    vertex++;
                    used++;
                }
            }
        }
        arc++;
    }
    if (used > 0) {
        middle.x /= (f32)used;
        middle.y /= (f32)used;
        middle.z /= (f32)used;
    }
    /* used grows as well, so only half of what is left is filled: a mistake of the game's */
    for (i = 0; i < kStrips * kStripPoints - used; i++) {
        *point++ = middle;
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
        used++;
    }

    self->mGlow->mBuffer ^= 1;
    buffer = self->mGlow->mBuffer;
    point = self->mGlow->mPoints[buffer];
    sprite = self->mGlow->mVertices[buffer];
    shown = 0;
    spark = self->mArcs;
    for (n = 0; n < kArcs; n++) {
        if (spark->mIsUsed) {
            point->x = (spark->mPoints[kArcSteps - 1][0].x + spark->mPoints[kArcSteps - 1][1].x) / 2.0f;
            point->y = (spark->mPoints[kArcSteps - 1][0].y + spark->mPoints[kArcSteps - 1][1].y) / 2.0f;
            point->z = (spark->mPoints[kArcSteps - 1][0].z + spark->mPoints[kArcSteps - 1][1].z) / 2.0f;
            size = 0.5f * (20.0f * Random01() + 40.0f);
            turn = 2.0f * PI * Random01();
            COLOR(*sprite);
            sprite->mWidth = size * cosf(turn);
            sprite->mHeight = size * sinf(turn);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            point++;
            sprite++;
            shown++;
        }
        spark++;
    }
    left = kArcs - shown;
    memset(&((PrimSprite*)self->mGlow->mVertices[buffer])[shown], 0, left * sizeof(PrimSprite));
    for (n = 0; n < left; n++) {
        *point++ = lbl_7F493220;
    }
}

static void ArcSparksStop(ArcSparks* self) {
    Arc* arc = self->mArcs;
    s32 i;

    for (i = 0; i < kArcs; i++) {
        arc->mIsUsed = 0;
        arc++;
    }
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {ArcSparksBegin, ArcSparksFrame}};

static s32 ArcSparksInit(ArcSparks* self, const Matrix* at, u32 color, f32 reach, f32 depth, f32 speed, f32 height, f32 rate) {
    self->mPlace = *at;
    self->mReach = reach;
    self->mDepth = depth;
    self->mSpeed = speed;
    self->mHeight = height;
    self->r = color & 0xFF;
    self->g = color >> 8 & 0xFF;
    self->b = color >> 16 & 0xFF;
    self->a = (s32)(color >> 24 & 0xFF) * 255 / 128;
    self->mRate = rate;
    self->mWait = 0;
    self->xb4_ = 0;
    self->xb8_ = 0;
    self->mSpread = 0.0f;
    self->mSparkCount = 0;
    self->mSparkR = 0;
    self->mSparkG = 0;
    self->mSparkB = 0;
    self->mSparkA = 0;
    self->mSparkSpeed = 0.0f;
    self->mThrows = 0;
    self->mTexture = NULL;
    self->mPrim = NULL;
    self->mGlowTexture = NULL;
    self->mGlow = NULL;
    self->mSparks = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!ArcSparksMakePrims(self)) {
        return -1;
    }
    ArcSparksPlace(self);
    ArcSparksClear(self);
    return 0;
}

static s32 ArcSparksMessage(ArcSparks* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case kArcShow:
        ArcSparksShow(self, &self->mPlace);
        break;
    case kArcHide:
        ArcSparksHide(self);
        break;
    case kArcThrow:
        ArcSparksThrow(self, words[1], words[2], words[3], words[4], words[5], words[6], words[7]);
        break;
    case kArcChange:
        ArcSparksChange(self, words[1], words[2], words[3], words[4], words[5], words[6], words[7], words[8]);
        break;
    case kArcPlace:
        self->mPlace = *(Matrix*)value;
        ArcSparksPlace(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewArcSparks(const Matrix* at, s32 color, f32 reach, f32 depth, f32 speed, f32 height, f32 rate) {
    ArcSparks* self = ActorNew(6, kActorNoLowMemory, sizeof(ArcSparks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ArcSparksUpdate, (ActorFunc)ArcSparksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ArcSparksInit(self, at, color, reach, depth, speed, height, rate) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ArcSparksMessage);
    }
    return self;
}
