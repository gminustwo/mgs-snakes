#include "Game/MarkedWall.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

/* The marks on a MarkedWall: squares of 0.6 m, cut off at the wall's edges, that come and fade one by one. */

enum { kMarks = 16, kCorners = 4 };
enum { kMarkComes = 0, kMarkStays = 1, kMarkGoes = 2 };     /* nothing sets the middle one */
enum { kMarkAlpha = 0x50, kMarkTurns = 4 };
#define kSize 600.0f
#define kHalf 300.0f

typedef struct WallMarks {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    MarkedWall* mWall;              /* 0x034 */
    Texture* mTexture;              /* 0x038 */
    s32 mTime;                      /* 0x03C  goes on with every message; a new mark each time it can be divided by 60 */
    s32 mNewest;                    /* 0x040 */
    s32 mSeen;                      /* 0x044  a bit for each mark */
    s32 mStates[kMarks];            /* 0x048 */
    f32 mAlphas[kMarks];            /* 0x088 */
    s32 mTimes[kMarks];             /* 0x0C8 */
    s32 mFrame;                     /* 0x108 */
} WallMarks;
CHECK_SIZEOF(WallMarks, 0x10C);

/* What is left of a mark: 0 to 1 */
typedef struct MarkCut {
    f32 mLeft, mRight, mTop, mBottom;
} MarkCut;

static void MarkCutOff(WallMarks* self, PrimVertex* vertices, Texture* texture, MarkCut* cut) {
    MarkedWall* wall = self->mWall;
    Matrix matrix;
    Vec4 at;
    Vec4 point;
    Angles angles;
    f32 yaw;
    f32 right, left, top, bottom;
    s32 turn;

    angles.x = 0;
    angles.z = 0;
    yaw = Atan2F(wall->mNormal.x, wall->mNormal.z);
    angles.y = (s32)(0.5f + 2048.0f * yaw / 3.1415937f) & 0xFFF;
    point = lbl_7F493220;
    TransformMake(&point, &angles);
    TransformGet2(&matrix);
    MatrixInvert(&matrix, &matrix);
    TransformSet(&matrix);
    PSVEC4Subtract(&wall->mHit, &wall->mPlace, &point);
    TransformPoints(&point, &at, 1);
    PSVEC4Add(&at, &wall->mPlace, &at);
    at.w = 1.0f;
    if (wall->mPlace.x + wall->mWidth - at.x < kHalf) {
        right = (kHalf + (wall->mPlace.x + wall->mWidth - at.x)) / kSize;
    } else {
        right = 1.0f;
    }
    if (at.x - (wall->mPlace.x - wall->mWidth) < kHalf) {
        left = (kHalf - (at.x - (wall->mPlace.x - wall->mWidth))) / kSize;
    } else {
        left = 0.0f;
    }
    if (wall->mPlace.y + wall->mHeight - at.y < kHalf) {
        top = (kHalf - (wall->mPlace.y + wall->mHeight - at.y)) / kSize;
    } else {
        top = 0.0f;
    }
    if (at.y - (wall->mPlace.y - wall->mHeight) < kHalf) {
        bottom = (kHalf + (at.y - (wall->mPlace.y - wall->mHeight))) / kSize;
    } else {
        bottom = 1.0f;
    }
    switch ((s16)((u32)(rand() * kMarkTurns) / 0x8000)) {
    case 0:
        turn = 0;
        break;
    case 1:
        turn = 0x400;
        break;
    case 2:
        turn = 0x800;
        break;
    case 3:
        turn = 0xC00;
        break;
    default:
        turn = 0;
        break;
    }
    angles.x = 0;
    angles.y = turn & 0xFFF;
    angles.z = 0;

    point.x = left - 0.5f;
    point.y = 0.0f;
    point.z = top - 0.5f;
    point.w = 1.0f;
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&point, &point, 1);
    point.x += 0.5f;
    point.z += 0.5f;
    vertices[0].u = 4096.0f * point.x;
    vertices[0].v = 4096.0f * point.z;

    point.x = right - 0.5f;
    point.y = 0.0f;
    point.z = top - 0.5f;
    point.w = 1.0f;
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&point, &point, 1);
    point.x += 0.5f;
    point.z += 0.5f;
    vertices[1].u = 4096.0f * point.x;
    vertices[1].v = 4096.0f * point.z;

    point.x = left - 0.5f;
    point.y = 0.0f;
    point.z = bottom - 0.5f;
    point.w = 1.0f;
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&point, &point, 1);
    point.x += 0.5f;
    point.z += 0.5f;
    vertices[2].u = 4096.0f * point.x;
    vertices[2].v = 4096.0f * point.z;

    point.x = right - 0.5f;
    point.y = 0.0f;
    point.z = bottom - 0.5f;
    point.w = 1.0f;
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&point, &point, 1);
    point.x += 0.5f;
    point.z += 0.5f;
    vertices[3].u = 4096.0f * point.x;
    vertices[3].v = 4096.0f * point.z;

    cut->mLeft = left;
    cut->mRight = right;
    cut->mTop = top;
    cut->mBottom = bottom;
}

/* The newest one, where the wall was hit. */
static void WallMarksPlace(WallMarks* self) {
    MarkCut cut;
    PrimVertex* vertices;
    Vec4* points;
    s32 i, buffer;

    self->mStates[self->mNewest] = kMarkComes;
    buffer = self->mPrim->mBuffer;
    points = &self->mPrim->mPoints[buffer][self->mNewest * kCorners];
    vertices = &((PrimVertex*)self->mPrim->mVertices[buffer])[self->mNewest * kCorners];
    MarkCutOff(self, vertices, self->mTexture, &cut);
    for (i = 0; i < kCorners; i++) {
        vertices[i].a = 0;
    }
    points[0].x = self->mWall->mHit.x - (kSize * (1.0f - cut.mLeft) - kHalf) * self->mWall->mNormal.z;
    points[0].y = self->mWall->mHit.y + (kSize * (1.0f - cut.mTop) - kHalf);
    points[0].z = self->mWall->mHit.z + (kSize * (1.0f - cut.mLeft) - kHalf) * self->mWall->mNormal.x;
    points[0].w = 1.0f;
    points[1].x = self->mWall->mHit.x + (kSize * cut.mRight - kHalf) * self->mWall->mNormal.z;
    points[1].y = self->mWall->mHit.y + (kSize * (1.0f - cut.mTop) - kHalf);
    points[1].z = self->mWall->mHit.z - (kSize * cut.mRight - kHalf) * self->mWall->mNormal.x;
    points[1].w = 1.0f;
    points[2].x = self->mWall->mHit.x - (kSize * (1.0f - cut.mLeft) - kHalf) * self->mWall->mNormal.z;
    points[2].y = self->mWall->mHit.y - (kSize * cut.mBottom - kHalf);
    points[2].z = self->mWall->mHit.z + (kSize * (1.0f - cut.mLeft) - kHalf) * self->mWall->mNormal.x;
    points[2].w = 1.0f;
    points[3].x = self->mWall->mHit.x + (kSize * cut.mRight - kHalf) * self->mWall->mNormal.z;
    points[3].y = self->mWall->mHit.y - (kSize * cut.mBottom - kHalf);
    points[3].z = self->mWall->mHit.z - (kSize * cut.mRight - kHalf) * self->mWall->mNormal.x;
    points[3].w = 1.0f;
    memcpy(&self->mPrim->mPoints[1 - buffer][self->mNewest * kCorners], &self->mPrim->mPoints[buffer][self->mNewest * kCorners],
           kCorners * sizeof(Vec4));
    memcpy(&((PrimVertex*)self->mPrim->mVertices[1 - buffer])[self->mNewest * kCorners],
           &((PrimVertex*)self->mPrim->mVertices[buffer])[self->mNewest * kCorners], kCorners * sizeof(PrimVertex));
}

static void WallMarksUpdate(WallMarks* self) {
    s32 i, k;
    PrimVertex* vertices;
    PrimVertex* others;
    s32 alpha = 0;

    self->mPrim->mBuffer ^= 1;
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    others = self->mPrim->mVertices[1 - self->mPrim->mBuffer];
    for (i = 0; i < kMarks; i++) {
        if (self->mSeen & 1 << i) {
            if (self->mStates[i] == kMarkComes) {
                for (k = 0; k < kCorners; k++) {
                    if (k == 0) {
                        self->mAlphas[i] += 1.0f;
                    }
                    vertices[k].a = (s32)self->mAlphas[i];
                    if (vertices[3].a > kMarkAlpha) {
                        self->mStates[i] = kMarkGoes;
                        vertices[0].a = kMarkAlpha;
                        vertices[1].a = kMarkAlpha;
                        vertices[2].a = kMarkAlpha;
                        vertices[3].a = kMarkAlpha;
                        others[0].a = kMarkAlpha;
                        others[1].a = kMarkAlpha;
                        others[2].a = kMarkAlpha;
                        others[3].a = kMarkAlpha;
                    }
                }
            } else if (self->mStates[i] == kMarkStays) {
                if (self->mFrame % kMarks == i) {
                    for (k = 0; k < kCorners; k++) {
                        if (k == 0) {
                            self->mAlphas[i] -= 0.5f;
                            alpha = (s32)self->mAlphas[i];
                            if (alpha < 0) {
                                alpha = 0;
                            }
                            self->mTimes[i]++;
                        }
                        vertices[k].a = alpha;
                        if (k == 3 && self->mTimes[i] >= 30) {
                            self->mStates[i] = kMarkGoes;
                            self->mTimes[i] = 0;
                        }
                    }
                }
            } else if (self->mStates[i] == kMarkGoes) {
                if (self->mFrame % kMarks == i) {
                    for (k = 0; k < kCorners; k++) {
                        if (k == 0) {
                            self->mAlphas[i] -= 1.7f;
                            alpha = (s32)self->mAlphas[i];
                            if (alpha < 0) {
                                alpha = 0;
                            }
                        }
                        vertices[k].a = alpha;
                        if (vertices[3].a == 0) {
                            self->mStates[i] = kMarkComes;
                            vertices[0].a = 0;
                            vertices[1].a = 0;
                            vertices[2].a = 0;
                            vertices[3].a = 0;
                            others[0].a = 0;
                            others[1].a = 0;
                            others[2].a = 0;
                            others[3].a = 0;
                            self->mSeen &= ~(1 << i);
                            break;
                        }
                    }
                } else {
                    for (k = 0; k < kCorners; k++) {
                        vertices[k].a = others[k].a;
                    }
                }
            }
        }
        vertices += kCorners;
        others += kCorners;
    }
    if (self->mTime % 60 == 0) {
        self->mTime++;
        self->mNewest++;
        if (self->mNewest >= kMarks) {
            self->mNewest = 0;
        }
        self->mSeen |= 1 << self->mNewest;
        WallMarksPlace(self);
    }
    if (self->mSeen == 0) {
        ActorEnd(self);
    }
    self->mFrame++;
}

static void WallMarksEnd(WallMarks* self) {
    self->mWall->mFlags &= ~kWallHasMarks;
    PrimDelete(self->mPrim);
}

static void WallMarksMakePrim(WallMarks* self) {
    s32 i, k;
    PrimVertex* vertices = self->mPrim->mVertices[0];

    for (i = 0; i < kMarks; i++) {
        vertices[0].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        vertices[1].q = 0x1000;
        vertices[1].mFlags = 0x8FFF;
        vertices[2].q = 0x1000;
        vertices[2].mFlags = 0xFFF;
        vertices[3].q = 0x1000;
        vertices[3].mFlags = 0xFFF;
        for (k = 0; k < kCorners; k++) {
            vertices[k].r = 0x80;
            vertices[k].g = 0x80;
            vertices[k].b = 0x80;
            vertices[k].a = 0;
        }
        vertices += kCorners;
    }
}

static s32 WallMarksMessage(WallMarks* self, s32 message, s32 value) {
    ActorDefaultMessage(self, message, value);
    switch (message) {
    case 2:
        self->mTime++;
        break;
    }
    return 0;
}

static s32 WallMarksInit(WallMarks* self) {
    Texture* texture;

    ActorSetMessage(self, (ActorMessageFunc)WallMarksMessage);
    self->mTime = 1;
    self->mNewest = 0;
    self->mSeen |= 1;
    texture = TextureFind(0x3C8FA);
    self->mTexture = texture;
    if (self->mTexture == NULL) {
        return -1;
    }
    self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, 1, kMarks * kCorners, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    PrimSetTexture(self->mPrim, texture);
    self->mPrim->mAlpha = 0x44;
    WallMarksMakePrim(self);
    WallMarksPlace(self);
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kMarks * kCorners * sizeof(PrimVertex));
    return 0;
}

void* NewWallMarks(MarkedWall* wall) {
    WallMarks* self = ActorNew(6, 0x2000, sizeof(WallMarks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WallMarksUpdate, (ActorFunc)WallMarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mWall = wall;
        if (WallMarksInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

f32 fn_7F2F0218(const Vec* v) {
    return SqrtAbs(v->x * v->x + v->y * v->y + v->z * v->z);
}
