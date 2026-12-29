#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* The third kind of cloud (Game/Particles.h): sparks drawn as short lines, each through its last three places. */

enum {
    kPlaces = 3,                    /* that a spark remembers */
    kLinePoints = kPlaces + 2,      /* and an unseen one at both ends: all lines are one strip */
    kPiecePoints = 64
};

#define WRAP(n, count) ((n) >= 0 ? (n) % (count) : (n) % (count) + (count))

typedef struct CloudLine {
    u8 mIsOn;                       /* 0x00 */
    Vec4 mSpeed;                    /* 0x04 */
    Vec4 mPush;                     /* 0x14  added to mSpeed */
    u8 r, g, b, a;                  /* 0x24 */
    s32 mCount;                     /* 0x28  of mPlaces that are known */
    s32 mNewest;                    /* 0x2C  of mPlaces */
    s32 mLife;                      /* 0x30  frames */
    f32 mAge;                       /* 0x34 */
    Vec4 mPlaces[kPlaces];          /* 0x38 */
} CloudLine;
CHECK_SIZEOF(CloudLine, 0x68);

typedef struct LineCloud {
    Actor mActor;                   /* 0x00 */
    u16 mCount;                     /* 0x30 */
    u32 mPieces;                    /* 0x34 */
    Prim* mPrim;                    /* 0x38 */
    CloudLine* mLines;              /* 0x3C  behind this struct */
    f32 mStep;                      /* 0x40  the frames that an update stands for */
    u8 mIsTimed;                    /* 0x44  mStep is asked for in every frame, not 1 */
    s32 mSize;                      /* 0x48  of mLines */
} LineCloud;
CHECK_SIZEOF(LineCloud, 0x4C);

static s32 LineCloudInit(LineCloud* self, u16 count, s32 size);
static void LineCloudUpdate(LineCloud* self);
static void LineCloudEnd(LineCloud* self);
static u8 LineCloudMakePrim(LineCloud* self);
static u8 LineCloudReset(LineCloud* self);
static u8 LineCloudFrame(LineCloud* self);
static u8 LineCloudDropPrim(LineCloud* self);
static void LineCloudDraw(LineCloud* self);
static void CloudLineReset(CloudLine* line);

void* NewLineCloud(u16 count) {
    LineCloud* self;
    s32 size;

    size = count * sizeof(CloudLine);
    self = ActorNew(6, kActorNoLowMemory, size + sizeof(LineCloud), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LineCloudUpdate, (ActorFunc)LineCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LineCloudInit(self, count, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void LineCloudFree(void* cloud) {
    ActorEnd(cloud);
}

void LineCloudPlace(void* cloud, const Matrix* matrix) {
    MatrixTurned(matrix, &((LineCloud*)cloud)->mPrim->mMatrix);
}

void LineCloudClear(void* cloud) {
    LineCloud* self = cloud;
    CloudLine* line = self->mLines;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        line->mIsOn = 0;
        line++;
    }
}

void LineCloudRun(void* cloud, u8 isTimed) {
    ((LineCloud*)cloud)->mIsTimed = isTimed;
}

void LineCloudShow(void* cloud, u8 isShown) {
    LineCloud* self = cloud;

    if (isShown) {
        self->mPrim->mFlags &= ~0x3000;
    } else {
        self->mPrim->mFlags |= 0x3000;
    }
}

u8 LineCloudAdd(void* cloud, Vec4* at, Vec4* speed, Vec4* push, s32 life, u8 r, u8 g, u8 b, u8 a) {
    LineCloud* self = cloud;
    CloudLine* line = self->mLines;
    s32 i, k;

    for (i = 0; i < self->mCount; i++) {
        if (!line->mIsOn) {
            line->mIsOn = 1;
            line->mSpeed = *speed;
            line->mPush = *push;
            line->r = r;
            line->g = g;
            line->b = b;
            line->a = a;
            line->mCount = 0;
            line->mNewest = 0;
            line->mLife = life;
            line->mAge = 0.0f;
            for (k = 0; k < kPlaces; k++) {
                line->mPlaces[k] = *at;
            }
            return 1;
        }
        line++;
    }
    return 0;
}

static s32 LineCloudInit(LineCloud* self, u16 count, s32 size) {
    self->mCount = count;
    self->mPieces = 0;
    self->mPrim = NULL;
    self->mLines = NULL;
    self->mStep = 1.0f;
    self->mIsTimed = 0;
    self->mSize = size;
    self->mLines = (CloudLine*)(self + 1);
    if (!LineCloudMakePrim(self)) {
        return -1;
    }
    LineCloudReset(self);
    return 0;
}

static void LineCloudUpdate(LineCloud* self) {
    LineCloudFrame(self);
}

static void LineCloudEnd(LineCloud* self) {
    LineCloudDropPrim(self);
}

static u8 LineCloudMakePrim(LineCloud* self) {
    PrimVertex* vertex;
    s32 used, all, i;

    used = self->mCount * kLinePoints;
    self->mPieces = (u32)(used + kPiecePoints - 1) / kPiecePoints;
    self->mPrim = PrimNew(kPrimBlended | kPrimNoCull | kPrimLines, self->mPieces, kPiecePoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mPrim->mPriority = 0;
    self->mPrim->mAlpha = BlendMode(1);
    vertex = self->mPrim->mVertices[0];
    all = self->mPieces * kPiecePoints;
    memset(self->mPrim->mPoints[0], 0, all * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, all * sizeof(Vec4));
    for (i = 0; i < used; i++) {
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
    for (; i < all; i++) {
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], all * sizeof(PrimVertex));
    self->mPrim->mFlags |= 0xE000;
    return 1;
}

static u8 LineCloudReset(LineCloud* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        CloudLineReset(&self->mLines[i]);
    }
    return 1;
}

static u8 LineCloudFrame(LineCloud* self) {
    if (self->mIsTimed) {
        self->mStep = FrameTime();
    }
    LineCloudDraw(self);
    return 1;
}

static u8 LineCloudDropPrim(LineCloud* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    return 1;
}

static void LineCloudDraw(LineCloud* self) {
    f32 root;
    u8 b;
    s32 k;
    Vec4 middle;
    s32 at;
    Vec4* point;
    PrimVertex* vertex;
    CloudLine* line;
    s32 filled, now;
    u8 r;
    f32 part;
    s32 before;
    f32 shown;
    s32 i;
    u8 g;
    s32 left;
    f32 step;

    step = self->mStep;
    root = sqrtf(step);
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    middle = lbl_7F493220;
    filled = 0;
    line = self->mLines;
    for (i = 0; i < self->mCount; i++) {
        if (line->mIsOn) {
            line->mNewest = WRAP(line->mNewest + 1, kPlaces);
            if (line->mCount < kPlaces) {
                line->mCount++;
            }
            now = line->mNewest;
            before = WRAP(now - 1, kPlaces);
            line->mPlaces[now] = line->mPlaces[before];
            line->mPlaces[now].x += line->mSpeed.x * step;
            line->mPlaces[now].y += line->mSpeed.y * step;
            line->mPlaces[now].z += line->mSpeed.z * step;
            line->mSpeed.x += line->mPush.x * root;
            line->mSpeed.y += line->mPush.y * root;
            line->mSpeed.z += line->mPush.z * root;
            for (k = 0; k < line->mCount; k++) {
                part = (f32)k / (f32)(line->mCount - 1);
                shown = 1.0f - line->mAge / (f32)(line->mLife - 1);
                at = WRAP(line->mNewest - k, kPlaces);
                if (k == 0) {
                    point->x = line->mPlaces[at].x;
                    point->y = line->mPlaces[at].y;
                    point->z = line->mPlaces[at].z;
                    point++;
                    vertex->u = 0;
                    vertex->v = 0;
                    vertex->q = 0x1000;
                    vertex->mFlags = 0xFFF;
                    vertex->r = 0;
                    vertex->g = 0;
                    vertex->b = 0;
                    vertex->a = 0;
                    vertex++;
                    filled++;
                }
                point->x = line->mPlaces[at].x;
                point->y = line->mPlaces[at].y;
                point->z = line->mPlaces[at].z;
                r = line->r;
                g = line->g;
                b = line->b;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                point++;
                vertex->u = 0;
                vertex->v = 0;
                vertex->q = 0x1000;
                vertex->mFlags = 0xFFF;
                vertex->r = r + (s32)(part * ((s32)((u32)r >> 1) - r));
                vertex->g = g + (s32)(part * ((s32)((u32)g >> 1) - g));
                vertex->b = b + (s32)(part * ((s32)((u32)b >> 1) - b));
                vertex->a = line->a * (s32)((-255.0f * part + 255.0f) * shown) / 255;
                vertex++;
                filled++;
                if (k == line->mCount - 1) {
                    point->x = line->mPlaces[at].x;
                    point->y = line->mPlaces[at].y;
                    point->z = line->mPlaces[at].z;
                    point++;
                    vertex->u = 0;
                    vertex->v = 0;
                    vertex->q = 0x1000;
                    vertex->mFlags = 0xFFF;
                    vertex->r = 0;
                    vertex->g = 0;
                    vertex->b = 0;
                    vertex->a = 0;
                    vertex++;
                    filled++;
                }
            }
            if (line->mAge >= (f32)(line->mLife - 1)) {
                line->mIsOn = 0;
            }
            line->mAge += step;
        }
        line++;
    }
    left = self->mPieces * kPiecePoints - filled;
    middle.x /= (f32)filled;
    middle.y /= (f32)filled;
    middle.z /= (f32)filled;
    for (i = 0; i < left; i++) {
        *point = middle;
        point++;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
}

static void CloudLineReset(CloudLine* line) {
    s32 i;

    line->mIsOn = 0;
    line->mSpeed = lbl_7F493220;
    line->mPush = lbl_7F493220;
    line->r = 255;
    line->g = 255;
    line->b = 255;
    line->a = 255;
    line->mCount = 0;
    line->mNewest = 0;
    line->mLife = 0;
    line->mAge = 0.0f;
    for (i = 0; i < kPlaces; i++) {
        line->mPlaces[i] = lbl_7F493220;
    }
}
