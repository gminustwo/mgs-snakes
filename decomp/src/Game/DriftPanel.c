#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/ScenePanel.h"

typedef struct DriftPanel {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Prim* mPrim;                    /* 0x70 */
    u8 x74_[0x20];
    Matrix mStart;                  /* 0x94  not used again */
    Texture* mTexture;              /* 0xD4 */
    s32 mWidth;                     /* 0xD8 */
    s32 mHeight;                    /* 0xDC */
    s32 mRepeat;                    /* 0xE0 */
    u8 r, g, b, a;                  /* 0xE4 */
    f32 mUMin, mUMax;               /* 0xE8  its speed is chosen between these, in pictures a frame */
    f32 mVMin, mVMax;               /* 0xF0 */
    s32 mFrames;                    /* 0xF8  until the next choice */
    s32 mFrame;                     /* 0xFC */
    f32 mU, mV;                     /* 0x100 */
    f32 mUSpeed, mVSpeed;           /* 0x108 */
    f32 mUGoal, mVGoal;             /* 0x110 */
} DriftPanel;
CHECK_SIZEOF(DriftPanel, 0x118);

/* The matrix alone, for the next frame. */
static s32 DriftPanelMessage(void* p, s32 message, s32 value) {
    DriftPanel* self = p;

    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void DriftPanelDraw(DriftPanel* self) {
    Vec4 side, up, at;
    PrimVertex* vertices;
    Vec4* points;
    s32 i;

    at.x = 0.0f;
    at.y = 0.0f;
    at.z = self->mWidth;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &side);
    at.x = self->mHeight;
    at.y = 0.0f;
    at.z = 0.0f;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &up);
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mFlags &= ~0x3000;
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (i = 0; i < 1; i++) {
        points[0].x = self->mMatrix.mRow[3].x;
        points[0].y = self->mMatrix.mRow[3].y;
        points[0].z = self->mMatrix.mRow[3].z;
        points[0].w = 1.0f;
        vertices[0].r = self->r;
        vertices[0].g = self->g;
        vertices[0].b = self->b;
        vertices[0].a = self->a;
        vertices[0].u = 4096.0f * self->mU;
        vertices[0].v = 4096.0f * self->mV;
        vertices[0].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        points[1].x = self->mMatrix.mRow[3].x + up.x;
        points[1].y = self->mMatrix.mRow[3].y + up.y;
        points[1].z = self->mMatrix.mRow[3].z + up.z;
        points[1].w = 1.0f;
        vertices[1].r = self->r;
        vertices[1].g = self->g;
        vertices[1].b = self->b;
        vertices[1].a = self->a;
        vertices[1].u = 4096.0f * (self->mRepeat + self->mU);
        vertices[1].v = 4096.0f * self->mV;
        vertices[1].q = 0x1000;
        vertices[1].mFlags = 0x8FFF;
        points[2].x = self->mMatrix.mRow[3].x + side.x;
        points[2].y = self->mMatrix.mRow[3].y + side.y;
        points[2].z = self->mMatrix.mRow[3].z + side.z;
        points[2].w = 1.0f;
        vertices[2].r = self->r;
        vertices[2].g = self->g;
        vertices[2].b = self->b;
        vertices[2].a = self->a;
        vertices[2].u = 4096.0f * self->mU;
        vertices[2].v = 4096.0f * (self->mRepeat + self->mV);
        vertices[2].q = 0x1000;
        vertices[2].mFlags = 0xFFF;
        points[3].x = side.x + (self->mMatrix.mRow[3].x + up.x);
        points[3].y = side.y + (self->mMatrix.mRow[3].y + up.y);
        points[3].z = side.z + (self->mMatrix.mRow[3].z + up.z);
        points[3].w = 1.0f;
        vertices[3].r = self->r;
        vertices[3].g = self->g;
        vertices[3].b = self->b;
        vertices[3].a = self->a;
        vertices[3].u = 4096.0f * (self->mRepeat + self->mU);
        vertices[3].v = 4096.0f * (self->mRepeat + self->mV);
        vertices[3].q = 0x1000;
        vertices[3].mFlags = 0xFFF;
    }
}

/* One step, with the result kept within a picture. */
static void DriftPanelStep(f32* at, f32* speed, f32 goal) {
    if (*speed != goal) {
        if (0.0f == goal) {
            goal = 0.001f;
        }
        *speed = goal;
    }
    *at += *speed;
    if (*at > 1.0f) {
        *at -= 1.0f;
    } else if (*at < 0.0f) {
        *at += 1.0f;
    }
}

static void DriftPanelUpdate(DriftPanel* self) {
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mFlags &= ~0x3000;
    self->mFrame++;
    if (self->mFrame >= self->mFrames) {
        self->mFrame = 0;
        self->mUGoal = self->mUMin + (self->mUMax - self->mUMin) * Random01();
        self->mVGoal = self->mVMin + (self->mVMax - self->mVMin) * Random01();
    }
    DriftPanelStep(&self->mU, &self->mUSpeed, self->mUGoal);
    DriftPanelStep(&self->mV, &self->mVSpeed, self->mVGoal);
    DriftPanelDraw(self);
}

static void DriftPanelEnd(DriftPanel* self) {
    PrimDelete(self->mPrim);
}

static s32 DriftPanelInit(DriftPanel* self) {
    Vec4 side, up, at;
    Prim* prim;
    s32 i, k;

    self->mU = 0.0f;
    self->mV = 0.0f;
    self->mUSpeed = 0.0f;
    self->mVSpeed = 0.0f;
    self->mUGoal = self->mUMin + (self->mUMax - self->mUMin) * Random01();
    self->mVGoal = self->mVMin + (self->mVMax - self->mVMin) * Random01();
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = self->mWidth;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &side);
    at.x = self->mHeight;
    at.y = 0.0f;
    at.z = 0.0f;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &up);
    self->mTexture = TextureFind(0x705476);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, self->mTexture);
    prim->mAlpha = 0x44;
    for (i = 0; i < 2; i++) {
        PrimVertex* vertices;
        Vec4* points;

        prim->mFlags &= ~0x3000;
        vertices = prim->mVertices[i];
        points = prim->mPoints[i];
        for (k = 0; k < 1; k++) {
            points[0].x = self->mMatrix.mRow[3].x;
            points[0].y = self->mMatrix.mRow[3].y;
            points[0].z = self->mMatrix.mRow[3].z;
            points[0].w = 1.0f;
            vertices[0].r = self->r;
            vertices[0].g = self->g;
            vertices[0].b = self->b;
            vertices[0].a = self->a;
            vertices[0].u = 0;
            vertices[0].v = 0;
            vertices[0].q = 0x1000;
            vertices[0].mFlags = 0x8FFF;
            points[1].x = self->mMatrix.mRow[3].x + up.x;
            points[1].y = self->mMatrix.mRow[3].y + up.y;
            points[1].z = self->mMatrix.mRow[3].z + up.z;
            points[1].w = 1.0f;
            vertices[1].r = self->r;
            vertices[1].g = self->g;
            vertices[1].b = self->b;
            vertices[1].a = self->a;
            vertices[1].u = self->mRepeat * 0x1000;
            vertices[1].v = 0;
            vertices[1].q = 0x1000;
            vertices[1].mFlags = 0x8FFF;
            points[2].x = self->mMatrix.mRow[3].x + side.x;
            points[2].y = self->mMatrix.mRow[3].y + side.y;
            points[2].z = self->mMatrix.mRow[3].z + side.z;
            points[2].w = 1.0f;
            vertices[2].r = self->r;
            vertices[2].g = self->g;
            vertices[2].b = self->b;
            vertices[2].a = self->a;
            vertices[2].u = 0;
            vertices[2].v = self->mRepeat * 0x1000;
            vertices[2].q = 0x1000;
            vertices[2].mFlags = 0xFFF;
            points[3].x = side.x + (self->mMatrix.mRow[3].x + up.x);
            points[3].y = side.y + (self->mMatrix.mRow[3].y + up.y);
            points[3].z = side.z + (self->mMatrix.mRow[3].z + up.z);
            points[3].w = 1.0f;
            vertices[3].r = self->r;
            vertices[3].g = self->g;
            vertices[3].b = self->b;
            vertices[3].a = self->a;
            vertices[3].u = self->mRepeat * 0x1000;
            vertices[3].v = self->mRepeat * 0x1000;
            vertices[3].q = 0x1000;
            vertices[3].mFlags = 0xFFF;
        }
    }
    return 0;
}

void* NewDriftPanel(const Matrix* at, const Vec4* color, s32 width, s32 height, s32 repeat, f32 uMin, f32 uMax, f32 vMin, f32 vMax, s32 frames) {
    DriftPanel* self = ActorNew(8, 0x2000, sizeof(DriftPanel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DriftPanelUpdate, (ActorFunc)DriftPanelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mStart = *at;
        self->r = (s32)color->x;
        self->g = (s32)color->y;
        self->b = (s32)color->z;
        self->a = (s32)color->w * 2;
        if (self->a >= 256) {           /* never: it is a byte */
            self->a = 255;
        }
        self->mWidth = width;
        self->mHeight = height;
        self->mRepeat = repeat;
        self->mUMin = uMin;
        self->mUMax = uMax;
        self->mVMin = vMin;
        self->mVMax = vMax;
        self->mFrames = frames;
        if (DriftPanelInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DriftPanelMessage);
    }
    return self;
}
