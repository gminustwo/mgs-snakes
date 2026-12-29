#include "Game/SmokePlume.h"
#include "Engine/Prim.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"


void WindGet(Vec4* to, f32 scale) {
    Vec4 wind;

    PSVECScale((Vec*)&lbl_7F47ED28, (Vec*)&wind, 0.25f);
    if (lbl_80575900 > 40.0f) {
        to->x = scale * (wind.x / lbl_80575900);
        to->y = scale * (wind.y / lbl_80575900);
        to->z = scale * (wind.z / lbl_80575900);
    } else {
        to->x = wind.x / 20.0f;
        to->y = wind.y / 20.0f;
        to->z = wind.z / 20.0f;
    }
}

static void PuffStart(SmokePuff* puff, PrimSprite* sprite, u8 alpha) {
    puff->mLife = 30.0f * Random01() + 30.0f;
    puff->mPicture = 30.0f * Random01();
    puff->mVelocity.x = 0.0f;
    puff->mVelocity.y = 4.0f * Random01() + 8.0f;
    puff->mVelocity.z = 0.0f;
    puff->mWidth = 120;
    puff->mHeight = 120;
    puff->mAlpha = alpha;
    sprite->a = 0;
}

/* The texture has 8 x 4 pictures of the smoke, 30 of them used. */
static void PuffSetPicture(PrimSprite* sprite, Texture* texture, s32 picture) {
    s32 column, row;

    if (picture >= 30) {
        picture %= 30;
    }
    column = picture % 8;
    row = picture / 8;
    sprite->u0 = 4096.0f * (column / 8.0f);
    sprite->v0 = 4096.0f * (row / 4.0f);
    sprite->u1 = 4096.0f * ((column + 1) / 8.0f);
    sprite->v1 = 4096.0f * ((row + 1) / 4.0f);
}

static void PuffPlace(Vec4* to, SmokePlume* self) {
    to->x = self->mMatrix.mRow[3].x;
    to->y = self->mMatrix.mRow[3].y;
    to->z = self->mMatrix.mRow[3].z;
}

static void PuffEnd(SmokePuff* puff, PrimSprite* sprite, PrimSprite* other) {
    puff->mIsAlive = 0;
    sprite->mHeight = 0;
    sprite->mWidth = 0;
    other->mHeight = 0;
    other->mWidth = 0;
}

static void SmokePlumeFade(SmokePlume* self) {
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

void SmokePlumeUpdate(SmokePlume* self) {
    Vec4 wind;
    Vec4* point;
    Vec4* pointBefore;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    SmokePuff* puff;
    s32 i, buffer;
    s32 gone = 0;

    if (self->mLife >= 0) {
        self->mLife -= 5;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    point = self->mPrim->mPoints[buffer];
    pointBefore = self->mPrim->mPoints[1 - buffer];
    SmokePlumeFade(self);
    if (self->mInWind) {
        WindGet(&wind, 8.0f);
    }
    for (i = 0; i < kSmokePuffs; sprite++, spriteBefore++, point++, pointBefore++, i++) {
        puff = &self->mPuffs[i];
        if (self->mPuffs[i].mDelay > 0.0f) {
            self->mPuffs[i].mDelay -= 1.0f;
            sprite->mHeight = 0;
            sprite->mWidth = 0;
            continue;
        }
        if (!puff->mIsAlive) {
            gone++;
            continue;
        }
        self->mPuffs[i].mLife -= 1.0f;
        if (self->mPuffs[i].mLife < 0.0f) {
            PuffPlace(point, self);
            *pointBefore = *point;
            if (self->mState != 1 && (self->mLife >= 0 || self->mForever)) {
                PuffStart(puff, sprite, self->mAlpha);
                if (self->mHasSize) {
                    puff->mWidth = self->mWidth;
                    puff->mHeight = self->mHeight;
                }
            } else {
                PuffEnd(puff, sprite, spriteBefore);
            }
        } else {
            PSVEC4Add(pointBefore, &puff->mVelocity, point);
            if (self->mInWind) {
                PSVEC4Add(point, &wind, point);
            }
            if (puff->mLife < 20.0f) {
                sprite->a = puff->mAlpha * puff->mLife / 20.0f;
            } else if (puff->mAlpha - spriteBefore->a > 16) {
                sprite->a = spriteBefore->a + 16;
            } else {
                sprite->a = puff->mAlpha;
            }
        }
        PuffSetPicture(sprite, self->mTexture, self->mPuffs[i].mPicture);
        sprite->mWidth = puff->mWidth;
        sprite->mHeight = puff->mHeight;
        puff->mWidth += 4;
        puff->mHeight += 4;
        self->mPuffs[i].mPicture += 60.0f * (2.0f * Random01()) / 60.0f;
        if (self->mPuffs[i].mPicture > 30.0f) {
            self->mPuffs[i].mPicture -= 30.0f;
        }
    }
    if (self->mEndsItself && gone == kSmokePuffs) {
        ActorEnd(self);
    }
}

void SmokePlumeWait(SmokePlume* self) {
}

void SmokePlumeEnd(SmokePlume* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SmokePlumeSetUp(SmokePlume* self, Prim* prim, Texture* texture, u32 color) {
    Vec4* point;
    PrimSprite* sprite;
    SmokePuff* puff;
    s32 i;
    u8 b, g, r;
    f32 delay = 0.0f;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    r = color & 0xFF;
    g = (color >> 8) & 0xFF;
    b = (color >> 16) & 0xFF;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kSmokePuffs; i++) {
        puff = &self->mPuffs[i];
        PuffPlace(point, self);
        PuffStart(puff, sprite, self->mAlpha);
        if (self->mHasSize) {
            puff->mWidth = self->mWidth;
            puff->mHeight = self->mHeight;
        }
        puff->mDelay = delay;
        puff->mIsAlive = 1;
        delay += 10.0f * Random01() + 5.0f;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        PuffSetPicture(sprite, self->mTexture, puff->mPicture);
        sprite->a = self->mAlpha;
        sprite++;
        point++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSmokePuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSmokePuffs * sizeof(PrimSprite));
    return 1;
}

static s32 SmokePlumeInit(SmokePlume* self, u32 color) {
    Prim* prim;

    prim = self->mPrim = PrimNew(kPrimSprites | kPrimTextured | kPrimBlended, kSmokePuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = TextureFind(0xF7C767);
    SmokePlumeSetUp(self, prim, self->mTexture, color);
    return 0;
}

/* 0 begins, 1 stops, 2 changes its alpha to value[1] within value[2] frames, 0x8000 moves it. */
s32 SmokePlumeMessage(void* p, s32 message, s32 value) {
    SmokePlume* self = p;

    switch (message) {
    case 0:
        if (self->mState == -1) {
            ActorSetUpdate(self, (ActorFunc)SmokePlumeUpdate);
            self->mState = 0;
        }
        break;
    case 1:
        if (self->mState == 0) {
            self->mState = 1;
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
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

SmokePlume* NewSmokePlume(const Matrix* at, s32 life, u32 color) {
    SmokePlume* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokePlume), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokePlumeWait, (ActorFunc)SmokePlumeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mLife = life;
        self->mState = -1;
        self->mAlpha = color >> 24;
        self->mEndsItself = 0;
        self->mHasSize = 0;
        self->mForever = 0;
        self->mInWind = 0;
        if (SmokePlumeInit(self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, SmokePlumeMessage);
    }
    return self;
}
