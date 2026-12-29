#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blood.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* Blood that sprays from a wound: five groups of sixteen pictures, each made four frames after the one before. They spread and fall for a
   third of a second, and now and then some of it hits a wall. */

enum { kGroups = 5, kGroupQuads = 16, kFrames = 20 };

typedef struct BloodSpray {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    const Matrix* mPart;            /* 0x34  of the body; it may move */
    Vec4 mWay;                      /* 0x38  where the blood goes, seen from the part */
    Vec4 mPlace;                    /* 0x48  the wound, the same */
    s32 mAge;                       /* 0x58  frames */
    s32 mLeft;                      /* 0x5C  frames */
    s32 mMap;                       /* 0x60 */
    s32 x64_;
    s32 mWaits[kGroups];            /* 0x68  below 0: the group isn't there yet */
} BloodSpray;
CHECK_SIZEOF(BloodSpray, 0x7C);

/* A quad's corners. Their w isn't needed for drawing: the first three hold how far the whole quad moves in a frame, x, y and z. */
static void BloodSprayMakeGroup(BloodSpray* self, Vec4* points, s32 first) {
    Vec4 place;
    Vec4 way;
    Vec4 side;
    Angles angles;
    Angles turn;
    Vec4* p0;
    Vec4* p1;
    Vec4* p2;
    Vec4* p3;
    s32 i;

    TransformSet((Matrix*)self->mPart);
    TransformDirections(&self->mWay, &way, 1);
    TransformPoints(&self->mPlace, &place, 1);
    fn_7F1C6BF4(&lbl_7F493220, &way, &angles);
    p0 = points;
    p1 = points + 1;
    p2 = points + 2;
    p3 = points + 3;
    for (i = 0; i < kGroupQuads; i++) {
        turn.x = angles.x + (Random() & 0xFF) - 0x80;
        turn.y = angles.y + (Random() & 0xFF) - 0x80;
        turn.z = Random() & 0xFFF;
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = 150.0f - 135.0f * Random01();
        side.x = 0.7f * (150.0f - 135.0f * Random01());
        side.y = 0.7f * (150.0f - 135.0f * Random01());
        side.z = 0.0f;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&way, &way, 1);
        TransformDirections(&side, &side, 1);
        *p0 = place;
        *p1 = *p0;
        *p2 = *p0;
        *p3 = *p0;
        p0->w = way.x;
        p1->w = way.y;
        p2->w = way.z;
        p0->x += way.x + side.x;
        p0->y += way.y + side.y;
        p0->z += way.z + side.z;
        p1->x += way.x - side.x;
        p1->y += way.y - side.y;
        p1->z += way.z - side.z;
        way.x /= 0.2f;
        way.y /= 0.2f;
        way.z /= 0.2f;
        p2->x += way.x + side.x;
        p2->y += way.y + side.y;
        p2->z += way.z + side.z;
        p3->x += way.x - side.x;
        p3->y += way.y - side.y;
        p3->z += way.z - side.z;
        p0 += 4;
        p1 += 4;
        p2 += 4;
        p3 += 4;
    }
}

static void BloodSprayUpdate(BloodSpray* self) {
    Vec4 way;
    Vec4 place;
    Angles angles;
    Vec4* p0;
    Vec4* p1;
    Vec4* p2;
    Vec4* p3;
    PrimVertex* vertex;
    s32 i;
    s32* wait;
    s32 alpha;
    s32 k;
    s32 buffer;

    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    alpha = self->mLeft * 64 / kFrames;
    buffer = self->mPrim->mBuffer;
    if (alpha < 0) {
        alpha = 0;
    }
    memcpy(self->mPrim->mPoints[buffer], self->mPrim->mPoints[1 - buffer], kGroups * kGroupQuads * 4 * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[buffer], self->mPrim->mVertices[1 - buffer], kGroups * kGroupQuads * 4 * sizeof(PrimVertex));
    p3 = self->mPrim->mPoints[buffer];
    vertex = self->mPrim->mVertices[buffer];
    p0 = p3;
    p1 = p3 + 1;
    p2 = p3 + 2;
    p3 += 3;
    wait = self->mWaits;
    for (i = 0; i < kGroups; i++, wait++) {
        if (*wait >= 0) {
            for (k = 0; k < kGroupQuads; k++) {
                p0->x += p0->w;
                p0->y += p1->w;
                p0->z += p2->w;
                p1->x += p0->w;
                p1->y += p1->w;
                p1->z += p2->w;
                p2->x += p0->w;
                p2->y += p1->w;
                p2->z += p2->w;
                p3->x += p0->w;
                p3->y += p1->w;
                p3->z += p2->w;
                p1->w += kGravity;
                vertex[0].a = alpha;
                vertex[1].a = alpha;
                vertex[2].a = alpha;
                vertex[3].a = alpha;
                p0 += 4;
                p1 += 4;
                p2 += 4;
                p3 += 4;
                vertex += 4;
            }
        } else {
            if (i == self->mAge / 4 * 4) {      /* meant to be % (a guess): so only the first and the last one start */
                *wait = 0;
                BloodSprayMakeGroup(self, p0, i * kGroupQuads * 4);
            }
            p0 += kGroupQuads * 4;
            p1 += kGroupQuads * 4;
            p2 += kGroupQuads * 4;
            p3 += kGroupQuads * 4;
            vertex += kGroupQuads * 4;
        }
    }
    if (self->mLeft % 10 == 0) {
        TransformSet((Matrix*)self->mPart);
        TransformDirections(&self->mWay, &way, 1);
        TransformPoints(&self->mPlace, &place, 1);
        fn_7F1C6BF4(&lbl_7F493220, &way, &angles);
        angles.x += Random() & 0x3FF;
        angles.y += (Random() & 0xFF) - 0x80;
        angles.z += (Random() & 0xFF) - 0x80;
        fn_7F1E8728(&place, &angles, self->mMap);
    }
    if (self->mLeft < 0) {
        ActorEnd(self);
    }
    self->mLeft--;
    self->mAge++;
}

static void BloodSprayEnd(BloodSpray* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BloodSprayMakePrim(BloodSpray* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    vertex = prim->mVertices[0];
    for (i = 0; i < kGroups; i++) {
        for (k = 0; k < kGroupQuads; k++) {
            vertex[0].u = 0;
            vertex[0].v = 0;
            vertex[0].q = 0x1000;
            vertex[0].mFlags = 0x8FFF;
            vertex[0].r = 0x10;
            vertex[0].g = 0;
            vertex[0].b = 0;
            vertex[0].a = 0;
            vertex[1].u = 0x1000;
            vertex[1].v = 0;
            vertex[1].q = 0x1000;
            vertex[1].mFlags = 0x8FFF;
            vertex[1].r = 0x10;
            vertex[1].g = 0;
            vertex[1].b = 0;
            vertex[1].a = 0;
            vertex[2].u = 0;
            vertex[2].v = 0x1000;
            vertex[2].q = 0x1000;
            vertex[2].mFlags = 0xFFF;
            vertex[2].r = 0x10;
            vertex[2].g = 0;
            vertex[2].b = 0;
            vertex[2].a = 0;
            vertex[3].u = 0x1000;
            vertex[3].v = 0x1000;
            vertex[3].q = 0x1000;
            vertex[3].mFlags = 0xFFF;
            vertex[3].r = 0x10;
            vertex[3].g = 0;
            vertex[3].b = 0;
            vertex[3].a = 0;
            vertex += 4;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kGroups * kGroupQuads * 4 * sizeof(PrimVertex));
    MemClear(prim->mPoints[0], kGroups * kGroupQuads * 4 * sizeof(Vec4));
    MemClear(prim->mPoints[1], kGroups * kGroupQuads * 4 * sizeof(Vec4));
}

static s32 BloodSprayInit(BloodSpray* self, const Matrix* part, Vec4* at, const Vec4* way, s32 isMuch, s32 map) {
    Matrix toPart;
    Vec4 toEye;
    Vec4 spot;
    Angles angles;
    Texture* texture;
    Prim* prim;
    Vec4* eye;
    f32 distance;
    s32 i;

    self->mPart = part;
    MatrixInvertTo(&toPart, part);
    TransformSet(&toPart);
    TransformDirections((Vec4*)way, &self->mWay, 1);
    TransformPoints(at, &self->mPlace, 1);
    self->mMap = map;
    for (i = 0; i < kGroups; i++) {
        self->mWaits[i] = -100;
    }
    texture = TextureFind(0xEE9FA0);
    prim = self->mPrim = PrimNew(0xF0002, 5, 64, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodSprayMakePrim(self, prim, texture);
    self->mLeft = kFrames;
    self->mAge = 0;
    eye = &gChannels[kChannelMain].mCamera.mRow[3];
    PSVEC4Subtract(at, eye, &toEye);
    distance = VecLength(&toEye);
    if (isMuch) {
        if (SnakeStatus(3, 0)) {
            if (distance < 1500.0f) {
                for (i = 0; i < 4; i++) {
                    spot.x = RandomBothWays();
                    spot.y = RandomBothWays();
                    fn_7F1E2AD8(&spot, map);
                }
            }
            fn_7F1C6BF4(&lbl_7F493220, eye, &angles);
            fn_7F1E579C(at, &angles, map);
        }
        fn_7F20AD2C(part, at, way, map);
        fn_7F1E44B4(part, at, way);
    }
    if (distance > 500.0f) {
        fn_7F1D2694(at);
    }
    return 0;
}

void* fn_7F1E50F0(const Matrix* part, Vec4* at, const Vec4* way, s32 isMuch, s32 map) {
    BloodSpray* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodSpray), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSprayUpdate, (ActorFunc)BloodSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodSprayInit(self, part, at, way, isMuch, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
