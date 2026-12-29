#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/ScreenPanel.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"

/* A television's screen in a scene: its picture, a little before it noise, and before that a band that runs over it. The noise is
 * the game's own code, taken for a picture of 512 x 448 in grays, every frame from somewhere else. */

typedef struct ScreenPanel {
    Actor mActor;                   /* 0x000 */
    Matrix mMatrix;                 /* 0x030 */
    Prim* mBand;                    /* 0x070 */
    Prim* mNoise;                   /* 0x074 */
    Prim* mPicture;                 /* 0x078 */
    Texture* mBandTexture;          /* 0x07C */
    TPLFile mTpl;                   /* 0x080  a texture file made here, for the noise */
    TPLEntry mEntry;                /* 0x08C */
    TPLImage mImage;                /* 0x094 */
    TPLPalette mPalette;            /* 0x0B8 */
    u8 xc4_[0x1C];
    u16 mGrays[256];                /* 0x0E0 */
    u32* mNoiseData;                /* 0x2E0 */
    Texture* mTexture;              /* 0x2E4 */
    s32 mWidth, mHeight;            /* 0x2E8  the width is along its z axis */
    f32 mScroll;                    /* 0x2F0  how far the band has run, 0 to 1 */
    f32 mSpeed;                     /* 0x2F4 */
    GXColor mColor;                 /* 0x2F8 */
    s32 mNoiseAlpha;                /* 0x2FC */
} ScreenPanel;
CHECK_SIZEOF(ScreenPanel, 0x300);

void fn_80006954(void);

#define ROUND_UP_32(x) (((s32)(x) + 31) & ~31)

/* Its corners, so far before the screen. */
static void ScreenPanelPlace(ScreenPanel* self, Prim* prim, f32 depth) {
    Vec4 along, up, out;
    Vec4 point;
    Vec4* points;

    point.x = 0.0f;
    point.y = 0.0f;
    point.z = self->mWidth;
    point.w = 0.0f;
    MatrixApply(&self->mMatrix, &point, &along);
    point.x = self->mHeight;
    point.y = 0.0f;
    point.z = 0.0f;
    point.w = 0.0f;
    MatrixApply(&self->mMatrix, &point, &up);
    point.x = 0.0f;
    point.y = depth;
    point.z = 0.0f;
    point.w = 0.0f;
    MatrixApply(&self->mMatrix, &point, &out);
    points = prim->mPoints[prim->mBuffer];
    points[2].x = self->mMatrix.mRow[3].x + along.x + out.x;
    points[2].y = self->mMatrix.mRow[3].y + along.y + out.y;
    points[2].z = self->mMatrix.mRow[3].z + along.z + out.z;
    points[2].w = 1.0f;
    points[3].x = self->mMatrix.mRow[3].x + up.x + along.x + out.x;
    points[3].y = self->mMatrix.mRow[3].y + up.y + along.y + out.y;
    points[3].z = self->mMatrix.mRow[3].z + up.z + along.z + out.z;
    points[3].w = 1.0f;
    points[0].x = self->mMatrix.mRow[3].x + out.x;
    points[0].y = self->mMatrix.mRow[3].y + out.y;
    points[0].z = self->mMatrix.mRow[3].z + out.z;
    points[0].w = 1.0f;
    points[1].x = self->mMatrix.mRow[3].x + up.x + out.x;
    points[1].y = self->mMatrix.mRow[3].y + up.y + out.y;
    points[1].z = self->mMatrix.mRow[3].z + up.z + out.z;
    points[1].w = 1.0f;
}

static void ScreenPanelColor(ScreenPanel* self, Prim* prim) {
    PrimVertex* vertices = prim->mVertices[prim->mBuffer];

    vertices[2].r = self->mColor.r;
    vertices[2].g = self->mColor.g;
    vertices[2].b = self->mColor.b;
    vertices[2].a = self->mColor.a;
    vertices[3].r = self->mColor.r;
    vertices[3].g = self->mColor.g;
    vertices[3].b = self->mColor.b;
    vertices[3].a = self->mColor.a;
    vertices[0].r = self->mColor.r;
    vertices[0].g = self->mColor.g;
    vertices[0].b = self->mColor.b;
    vertices[0].a = self->mColor.a;
    vertices[1].r = self->mColor.r;
    vertices[1].g = self->mColor.g;
    vertices[1].b = self->mColor.b;
    vertices[1].a = self->mColor.a;
}

static void ScreenPanelScroll(ScreenPanel* self, Prim* prim) {
    PrimVertex* vertices = prim->mVertices[prim->mBuffer];

    self->mScroll += self->mSpeed;
    if (self->mScroll > 1.0f) {
        self->mScroll = 1.0f - self->mScroll;
    }
    vertices[2].v = (s32)(4096.0f * (1.0f + self->mScroll));
    vertices[3].v = (s32)(4096.0f * self->mScroll);
    vertices[0].v = (s32)(4096.0f * (1.0f + self->mScroll));
    vertices[1].v = (s32)(4096.0f * self->mScroll);
}

static void ScreenPanelUpdate(ScreenPanel* self) {
    u32* noise;
    u8 alpha;
    s32 at;

    self->mPicture->mBuffer ^= 1;
    self->mPicture->mHidden &= ~0x3000;
    ScreenPanelColor(self, self->mPicture);
    ScreenPanelPlace(self, self->mPicture, 0.0f);

    at = ROUND_UP_32(rand() % 0x80000);
    noise = &self->mNoiseData[at];
    noise = (u32*)ROUND_UP_32(noise);
    self->mImage.mData = noise;
    alpha = self->mColor.a;
    self->mColor.a = self->mNoiseAlpha;
    ScreenPanelColor(self, self->mNoise);
    self->mColor.a = alpha;
    ScreenPanelPlace(self, self->mNoise, 5.0f);

    self->mBand->mBuffer ^= 1;
    self->mBand->mHidden &= ~0x3000;
    ScreenPanelColor(self, self->mBand);
    ScreenPanelScroll(self, self->mBand);
    ScreenPanelPlace(self, self->mBand, 10.0f);
}

static void ScreenPanelEnd(ScreenPanel* self) {
    PrimDelete(self->mPicture);
    PrimDelete(self->mNoise);
    PrimDelete(self->mBand);
}

static void ScreenPanelVertices(Prim* prim, GXColor color) {
    PrimVertex* vertices;
    u8 r = color.r;
    u8 g = color.g;
    u8 b = color.b;
    u8 a = color.a;
    s32 i;

    for (i = 0; i < 2; i++) {
        prim->mHidden &= ~0x3000;
        vertices = prim->mVertices[i];
        vertices[2].r = r;
        vertices[2].g = g;
        vertices[2].b = b;
        vertices[2].a = a;
        vertices[2].u = 0;
        vertices[2].v = 0x1000;
        vertices[2].q = 0x1000;
        vertices[2].mFlags = 0xFFF;
        vertices[3].r = r;
        vertices[3].g = g;
        vertices[3].b = b;
        vertices[3].a = a;
        vertices[3].u = 0;
        vertices[3].v = 0;
        vertices[3].q = 0x1000;
        vertices[3].mFlags = 0xFFF;
        vertices[0].r = r;
        vertices[0].g = g;
        vertices[0].b = b;
        vertices[0].a = a;
        vertices[0].u = 0x1000;
        vertices[0].v = 0x1000;
        vertices[0].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        vertices[1].r = r;
        vertices[1].g = g;
        vertices[1].b = b;
        vertices[1].a = a;
        vertices[1].u = 0x1000;
        vertices[1].v = 0;
        vertices[1].q = 0x1000;
        vertices[1].mFlags = 0x8FFF;
    }
}

static s32 ScreenPanelInit(ScreenPanel* self, s32 texture) {
    u32* noise;
    u8 alpha;
    s32 i;

    for (i = 0; i < 256; i++) {
        self->mGrays[i] = i * 31 / 256 << 11 | (i * 31 / 256 | i * 63 / 256 << 5);
    }
    self->mTexture = TextureFind(texture);
    self->mPicture = PrimNew(0xB0002, 1, 4, 0);
    if (self->mPicture == NULL) {
        return -1;
    }
    PrimSetTexture(self->mPicture, self->mTexture);
    self->mPicture->mAlpha = 0x44;
    ScreenPanelPlace(self, self->mPicture, 0.0f);
    ScreenPanelVertices(self->mPicture, self->mColor);

    self->mNoise = PrimNew(0xB0002, 1, 4, 0);
    if (self->mNoise == NULL) {
        return -1;
    }
    self->mNoiseData = (u32*)fn_80006954;
    noise = self->mNoiseData + ROUND_UP_32(rand() % 0x80000);
    noise = (u32*)ROUND_UP_32(noise);
    self->mNoise->mTpl = &self->mTpl;
    self->mNoise->mTplIndex = 0;
    self->mTpl.mEntries = &self->mEntry;
    self->mTpl.mCount = 1;
    self->mTpl.mVersion = 0x20AF30;
    self->mTpl.mEntries->mImage = &self->mImage;
    self->mImage.mHeight = 448;
    self->mImage.mWidth = 512;
    self->mImage.mFormat = 9;
    self->mImage.mData = noise;
    self->mImage.mWrapS = 0;
    self->mImage.mWrapT = 0;
    self->mImage.mMinFilter = 1;
    self->mImage.mMagFilter = 1;
    self->mImage.mLodBias = 0.0f;
    self->mImage.mEdgeLod = 0;
    self->mImage.mMinLod = 0;
    self->mImage.mMaxLod = 0;
    self->mImage.mUnpacked = 1;
    self->mTpl.mEntries->mPalette = &self->mPalette;
    self->mPalette.mCount = 1;
    self->mPalette.mUnpacked = 1;
    self->mPalette.mFormat = 1;
    self->mPalette.mColors = self->mGrays;
    self->mNoise->mAlpha = 0x44;
    ScreenPanelPlace(self, self->mNoise, 5.0f);
    alpha = self->mColor.a;
    self->mColor.a = self->mNoiseAlpha;
    ScreenPanelVertices(self->mNoise, self->mColor);
    self->mColor.a = alpha;

    self->mBandTexture = TextureFind(0x6C7636);
    self->mBand = PrimNew(0xB0002, 1, 4, 0);
    if (self->mBand == NULL) {
        return -1;
    }
    PrimSetTexture(self->mBand, self->mBandTexture);
    self->mBand->mAlpha = 0x44;
    ScreenPanelPlace(self, self->mBand, 10.0f);
    ScreenPanelVertices(self->mBand, self->mColor);
    self->mSpeed = 0.01f;
    return 0;
}

static s32 ScreenPanelMessage(ScreenPanel* self, s32 message, s32 value) {
    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewScreenPanel(const Matrix* at, u32 color, s32 width, s32 height, s32 alpha, s32 texture) {
    ScreenPanel* self = ActorNew(9, 0x2000, sizeof(ScreenPanel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenPanelUpdate, (ActorFunc)ScreenPanelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mColor.r = color;
        self->mColor.g = color >> 8;
        self->mColor.b = color >> 16;
        self->mColor.a = color >> 24;
        self->mWidth = width;
        self->mHeight = height;
        self->mNoiseAlpha = alpha;
        if (ScreenPanelInit(self, texture) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScreenPanelMessage);
    }
    return self;
}
