#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/BreakLamp.h"
#include "Game/Effects.h"
#include "Game/PointPlace.h"
#include "Runtime/String.h"

/* The green glow of a lamp that can be shot (Game/BreakLamp.c): three sprites in one place that grow brighter and darker. When the lamp
   breaks it flickers with sparks around it, then flashes once and goes out. */

enum { kSprites = 3, kPoints = 1 };

typedef struct BreakLampGlow {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4 mPlace;                    /* 0x34 */
    Angles mTurn;                   /* 0x44 */
    u8 x4c_[4];
    Vec4 mColor;                    /* 0x50  red, green, blue, alpha, 0 to 255 */
    s32 mTime;                      /* 0x60  since it broke */
    s32 mWait;                      /* 0x64  at its brightest and darkest */
    f32 mWay;                       /* 0x68  1: brighter, -1: darker */
    s32 mMost[kSprites];            /* 0x6C  each one's brightest alpha */
    Control* mControl;              /* 0x78  what the lamp is part of */
    s32 mIsAlone;                   /* 0x7C  0: goes with a part of mControl's body */
    s32 mPart;                      /* 0x80 */
    u8 x84_[4];
    s32 mMap;                       /* 0x88 */
    s32 (*mAct)(struct BreakLampGlow* self);     /* 0x8C */
} BreakLampGlow;
CHECK_SIZEOF(BreakLampGlow, 0x90);


static s32 GlowEndAct(BreakLampGlow* self);
static s32 GlowFade(BreakLampGlow* self);

static Vec4 sBroken = {40.0f, 255.0f, 100.0f, 0.0f};    /* the color while it flickers: x, y: green, lowest and highest; z: blue at most */

static void GlowSetAlpha(PrimSprite* sprite, BreakLampGlow* self) {
    sprite->a = self->mColor.w;
}

static s32 GlowPlace(BreakLampGlow* self) {
    Vec4* point;
    Vec4 at;
    s32 i;

    if (self->mIsAlone == 0) {
        MatrixTurned(&self->mControl->mBody->mObject->mParts[self->mPart].mMatrix, &self->mPrim->mMatrix);
        self->mPrim->mGroups = self->mMap = self->mControl->mMapBit;
    }
    at = self->mPlace;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (i = 0; i < kSprites; i++) {
        *point++ = at;
    }
    return 0;
}

/* Where x is between a and b, but between c and d. */
#define BETWEEN(x, a, b, c, d) ((c) + ((d) - (c)) * ((x) - (a)) / ((b) - (a)))

static s32 GlowBreak(BreakLampGlow* self) {
    PrimSprite* sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    s32 i;

    if (self->mTime < 40) {
        f32 low, high;

        self->mTime++;
        low = sBroken.x;
        high = sBroken.y;
        if (self->mWait == 0) {
            self->mColor.y += 220.0f * self->mWay;
            if (self->mColor.y >= high) {
                self->mColor.y = high;
                if (self->mWay == 1.0f) {
                    self->mWait = 1;
                    self->mWay = -1.0f;
                }
            }
            if (self->mColor.y <= low) {
                self->mColor.y = low;
                if (self->mWay == -1.0f) {
                    self->mWait = (u32)Random() % 20;
                    self->mWay = 1.0f;
                }
            }
            self->mColor.z = BETWEEN(self->mColor.y, low, high, low, sBroken.z);
        } else {
            self->mWait--;
        }
    } else {
        Matrix matrix;
        Vec4 at;
        Vec4 color;
        Angles turn;
        Angles range;

        self->mColor = sBroken;
        self->mAct = GlowFade;
        range.y = range.x = 0x178;
        range.z = 0;
        color.x = 255.0f;
        color.y = 128.0f;
        color.z = 128.0f;
        color.w = 50.0f;
        if (self->mIsAlone == 0) {
            MatrixTranspose(&self->mPrim->mMatrix, &matrix);
            PointPlace(&at, &matrix, &self->mPlace);
            turn.x = self->mControl->mRotation.x + self->mTurn.x;
            turn.y = self->mControl->mRotation.y + self->mTurn.y;
            turn.z = self->mControl->mRotation.z + self->mTurn.z;
        } else {
            at = self->mPlace;
            turn = self->mTurn;
        }
        fn_7F1D49C8(24, &at, &turn, &range, 36.0f, 36.0f, 0.0f, 0.5f, &color, 20);
        LightAddPoint(&at, 400.0f, 800.0f, 0x282850, 0x300);
    }
    for (i = 0; i < kSprites; i++) {
        GlowSetAlpha(sprite, self);
        sprite++;
    }
    GlowPlace(self);
    return 0;
}

static s32 GlowFade(BreakLampGlow* self) {
    PrimSprite* sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    s32 i;
    f32 low = 0.0f;
    f32 high = sBroken.y;

    self->mColor.y -= 3.0f;
    if (self->mColor.y > low) {
        self->mColor.z = BETWEEN(self->mColor.y, low, high, low, sBroken.z);
        self->mColor.x = BETWEEN(self->mColor.y, low, high, low, sBroken.x);
    } else {
        self->mColor.x = low;
        self->mColor.y = low;
        self->mColor.z = low;
        self->mAct = GlowEndAct;
    }
    for (i = 0; i < kSprites; i++) {
        GlowSetAlpha(sprite, self);
        sprite++;
    }
    GlowPlace(self);
    return 0;
}

static s32 GlowEndAct(BreakLampGlow* self) {
    ActorEnd(self);
    return 0;
}

static s32 GlowMessage(void* data, s32 message, s32 value) {
    BreakLampGlow* self = data;

    switch (message) {
    case kGlowBreaks:
        self->mAct = GlowBreak;
        break;
    case kGlowEnds:
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static void GlowUpdate(BreakLampGlow* self) {
    self->mPrim->mBuffer ^= 1;
    self->mAct(self);
}

static s32 GlowShine(BreakLampGlow* self) {
    PrimSprite* sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    PrimSprite* last = self->mPrim->mVertices[1 - self->mPrim->mBuffer];
    s32 i;
    s32 alpha;

    for (i = 0; i < kSprites; i++) {
        alpha = last->a;
        if (self->mWait == 0) {
            if (self->mWay < 0.0f) {
                alpha--;
                if (alpha <= 8) {
                    alpha = 8;
                    if (i == 0) {
                        self->mWait = 40;
                        self->mWay = 1.0f;
                    }
                }
            } else {
                alpha++;
                if (alpha > self->mMost[i]) {
                    alpha = self->mMost[i];
                    if (i == 0) {
                        self->mWait = 20;
                        self->mWay = -1.0f;
                    }
                }
            }
            self->mColor.w = (u8)alpha;
        } else {
            self->mWait--;
            self->mColor.w = (u8)alpha;
        }
        GlowSetAlpha(sprite, self);
        sprite++;
        last++;
    }
    GlowPlace(self);
    return 0;
}

static void GlowEnd(BreakLampGlow* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 GlowInit(BreakLampGlow* self, Control* control, Vec4* place, const Angles* turn, s32 isAlone, s32 part, s32 map) {
    Prim* prim;
    Vec4 at;
    Vec4 offset = {-57.5f, 117.0f, 125.0f, 1.0f};
    Texture* texture;
    PrimSprite* sprite;
    Vec4* point;
    s32 size;
    s32 i, k;

    self->mMap = map;
    gCurrentMap = map;
    MapSetCurrent(map);
    self->mWay = 1.0f;
    self->mWait = 0;
    self->mTime = 0;
    self->mIsAlone = isAlone;
    self->mPart = part;
    ActorSetMessage(self, GlowMessage);
    texture = TextureFind(0x3DF121);
    prim = PrimNew(0xE0004, kSprites, kPoints, 0);
    self->mPrim = prim;
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 1000;
    self->mTurn = *turn;
    TransformMake(place, turn);
    TransformPoints(&offset, &self->mPlace, 1);
    self->mControl = control;
    self->mAct = GlowShine;
    self->mColor.x = 32.0f;
    self->mColor.y = 164.0f;
    self->mColor.z = 100.0f;
    self->mColor.w = 48.0f;
    self->mMost[0] = 32;
    self->mMost[1] = 16;
    self->mMost[2] = 8;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    size = 100;
    for (i = 0; i < kSprites; i++) {
        for (k = 0; k < kPoints; k++) {
            *point = at;            /* never set: a mistake of the game's. GlowPlace sets them every frame */
            point++;
            sprite->u0 = 0;
            sprite->v0 = 0x1000;
            sprite->u1 = 0x1000;
            sprite->v1 = 0;
            sprite->mWidth = size;
            sprite->mHeight = size;
            sprite->r = self->mColor.x;
            sprite->g = self->mColor.y;
            sprite->b = self->mColor.z;
            sprite->a = self->mColor.w;
            sprite++;
        }
        self->mColor.w *= 0.5f;
        size *= 1.4f;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSprites * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSprites * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0xE000;
    return 0;
}

void* NewBreakLampGlow(Control* control, Vec4* place, const Angles* turn, s32 isAlone, s32 part, s32 map) {
    BreakLampGlow* self = ActorNew(6, kActorNoLowMemory, sizeof(BreakLampGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlowUpdate, (ActorFunc)GlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GlowInit(self, control, place, turn, isAlone, part, map) < 0) {
            ActorEnd(&self);        /* the variable's address: a mistake of the game's */
            return NULL;
        }
    }
    return self;
}
