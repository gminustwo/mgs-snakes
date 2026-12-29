#include "Engine/System.h"
#include "Game/DownwashFog.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Runtime/String.h"

#define PI 3.1415927f


static void FogPuffWait(FogPuff* puff) {
    puff->mDelay = 60.0f * Random01();
    puff->mAngle = 2.0f * PI * Random01();
}

static void FogPuffStart(FogPuff* puff) {
    Matrix turn;
    f32 angle;

    PSMTX44Identity(&turn);
    puff->mLife = 10.0f + (10.0f * Random01() + 30.0f);
    angle = 2.0f * PI * Random01();
    puff->mVelocity.x = 375.0f;
    puff->mVelocity.y = 0.0f;
    puff->mVelocity.z = 0.0f;
    MatrixTurnY(&turn, &turn, angle);
    MatrixApply(&turn, &puff->mVelocity, &puff->mVelocity);
    puff->mSize = 0;
    puff->mAlpha = 0;
    puff->mAge = 0;
}

static void FogPuffGrow(FogPuff* puff) {
    puff->mVelocity.x *= 0.975f;
    puff->mVelocity.z *= 0.975f;
    puff->mSize += 100.0f;
}

static s32 FogPuffAge(FogPuff* puff) {
    puff->mLife -= 1.0f;
    return puff->mLife < 0.0f;
}

static void FogPuffPlace(Vec4* point, FogPuff* puff, DownwashFog* self) {
    Vec4 step;

    *point = self->mPlace;
    FogPuffStart(puff);
    PSVECScale(&puff->mVelocity, &step, 2.0f);
    PSVEC4Add(point, &step, point);
    puff->mPlace = *point;
    puff->mFullAlpha = self->mAlpha;
}

static void DownwashFogFade(DownwashFog* self) {
    s32 isDone = 0;

    if (self->mFadeLength <= 0) {
        return;
    }
    self->mFadeTime += 5;
    if (self->mFadeTime >= self->mFadeLength) {
        self->mFadeTime = self->mFadeLength;
        isDone = 1;
    }
    self->mAlpha = (f32)self->mFadeTime / self->mFadeLength * (self->mFadeTo - self->mFadeFrom) + self->mFadeFrom;
    if (isDone) {
        self->mFadeLength = 0;
        self->mFadeTime = 0;
    }
}

void DownwashFogUpdate(DownwashFog* self) {
    s32 piece, i;
    Vec4* point;
    PrimSprite* sprite;
    s32 number = 0;
    FogPuff* puff;
    u8 isFrame = 0;
    s32 buffer;
    f32 ground;
    f32 time;

    puff = self->mPuffs;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    ground = self->mPlace.y;
    self->mTime += lbl_7F47E5D0;
    time = self->mTime;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    if (isFrame) {
        DownwashFogFade(self);
    }
    for (piece = 0; piece < kFogPieces; piece++) {
        for (i = 0; i < kFogPiecePuffs; i++, point++, sprite++, number++, puff++) {
            if (puff->mIsAlive) {
                Vec4 step;

                if (puff->mDelay > 0.0f) {
                    if (isFrame) {
                        puff->mDelay -= 1.0f;
                    }
                    continue;
                }
                if (isFrame) {
                    puff->mAge += 5;
                }
                PSVEC4Scale(&puff->mVelocity, &step, time);
                PSVEC4Add(&puff->mPlace, &step, point);
                if (isFrame) {
                    FogPuffGrow(puff);
                    puff->mPlace = *point;
                }
                sprite->mWidth = 2.0f * (s16)(puff->mSize * cosf(puff->mAngle));
                sprite->mHeight = puff->mSize * sinf(puff->mAngle);
                point->y = ground + puff->mSize;
                if (puff->mAge <= 60) {
                    puff->mAlpha = puff->mAge / 60.0f * puff->mFullAlpha;
                } else {
                    puff->mAlpha = puff->mFullAlpha;
                }
                if (isFrame) {
                    if (FogPuffAge(puff)) {
                        if (number >= self->mCount) {
                            puff->mIsAlive = 0;
                        }
                        FogPuffPlace(point, &self->mPuffs[number], self);
                    }
                }
                if (puff->mLife < 26.0f) {
                    u8 alpha = puff->mAlpha < puff->mFullAlpha ? puff->mAlpha : puff->mFullAlpha;

                    puff->mAlpha = alpha * puff->mLife / 26.0f;
                }
                sprite->a = puff->mAlpha;
            } else {
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                if (number < self->mCount) {
                    puff->mIsAlive = 1;
                    FogPuffWait(&self->mPuffs[number]);
                    FogPuffPlace(point, &self->mPuffs[number], self);
                }
            }
        }
    }
}

void DownwashFogEnd(DownwashFog* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 DownwashFogSetUp(DownwashFog* self, Prim* prim, Texture* texture, s32 blended) {
    Vec4 place;
    Angles angles;
    Angles before;
    Vec4* point;
    PrimSprite* sprite;
    s32 piece, i;
    s32 number;
    f32 angle;

    RandomBothWays();       /* nothing comes of this and the other numbers here */
    number = 0;
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    angles.x = Random() & 0xFFF;
    angles.y = Random() & 0x7FF;
    angles.z = 0;
#ifdef __MWERKS__
    *(Vec4*)&before = *(Vec4*)&angles;      /* the game's mistake: 16 bytes for 8, over angles. Nothing reads them; left out elsewhere. */
#endif
    prim->mPriority = 400;
    PrimSetTexture(prim, texture);
    if (blended) {
        prim->mAlpha = 8;
    } else {
        prim->mAlpha = 0x44;
    }
    angles.x = 0;
    angles.y = 0;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (piece = 0; piece < kFogPieces; piece++) {
        for (i = 0; i < kFogPiecePuffs; i++) {
            *point = place;
            Random01();
            angle = 0.03f * (6.2831874f * Random01());
            cosf(angle);
            sinf(angle);
            angles.z = Random() & 0xFFF;
            Random01();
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
            FogPuffWait(&self->mPuffs[number]);
            FogPuffPlace(point, &self->mPuffs[number], self);
            point++;
            sprite++;
            number++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kFogPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kFogPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 DownwashFogInit(DownwashFog* self, s32 blended) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimBlended, kFogPieces, kFogPiecePuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("fog02_msk"));
    DownwashFogSetUp(self, prim, texture, blended);
    return 0;
}

s32 DownwashFogMessage(void* p, s32 message, s32 value) {
    DownwashFog* self = p;

    switch (message) {
    case 0:
        self->mPrim->mFlags &= ~0x1000;
        ActorSetUpdate(self, (ActorFunc)DownwashFogUpdate);
        self->mTime = 0.0f;
        break;
    case 1:
        if (((s32*)value)[1] == 0) {
            self->mCount = 100;
        } else {
            self->mCount = kFogPuffs;
        }
        break;
    case 2: {
        s32 alpha = ((s32*)value)[1];
        s32 length = ((s32*)value)[2];

        if (alpha > 255) {
            alpha = 255;
        } else if (alpha < 0) {
            alpha = 0;
        }
        self->mFadeFrom = self->mAlpha;
        self->mFadeTo = alpha;
        self->mFadeTime = 0;
        self->mFadeLength = length;
        if (length == 0) {
            self->mAlpha = alpha;
        }
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

DownwashFog* NewDownwashFog(s32 blended, const Vec4* place, u8 alpha) {
    DownwashFog* self = ActorNew(9, kActorNoLowMemory, sizeof(DownwashFog), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownwashFogUpdate, (ActorFunc)DownwashFogEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *place;
        self->mCount = kFogPuffs;
        self->mAlpha = alpha;
        self->mTime = 0.0f;
        if (DownwashFogInit(self, blended) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DownwashFogMessage);
    }
    return self;
}
