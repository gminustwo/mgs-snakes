#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Game/Bubbles.h"
#include "Game/Camera.h"
#include "Game/MeshMorph.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Bubbles in front of the camera. Each is a flat mesh whose shape lies between two of a file's; it is drawn with the picture behind it,
   taken from a little farther out. Game/WaterDrops.c is an older or younger copy of this file. */

enum { kWidth = 512, kHeight = 448, kBubbles = 64, kEdge = 8 };

/* One of a file's shapes for a mesh, as WaterDrops.c has it. */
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
    f32 mWidth, mHeight;            /* 0x00 */
    f32 mFullWidth, mFullHeight;    /* 0x08 */
    f32 mBendX, mBendY;             /* 0x10 */
    f32 mX, mY;                     /* 0x18  pixels */
    f32 mPart1, mPart2;             /* 0x20  between its two shapes, each way */
    s32 mLife;                      /* 0x28  frames, 0: there is none */
    s16 mAngle;                     /* 0x2C  of its swinging, up to four turns */
    u8 mShape1;                     /* 0x2E */
    u8 mFlags;                      /* 0x2F */
    u8 mShape2;                     /* 0x30 */
    u8 x31_[3];
    ScreenPoint* mPoints[2];        /* 0x34  sixteenths of a pixel */
    ScreenPoint* mTexCoords[2];     /* 0x3C  4096 is the whole picture */
    DisplayLists mLists;            /* 0x44 */
} Bubble;
CHECK_SIZEOF(Bubble, 0x60);

enum { kBubblesRun = 1, kBubblesPaused = 2 };

typedef struct Bubbles {
    Actor mActor;                   /* 0x0000 */
    Bubble mBubbles[kBubbles];      /* 0x0030 */
    Model* mModel;                  /* 0x1830 */
    BubbleShape* mShapes;           /* 0x1834 */
    DrawCall* mDraw;                /* 0x1838 */
    s32 mBuffer;                    /* 0x183C */
    s32 mSwing;                     /* 0x1840  how much they swing, 4096 is 1: more when the camera turns */
    s32 mFrames;                    /* 0x1844  these two are only written */
    s32 mFrames2;                   /* 0x1848 */
    s32 mFlags;                     /* 0x184C */
    u8 x1850_[4];
    Angles* mCameraAngles;          /* 0x1854 */
    Angles mAngles;                 /* 0x1858  the camera's in the last frame */
    Angles mTurn;                   /* 0x1860  and how it turned then */
    f32 mPushX, mPushY;             /* 0x1868  away from the camera's turn */
    u8 x1870_[4];
    f32 x1874_, x1878_;             /* 0x1874  added to it, always 0 */
    s32 mPointCount;                /* 0x187C */
} Bubbles;
CHECK_SIZEOF(Bubbles, 0x1880);

static Bubbles* sBubbles;           /* 80575840  the only one, or NULL */

/* What the mixing works with. */
static Vec4 sPart;                  /* 80575844 */
static Vec4 sMixed;                 /* 80575854 */
static Vec4 sMixed2;                /* 80575864  of the third and fourth */
static Vec4 sMixed1;                /* 80575874  of the first and second */
static Vec4 sCorner1;               /* 80575884  these four are only written */
static Vec4 sCorner2;               /* 80575894 */
static Vec4 sCorner3;               /* 805758A4 */
static Vec4 sCorner4;               /* 805758B4 */
static Vec4 sSize;                  /* 805758C4 */
static Vec4 sParts;                 /* 805758D4 */
static Vec4 sBend;                  /* 805758E4 */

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

/* Its points on the screen, and where the picture for them comes from. */
static void BubblePlace(Bubble* bubble, BubbleShape* shapes, s32 buffer) {
    Vec4* from;
    Vec4* to;
    Vec4* from1;
    Vec4* to1;
    Vec4* from2;
    Vec4* to2;
    s32 y;
    ScreenPoint* points = bubble->mPoints[buffer];
    Vec4 parts;
    ScreenPoint* texCoords = bubble->mTexCoords[buffer];
    Vec4 size;
    s32 u, v;
    u16 i;
    s32 n;
    s32 x;
    Vec4 bend, place, shift;

    bend = (Vec4){bubble->mWidth, bubble->mHeight, 1.0f, 0.0f};
    parts = (Vec4){bubble->mPart1, 1.0f - bubble->mPart1, bubble->mPart2, 1.0f - bubble->mPart2};
    size = (Vec4){bubble->mBendX, bubble->mBendY, 1.0f, 0.0f};
    BubbleSetParts(&parts, &size);
    BubbleSetBend(&bend);
    from1 = shapes[bubble->mShape1].mPositions.mVertices;
    from2 = shapes[bubble->mShape1].mShifts.mVertices;
    to1 = shapes[bubble->mShape2].mPositions.mVertices;
    to2 = shapes[bubble->mShape2].mShifts.mVertices;
    for (i = 0; i < shapes[bubble->mShape1].mPositions.mIndexCount; i++) {
        n = shapes[bubble->mShape1].mPositions.mIndex[i].mNumber;
        from = &from1[n];
        to = &to1[n];
        BubbleMixPlace(&place, from, from, to, to);
        from = &from2[n];
        to = &to2[n];
        BubbleMixShift(&shift, from, from, to, to);
        x = place.x + (s32)bubble->mX;
        if (x < 0) {
            u = x - shift.x;
        } else {
            u = x + shift.x;
        }
        y = place.y + (s32)bubble->mY;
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
        y = y * (kHeight * 16) / kHeight;
        u = 4096.0f * (u / 512.0f);
        v = 4096.0f * (v / 448.0f);
        points[n].x = x;
        points[n].y = y;
        texCoords[n].x = u;
        texCoords[n].y = v;
    }
}

/* Itself, or NULL if it is in use. The caller always asks for the first one only. */
static Bubble* BubbleIfFree(Bubble* bubble) {
    if (bubble->mFlags & kBubbleUsed) {
        return NULL;
    }
    return bubble;
}

/* They age and swing; some sink and leave a smaller one behind. The camera's push isn't used. */
static void BubblesMove(Bubble* bubbles, s32 count, s32 swing, f32 pushX, f32 pushY) {
    s32 i;
    Bubble* bubble = bubbles;

    for (i = 0; i < count; bubble++, i++) {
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
                Bubble* other = BubbleIfFree(bubbles);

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

static void BubblesUpdate(Bubbles* self) {
    Angles turn;
    s16 changeX, changeY, changeZ;
    s32 i, most, swing;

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
        BubblesMove(self->mBubbles, kBubbles, self->mSwing, self->mPushX + self->x1874_, self->mPushY + self->x1878_);
        for (i = 0; i < kBubbles; i++) {
            if (self->mBubbles[i].mLife > 0) {
                if (self->mBubbles[i].mLife < 50) {
                    self->mBubbles[i].mWidth = self->mBubbles[i].mFullWidth * self->mBubbles[i].mLife / 50.0f;
                    self->mBubbles[i].mHeight = self->mBubbles[i].mFullWidth * self->mBubbles[i].mLife / 50.0f;
                }
                BubblePlace(&self->mBubbles[i], self->mShapes, self->mBuffer);
            }
        }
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
        for (i = 0; i < kBubbles; i++) {
            if (self->mBubbles[i].mLife > 0) {
                BubblePlace(&self->mBubbles[i], self->mShapes, self->mBuffer);
            }
        }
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
    self->x1874_ = 0.0f;
    self->x1878_ = 0.0f;
}

static void BubblesEnd(Bubbles* self) {
    s32 i;

    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    for (i = 0; i < kBubbles; i++) {
        if (self->mBubbles[i].mPoints[0] != NULL) {
            MemoryFreeLater(self->mBubbles[i].mPoints[0]);
        }
        if (self->mBubbles[i].mTexCoords[0] != NULL) {
            MemoryFreeLater(self->mBubbles[i].mTexCoords[0]);
        }
        if (self->mBubbles[i].mLists.mSides[0] != NULL) {
            fn_7F2EA3DC(&self->mBubbles[i].mLists);
        }
    }
    sBubbles = NULL;
}

INLINE f32 RandomBetween(f32 low, f32 high) {
    f32 x;

    do {
        x = (f32)(u32)Random() / 4294967296.0f;
    } while (x < low || x > high);
    return x;
}

static void BubbleInit(Bubble* bubble, s32 frames) {
    bubble->mBendX = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
    bubble->mBendY = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
    if (bubble->mBendY < bubble->mBendX) {
        f32 y = bubble->mBendY;

        bubble->mBendY = bubble->mBendX;
        bubble->mBendX = y;
    }
    bubble->mWidth = 0.2f;
    bubble->mHeight = 0.2f;
    bubble->mFullWidth = 0.2f;
    bubble->mFullHeight = 0.2f;
    bubble->mX = 512.0f * Random01();
    bubble->mY = 448.0f * Random01();
    bubble->mPart2 = 0.0f;
    bubble->mPart1 = Random01();
    bubble->mShape1 = 4.0f * Random01();
    bubble->mShape1 = 2.0f * Random01();
    bubble->mShape2 = bubble->mShape1++;
    bubble->mFlags = 0;
    bubble->mLife = frames - (s32)((frames / 4) * Random01());
    bubble->mAngle = Random() & 0xFFF;
}

/* Half of them begin again. */
static void BubblesFill(Bubble* bubbles, s32 count, s32 frames) {
    s32 i;
    Bubble* bubble = bubbles;

    for (i = 0; i < count / 2; bubble++, i++) {
        bubble->mBendX = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
        bubble->mBendY = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
        if (bubble->mBendY < bubble->mBendX) {
            f32 y = bubble->mBendY;

            bubble->mBendY = bubble->mBendX;
            bubble->mBendX = y;
        }
        bubble->mWidth = 0.2f;
        bubble->mHeight = 0.2f;
        bubble->mFullWidth = 0.2f;
        bubble->mFullHeight = 0.2f;
        bubble->mX = 512.0f * Random01();
        bubble->mY = 448.0f * Random01();
        bubble->mPart2 = 0.0f;
        bubble->mPart1 = Random01();
        bubble->mShape1 = 4.0f * Random01();
        bubble->mShape1 = 2.0f * Random01();
        bubble->mShape2 = bubble->mShape1++;
        bubble->mFlags = 0;
        bubble->mLife = frames - (s32)((frames / 4) * Random01());
        bubble->mAngle = Random() & 0xFFF;
    }
}

/* The display list of its mesh, and its points set to 0. */
static void BubbleMakeLists(Bubble* bubble, BubbleShape* shape, Model* model) {
    ScreenPoint* points;
    ScreenPoint* texCoords;
    s32 buffer, k, mesh, strip, count, at;

    for (buffer = 0; buffer < 2; buffer++) {
        points = bubble->mPoints[buffer];
        texCoords = bubble->mTexCoords[buffer];
        at = 0;
        for (mesh = 0; mesh < model->mLevel->mParts->mMeshCount; mesh++) {
            for (strip = 0; strip < model->mLevel->mParts->mMeshes[mesh].mStripCount; strip++) {
                count = model->mLevel->mParts->mMeshes[mesh].mStrips[strip].mPointCount;
                GXBegin(kGXTriangleStrip, 3, count);
                for (k = 0; k < count; k++) {
                    s16 n = shape->mPositions.mIndex[at].mNumber;

                    points[n].x = 0;
                    points[n].y = 0;
                    texCoords[n].x = 0;
                    texCoords[n].y = 0;
                    GXPosition1x16(shape->mPositions.mIndex[at].mNumber);
                    GXTexCoord1x16(shape->mPositions.mIndex[at].mNumber);
                    at++;
                }
                GXEnd();
            }
        }
    }
}

static void BubbleSetFormat(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(13, 3);
}

/* A DrawCallFunc. */
static void BubblesDraw(void* data) {
    Bubbles* self = data;
    GXTexObj texture;
    u8* picture;
    s32 i;

    if (self == NULL) {
        return;
    }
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
    {
        GXColor color = {255, 255, 255, 255};

        GXSetTevColor(1, color);
    }
    fn_8004D870();
    for (i = 0; i < kBubbles; i++) {
        if (self->mBubbles[i].mLife > 0) {
            GXSetArray(9, self->mBubbles[i].mPoints[self->mBuffer], sizeof(ScreenPoint));
            GXSetArray(13, self->mBubbles[i].mTexCoords[self->mBuffer], sizeof(ScreenPoint));
            DCFlushRange(self->mBubbles[i].mPoints[self->mBuffer], fn_7F22DE1C(self->mModel, 0) * 6);
            DCFlushRange(self->mBubbles[i].mTexCoords[self->mBuffer], fn_7F22DE1C(self->mModel, 0) * 6);
            fn_7F2EA6CC(&self->mBubbles[i].mLists);
        }
    }
    fn_8004D990();
    self->mBuffer = 1 - self->mBuffer;
}

static s32 BubblesInit(Bubbles* self, s32 frames) {
    Camera* camera;
    Model* model;
    DisplayLists* lists;
    void* memory;
    DrawCall* draw;
    s32 half;
    s32 none[4];
    s32 count, i;
    BubbleShape* shapes;

    camera = ViewGet(0);
    if (camera == NULL) {
        return -1;
    }
    self->mBuffer = 0;
    self->mCameraAngles = &camera->mAngles;
    self->mAngles = camera->mAngles;
    self->mTurn.x = 0;
    self->mTurn.y = 0;
    self->mTurn.z = 0;
    sPart = sMixed = sMixed2 = sMixed1 = sCorner1 = sCorner2 = sCorner3 = sCorner4 = sSize = sParts = *(Vec4*)none = lbl_7F493220;
    model = self->mModel = ResourceGet(ResourceId(NameHash("awa_model2"), 'k'));
    if (model == NULL) {
        return -1;
    }
    shapes = self->mShapes = ResourceGet(ResourceId(NameHash("awa_model2"), 'c'));
    if (shapes == NULL) {
        return -1;
    }
    draw = DrawCallNew(kDrawCallWorld, 4, 128);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    self->mDraw->mFlags |= 0x20;
    DrawCallShow(draw);
    DrawCallSet(draw, BubblesDraw, self);
    count = fn_7F22DE1C(model, 0);
    self->mPointCount = count;
    half = count * 6;
    for (i = 0; i < kBubbles; i++) {
        DisplayLists* before;

        memory = GV_AllocMemory(half * 2);
        if (memory == NULL) {
            return -1;
        }
        self->mBubbles[i].mPoints[0] = memory;
        self->mBubbles[i].mPoints[1] = (ScreenPoint*)((u8*)memory + half);
        memory = GV_AllocMemory(half * 2);
        if (memory == NULL) {
            return -1;
        }
        self->mBubbles[i].mTexCoords[0] = memory;
        self->mBubbles[i].mTexCoords[1] = (ScreenPoint*)((u8*)memory + half);
        lists = &self->mBubbles[i].mLists;
        fn_7F2EA328(lists, 30);
        BubbleInit(&self->mBubbles[i], frames);
        BubblePlace(&self->mBubbles[i], self->mShapes, self->mBuffer);
        fn_7F2EA428(lists);
        before = fn_7F2EA4A0(lists);
        BubbleSetFormat();
        BubbleMakeLists(&self->mBubbles[i], shapes, model);
        fn_7F2EA688(lists, before);
    }
    self->mFrames2 = frames;
    self->mFrames = frames;
    self->mSwing = 0;
    self->x1874_ = 0.0f;
    self->x1878_ = 0.0f;
    return 0;
}

void* NewBubbles(s32 frames) {
    Bubbles* self;

    if (sBubbles != NULL) {
        BubblesFill(sBubbles->mBubbles, kBubbles, frames);
        sBubbles->mFrames = frames;
        return sBubbles;
    }
    self = ActorNew(10, 0x2000, sizeof(Bubbles), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BubblesUpdate, (ActorFunc)BubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BubblesInit(self, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sBubbles = self;
    }
    return self;
}
