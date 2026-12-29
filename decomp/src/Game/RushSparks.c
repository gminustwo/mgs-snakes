#include "Engine/System.h"
#include "Game/RushSparks.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Runtime/String.h"

/* times: how old each one is at the start, or NULL. moved: the camera's way since the last update; nothing is done with it. */
static void RushSparksMove(RushSparks* self, Vec4* moved, f32* times, u8 isFrame) {
    Vec4* to;
    Vec4* from;
    PrimVertex* vertex;
    s32 i;
    s32 buffer;
    f32 part;
    f32 back;
    Vec4 step;

    part = (f32)self->mLife / self->mWholeLife;
    back = -self->mLength;
    buffer = self->mPrim->mBuffer;
    to = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[1 - buffer];
    vertex = self->mPrim->mVertices[buffer];
    for (i = 0; i < self->mCount; i++) {
        if (times != NULL) {
            PSVEC4Scale(&self->mVelocities[i], &step, 1.0f + *times);
            times++;
        } else {
            step = self->mVelocities[i];
        }
        PSVEC4Scale(&step, &step, lbl_7F47E5D0);
        PSVEC4Add(from, &step, to);
        PSVEC4Scale(&self->mVelocities[i], &step, back);
        PSVEC4Add(to, &step, &to[1]);
        if (isFrame) {
            PSVEC4Scale(&self->mVelocities[i], &self->mVelocities[i], 0.998f);
            self->mVelocities[i].y -= self->mFall;
        }
        vertex->r = self->mColor.x * part;
        vertex->g = self->mColor.y * part;
        vertex->b = self->mColor.z * part;
        to += 2;
        from += 2;
        vertex += 2;
    }
}

void RushSparksUpdate(RushSparks* self) {
    u8 isFrame = 0;
    Camera* camera = ViewGet(0);
    Vec4 moved;

    PSVEC4Subtract(&camera->mTarget, &self->mTarget, &moved);
    self->mTarget = camera->mTarget;
    self->mTime += lbl_7F47E5D0;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    if (isFrame) {
        self->mLife -= 5;
    }
    if (self->mLife <= 0) {
        ActorEnd(self);
        return;
    }
    self->mPrim->mBuffer ^= 1;
    RushSparksMove(self, &moved, NULL, isFrame);
}

void RushSparksEnd(RushSparks* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 RushSparksMakeVertices(Prim* prim, s32 count, Texture* texture, const Vec4* color) {
    PrimVertex* vertex = prim->mVertices[0];
    s32 i;

    for (i = 0; i < count; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = color->x;
        vertex->g = color->y;
        vertex->b = color->z;
        vertex->a = 0x80;
        vertex++;
        vertex->u = 0x1000;
        vertex->v = 0x1000;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0x80;
        vertex++;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], count * (2 * sizeof(PrimVertex)));
    return 1;
}

static void RushSparksStart(RushSparks* self, Matrix* at, Vec4* before, Angles* spread, Vec4* direction, f32* times, f32 fastest,
                            f32 slowest) {
    Angles range;
    Vec4* point;
    s32 count = self->mCount;
    s32 i;
    f32 time;
    Matrix matrix;
    Vec4 place;
    Vec4 way;
    Vec4 back;
    Vec4 velocity;
    Vec4 along = {0.0f, 0.0f, 1.0f, 1.0f};
    Angles angles;

    along = *direction;
    VecNormalize(&along, &along);
    range.x = spread->x;
    range.y = spread->y;
    range.z = spread->z;
    if (range.x == 0) {
        range.x = 1;
    }
    if (range.y == 0) {
        range.y = 1;
    }
    if (range.z == 0) {
        range.z = 1;
    }
    point = self->mPrim->mPoints[0];
    matrix = *at;
    place = at->mRow[3];
    ((f32*)&matrix)[12] = 0.0f;
    ((f32*)&matrix)[13] = 0.0f;
    ((f32*)&matrix)[14] = 0.0f;
    ((f32*)&matrix)[15] = 1.0f;
    PSVEC4Subtract(before, &place, &way);
    way.w = 0.0f;
    for (i = 0; i < count; i++) {
        angles.x = (u32)Random() % range.x - range.x / 2;
        angles.y = (u32)Random() % range.y - range.y / 2;
        angles.z = (u32)Random() % range.z - range.z / 2;
        TransformMake(&lbl_7F493220, &angles);
        velocity = along;
        TransformDirections(&velocity, &velocity, 1);
        PSVEC4Scale(&velocity, &velocity, (fastest - slowest) * Random01() + slowest);
        self->mVelocities[i] = velocity;
        self->mVelocities[i].w = 1.0f;
        time = Random01();
        PSVEC4Scale(&way, &back, time);
        PSVEC4Add(&place, &back, point);
        *times++ = time;
        point[1] = point[0];
        point += 2;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], count * (2 * sizeof(Vec4)));
}

static s32 RushSparksInit(RushSparks* self, Matrix* at, Vec4* before, Angles* spread, Vec4* color, Vec4* target, Vec4* direction,
                          f32 fastest, f32 slowest) {
    Prim* prim;
    Texture* texture;
    f32 times[kRushSparks];
    Vec4 moved;

    prim = self->mPrim = PrimNew(kPrimLines | 0x10000 | kPrimTextured | kPrimBlended | kPrimBlended2, self->mCount, 2, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("col128_add"));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    prim->mPriority = 0;
    RushSparksMakeVertices(prim, self->mCount, texture, color);
    RushSparksStart(self, at, before, spread, direction, times, fastest, slowest);
    PSVEC4Subtract(&ViewGet(0)->mTarget, target, &moved);
    RushSparksMove(self, &moved, times, 0);
    return 0;
}

RushSparks* NewRushSparks(s32 count, Matrix* at, Vec4* before, Angles* spread, Vec4* color, s32 life, Vec4* target, Vec4* direction,
                          f32 fall, f32 fastest, f32 slowest) {
    RushSparks* self = ActorNew(8, kActorNoLowMemory, count * sizeof(Vec4) + sizeof(RushSparks) - sizeof(Vec4), 0);
    Vec4 now;

    if (self != NULL) {
        now = ViewGet(0)->mTarget;
        self->mCount = count;
        self->mLife = life;
        self->mWholeLife = life;
        self->mColor = *color;
        self->mFall = fall;
        self->mLength = 1.5f;
        self->mTime = 0.0f;
        self->mTarget = now;
        ActorSetFuncs(self, (ActorFunc)RushSparksUpdate, (ActorFunc)RushSparksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RushSparksInit(self, at, before, spread, color, target, direction, fastest, slowest) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
