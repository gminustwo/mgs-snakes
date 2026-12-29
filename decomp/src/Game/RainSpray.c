#include "Game/RainSpray.h"
#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/EffectTools.h"
#include "Game/SmokePlume.h"
#include "Game/StageReset.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Rain that splashes off a figure: dots on those points of its model whose normals look into the wind. */

#define PARTS 22
#define DOTS 16                     /* of each part */

/* The points of one part, from the model's file of the kind 'c'. */
typedef struct SprayPart {
    u8 x0_[0x10];
    s32 mCount;                     /* 0x10 */
    u8 x14_[4];
    Vec4* mPoints;                  /* 0x18 */
    u8 x1c_[0xC];
    Vec4* mNormals;                 /* 0x28 */
    u8 x2c_[0xC];
} SprayPart;
CHECK_SIZEOF(SprayPart, 0x38);

typedef struct RainSpray {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  for messages; nobody sets it */
    u8 x34_[4];
    Control* mControl;              /* 0x38 */
    Object* mObject;                /* 0x3C */
    Angles mRain;                   /* 0x40  against the wind, slowly turned after it */
    u8 x48_[0x10];
    u32 mControlName;               /* 0x58 */
    s32 mPartCount;                 /* 0x5C */
    Prim* mPrim;                    /* 0x60 */
    Matrix* mMatrices[PARTS];       /* 0x64  of the figure's parts */
    Vec4* mPoints[PARTS];           /* 0xBC */
    Vec4* mNormals[PARTS];          /* 0x114 */
    s32 mCounts[PARTS];             /* 0x16C */
    s32* mState;                    /* 0x1C4  its owner's or mOwnState; 0: hidden, -1: it ends */
    s32 mOwnState;                  /* 0x1C8 */
    s32 mIsShown;                   /* 0x1CC */
    f32 x1d0_;                      /* 0x1D0  8000 */
    f32 x1d4_;                      /* 0x1D4  5000 */
    u8 x1d8_[0x10];
} RainSpray;
CHECK_SIZEOF(RainSpray, 0x1E8);


void RainSprayUpdate(RainSpray* self) {
    s32 parts, left, room, buffer;
    Vec4* normal;
    Vec4* point;
    Vec4* out;
    PrimSprite* sprite;
    s32* counts;
    Vec4** points;
    Vec4** normals;
    Matrix** matrix;
    Control* control;
    s32 i, count, yaw;
    Message* message;
    Vec4 way;
    Angles turn;

    if (self->mObject == NULL) {
        ActorEnd(self);
        return;
    }
    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mPrim->mHidden |= 0x3000;
            self->mIsShown = 0;
            self->mOwnState = 0;
            return;
        case 1:
            self->mPrim->mHidden &= ~0x3000;
            self->mIsShown = 1;
            self->mOwnState = 1;
            break;
        case 2:
            self->mPrim->mHidden |= 0x3000;
            ActorEnd(self);
            return;
        }
        message++;
    }
    switch (*self->mState) {
    case 1:
        break;
    case -1:
        self->mPrim->mHidden |= 0x3000;
        ActorEnd(self);
        return;
    case 0:
        self->mPrim->mHidden |= 0x3000;
        self->mIsShown = 0;
        return;
    }
    self->mPrim->mHidden &= ~0x3000;
    self->mIsShown = 1;
    self->mControl = ControlFind(self->mControlName);
    control = self->mControl;
    if (control == NULL) {
        ActorEnd(self);
        return;
    }
    if (control != NULL && !GameStatus(0x10000000)) {
        s32 found;

        if (control->mFlags & 2) {
            found = fn_7F106A30(control->mMap, &control->mPosition, control->xc0_, control->xb4_);
        } else {
            found = self->mControl->mFound;
        }
        if ((found & 2) || (self->mState == &self->mOwnState && (self->mObject->mFlags & 0x1000))) {
            self->mPrim->mHidden |= 0x3000;
            return;
        }
    }
    if (SnakeStatus(0x4000, 0)) {
        self->mPrim->mHidden |= 0x3000;
        return;
    }
    if (self->mIsShown) {
        self->mPrim->mHidden &= ~0x3000;
    } else {
        self->mPrim->mHidden |= 0x3000;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    PrimUseTexture(self->mPrim, gTextureSet);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = -1.0f;
    way.w = 1.0f;
    turn.x = (lbl_7F47ED38.x + 0x80) & 0xFFF;
    yaw = lbl_7F47ED38.y + (s32)(256.0f * Random01() - 128.0f);
    turn.y = (yaw + 0x800) & 0xFFF;
    turn.z = 0;
    fn_7F1C6D5C(&self->mRain, &turn, 0.95f);
    TransformMake(&lbl_7F493220, &self->mRain);
    TransformDirections(&way, &way, 1);
    parts = self->mPartCount;
    out = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    counts = self->mCounts;
    matrix = self->mMatrices;
    points = self->mPoints;
    normals = self->mNormals;
    while (--parts >= 0) {
        TransformSet(*matrix);
        TransformDirections(*normals, *normals, *counts);
        point = *points;
        room = DOTS;
        normal = *normals;
        left = *counts;
        while (--left >= 0) {
            normal->w = PSVECDotProduct(&way, normal);
            if (normal->w > 0.7f) {
                TransformPoints(point, out, 1);
                out->x += 80.0f * RandomBothWays();
                out->y += 80.0f * RandomBothWays();
                out->z += 80.0f * RandomBothWays();
                out++;
                sprite->a = 0x18;
                sprite++;
                if (--room <= 0) {
                    break;
                }
            }
            normal++;
            point++;
        }
        while (--room >= 0) {
            sprite->a = 0;
            sprite++;
            out++;
        }
        counts++;
        matrix++;
        points++;
        normals++;
    }
}

void RainSprayEnd(RainSpray* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

void RainSprayMakePrim(RainSpray* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    for (i = 0; i < self->mPartCount; i++) {
        for (k = 0; k < DOTS; k++) {
            point->x = 0.0f;
            point->y = 0.0f;
            point->z = 0.0f;
            point++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mPartCount * (DOTS * sizeof(Vec4)));
#define MAKE_SPRITES(buffer)                    \
    sprite = prim->mVertices[buffer];           \
    for (i = 0; i < self->mPartCount; i++) {    \
        for (k = 0; k < DOTS; k++) {            \
            sprite->u0 = 0;                     \
            sprite->v0 = 0;                     \
            sprite->u1 = 0x1000;                \
            sprite->v1 = 0x1000;                \
            sprite->mWidth = 50;                \
            sprite->mHeight = 50;               \
            sprite->r = 0x80;                   \
            sprite->g = 0x80;                   \
            sprite->b = 0x80;                   \
            sprite->a = 0x18;                   \
            sprite++;                           \
        }                                       \
    }
    MAKE_SPRITES(0)
    MAKE_SPRITES(1)
}

s32 RainSprayInit(RainSpray* self, Object* object, Control* control, s32 model) {
    Prim* prim;
    Texture* texture;
    SprayPart* parts;
    s32 i;

    self->mControlName = control->mName;
    lbl_80575948 = 1;
    self->mObject = object;
    self->mControl = control;
    self->mPartCount = self->mObject->mPartCount < PARTS ? self->mObject->mPartCount : PARTS;
    prim = self->mPrim = PrimNew(0xA0004, self->mPartCount, DOTS, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x75FFA1);
    RainSprayMakePrim(self, prim, texture);
    self->mPrim->mHidden |= 0x3000;
    parts = ResourceGet(ResourceId(model, 'c'));
    i = self->mPartCount;
    while (--i >= 0) {
        self->mCounts[i] = parts[i].mCount;
        if (self->mCounts[i] > 488) {
            self->mCounts[i] = 488;
        }
        self->mPoints[i] = parts[i].mPoints;
        self->mNormals[i] = parts[i].mNormals;
        self->mMatrices[i] = &object->mParts[i].mMatrix;
    }
    return 0;
}

void* fn_7F206A3C(Object* object, Control* control, s32 model) {
    RainSpray* self = ActorNew(8, kActorNoLowMemory, sizeof(RainSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RainSprayUpdate, (ActorFunc)RainSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mState = &self->mOwnState;
        self->mOwnState = 1;
        self->mIsShown = 1;
        self->mControlName = -1;
        if (RainSprayInit(self, object, control, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F206B10(Object* object, Control* control, s32 model, s32* state) {
    RainSpray* self = ActorNew(8, kActorNoLowMemory, sizeof(RainSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RainSprayUpdate, (ActorFunc)RainSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mState = state;
        self->mIsShown = 1;
        self->x1d0_ = 8000.0f;
        self->x1d4_ = 5000.0f;
        self->mControlName = -1;
        if (RainSprayInit(self, object, control, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
