#include "Engine/System.h"
#include "Game/DriftSmoke.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Runtime/String.h"

#define PI 3.1415927f

enum { kPiecePuffs = 64 };

static void DriftPuffWait(DriftSmoke* self, DriftPuff* puff) {
    puff->mDelay = self->mLife * Random01();
    puff->mAngle = 2.0f * PI * Random01();
}

/* It goes along -z, up to 45 degrees to the side. */
static void DriftPuffStart(DriftSmoke* self, DriftPuff* puff) {
    Matrix turn;
    Vec4 way = {0.0f, 0.0f, -50.0f, 0.0f};
    s32 life;
    f32 angle;

    PSMTX44Identity(&turn);
    life = self->mLife;
    puff->mLife = life / 3.0f * Random01() + life;
    puff->mWholeLife = puff->mLife;
    angle = PI + (PI / 4.0f * Random01() - 3.0f * PI / 16.0f);
    puff->mVelocity.x = 0.0f;
    puff->mVelocity.y = 0.0f;
    puff->mVelocity.z = 0.0f;
    puff->mGround = self->mMatrix.mRow[3].y;
    MatrixTurnY(&turn, &turn, angle);
    MatrixApply(&turn, &way, &puff->mVelocity);
    puff->mSize = 0;
    puff->mAlpha = 0;
}

static void DriftPuffGrow(DriftPuff* puff) {
    f32 part = 0.75f * (puff->mLife / puff->mWholeLife);

    puff->mVelocity.x *= part;
    puff->mVelocity.z *= part;
    puff->mSize += part * (60.0f * part);
}

static s32 DriftPuffAge(DriftPuff* puff) {
    puff->mLife -= 1.0f;
    return puff->mLife < 0.0f;
}

static void DriftPuffPlace(Vec4* point, DriftPuff* puff, DriftSmoke* self) {
    Vec4 step;

    point->x = self->mMatrix.mRow[3].x;
    point->y = self->mMatrix.mRow[3].y;
    point->z = self->mMatrix.mRow[3].z;
    DriftPuffStart(self, puff);
    PSVECScale(&puff->mVelocity, &step, 2.0f);
    PSVEC4Add(point, &step, point);
}

static void DriftPuffBegin(Vec4* point, Vec4* before, DriftPuff* puff, DriftSmoke* self) {
    point->x = self->mMatrix.mRow[3].x;
    point->y = self->mMatrix.mRow[3].y;
    point->z = self->mMatrix.mRow[3].z;
    puff->mGround = point->y;
    *before = *point;
}

void DriftSmokeUpdate(DriftSmoke* self) {
    s32 number = 0;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    DriftPuff* puff;
    s32 again = 1;
    s32 alpha = self->mColor >> 24;
    s32 count = self->mCount;
    u8 isFrame = 0;
    s32 buffer;

    self->mTime += lbl_7F47E5D0;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    puff = self->mPuffs;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    for (i = 0; i < count; i++, puff++, point++, before++, sprite++, number++) {
        Vec4 step;

        if (!self->mIsOn && puff->mState != kDriftFlies) {
            continue;
        }
        if (puff->mState == kDriftWaits) {
            if (puff->mDelay > 0.0f) {
                if (isFrame) {
                    puff->mDelay -= 1.0f;
                }
                continue;
            }
            puff->mState = kDriftFlies;
            DriftPuffBegin(point, before, puff, self);
        }
        if (puff->mState == kDriftIsOver) {
            if (self->mIsOn && again > 0) {
                puff->mState = kDriftFlies;
                again--;
                DriftPuffBegin(point, before, puff, self);
            } else {
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                continue;
            }
        }
        PSVEC4Scale(&puff->mVelocity, &step, lbl_7F47E5D0);
        PSVEC4Add(before, &step, point);
        if (isFrame) {
            DriftPuffGrow(puff);
        }
        sprite->mWidth = 2.0f * (s16)(puff->mSize * cosf(puff->mAngle));
        sprite->mHeight = puff->mSize * sinf(puff->mAngle);
        point->y = puff->mGround + puff->mSize;
        if (puff->mAlpha < alpha) {
            puff->mAlpha++;
        } else {
            puff->mAlpha = alpha;
        }
        if (isFrame && DriftPuffAge(puff)) {
            if (self->mIsOn) {
                DriftPuffPlace(point, &self->mPuffs[number], self);
            } else {
                puff->mState = kDriftIsOver;
                sprite->mHeight = 0;
                sprite->mWidth = 0;
            }
        } else if (puff->mLife < 26.0f) {
            puff->mAlpha = alpha * puff->mLife / 26.0f;
        }
        sprite->a = puff->mAlpha;
    }
}

void DriftSmokeEnd(DriftSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 DriftSmokeSetUp(DriftSmoke* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    s32 number;
    s32 count = self->mCount;
    Vec4 place;
    Angles angles;

    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    number = 0;
    Random();               /* nothing comes of these two */
    Random();
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < count; i++) {
        *point = place;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = self->mColor;
        sprite->g = self->mColor >> 8;
        sprite->b = self->mColor >> 16;
        sprite->a = 0;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        DriftPuffWait(self, &self->mPuffs[number]);
        DriftPuffPlace(point, &self->mPuffs[number], self);
        point++;
        sprite++;
        number++;
    }
    TransformMake(&lbl_7F493220, &angles);      /* the game's mistake: the angles are never set. Nobody uses what it makes */
    memcpy(prim->mPoints[1], prim->mPoints[0], count * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], count * sizeof(PrimSprite));
    return 1;
}

static s32 DriftSmokeInit(DriftSmoke* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimFog | kPrimBlended, self->mPieces, self->mPiecePuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("k_smoke00_alp"));
    DriftSmokeSetUp(self, prim, texture);
    return 0;
}

s32 DriftSmokeMessage(void* p, s32 message, s32 value) {
    DriftSmoke* self = p;

    switch (message) {
    case 0:
        ((DriftSmoke*)p)->mPrim->mFlags &= ~0x1000;
        ActorSetUpdate(self, (ActorFunc)DriftSmokeUpdate);
        break;
    case 1:
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

DriftSmoke* NewDriftSmoke(s32 count, s32 life, u32 color) {
    s32 each = kPiecePuffs;
    DriftSmoke* self;
    s32 pieces = count / kPiecePuffs + 1;

    if (count < kPiecePuffs) {
        each = count;
    }
    count = pieces * each;
    self = ActorNew(9, kActorNoLowMemory, count * sizeof(DriftPuff) + sizeof(DriftSmoke) - sizeof(DriftPuff), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DriftSmokeUpdate, (ActorFunc)DriftSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life * 60 / 300;
        self->mColor = color;
        self->mCount = count;
        self->mPieces = pieces;
        self->mPiecePuffs = each;
        self->mSnake = gSnakePosition;
        self->mTime = 0.0f;
        if (DriftSmokeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DriftSmokeMessage);
    }
    return self;
}

void DriftSmokePlace(DriftSmoke* self, Matrix* at) {
    self->mMatrix = *at;
}

void DriftSmokeTurnOn(DriftSmoke* self, u8 isOn) {
    self->mIsOn = isOn;
}
