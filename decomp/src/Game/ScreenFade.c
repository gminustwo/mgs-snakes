#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/ScreenFlash.h"
#include "Runtime/String.h"

/* The picture turns to one color, or comes back from it. The colored flash over the whole picture is Game/ScreenFlash.c's; the squares made here
   lie right in front of the camera. */

enum { kFadePlain = 0, kFadeSquare = 1, kFadeScatter = 2, kFadePoint = 3 };      /* mKind */
enum { kSquares = 16, kFull = 128 };

/* Right behind the nearest that is drawn. */
#define kNear 50.05001f

typedef struct ScreenFade {
    Actor mActor;                   /* 0x00 */
    u8 x30_[4];
    Prim* mPrim;                    /* 0x34  NULL: kFadePlain */
    s32 mSubtracts;                 /* 0x38  0: the color is added to the picture (a guess) */
    f32 mRed, mGreen, mBlue;        /* 0x3C */
    u8 x48_[4];
    s32 mGrows;                     /* 0x4C  the squares get larger and brighter with the time */
    s32 mKind;                      /* 0x50 */
    s32 mFrames;                    /* 0x54 */
    s32 mTime;                      /* 0x58  what is left of them, down to -4 */
    s32 mStays;                     /* 0x5C  its owner ends it */
    s32 mScript;                    /* 0x60  called at the end, -1: none */
    Vec4* mAt;                      /* 0x64  kFadePoint: a point in the world */
    s32 mAlpha;                     /* 0x68  where it ends */
    s32 mFlashes;                   /* 0x6C */
} ScreenFade;
CHECK_SIZEOF(ScreenFade, 0x70);

#define CLAMP_ALPHA(x) \
    if (x > kFull) {   \
        x = kFull;     \
    }                  \
    if (x < 0) {       \
        x = 0;         \
    }

/* mTime never gets below -4, and "time" never above 0: two mistakes, it seems. Nobody asks for squares, and a plain fade with a script would
   not end. */
static void ScreenFadeUpdate(ScreenFade* self) {
    s32 time, alpha, buffer;
    PrimVertex* vertex;
    Vec4* point;

    self->mTime--;
    time = self->mTime;
    self->mTime = self->mTime < -4 ? -4 : self->mTime;
    if (time > 0) {
        time = 0;
    }
    if (self->mKind == kFadePlain) {
        if (self->mScript != -1) {
            if (self->mTime < -4) {
                if (self->mScript != -1) {
                    ScriptCall(self->mScript, NULL);
                    self->mScript = -1;
                }
                if (!self->mStays) {
                    ActorEnd(self);
                }
            }
        } else if (!self->mStays) {
            ActorEnd(self);
        }
        return;
    }
    if (self->mTime < -4) {
        if (self->mScript != -1) {
            ScriptCall(self->mScript, NULL);
            self->mScript = -1;
        }
        if (!self->mStays) {
            ActorEnd(self);
        }
        return;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (!self->mGrows) {
        alpha = time * kFull / self->mFrames;
        alpha = alpha < self->mAlpha ? self->mAlpha : alpha;
    } else {
        alpha = (self->mFrames - time) * kFull / self->mFrames;
        alpha = alpha > self->mAlpha ? self->mAlpha : alpha;
    }
    switch (self->mKind) {
    case kFadePlain:
        break;
    case kFadeSquare: {
        s32 a = alpha * 3 / 2;

        CLAMP_ALPHA(a)
        vertex = self->mPrim->mVertices[buffer];
        vertex[0].a = a;
        vertex[1].a = a;
        vertex[2].a = a;
        vertex[3].a = a;
        break;
    }
    case kFadeScatter: {
        s32 i;

        vertex = self->mPrim->mVertices[buffer];
        for (i = 0; i < kSquares; i++) {
            s32 a = i * (alpha * 2) / kSquares;

            CLAMP_ALPHA(a)
            vertex[0].a = a;
            vertex[1].a = a;
            vertex[2].a = a;
            vertex[3].a = a;
            vertex += 4;
        }
        break;
    }
    case kFadePoint: {
        Vec4 at;
        f32 size;
        f32 scaleX, scaleY;

        alpha = alpha * 3 / 2;
        CLAMP_ALPHA(alpha)
        point = self->mPrim->mPoints[buffer];
        vertex = self->mPrim->mVertices[buffer];
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        TransformSet(&gChannels[0].mWorldToScreen);
        TransformPoints(self->mAt, &at, 1);
        scaleX = kNear / gChannels[0].mZoom;
        scaleY = kNear / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / gChannels[0].mZoom;
        at.x = scaleX * at.x / at.w;
        at.y = scaleY * at.y / at.w;
        if (self->mGrows) {
            size = 24.0f * time / self->mFrames;
        } else {
            size = 24.0f * (self->mFrames - time) / self->mFrames;
        }
        point[0].x = at.x - size;
        point[0].y = at.y - size;
        point[1].x = at.x + size;
        point[1].y = at.y - size;
        point[2].x = at.x - size;
        point[2].y = at.y + size;
        point[3].x = at.x + size;
        point[3].y = at.y + size;
        break;
    }
    }
}

static void ScreenFadeEnd(ScreenFade* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define POINT(point, xx, yy) \
    point.x = xx;            \
    point.y = yy;            \
    point.z = kNear

#define VERTEX(vertex, uu, vv, flags) \
    vertex.u = uu;                    \
    vertex.v = vv;                    \
    vertex.q = 0x1000;                \
    vertex.mFlags = flags;            \
    vertex.r = self->mRed;            \
    vertex.g = self->mGreen;          \
    vertex.b = self->mBlue;           \
    vertex.a = 0

/* One square in the middle. */
static s32 ScreenFadeMakeSquare(ScreenFade* self, Prim* prim, Texture* texture, f32 size) {
    s32 i;
    Vec4* point;
    PrimVertex* vertex;

    PrimSetTexture(prim, texture);
    if (!self->mSubtracts) {
        prim->mAlpha = 0x48;
    } else {
        prim->mAlpha = 0x42;
    }
    for (i = 0; i < 2; i++) {
        point = prim->mPoints[i];
        vertex = prim->mVertices[i];
        POINT(point[0], -size, -size);
        POINT(point[1], size, -size);
        POINT(point[2], -size, size);
        POINT(point[3], size, size);
        VERTEX(vertex[0], 0, 0, 0x8FFF);
        VERTEX(vertex[1], 0x1000, 0, 0x8FFF);
        VERTEX(vertex[2], 0, 0x1000, 0xFFF);
        VERTEX(vertex[3], 0x1000, 0x1000, 0xFFF);
    }
    return 1;
}

/* Many, anywhere in the picture. */
static s32 ScreenFadeMakeScatter(ScreenFade* self, Prim* prim, Texture* texture, s32 count) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i;
    f32 px, py;
    f32 size, x, y;

    PrimSetTexture(prim, texture);
    if (!self->mSubtracts) {
        prim->mAlpha = 0x48;
    } else {
        prim->mAlpha = 0x42;
    }
    size = 8.0f * Random01() + 8.0f;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < count; i++) {
        x = kNear * Random01() - kNear / 2.0f;
        y = kNear * Random01() - kNear / 2.0f;
        POINT(point[0], x - size, y - size);
        py = y;
        py -= size;
        px = x;
        px += size;
        POINT(point[1], px, py);
        POINT(point[2], x - size, y + size);
        py = y;
        py += size;
        px = x;
        px += size;
        POINT(point[3], px, py);
        point += 4;
        VERTEX(vertex[0], 0, 0, 0x8FFF);
        VERTEX(vertex[1], 0x1000, 0, 0x8FFF);
        VERTEX(vertex[2], 0, 0x1000, 0xFFF);
        VERTEX(vertex[3], 0x1000, 0x1000, 0xFFF);
        vertex += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], count * (4 * sizeof(Vec4)));
    memcpy(prim->mVertices[1], prim->mVertices[0], count * (4 * sizeof(PrimVertex)));
    return 1;
}

enum { kFadePrim = kPrimStrip | kPrimInView | kPrimTextured | kPrimBlended, kFadeTexture = 0x36D73B };

static s32 ScreenFadeInit(ScreenFade* self) {
    Prim* prim;
    Texture* texture;

    if (self->mFlashes) {
        s32 blue = self->mBlue;
        s32 green = self->mGreen;
        s32 red = self->mRed;

        NewScreenFlash(red, green, blue, kFull - self->mAlpha, red, green, blue, self->mAlpha, self->mTime);
    }
    switch (self->mKind) {
    case kFadePlain:
        break;
    case kFadeSquare:
        texture = TextureFind(kFadeTexture);
        prim = self->mPrim = PrimNew(kFadePrim, 1, 4, 0);
        if (prim == NULL) {
            return -1;
        }
        ScreenFadeMakeSquare(self, prim, texture, 24.0f);
        prim->mFlags |= 0xE000;
        break;
    case kFadeScatter:
        texture = TextureFind(kFadeTexture);
        prim = self->mPrim = PrimNew(kFadePrim, 1, kSquares * 4, 0);
        if (prim == NULL) {
            return -1;
        }
        ScreenFadeMakeScatter(self, prim, texture, kSquares);
        prim->mFlags |= 0xE000;
        break;
    case kFadePoint:
        texture = TextureFind(kFadeTexture);
        prim = self->mPrim = PrimNew(kFadePrim, 1, kSquares * 4, 0);
        if (prim == NULL) {
            return -1;
        }
        ScreenFadeMakeSquare(self, prim, texture, 24.0f);
        prim->mFlags |= 0xE000;
        break;
    }
    return 0;
}

/* r3: mSubtracts, then the color, mGrows and mKind. r10: where its alpha ends (0 to 128) and then it stays, -1: it goes. */
void* fn_7F1F3158(s32 r3, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 frames, s32 r10, Vec4* at) {
    ScreenFade* self = ActorNew(6, 0x2000, sizeof(ScreenFade), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenFadeUpdate, (ActorFunc)ScreenFadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFlashes = 1;
        self->mAt = at;
        self->mSubtracts = r3;
        self->mRed = r4;
        self->mGreen = r5;
        self->mBlue = r6;
        self->mGrows = r7;
        self->mKind = r8;
        self->mFrames = frames;
        self->mTime = frames;
        if (r10 != -1) {
            self->mStays = 1;
            self->mAlpha = r10;
        } else {
            self->mStays = 0;
            if (!self->mGrows) {
                self->mAlpha = 0;
            } else {
                self->mAlpha = kFull;
            }
        }
        self->mScript = -1;
        if (ScreenFadeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
