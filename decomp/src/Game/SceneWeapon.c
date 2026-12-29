#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Object.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/SceneShots.h"
#include "Game/SceneWeapon.h"
#include "Game/WeaponUse.h"

/* Snake's weapon in a cutscene: the one whose model is loaded, else one that fits what he found. */

enum { kModelNone = -1 };
enum { kNotInTwo = kObjectNotIn | kObjectNotIn << 1 };

enum {                              /* the models; the kinds that go with them are 1, 0, 2, 3, 4 */
    kModelKind1 = 0x31792F,
    kModelKind0 = 0x5176B7,
    kModelKind0Other = 0x167206,    /* if that one isn't there */
    kModelKind2 = 0x2F1211,
    kModelKind3 = 0x2F1212,
    kModelKind4 = 0x47F3BE,
    kSecondKind14 = 0x31303C,       /* what goes to the muzzle: a flash (a guess) */
    kSecondKind0 = 0x512DC4,
    kSecondKind23 = 0x12F9C
};

typedef struct SceneWeapon {
    Actor mActor;                   /* 0x000 */
    Matrix mMatrix;                 /* 0x030 */
    Matrix mSecondMatrix;           /* 0x070  the last row: its place, the muzzle */
    Lighting mLight;                /* 0x0B0 */
    u8 x130_[0x20];
    Angles mTurns[16];              /* 0x150 */
    s32 mName;                      /* 0x1D0 */
    s32 mModel;                     /* 0x1D4 */
    s32 mKind;                      /* 0x1D8 */
    Object* mObject;                /* 0x1DC */
    Object* mSecond;                /* 0x1E0 */
    u8 x1e4_[0xC];
} SceneWeapon;
CHECK_SIZEOF(SceneWeapon, 0x1F0);

static Vec4 sMuzzles[5] = {
    { 18.0f, -86.0f, 15.0f, 1.0f },
    { 17.5f, -115.9f, -1.2f, 1.0f },
    { 17.5f, -86.0f, 14.0f, 1.0f },
    { 17.5f, -86.0f, 14.0f, 1.0f },
    { 17.5f, -115.9f, -1.2f, 1.0f },
};

static void SceneWeaponMuzzle(Vec4* to, Matrix* matrix, Vec4* from);

static void SceneWeaponFire(s32 kind, Matrix* at, s32 what) {
    switch (kind) {
    case 1:
        fn_7F25A324(0, what, at);
        break;
    case 2:
        fn_7F25A354(0, what, at);
        break;
    case 3:
        fn_7F25A354(0, what | 0x40, at);
        break;
    case 4:
        fn_7F25A324(0, what | 0x40, at);
        break;
    case 0:
        break;
    }
}

static void SceneWeaponUpdate(SceneWeapon* self) {
}

static void SceneWeaponEnd(SceneWeapon* self) {
    ObjectHide(self->mObject);
    ObjectFree(self->mObject);
    ObjectHide(self->mSecond);
    ObjectFree(self->mSecond);
}

static Object* SceneWeaponModel(s32 name, Matrix* matrix, Lighting* light, Angles* turns) {
    Model* model;
    Object* object;

    model = ResourceGet(ResourceId(name, 'k'));
    if (model == NULL) {
        return NULL;
    }
    object = ObjectNew(model, 2, 0);
    if (object == NULL) {
        return NULL;
    }
    if (ObjectShow(object) < 0) {
        return NULL;
    }
    if (matrix != NULL) {
        object->mParent = matrix;
    }
    if (light != NULL) {
        ObjectSetLighting(object, light);
    }
    if (model->mTurnCount > 1 && model->mTurnCount < 8) {
        object->mTurns = turns;
    }
    return object;
}

static Object* SceneWeaponSecond(s32 name, Matrix* matrix, Lighting* light) {
    Model* model;
    Object* object;

    model = ResourceGet(ResourceId(name, 'k'));
    if (model == NULL) {
        return NULL;
    }
    object = ObjectNew(model, kObjectCentered, 0);
    if (object == NULL) {
        return NULL;
    }
    if (ObjectShow(object) < 0) {
        return NULL;
    }
    if (matrix != NULL) {
        object->mParent = matrix;
    }
    if (light != NULL) {
        ObjectSetLighting(object, light);
    }
    return object;
}

static s32 SceneWeaponInit(SceneWeapon* self, s32 spare, s32 unused) {
    s32 second = 0;

    switch (lbl_7F4860E4[0]) {
    case kModelKind1:
        self->mKind = 1;
        self->mModel = lbl_7F4860E4[0];
        second = kSecondKind14;
        break;
    case kModelKind0:
        self->mKind = 0;
        if (ResourceGet(ResourceId(kModelKind0, 'k')) != NULL) {
            self->mModel = kModelKind0;
        } else {
            self->mModel = kModelKind0Other;
        }
        second = kSecondKind0;
        break;
    case kModelKind2:
        self->mKind = 2;
        self->mModel = lbl_7F4860E4[0];
        second = kSecondKind23;
        break;
    case kModelKind3:
        self->mKind = 3;
        self->mModel = lbl_7F4860E4[0];
        second = kSecondKind23;
        break;
    case kModelKind4:
        self->mKind = 4;
        self->mModel = lbl_7F4860E4[0];
        second = kSecondKind14;
        break;
    default:
        self->mModel = kModelNone;
        break;
    }
    if (self->mModel == kModelNone) {
        switch (spare) {
        case 0:
            if (gState->x138_ & 0x10) {
                self->mKind = 3;
                self->mModel = kModelKind3;
            } else {
                self->mKind = 2;
                self->mModel = kModelKind2;
            }
            second = kSecondKind23;
            break;
        case 1:
            if (gState->x138_ & 0x80) {
                self->mKind = 4;
                self->mModel = kModelKind4;
            } else {
                self->mKind = 1;
                self->mModel = kModelKind1;
            }
            second = kSecondKind14;
            break;
        case 2:
            self->mKind = 0;
            if (ResourceGet(ResourceId(kModelKind0, 'k')) != NULL) {
                self->mModel = kModelKind0;
            } else {
                self->mModel = kModelKind0Other;
            }
            second = kSecondKind0;
            break;
        }
    }
    self->mObject = SceneWeaponModel(self->mModel, &self->mMatrix, &self->mLight, self->mTurns);
    if (self->mObject == NULL) {
        return -1;
    }
    if (second != 0) {
        self->mSecond = SceneWeaponSecond(second, &self->mSecondMatrix, &self->mLight);
        if (self->mSecond == NULL) {
            return -1;
        }
    }
    return 0;
}

static s32 SceneWeaponMessage(SceneWeapon* self, s32 message, s32* value) {
    s32 what;

    switch (message) {
    case 2:
        self->mObject->mFlags &= ~kNotInTwo;
        self->mSecond->mFlags &= ~kNotInTwo;
        break;
    case 1:
        self->mObject->mFlags |= kNotInTwo;
        self->mSecond->mFlags |= kNotInTwo;
        break;
    case 0:
        what = 0;
        if (value[1] != 0) {
            what |= 1;
        }
        if (value[2] != 0) {
            what |= 2;
        }
        if (value[3] != 0) {
            what |= 4;
        }
        if (value[4] != 0) {
            what |= 8;
        }
        if (value[5] != 0) {
            what |= 0x10;
        }
        SceneWeaponFire(self->mKind, &self->mMatrix, what);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        self->mSecondMatrix = self->mMatrix;
        SceneWeaponMuzzle(&self->mSecondMatrix.mRow[3], &self->mMatrix, &sMuzzles[self->mKind]);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static void SceneWeaponMuzzle(Vec4* to, Matrix* matrix, Vec4* from) {
    TransformSet(matrix);
    TransformVectors(from, to, 1);
}

void* fn_7F21AB3C(s32 name, Matrix* matrix, s32 spare, s32 unused) {
    SceneWeapon* self;

    self = ActorNew(8, 0x2000, sizeof(SceneWeapon), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneWeaponUpdate, (ActorFunc)SceneWeaponEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMatrix = *matrix;
        self->mSecondMatrix = *matrix;
        if (SceneWeaponInit(self, spare, unused) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneWeaponMessage);
    }
    return self;
}
