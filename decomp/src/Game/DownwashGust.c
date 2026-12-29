#include "Game/DownwashGust.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Game/Camera.h"
#include "Runtime/String.h"

#define PI 3.1415927f

static void GustPuffWait(GustPuff* puff) {
    puff->mDelay = 20.0f * Random01();
    puff->mAngle = 2.0f * PI * Random01();
}

static void GustPuffStart(GustPuff* puff, Vec4* velocity) {
    Matrix unused;

    PSMTX44Identity(&unused);
    puff->mLife = 150.0f;
    Random01();
    puff->mVelocity = *velocity;
    puff->mSize = 0;
    puff->mAlpha = 0;
    puff->mAge = 0;
}

static void GustPuffGrow(GustPuff* puff) {
    puff->mVelocity.x *= 0.825f;
    puff->mVelocity.z *= 0.825f;
    puff->mSize += 50.0f;
}

static s32 GustPuffAge(GustPuff* puff) {
    puff->mLife -= 5.0f;
    return puff->mLife < 0.0f;
}

/* Behind the rotor, up to 10 degrees to the side of the straight way to the camera. */
static void GustPuffPlace(Vec4* point, GustPuff* puff, DownwashGust* self) {
    Matrix turn;
    Vec4 step;
    Vec4 velocity;
    Vec4 eye;
    Vec4 way;
    f32 angle;

    eye = ViewGet(0)->mEye;
    eye.y = self->mPlace.y;
    PSVEC4Subtract(&self->mPlace, &eye, &way);
    VecNormalize(&way, &way);
    angle = 20.0f * (PI / 180.0f) * Random01();
    angle -= 10.0f * (PI / 180.0f);
    PSMTX44Identity(&turn);
    MatrixTurnY(&turn, &turn, angle);
    PSVEC4Scale(&way, &velocity, -1375.0f);
    MatrixApply(&turn, &velocity, &velocity);
    PSVEC4Scale(&way, &way, 11000.0f);
    PSVEC4Add(&way, &eye, point);
    GustPuffStart(puff, &velocity);
    PSVECScale(&puff->mVelocity, &step, 2.0f);
    PSVEC4Add(point, &step, point);
    puff->mFullAlpha = self->mAlpha;
}

void DownwashGustUpdate(DownwashGust* self) {
    s32 number = 0;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    GustPuff* puff;
    s32 buffer;
    f32 ground;

    puff = self->mPuffs;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    ground = self->mPlace.y;
    for (i = 0; i < kGustPuffs; point++, before++, sprite++, i++, number++, puff++) {
        if (puff->mIsAlive) {
            if (puff->mDelay > 0.0f) {
                puff->mDelay -= 1.0f;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                continue;
            }
            puff->mAge += 5;
            PSVEC4Add(before, &puff->mVelocity, point);
            GustPuffGrow(puff);
            sprite->mWidth = 2.0f * (s16)(puff->mSize * cosf(puff->mAngle));
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            point->y = ground + puff->mSize;
            if (puff->mAge < 10) {
                puff->mAlpha = 0;
            } else if (puff->mAge <= 30) {
                puff->mAlpha = puff->mFullAlpha * ((puff->mAge - 10) / 20.0f);
            } else {
                puff->mAlpha = puff->mFullAlpha;
            }
            if (GustPuffAge(puff)) {
                puff->mIsAlive = 0;
                GustPuffPlace(point, &self->mPuffs[number], self);
            }
            sprite->a = puff->mAlpha;
        } else {
            sprite->mWidth = 0;
            sprite->mHeight = 0;
        }
    }
}

void DownwashGustEnd(DownwashGust* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 DownwashGustSetUp(DownwashGust* self, Prim* prim, Texture* texture) {
    Vec4 place;
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    s32 number;

    RandomBothWays();       /* nothing comes of it */
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    number = 0;
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kGustPuffs; i++) {
        *point = place;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 0xBF;
        sprite->g = 0xBF;
        sprite->b = 0xBF;
        sprite->a = 20;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        GustPuffWait(&self->mPuffs[number]);
        GustPuffPlace(point, &self->mPuffs[number], self);
        point++;
        sprite++;
        number++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kGustPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kGustPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 DownwashGustInit(DownwashGust* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimBlended, 1, kGustPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("fog02_msk"));
    DownwashGustSetUp(self, prim, texture);
    return 0;
}

static void DownwashGustShow(DownwashGust* self, s32 alpha) {
    s32 i;
    GustPuff* puff;
    Vec4* point = self->mPrim->mPoints[0];
    u8 full = alpha;

    for (i = 0; i < kGustPuffs; i++) {
        puff = &self->mPuffs[i];
        GustPuffWait(puff);
        GustPuffPlace(point, puff, self);
        puff->mIsAlive = 1;
        puff->mFullAlpha = full;
        point++;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kGustPuffs * sizeof(Vec4));
}

static void DownwashGustHide(DownwashGust* self) {
    s32 i;

    for (i = 0; i < kGustPuffs; i++) {
        self->mPuffs[i].mIsAlive = 0;
    }
}

s32 DownwashGustMessage(void* p, s32 message, s32 value) {
    DownwashGust* self = p;

    switch (message) {
    case 0:
        DownwashGustShow(self, ((s32*)value)[1]);
        break;
    case 1:
        DownwashGustHide(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

DownwashGust* NewDownwashGust(Vec4* place) {
    DownwashGust* self = ActorNew(9, kActorNoLowMemory, sizeof(DownwashGust), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownwashGustUpdate, (ActorFunc)DownwashGustEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *place;
        self->mCount = kGustPuffs;
        self->mAlpha = 20;
        if (DownwashGustInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DownwashGustMessage);
    }
    return self;
}
