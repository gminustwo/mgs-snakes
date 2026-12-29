#include "Engine/Actor.h"
#include "Engine/Refraction.h"
#include "Engine/System.h"
#include "Game/Effects.h"
#include "Game/GlassObject.h"
#include "Sdk/MTX.h"

/* An object in optical camouflage: as long as the actor is there one sees through it (Engine/Refraction.c). Cutscenes send it
   messages. Times are 300 a second. */

enum { kTicksPerFrame = 5 };

#define kDegree (3.1415927f / 180.0f)

enum {                              /* messages, and what follows their first word */
    kGlassColor = 0,                /* red, green, blue, half of alpha, time */
    kGlassXC = 1,                   /* a number for RefractionSetXC */
    kGlassShadow = 2,
    kGlassMatrix = 3                /* three angles in degrees, three scales, time */
};

typedef struct GlassObject {
    Actor mActor;                   /* 0x00 */
    Object* mObject;                /* 0x30 */
    s32 x34_;                       /* 0x34  what it was made with; not used */
    u8 x38_[4];
    s32 mColorTime;                 /* 0x3C */
    s32 mColorEnd;                  /* 0x40 */
    GXColor mColorFrom;             /* 0x44 */
    GXColor mColorTo;               /* 0x48 */
    s32 mXC;                        /* 0x4C */
    s32 mMatrixTime;                /* 0x50 */
    s32 mMatrixEnd;                 /* 0x54 */
    s32 mTurnFrom[3];               /* 0x58 */
    s32 mTurnTo[3];                 /* 0x64 */
    s32 mScaleFrom[3];              /* 0x70 */
    s32 mScaleTo[3];                /* 0x7C */
    s32 mColorMoves;                /* 0x88 */
    s32 mMatrixMoves;               /* 0x8C */
} GlassObject;
CHECK_SIZEOF(GlassObject, 0x90);

static s32 NumberBetween(s32 from, s32 to, f32 time, f32 end) {
    f32 part = end == 0.0f ? 1.0f : time / end;

    return from + part * (to - from);
}

static void ColorBetween(GXColor* color, GXColor from, GXColor to, f32 time, f32 end);

static void GlassObjectUpdate(GlassObject* self) {
    if (self->mColorMoves != 0) {
        GXColor color;

        self->mColorTime += (gFrameTicks + 1) * kTicksPerFrame;
        if (self->mColorTime > self->mColorEnd) {
            self->mColorTime = self->mColorEnd;
            self->mColorMoves = 0;
        }
        ColorBetween(&color, self->mColorFrom, self->mColorTo, self->mColorTime, self->mColorEnd);
        RefractionSetColor(self->mObject, color);
    }
    if (self->mMatrixMoves != 0) {
        s32 turnX, turnY, turnZ, scaleX, scaleY, scaleZ;
        Mtx matrix;

        self->mMatrixTime += (gFrameTicks + 1) * kTicksPerFrame;
        if (self->mMatrixTime > self->mMatrixEnd) {
            self->mMatrixTime = self->mMatrixEnd;
            self->mMatrixMoves = 0;
        }
        turnX = NumberBetween(self->mTurnFrom[0], self->mTurnTo[0], self->mMatrixTime, self->mMatrixEnd);
        turnY = NumberBetween(self->mTurnFrom[1], self->mTurnTo[1], self->mMatrixTime, self->mMatrixEnd);
        turnZ = NumberBetween(self->mTurnFrom[2], self->mTurnTo[2], self->mMatrixTime, self->mMatrixEnd);
        scaleX = NumberBetween(self->mScaleFrom[0], self->mScaleTo[0], self->mMatrixTime, self->mMatrixEnd);
        scaleY = NumberBetween(self->mScaleFrom[1], self->mScaleTo[1], self->mMatrixTime, self->mMatrixEnd);
        scaleZ = NumberBetween(self->mScaleFrom[2], self->mScaleTo[2], self->mMatrixTime, self->mMatrixEnd);
        /* each of these begins anew: only the scale is left. The game's mistake. */
        PSMTXRotRad(matrix, 'X', kDegree * turnX);
        PSMTXRotRad(matrix, 'Y', kDegree * turnY);
        PSMTXRotRad(matrix, 'Z', kDegree * turnZ);
        PSMTXTrans(matrix, scaleX, scaleY, scaleZ);
        RefractionSetMatrix(self->mObject, matrix);
    }
}

static void ColorBetween(GXColor* color, GXColor from, GXColor to, f32 time, f32 end) {
    u8 r, g, b, a;
    f32 part = end == 0.0f ? 1.0f : time / end;

    r = from.r;
    r += (s32)(part * (to.r - r));
    g = from.g;
    g += (s32)(part * (to.g - g));
    b = from.b;
    b += (s32)(part * (to.b - b));
    a = from.a;
    a += (s32)(part * (to.a - a));
    color->r = r;
    color->g = g;
    color->b = b;
    color->a = a;
}

static void GlassObjectEnd(GlassObject* self) {
    RefractionRemove(self->mObject);
}

static s32 GlassObjectInit(GlassObject* self, Object* object, s32 x34) {
    self->x34_ = x34;
    self->mObject = object;
    RefractionAdd(object, self->mColorTo, self->mXC);
    self->mColorTime = 0;
    self->mColorEnd = 0;
    self->mMatrixTime = 0;
    self->mMatrixEnd = 0;
    self->mTurnFrom[0] = 0;
    self->mTurnFrom[1] = 0;
    self->mTurnFrom[2] = 0;
    self->mTurnTo[0] = 0;
    self->mTurnTo[1] = 0;
    self->mTurnTo[2] = 0;
    self->mScaleFrom[0] = 0;
    self->mScaleFrom[1] = 0;
    self->mScaleFrom[2] = 0;
    self->mScaleTo[0] = 0;
    self->mScaleTo[1] = 0;
    self->mScaleTo[2] = 0;
    self->mColorMoves = 0;
    self->mMatrixMoves = 0;
    return 0;
}

static s32 GlassObjectMessage(GlassObject* self, s32 message, s32 value) {
    s32* words = (s32*)value;
    Mtx matrix;
    s32 alpha;

    switch (message) {
    case kGlassColor:
        alpha = words[4] * 2;
        if (alpha > 255) {
            alpha = 255;
        }
        self->mColorTime = 0;
        self->mColorEnd = words[5];
        self->mColorFrom = self->mColorTo;
        self->mColorTo = (GXColor){words[1], words[2], words[3], alpha};
        self->mColorMoves = 1;
        break;
    case kGlassXC:
        self->mXC = words[1];
        RefractionSetXC(self->mObject, self->mXC);
        break;
    case kGlassShadow:
        RefractionSwitchShadow(self->mObject);
        break;
    case kGlassMatrix:
        self->mMatrixMoves = 1;
        self->mMatrixTime = 0;
        self->mMatrixEnd = words[7];
        self->mTurnTo[0] = words[1];
        self->mTurnTo[1] = words[2];
        self->mTurnTo[2] = words[3];
        self->mScaleTo[0] = words[4];
        self->mScaleTo[1] = words[5];
        self->mScaleTo[2] = words[6];
        PSMTXIdentity(matrix);
        RefractionSetMatrix(self->mObject, matrix);
        RefractionSwitchMatrix(self->mObject);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* fn_7F2D02B8(Object* object, s32 x34) {
    GlassObject* self = ActorNew(8, 0x2000, sizeof(GlassObject), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlassObjectUpdate, (ActorFunc)GlassObjectEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mColorFrom = (GXColor){10, 15, 10, 255};
        self->mColorTo = (GXColor){10, 15, 10, 255};
        self->mXC = 1;
        if (GlassObjectInit(self, object, x34) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)GlassObjectMessage);
    }
    return self;
}

void* fn_7F2D03A0(Object* object, s32 x34) {
    GlassObject* self = ActorNew(8, 0x2000, sizeof(GlassObject), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlassObjectUpdate, (ActorFunc)GlassObjectEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mColorFrom = (GXColor){10, 15, 10, 255};
        self->mColorTo = (GXColor){10, 15, 10, 255};
        self->mXC = 0;
        if (GlassObjectInit(self, object, x34) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)GlassObjectMessage);
    }
    return self;
}
