#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* A cloud of streaks: as Game/SpriteCloud.c, but each is a square seen from the corner, long along its speed and turned to the eye. */

enum { kNoMore = 0xFFFF };          /* StreakFrame.mTime after the last one */

enum {                              /* StreakKind.mFlags: what the frames change, from one to the next */
    kFrameColor = 1,
    kFrameAlpha = 2
};

typedef struct StreakFrame {
    u16 mTime;                      /* 0x0 */
    u8 r, g, b, a;                  /* 0x2 */
} StreakFrame;
CHECK_SIZEOF(StreakFrame, 6);

typedef struct StreakKind {
    u16 mFlags;                     /* 0x0 */
    u32 mTexture;                   /* 0x4 */
    StreakFrame* mFrames;           /* 0x8 */
} StreakKind;
CHECK_SIZEOF(StreakKind, 0xC);

typedef struct Streak {
    u8 mIsUsed;                     /* 0x00 */
    Vec4 mPlace;                    /* 0x04 */
    Vec4 mSize;                     /* 0x14  x: how long, y: how wide */
    Vec4 mSpeed;                    /* 0x24 */
    Vec4 mPull;                     /* 0x34 */
    u8 r, g, b;                     /* 0x44 */
    s16 mAlpha;                     /* 0x48  0 to 255; it goes when that falls below 0 */
    s16 mFade;                      /* 0x4A */
    f32 mTime;                      /* 0x4C  of the frame */
    u16 mFrame;                     /* 0x50 */
} Streak;
CHECK_SIZEOF(Streak, 0x54);

typedef struct StreakCloud {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30 */
    u16 mCount;                     /* 0x34  room for as many */
    s32 mBlend;                     /* 0x38 */
    f32 mTime;                      /* 0x3C  how many frames an update stands for: only the frames' own time runs by it */
    u8 mFollowsTime;                /* 0x40  or mTime stays 1 */
    Streak* mStreaks;               /* 0x44  behind this struct */
    s32* mFree;                     /* 0x48  the numbers of those that went, behind the streaks */
    s32 mFreeCount;                 /* 0x4C */
    s32 mUsed;                      /* 0x50  streaks from here on were never used */
    s32 mPieces;                    /* 0x54 */
    Prim* mPrim;                    /* 0x58 */
    Texture* mTexture;              /* 0x5C */
    s32 mMemory;                    /* 0x60  the size of the streaks and the list */
} StreakCloud;
CHECK_SIZEOF(StreakCloud, 0x64);

enum { kPiecePoints = 64, kStreakPoints = 4 };

static s32 StreakCloudInit(s32 kind, StreakCloud* self, u16 count, s32 blend, s32 memory);
static void StreakCloudUpdate(StreakCloud* self);
static void StreakCloudEnd(StreakCloud* self);
static u8 StreakCloudMakePrim(StreakCloud* self);
static u8 StreakCloudReset(StreakCloud* self);
static u8 StreakCloudFrame(StreakCloud* self);
static u8 StreakCloudDrop(StreakCloud* self);
static void StreakCloudDraw(StreakCloud* self);
static void StreakReset(Streak* streak);

void* NewStreakCloud(s32 kind, u16 count, s32 blend) {
    StreakCloud* self;
    s32 memory;

    memory = count * sizeof(Streak) + count * sizeof(s32);
    self = ActorNew(6, kActorNoLowMemory, sizeof(StreakCloud) + memory, 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreakCloudUpdate, (ActorFunc)StreakCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StreakCloudInit(kind, self, count, blend, memory) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void StreakCloudFree(void* cloud) {
    ActorEnd(cloud);
}

void StreakCloudPlace(void* cloud, const Matrix* place) {
    MatrixTurned(place, &((StreakCloud*)cloud)->mPrim->mMatrix);
}

void StreakCloudClear(void* cloud) {
    StreakCloud* self = cloud;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        StreakCloudRemove(self, i);
    }
}

void StreakCloudRun(void* cloud, s32 on) {
    ((StreakCloud*)cloud)->mFollowsTime = on;
}

s32 StreakCloudAdd(void* cloud, const Vec4* at, const Vec4* size, s16 alpha) {
    StreakCloud* self = cloud;
    s32 number;
    Streak* streak;

    if (self->mFreeCount == 0) {
        if (self->mUsed >= self->mCount) {
            return -1;
        }
        number = self->mUsed++;
    } else {
        number = self->mFree[self->mFreeCount - 1];
        self->mFreeCount--;
    }
    streak = &self->mStreaks[number];
    StreakReset(streak);
    streak->mIsUsed = 1;
    streak->mPlace = *at;
    streak->mSize = *size;
    streak->mAlpha = alpha;
    return number;
}

s32 StreakCloudRemove(void* cloud, s32 number) {
    StreakCloud* self = cloud;

    if (self->mStreaks[number].mIsUsed) {
        self->mStreaks[number].mIsUsed = 0;
        self->mFree[self->mFreeCount] = number;
        self->mFreeCount++;
        return 1;
    }
    return 0;
}

s32 StreakCloudSetSpeed(void* cloud, s32 number, const Vec4* speed) {
    StreakCloud* self = cloud;

    if (self->mStreaks[number].mIsUsed) {
        self->mStreaks[number].mSpeed = *speed;
        return 1;
    }
    return 0;
}

s32 StreakCloudSetPull(void* cloud, s32 number, const Vec4* pull) {
    StreakCloud* self = cloud;

    if (self->mStreaks[number].mIsUsed) {
        self->mStreaks[number].mPull = *pull;
        return 1;
    }
    return 0;
}

s32 StreakCloudSetColor(void* cloud, s32 number, u8 r, u8 g, u8 b) {
    StreakCloud* self = cloud;

    if (self->mStreaks[number].mIsUsed) {
        self->mStreaks[number].r = r;
        self->mStreaks[number].g = g;
        self->mStreaks[number].b = b;
        return 1;
    }
    return 0;
}

void StreakCloudShow(void* cloud, u8 isShown) {
    StreakCloud* self = cloud;

    if (isShown) {
        self->mPrim->mFlags &= ~0x3000;
    } else {
        self->mPrim->mFlags |= 0x3000;
    }
}

static s32 StreakCloudInit(s32 kind, StreakCloud* self, u16 count, s32 blend, s32 memory) {
    self->mKind = kind;
    self->mCount = count;
    self->mBlend = blend;
    self->mTime = 1.0f;
    self->mFollowsTime = 0;
    self->mStreaks = NULL;
    self->mFreeCount = 0;
    self->mUsed = 0;
    self->mPieces = 0;
    self->mPrim = NULL;
    self->mTexture = NULL;
    self->mMemory = memory;
    self->mStreaks = (Streak*)((u8*)self + sizeof(StreakCloud));
    self->mFree = (s32*)((u8*)self + self->mCount * sizeof(Streak) + sizeof(StreakCloud));
    if (!StreakCloudMakePrim(self)) {
        return -1;
    }
    StreakCloudReset(self);
    return 0;
}

static void StreakCloudUpdate(StreakCloud* self) {
    StreakCloudFrame(self);
}

static void StreakCloudEnd(StreakCloud* self) {
    StreakCloudDrop(self);
}

static StreakFrame sFrames0[4] = {{3, 255, 255, 255, 0}, {10, 255, 255, 255, 255}, {0, 255, 255, 255, 0}, {kNoMore, 0, 0, 0, 0}};
static StreakFrame sFrames2[4] = {{2, 255, 255, 255, 0}, {10, 255, 255, 255, 255}, {0, 255, 255, 255, 0}, {kNoMore, 0, 0, 0, 0}};
static StreakFrame sFrames3[5] = {{3, 255, 255, 255, 0}, {7, 255, 255, 255, 255}, {20, 255, 255, 255, 255}, {0, 255, 255, 255, 0}, {kNoMore, 0, 0, 0, 0}};
static StreakFrame sFrames4[4] = {{2, 255, 255, 255, 0}, {25, 255, 255, 255, 255}, {0, 255, 255, 255, 0}, {kNoMore, 0, 0, 0, 0}};

static StreakKind sKinds[5] = {
    {kFrameColor | kFrameAlpha, 0x23A4E9, sFrames0},
    {kFrameColor | kFrameAlpha, 0x23D5C6, sFrames0},
    {kFrameColor | kFrameAlpha, 0x23D5C6, sFrames2},
    {kFrameColor | kFrameAlpha, 0xA80643, sFrames3},
    {kFrameAlpha, 0x133522, sFrames4}
};

static u8 StreakCloudMakePrim(StreakCloud* self) {
    s32 i, points;
    u32 size;
    PrimVertex* vertex;

    self->mPieces = (u32)(self->mCount * kStreakPoints + kPiecePoints - 1) / kPiecePoints;
    self->mPrim = PrimNew(kPrimTextured | kPrimBlended | kPrimNoCull | kPrimStrip, self->mPieces, kPiecePoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    points = self->mPieces * kPiecePoints;
    self->mTexture = TextureFind(sKinds[self->mKind].mTexture);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(self->mBlend);
    vertex = self->mPrim->mVertices[0];
    size = points * sizeof(Vec4);
    memset(self->mPrim->mPoints[0], 0, size);
    memset(self->mPrim->mPoints[1], 0, size);
    for (i = 0; i < points; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = i % 4 < 2 ? 0x8FFF : 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], points * sizeof(PrimVertex));
    self->mPrim->mFlags |= 0xE000;
    return 1;
}

static u8 StreakCloudReset(StreakCloud* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        StreakReset(&self->mStreaks[i]);
    }
    return 1;
}

static u8 StreakCloudFrame(StreakCloud* self) {
    if (self->mFollowsTime) {
        self->mTime = FrameTime();
    }
    StreakCloudDraw(self);
    return 1;
}

static u8 StreakCloudDrop(StreakCloud* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    return 1;
}

static void StreakCloudDraw(StreakCloud* self) {
    StreakKind* kind;
    StreakFrame* frame;
    Streak* streak;
    Vec4* point;
    PrimVertex* vertex;
    u8 r, g, b, a;
    s32 filled;
    s32 i, k;
    s32 left;
    s32 buffer;
    Camera* view;
    f32 length, width;
    Vec4 way;
    Vec4 look;
    Vec4 side;

    self->mPrim->mBuffer ^= 1;
    kind = &sKinds[self->mKind];
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    vertex = self->mPrim->mVertices[buffer];
    view = ViewGet(0);
    look.x = view->mTarget.x - view->mEye.x;
    look.y = view->mTarget.y - view->mEye.y;
    look.z = view->mTarget.z - view->mEye.z;
    VecNormalize(&look, &look);
    filled = 0;
    for (i = 0; i < self->mCount; i++) {
        streak = &self->mStreaks[i];
        if (streak->mIsUsed) {
            frame = &kind->mFrames[streak->mFrame];
            streak->mPlace.x += streak->mSpeed.x;
            streak->mPlace.y += streak->mSpeed.y;
            streak->mPlace.z += streak->mSpeed.z;
            streak->mSpeed.x += streak->mPull.x;
            streak->mSpeed.y += streak->mPull.y;
            streak->mSpeed.z += streak->mPull.z;
            streak->mAlpha += streak->mFade;
            if (streak->mAlpha < 0) {
                streak->mAlpha = 0;
                StreakCloudRemove(self, i);
                continue;
            } else if (streak->mAlpha > 255) {
                streak->mAlpha = 255;
            }
            if (!(kind->mFlags & kFrameColor)) {
                r = streak->r;
                g = streak->g;
                b = streak->b;
            } else {
                StreakFrame* next = &kind->mFrames[streak->mFrame + 1];
                f32 part = streak->mTime / (f32)frame->mTime;

                if (next->mTime != kNoMore) {
                    r = streak->r * (s32)(part * ((f32)next->r - (f32)frame->r) + (f32)frame->r) / 255;
                    g = streak->g * (s32)(part * ((f32)next->g - (f32)frame->g) + (f32)frame->g) / 255;
                    b = streak->b * (s32)(part * ((f32)next->b - (f32)frame->b) + (f32)frame->b) / 255;
                } else {
                    r = streak->r * frame->r / 255;
                    g = streak->g * frame->g / 255;
                    b = streak->b * frame->b / 255;
                }
            }
            if (!(kind->mFlags & kFrameAlpha)) {
                a = streak->mAlpha;
            } else {
                StreakFrame* next = &kind->mFrames[streak->mFrame + 1];
                f32 part = streak->mTime / (f32)frame->mTime;

                if (next->mTime != kNoMore) {
                    a = streak->mAlpha * (s32)(part * ((f32)next->a - (f32)frame->a) + (f32)frame->a) / 255;
                } else {
                    a = streak->mAlpha * frame->a / 255;
                }
            }
            VecNormalize(&streak->mSpeed, &way);
            length = 0.5f * streak->mSize.x;
            width = 0.5f * streak->mSize.y;
            fn_7F1156FC(&side, &look, &way);
            point[0].x = way.x * length + streak->mPlace.x;
            point[0].y = way.y * length + streak->mPlace.y;
            point[0].z = way.z * length + streak->mPlace.z;
            point[1].x = side.x * width + streak->mPlace.x;
            point[1].y = side.y * width + streak->mPlace.y;
            point[1].z = side.z * width + streak->mPlace.z;
            point[2].x = streak->mPlace.x - side.x * width;
            point[2].y = streak->mPlace.y - side.y * width;
            point[2].z = streak->mPlace.z - side.z * width;
            point[3].x = streak->mPlace.x - way.x * length;
            point[3].y = streak->mPlace.y - way.y * length;
            point[3].z = streak->mPlace.z - way.z * length;
            vertex[0].u = 0;
            vertex[0].v = 0;
            vertex[1].u = 0x1000;
            vertex[1].v = 0;
            vertex[2].u = 0;
            vertex[2].v = 0x1000;
            vertex[3].u = 0x1000;
            vertex[3].v = 0x1000;
            for (k = 0; k < kStreakPoints; k++) {
                vertex[k].r = r;
                vertex[k].g = g;
                vertex[k].b = b;
                vertex[k].a = a;
                vertex[k].q = 0x1000;
            }
            vertex[0].mFlags = 0x8FFF;
            vertex[1].mFlags = 0x8FFF;
            vertex[2].mFlags = 0xFFF;
            vertex[3].mFlags = 0xFFF;
            streak->mTime += self->mTime;
            if (streak->mTime >= (f32)frame->mTime) {
                streak->mTime = 0.0f;
                streak->mFrame++;
                if (kind->mFrames[streak->mFrame].mTime == kNoMore) {
                    StreakCloudRemove(self, i);
                }
            }
        } else {
            for (k = 0; k < kStreakPoints; k++) {
                point[k].x = 0.0f;
                point[k].y = 0.0f;
                point[k].z = 0.0f;
                vertex[k].r = 0;
                vertex[k].g = 0;
                vertex[k].b = 0;
                vertex[k].a = 0;
                vertex[k].q = 0x1000;
                vertex[k].mFlags = k < 2 ? 0x8FFF : 0xFFF;
            }
        }
        point += kStreakPoints;
        vertex += kStreakPoints;
        filled += kStreakPoints;
    }
    left = self->mPieces * kPiecePoints - filled;
    for (i = 0; i < left; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->q = 0x1000;
        vertex->mFlags = i % 4 < 2 ? 0x8FFF : 0xFFF;
        point++;
        vertex++;
    }
}

static void StreakReset(Streak* streak) {
    streak->mIsUsed = 0;
    streak->mPlace = lbl_7F493220;
    streak->mSize = lbl_7F493220;
    streak->mSpeed = lbl_7F493220;
    streak->mPull = lbl_7F493220;
    streak->mAlpha = 255;
    streak->r = 255;
    streak->g = 255;
    streak->b = 255;
    streak->mFade = 0;
    streak->mTime = 0.0f;
    streak->mFrame = 0;
}
