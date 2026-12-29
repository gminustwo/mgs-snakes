#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/LensBubbles.h"
#include "Game/MeshMorph.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Bubbles in front of the camera, all in one mesh, that show the picture behind them bent. A copy of Game/Bubbles.c in which each bubble
   has no mesh of its own, and the camera's turns push them. */

enum { kWidth = 512, kHeight = 448, kBubbles = 64, kEdge = 8, kShapes = 8, kPoints = 37 };

/* One of a file's shapes for a mesh, as Bubbles.c and WaterDrops.c have it. */
typedef struct BubbleShape {
    s32 x0_[4];
    MorphList mPositions;           /* 0x10 */
    MorphList mShifts;              /* 0x20  how far away the picture is taken from: only the vertices are used */
    s32 x30_[2];
} BubbleShape;
CHECK_SIZEOF(BubbleShape, 0x38);

typedef struct ScreenPoint {
    s16 x, y;
} ScreenPoint;

enum { kBubbleUsed = 1 };

typedef struct Bubble {
    f32 mBendX, mBendY;             /* 0x00 */
    f32 mX, mY;                     /* 0x08  pixels */
    f32 mPart1, mPart2;             /* 0x10  between its two shapes, each way */
    s32 mLife;                      /* 0x18 */
    s16 mAngle;                     /* 0x1C  of its swinging, up to four turns */
    u8 mShape1;                     /* 0x1E */
    u8 mFlags;                      /* 0x1F */
    u8 mShape2;                     /* 0x20 */
    u8 x21_[3];
} Bubble;
CHECK_SIZEOF(Bubble, 0x24);

enum { kBubblesRun = 1, kBubblesPaused = 2 };

typedef struct LensBubbles {
    Actor mActor;                   /* 0x000 */
    DisplayLists mLists;            /* 0x030 */
    ScreenPoint* mPoints[2];        /* 0x04C  sixteenths of a pixel */
    ScreenPoint* mTexCoords[2];     /* 0x054  4096 is the whole picture */
    u8 x5c_[4];
    Bubble mBubbles[kBubbles];      /* 0x060 */
    Bubble mSmall[1];               /* 0x960  what a sinking one leaves behind; it is never drawn */
    BubbleShape* mShapes;           /* 0x984 */
    DrawCall* mDraw;                /* 0x988 */
    s32 mSwing;                     /* 0x98C  how much they swing, 4096 is 1: more when the camera turns */
    s32 mFrames;                    /* 0x990 */
    s32 mFrames2;                   /* 0x994  only written */
    s32 mFlags;                     /* 0x998 */
    u8 x99c_[4];
    Angles* mCameraAngles;          /* 0x9A0 */
    Angles mAngles;                 /* 0x9A4  the camera's in the last frame */
    Angles mTurn;                   /* 0x9AC  and how it turned then */
    f32 mPushX, mPushY;             /* 0x9B4  away from the camera's turn */
    u8 x9bc_[4];
    f32 mMoreX, mMoreY;             /* 0x9C0  added to it for one frame, see LensBubblesPush */
    s32 mPointCount;                /* 0x9C8 */
    Model* mModel;                  /* 0x9CC */
    void* mMemory;                  /* 0x9D0  nobody sets it */
    u8 x9d4_[0xC];
} LensBubbles;
CHECK_SIZEOF(LensBubbles, 0x9E0);

static LensBubbles* sBubbles;       /* 8057F6F0  the only one, or NULL */
static Vec4* sShifts[kShapes];      /* 8057F6F4  the vertices of the file's shapes */
static Vec4* sPositions[kShapes];   /* 8057F714 */

/* What the mixing works with. */
static Vec4 sPart;                  /* 8057F734 */
static Vec4 sMixed;                 /* 8057F744 */
static Vec4 sMixed2;                /* 8057F754  of the third and fourth */
static Vec4 sMixed1;                /* 8057F764  of the first and second */
static Vec4 sCorner1;               /* 8057F774  these four are only written */
static Vec4 sCorner2;               /* 8057F784 */
static Vec4 sCorner3;               /* 8057F794 */
static Vec4 sCorner4;               /* 8057F7A4 */
static Vec4 sSize;                  /* 8057F7B4 */
static Vec4 sParts;                 /* 8057F7C4 */
static Vec4 sBend;                  /* 8057F7D4 */

static Vec4 sShiftSize = {0.2f, 0.2f, 1.0f, 0.0f};

static void BubbleSetBend(Vec4* bend) {
    sBend = *bend;
}

static void BubbleSetParts(Vec4* parts, Vec4* size) {
    sParts = *parts;
    sSize = *size;
}

/* The place between four that sParts says, times sSize. */
static void BubbleMixPlace(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
    sCorner1 = *a;
    sCorner2 = *b;
    sCorner3 = *c;
    sCorner4 = *d;
    PSVECScale(a, &sPart, sParts.x);
    PSVECScale(b, &sMixed1, sParts.y);
    PSVEC4Add(&sMixed1, &sPart, &sMixed1);
    PSVECScale(c, &sPart, sParts.x);
    PSVECScale(d, &sMixed2, sParts.y);
    PSVEC4Add(&sMixed2, &sPart, &sMixed2);
    PSVECScale(&sMixed1, &sPart, sParts.z);
    PSVECScale(&sMixed2, &sMixed, sParts.w);
    PSVEC4Add(&sMixed, &sPart, &sMixed);
    fn_7F115684(to, &sMixed, &sSize);
}

/* The same times sBend. */
static void BubbleMixShift(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
    PSVECScale(a, &sPart, sParts.x);
    PSVECScale(b, &sMixed1, sParts.y);
    PSVEC4Add(&sMixed1, &sPart, &sMixed1);
    PSVECScale(c, &sPart, sParts.x);
    PSVECScale(d, &sMixed2, sParts.y);
    PSVEC4Add(&sMixed2, &sPart, &sMixed2);
    PSVECScale(&sMixed1, &sPart, sParts.z);
    PSVECScale(&sMixed2, &sMixed, sParts.w);
    PSVEC4Add(&sMixed, &sPart, &sMixed);
    fn_7F115684(to, &sMixed, &sBend);
}

/* Their points on the screen, and where the picture for them comes from. A point is written at three numbers each, though it is drawn and
   made at two: the game's mistake. "life" isn't used. */
static void BubblesPlace(LensBubbles* self, s16* points, s16* texCoords, Bubble* bubble, BubbleShape* shapes, s32 count, f32 life) {
    Vec4 parts, size;
    Vec4 place, shift;
    Vec4* from1;
    Vec4* to1;
    Vec4* from2;
    Vec4* to2;
    s32 n;
    s32 k;
    u16 i;
    s32 x, y, u, v;

    sPositions[0] = shapes[0].mPositions.mVertices;
    sPositions[1] = shapes[1].mPositions.mVertices;
    sPositions[2] = shapes[2].mPositions.mVertices;
    sPositions[3] = shapes[3].mPositions.mVertices;
    sPositions[4] = shapes[4].mPositions.mVertices;
    sPositions[5] = shapes[5].mPositions.mVertices;
    sPositions[6] = shapes[6].mPositions.mVertices;
    sPositions[7] = shapes[7].mPositions.mVertices;
    sShifts[0] = shapes[0].mShifts.mVertices;
    sShifts[1] = shapes[1].mShifts.mVertices;
    sShifts[2] = shapes[2].mShifts.mVertices;
    sShifts[3] = shapes[3].mShifts.mVertices;
    sShifts[4] = shapes[4].mShifts.mVertices;
    sShifts[5] = shapes[5].mShifts.mVertices;
    sShifts[6] = shapes[6].mShifts.mVertices;
    sShifts[7] = shapes[7].mShifts.mVertices;
    BubbleSetBend(&sShiftSize);
    for (k = 0; k < count; k++) {
        parts = (Vec4){bubble->mPart1, 1.0f - bubble->mPart1, bubble->mPart2, 1.0f - bubble->mPart2};
        size = (Vec4){bubble->mBendX, bubble->mBendY, 1.0f, 0.0f};
        BubbleSetParts(&parts, &size);
        from1 = sPositions[bubble->mShape1];
        to1 = sPositions[bubble->mShape2];
        from2 = sShifts[bubble->mShape1];
        to2 = sShifts[bubble->mShape2];
        for (i = 0; i < shapes[bubble->mShape1].mPositions.mIndexCount; i++) {
            n = shapes[bubble->mShape1].mPositions.mIndex[i].mNumber;
            BubbleMixPlace(&place, &from1[n], &from1[n], &to1[n], &to1[n]);
            BubbleMixShift(&shift, &from2[n], &from2[n], &to2[n], &to2[n]);
            x = place.x + (s32)bubble->mX;
            if (x < 0) {
                u = x - shift.x;
            } else {
                u = x + shift.x;
            }
            y = (s32)bubble->mY - place.y;
            if (y < 0) {
                v = y - shift.y;
            } else {
                v = y + shift.y;
            }
            if (u > kWidth - kEdge) {
                u = kWidth - kEdge;
            }
            if (u < kEdge) {
                u = kEdge;
            }
            if (v > kHeight - kEdge) {
                v = kHeight - kEdge;
            }
            if (v < kEdge) {
                v = kEdge;
            }
            x = x * (kWidth * 16) / kWidth;
            y = (s32)(place.y + (s32)bubble->mY) * (kHeight * 16) / kHeight;
            u = 4096.0f * (u / 512.0f);
            v = 4096.0f * (v / 448.0f);
            points[n * 3] = x;
            points[n * 3 + 1] = y;
            texCoords[n * 2] = u;
            texCoords[n * 2 + 1] = v;
        }
        bubble++;
        points += kPoints * 2;
        texCoords += kPoints * 2;
    }
}

/* The small one, or NULL if it is in use. */
static Bubble* BubbleFindFree(void) {
    Bubble* bubble = sBubbles->mSmall;

    if (bubble->mFlags & kBubbleUsed) {
        return NULL;
    }
    return bubble;
}

/* They drift, age and swing; some sink and leave a smaller one behind. */
static void BubblesMove(Bubble* bubbles, s32 count, s32 swing, f32 pushX, f32 pushY) {
    s32 i;
    Bubble* bubble = bubbles;

    for (i = 0; i < count; bubble++, i++) {
        bubble->mX += pushX * bubble->mBendX / 0.024f;
        bubble->mY += (1.0f - bubble->mPart1) * AbsF(pushX * bubble->mBendX / 0.024f) + pushY * bubble->mBendY / 0.024f;
        bubble->mLife--;
        if (bubble->mLife < 0) {
            bubble->mLife = 0;
        }
        bubble->mAngle += 0xC0;
        if (bubble->mAngle >= 0x4000) {
            bubble->mAngle -= 0x4000;
        }
        bubble->mPart2 = swing / 4096.0f * (0.25f * fn_7F22F6C4(bubble->mAngle));
        if (bubble->mPart1 < 0.2f && bubble->mBendY - bubble->mBendX > 0.0048f) {
            f32 step = 4.0f * Random01();

            if (bubble->mY < 440.0f) {
                bubble->mY += step;
            }
            bubble->mPart2 = step / 2.0f * (0.25f * fn_7F22F6C4(bubble->mAngle));
            if (step < 1.0f) {
                Bubble* other = BubbleFindFree();

                if (other != NULL) {
                    other->mBendX = 0.012f / 3.5f + 0.5f * (0.024f / 3.5f * Random01());
                    other->mBendY = 0.012f / 3.5f + 0.5f * (0.024f / 3.5f * Random01());
                    other->mX = bubble->mX + 2.0f * fn_7F22F6C4(bubble->mAngle / 4);
                    other->mY = bubble->mY;
                    other->mFlags |= kBubbleUsed;
                    other->mLife = 200 - (s32)(50.0f * Random01());
                    bubble->mBendY *= 0.957f;
                    bubble->mBendX *= 0.958f;
                }
            }
        }
    }
}

static void LensBubblesUpdate(LensBubbles* self) {
    Angles turn;
    s16 changeX, changeY, changeZ;
    s32 most, swing;

    if (self->mFlags == 0) {
        self->mFlags |= kBubblesRun;
        self->mAngles = *self->mCameraAngles;
        changeX = changeY = changeZ = 0;
        turn.x = turn.y = turn.z = changeX;
        self->mTurn.x = changeX;
        self->mTurn.y = changeX;
        self->mTurn.z = changeX;
        self->mPushX = 0.0f;
        self->mPushY = 0.0f;
    } else {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        turn.x = self->mCameraAngles->x - self->mAngles.x;
        turn.y = self->mCameraAngles->y - self->mAngles.y;
        turn.z = self->mCameraAngles->z - self->mAngles.z;
        changeX = turn.x - self->mTurn.x;
        changeY = turn.y - self->mTurn.y;
        changeZ = turn.z - self->mTurn.z;
    }
    if (!(gPause & 2)) {
        BubblesMove(self->mBubbles, kBubbles, self->mSwing, self->mPushX + self->mMoreX, self->mPushY + self->mMoreY);
        BubblesPlace(self, (s16*)self->mPoints[gDrawBuffer], (s16*)self->mTexCoords[gDrawBuffer], self->mBubbles, self->mShapes, kBubbles,
                     self->mFrames);
        self->mFlags &= ~kBubblesPaused;
        most = __abs(changeX);
        if (most < __abs(changeY)) {
            most = __abs(changeY);
        }
        if (most < __abs(changeZ)) {
            most = __abs(changeZ);
        }
        if (most > 32.0f) {
            most = 32;
        }
        swing = 8192.0f * most / 32.0f;
        if (self->mSwing < swing) {
            self->mPushX = 5.0f * changeY / 10.0f;
            self->mPushY = -5.0f * changeX / 10.0f;
            self->mSwing = swing;
        }
    } else if (!(self->mFlags & kBubblesPaused)) {
        BubblesPlace(self, (s16*)self->mPoints[gDrawBuffer], (s16*)self->mTexCoords[gDrawBuffer], self->mBubbles, self->mShapes, kBubbles,
                     self->mFrames);
        self->mFlags |= kBubblesPaused;
    }
    self->mAngles = *self->mCameraAngles;
    self->mTurn = turn;
    if (!(gPause & 2)) {
        self->mSwing -= 0x80;
        if (self->mSwing <= 0x400) {
            self->mSwing = 0x400;
        }
        self->mPushX *= 0.2f;
        self->mPushY *= 0.2f;
        if (AbsF(self->mPushX) < 0.01f) {
            self->mPushX = 0.0f;
        }
        if (AbsF(self->mPushY) < 0.01f) {
            self->mPushY = 0.0f;
        }
    }
    self->mMoreX = 0.0f;
    self->mMoreY = 0.0f;
}

static void LensBubblesEnd(LensBubbles* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
    if (self->mPoints[0] != NULL) {
        MemoryFreeLater(self->mPoints[0]);
    }
    if (self->mTexCoords[0] != NULL) {
        MemoryFreeLater(self->mTexCoords[0]);
    }
    if (self->mLists.mSides[0] != NULL) {
        fn_7F2EA3DC(&self->mLists);
    }
    sBubbles = NULL;
}

static void BubblesInit(Bubble* bubbles, s32 count, s32 frames) {
    Bubble* bubble = bubbles;
    s32 i;

    for (i = 0; i < count; i++) {
        bubble->mBendX = 0.012f + 0.024f * Random01();
        bubble->mBendY = 0.012f + 0.024f * Random01();
        if (bubble->mBendY < bubble->mBendX) {
            f32 y = bubble->mBendY;

            bubble->mBendY = bubble->mBendX;
            bubble->mBendX = y;
        }
        bubble->mX = 512.0f * Random01();
        bubble->mY = 448.0f * Random01();
        bubble->mPart2 = 0.0f;
        bubble->mPart1 = Random01();
        bubble->mShape1 = 4.0f * Random01();
        bubble->mShape2 = bubble->mShape1++;
        bubble->mFlags = 0;
        bubble->mLife = frames - (s32)((frames / 4) * Random01());
        bubble->mAngle = Random() & 0xFFF;
        bubble++;
    }
}

/* Half of them, taken at random, begin again. */
static void BubblesFill(Bubble* bubbles, s32 count, s32 frames) {
    s32 i, k;
    Bubble* bubble = bubbles;

    for (i = 0; i < count; i++) {
        s32 other = i + ((u32)Random() >> 6) % (count - i);
        Bubble kept = bubble[other];

        bubble[other] = bubble[i];
        bubble[i] = kept;
    }
    for (k = 0; k < count / 2; k++) {
        bubble->mBendX = 0.012f + 0.024f * Random01();
        bubble->mBendY = 0.012f + 0.024f * Random01();
        if (bubble->mBendY < bubble->mBendX) {
            f32 y = bubble->mBendY;

            bubble->mBendY = bubble->mBendX;
            bubble->mBendX = y;
        }
        bubble->mX = 512.0f * Random01();
        bubble->mY = 448.0f * Random01();
        bubble->mPart2 = 0.0f;
        bubble->mPart1 = Random01();
        bubble->mShape1 = 4.0f * Random01();
        bubble->mShape2 = bubble->mShape1++;
        bubble->mFlags = 0;
        bubble->mLife = frames - (s32)((frames / 4) * Random01());
        bubble->mAngle = Random() & 0xFFF;
        bubble++;
    }
}

static void BubblesClear(Bubble* bubble, s32 count, s32 frames) {
    s32 i;

    for (i = 0; i < count; i++) {
        bubble->mBendX = 0.0f;
        bubble->mBendY = 0.0f;
        bubble->mX = 0.0f;
        bubble->mY = 0.0f;
        bubble->mPart2 = 5.0f;
        bubble->mPart1 = 1.0f;
        bubble->mShape1 = 0;
        bubble->mFlags = 0;
        bubble->mLife = 0;
        bubble->mAngle = 0;
        bubble++;
    }
}

/* The display list of all their meshes, and their first points: all where the first bubble is. */
static void BubblesMakeLists(Bubble* bubble, ScreenPoint* points0, ScreenPoint* texCoords0, BubbleShape* shapes, Model* model, s32 count,
                             s32 pointCount) {
    ScreenPoint* points = points0;
    ScreenPoint* texCoords = texCoords0;
    s32 i, mesh, strip, k;
    u16 left;
    s32 at, x, y, u, v, n;
    f32 placeX, placeY, shiftX, shiftY;

    for (k = 0; k < count; k++) {
        at = 0;
        for (mesh = 0; mesh < model->mLevel->mParts[1].mMeshCount; mesh++) {
            for (strip = 0; strip < model->mLevel->mParts[1].mMeshes[mesh].mStripCount; strip++) {
                left = model->mLevel->mParts[1].mMeshes[mesh].mStrips[strip].mPointCount;
                GXBegin(kGXTriangleStrip, 4, left);
                for (i = 0; i < left; i++) {
                    n = (s16)shapes[1].mPositions.mIndex[at].mNumber;
                    placeX = shapes[1].mPositions.mVertices[n].x;
                    placeY = shapes[1].mPositions.mVertices[n].y;
                    shiftX = shapes[1].mShifts.mVertices[n].x;
                    shiftY = shapes[1].mShifts.mVertices[n].y;
                    x = placeX + (s32)bubble->mX;
                    v = x + shiftX;
                    if (x < 0) {
                        v = x - shiftX;
                    }
                    u = v;
                    y = placeY + (s32)bubble->mY;
                    v = y + shiftY;
                    if (y < 0) {
                        v = y - shiftY;
                    }
                    if (u > kWidth - kEdge) {
                        u = kWidth - kEdge;
                    }
                    if (u < kEdge) {
                        u = kEdge;
                    }
                    if (v > kHeight - kEdge) {
                        v = kHeight - kEdge;
                    }
                    if (v < kEdge) {
                        v = kEdge;
                    }
                    points[n].x = x * (kWidth * 16) / kWidth;
                    points[n].y = y * (kHeight * 16) / kHeight;
                    texCoords[n].x = 4096.0f * (u / 512.0f);
                    texCoords[n].y = 4096.0f * (v / 448.0f);
                    GXPosition1x16(shapes[1].mPositions.mIndex[at].mNumber + k * kPoints);
                    GXTexCoord1x16(shapes[1].mPositions.mIndex[at].mNumber + k * kPoints);
                    at++;
                }
                GXEnd();
            }
        }
        points += kPoints;
        texCoords += kPoints;
    }
}

/* A DrawCallFunc. */
static void LensBubblesDraw(void* data) {
    LensBubbles* self = data;
    GXTexObj texture;
    u8* picture;
    ScreenPoint* points;
    ScreenPoint* texCoords;

    if (self == NULL) {
        return;
    }
    points = self->mPoints[gDrawBuffer];
    texCoords = self->mTexCoords[gDrawBuffer];
    GXSetBlendMode(2, 1, 0, 3);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    picture = fn_8004C3D0();
    if (picture != NULL) {
        fn_8004B588(4, 1);
        GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
    } else {
        picture = fn_8004C6F0();
        fn_8004B784(4, 0);
        GXSetTexCopyDst(kWidth, kHeight, 4, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
    }
    GXCopyTex(picture, 0);
    GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXPixModeSync();
    GXLoadTexObj(&texture, 0);
    GXSetArray(9, points, sizeof(ScreenPoint));
    GXSetArray(13, texCoords, sizeof(ScreenPoint));
    DCFlushRange(points, fn_7F22DE1C(self->mModel, 0) * (kBubbles * sizeof(ScreenPoint)));
    DCFlushRange(texCoords, fn_7F22DE1C(self->mModel, 0) * (kBubbles * sizeof(ScreenPoint)));
    fn_8004D870();
    fn_7F2EA6CC(&self->mLists);
    fn_8004D990();
}

static s32 LensBubblesInit(LensBubbles* self, s32 frames) {
    Model* model;
    BubbleShape* shapes;
    s32 count;
    DrawCall* draw;
    DisplayLists* before;
    u32 size;
    s32 half;
    Camera* camera;
    ScreenPoint* memory;
    s32 i;

    camera = ViewGet(0);
    if (camera == NULL) {
        return -1;
    }
    self->mCameraAngles = &camera->mAngles;
    self->mAngles = camera->mAngles;
    self->mTurn.x = 0;
    self->mTurn.y = 0;
    self->mTurn.z = 0;
    model = self->mModel = ResourceGet(ResourceId(NameHash("awa_model2"), 'k'));
    if (model == NULL) {
        return -1;
    }
    shapes = self->mShapes = ResourceGet(ResourceId(NameHash("awa_model2"), 'c'));
    if (shapes == NULL) {
        return -1;
    }
    count = fn_7F22DE1C(model, 0);
    size = count * (2 * kBubbles * sizeof(ScreenPoint));
    half = count * (kBubbles * sizeof(ScreenPoint));
    memory = GV_AllocMemory(size);
    if (memory == NULL) {
        return -1;
    }
    self->mPointCount = count;
    self->mPoints[0] = memory;
    self->mPoints[1] = (ScreenPoint*)((u8*)memory + half);
    memory = GV_AllocMemory(size);
    if (memory == NULL) {
        return -1;
    }
    self->mTexCoords[0] = memory;
    self->mTexCoords[1] = (ScreenPoint*)((u8*)memory + half);
    draw = DrawCallNew(kDrawCallWorld, 4, 128);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    fn_7F2EA328(&self->mLists, 200);
    DrawCallSet(draw, LensBubblesDraw, self);
    BubblesInit(self->mBubbles, kBubbles, frames);
    BubblesClear(self->mSmall, 1, frames);
    fn_7F2EA428(&self->mLists);
    before = fn_7F2EA4A0(&self->mLists);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(13, 3);
    {
        GXColor color = {255, 255, 255, 255};

        GXSetTevColor(1, color);
    }
    for (i = 0; i < 2; i++) {
        BubblesMakeLists(self->mBubbles, self->mPoints[i], self->mTexCoords[i], shapes, model, kBubbles, count);
    }
    fn_7F2EA688(&self->mLists, before);
    self->mModel = model;
    self->mFrames2 = frames;
    self->mFrames = frames;
    self->mSwing = 0;
    self->mMoreX = 0.0f;
    self->mMoreY = 0.0f;
    return 0;
}

void* NewLensBubbles(s32 frames) {
    LensBubbles* self;

    if (sBubbles != NULL) {
        BubblesFill(sBubbles->mBubbles, kBubbles, frames);
        sBubbles->mFrames = frames;
        return sBubbles;
    }
    self = ActorNew(10, 0x2000, sizeof(LensBubbles), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LensBubblesUpdate, (ActorFunc)LensBubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LensBubblesInit(self, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sBubbles = self;
    }
    return self;
}

void LensBubblesPush(f32 x, f32 y) {
    if (sBubbles == NULL) {
        return;
    }
    sBubbles->mMoreX += x;
    sBubbles->mMoreY += y;
}
