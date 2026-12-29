#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BeamSources.h"
#include "Game/Effects.h"
#include "Game/LightCone.h"

/* The light in the air in front of a lamp: a row of sprites that get larger and weaker with the distance. */

enum { kPieces = 4, kInPiece = 32, kMostSprites = kPieces * kInPiece, kNotShown = 0x3000, kWideStep = 600 };

typedef struct LightCone {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030  for messages: 0: off, 1: on, -1: it ends; 10 and more go to mOther */
    s32 mMaps;                      /* 0x034 */
    u8 x38_[4];
    f32 mGrow;                      /* 0x03C  0 to 1: more for one who is far away */
    s32 mIsOn;                      /* 0x040 */
    s32 mOther;                     /* 0x044  10: off as well */
    u8 x48_[0x10];
    Vec4 mPlace;                    /* 0x058 */
    Angles mAngles;                 /* 0x068 */
    Vec4 mPoints[kMostSprites];     /* 0x070 */
    Prim* mPrim;                    /* 0x870 */
    u8 x874_[0x44];
    f32 mLength;                    /* 0x8B8 */
    s32 mCount;                     /* 0x8BC */
    s32 mShown;                     /* 0x8C0  so many without mByView */
    s32 mStep;                      /* 0x8C4  the size grows by this */
    s32 mSize;                      /* 0x8C8  of the first one */
    s32 mAlpha;                     /* 0x8CC  of the first one */
    s32 mByView;                    /* 0x8D0  1: how many are shown depends on where it is seen from */
    s32* mIsHidden;                 /* 0x8D4  its owner's, or NULL */
} LightCone;
CHECK_OFFSETOF(LightCone, mPrim, 0x870);
CHECK_SIZEOF(LightCone, 0x8D8);

static void LightConeUpdate(LightCone* self) {
    Matrix matrix;
    Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 way;
    Vec4 toEye;
    Vec4 eye;
    Angles angles;
    Message* message;
    PrimSprite* sprite;
    s32 buffer, shown;
    s32 i, count, step, most;
    f32 distance, goal, change, flatness;

    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        for (i = 0; i < count; i++) {
            if (message->mWords[0] < 10) {
                self->mIsOn = message->mWords[0];
            } else {
                self->mOther = message->mWords[0];
            }
            message++;
        }
    }
    if (self->mIsOn == 0 || self->mOther == 10) {
        self->mPrim->mHidden |= kNotShown;
        BeamSourceRemove(&self->mPlace);
        return;
    }
    if (self->mIsOn == -1) {
        self->mPrim->mHidden |= kNotShown;
        BeamSourceRemove(&self->mPlace);
        ActorEnd(self);
        return;
    }
    if (self->mIsOn == 1) {
        self->mPrim->mHidden &= ~kNotShown;
        PrimUseTexture(self->mPrim, self->mMaps);
        BeamSourceAdd(&self->mPlace, &self->mAngles);
    }
    if (self->mIsHidden != NULL && *self->mIsHidden) {
        self->mPrim->mHidden |= kNotShown;
        return;
    }
    self->mPrim->mHidden &= ~kNotShown;
    eye = gChannels[kChannelMain].mView.mRow[3];
    PSVEC4Subtract(&self->mPlace, &eye, &way);
    distance = VecLength(&way);
    if (distance > 15000.0f) {
        goal = 1.0f;
    } else if (distance > 5000.0f) {
        goal = (distance - 5000.0f) / 10000.0f;
    } else {
        goal = 0.0f;
    }
    if (self->mStep == kWideStep) {
        self->mGrow = 0.05f;
    } else {
        change = goal - self->mGrow;
        if (change > 0.05f) {
            self->mGrow += 0.05f;
        } else if (change < -0.05f) {
            self->mGrow -= 0.05f;
        }
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    fn_7F1C6BF4(&self->mPlace, &eye, &angles);
    TransformMake(&self->mPlace, &angles);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 100.0f;
    TransformPoints(&way, &way, 1);
    TransformMake(&way, &self->mAngles);
    if (self->mByView) {
        TransformMove(&none);
        TransformGet2(&matrix);
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = -1.0f;
        TransformDirections(&way, &way, 1);
        PSVEC4Subtract(&matrix.mRow[3], &eye, &toEye);
        VecNormalize(&toEye, &toEye);
        distance = PSVECDotProduct(&toEye, &way);
        shown = self->mCount * (1.0f - 0.5f * (distance > 0.0f ? distance : -distance));
    } else {
        shown = self->mShown;
    }
    TransformPoints(self->mPoints, self->mPrim->mPoints[buffer], self->mCount);
    sprite = self->mPrim->mVertices[buffer];
    if (self->mByView) {
        for (i = 0; i < shown; i++) {
            sprite->a = (f32)self->mAlpha * (f32)(shown - i) / (f32)shown;
            sprite->mWidth = sprite->mHeight = self->mGrow * (f32)(i * self->mStep) + (f32)self->mSize;
            sprite++;
        }
    } else {
        step = (self->mStep - self->mSize) / shown;
        most = shown;
        if (self->mAlpha > shown) {
            most = self->mAlpha;
        }
        flatness = 0.8f;
        for (i = 0; i < shown; i++) {
            sprite->a = most - i;
            if (sprite->a < 1) {
                sprite->a = 1;
            }
            sprite->mWidth = self->mSize + i * step;
            sprite->mHeight = sprite->mWidth * flatness;
            sprite++;
        }
    }
    for (i = shown; i < self->mCount; i++) {
        sprite->mWidth = sprite->mHeight = 0;
        sprite->a = 0;
        sprite++;
    }
}

static void LightConeEnd(LightCone* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    BeamSourceRemove(&self->mPlace);
}

static void LightConeMakeSprites(LightCone* self, Prim* prim, Texture* texture, s32 pieces, s32 inPiece, s32 brightness) {
    PrimSprite* sprite;
    s32 buffer, piece, i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (piece = 0; piece < pieces; piece++) {
            for (i = 0; i < inPiece; i++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->b = brightness;
                sprite->g = brightness;
                sprite->r = brightness;
                sprite->a = 0;
                sprite++;
            }
        }
    }
    MemClear(prim->mPoints[0], kMostSprites * sizeof(Vec4));
    MemClear(prim->mPoints[1], kMostSprites * sizeof(Vec4));
}

static s32 LightConeInit(LightCone* self, s32 name, s32 maps, Matrix* parent, Vec4* place, Vec4* to, f32 rise, s32 length, s32 lastSize,
                         s32 shown, s32 size, s32 alpha, s32 byView) {
    Texture* texture;
    Prim* prim;
    s32 i;

    self->mName = name;
    self->mMaps = maps;
    self->mAlpha = alpha;
    self->mByView = byView;
    self->mShown = shown;
    self->mPlace = *place;
    if (parent != NULL) {
        self->mAngles = gNoAngles;
    } else {
        fn_7F1C6BF4(&self->mPlace, to, &self->mAngles);
    }
    self->mLength = length;
    self->mCount = shown * 4;
    if (self->mCount > kMostSprites) {
        self->mCount = kMostSprites;
    }
    self->mStep = kWideStep;
    if (lastSize != 0) {
        self->mStep = lastSize / self->mCount + 1;
    }
    self->mGrow = 0.0f;
    self->mIsOn = 1;
    self->mOther = 1;
    self->mSize = size;
    texture = TextureFind(0xBBA1ED);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, kPieces, kInPiece, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mParent = parent;
    prim->mPriority = 0;
    LightConeMakeSprites(self, prim, texture, kPieces, kInPiece, 32);
    for (i = 0; i < kMostSprites; i++) {
        self->mPoints[i].x = 0.0f;
        self->mPoints[i].y = i * rise;
        self->mPoints[i].z = i * self->mLength / 127.0f;
    }
    BeamSourceAdd(&self->mPlace, &self->mAngles);
    return 0;
}

void* NewLightCone(s32 name, s32 maps, Matrix* parent, Vec4* place, Vec4* to, f32 rise, s32 length, s32 lastSize, s32 shown, s32 size,
                   s32 alpha, s32 byView, s32* isHidden) {
    LightCone* self = ActorNew(9, kActorNoLowMemory, sizeof(LightCone), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LightConeUpdate, (ActorFunc)LightConeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsHidden = isHidden;
        if (LightConeInit(self, name, maps, parent, place, to, rise, length, lastSize, shown, size, alpha, byView) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
