#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Game/SceneLaser.h"
#include "Runtime/String.h"

/* A thing of the cutscenes: a line along a matrix's z whose texture runs, and a dot where it begins. The scene moves, shows and hides it. */

typedef struct SceneLaser {
    Actor mActor;                   /* 0x00 */
    Prim* mLine;                    /* 0x30 */
    Prim* mDot;                     /* 0x34 */
    Texture* mTexture;              /* 0x38 */
    s32 mIsHidden;                  /* 0x3C */
    f32 mShift;                     /* 0x40  of the line's texture, 0 to 1 */
    u8 x44_[4];
    s32 mShiftSpeed;                /* 0x48  1 or 2: 256ths a frame */
    Matrix mMatrix;                 /* 0x4C */
    u32 mColor;                     /* 0x8C */
    s32 mLength;                    /* 0x90 */
    s32 x94_;                       /* 0x94 */
    s32 mDotSize;                   /* 0x98 */
} SceneLaser;
CHECK_SIZEOF(SceneLaser, 0x9C);

static void SceneLaserUpdate(SceneLaser* self) {
    Vec4 forward = {0.0f, 0.0f, 1.0f, 0.0f};
    Matrix matrix;
    Vec4 way;
    Vec4 from;

    if (!self->mIsHidden) {
        Vec4* points;
        PrimVertex* vertices;
        PrimSprite* sprite;

        matrix = self->mMatrix;
        from = self->mMatrix.mRow[3];
        if ((f32)self->mLength == 0.0f) {
            self->mLine->mFlags |= 0x3000;
            return;
        }
        points = self->mLine->mPoints[self->mLine->mBuffer];
        points[0].x = matrix.mRow[3].x;
        points[0].y = matrix.mRow[3].y;
        points[0].z = matrix.mRow[3].z;
        points[0].w = 1.0f;
        MatrixApply(&matrix, &forward, &way);
        VecNormalize(&way, &way);
        points[1].x = way.x * self->mLength + from.x;
        points[1].y = way.y * self->mLength + from.y;
        points[1].z = way.z * self->mLength + from.z;
        points[1].w = 1.0f;
        vertices = self->mLine->mVertices[self->mLine->mBuffer];
        vertices[0].v = vertices[1].v = (s32)(4096.0f * self->mShift);
        self->mShift += self->mShiftSpeed * (1.0f / 256.0f);
        if (self->mShift >= 1.0f) {
            self->mShift = 0.0f;
            self->mShiftSpeed = rand() % 2 + 1;
        }
        sprite = self->mDot->mVertices[self->mDot->mBuffer];
        points = self->mDot->mPoints[self->mDot->mBuffer];
        *points = from;
        sprite->mWidth = sprite->mHeight = self->mDotSize;
    }
}

static void SceneLaserEnd(SceneLaser* self) {
    PrimDelete(self->mLine);
    PrimDelete(self->mDot);
}

static void VerticesCopy(void* to, const void* from, s32 size, s32 count) {
    memcpy(to, from, size * count & ~0xF);
}

static s32 SceneLaserMakeDot(SceneLaser* self) {
    Texture* texture;
    Prim* prim;
    PrimSprite* sprite;

    texture = TextureFind(0x6676D0);
    prim = self->mDot = PrimNew(0xE0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite = (PrimSprite*)(gScratchpad + 0x2000);
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x1000;
    sprite->v1 = 0x1000;
    sprite->r = 0x80;
    sprite->g = 0x40;
    sprite->b = 0x40;
    sprite->a = 0x80;
    VerticesCopy(prim->mVertices[0], sprite, sizeof(PrimSprite), 1);
    VerticesCopy(prim->mVertices[1], sprite, sizeof(PrimSprite), 1);
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    self->mDot->mFlags &= ~0x1000;
    return 0;
}

static s32 SceneLaserInit(SceneLaser* self) {
    PrimVertex* vertices;
    Prim* prim;
    Texture* texture;
    s32 i;

    self->mIsHidden = 0;
    if (SceneLaserMakeDot(self) < 0) {
        return -1;
    }
    prim = self->mLine = PrimNew(0x130001, 1, 2, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0x67A570);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    vertices = (PrimVertex*)(gScratchpad + 0x2000);
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            vertices[i].u = 0;
            vertices[i].v = 0;
        } else {
            vertices[i].u = 0x1000;
            vertices[i].v = 0;
        }
        vertices[i].r = self->mColor;
        vertices[i].g = self->mColor >> 8;
        vertices[i].b = self->mColor >> 16;
        vertices[i].a = self->mColor >> 24;
        vertices[i].q = 0x1000;
        if (i == 0) {
            vertices[i].mFlags = 0x8FFF;
        } else {
            vertices[i].mFlags = 0xFFF;
        }
    }
    VerticesCopy(prim->mVertices[0], vertices, sizeof(PrimVertex), 2);
    VerticesCopy(prim->mVertices[1], vertices, sizeof(PrimVertex), 2);
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    self->mShift = 0.0f;
    self->mShiftSpeed = 1;
    return 0;
}

static s32 SceneLaserMessage(SceneLaser* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mLine->mFlags &= ~0x3000;
        self->mDot->mFlags &= ~0x3000;
        self->mIsHidden = 0;
        break;
    case 1:
        self->mLine->mFlags |= 0x3000;
        self->mDot->mFlags |= 0x3000;
        self->mIsHidden = 1;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneLaser(const Matrix* at, u32 color, s32 length, s32 r6, s32 dotSize) {
    SceneLaser* self = ActorNew(8, 0x2000, sizeof(SceneLaser), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneLaserUpdate, (ActorFunc)SceneLaserEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mColor = color;
        self->mLength = length;
        self->x94_ = r6;
        self->mDotSize = dotSize;
        if (SceneLaserInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneLaserMessage);
    }
    return self;
}
