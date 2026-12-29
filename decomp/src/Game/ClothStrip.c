#include "Game/ClothStrip.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/VectorWork.h"
#include "Game/BoneChain.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/JeepSnake.h"
#include "Game/Scene.h"
#include "Game/Status.h"
#include "Runtime/Math.h"
#include "Sdk/MTX.h"

#define PI 3.1415927f

typedef struct ClothStrip {
    Actor mActor;                   /* 0x000 */
    Object* mObject;                /* 0x030 */
    Lighting mLighting;             /* 0x034 */
    BoneChain mChain;               /* 0x0B4 */
    s32 mName;                      /* 0x154 */
    s32 mIsOn;                      /* 0x158 */
    Vec4 mSway;                     /* 0x15C  something that pushes it to and fro: how much, */
    Vec4 mPush;                     /* 0x16C  and now */
    s32 mPeriod;                    /* 0x17C  frames */
    s32 mAngle;                     /* 0x180  degrees */
    s32 mStep;                      /* 0x184 */
    u8 mFollows;                    /* 0x188  it is seen when its body is */
    s32 mWait;                      /* 0x18C  frames until it begins to move */
} ClothStrip;
CHECK_SIZEOF(ClothStrip, 0x190);

static void StripSway(ClothStrip* self) {
    f32 wave = cos(PI * (self->mAngle / 180.0f));

    self->mPush.x = self->mSway.x * wave;
    self->mPush.y = self->mSway.y * wave;
    self->mPush.z = self->mSway.z * wave;
    self->mAngle += self->mStep;
    if (self->mAngle > 360) {
        self->mAngle = self->mAngle % 360;
    }
}

void RefractionCopy(Object* from, Object* to) {
    Mtx matrix;
    GXColor color;
    s8 xc, ownMatrix, shadow;
    s8 toOwnMatrix, toShadow;
    s8 added, alpha;

    if (from->mFlags & 0x4000080) {
        toOwnMatrix = 0;
        toShadow = 0;
        added = 0;
        alpha = 0;
        RefractionGetAdded(from, &added, &alpha);
        RefractionSetAdded(to, added);
        RefractionSetAlpha(to, alpha);
        RefractionGet(from, &color, matrix, &xc, &ownMatrix, &shadow);
        if (!(to->mFlags & 0x4000080)) {
            RefractionAdd(to, color, xc);
        } else {
            RefractionGet(to, NULL, NULL, NULL, &toOwnMatrix, &toShadow);
        }
        if (toOwnMatrix != ownMatrix) {
            RefractionSwitchMatrix(to);
        }
        if (toShadow != shadow) {
            RefractionSwitchShadow(to);
        }
        RefractionSetColor(to, color);
        RefractionSetXC(to, xc);
        RefractionSetMatrix(to, matrix);
    } else if (to->mFlags & 0x4000080) {
        RefractionRemove(to);
    }
}

static void StripUpdate(ClothStrip* self) {
    s32 grounds = gShownGrounds;
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--) {
        switch (message->mWords[0]) {
        case 0:
            switch (message->mWords[1]) {
            case 0:
            case 1:
                self->mIsOn = message->mWords[1];
                break;
            case -1:
                self->mIsOn ^= 1;
                break;
            }
            break;
        case 1:
            ActorEnd(self);
            break;
        }
        message++;
    }
    if (self->mChain.mBody != NULL && self->mChain.mPart != -1 && self->mFollows) {
        if (self->mChain.mBody->mShadow == NULL) {
            self->mObject->mTextures = self->mChain.mBody->mObject->mTextures;
            self->mObject->mLights = self->mChain.mBody->mObject->mLights;
            ObjectSetLighting(self->mObject, self->mChain.mBody->mObject->mLight);
        } else {
            self->mObject->mTextures = self->mChain.mBody->mShadow->mTextures;
        }
        if (self->mChain.mIsShown) {
            self->mObject->mFlags &= ~0x3000;
            self->mObject->mFlags |= 0x1000000;
        } else if (self->mIsOn) {
            s32 hidden = 0xF;

            if (self->mChain.mBody->mShadow != NULL) {
                hidden &= (self->mChain.mBody->mShadow->mFlags & 0xF00) >> 8;
            }
            hidden &= ((self->mChain.mBody->mObject->mFlags & 0xF000)
                       | (u32)(self->mChain.mBody->mObject->mParts[self->mChain.mPart].mFlags & 0xF000)) >> 12;
            self->mObject->mFlags = self->mObject->mFlags & ~0xF000 | hidden << 12;
            if ((hidden << 12 & 0x3000) == 0x3000) {
                self->mObject->mFlags &= ~0x1000000;
            } else {
                self->mObject->mFlags |= 0x1000000;
            }
        } else {
            self->mObject->mFlags |= 0x3000;
            self->mObject->mFlags &= ~0x1000000;
        }
    } else if (self->mChain.mIsShown) {
        self->mObject->mFlags &= ~0x3000;
        self->mObject->mFlags |= 0x1000000;
    } else {
        self->mObject->mFlags |= 0x3000;
        self->mObject->mFlags &= ~0x1000000;
    }
    if (self->mChain.mBody != NULL && self->mFollows) {
        RefractionCopy(self->mChain.mBody->mObject, self->mObject);
    }
    if (GameStatus(0x10000000) && lbl_805732E4 & 1) {
        BoneChainReset(self->mObject, &self->mChain);
    }
    StripSway(self);
    BoneChainMove(self->mObject, grounds, &self->mChain, &self->mPush);
}

static void StripEnd(ClothStrip* self) {
    BoneChainFree(self->mObject, &self->mChain);
    if (self->mObject != NULL) {
        if (self->mObject->mFlags & 0x4000080) {
            RefractionRemove(self->mObject);
        }
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

/* Its first frames: it hangs still. */
static void StripWait(ClothStrip* self) {
    self->mWait--;
    BoneChainReset(self->mObject, &self->mChain);
    if (self->mWait <= 0) {
        ActorSetUpdate(self, (ActorFunc)StripUpdate);
    } else {
        StripUpdate(self);
    }
}

static s32 StripMakeObject(ClothStrip* self, s32 model) {
    if ((self->mObject = ObjectNew(ResourceGet(ResourceId(model, 'k')), 0x1000122, 0)) == NULL) {
        return 0;
    }
    ObjectShow(self->mObject);
    self->mObject->mFlags |= 0x3000;
    return 1;
}

#define SET_KIND(chain, number)                                      \
    (chain).mMass = lbl_7F467BE8[number].mMass;                      \
    (chain).mInverseMass = 1.0f / (chain).mMass;                     \
    (chain).x5c_ = lbl_7F467BE8[number].x00_;                        \
    (chain).x68_ = -lbl_7F467BE8[number].x08_;                       \
    (chain).x6c_ = -lbl_7F467BE8[number].x0c_;                       \
    (chain).x70_ = lbl_7F467BE8[number].x10_;                        \
    (chain).x98_ = lbl_7F467BE8[number].x14_;                        \
    (chain).x9c_ = lbl_7F467BE8[number].x18_

static void StripRead(ClothStrip* self) {
    Vec4 at;
    s32 place[3];
    s32 angles[3];
    s32 sway[3];
    Angles turn;

    self->mChain.mMass = 0.001f;
    self->mChain.mInverseMass = 1.0f / self->mChain.mMass;
    self->mChain.x5c_ = 0.001f;
    self->mChain.x68_ = -0.0001f;
    self->mChain.x6c_ = -1.0f;
    self->mChain.x70_ = 100;
    self->mSway = lbl_7F493220;
    self->mPush = lbl_7F493220;
    self->mPeriod = 0;
    self->mAngle = 0;
    self->mStep = 0;
    self->mChain.mSize = 1.2f;
    self->mChain.x78_ = 0;
    self->mChain.mIsShown = 0;
    self->mChain.x80_ = 0;
    self->mChain.mParent = NULL;
    self->mChain.mMatrix = kIdentity;
    VEC4_CLEAR(at);
    turn = gNoAngles;
    self->mChain.mBody = NULL;
    self->mChain.mPart = -1;
    self->mChain.mModel = NULL;
    self->mChain.x98_ = 0.0f;
    self->mChain.x9c_ = 0.0f;
    if (ScriptFind('d') != NULL) {
        s32 kind = ScriptNextNumber();

        SET_KIND(self->mChain, kind);
    }
    if (ScriptFind('x') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &at);         /* reads one number too many */
    }
    at.w = 1.0f;
    if (ScriptFind('y') != NULL) {
        Control* control = ControlFind(ScriptNextNumber());

        if (control != NULL) {
            if ((self->mChain.mBody = control->mBody) == NULL) {
                self->mChain.mBody = (Body*)((u8*)control + 0x190);     /* guess: the body of one of the owners of controls */
            }
        }
    }
    if (ScriptFind('t') != NULL) {
        self->mFollows = 0;
    } else {
        self->mFollows = 1;
    }
    if (ScriptFind('z') != NULL) {
        self->mChain.mPart = ScriptNextNumber();
    }
    if (self->mChain.mBody != NULL) {
        if (self->mChain.mPart != -1) {
            self->mChain.mParent = &self->mChain.mBody->mObject->mParts[self->mChain.mPart].mMatrix;
            if (self->mChain.mBody->mObject != NULL) {
                ObjectSetLighting(self->mObject, self->mChain.mBody->mObject->mLight);
            } else {
                ObjectSetLighting(self->mObject, self->mChain.mBody->mShadow->mLight);
            }
        }
    } else {
        LightsAt(&at, &self->mLighting, &self->mObject->mLights);
        ObjectSetLighting(self->mObject, &self->mLighting);
    }
    if (ScriptFind('b') != NULL) {
        self->mChain.mModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
    }
    if (ScriptFind('m') != NULL) {
        s32 number = ScriptNextNumber();
        f32 mass = 0.001f * number;

        self->mChain.mMass = mass;
        self->mChain.mInverseMass = 1.0f / mass;
    }
    if (ScriptFind('i') != NULL) {
        self->mChain.mInverseMass = ScriptNextNumber() / 100.0f;
    }
    if (ScriptFind('p') != NULL) {
        s32 number = ScriptNextNumber();

        self->mChain.x5c_ = 0.000001f * number;
    }
    if (ScriptFind('k') != NULL) {
        s32 number = ScriptNextNumber();

        self->mChain.x68_ = -(0.000001f * number);
    }
    if (ScriptFind('e') != NULL) {
        s32 number = ScriptNextNumber();
        f32 value = 0.001f * number + 1.0f;

        self->mChain.x6c_ = -value;
    }
    if (ScriptFind('l') != NULL) {
        self->mChain.x70_ = ScriptNextNumber();
    }
    if (ScriptFind('o') != NULL) {
        s32 number = ScriptNextNumber();

        self->mChain.mSize = 0.01f * number;
    }
    if (ScriptFind('w') != NULL) {
        s32 number = ScriptNextNumber();

        self->mChain.x98_ = 0.01f * number;
    }
    if (ScriptFind('j') != NULL) {
        s32 number = ScriptNextNumber();

        self->mChain.x9c_ = 0.01f * number;
    }
    if (ScriptFind('f') != NULL) {
        self->mChain.x78_ = ScriptNextNumber() != 0;
    }
    if (ScriptFind('v') != NULL) {
        self->mChain.mIsShown = 1;
    }
    if (ScriptFind('h') != NULL) {
        self->mChain.x80_ = ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), angles);
        turn.x = angles[0];
        turn.y = angles[1];
        turn.z = angles[2];
    }
    if (ScriptFind('a') != NULL) {
        f32 part;

        ScriptInts(ScriptMore(), sway);
        self->mSway.x = 0.001 * sway[0];
        self->mSway.y = 0.001 * sway[1];
        self->mSway.z = 0.001 * sway[2];
        self->mPeriod = ScriptNextNumber();
        part = 1.0f / self->mPeriod;
        self->mStep = 360 / self->mPeriod;
        self->mPush.x = self->mSway.x / part;
        self->mPush.y = self->mSway.y / part;
        self->mPush.z = self->mSway.z / part;
        self->mPush.w = 0.0f;
    }
    TransformSet(&kIdentity);
    TransformTurnYXZ(&turn);
    TransformGet2(&self->mChain.mMatrix);
    self->mChain.mMatrix.mRow[3] = at;
}

/* Works out the way from the last bone, pushed, back to where the strip begins; nothing is done with it. */
static void StripMeasure(ClothStrip* self) {
    ModelPart* parts;
    s32 count;
    s32 i;
    Vec4 start;
    f32 step[4];

    count = self->mObject->mModel->mSkeleton;
    parts = self->mObject->mModel->mLevel->mParts;
    if (self->mChain.mParent != NULL) {
        gVuMatrix = *self->mChain.mParent;
        gVuMatrix2 = self->mChain.mMatrix;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    } else {
        gVuMatrix3 = self->mChain.mMatrix;
    }
    gVuVec.x = gVuVec.y = gVuVec.z = gVuVec.w = 0.0f;
    gVuVec3.x = gVuVec3.y = gVuVec3.z = gVuVec3.w = 0.0f;
    gVuVec.w = 1.0f;
    MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec2);
    start = gVuVec2;
    for (i = 1; i < count; i++) {
        MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec3);
        step[0] = parts[i].x20_.x;
        step[1] = parts[i].x20_.y;
        step[2] = parts[i].x20_.z;
        gVuVec2 = *(Vec4*)step;                 /* its w is never set */
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
    }
    MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec3);
    gVuVec = self->mSway;
    PSVECAdd(&gVuVec, &gVuVec3, &gVuVec3);
    gVuVec = start;
    PSVECSubtract(&gVuVec, &gVuVec3, &gVuVec3);
}

static s32 StripInitFromScript(ClothStrip* self) {
    s32 model;

    if (!ScriptModelName(&model)) {
        return 0;
    }
    if (!StripMakeObject(self, model)) {
        return 0;
    }
    StripRead(self);
    if (!BoneChainMake(self->mObject, &self->mChain)) {
        return 0;
    }
    StripMeasure(self);
    self->mIsOn = 1;
    return 1;
}

void* StripScript(s32 name) {
    ClothStrip* self;

    if (JeepSnakeIsThere()) {
        self = ActorNew(8, 0x2000, sizeof(ClothStrip), 1);
    } else {
        self = ActorNew(8, 0x2000, sizeof(ClothStrip), 0);
    }
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StripWait, (ActorFunc)StripEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (!StripInitFromScript(self)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void StripSet(ClothStrip* self, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn, s32 x78, s32 isShown, s32 x80, s32 model,
                     f32 size) {
    Vec4 place;

    self->mChain.mMass = 0.001f;
    self->mChain.mInverseMass = 1.0f / self->mChain.mMass;
    self->mChain.x5c_ = 0.001f;
    self->mChain.x68_ = -0.0001f;
    self->mChain.x6c_ = -1.0f;
    self->mChain.x70_ = 100;
    self->mChain.mSize = 1.2f;
    self->mChain.x78_ = 0;
    self->mChain.mIsShown = 0;
    self->mChain.x80_ = 0;
    self->mChain.mParent = NULL;
    self->mChain.mMatrix = kIdentity;
    VEC4_CLEAR(place);
    self->mChain.mBody = NULL;
    self->mChain.mPart = 0;
    self->mChain.mModel = NULL;
    self->mChain.x98_ = 0.0f;
    self->mChain.x9c_ = 0.0f;
    SET_KIND(self->mChain, kind);
    if (at != NULL) {
        place = *at;
    }
    place.w = 1.0f;
    self->mChain.mBody = body;
    self->mChain.mPart = part;
    if (self->mChain.mBody != NULL) {
        self->mChain.mParent = &self->mChain.mBody->mObject->mParts[self->mChain.mPart].mMatrix;
        ObjectSetLighting(self->mObject, self->mChain.mBody->mObject->mLight);
    } else {
        LightsAt(&place, &self->mLighting, &self->mObject->mLights);
        ObjectSetLighting(self->mObject, &self->mLighting);
    }
    if (model != 0) {
        self->mChain.mModel = ResourceGet(ResourceId(model, 'k'));
    }
    self->mChain.mSize = size;
    self->mChain.x78_ = x78 != 0;
    self->mChain.mIsShown = isShown != 0;
    self->mChain.x80_ = x80;
    TransformSet(&kIdentity);
    if (turn != NULL) {
        TransformTurnYXZ(turn);
    }
    TransformGet2(&self->mChain.mMatrix);
    self->mChain.mMatrix.mRow[3] = place;
}

static s32 StripInit(ClothStrip* self, s32 name, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn, s32 x78, s32 isShown, s32 x80,
                     s32 model, f32 size) {
    if (!StripMakeObject(self, name)) {
        return 0;
    }
    StripSet(self, kind, body, part, at, turn, x78, isShown, x80, model, size);
    if (!BoneChainMake(self->mObject, &self->mChain)) {
        return 0;
    }
    self->mIsOn = 1;
    self->mWait = 0;
    return 1;
}

static s32 StripMessage(ClothStrip* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mChain.mIsShown = 1;
        self->mIsOn = 1;
        self->mObject->mFlags &= ~0x3000;
        break;
    case 1:
        self->mIsOn = 0;
        self->mChain.mIsShown = 0;
        self->mObject->mFlags |= 0x3000;
        break;
    case 2:
        self->mWait = 2;
        ActorSetUpdate(self, (ActorFunc)StripWait);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewClothStrip(s32 name, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn, s32 x78, s32 isShown, s32 x80, s32 model,
                    f32 size) {
    ClothStrip* self = ActorNew(8, 0x2000, sizeof(ClothStrip), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StripWait, (ActorFunc)StripEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (!StripInit(self, name, kind, body, part < 0 ? 0 : part, at, turn, x78, isShown, x80, model, size)) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)StripMessage);
    }
    return self;
}
