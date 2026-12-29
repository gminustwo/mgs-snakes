#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/FoamPatches.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Square patches on the water around a place: they spread, drift off and fade. Each is drawn twice, the second time darkening what is
   below it, a little farther along its way. */

enum { kPatches = 16, kPortions = 1 };       /* PointWake has several portions */

typedef struct FoamPatches {
    Actor mActor;                   /* 0x000 */
    Vec4 mCenter;                   /* 0x030 */
    f32 mRadius;                    /* 0x040  they begin so far from there at most */
    s32 mFrames;                    /* 0x044  no new ones after these */
    s32 mWaitLeast, mWaitMost;      /* 0x048  frames between new ones */
    f32 mSize, mSizeMost;           /* 0x050 */
    u16 mWait;                      /* 0x058 */
    u16 mCount;                     /* 0x05A  new ones at a time */
    s32 mAge;                       /* 0x05C */
    s32 mNext;                      /* 0x060  which patch is used next */
    u8 x64_[4];
    Vec4 mAt;                       /* 0x068  somewhere around the center, another place in every frame */
    Vec4 mBefore;                   /* 0x078 */
    Vec4 mSpeeds[kPatches][4];      /* 0x088  of the corners */
    Prim* mLight;                   /* 0x488 */
    Prim* mShade;                   /* 0x48C */
} FoamPatches;
CHECK_SIZEOF(FoamPatches, 0x490);

static void FoamPatchesAdd(FoamPatches* self, const Vec4* at, const Vec4* way, s32 buffer, f32 size) {
    Vec4 ahead, side, across, front, back;
    Vec4* shadePoints;
    Vec4 place;
    Prim* light;
    Prim* shade;
    Vec4* points;
    f32 turn;
    Vec4* speeds;
    PrimVertex* vertices;
    PrimVertex* shadeVertices;
    s32 first, alpha;

    place = *at;
    ahead = *way;
    if (size > self->mSizeMost) {
        size = self->mSizeMost;
    }
    light = self->mLight;
    shade = self->mShade;
    turn = RandomBothWays();
    side.x = ahead.x - turn * ahead.z;
    side.y = 0.0f;
    side.z = turn * ahead.x + ahead.z;
    side.w = 1.0f;
    VecNormalize(&side, &side);
    PSVEC4Scale(&side, &side, 0.75f * size);
    across.x = 0.5f * -side.z;
    across.y = 0.0f;
    across.z = 0.5f * side.x;
    front.x = side.x + across.x;
    front.y = 0.0f;
    front.z = side.z + across.z;
    back.x = side.x - across.x;
    back.y = 0.0f;
    back.z = side.z - across.z;
    PSVEC4Scale(&across, &across, 0.25f);
    points = light->mPoints[buffer];
    shadePoints = shade->mPoints[buffer];
    vertices = light->mVertices[buffer];
    shadeVertices = shade->mVertices[buffer];
    speeds = self->mSpeeds[0];
    first = self->mNext * 4;
    self->mNext++;
    self->mNext = self->mNext < kPatches ? self->mNext : 0;
    points += first;
    shadePoints += first;
    speeds += first;
    vertices += first;
    shadeVertices += first;
    PSVEC4Scale(&front, &speeds[0], 0.06f);
    PSVEC4Scale(&front, &speeds[1], 0.1f);
    PSVEC4Scale(&back, &speeds[2], 0.06f);
    PSVEC4Scale(&back, &speeds[3], 0.1f);
    alpha = 32.0f * (0.5f + 0.5f * size / self->mSizeMost);
    vertices[0].a = alpha;
    vertices[1].a = alpha;
    vertices[2].a = alpha;
    vertices[3].a = alpha;
    shadeVertices[0].a = alpha;
    shadeVertices[1].a = alpha;
    shadeVertices[2].a = alpha;
    shadeVertices[3].a = alpha;
    side.x = place.x;
    side.y = lbl_80556DEC;
    side.z = place.z;
    PSVEC4Add(&side, &across, &points[0]);
    PSVEC4Add(&points[0], &front, &points[0]);
    shadePoints[0] = points[0];
    PSVEC4Add(&side, &across, &points[1]);
    PSVEC4Add(&points[1], &front, &points[1]);
    shadePoints[1] = points[1];
    PSVEC4Subtract(&side, &across, &points[2]);
    PSVEC4Add(&points[2], &back, &points[2]);
    shadePoints[2] = points[2];
    PSVEC4Subtract(&side, &across, &points[3]);
    PSVEC4Add(&points[3], &back, &points[3]);
    shadePoints[3] = points[3];
}

static void FoamPatchesUpdate(FoamPatches* self) {
    Vec4* points;
    Vec4* speed;
    Vec4* shadePoint;
    Vec4* at;
    Vec4* point;
    Vec4* shadePoints;
    Prim* light = self->mLight;
    Vec4* before;
    Prim* shade = self->mShade;
    PrimVertex* vertex;
    PrimVertex* vertices;
    PrimVertex* shadeVertices;
    Vec4* pointsBefore;
    PrimVertex* verticesBefore;
    Vec4 way;
    s32 i, k, age, buffer;

    PrimUseTexture(light, gTextureSet);
    PrimUseTexture(shade, gTextureSet);
    light->mHidden &= ~0x3000;
    shade->mHidden &= ~0x3000;
    speed = self->mSpeeds[0];
    light->mBuffer ^= 1;
    shade->mBuffer ^= 1;
    buffer = light->mBuffer;
    age = self->mAge;
    points = light->mPoints[buffer];
    shadePoints = shade->mPoints[buffer];
    pointsBefore = light->mPoints[1 - buffer];
    vertices = light->mVertices[buffer];
    shadeVertices = shade->mVertices[buffer];
    verticesBefore = light->mVertices[1 - buffer];
    for (k = 0; k < kPortions; k++) {
        memcpy(points, pointsBefore, kPatches * 4 * sizeof(Vec4));
        memcpy(vertices, verticesBefore, kPatches * 4 * sizeof(PrimVertex));
        point = points;
        shadePoint = shadePoints;
        vertex = vertices;
        for (i = 0; i < kPatches; i++) {
            if (vertex->a != 0) {
                if ((age & 1) == 0) {
                    vertex[0].a--;
                    vertex[1].a--;
                    vertex[2].a--;
                    vertex[3].a--;
                    vertex += 4;
                } else {
                    vertex += 4;
                }
                PSVEC4Scale(speed, &way, 2.0f);
                point[0].x += speed[0].x;
                point[0].y = lbl_80556DEC;
                point[0].z += speed[0].z;
                PSVEC4Add(&point[0], &way, &shadePoint[0]);
                point[1].x += speed[1].x;
                point[1].y = lbl_80556DEC;
                point[1].z += speed[1].z;
                PSVEC4Add(&point[1], &way, &shadePoint[1]);
                point[2].x += speed[2].x;
                point[2].y = lbl_80556DEC;
                point[2].z += speed[2].z;
                PSVEC4Add(&point[2], &way, &shadePoint[2]);
                point[3].x += speed[3].x;
                point[3].y = lbl_80556DEC;
                point[3].z += speed[3].z;
                PSVEC4Add(&point[3], &way, &shadePoint[3]);
                shadePoint += 4;
                point += 4;
                speed += 4;
            } else {
                vertex += 4;
                speed += 4;
                point[1] = point[0];
                point[2] = point[0];
                point[3] = point[0];
                shadePoint[0] = point[0];
                shadePoint[1] = point[0];
                shadePoint[2] = point[0];
                shadePoint[3] = point[0];
                point += 4;
                shadePoint += 4;
            }
            age++;
        }
        memcpy(shadeVertices, vertices, kPatches * 4 * sizeof(PrimVertex));
        points += kPatches * 4;
        shadePoints += kPatches * 4;
        pointsBefore += kPatches * 4;
        vertices += kPatches * 4;
        shadeVertices += kPatches * 4;
        verticesBefore += kPatches * 4;
    }
    {
        s32 angle = rand() & 0xFFF;
        f32 radius = self->mRadius * Random01();
        Vec4 place;

        place.x = radius * fn_7F22F6C4(angle) + self->mCenter.x;
        place.y = lbl_80556DEC;
        place.z = radius * fn_7F22F6C4(angle + 0x400) + self->mCenter.z;
        place.w = 1.0f;
        self->mAt = place;
    }
    at = &self->mAt;
    before = &self->mBefore;
    self->mAge++;
    if (self->mAge < self->mFrames) {
        for (i = 0; i < self->mCount; i++) {
            PSVEC4Subtract(at, before, &way);
            *before = *at;
            if (self->mWait == 0) {
                f32 turn = 6.2831874f * Random01();

                way.x = sinf(turn);
                way.y = 0.0f;
                way.z = cosf(turn);
                FoamPatchesAdd(self, at, &way, buffer, 0.75f * self->mSize + 0.25f * (self->mSize * Random01()));
            }
        }
    } else if (self->mAge >= self->mFrames + 120) {
        ActorEnd(self);
    }
    if (self->mWait == 0) {
        self->mWait = self->mWaitLeast + rand() % (self->mWaitMost - self->mWaitLeast + 1);
    } else {
        self->mWait--;
    }
}

static void FoamPatchesEnd(FoamPatches* self) {
    self->mLight = fn_7F1C6BB4(self->mLight);
    self->mShade = fn_7F1C6BB4(self->mShade);
}

static void FoamPatchesMakePrim(FoamPatches* self, Prim* prim, Texture* texture, s32 isShade) {
    Vec4* points;
    PrimVertex* vertices;
    Vec4* point;
    PrimVertex* vertex;
    Vec4* points1;
    PrimVertex* vertices1;
    s32 i;

    PrimSetTexture(prim, texture);
    if (isShade) {
        prim->mPriority = -3000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 3000;
        prim->mAlpha = 0x48;
    }
    prim->mBuffer = 0;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    points1 = prim->mPoints[1];
    vertices1 = prim->mVertices[1];
    point = points;
    vertex = vertices;
    for (i = 0; i < kPatches; i++) {
        *point++ = lbl_7F493220;
        *point++ = lbl_7F493220;
        *point++ = lbl_7F493220;
        *point++ = lbl_7F493220;
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = 0x60;
        vertex->g = 0x60;
        vertex->b = 0x60;
        vertex->a = 0;
        vertex++;
        vertex->u = 0x1000;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = 0x60;
        vertex->g = 0x60;
        vertex->b = 0x60;
        vertex->a = 0;
        vertex++;
        vertex->u = 0;
        vertex->v = 0x1000;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0x60;
        vertex->g = 0x60;
        vertex->b = 0x60;
        vertex->a = 0;
        vertex++;
        vertex->u = 0x1000;
        vertex->v = 0x1000;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0x60;
        vertex->g = 0x60;
        vertex->b = 0x60;
        vertex->a = 0;
        vertex++;
    }
    memcpy(points1, points, kPatches * 4 * sizeof(Vec4));
    memcpy(vertices1, vertices, kPatches * 4 * sizeof(PrimVertex));
}

static s32 FoamPatchesInit(FoamPatches* self) {
    Texture* texture = TextureFind(0xC4C645);
    Prim* prim;

    if ((prim = self->mLight = PrimNew(0xB0002, 1, kPatches * 4, 0)) == NULL) {
        return -1;
    }
    FoamPatchesMakePrim(self, prim, texture, 0);
    if ((prim = self->mShade = PrimNew(0xB0002, 1, kPatches * 4, 0)) == NULL) {
        return -1;
    }
    FoamPatchesMakePrim(self, prim, texture, 1);
    self->mAge = 0;
    self->mNext = 0;
    self->mWait = self->mWaitLeast + rand() % (self->mWaitMost - self->mWaitLeast + 1);
    return 0;
}

void* NewFoamPatches(Vec4* at, f32 radius, s32 frames, s32 count, s32 waitLeast, s32 waitMost, f32 size, f32 sizeMost) {
    FoamPatches* self = ActorNew(9, kActorNoLowMemory, sizeof(FoamPatches), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FoamPatchesUpdate, (ActorFunc)FoamPatchesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCenter = *at;
        self->mCenter.y = lbl_80556DEC;
        self->mRadius = radius;
        self->mFrames = frames;
        self->mCount = count;
        self->mWaitLeast = waitLeast;
        self->mWaitMost = waitMost;
        self->mSize = size;
        self->mSizeMost = sizeMost;
        if (FoamPatchesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
