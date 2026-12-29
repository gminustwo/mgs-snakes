#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Engine/gcn_dgd.h"
#include "Game/ClothStrip.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/Rappel.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"

/* What Snake wears: models that take the pose of his body. The pistol's holster, a mask, the gas mask, and the snow that settles on him. */

enum { kSnowLayers = 2 };
enum { kWeaponSocom = 1, kWeapon3 = 3 };
enum { kItemMask = 7, kItemGasMask = 11 };

typedef struct SnakeWear {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
    Object* mMask;                  /* 0x34  each: NULL: it isn't there */
    Object* mGasMask;               /* 0x38 */
    Object* mHolster;               /* 0x3C  empty: hidden while he has the pistol in his hand */
    Object* mSnow[kSnowLayers];     /* 0x40  the first one as it grows, the second one later */
    s32 mName;                      /* 0x48 */
    s32 mShowsHolster;              /* 0x4C  in a cutscene */
    s32 x50_;                       /* 0x50  0, 1: told by a message in a cutscene */
    s32 x54_;                       /* 0x54  the same, from 2, 3 */
    s32 x58_;                       /* 0x58  from 4, 5 */
    u8 x5c_[0x14];
} SnakeWear;
CHECK_SIZEOF(SnakeWear, 0x70);

enum { kHiddenInBoth = 0x3000 };    /* kObjectNotIn, for two channels */

static s32 SnakeWearSceneMessage(SnakeWear* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mShowsHolster = 1;
        break;
    case 1:
        self->mShowsHolster = 0;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void SnakeWearHolster(SnakeWear* self, s32 item, s32 weapon) {
    Object* object;
    s32 i;

    if (self->mHolster == NULL) {
        return;
    }
    if (!SnakeStatus(0, 0x8000000000000002LL) && (AmmoCount(kWeaponSocom) >= 0 || AmmoCount(kWeapon3) >= 0)) {
        object = self->mHolster;
        if ((self->mBody->mObject->mFlags & 0x1000) && (self->mBody->mShadow != NULL ? self->mBody->mShadow->mFlags & 0x100 : 1)) {
            object->mFlags |= 0x1000;
            object->mFlags &= ~0x2000;
        } else if (lbl_805732DC == 0) {
            if (weapon == kWeapon3 || weapon == kWeaponSocom) {
                object->mFlags |= 0x1000;
            } else {
                object->mFlags &= ~kHiddenInBoth;
            }
        } else if (self->mShowsHolster == 0) {
            object->mFlags |= 0x1000;
        } else {
            object->mFlags &= ~kHiddenInBoth;
        }
        object->mGroups = self->mBody->mObject->mGroups;
        self->mHolster->mLights = self->mBody->mObject->mLights;
        if (self->mBody->mShadow == NULL) {
            for (i = 0; i < object->mModel->x48_; i++) {
                object->mParts[i].mMatrix = self->mBody->mObject->mParts[i].mMatrix;
            }
        }
    } else {
        self->mHolster->mFlags |= kHiddenInBoth;
    }
    if (!(self->mHolster->mFlags & kHiddenInBoth)) {
        RefractionCopy(self->mBody->mObject, object);
    }
}

/* Whether what he wears is seen; hides or shows it. Always 1. */
#define SHOW_WITH_BODY(shown, object, body)                                                                              \
    if (((body)->mObject->mFlags & 0x1000) && ((body)->mShadow != NULL ? (body)->mShadow->mFlags & 0x100 : 1)) {         \
        (object)->mFlags |= 0x1000;                                                                                      \
        (object)->mFlags &= ~0x2000;                                                                                     \
        shown = 1;                                                                                                       \
    } else {                                                                                                             \
        (object)->mFlags &= ~kHiddenInBoth;                                                                              \
        shown = 1;                                                                                                       \
    }

/* Moves a part by the way back to its joint. The game hands over the pointer's own place instead of the matrix: its mistake. */
#define BACK_TO_JOINT(matrix, model, at)                                \
    (at).x = -(model)->mOrigin.x;                                       \
    (at).y = -(model)->mOrigin.y;                                       \
    (at).z = -(model)->mOrigin.z;                                       \
    (at).w = 1.0f;                                                      \
    MatrixApply((Matrix*)&(matrix), &(at), &(matrix)->mRow[3])

static void SnakeWearMask(SnakeWear* self, s32 item, s32 weapon) {
    Object* object;
    Matrix* to;
    Matrix* from;
    Vec4 at;
    s32 i;
    s32 isShown;

    if (self->mMask == NULL) {
        return;
    }
    if (!SnakeStatus(0, 0x8000000000000002LL) && item == kItemMask) {
        object = self->mMask;
        SHOW_WITH_BODY(isShown, object, self->mBody);
        if (isShown) {
            object->mGroups = self->mBody->mObject->mGroups;
            self->mMask->mLights = self->mBody->mObject->mLights;
            if (self->mBody->mShadow != NULL) {
                for (i = 0; i < object->mModel->x48_; i++) {
                    ModelPart* fromModel;
                    ModelPart* toModel;

                    from = &self->mBody->mObject->mParts[i].mMatrix;
                    fromModel = self->mBody->mObject->mParts[i].mModel;
                    to = &object->mParts[i].mMatrix;
                    toModel = object->mParts[i].mModel;
                    BACK_TO_JOINT(from, fromModel, at);
                    BACK_TO_JOINT(to, toModel, at);
                    *to = *from;
                }
            } else {
                for (i = 0; i < object->mModel->x48_; i++) {
                    to = &object->mParts[i].mMatrix;
                    *to = self->mBody->mObject->mParts[i].mMatrix;
                }
            }
        }
    } else {
        self->mMask->mFlags |= kHiddenInBoth;
    }
}

static void SnakeWearGasMask(SnakeWear* self, s32 item, s32 weapon) {
    Object* object;
    Matrix* to;
    Matrix* from;
    Vec4 at;
    s32 i;
    s32 isShown;

    if (self->mGasMask == NULL) {
        return;
    }
    if (!SnakeStatus(0, 0x8000000000000002LL) && item == kItemGasMask) {
        object = self->mGasMask;
        SHOW_WITH_BODY(isShown, object, self->mBody);
        if (isShown) {
            object->mGroups = self->mBody->mObject->mGroups;
            self->mGasMask->mLights = self->mBody->mObject->mLights;
            if (self->mBody->mShadow != NULL) {
                for (i = 0; i < object->mModel->x48_; i++) {
                    ModelPart* fromModel;
                    ModelPart* toModel;

                    from = &self->mBody->mObject->mParts[i].mMatrix;
                    fromModel = self->mBody->mObject->mParts[i].mModel;
                    to = &object->mParts[i].mMatrix;
                    toModel = object->mParts[i].mModel;
                    BACK_TO_JOINT(from, fromModel, at);
                    BACK_TO_JOINT(to, toModel, at);
                    *to = *from;
                }
            } else {
                for (i = 0; i < object->mModel->mTurnCount; i++) {
                    to = &object->mParts[i].mMatrix;
                    *to = self->mBody->mObject->mParts[i].mMatrix;
                }
            }
        }
    } else {
        self->mGasMask->mFlags |= kHiddenInBoth;
    }
}

static void SnakeWearPoseSnow(s32 layer, Object** layers, Object* from, BodyShadow* shadow);

/* The snow on him, while the story has him outside. */
static void SnakeWearSnow(SnakeWear* self) {
    Object** snow;
    s32 i, count, isCrawling;

    if (self->mSnow[0] == NULL) {
        return;
    }
    if (lbl_80580B64 == NULL
        || (gState->x15b0_ != 2 && gState->x15b0_ != 10 && gState->x15b0_ != 11 && gState->x15b0_ != 19 && gState->x15b0_ != 23
        && gState->x15b0_ != 24 && gState->x15b0_ != 25 && gState->x15b0_ != 26 && gState->x15b0_ != 29 && gState->x15b0_ != 30)) {
        return;
    }
    snow = self->mSnow;
    for (i = 0; i < kSnowLayers; i++) {
        if (snow[i] != NULL) {
            snow[i]->mFlags |= kHiddenInBoth;
        }
    }
    if (!SnakeStatus(0, 0x8000000000000002LL)) {
        if (self->mBody->mObject->mFlags & kHiddenInBoth) {
            return;
        }
        if (self->mBody->mObject->mFlags & 0x4000080) {
            return;
        }
        if (lbl_80580B64->x30_ > 0 || lbl_80580B64->x32_ > 0) {
            if (lbl_80580B64->x30_ < lbl_80580B64->x31_) {
                count = 0;
                for (i = 0; i < kSnowLayers; i++) {
                    if (snow[i] != NULL && snow[i]->mColor.a != 0) {
                        SnakeWearPoseSnow(i, snow, self->mBody->mObject, self->mBody->mShadow);
                        if (snow[i]->mColor.a - lbl_80580B64->x30_ * 32 > 1) {
                            count++;
                            snow[i]->mColor.a--;
                        } else {
                            snow[i]->mColor.a = lbl_80580B64->x30_ * 32;
                        }
                    }
                }
                if (count == 0) {
                    lbl_80580B64->x31_ = lbl_80580B64->x30_;
                }
                lbl_80580B64->x32_ = 0;
            } else {
                isCrawling = SnakeStatus(0x20, 0) ? 1 : 0;
                SnakeWearPoseSnow(isCrawling, snow, self->mBody->mObject, self->mBody->mShadow);
                snow[isCrawling]->mColor.a = 0.5f + (lbl_80580B64->x30_ * 32 + lbl_80580B64->x32_ * 32 / 600);
                lbl_80580B64->x31_ = lbl_80580B64->x30_;
            }
        }
    } else {
        lbl_80580B64->x30_ = 0;
    }
}

static void SnakeWearPoseSnow(s32 layer, Object** layers, Object* from, BodyShadow* shadow) {
    Matrix* to;
    Matrix* part;
    Vec4 at;
    s32 i;

    layers[layer]->mGroups = from->mGroups;
    layers[layer]->mLights = from->mLights;
    if (shadow != NULL) {
        for (i = 0; i < layers[layer]->mModel->x48_; i++) {
            ModelPart* partModel;
            ModelPart* toModel;

            part = &from->mParts[i].mMatrix;
            partModel = from->mParts[i].mModel;
            to = &layers[layer]->mParts[i].mMatrix;
            toModel = layers[layer]->mParts[i].mModel;
            BACK_TO_JOINT(part, partModel, at);
            BACK_TO_JOINT(to, toModel, at);
            *to = *part;
        }
    } else {
        s32 k;

        for (k = 0; k < layers[layer]->mModel->x48_; k++) {
            for (k = 0; k < layers[layer]->mModel->mTurnCount; k++) {      /* the same counter: once is enough */
                layers[layer]->mParts[k].mMatrix = from->mParts[k].mMatrix;
            }
        }
    }
    layers[layer]->mFlags &= ~kHiddenInBoth;
}

static void SnakeWearUpdate(SnakeWear* self) {
    Message* message;
    s32 item, weapon;

    if (MessagesFor(self->mName, &message) > 0) {
        s32 what = message->mWords[0];

        if (what >= 0 && what <= 1 && GameStatus(0x10000000)) {
            self->x50_ = what;
        } else if (what >= 2 && what <= 3) {
            self->x54_ = what - 2;
        } else if (what >= 4 && what <= 5) {
            self->x58_ = what - 4;
        }
    }
    item = GameStatus(0x10000000) ? gState->mItem : SnakeItemInUse();
    weapon = GameStatus(0x10000000) ? gState->mWeapon : SnakeStance();
    SnakeWearHolster(self, item, weapon);
    SnakeWearMask(self, item, weapon);
    SnakeWearGasMask(self, item, weapon);
    SnakeWearSnow(self);
}

static void SnakeWearEnd(SnakeWear* self) {
    Object** snow;
    s32 i;

    if (self->mMask != NULL) {
        ObjectHide(self->mMask);
        ObjectFree(self->mMask);
    }
    if (self->mGasMask != NULL) {
        ObjectHide(self->mGasMask);
        ObjectFree(self->mGasMask);
    }
    if (self->mHolster != NULL) {
        if (self->mHolster->mFlags & 0x4000080) {
            RefractionRemove(self->mHolster);
        }
        ObjectHide(self->mHolster);
        ObjectFree(self->mHolster);
    }
    snow = self->mSnow;
    for (i = 0; i < kSnowLayers; i++) {
        if (snow[i] != NULL) {
            ObjectHide(snow[i]);
            ObjectFree(snow[i]);
        }
    }
}

/* A model that hangs where his body is, hidden at first. */
#define MAKE(object, model, body)                                   \
    object = ObjectNew(model, kObjectPosed, 0);                     \
    ObjectShow(object);                                             \
    (object)->mLight = (body)->mObject->mLight;                     \
    (object)->mLights = (body)->mObject->mLights;                   \
    (object)->mFlags |= kHiddenInBoth;                              \
    (object)->mParent = &(body)->mObject->mMatrix

static s32 SnakeWearInit(SnakeWear* self, Body* body) {
    char* names[kSnowLayers] = {"sna_def_sno_dcl_a", "sna_def_sno_dcl_b"};
    Object** snow;
    Model* model;
    s32 i;

    self->mBody = body;
    self->mHolster = NULL;
    model = ResourceGet(ResourceId(NameHash("Scm_hol"), 'k'));
    if (model != NULL) {
        MAKE(self->mHolster, model, body);
        self->mShowsHolster = 0;
    }
    if (gState->x06_ == 0) {
        self->mMask = NULL;
        model = ResourceGet(ResourceId(NameHash("rba_def_mh_mt"), 'k'));
        if (model != NULL) {
            MAKE(self->mMask, model, body);
        }
    }
    self->mGasMask = NULL;
    model = ResourceGet(ResourceId(NameHash("gasmask"), 'k'));
    if (model != NULL) {
        MAKE(self->mGasMask, model, body);
    }
    snow = self->mSnow;
    for (i = 0; i < kSnowLayers; i++) {
        snow[i] = NULL;
        model = ResourceGet(ResourceId(NameHash(names[i]), 'k'));
        if (model != NULL) {
            MAKE(snow[i], model, body);
            snow[i]->mColor.a = 0;
        }
    }
    self->x50_ = 0;
    if (gState->x15b0_ == 25 && lbl_80580B64 == NULL) {
        lbl_80580B64 = (SnakeActor*)lbl_8055969C;       /* Snake on the rope: his snow is at the same place */
    }
    return 0;
}

void* fn_7F2C742C(Body* body, s32 name) {
    SnakeWear* self;

    if (GameStatus(0x10000000)) {
        self = ActorNew(6, 0x2000, sizeof(SnakeWear), 0xFF);
    } else {
        self = ActorNew(5, 0x2000, sizeof(SnakeWear), 0x28);
    }
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SnakeWearUpdate, (ActorFunc)SnakeWearEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    SnakeWearInit(self, body);
    self->mName = name;
    if (lbl_805732DC != 0) {
        ActorSetMessage(self, (ActorMessageFunc)SnakeWearSceneMessage);
    }
    return self;
}
