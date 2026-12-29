#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/HitEffects.h"
#include "Game/MarkList.h"
#include "Game/Walls.h"

/* The holes that bullets leave in walls and floors: squares of 0.1 m, cut off where the wall ends. The oldest fade away. */

enum { kCorners = 4, kTextures = 32, kKept = 5 };

typedef struct BulletMarkSet {
    Prim* mPrim;                    /* 0x0  a strip for each mark */
    s16 mNext;                      /* 0x4 */
    s16 mOldest;                    /* 0x6  that is still seen */
} BulletMarkSet;
CHECK_SIZEOF(BulletMarkSet, 0x8);

typedef struct BulletMarks {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20  the messages' */
    s32 mIsOn;                      /* 0x24 */
    s16 mCount;                     /* 0x28  marks in a set */
    s16 mSetCount;                  /* 0x2A  1 */
    BulletMarkSet* mSets;           /* 0x2C */
} BulletMarks;
CHECK_SIZEOF(BulletMarks, 0x30);

static BulletMarks* sMarks;         /* 80581640 */

/* A mark's corners. Which side of it is seen depends on their order. */
static Vec4 sFloorBelow[kCorners] = {
    {50.0f, 0.0f, 50.0f, 1.0f}, {-50.0f, 0.0f, 50.0f, 1.0f}, {50.0f, 0.0f, -50.0f, 1.0f}, {-50.0f, 0.0f, -50.0f, 1.0f}
};
static Vec4 sFloorAbove[kCorners] = {
    {50.0f, 0.0f, 50.0f, 1.0f}, {50.0f, 0.0f, -50.0f, 1.0f}, {-50.0f, 0.0f, 50.0f, 1.0f}, {-50.0f, 0.0f, -50.0f, 1.0f}
};
static Vec4 sWallFront[kCorners] = {
    {50.0f, 50.0f, 0.0f, 1.0f}, {-50.0f, 50.0f, 0.0f, 1.0f}, {50.0f, -50.0f, 0.0f, 1.0f}, {-50.0f, -50.0f, 0.0f, 1.0f}
};
static Vec4 sWallBack[kCorners] = {
    {50.0f, 50.0f, 0.0f, 1.0f}, {50.0f, -50.0f, 0.0f, 1.0f}, {-50.0f, 50.0f, 0.0f, 1.0f}, {-50.0f, -50.0f, 0.0f, 1.0f}
};

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) >= (b) ? (a) : (b))

static void MarkCutOff(Vec4* low, Vec4* high, Vec4* points);

static void MarkOnFloor(ControlWall* floor, Matrix* at, Vec4* points) {
    Matrix matrix;
    Vec4 normal;
    Vec4 low;
    Vec4 high;
    f32 length, side, xx, yy, zz, ww;

    low.x = MIN(MIN(floor->x0, floor->x1), MIN(floor->x2, floor->x3));
    low.y = MIN(MIN(floor->y0, floor->y1), MIN(floor->y2, floor->y3));
    low.z = MIN(MIN(floor->z0, floor->z1), MIN(floor->z2, floor->z3));
    high.x = MAX(MAX(floor->x0, floor->x1), MAX(floor->x2, floor->x3));
    high.y = MAX(MAX(floor->y0, floor->y1), MAX(floor->y2, floor->y3));
    high.z = MAX(MAX(floor->z0, floor->z1), MAX(floor->z2, floor->z3));
    matrix = kIdentity;
    matrix.mRow[0].y = normal.x = floor->mNormalX / 32000.0f;
    matrix.mRow[1].y = normal.y = floor->mNormalY / 32000.0f;
    matrix.mRow[2].y = normal.z = floor->mNormalZ / 32000.0f;
    normal.w = 0.0f;
    xx = normal.x * normal.x;
    yy = normal.y * normal.y;
    length = sqrtf(xx + yy);
    if (length > 0.001f) {
        matrix.mRow[1].x = normal.x / length;
        matrix.mRow[0].x = -normal.y / length;
    }
    zz = normal.z * normal.z;
    ww = normal.y * normal.y;
    length = sqrtf(zz + ww);
    if (length > 0.001f) {
        matrix.mRow[1].z = normal.z / length;
        matrix.mRow[2].z = -normal.y / length;
    }
    side = PSVECDotProduct(&normal, &at->mRow[1]);
    PSVEC4Scale(&normal, &normal, side < 0.0f ? -3.0f : 3.0f);
    PSVEC4Add(&at->mRow[3], &normal, &matrix.mRow[3]);
    PSVEC4Add(&low, &normal, &low);
    PSVEC4Add(&high, &normal, &high);
    TransformSet(&matrix);
    TransformPoints(side < 0.0f ? sFloorBelow : sFloorAbove, points, kCorners);
    MarkCutOff(&low, &high, points);
}

#define CUT_OFF(point)                   \
    point.x = MAX(low->x, point.x);      \
    point.x = MIN(high->x, point.x);     \
    point.y = MAX(low->y, point.y);      \
    point.y = MIN(high->y, point.y);     \
    point.z = MAX(low->z, point.z);      \
    point.z = MIN(high->z, point.z)

static void MarkCutOff(Vec4* low, Vec4* high, Vec4* points) {
    CUT_OFF(points[0]);
    CUT_OFF(points[1]);
    CUT_OFF(points[2]);
    CUT_OFF(points[3]);
}

static void MarkOnWall(ControlWall* wall, Matrix* at, Vec4* points) {
    Matrix matrix;
    Vec4 normal;
    Vec4 low;
    Vec4 high;
    f32 side;

    normal = (Vec4){wall->z0 - wall->z1, 0.0f, -wall->x0 + wall->x1, 0.0f};
    low.x = MIN(wall->x0, wall->x1);
    low.y = MIN(wall->y0, wall->y1);
    low.z = MIN(wall->z0, wall->z1);
    high.x = MAX(wall->x0, wall->x1);
    high.y = MAX(wall->y0 + wall->mNormalX, wall->y1 + wall->mNormalZ);         /* a wall has its heights there */
    high.z = MAX(wall->z0, wall->z1);
    VecNormalize(&normal, &normal);
    matrix = kIdentity;
    matrix.mRow[0].x = normal.z;
    matrix.mRow[0].z = -normal.x;
    matrix.mRow[2].x = normal.x;
    matrix.mRow[2].z = normal.z;
    side = at->mRow[1].z * normal.z + at->mRow[1].x * normal.x;
    PSVEC4Scale(&normal, &normal, side < 0.0f ? -3.0f : 3.0f);
    PSVEC4Add(&at->mRow[3], &normal, &matrix.mRow[3]);
    PSVEC4Add(&low, &normal, &low);
    PSVEC4Add(&high, &normal, &high);
    TransformSet(&matrix);
    TransformPoints(side > 0.0f ? sWallFront : sWallBack, points, kCorners);
    MarkCutOff(&low, &high, points);
}

/* A shot hit a wall or a floor (ControlWall): the kind's HitEffect2Func. */
static void BulletMarksHit(Matrix* at, ControlWall* wall, ControlWall* floor) {
    BulletMarkSet* set = &sMarks->mSets[0];
    PrimVertex* vertices = (PrimVertex*)set->mPrim->mVertices[0] + set->mNext * kCorners;
    Vec4* points = set->mPrim->mPoints[0] + set->mNext * kCorners;
    Lighting lighting;
    s32 shade;

    if (wall == NULL && floor == NULL || sMarks->mIsOn == 0) {
        return;
    }
    if (MarkBoxAt(&at->mRow[3]) >= 0) {
        return;
    }
    LightsAtStill(&at->mRow[3], &lighting, NULL);
    shade = (s32)MAX(lighting.mColors[0].z, MAX(lighting.mColors[0].x, lighting.mColors[0].y));
    vertices[3].r = vertices[2].r = vertices[1].r = vertices[0].r =
    vertices[3].b = vertices[2].b = vertices[1].b = vertices[0].b =
    vertices[3].g = vertices[2].g = vertices[1].g = vertices[0].g = shade;
    vertices[3].a = vertices[2].a = vertices[1].a = vertices[0].a = 0x40;
    if (wall != NULL) {
        MarkOnWall(wall, at, points);
    } else {
        MarkOnFloor(floor, at, points);
    }
    if (set->mOldest == (set->mNext = (set->mNext + 1) % sMarks->mCount)) {
        set->mOldest = set->mNext;
    }
}

static void BulletMarksEnd(BulletMarks* self) {
    s32 i = self->mSetCount;

    while (--i >= 0) {
        if (self->mSets[i].mPrim != NULL) {
            PrimDelete(self->mSets[i].mPrim);
        }
    }
    GV_FreeMemory(self->mSets);
    MarkRemove(self);
}

static void BulletMarksReadMessages(BulletMarks* self) {
    Message* message;
    s32 i;

    /* i counts the sets as well: only the first message is read */
    for (i = MessagesFor(self->mName, &message); i > 0; i--, message++) {
        switch (self->mIsOn = message->mWords[0]) {
        case 2:
            break;
        case 0:
            i = self->mSetCount;
            while (--i >= 0) {
                if (self->mSets[i].mPrim != NULL) {
                    self->mSets[i].mPrim->mFlags |= kPrimHidden | kPrimHidden << 1;
                }
            }
            break;
        case 1:
            i = self->mSetCount;
            while (--i >= 0) {
                if (self->mSets[i].mPrim != NULL) {
                    self->mSets[i].mPrim->mFlags &= ~(kPrimHidden | kPrimHidden << 1);
                }
            }
            break;
        }
    }
}

/* Those in one of the boxes of Game/MarkList.c go. */
static void BulletMarksClear(BulletMarks* self) {
    s32 i, k;
    Vec4* points;
    PrimVertex* vertices;

    i = self->mSetCount;
    while (--i >= 0) {
        if (self->mSets[i].mPrim != NULL) {
            points = self->mSets[i].mPrim->mPoints[0];
            vertices = self->mSets[i].mPrim->mVertices[0];
            for (k = 0; k < self->mCount; k++) {
                if (MarkBoxAt(&points[k * kCorners]) >= 0) {
                    vertices[k * kCorners + 0].a = vertices[k * kCorners + 1].a = vertices[k * kCorners + 2].a = vertices[k * kCorners + 3].a = 0;
                }
            }
        }
    }
}

static void BulletMarksUpdate(BulletMarks* self) {
    PrimVertex* vertices;
    s32 left, k, i, used;
    BulletMarkSet* set;

    BulletMarksReadMessages(self);
    i = self->mSetCount;
    set = self->mSets;
    while (--i >= 0) {
        used = set->mOldest - set->mNext;
        left = kKept - (used > 0 ? used : self->mCount + used);
        k = set->mOldest;
        while (--left >= 0) {
            vertices = (PrimVertex*)set->mPrim->mVertices[0] + k * kCorners;
            if (vertices[0].a < 2) {
                vertices[3].a = vertices[2].a = vertices[1].a = vertices[0].a = 0;
                set->mOldest++;
                set->mOldest %= self->mCount;
            } else {
                vertices[3].a = vertices[2].a = vertices[1].a = vertices[0].a = vertices[0].a - 2;
            }
            k = (k + 1) % self->mCount;
        }
        set++;
    }
}

static void BulletMarksMakePrim(Prim* prim, Texture* texture, s32 count);

static s32 BulletMarksInit(BulletMarks* self, s32 name) {
    Texture* textures[kTextures];
    Texture* texture;
    s32 i = 1;
    BulletMarkSet* set;

    textures[0] = TextureFind(NameHash("dankon2_alp"));     /* a hole made by a bullet */
    MarkAdd(BulletMarksClear, self);
    self->mName = name;
    self->mCount = ScriptFind('u') != NULL ? ScriptNextNumber() : 10;
    self->mSets = GV_AllocMemory((self->mSetCount = self->mIsOn = 1) * sizeof(BulletMarkSet));
    set = self->mSets;
    while (--i >= 0) {
        if ((set->mPrim = PrimNew(0x20B0203, self->mCount, kCorners, 0)) == NULL) {
            return -1;
        }
        set->mPrim->mGroups = 0x7FFFFFFF;
        texture = textures[i];
        PrimSetTexture(set->mPrim, texture);
        BulletMarksMakePrim(set->mPrim, texture, self->mCount);
        set->mPrim->mAlpha = 0x44;
        set->mPrim->mPriority = 0;
        set->mNext = set->mOldest = 0;
        set++;
    }
    sMarks = self;
    return 0;
}

static void BulletMarksMakePrim(Prim* prim, Texture* texture, s32 count) {
    PrimVertex* vertices = prim->mVertices[0];
    Vec4* points = prim->mPoints[0];

    while (--count >= 0) {
        vertices[0].u = vertices[2].u = 0;
        vertices[1].u = vertices[3].u = 0x1000;
        vertices[0].v = vertices[1].v = 0;
        vertices[2].v = vertices[3].v = 0x1000;
        vertices[0].q = vertices[1].q = vertices[2].q = vertices[3].q = 0x1000;
        vertices[0].mFlags = vertices[1].mFlags = 0x8FFF;
        vertices[2].mFlags = 0;
        vertices[3].mFlags = 0x20;
        vertices[0].a = vertices[1].a = vertices[2].a = vertices[3].a = 0;
        vertices += kCorners;
        points[0] = lbl_7F493220;
        points[1] = lbl_7F493220;
        points[2] = lbl_7F493220;
        points[3] = lbl_7F493220;
        points += kCorners;
    }
}

void* NewBulletMarks(s32 name) {
    BulletMarks* self = ActorNew(6, 0x2000, sizeof(BulletMarks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BulletMarksUpdate, (ActorFunc)BulletMarksEnd);
        if (BulletMarksInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* A script says for which kind of wall or floor. */
void BulletMarksCommand(void) {
    HitEffect2Add(BulletMarksHit, ScriptNumber('n', 32));
}
