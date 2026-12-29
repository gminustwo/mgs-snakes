#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* What stands around a stage far away: up to four rings of pictures that turn, one inside the other, a colored light that comes from
 * below, and models that turn with them. A script makes it (7F46EC84); messages hide and show it. "Rings" and "light" are guesses. */

#define PI 3.1415937f

enum { kRings = 4, kSides = 3, kSteps = 5, kRingVectors = 4 * kSides * kSteps, kRingPoints = kRingVectors + 1 };
enum { kDomes = 4, kSkirts = 8, kGlowPieces = kDomes + kSkirts, kGlowPoints = 9 };
enum { kNoTexture = 0x30 };

enum {                              /* mFlags, the script's 'f' */
    kObjectsStill = 1,
    kNoGlow = 2,
    kRingsStill = 4,
    kObjectsFollow = 8              /* the camera */
};

typedef struct LightRings {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mMaps;                      /* 0x0034 */
    Prim* mRings[kRings];           /* 0x0038 */
    f32 mAngles[kRings];            /* 0x0048 */
    Prim* mGlow;                    /* 0x0058 */
    u8 mRed, mGreen, mBlue;         /* 0x005C  of mGlow */
    s32 mFlags;                     /* 0x0060 */
    s32 mRingCount;                 /* 0x0064 */
    Matrix mMatrix;                 /* 0x0068 */
    Matrix mObjectMatrices[kRings]; /* 0x00A8 */
    Lighting mLightings[kRings];    /* 0x01A8 */
    Vec4 mPlace;                    /* 0x03A8 */
    Vec4 mBoxes[kGlowPieces][2];    /* 0x03B8  around each piece of mGlow: the greatest, the least */
    Vec4 mWays[kRings][kRingVectors];   /* 0x0538  which way each point of a ring is */
    f32 mRingSpeeds[kRings];        /* 0x1438 */
    f32 mObjectSpeeds[kRings];      /* 0x1448 */
    f32 mObjectAngles[kRings];      /* 0x1458 */
    f32 mObjectStarts[kRings];      /* 0x1468  added to them */
    f32 mDepth;                     /* 0x1478  how far mGlow goes down */
    f32 mScale;                     /* 0x147C */
    s32 mObjectCount;               /* 0x1480 */
    s32 mRingPriority;              /* 0x1484  0: by their numbers */
    s32 mGlowPriority;              /* 0x1488  0: behind everything */
    Object* mObjects[kRings];       /* 0x148C */
    GXColor mColors[kRings];        /* 0x149C */
} LightRings;
CHECK_SIZEOF(LightRings, 0x14AC);
CHECK_OFFSETOF(LightRings, mWays, 0x538);

static void LightRingTurn(LightRings* self, s32 which, f32 step) {
    Prim* prim = self->mRings[which];
    Vec4* ahead = &gChannels[0].mCamera.mRow[2];
    Vec4 way = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4* points;
    Matrix matrix;

    if (prim != NULL) {
        prim->mBuffer ^= 1;
        points = prim->mPoints[prim->mBuffer];
        PSVEC4Scale(ahead, points, 1600000.0f);
        way.x = cosf(self->mAngles[which]);
        way.z = sinf(self->mAngles[which]);
        fn_7F22F07C(&matrix, &way, &lbl_7F493220);
        TransformSet(&matrix);
        TransformPoints(self->mWays[which], points + 1, kRingVectors);
        self->mAngles[which] += step;
        if (self->mAngles[which] > PI) {
            self->mAngles[which] -= 2.0f * PI;
        }
        if (self->mAngles[which] < -PI) {
            self->mAngles[which] += 2.0f * PI;
        }
    }
}

static void LightRingsHide(LightRings* self) {
    s32 i;

    if (self->mGlow != NULL) {
        self->mGlow->mFlags |= 0x3000;
    }
    if (self->mRings[0] != NULL) {
        self->mRings[0]->mFlags |= 0x3000;
    }
    if (self->mRings[1] != NULL) {
        self->mRings[1]->mFlags |= 0x3000;
    }
    if (self->mRings[2] != NULL) {
        self->mRings[2]->mFlags |= 0x3000;
    }
    if (self->mRings[3] != NULL) {
        self->mRings[3]->mFlags |= 0x3000;
    }
    for (i = 0; i < kRings; i++) {
        if (self->mObjects[i] != NULL) {
            self->mObjects[i]->mFlags |= 0x3000;
        }
    }
}

static void LightRingsShow(LightRings* self) {
    s32 i;

    if (self->mGlow != NULL) {
        self->mGlow->mFlags &= ~0x3000;
    }
    if (self->mRings[0] != NULL) {
        self->mRings[0]->mFlags &= ~0x3000;
    }
    if (self->mRings[1] != NULL) {
        self->mRings[1]->mFlags &= ~0x3000;
    }
    if (self->mRings[2] != NULL) {
        self->mRings[2]->mFlags &= ~0x3000;
    }
    if (self->mRings[3] != NULL) {
        self->mRings[3]->mFlags &= ~0x3000;
    }
    for (i = 0; i < kRings; i++) {
        if (self->mObjects[i] != NULL) {
            self->mObjects[i]->mFlags &= ~0x3000;
        }
    }
}

/* The last message first; returns whether it is hidden now. */
static s32 LightRingsMessages(LightRings* self) {
    s32 count;
    s32 isHidden = 0;
    Message* message;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            isHidden = 0;
            LightRingsShow(self);
            break;
        case 1:
            LightRingsHide(self);
            isHidden = 1;
            break;
        }
        message--;
    }
    return isHidden;
}

static void LightRingSetColor(Prim* prim, GXColor* color);

static void LightRingsUpdate(LightRings* self) {
    Channel* channel;
    s32 i;

    if (LightRingsMessages(self)) {
        ActorWait(self, self->mName);
        return;
    }
    for (i = 0; i < kRings; i++) {
        GXColor color = self->mColors[i];

        LightRingSetColor(self->mRings[i], &color);
    }
    if (!(self->mFlags & (kObjectsStill | kRingsStill))) {
        LightRingTurn(self, 0, PI / 65536.0f * self->mRingSpeeds[0] / 100.0f);
        LightRingTurn(self, 1, 2.0f * PI / 65536.0f * self->mRingSpeeds[1] / 100.0f);
        LightRingTurn(self, 2, 3.0f * PI / 65536.0f * self->mRingSpeeds[2] / 100.0f);
        LightRingTurn(self, 3, 4.0f * PI / 65536.0f * self->mRingSpeeds[3] / 100.0f);
    }
    channel = &gChannels[0];
    for (i = 0; i < kRings; i++) {
        if (!(self->mFlags & kObjectsStill)) {
            f32 angle;

            self->mObjectAngles[i] += PI / 65536.0f * self->mObjectSpeeds[i] / 100.0f;
            while (self->mObjectAngles[i] > PI) {
                self->mObjectAngles[i] -= 2.0f * PI;
            }
            while (self->mObjectAngles[i] < -PI) {
                self->mObjectAngles[i] += 2.0f * PI;
            }
            angle = self->mObjectAngles[i] + self->mObjectStarts[i];
            while (angle > PI) {
                angle -= 2.0f * PI;
            }
            while (angle < -PI) {
                angle += 2.0f * PI;
            }
            MatrixTurnY(&self->mMatrix, &self->mObjectMatrices[i], angle);
            PSVEC4Scale(&self->mObjectMatrices[i].mRow[0], &self->mObjectMatrices[i].mRow[0], self->mScale);
            PSVEC4Scale(&self->mObjectMatrices[i].mRow[1], &self->mObjectMatrices[i].mRow[1], self->mScale);
            PSVEC4Scale(&self->mObjectMatrices[i].mRow[2], &self->mObjectMatrices[i].mRow[2], self->mScale);
            self->mObjectMatrices[i].mRow[3] = self->mMatrix.mRow[3];
        }
        if (self->mFlags & kObjectsFollow) {
            self->mObjectMatrices[i].mRow[3] = channel->mCamera.mRow[3];
            self->mObjectMatrices[i].mRow[3].y = self->mPlace.y;
        }
    }
}

static void LightRingsEnd(LightRings* self) {
    s32 i;

    if (self->mGlow != NULL) {
        PrimDelete(self->mGlow);
    }
    if (self->mRings[0] != NULL) {
        PrimDelete(self->mRings[0]);
    }
    if (self->mRings[1] != NULL) {
        PrimDelete(self->mRings[1]);
    }
    if (self->mRings[2] != NULL) {
        PrimDelete(self->mRings[2]);
    }
    if (self->mRings[3] != NULL) {
        PrimDelete(self->mRings[3]);
    }
    for (i = 0; i < kRings; i++) {
        if (self->mObjects[i] != NULL) {
            ObjectHide(self->mObjects[i]);
            ObjectFree(self->mObjects[i]);
        }
    }
}

static f32 Max3(f32 a, f32 b, f32 c) {
    if (a > b) {
        return a > c ? a : c;
    }
    return b > c ? b : c;
}

static f32 Min3(f32 a, f32 b, f32 c) {
    if (a < b) {
        return a < c ? a : c;
    }
    return b < c ? b : c;
}

/* All but the first point, which isn't seen. */
static void LightRingSetColor(Prim* prim, GXColor* color) {
    s32 i;
    u8 a, b, g, r;
    PrimVertex* vertex;

    if (prim != NULL) {
        vertex = prim->mVertices[0];
        r = color->r;
        g = color->g;
        b = color->b;
        a = color->a;
        vertex++;
        for (i = 0; i < kRingVectors; i++) {
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
            vertex++;
        }
        memcpy(prim->mVertices[1], prim->mVertices[0], kRingPoints * sizeof(PrimVertex));
        DCFlushRange(prim->mVertices[0], kRingPoints * sizeof(PrimVertex));
        DCFlushRange(prim->mVertices[1], kRingPoints * sizeof(PrimVertex));
    }
}

/* A ring has two rows of points above each other, first the upper half of its picture, then the lower. */
static Prim* LightRingNew(LightRings* self, f32 distance, f32 low, f32 height, s16 angle, s32 which, s32 name, s32 color, s32 alpha,
                          s32 priority) {
    Angles turn;
    Vec4 edges[3];
    Texture* texture;
    Prim* prim;
    Vec4* points;
    PrimVertex* vertex;
    s32 i, k;

    turn = (Angles){0, angle, 0};
    edges[0] = (Vec4){0.0f, low * self->mScale + height * self->mScale, distance * self->mScale, 1.0f};
    edges[1] = (Vec4){0.0f, low * self->mScale + height / 2.0f * self->mScale, distance * self->mScale, 1.0f};
    edges[2] = (Vec4){0.0f, low * self->mScale, distance * self->mScale, 1.0f};
    texture = TextureFind(name);
    if (texture == NULL) {
        return NULL;
    }
    prim = PrimNew(0x4B0002, 1, kRingPoints, 0);
    if (prim == NULL) {
        return NULL;
    }
    prim->mFlags |= 0xE000;
    points = prim->mPoints[0];
    vertex = prim->mVertices[0];
    if (self->mRingPriority == 0) {
        prim->mPriority = -priority * 320;
    } else {
        prim->mPriority = self->mRingPriority;
    }
    prim->mParent = &self->mMatrix;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    *points = lbl_7F493220;
    points++;
    vertex->u = 0;
    vertex->v = 0;
    vertex->mFlags = 0x8FFF;
    vertex->q = 0;
    vertex->r = 0;
    vertex->g = 0;
    vertex->b = 0;
    vertex->a = 0;
    vertex++;
    turn.y = angle;
    for (i = 0; i < kSides; i++) {
        for (k = 0; k < kSteps; k++) {
            turn.y = 4096.0f * (k + i * 4) / 12.0f;
            TransformMake(&self->mPlace, &turn);
            TransformPoints(&edges[0], points, 2);
            TransformDirections(&edges[0], &self->mWays[which][(k + i * kSteps) * 2], 2);
            vertex->u = 4096.0f * (0.25f * k);
            vertex->v = 0;
            vertex->mFlags = k != 0 ? 0xFFF : 0x8FFF;
            vertex->q = 0x1000;
            vertex->r = color & 0xFF;
            vertex->g = color >> 8 & 0xFF;
            vertex->b = color >> 16 & 0xFF;
            vertex->a = alpha;
            vertex++;
            vertex->u = 4096.0f * (0.25f * k);
            vertex->v = 0x800;
            vertex->mFlags = k != 0 ? 0xFFF : 0x8FFF;
            vertex->q = 0x1000;
            vertex->r = color & 0xFF;
            vertex->g = color >> 8 & 0xFF;
            vertex->b = color >> 16 & 0xFF;
            vertex->a = alpha;
            vertex++;
            points += 2;
        }
    }
    turn.y = angle;
    turn = (Angles){0, angle, 0};
    for (i = 0; i < kSides; i++) {
        for (k = 0; k < kSteps; k++) {
            turn.y = 4096.0f * (k + i * 4) / 12.0f;
            TransformMake(&self->mPlace, &turn);
            TransformPoints(&edges[1], points, 2);
            TransformDirections(&edges[1], &self->mWays[which][(k + i * kSteps) * 2 + 2 * kSides * kSteps], 2);
            vertex->u = 4096.0f * (0.25f * k);
            vertex->v = 0x800;
            vertex->mFlags = k != 0 ? 0xFFF : 0x8FFF;
            vertex->q = 0x1000;
            vertex->r = color & 0xFF;
            vertex->g = color >> 8 & 0xFF;
            vertex->b = color >> 16 & 0xFF;
            vertex->a = alpha;
            vertex++;
            vertex->u = 4096.0f * (0.25f * k);
            vertex->v = 0x1000;
            vertex->mFlags = k != 0 ? 0xFFF : 0x8FFF;
            vertex->q = 0x1000;
            vertex->r = color & 0xFF;
            vertex->g = color >> 8 & 0xFF;
            vertex->b = color >> 16 & 0xFF;
            vertex->a = alpha;
            vertex++;
            points += 2;
        }
    }
    self->mAngles[which] = PI * angle / 2048.0f;
    memcpy(prim->mPoints[1], prim->mPoints[0], kRingPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kRingPoints * sizeof(PrimVertex));
    return prim;
}

/* From the top of a dome down to its rim: a quarter of a circle. */
static Vec4 sArc[4] = {{0.0f, 10000.0f, 0.0f, 1.0f}, {7071.068f, 8828.727f, 0.0f, 1.0f}, {10000.0f, 6000.0f, 0.0f, 1.0f},
                       {10000.0f, 0.0f, 0.0f, 1.0f}};

/* A dome in four pieces, each an eighth and an eighth, and eight pieces around it that fade out downwards. */
static s32 LightRingsMakeGlow(LightRings* self) {
    Angles turn = {0, 0, 0};
    Matrix matrix;
    Vec4 scale;
    Prim* prim;
    Vec4* points;
    PrimVertex* vertex;
    Vec4* arcs = (Vec4*)(gScratchpad + 0xBD0);
    Texture* texture;
    s32 i, k, m;

    scale = (Vec4){self->mScale, self->mScale, self->mScale, 0.0f};
    texture = TextureFind(0);
    prim = self->mGlow = PrimNew(0x490002, kGlowPieces, kGlowPoints, 0);
    points = prim->mPoints[0];
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    prim->mParent = &self->mMatrix;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    if (self->mGlowPriority == 0) {
        prim->mPriority = -1000000;
    } else {
        prim->mPriority = self->mGlowPriority;
    }
    vertex = prim->mVertices[0];
    for (i = 0; i < kDomes; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->mFlags = 0x8FFF;
        vertex->q = 0;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
        for (k = 0; k < kGlowPoints - 1; k++) {
            vertex->u = 0;
            vertex->v = 0;
            vertex->mFlags = (k < 2 || k == 5 || k == 6) ? 0x8FFF : 0xFFF;
            vertex->q = 0x1000;
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = 0x80;
            vertex++;
        }
        points[0] = lbl_7F493220;
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        fn_7F22EFC8(&matrix, &matrix, &scale);
        TransformSet(&matrix);
        TransformPoints(&sArc[0], &arcs[0], 3);
        turn.y += 0x200;
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        fn_7F22EFC8(&matrix, &matrix, &scale);
        TransformSet(&matrix);
        TransformPoints(&sArc[1], &arcs[3], 2);
        turn.y += 0x200;
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        fn_7F22EFC8(&matrix, &matrix, &scale);
        TransformSet(&matrix);
        TransformPoints(&sArc[1], &arcs[5], 2);
        points[1] = arcs[0];
        points[2] = arcs[5];
        points[3] = arcs[1];
        points[4] = arcs[4];
        points[5] = arcs[2];
        points[6] = arcs[5];
        points[7] = arcs[4];
        points[8] = arcs[6];
        self->mBoxes[i][0].x = Max3(arcs[2].x, arcs[6].x, arcs[0].x);
        self->mBoxes[i][0].y = arcs[0].y;
        self->mBoxes[i][0].z = Max3(arcs[2].z, arcs[6].z, arcs[0].z);
        self->mBoxes[i][0].w = 1.0f;
        self->mBoxes[i][1].x = Min3(arcs[2].x, arcs[6].x, arcs[0].x);
        self->mBoxes[i][1].y = arcs[4].y;
        self->mBoxes[i][1].z = Min3(arcs[2].z, arcs[6].z, arcs[0].z);
        self->mBoxes[i][1].w = 1.0f;
        points += kGlowPoints;
    }
    turn.y = 0;
    for (i = 0; i < kSkirts; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->mFlags = 0x8FFF;
        vertex->q = 0;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
        for (m = 0; m < kGlowPoints - 1; m++) {
            vertex->u = 0;
            vertex->v = 0;
            vertex->mFlags = m < 2 ? 0x8FFF : 0xFFF;
            vertex->q = 0x1000;
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = m >= 2 ? 0x80 : 0;
            vertex++;
        }
        points[0] = lbl_7F493220;
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        fn_7F22EFC8(&matrix, &matrix, &scale);
        TransformSet(&matrix);
        TransformPoints(&sArc[2], &arcs[0], 2);
        turn.y += 0x200;
        TransformMake(&lbl_7F493220, &turn);
        TransformGet2(&matrix);
        fn_7F22EFC8(&matrix, &matrix, &scale);
        TransformSet(&matrix);
        TransformPoints(&sArc[2], &arcs[2], 2);
        points[1] = arcs[1];
        points[2] = arcs[3];
        points[3] = arcs[0];
        points[4] = arcs[2];
        points[5] = arcs[0];
        points[6] = arcs[2];
        points[7] = arcs[0];
        points[8] = arcs[2];
        self->mBoxes[kDomes + i][0].x = arcs[0].x > arcs[2].x ? arcs[0].x : arcs[2].x;
        self->mBoxes[kDomes + i][0].y = arcs[1].y;
        self->mBoxes[kDomes + i][0].z = arcs[0].z > arcs[2].z ? arcs[0].z : arcs[2].z;
        self->mBoxes[kDomes + i][0].w = 1.0f;
        self->mBoxes[kDomes + i][1].x = arcs[0].x > arcs[2].x ? arcs[2].x : arcs[0].x;
        self->mBoxes[kDomes + i][1].y = arcs[0].y;
        self->mBoxes[kDomes + i][1].z = arcs[0].z > arcs[2].z ? arcs[2].z : arcs[0].z;
        self->mBoxes[kDomes + i][1].w = 1.0f;
        points[1].y = points[3].y - self->mDepth * self->mScale;
        points[2].y = points[4].y - self->mDepth * self->mScale;
        self->mBoxes[kDomes + i][0].y = points[1].y > points[3].y ? points[1].y : points[3].y;
        self->mBoxes[kDomes + i][1].y = points[1].y > points[3].y ? points[3].y : points[1].y;
        points += kGlowPoints;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kGlowPieces * kGlowPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kGlowPieces * kGlowPoints * sizeof(PrimVertex));
    return 0;
}

static void LightRingsReadScript(LightRings* self) {
    if (ScriptFind('c') != NULL) {
        self->mRed = ScriptNextNumber();
        self->mGreen = ScriptNextNumber();
        self->mBlue = ScriptNextNumber();
    } else {
        self->mRed = 130;
        self->mGreen = 200;
        self->mBlue = 250;
    }
    if (ScriptFind('p') != NULL) {
        self->mPlace.x = ScriptNextNumber();
        self->mPlace.y = ScriptNextNumber();
        self->mPlace.z = ScriptNextNumber();
        self->mPlace.w = 1.0f;
    } else {
        self->mPlace.x = 0.0f;
        self->mPlace.y = 0.0f;
        self->mPlace.z = 0.0f;
        self->mPlace.w = 1.0f;
    }
    self->mDepth = ScriptNumber('b', 6000);
    self->mScale = ScriptNumber('l', 110);
    self->mFlags = ScriptNumber('f', 0);
    self->mRingPriority = ScriptNumber('r', 0);
    self->mGlowPriority = ScriptNumber('u', 0);
}

static Object* LightRingsNewObject(s32 model, Matrix* parent, Lighting* lighting) {
    Object* object;
    Model* file = ResourceGet(ResourceId(model, 'k'));

    if (file == NULL) {
        return NULL;
    }
    object = ObjectNew(file, 4, 0);
    if (object == NULL) {
        return NULL;
    }
    if (ObjectShow(object) < 0) {
        return NULL;
    }
    if (parent != NULL) {
        object->mParent = parent;
    }
    object->mFlags |= 0x3000;
    if (lighting != NULL) {
        ObjectSetLighting(object, lighting);
    }
    return object;
}

static s32 LightRingsInit(LightRings* self) {
    s32 i;
    s32 texture;
    s32 color;
    s32 red;
    s32 alpha;

    self->mRingPriority = 0;
    self->mGlowPriority = 0;
    LightRingsReadScript(self);
    if (!(self->mFlags & kNoGlow)) {
        if (LightRingsMakeGlow(self)) {
            return -1;
        }
    }
    self->mMatrix = kIdentity;
    self->mMatrix.mRow[3] = self->mPlace;
    self->mRingCount = ScriptNumber('t', 0);
    for (i = 0; i < self->mRingCount; i++) {
        texture = ScriptNextNumber();
        red = ScriptNextNumber();
        color = red | ScriptNextNumber() << 8;
        color |= ScriptNextNumber() << 16;
        alpha = ScriptNextNumber();
        self->mRingSpeeds[i] = ScriptNextNumber();
        self->mColors[i].r = color;
        self->mColors[i].g = color >> 8 & 0xFF;
        self->mColors[i].b = color >> 16 & 0xFF;
        self->mColors[i].a = alpha;
        if (texture != kNoTexture) {
            self->mRings[i] = LightRingNew(self, 9600.0f - 800.0f * i, i < 2 ? 500.0f : 300.0f, 10000.0f, 0, i, texture, color, alpha,
                                           i * 100);
            LightRingTurn(self, i, i * 4096 / 3);
        }
    }
    self->mObjectCount = 0;         /* so there are none, though all is there for them */
    for (i = 0; i < self->mObjectCount; i++) {
        PSVEC4Scale(&self->mMatrix.mRow[0], &self->mObjectMatrices[i].mRow[0], self->mScale);
        PSVEC4Scale(&self->mMatrix.mRow[1], &self->mObjectMatrices[i].mRow[1], self->mScale);
        PSVEC4Scale(&self->mMatrix.mRow[2], &self->mObjectMatrices[i].mRow[2], self->mScale);
        self->mObjectMatrices[i].mRow[3] = self->mPlace;
        self->mObjects[i] = LightRingsNewObject(ScriptNextNumber(), &self->mObjectMatrices[i], &self->mLightings[i]);
        if (self->mObjects[i] != NULL) {
            self->mObjects[i]->mGroups = self->mMaps;
            self->mLightings[i].mColors[3].x = ScriptNextNumber();
            self->mLightings[i].mColors[3].y = ScriptNextNumber();
            self->mLightings[i].mColors[3].z = ScriptNextNumber();
            self->mObjectSpeeds[i] = ScriptNextNumber();
            self->mObjectStarts[i] = ScriptNextNumber() / 10000.0f;
        }
    }
    return 0;
}

void* NewLightRings(s32 name, s32 maps) {
    LightRings* self = ActorNew(9, 0x2000, sizeof(LightRings), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LightRingsUpdate, (ActorFunc)LightRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMaps = maps;
        if (LightRingsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    LightRingsShow(self);
    return self;
}
