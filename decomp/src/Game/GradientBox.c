#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/PrimTools.h"
#include "Runtime/String.h"

/* The four sides of a box, one color at the top and another at the bottom: a shaft of light or of fog (a guess). Shown, hidden and ended
   by messages. */

typedef struct GradientBox {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34 */
    Message* mMessages;             /* 0x38 */
    s32 mIsHidden;                  /* 0x3C */
    u8 x40_[8];
    Vec4 mCorners[4];               /* 0x48  two opposite ones of one edge, then of the other */
    s16 mColumns, mRows;            /* 0x88  always 1: it could be cut into smaller ones */
    f32 mStepX, mStepZ;             /* 0x8C */
    f32 mStepX2, mStepZ2;           /* 0x94 */
    s32 mColor;                     /* 0x9C  red is the highest byte */
    s32 mColor2;                    /* 0xA0 */
    s32 mTexture;                   /* 0xA4 */
    Prim* mPrim;                    /* 0xA8 */
} GradientBox;
CHECK_SIZEOF(GradientBox, 0xAC);

enum { kBoxPoints = 16 };

static void GradientBoxMessages(GradientBox* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            self->mPrim->mHidden &= ~0x3000;
            break;
        case 1:
            self->mIsHidden = 1;
            self->mPrim->mHidden |= 0x3000;
            break;
        case 2:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void GradientBoxUpdate(GradientBox* self) {
    GradientBoxMessages(self);
    if (self->mIsHidden == 0) {
        PrimUseTexture(self->mPrim, gTextureSet);
        self->mPrim->mBuffer ^= 1;
    }
}

static void GradientBoxEnd(GradientBox* self) {
    self->mPrim = PrimEnd(self->mPrim);
}

static f32 sU[4] = {0.0f, 1.0f, 0.0f, 1.0f};
static f32 sV[4] = {0.33f, 0.33f, 0.66f, 0.66f};

#define POINT(from, fromY, fromZ)   \
    point->x = (from)->x;           \
    point->y = (fromY)->y;          \
    point->z = (fromZ)->z;          \
    point->w = 1.0f;                \
    point++

/* Four strips of four points. */
static void GradientBoxMakeSides(GradientBox* self, Texture* texture, Vec4* a, Vec4* b, Vec4* c, Vec4* d, Vec4* point, PrimVertex* vertex) {
    u8 r2;
    s32 i;
    u8 r, alpha;
    s32 color, color2;
    u8 alpha2, g, g2, b1, b2;

    POINT(a, a, a);
    POINT(b, a, a);
    POINT(c, c, c);
    POINT(d, c, c);
    POINT(a, a, b);
    POINT(b, a, b);
    POINT(c, c, d);
    POINT(d, c, d);
    POINT(a, a, a);
    POINT(a, a, b);
    POINT(c, c, c);
    POINT(c, c, d);
    POINT(b, a, a);
    POINT(b, a, b);
    POINT(d, c, c);
    POINT(d, c, d);
    color = self->mColor;
    color2 = self->mColor2;
    r = (color & 0xFF000000) >> 24;
    g = (color & 0xFF0000) >> 16;
    b1 = (color & 0xFF00) >> 8;
    alpha = color & 0xFF;
    r2 = (color2 & 0xFF000000) >> 24;
    g2 = (color2 & 0xFF0000) >> 16;
    b2 = (color2 & 0xFF00) >> 8;
    alpha2 = color2 & 0xFF;
    for (i = 0; i < kBoxPoints; i++) {
        vertex->u = 4096.0f * sU[i % 4];
        vertex->v = 4096.0f * sV[i % 4];
        vertex->q = 0x1000;
        if (i % 4 < 2) {
            vertex->mFlags = 0x8FFF;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b1;
            vertex->a = alpha;
        } else {
            vertex->mFlags = 0xFFF;
            vertex->r = r2;
            vertex->g = g2;
            vertex->b = b2;
            vertex->a = alpha2;
        }
        vertex++;
    }
}

static s32 GradientBoxMakePrim(GradientBox* self, Prim* prim, Texture* texture, u64 alpha, s32 color, s32 priority) {
    Vec4 a, b, c, d;
    s32 row, column;
    Vec4* points;
    Vec4* points1;
    PrimVertex* vertices;
    PrimVertex* vertices1;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    points = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    a = self->mCorners[0];
    c = self->mCorners[2];
    for (row = 0; row < self->mRows; row++) {
        a.x = self->mCorners[0].x;
        a.y = self->mCorners[0].y;
        b.y = self->mCorners[1].y;
        b.z = a.z + self->mStepZ;
        c.x = self->mCorners[2].x;
        c.y = self->mCorners[2].y;
        d.y = self->mCorners[3].y;
        d.z = c.z + self->mStepZ2;
        for (column = 0; column < self->mColumns; column++) {
            b.x = a.x + self->mStepX;
            d.x = c.x + self->mStepX2;
            GradientBoxMakeSides(self, texture, &a, &b, &c, &d, points, vertices);
            a.x = b.x;
            c.x = d.x;
            memcpy(points1, points, kBoxPoints * sizeof(Vec4));
            memcpy(vertices1, vertices, kBoxPoints * sizeof(PrimVertex));
            points += kBoxPoints;
            points1 += kBoxPoints;
            vertices += kBoxPoints;
            vertices1 += kBoxPoints;
        }
        a.z = b.z;
        c.z = d.z;
    }
    return 1;
}

#define CLEAR(v) (v).x = 0.0f; (v).y = 0.0f; (v).z = 0.0f; (v).w = 1.0f

static s32 GradientBoxInit(GradientBox* self, s32 name, s32 script) {
    char* at;

    self->mName = name;
    self->mScript = script;
    self->mIsHidden = 0;
    at = ScriptFind('p');
    if (at != NULL) {
        if (ScriptVector(at, &self->mCorners[0])) {
            CLEAR(self->mCorners[0]);
        }
        if (ScriptVector(at, &self->mCorners[1])) {
            CLEAR(self->mCorners[1]);
        }
        if (ScriptVector(at, &self->mCorners[2])) {
            CLEAR(self->mCorners[2]);
        }
        if (ScriptVector(at, &self->mCorners[3])) {
            CLEAR(self->mCorners[3]);
        }
    } else {
        CLEAR(self->mCorners[0]);
        CLEAR(self->mCorners[1]);
        CLEAR(self->mCorners[2]);
        CLEAR(self->mCorners[3]);
    }
    self->mColumns = 1;
    self->mRows = 1;
    self->mStepX = (self->mCorners[1].x - self->mCorners[0].x) / self->mColumns;
    self->mStepZ = (self->mCorners[1].z - self->mCorners[0].z) / self->mColumns;
    self->mStepX2 = (self->mCorners[3].x - self->mCorners[2].x) / self->mColumns;
    self->mStepZ2 = (self->mCorners[3].z - self->mCorners[2].z) / self->mColumns;
    self->mColor = ScriptNumber('c', 0x34323030);
    self->mColor2 = ScriptNumber('d', 0x34323030);
    self->mTexture = ScriptNumber('t', 0xA76C93);
    self->mPrim = PrimNew(0x400B0002, self->mColumns * self->mRows, kBoxPoints, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    GradientBoxMakePrim(self, self->mPrim, TextureFind(self->mTexture), 0x48, self->mColor, 10000);
    PrimMakeBox(self->mPrim);
    return 0;
}

void* NewGradientBox(s32 name, s32 script) {
    GradientBox* self = ActorNew(9, kActorNoLowMemory, sizeof(GradientBox), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GradientBoxUpdate, (ActorFunc)GradientBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GradientBoxInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
