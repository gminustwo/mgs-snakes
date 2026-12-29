#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Game/Effects.h"
#include "Runtime/String.h"

/* Twelve lines of light that fly apart from where something is, and slow down. They are drawn half a meter nearer to the camera than it. */

#define PI 3.1415937f

enum { kSparks = 12, kFrames = 28 };

typedef struct SparkPop {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 mTime;                      /* 0x034 */
    Vec4* mAt;                      /* 0x038 */
    Vec4 mPlaces[kSparks];          /* 0x03C  seen from there */
    Vec4 mSpeeds[kSparks];          /* 0x0FC */
    f32 mTurns[kSparks];            /* 0x1BC */
} SparkPop;
CHECK_SIZEOF(SparkPop, 0x1EC);

static void SparkPopUpdate(SparkPop* self) {
    s32 i;
    Vec4* point;
    Vec4* speed;
    Vec4* place;
    PrimSprite* sprite;
    f32* turn;
    s32 size;
    Vec4 way, at;

    if (++self->mTime > kFrames) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    self->mPrim->mBuffer ^= 1;
    place = self->mPlaces;
    speed = self->mSpeeds;
    turn = self->mTurns;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    way = gChannels[0].mCamera.mRow[3];
    PSVECSubtract(&way, self->mAt, &way);
    VecNormalize(&way, &way);
    PSVECScale(&way, &way, 500.0f);
    PSVECAdd(self->mAt, &way, &at);
    for (i = 0; i < kSparks; i++) {
        PSVECAdd(place, speed, place);
        PSVECScale(speed, speed, 0.8f);
        if (sprite->a > 2) {
            sprite->a -= 2;
        }
        size = self->mTime * 16 + 20;
        if (size < 400) {
            f32 length = size;

            sprite->mWidth = length * cosf(*turn);
            sprite->mHeight = length * sinf(*turn);
        }
        PSVECAdd(place, &at, point);
        turn++;
        point++;
        place++;
        speed++;
        sprite++;
    }
}

static void SparkPopEnd(SparkPop* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void SparkPopFill(SparkPop* self, Texture* texture, Control* control) {
    s32 i;
    Vec4* point;
    Vec4* speed;
    PrimSprite* sprite;
    f32* turn;

    point = self->mPrim->mPoints[0];
    sprite = self->mPrim->mVertices[0];
    speed = self->mSpeeds;
    turn = self->mTurns;
    for (i = 0; i < kSparks; i++) {
        *point = lbl_7F493220;
        speed->x = 2.0f * RandomBothWays();
        speed->y = 2.0f * RandomBothWays();
        speed->z = 2.0f * RandomBothWays();
        speed->w = 0.0f;
        VecNormalize(speed, speed);
        PSVECScale(speed, speed, 16.0f * Random01());
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 0x20;
        sprite->g = 0x20;
        sprite->b = 0x20;
        sprite->a = 0x18;
        *turn = PI * (2.0f * Random01());
        sprite->mWidth = 20.0f * cosf(*turn);
        sprite->mHeight = 20.0f * sinf(*turn);
        point++;
        speed++;
        turn++;
        sprite++;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kSparks * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kSparks * sizeof(PrimSprite));
}

static s32 SparkPopInit(SparkPop* self, Control* control) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0xEE9FE0);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0005, 1, kSparks, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    self->mTime = 0;
    self->mAt = &control->mPosition;
    SparkPopFill(self, texture, control);
    return 0;
}

void* fn_7F228CE4(Control* control) {
    SparkPop* self = ActorNew(6, kActorNoLowMemory, sizeof(SparkPop), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkPopUpdate, (ActorFunc)SparkPopEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SparkPopInit(self, control) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
