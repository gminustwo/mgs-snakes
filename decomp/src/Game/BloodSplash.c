#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BloodSplash.h"
#include "Game/Effects.h"
#include "Game/FlashBurst.h"
#include "Game/GlitterCloud.h"
#include "Game/MeshLag.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Blood that spurts from somebody's part where it was hit ("chi" is blood): streaks that stay with the part ("chi01") and drops that fall
 * ("chi03"). Each is a strip of four points that fades and then starts anew, until all of it has become faint. */

enum { kDrops = 64 };

typedef struct SplashDrop {
    f32 x0_, x4_;                   /* 0x00  random numbers that nobody reads */
    Vec4 mWay;                      /* 0x08 */
    s32 mAlpha;                     /* 0x18 */
} SplashDrop;
CHECK_SIZEOF(SplashDrop, 0x1C);

typedef struct BloodSplash {
    Actor mActor;                   /* 0x000 */
    Prim* mJet;                     /* 0x030  drawn in mMatrix */
    Prim* mSpray;                   /* 0x034  drawn in the world */
    Matrix* mPart;                  /* 0x038  what it comes from */
    Matrix mMatrix;                 /* 0x03C  there, turned to where the hit came from */
    Angles mAngles;                 /* 0x07C  as the part sees it */
    s32 mAlpha;                     /* 0x084 */
    f32 mSpeed;                     /* 0x088 */
    s32 mTime;                      /* 0x08C */
    u8 x90_[0x10];
    SplashDrop mJetDrops[kDrops];         /* 0x0A0 */
    SplashDrop mSprayDrops[kDrops];       /* 0x7A0 */
    Vec4 mOrigin;                   /* 0xEA0  as the part sees it */
} BloodSplash;
CHECK_OFFSETOF(BloodSplash, mSprayDrops, 0x7A0);
CHECK_SIZEOF(BloodSplash, 0xEB0);

static void BloodSplashPlace(BloodSplash* self) {
    TransformSet(self->mPart);
    TransformTurn(&self->mAngles);
    TransformGet2(&self->mMatrix);
    TransformSet(self->mPart);
    TransformPoints(&self->mOrigin, &self->mMatrix.mRow[3], 1);
}

static void BloodSplashSpray(BloodSplash* self) {
    Vec4 points[4];
    Vec4 way;
    Vec4 at;
    s32 i, k;
    Vec4* point;
    Vec4* before;
    PrimVertex* vertex;
    SplashDrop* drop;
    s32 buffer;
    f32 length;

    drop = self->mSprayDrops;
    self->mSpray->mBuffer ^= 1;
    buffer = self->mSpray->mBuffer;
    point = self->mSpray->mPoints[buffer];
    before = self->mSpray->mPoints[1 - buffer];
    vertex = self->mSpray->mVertices[buffer];
    for (i = 0; i < kDrops; i++) {
        drop->mAlpha -= 4;
        if (drop->mAlpha < 0) {
            drop->x0_ = 0.5f * RandomBothWays() + 0.4f;
            drop->x4_ = 0.1f * RandomBothWays() + (0.3f + drop->x0_);
            way.x = 100.0f * RandomBothWays();
            way.y = 50.0f * RandomBothWays();
            way.z = 100.0f * RandomBothWays() + 200.0f;
            PSVEC4Scale(&way, &way, 0.05f * RandomBothWays() + 0.25f);
            points[0].x = 10.0f * RandomBothWays() + 40.0f;
            points[0].y = 10.0f * RandomBothWays();
            points[0].z = 0.0f;
            points[0].w = 1.0f;
            PSVEC4Add(&points[0], &way, &points[0]);
            points[1].x = -40.0f - 10.0f * RandomBothWays();
            points[1].y = 10.0f * RandomBothWays();
            points[1].z = 0.0f;
            points[1].w = 1.0f;
            PSVEC4Add(&points[1], &way, &points[1]);
            length = 100.0f * RandomBothWays() + 200.0f;
            points[2] = points[0];
            points[2].z += length;
            points[2].x += length * way.x / way.z;
            points[2].y += length * way.y / way.z;
            points[2].w = 1.0f;
            points[3] = points[1];
            points[3].z += length;
            points[3].x += length * way.x / way.z;
            points[3].y += length * way.y / way.z;
            points[3].w = 1.0f;
            TransformSet(&self->mMatrix);
            TransformDirections(&way, &drop->mWay, 1);
            TransformSet(&self->mMatrix);
            TransformPoints(points, point, 4);
            point += 4;
            before += 4;
            drop->mAlpha = self->mAlpha + (u32)Random() % self->mAlpha;
            vertex[0].a = drop->mAlpha;
            vertex[1].a = drop->mAlpha;
            vertex[2].a = drop->mAlpha;
            vertex[3].a = drop->mAlpha;
            vertex += 4;
        } else {
            PSVEC4Scale(&drop->mWay, &way, 1.5f);
            PSVEC4Add(&before[2], &way, &point[2]);
            PSVEC4Add(&before[3], &way, &point[3]);
            PSVEC4Scale(&drop->mWay, &way, 5.0f);
            PSVEC4Subtract(&point[2], &way, &point[0]);
            PSVEC4Subtract(&point[3], &way, &point[1]);
            point += 4;
            before += 4;
            for (k = 0; k < 4; k++) {
                vertex->a = drop->mAlpha;
                vertex++;
            }
            drop->mWay.y -= 1.0f;
        }
        drop++;
    }
    if (gSnakeStatus & 1) {
        TransformSet(&gChannels[kChannelMain].mWorldToScreen);
        TransformPoints(&self->mMatrix.mRow[3], &at, 1);
        at.w = at.w > 0.0f ? at.w : -at.w;
        at.x /= at.w;
        at.y /= at.w;
        at.z = 0.0f;
        if (at.y > -1.1f && at.y < 1.1f && at.x > -1.1f && at.x < 1.1f) {
            fn_7F1E2AD8(&at, 0);
        }
    }
}

static void BloodSplashUpdate(BloodSplash* self) {
    s32 i, k;
    Vec4* point;
    Vec4* before;
    PrimVertex* vertex;
    SplashDrop* drop;
    s32 buffer;

    BloodSplashPlace(self);
    drop = self->mJetDrops;
    self->mJet->mBuffer ^= 1;
    buffer = self->mJet->mBuffer;
    point = self->mJet->mPoints[buffer];
    before = self->mJet->mPoints[1 - buffer];
    vertex = self->mJet->mVertices[buffer];
    for (i = 0; i < kDrops; i++) {
        drop->mAlpha -= 8;
        if (drop->mAlpha < 0) {
            drop->x0_ = 0.5f * RandomBothWays() + 0.4f;
            drop->x4_ = 0.1f * RandomBothWays() + (0.3f + drop->x0_);
            point[0].x = 50.0f;
            point[0].y = 10.0f * RandomBothWays();
            point[0].z = 0.0f;
            point[1].x = -50.0f;
            point[1].y = 10.0f * RandomBothWays();
            point[1].z = 0.0f;
            point[2] = point[0];
            point[2].z += 50.0f * RandomBothWays() + 200.0f;
            point[3] = point[1];
            point[3].z += 50.0f * RandomBothWays() + 200.0f;
            point += 4;
            drop->mWay.x = 0.5f * (self->mSpeed * RandomBothWays());
            drop->mWay.y = 0.25f * (self->mSpeed * RandomBothWays());
            drop->mWay.z = 0.5f * (self->mSpeed * RandomBothWays()) + self->mSpeed;
            PSVEC4Scale(&drop->mWay, &drop->mWay, 0.5f);
            drop->mAlpha = self->mAlpha + (u32)Random() % self->mAlpha;
            before += 4;
            vertex[0].a = drop->mAlpha;
            vertex[1].a = drop->mAlpha;
            vertex[2].a = drop->mAlpha;
            vertex[3].a = drop->mAlpha;
            vertex += 4;
        } else {
            for (k = 0; k < 4; k++) {
                if (k == 2 || k == 3) {
                    PSVEC4Add(before, &drop->mWay, point);
                } else {
                    *point = *before;
                }
                vertex->a = drop->mAlpha;
                point++;
                vertex++;
                before++;
            }
        }
        drop++;
    }
    BloodSplashSpray(self);
    if (self->mTime == 20) {
        Vec4 at = lbl_7F493220;

        at.z = 500.0f;
        TransformSet(&self->mMatrix);
        TransformPoints(&at, &at, 1);
        NewGlitterCloud(&at);
    }
    if (self->mTime == 10) {
        SoundPlayAt(0x1F, &self->mMatrix.mRow[3], 0);
    }
    if (++self->mTime > 90 && self->mTime % 2 != 0) {
        self->mAlpha--;
        self->mSpeed *= 0.98f;
    }
    if (self->mAlpha <= 0) {
        ActorEnd(self);
    }
}

static void BloodSplashEnd(BloodSplash* self) {
    if (self->mJet != NULL) {
        self->mJet = fn_7F1C6BB4(self->mJet);
    }
    if (self->mSpray != NULL) {
        self->mSpray = fn_7F1C6BB4(self->mSpray);
    }
}

#define SET_VERTEX(at, left, top, flags, alpha)     \
    (at).u = (left);                                \
    (at).v = (top);                                 \
    (at).q = 0x1000;                                \
    (at).mFlags = (flags);                          \
    (at).r = 12;                                    \
    (at).g = 0;                                     \
    (at).b = 0;                                     \
    (at).a = (alpha)

static s32 BloodSplashMakeJet(BloodSplash* self) {
    Prim* prim;
    Vec4* point;
    PrimVertex* vertex;
    s32 i;
    SplashDrop* drop;
    Texture* texture;

    prim = self->mJet = PrimNew(0xB0002, kDrops, 4, 0);
    if (prim == NULL) {
        return 0;
    }
    self->mJet->mParent = &self->mMatrix;
    texture = TextureFind(NameHash("chi01_alp"));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    drop = self->mJetDrops;
    for (i = 0; i < kDrops; i++) {
        f32 x, y;

        drop->x0_ = 0.5f * RandomBothWays() + 0.5f;
        drop->x4_ = 0.2f * RandomBothWays() + (0.4f + drop->x0_);
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        point += 4;
        y = 100.0f * RandomBothWays();
        x = 400.0f * RandomBothWays() + 1200.0f;
        drop->mWay.x = x;
        drop->mWay.y = y;
        drop->mWay.z = 0.0f;
        PSVEC4Scale(&drop->mWay, &drop->mWay, 0.25f);
        drop->mAlpha = (u32)Random() % 48;
        SET_VERTEX(vertex[0], 0, 0x800, 0x8FFF, drop->mAlpha);
        SET_VERTEX(vertex[1], 0x1000, 0x800, 0x8FFF, drop->mAlpha);
        SET_VERTEX(vertex[2], 0, 0x1000, 0xFFF, drop->mAlpha);
        SET_VERTEX(vertex[3], 0x1000, 0x1000, 0xFFF, drop->mAlpha);
        vertex += 4;
        drop++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDrops * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDrops * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodSplashMakeSpray(BloodSplash* self) {
    Prim* prim;
    Vec4* point;
    PrimVertex* vertex;
    s32 i;
    SplashDrop* drop;
    Texture* texture;

    prim = self->mSpray = PrimNew(0xB0002, kDrops, 4, 0);
    if (prim == NULL) {
        return 0;
    }
    texture = TextureFind(NameHash("chi03_alp"));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    drop = self->mSprayDrops;
    for (i = 0; i < kDrops; i++) {
        f32 x, y;

        drop->x0_ = 0.5f * RandomBothWays() + 0.5f;
        drop->x4_ = 0.2f * RandomBothWays() + (0.4f + drop->x0_);
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        point += 4;
        y = 100.0f * RandomBothWays();
        x = 400.0f * RandomBothWays() + 1200.0f;
        drop->mWay.x = x;
        drop->mWay.y = y;
        drop->mWay.z = 0.0f;
        PSVEC4Scale(&drop->mWay, &drop->mWay, 0.25f);
        drop->mAlpha = (u32)Random() % 48;
        switch (i % 4) {            /* the picture, turned four ways */
        case 0:
            SET_VERTEX(vertex[0], 0, 0, 0x8FFF, 0);
            SET_VERTEX(vertex[1], 0x1000, 0, 0x8FFF, 0);
            SET_VERTEX(vertex[2], 0, 0x1000, 0xFFF, 0);
            SET_VERTEX(vertex[3], 0x1000, 0x1000, 0xFFF, 0);
            vertex += 4;
            break;
        case 1:
            SET_VERTEX(vertex[0], 0, 0x1000, 0x8FFF, 0);
            SET_VERTEX(vertex[1], 0, 0, 0x8FFF, 0);
            SET_VERTEX(vertex[2], 0x1000, 0x1000, 0xFFF, 0);
            SET_VERTEX(vertex[3], 0x1000, 0, 0xFFF, 0);
            vertex += 4;
            break;
        case 2:
            SET_VERTEX(vertex[0], 0x1000, 0x1000, 0x8FFF, 0);
            SET_VERTEX(vertex[1], 0, 0x1000, 0x8FFF, 0);
            SET_VERTEX(vertex[2], 0x1000, 0, 0xFFF, 0);
            SET_VERTEX(vertex[3], 0, 0, 0xFFF, 0);
            vertex += 4;
            break;
        case 3:
            SET_VERTEX(vertex[0], 0x1000, 0, 0x8FFF, 0);
            SET_VERTEX(vertex[1], 0x1000, 0x1000, 0x8FFF, 0);
            SET_VERTEX(vertex[2], 0, 0, 0xFFF, 0);
            SET_VERTEX(vertex[3], 0, 0x1000, 0xFFF, 0);
            vertex += 4;
            break;
        }
        drop++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDrops * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDrops * 4 * sizeof(PrimVertex));
    return 1;
}

/* The part's vertex that is nearest to the place, which is changed to the part's view. Returns the distance's square. */
static f32 NearestVertex(Vec4* to, LagFile* file, Matrix* matrix, Vec4* at, s32 number) {
    LagPart* part;
    Vec4* point;
    Matrix inverse;
    s32 i;
    f32 least = 3.40282e38f;
    f32 distance;
    f32 x, y, z;

    if (file->mPartCount <= number) {
        return 0.0f;
    }
    part = &file->mParts[number];
    point = part->mShape.mPositions.mVertices;
    MatrixInvert(matrix, &inverse);
    MatrixApply(&inverse, at, at);
    for (i = 0; i < part->mShape.mPositions.mCount; i++) {
        x = point->x - at->x;
        y = point->y - at->y;
        z = point->z - at->z;
        x *= x;
        y *= y;
        z *= z;
        distance = x + y + z;
        if (least > distance) {
            least = distance;
            *to = *point;
        }
        point++;
    }
    return least;
}

static s32 BloodSplashInit(BloodSplash* self, Vec4* at, TargetDamage* damage, Matrix* part, s32 number, s32 model) {
    LagFile* file;
    Matrix inverse;
    Vec4 way;
    Vec4 nearest;
    Vec4 place;                     /* not used */

    self->mPart = part;
    MatrixInvertTo(&inverse, self->mPart);
    PSVEC4Subtract(&lbl_7F493220, &damage->x00_, &way);
    MatrixApply(&inverse, &way, &way);
    VecNormalize(&way, &way);
    fn_7F1C6BF4(&lbl_7F493220, &way, &self->mAngles);
    BloodSplashPlace(self);
    NewFlashBurst(&self->mPart->mRow[3]);
    self->mAlpha = 48;
    self->mSpeed = 400.0f;
    self->mTime = 0;
    file = ResourceGet(ResourceId(model, 'c'));
    if (file != NULL) {
        NearestVertex(&nearest, file, part, at, number);
        nearest.w = 1.0f;
        TransformSet(part);
        TransformPoints(&nearest, &place, 1);
        nearest.x = 0.0f;
        nearest.z = 0.0f;
        self->mOrigin = nearest;
    }
    if (BloodSplashMakeJet(self) == 0) {
        return -1;
    }
    if (BloodSplashMakeSpray(self) == 0) {
        return -1;
    }
    return 0;
}

void* fn_7F187128(Vec4* at, TargetDamage* damage, Matrix* part, s32 number, s32 model) {
    BloodSplash* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(BloodSplash), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSplashUpdate, (ActorFunc)BloodSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodSplashInit(self, at, damage, part, number, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
