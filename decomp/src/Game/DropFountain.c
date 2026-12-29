#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/DropFountain.h"
#include "Game/PrimTools.h"
#include "Game/Scene.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Drops thrown up in a ring around a place, each one a square that is turned at random, flies and fades. Messages to its name
 * show, hide and end it. */

enum {
    kPieceDrops = 8,
    kDropCorners = 4,
    kPieceCorners = kPieceDrops * kDropCorners,
    kLastFrames = 64
};

typedef struct DropFountain {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Message* mMessages;             /* 0x34 */
    s32 mIsHidden;                  /* 0x38 */
    s32 mIsEnding;                  /* 0x3C  no new drops */
    s32 mFramesLeft;                /* 0x40  until it is hidden then */
    u8* mAlphas;                    /* 0x44  of each drop, 0: free */
    Vec4* mSpeeds;                  /* 0x48  of each drop; there is room for four times as many */
    s32 mIsScene;                   /* 0x4C  a scene moves it; always 0 */
    Matrix mSceneMatrix;            /* 0x50 */
    ScenePlace* mScenePlace;        /* 0x90  never set */
    s32 mPieces;                    /* 0x94 */
    s32 mPerFrame;                  /* 0x98 */
    f32 mInner;                     /* 0x9C  drops start this far from the middle */
    f32 mOuter;                     /* 0xA0  up to this far */
    s32 xa4_;                       /* 0xA4  nobody reads these two */
    s32 xa8_;                       /* 0xA8 */
    f32 mSize;                      /* 0xAC */
    f32 mMoreSize;                  /* 0xB0  up to this much is added at random */
    f32 mGravity;                   /* 0xB4 */
    s32 mColor;                     /* 0xB8  0xRRGGBB.. */
    f32 mSpeed;                     /* 0xBC  outwards */
    f32 mMoreSpeed;                 /* 0xC0 */
    f32 mRise;                      /* 0xC4  upwards */
    f32 mMoreRise;                  /* 0xC8 */
    Matrix* mMatrix;                /* 0xCC  the place */
    Prim* mPrim;                    /* 0xD0 */
} DropFountain;
CHECK_OFFSETOF(DropFountain, mScenePlace, 0x90);
CHECK_SIZEOF(DropFountain, 0xD4);

static void DropFountainMessages(DropFountain* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            self->mIsEnding = 0;
            self->mFramesLeft = 0;
            self->mPrim->mHidden &= ~0x3000;
            break;
        case 1:
            self->mIsHidden = 1;
            self->mIsEnding = 0;
            self->mFramesLeft = 0;
            self->mPrim->mHidden |= 0x3000;
            break;
        case 2:
            self->mIsHidden = 0;
            self->mIsEnding = 1;
            self->mFramesLeft = kLastFrames;
            break;
        case 3:
            self->mIsHidden = 0;
            self->mIsEnding = 0;
            self->mFramesLeft = kLastFrames;
            self->mPrim->mHidden &= ~0x3000;
            break;
        case 4:
            ActorEnd(self);
            break;
        case 5:
            self->mInner = message->mWords[1];
            self->mOuter = message->mWords[2];
            break;
        }
        message++;
    }
}

static void DropFountainUpdate(DropFountain* self) {
    Vec4 at;
    s32 buffer;
    s32 i;
    Prim* prim;
    s32 k;
    u8* alpha;
    s32 made;
    Vec4* point;
    Vec4* speed;
    Vec4* points;
    Vec4* from;
    PrimVertex* vertices;
    Vec4* corners;
    s32 angle, turn;
    f32 range, radius, spread, size, x, y;
    Vec4 way;

    DropFountainMessages(self);
    if (self->mIsScene) {
        fn_7F198534(self->mScenePlace, &self->mSceneMatrix);
    }
    if (self->mIsHidden) {
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    range = self->mOuter - self->mInner;
    made = 0;
    speed = self->mSpeeds;
    alpha = self->mAlphas;
    points = prim->mPoints[buffer];
    from = prim->mPoints[(buffer + 1) % 2];
    vertices = prim->mVertices[buffer];
    for (i = 0; i < self->mPieces; i++) {
        point = points;
        memcpy(points, from, kPieceCorners * sizeof(Vec4));
        for (k = 0; k < kPieceDrops; k++, alpha++) {
            if (*alpha != 0) {
                (*alpha)--;
                vertices[0].a = *alpha;
                vertices[1].a = *alpha;
                vertices[2].a = *alpha;
                vertices[3].a = *alpha >> 1;
                vertices += kDropCorners;
                PSVEC4Add(&point[0], speed, &point[0]);
                PSVEC4Add(&point[1], speed, &point[1]);
                PSVEC4Add(&point[2], speed, &point[2]);
                PSVEC4Add(&point[3], speed, &point[3]);
                point += kDropCorners;
                speed->y -= self->mGravity;
                speed++;
            } else if (!self->mIsEnding && made < self->mPerFrame) {
                angle = rand() & 0xFFF;
                turn = rand() & 0xFFF;
                radius = range * Random01() + self->mInner;
                spread = self->mMoreSpeed * Random01() + self->mSpeed;
                size = self->mMoreSize * Random01() + self->mSize;
                corners = point;
                at.x = radius * fn_7F22F6C4(angle);
                at.y = 100.0f * RandomBothWays() + 20.0f;
                at.z = radius * fn_7F22F6C4(angle + 0x400);
                at.w = 1.0f;
                speed->x = spread * fn_7F22F6C4(angle);
                speed->y = self->mMoreRise * Random01() + self->mRise;
                speed->z = spread * fn_7F22F6C4(angle + 0x400);
                speed->w = 1.0f;
                VecNormalize(speed, &way);
                PSVEC4Scale(&way, &way, 2.0f * size);
                TransformSet(self->mMatrix);
                TransformDirections(speed, speed, 1);
                speed++;
                x = size * fn_7F22F6C4(turn);
                y = size * fn_7F22F6C4(turn + 0x400);
                point[0] = at;
                PSVEC4Add(&point[0], &way, &point[0]);
                point[1] = at;
                point[1].x += x;
                point[1].y += y;
                point[2] = at;
                point[2].x -= x;
                point[2].y -= y;
                point[3] = at;
                PSVEC4Subtract(&point[3], &way, &point[3]);
                point += kDropCorners;
                TransformSet(self->mMatrix);
                TransformPoints(corners, corners, kDropCorners);
                *alpha = rand() % 17 + 48;
                vertices[0].a = *alpha;
                vertices[1].a = *alpha;
                vertices[2].a = *alpha;
                vertices[3].a = *alpha >> 1;
                vertices += kDropCorners;
                made++;
            } else {
                point += kDropCorners;
                vertices += kDropCorners;
                speed++;
            }
        }
        points += kPieceCorners;
        from += kPieceCorners;
    }
    if (self->mIsEnding && self->mFramesLeft > 0) {
        self->mFramesLeft--;
        if (self->mFramesLeft == 0) {
            self->mIsHidden = 1;
            self->mIsEnding = 0;
            self->mPrim->mHidden |= 0x3000;
        }
    }
}

static void DropFountainEnd(DropFountain* self) {
    self->mPrim = PrimEnd(self->mPrim);
    if (self->mSpeeds != NULL) {
        GV_FreeMemory(self->mSpeeds);
    }
    if (self->mAlphas != NULL) {
        GV_FreeMemory(self->mAlphas);
    }
}

static s32 DropFountainMakePrim(DropFountain* self, Prim* prim, Texture* texture, s32 color) {
    Vec4 at;
    Vec4 way;
    s32 r, g, b;
    Vec4* point;
    Vec4* points0;
    Vec4* points1;
    Vec4* speed;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    u8* alpha;
    s32 i;
    s32 k;
    s32 angle;
    s32 turn;
    f32 range;
    f32 x;
    f32 y;
    f32 radius;
    f32 size;

    prim->mPriority = 3000;
    PrimSetTexture(prim, texture);
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    range = self->mOuter - self->mInner;
    r = color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    alpha = self->mAlphas;
    speed = self->mSpeeds;
    for (i = 0; i < self->mPieces; i++) {
        PrimVertex* vertex;

        point = points0;
        for (k = 0; k < kPieceDrops; k++) {
            angle = rand() & 0xFFF;
            turn = rand() & 0xFFF;
            radius = range * Random01() + self->mInner;
            size = self->mMoreSize * Random01() + self->mSize;
            x = size * fn_7F22F6C4(turn);
            y = size * fn_7F22F6C4(turn + 0x400);
            at.x = radius * fn_7F22F6C4(angle);
            at.y = 100.0f * RandomBothWays() + 20.0f;
            at.z = radius * fn_7F22F6C4(angle + 0x400);
            at.w = 1.0f;
            VecNormalize(speed, &way);
            PSVEC4Scale(&way, &way, 2.0f * size);
            speed++;
            point[0] = at;
            PSVEC4Add(&point[0], &way, &point[0]);
            point[1] = at;
            point[1].x += x;
            point[1].y += y;
            point[2] = at;
            point[2].x -= x;
            point[2].y -= y;
            point[3] = at;
            PSVEC4Subtract(&point[3], &way, &point[3]);
            point[3].x += x;
            point[3].y += y;
            point += kDropCorners;
        }
        TransformSet(self->mMatrix);
        TransformPoints(points0, points0, kPieceCorners);
        memcpy(points1, points0, kPieceCorners * sizeof(Vec4));
        vertex = vertices0;
        for (k = 0; k < kPieceDrops; k++) {
            *alpha = 0;
            vertex[0].u = 0;
            vertex[0].v = 0;
            vertex[0].a = *alpha;
            vertex[1].u = 0x1000;
            vertex[1].v = 0;
            vertex[1].a = *alpha;
            vertex[2].u = 0;
            vertex[2].v = 0x1000;
            vertex[2].a = *alpha;
            vertex[3].u = 0x1000;
            vertex[3].v = 0x1000;
            vertex[3].a = *alpha >> 1;
            vertex += kDropCorners;
            alpha++;
        }
        vertex = vertices0;
        for (k = 0; k < kPieceCorners; k++) {
            vertex->q = 0x1000;
            if (k % 4 < 2) {
                vertex->mFlags = 0x8FFF;
            } else {
                vertex->mFlags = 0xFFF;
            }
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex++;
        }
        memcpy(vertices1, vertices0, kPieceCorners * sizeof(PrimVertex));
        points0 += kPieceCorners;
        points1 += kPieceCorners;
        vertices0 += kPieceCorners;
        vertices1 += kPieceCorners;
    }
    return 1;
}

static s32 DropFountainInit(DropFountain* self, s32 name, s32 isScene, Matrix* matrix, s32 pieces, s32 perFrame, f32 inner, f32 outer,
                            s32 r9, s32 r10, f32 size, f32 moreSize, f32 gravity, s32 color, f32 speed, f32 moreSpeed, f32 rise,
                            f32 moreRise) {
    s32 i;
    Vec4* step;
    s32 angle;
    f32 spread;
    Prim* prim;

    self->mName = name;
    self->mIsScene = isScene;
    self->mMatrix = matrix;
    self->mPieces = pieces;
    self->mPerFrame = perFrame;
    self->mInner = inner;
    self->mOuter = outer;
    self->xa4_ = r9;
    self->xa8_ = r10;
    self->mSize = size;
    self->mMoreSize = moreSize;
    self->mGravity = gravity * -kGravity;
    self->mColor = color;
    self->mSpeed = speed;
    self->mMoreSpeed = moreSpeed;
    self->mRise = rise;
    self->mMoreRise = moreRise;
    self->mIsHidden = 0;
    if ((self->mSpeeds = GV_AllocMemory(self->mPieces * (kPieceCorners * sizeof(Vec4)))) == NULL) {
        return -1;
    }
    MemClear(self->mSpeeds, self->mPieces * (kPieceCorners * sizeof(Vec4)));
    if ((self->mAlphas = GV_AllocMemory(self->mPieces * kPieceDrops)) == NULL) {
        return -1;
    }
    MemClear(self->mAlphas, self->mPieces * kPieceDrops);
    step = self->mSpeeds;
    for (i = 0; i < self->mPieces * kPieceCorners; i++) {
        angle = rand() & 0xFFF;
        spread = self->mMoreSpeed * Random01() + self->mSpeed;
        step->x = spread * fn_7F22F6C4(angle);
        step->y = self->mMoreRise * Random01() + self->mRise;
        step->z = spread * fn_7F22F6C4(angle + 0x400);
        step->w = 1.0f;
        step++;
    }
    TransformSet(self->mMatrix);
    TransformDirections(self->mSpeeds, self->mSpeeds, self->mPieces * kPieceCorners);
    prim = self->mPrim = PrimNew(0xA0002, self->mPieces, kPieceCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    DropFountainMakePrim(self, prim, TextureFind(0x85FFA1), self->mColor);      /* "splash07_alp" (found by its hash) */
    prim->mAlpha = 0x48;
    return 0;
}

void* NewDropFountain(s32 name, Matrix* matrix, s32 pieces, s32 perFrame, f32 inner, f32 outer, s32 r7, s32 r8, f32 size, f32 moreSize,
                      f32 gravity, s32 color, f32 speed, f32 moreSpeed, f32 rise, f32 moreRise) {
    DropFountain* self = ActorNew(9, kActorNoLowMemory, sizeof(DropFountain), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DropFountainUpdate, (ActorFunc)DropFountainEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        PSMTX44Copy(&kIdentity, &self->mSceneMatrix);
        if (DropFountainInit(self, name, 0, matrix, pieces, perFrame, inner, outer, r7, r8, size, moreSize, gravity, color, speed,
                             moreSpeed, rise, moreRise) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
