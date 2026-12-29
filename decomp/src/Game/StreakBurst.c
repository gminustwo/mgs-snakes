#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/StreakBurst.h"
#include "Runtime/String.h"

enum { kStreaks = 16 };

typedef struct StreakBurst {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Matrix mMatrix;                 /* 0x020 */
    Prim* mPrim;                    /* 0x060 */
    Vec4 mLines[kStreaks][2];       /* 0x064  the ends, with the speed in the second one's w */
    Vec4 mSpeeds[kStreaks];         /* 0x264  a frame */
    u8 x364_[8];
    f32 mAge;                       /* 0x36C  up to 40 */
} StreakBurst;
CHECK_SIZEOF(StreakBurst, 0x370);

/* The four corners of a line as wide as this at its ends, as the camera sees it. */
static void StreakCorners(Vec4* corners, Vec4* from, Vec4* to, f32 width, f32 widthFrom) {
    Vec4 a, b, way, sideA, sideB;

    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(from, &a, 1);
    TransformPoints(to, &b, 1);
    way.x = b.y * a.w - a.y * b.w;
    way.y = a.x * b.w - b.x * a.w;
    way.z = 0.0f;
    way.w = 0.0f;
    VecNormalize(&way, &way);
    a.x = -way.y;
    a.y = way.x;
    a.z = 0.0f;
    a.w = 0.0f;
    TransformSet(&gChannels[0].mCamera);
    TransformDirections(&way, &sideB, 1);
    TransformDirections(&a, &sideA, 1);
    PSVEC4Scale(&sideB, &a, widthFrom);
    PSVEC4Scale(&sideA, &b, widthFrom);
    PSVEC4Add(to, &a, &corners[0]);
    PSVEC4Subtract(to, &a, &corners[1]);
    PSVEC4Scale(&sideB, &a, width);
    PSVEC4Scale(&sideA, &b, width);
    PSVEC4Add(from, &a, &corners[2]);
    PSVEC4Subtract(from, &a, &corners[3]);
}

static void StreakBurstUpdate(StreakBurst* self) {
    Vec4 middle, place;
    Vec4 step;
    Vec4* points;
    PrimVertex* vertex;
    s32 alpha, i;
    f32 life;

    life = self->mAge / 40.0f;
    life = 1.0f - life;
    life *= life;
    alpha = 128.0f * life;
    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    middle.x = 0.0f;
    middle.y = 0.0f;
    middle.z = 0.0f;
    middle.w = 1.0f;
    MatrixApply(&self->mMatrix, &middle, &place);
    for (i = 0; i < kStreaks; i++) {
        StreakCorners(points, &self->mLines[i][0], &self->mLines[i][1], self->mLines[i][1].w / 20.0f, self->mLines[i][1].w / 30.0f);
        PSVEC4Scale(&self->mSpeeds[i], &step, lbl_7F47E5D0);
        PSVEC4Add(&self->mLines[i][1], &step, &self->mLines[i][1]);
        PSVEC4Scale(&self->mSpeeds[i], &step, 0.5f);
        PSVEC4Scale(&step, &step, lbl_7F47E5D0);
        PSVEC4Add(&self->mLines[i][0], &step, &self->mLines[i][0]);
        self->mSpeeds[i].x -= lbl_7F47E5D0 * (self->mSpeeds[i].x - 0.7f * self->mSpeeds[i].x);
        self->mSpeeds[i].y -= lbl_7F47E5D0 * (self->mSpeeds[i].y - 0.7f * self->mSpeeds[i].y);
        self->mSpeeds[i].z -= lbl_7F47E5D0 * (self->mSpeeds[i].z - 0.7f * self->mSpeeds[i].z);
        vertex[0].r = 150;
        vertex[0].g = 120;
        vertex[0].b = 40;
        vertex[0].a = alpha;
        vertex[1].r = 150;
        vertex[1].g = 120;
        vertex[1].b = 40;
        vertex[1].a = alpha;
        vertex[2].r = 150;
        vertex[2].g = 120;
        vertex[2].b = 40;
        vertex[2].a = alpha;
        vertex[3].r = 150;
        vertex[3].g = 120;
        vertex[3].b = 40;
        vertex[3].a = alpha;
        points += 4;
        vertex += 4;
    }
    self->mPrim->mFlags &= ~0x3000;
    self->mAge += 5.0f * lbl_7F47E5D0;
    if (self->mAge > 40.0f) {
        ActorEnd(self);
    }
}

static void StreakBurstEnd(StreakBurst* self) {
    PrimDelete(self->mPrim);
}

static s32 StreakBurstInit(StreakBurst* self, const Matrix* at) {
    void* texture;
    Prim* prim;
    PrimVertex* vertex;
    Vec4* points;
    s32 buffer, i;
    f32 low = 0.0f;
    f32 high = 4096.0f;

    self->mMatrix = *at;
    texture = TextureFind(0xAA773D);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4 * kStreaks, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        vertex = prim->mVertices[buffer];
        points = prim->mPoints[buffer];
        for (i = 0; i < 4 * kStreaks; i += 4) {
            rand();
            points[0] = points[1] = points[2] = points[3] = lbl_7F493220;
            vertex[0].r = 0x80;
            vertex[0].g = 0x80;
            vertex[0].b = 0x80;
            vertex[0].a = 0x80;
            vertex[1].r = 0x80;
            vertex[1].g = 0x80;
            vertex[1].b = 0x80;
            vertex[1].a = 0x80;
            vertex[2].r = 0x80;
            vertex[2].g = 0x80;
            vertex[2].b = 0x80;
            vertex[2].a = 0;
            vertex[3].r = 0x80;
            vertex[3].g = 0x80;
            vertex[3].b = 0x80;
            vertex[3].a = 0;
            vertex[0].u = low;
            vertex[0].v = low;
            vertex[0].q = 0x1000;
            vertex[1].u = high;
            vertex[1].v = low;
            vertex[1].q = 0x1000;
            vertex[2].u = low;
            vertex[2].v = high;
            vertex[2].q = 0x1000;
            vertex[3].u = high;
            vertex[3].v = high;
            vertex[3].q = 0x1000;
            vertex[0].mFlags = 0x8FFF;
            vertex[1].mFlags = 0x8FFF;
            vertex[2].mFlags = 0xFFF;
            vertex[3].mFlags = 0xFFF;
            points += 4;
            vertex += 4;
        }
    }
    prim->mFlags |= 0x3000;
    for (i = 0; i < kStreaks; i++) {
        static const Vec4 kUp = {0.0f, 1.0f, 0.0f, 1.0f};
        Matrix turn;
        Vec4 way;
        s32 pitch, yaw;
        f32 speed;

        pitch = (rand() >> 7) & 0x1FFFF;
        yaw = (rand() >> 3) & 0x1FFFF;
        speed = 32768.0f / (pitch + 64);
        PSVEC4Scale(&kUp, &way, speed);
        way.w = 1.0f;
        PSMTX44Identity(&turn);
        MatrixTurnX(&turn, &turn, TurnToRadians(pitch));
        MatrixTurnY(&turn, &turn, TurnToRadians(yaw));
        self->mLines[i][0].x = 0.0f;
        self->mLines[i][0].y = 0.0f;
        self->mLines[i][0].z = 0.0f;
        self->mLines[i][0].w = 1.0f;
        MatrixApply(&turn, &way, &self->mLines[i][1]);
        TransformSet(&self->mMatrix);
        TransformDirections(&self->mLines[i][1], &self->mSpeeds[i], 1);
        TransformPoints(self->mLines[i], self->mLines[i], 2);
        self->mLines[i][1].w = speed;
        self->mSpeeds[i].w = speed;
    }
    return 0;
}

void* NewStreakBurst(const Matrix* at) {
    StreakBurst* self = ActorNew(9, 0x2000, sizeof(StreakBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreakBurstUpdate, (ActorFunc)StreakBurstEnd);
        if (StreakBurstInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
