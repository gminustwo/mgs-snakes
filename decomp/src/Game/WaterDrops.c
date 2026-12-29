#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/MeshMorph.h"
#include "Game/Rappel.h"
#include "Game/Status.h"
#include "Game/WaterDrops.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Drops of water on the camera's glass. Each is a flat mesh whose shape lies between two of a file's; it is drawn with the picture behind it,
   taken from a little farther out. */

enum { kWidth = 512, kHeight = 448, kMostDrops = 20, kEdge = 8 };

/* One of a file's shapes for a mesh. */
typedef struct DropShape {
    s32 x0_[4];
    MorphList mPositions;           /* 0x10 */
    MorphList mShifts;              /* 0x20  how far away the picture is taken from: only the vertices are used */
    s32 x30_[2];
} DropShape;
CHECK_SIZEOF(DropShape, 0x38);

typedef struct ScreenPoint {
    s16 x, y;
} ScreenPoint;

typedef struct WaterDrop {
    f32 mWidth, mHeight;            /* 0x00 */
    f32 mBendX, mBendY;             /* 0x08 */
    f32 mX, mY;                     /* 0x10  pixels */
    f32 mPart1, mPart2;             /* 0x18  between its two shapes; the other way is always 0 */
    s32 mStep;                      /* 0x20 */
    s32 mLife;                      /* 0x24  0: there is none */
    s32 mAge;                       /* 0x28 */
    s32 mGrown;                     /* 0x2C  the age at which it has its full size */
    s16 mDelay;                     /* 0x30  frames until it is seen */
    s16 x32_;                       /* 0x32  a random number */
    u8 mShape1;                     /* 0x34 */
    u8 x35_;
    u8 mShape2;                     /* 0x36 */
    u8 x37_;
    ScreenPoint* mPoints[2];        /* 0x38  sixteenths of a pixel */
    ScreenPoint* mTexCoords[2];     /* 0x40  4096 is the whole picture */
    DisplayLists mLists;            /* 0x48 */
} WaterDrop;
CHECK_SIZEOF(WaterDrop, 0x64);

typedef struct WaterDrops {
    Actor mActor;                   /* 0x000 */
    WaterDrop mDrops[kMostDrops];   /* 0x030 */
    DropShape* mShapes;             /* 0x800 */
    DrawCall* mDraw;                /* 0x804 */
    s32 mBuffer;                    /* 0x808 */
    s32 x80c_, x810_, x814_;        /* 0x80C */
    u8 x818_[8];
    Angles* mCameraAngles;          /* 0x820 */
    Angles mAngles;                 /* 0x824 */
    s16 x82c_, x82e_, x830_;        /* 0x82C */
    u8 x832_[0xE];
    f32 x840_, x844_;               /* 0x840 */
    s32 mPointCount;                /* 0x848 */
    Model* mModel;                  /* 0x84C */
    u8 x850_[8];
    s32 mCount;                     /* 0x858 */
    u8 x85c_[4];
} WaterDrops;
CHECK_SIZEOF(WaterDrops, 0x860);

static WaterDrops* sWaterDrops;     /* 80575738  the only one, or NULL */

/* What DropMix works with. */
static Vec4 sPart;                  /* 8057573C */
static Vec4 sMixed;                 /* 8057574C */
static Vec4 sMixed2;                /* 8057575C  of the third and fourth */
static Vec4 sMixed1;                /* 8057576C  of the first and second */
static Vec4 sCorner1;               /* 8057577C  these four are only written */
static Vec4 sCorner2;               /* 8057578C */
static Vec4 sCorner3;               /* 8057579C */
static Vec4 sCorner4;               /* 805757AC */
static Vec4 sSize;                  /* 805757BC */
static Vec4 sParts;                 /* 805757CC */
static Vec4 sBend;                  /* 805757DC */


static void DropSetBend(Vec4* bend) {
    sBend = *bend;
}

static void DropSetParts(Vec4* parts, Vec4* size) {
    sParts = *parts;
    sSize = *size;
}

/* The place between four that sParts says, times sSize. */
static void DropMixPlace(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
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
static void DropMixShift(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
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
static void DropPlace(WaterDrop* drop, DropShape* shapes, s32 buffer) {
    Vec4* from1;
    Vec4* to1;
    Vec4* from2;
    Vec4* to2;
    s16* points = (s16*)drop->mPoints[buffer];
    s16* texCoords = (s16*)drop->mTexCoords[buffer];
    Vec4 parts, size, bend;
    Vec4 place, shift;
    u16 i;
    s16 n;
    s32 x, y, u, v;
    Vec4* a;
    Vec4* b;

    bend = (Vec4){drop->mWidth, drop->mHeight, 1.0f, 0.0f};
    parts = (Vec4){drop->mPart1, 1.0f - drop->mPart1, drop->mPart2, 1.0f - drop->mPart2};
    size = (Vec4){drop->mBendX, drop->mBendY, 1.0f, 0.0f};
    DropSetParts(&parts, &size);
    DropSetBend(&bend);
    from1 = shapes[drop->mShape1].mPositions.mVertices;
    from2 = shapes[drop->mShape1].mShifts.mVertices;
    to1 = shapes[drop->mShape2].mPositions.mVertices;
    to2 = shapes[drop->mShape2].mShifts.mVertices;
    for (i = 0; i < shapes[drop->mShape1].mPositions.mIndexCount; i++) {
        n = shapes[drop->mShape1].mPositions.mIndex[i].mNumber;
        a = &from1[n];
        b = &to1[n];
        DropMixPlace(&place, a, a, b, b);
        a = &from2[n];
        b = &to2[n];
        DropMixShift(&shift, a, a, b, b);
        x = place.x + (s32)drop->mX;
        if (x < 0) {
            u = x - shift.x;
        } else {
            u = x + shift.x;
        }
        y = place.y + (s32)drop->mY;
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
        points[n * 2] = x;
        points[n * 2 + 1] = y;
        texCoords[n * 2] = u;
        texCoords[n * 2 + 1] = v;
    }
}

static void WaterDropsUpdate(WaterDrops* self) {
    s32 isOutside = 0;
    s32 isGone;
    s32 i;

    if (gState->x15b0_ == 0x19) {
        isGone = fn_7F0B3544() ? 0 : 1;
        isOutside = 1;
    } else {
        if (gState->x15b0_ == 0x16) {
            isOutside = 1;
        }
        isGone = (SnakeStatus(0x4000, 0) && SnakeStatus(1, 0) || !SnakeStatus(3, 0)) ? 1 : 0;
    }
    if (!GameStatus(0x10000000) && (isGone || !isOutside && gSnakeControl->mFound & 2)) {
        for (i = 0; i < self->mCount; i++) {
            self->mDrops[i].mLife = 0;
        }
        return;
    }
    for (i = 0; i < self->mCount; i++) {
        if (self->mDrops[i].mLife > 0) {
            DropPlace(&self->mDrops[i], self->mShapes, self->mBuffer);
            if (self->mDrops[i].mDelay != 0) {
                self->mDrops[i].mDelay--;
            }
            if (!(gPause & 4)) {
                if (self->mDrops[i].mLife > self->mDrops[i].mAge) {
                    self->mDrops[i].mWidth = 0.2f * ((f32)self->mDrops[i].mAge / self->mDrops[i].mGrown);
                    self->mDrops[i].mHeight = 0.2f * ((f32)self->mDrops[i].mAge / self->mDrops[i].mGrown);
                    self->mDrops[i].mAge++;
                } else {
                    self->mDrops[i].mWidth = 0.2f * ((f32)self->mDrops[i].mLife / self->mDrops[i].mGrown);
                    self->mDrops[i].mHeight = 0.2f * ((f32)self->mDrops[i].mLife / self->mDrops[i].mGrown);
                }
                self->mDrops[i].mLife -= self->mDrops[i].mStep;
            }
        }
    }
}

static void WaterDropsEnd(WaterDrops* self) {
    s32 i;

    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    for (i = 0; i < self->mCount; i++) {
        if (self->mDrops[i].mPoints[0] != NULL) {
            MemoryFreeLater(self->mDrops[i].mPoints[0]);
        }
        if (self->mDrops[i].mTexCoords[0] != NULL) {
            MemoryFreeLater(self->mDrops[i].mTexCoords[0]);
        }
        if (self->mDrops[i].mLists.mSides[0] != NULL) {
            fn_7F2EA3DC(&self->mDrops[i].mLists);
        }
    }
}

INLINE f32 RandomBetween(f32 low, f32 high) {
    f32 x;

    do {
        x = (f32)(u32)Random() / 4294967296.0f;
    } while (x < low || x > high);
    return x;
}

static void DropInit(WaterDrop* drop) {
    drop->mBendX = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
    drop->mBendY = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
    if (drop->mBendY < drop->mBendX) {
        f32 y = drop->mBendY;

        drop->mBendY = drop->mBendX;
        drop->mBendX = y;
    }
    drop->mWidth = 0.2f;
    drop->mHeight = 0.2f;
    drop->mX = 256.0f;
    drop->mY = 224.0f;
    drop->mPart2 = 0.0f;
    drop->mPart1 = Random01();
    drop->mShape1 = 4.0f * Random01();
    drop->mShape2 = drop->mShape1++;
    drop->x35_ = 0;
    drop->mStep = 1;
    drop->mLife = 0;
    drop->mGrown = 0;
    drop->mAge = 0;
    drop->x32_ = Random() & 0xFFF;
}

void WaterDropAdd(s32 x, s32 y, s32 life, f32 width, f32 height) {
    WaterDrops* self = sWaterDrops;
    s32 i;

    if (self == NULL) {
        return;
    }
    for (i = 0; i < self->mCount; i++) {
        if (self->mDrops[i].mLife <= 0) {
            self->mDrops[i].mBendX = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
            self->mDrops[i].mBendY = 0.012f + 0.024f * RandomBetween(0.3f, 0.6f);
            self->mDrops[i].mWidth = 0.2f;
            self->mDrops[i].mHeight = 0.2f;
            self->mDrops[i].mX = x;
            self->mDrops[i].mY = y;
            self->mDrops[i].mPart2 = 0.0f;
            self->mDrops[i].mPart1 = 0.1f + Random01();
            self->mDrops[i].mShape1 = 3.0f * Random01();
            self->mDrops[i].mShape2 = self->mDrops[i].mShape1++;
            self->mDrops[i].x35_ = 0;
            self->mDrops[i].mStep = 3;
            self->mDrops[i].mLife = life;
            self->mDrops[i].mGrown = life / 2;
            self->mDrops[i].mAge = 0;
            self->mDrops[i].x32_ = Random() & 0xFFF;
            self->mDrops[i].mDelay = 2;
            break;
        }
    }
}

/* The display list of its mesh, and its points set to 0. */
static void DropMakeLists(WaterDrop* drop, DropShape* shape, Model* model) {
    ScreenPoint* points;
    ScreenPoint* texCoords;
    s32 buffer, k, mesh, strip, count, at;

    for (buffer = 0; buffer < 2; buffer++) {
        points = drop->mPoints[buffer];
        texCoords = drop->mTexCoords[buffer];
        at = 0;
        for (mesh = 0; mesh < model->mLevel->mParts->mMeshCount; mesh++) {
            for (strip = 0; strip < model->mLevel->mParts->mMeshes[mesh].mStripCount; strip++) {
                count = model->mLevel->mParts->mMeshes[mesh].mStrips[strip].mPointCount;
                GXBegin(kGXTriangleStrip, 4, count);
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

static void DropSetFormat(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(13, 3);
}

/* A DrawCallFunc. */
static void WaterDropsDraw(void* data) {
    WaterDrops* self = data;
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
    for (i = 0; i < self->mCount; i++) {
        if (self->mDrops[i].mLife > 0 && self->mDrops[i].mDelay == 0) {
            GXSetArray(9, self->mDrops[i].mPoints[self->mBuffer], sizeof(ScreenPoint));
            GXSetArray(13, self->mDrops[i].mTexCoords[self->mBuffer], sizeof(ScreenPoint));
            DCFlushRange(self->mDrops[i].mPoints[self->mBuffer], fn_7F22DE1C(self->mModel, 0) * sizeof(ScreenPoint));
            DCFlushRange(self->mDrops[i].mTexCoords[self->mBuffer], fn_7F22DE1C(self->mModel, 0) * sizeof(ScreenPoint));
            fn_7F2EA6CC(&self->mDrops[i].mLists);
        }
    }
    fn_8004D990();
    self->mBuffer = 1 - self->mBuffer;
}

static s32 WaterDropsInit(WaterDrops* self) {
    DrawCall* draw;
    Model* model;
    s32 half;
    DropShape* shapes;
    Camera* camera;
    ScreenPoint* memory;
    s32 count, i;

    camera = ViewGet(0);
    if (camera == NULL) {
        return -1;
    }
    self->mCameraAngles = &camera->mAngles;
    self->mAngles = camera->mAngles;
    self->x82c_ = 0;
    self->x82e_ = 0;
    self->x830_ = 0;
    self->mBuffer = 0;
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
    DrawCallSet(draw, WaterDropsDraw, self);
    count = fn_7F22DE1C(model, 0);
    self->mPointCount = count;
    half = count * sizeof(ScreenPoint);
    for (i = 0; i < self->mCount; i++) {
        DisplayLists* before;

        memory = GV_AllocMemory(count * (2 * sizeof(ScreenPoint)));
        if (memory == NULL) {
            return -1;
        }
        self->mDrops[i].mPoints[0] = memory;
        self->mDrops[i].mPoints[1] = (ScreenPoint*)((u8*)memory + half);
        memory = GV_AllocMemory(count * (2 * sizeof(ScreenPoint)));
        if (memory == NULL) {
            return -1;
        }
        self->mDrops[i].mTexCoords[0] = memory;
        self->mDrops[i].mTexCoords[1] = (ScreenPoint*)((u8*)memory + half);
        fn_7F2EA328(&self->mDrops[i].mLists, 30);
        DropInit(&self->mDrops[i]);
        fn_7F2EA428(&self->mDrops[i].mLists);
        before = fn_7F2EA4A0(&self->mDrops[i].mLists);
        DropSetFormat();
        DropMakeLists(&self->mDrops[i], shapes, model);
        fn_7F2EA688(&self->mDrops[i].mLists, before);
    }
    self->x814_ = 1000;
    self->x810_ = 1000;
    self->x80c_ = 0;
    self->x840_ = 0.0f;
    self->x844_ = 0.0f;
    return 0;
}

void* NewWaterDrops(s32 name, s32 script) {
    WaterDrops* self;

    sWaterDrops = NULL;
    self = ActorNew(10, 0x2000, sizeof(WaterDrops), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterDropsUpdate, (ActorFunc)WaterDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCount = kMostDrops;
        if (WaterDropsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sWaterDrops = self;
    }
    return self;
}

void* NewWaterDropsFromScript(s32 name, s32 script) {
    WaterDrops* self;

    sWaterDrops = NULL;
    self = ActorNew(10, 0x2000, sizeof(WaterDrops), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterDropsUpdate, (ActorFunc)WaterDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCount = ScriptNumber('n', kMostDrops);
        if (WaterDropsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sWaterDrops = self;
    }
    return self;
}
