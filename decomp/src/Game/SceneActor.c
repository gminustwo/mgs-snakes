#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Engine/gcn_dgd.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/DemoAllChange.h"
#include "Game/Items.h"
#include "Game/Scene.h"
#include "Game/SceneClothes.h"
#include "Game/Walls.h"
#include "Game/WornBox.h"

/* A figure of a cutscene. It has no motion of its own: the scene says for each frame where it is and how its parts stand. */

struct SceneActor;
typedef void (*SceneMoveFunc)(struct SceneActor* self, Body* body, BonePose* pose, void* motions);

typedef struct SceneActor {
    Actor mActor;                   /* 0x000 */
    Lighting mLighting;             /* 0x030 */
    Control mControl;               /* 0x0B0 */
    u8 x190_[0xB0];
    Body mBody;                     /* 0x240 */
    s32 mName;                      /* 0x26C */
    s32 mModel;                     /* 0x270 */
    s32 mControlName;               /* 0x274 */
    s32 mIsStill;                   /* 0x278  its parts stay as they are */
    s32 mIsWhole;                   /* 0x27C  1: hiding it hides its shadow only; it has few parts (a guess; nobody here sets it) */
    void* mMotions;                 /* 0x280 */
    SceneMoveFunc mMove;            /* 0x284 */
    u8 x288_[8];
} SceneActor;
CHECK_OFFSETOF(SceneActor, mControl, 0xB0);
CHECK_OFFSETOF(SceneActor, mBody, 0x240);
CHECK_SIZEOF(SceneActor, 0x290);

enum { kSceneParts = 0x80 };

/* gScratchpad while a figure is posed */
typedef struct PoseScratch {
    Matrix mParent;                 /* 0x0000  the object's own, */
    Matrix mParts[kSceneParts];     /* 0x0040  and right behind it those of the parts: part -1 is the object */
    Vec4 mTurns[kSceneParts];       /* 0x2040 */
    Vec4 mPlaces[kSceneParts];      /* 0x2840 */
    Vec4 mPlace;                    /* 0x3040 */
} PoseScratch;

/* the bits of a model's or motion's name */
#define NAME(name) ((name) & 0xFFFFFF)

static void PoseNothing(Vec4* to);
static void SceneActorUpdate(SceneActor* self);
static void SceneActorAddThings(SceneActor* self, s32 controlName, s32 motions, s32 model, Control* control, s32 part, s32 other, s32 kind);
static void SceneModelFlags(Object* object);

static void PoseClear(s32 count) {
    Vec4* turns = ((PoseScratch*)gScratchpad)->mTurns;
    Vec4* places = ((PoseScratch*)gScratchpad)->mPlaces;
    s32 i;

    for (i = count; i > 0; i--) {
        PoseNothing(turns++);
        PoseNothing(places++);
    }
}

static void PoseNothing(Vec4* to) {
    *to = lbl_7F493220;
}

static void PoseTake(BonePose* pose) {
    Vec4* from = pose->mVectors;
    Vec4* turns = ((PoseScratch*)gScratchpad)->mTurns + pose->mHead.x18_;
    Vec4* places = ((PoseScratch*)gScratchpad)->mPlaces + pose->mHead.x18_;
    s32 i;

    switch (pose->mHead.mKind) {
    case kPoseTurns:
        for (i = pose->mHead.mBones; i > 0; i--) {
            *turns++ = *from++;
        }
        break;
    case kPosePlaces:
        for (i = pose->mHead.mBones; i > 0; i--) {
            *places++ = *from++;
        }
        break;
    case kPoseTurns | kPosePlaces:
        for (i = pose->mHead.mBones; i > 0; i--) {
            *turns++ = *from++;
            *places++ = *from++;
        }
        break;
    }
}

static void SceneActorMove(SceneActor* self, Body* body, BonePose* pose, void* motions) {
    Object* object = body->mObject;
    ObjectPart* part;
    ModelPart* modelPart;
    PoseScratch* scratch = (PoseScratch*)gScratchpad;
    s32 i;
    Matrix* matrix;
    Vec4* turn;
    Vec4* place;
    Model* model;

    TransformToObject(object);
    if (body->mTextureSet != gCurrentMap) {
        body->mTextureSet = gCurrentMap;
    }
    ObjectUseTextures(object, gCurrentMap);
    if (self->mIsStill & 1) {
        return;
    }
    TransformGet2(&scratch->mParent);
    model = object->mModel;
    if (pose != NULL) {
        PoseClear(model->mTurnCount);
        while (pose != NULL) {
            PoseTake(pose);
            pose = fn_7F198908();
        }
    }
    modelPart = model->mLevel->mParts;
    part = object->mParts;
    matrix = scratch->mParts;
    turn = scratch->mTurns;
    place = scratch->mPlaces;
    scratch->mPlace.w = 1.0f;
    for (i = object->mPartCount; i > 0; i--) {
        fn_7F113430(matrix, turn);
        matrix->mRow[3].x = part->x120_.x + place->x;
        matrix->mRow[3].y = part->x120_.y + place->y;
        matrix->mRow[3].z = part->x120_.z + place->z;
        matrix->mRow[3].w = 1.0f;
        PSMTX44Concat(matrix, &scratch->mParts[modelPart->mParent], matrix);
        part->mMatrix = *matrix;
        if (i == object->mPartCount) {
            object->mMatrix = *matrix;
        }
        part++;
        modelPart++;
        matrix++;
        turn++;
        place++;
    }
}

/* 1: this model is not shown while gState->mFlags has 8. */
static u8 SceneModelIsLeftOut(s32 model) {
    switch (model) {
    case 0x526C8:
    case 0xA3136:
    case 0xA313A:
    case 0x2320D2:
    case 0x5292DF:
    case 0x5293E8:
    case 0x9F25E0:
    case 0xA05185:
    case 0xA05187:
    case 0xA05188:
    case 0xA55854:
    case 0xA59A94:
    case 0xA62318:
    case 0xB41A0D:
    case 0xB44467:
    case 0xB74467:
    case 0xBDD623:
    case 0xC87608:
    case 0xD2EFA1:
        return 1;
    }
    return 0;
}

static void SceneActorUpdate(SceneActor* self) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;
    BonePose* pose;

    if (gState->mFlags & 8 && SceneModelIsLeftOut(self->mModel)) {
        self->mBody.mObject->mFlags |= kObjectNotIn | kObjectNotIn << 1;
        return;
    }
    pose = fn_7F198874(self->mName);
    if (pose != NULL) {
        control->mPosition = pose->mHead.mPlace;
        control->mTurn = pose->mHead.mAngles;
        control->mRotation = control->mTurn;
        fn_7F023170(control);
        control->mPosition.y += 300.0f;
        control->mFound = fn_7F106A30(control->mMap, &control->mPosition, control->xc0_, control->xb4_);
        control->mPosition.y -= 300.0f;
        if (control->mFound) {
            fn_7F106FC0(&control->mGround);
            fn_7F106DDC(control->mFloor, control->mGroundKinds);
            control->mOnGround = 1;
        } else {
            control->mOnGround = 0;
        }
        if (!(control->mFound & 1)) {
            control->mGround = -1000000.0f;
        }
        if (!(control->mFound & 2)) {
            control->mAbove = 1000000.0f;
        }
        self->mMove(self, body, pose, self->mMotions);
        body->mHeight = body->mObject->mParts[0].mMatrix.mRow[3].y - control->mGround;
    } else {
        fn_7F023170(control);
    }
    LightsAt(&control->mPosition, &self->mLighting, &body->mObject->mLights);
}

static void SceneActorEnd(SceneActor* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

/* The names of a script (gSceneNamesFrom) come in place of the recorded ones. With the highest bit set they say more: what comes in its
   place is a model, motions, or something for a part to hold. */
static s32 SceneActorInit(SceneActor* self, s32 name, s32 controlName, s32 motions, s32 model, s32 flags) {
    Control* control;
    Body* body;
    s32 kind, other, part;
    s32 i;
    s32 how;

    if (NAME(model) == 0x73B954) {
        return -1;
    }
    control = &self->mControl;
    body = &self->mBody;
    self->mName = name;
    self->mControlName = controlName;
    if (motions != 0) {
        self->mMotions = ResourceGet(motions);
    }
    kind = 0;
    other = 0;
    part = 0;
    i = gSceneNameCount;
    while (--i >= 0) {
        if (gSceneNamesFrom[i] & 0x80000000) {
            s32 plain = gSceneNamesFrom[i] & 0x7FFFFFFF;

            if (motions == plain || model == plain) {
                s32 to = gSceneNamesTo[i];

                kind = to >> 24 & 0x7F;
                if (kind == 10) {
                    model = to & 0x7FFFFFFF;
                } else if (kind == 4) {
                    motions = to & 0x7FFFFFFF;
                } else {
                    part = to & 0xFF;
                    other = to >> 8 & 0xFFFF;
                }
                kind |= gSceneNamesFrom[i] >> 16 & 0x7F00;
                break;
            }
        } else if (model == gSceneNamesFrom[i]) {
            model = gSceneNamesTo[i];
            break;
        } else if (motions == gSceneNamesFrom[i]) {
            motions = gSceneNamesTo[i];
            break;
        }
    }
    if (model != 0) {
        s32 id;

        if (flags & 2) {
            self->mIsStill = 0;
            how = 0x21;
        } else if (flags & 1) {
            self->mIsStill = 0;
            how = 0x22;
        } else {
            self->mIsStill = 1;
            how = 0x12;
        }
        if (flags & 4) {
            how |= 0x200;
        }
        id = NAME(model);
        fn_7F04272C(body, id, how);
        body->mObject->x62_ = 1;
        body->mObject->mFlags |= kObjectNotIn | kObjectNotIn << 1;
        ObjectSetLighting(body->mObject, &self->mLighting);
        self->mMove = SceneActorMove;
        SceneModelFlags(body->mObject);
        self->mModel = id;
    }
    fn_7F022FB4(control, controlName, gCurrentMap, 0);
    fn_7F023F7C(control, 1, 1, 1);
    fn_7F023E5C(control, body);
    fn_7F023FEC(control);
    body->mObject->mFlags |= 0x1000000;
    control->xb4_ = 0;
    SceneActorAddThings(self, controlName, motions, model, control, part, other, kind);
    SceneActorUpdate(self);
    return 0;
}

/* What it holds, in a scene that was changed. */
static void SceneActorAddThings(SceneActor* self, s32 controlName, s32 motions, s32 model, Control* control, s32 part, s32 other, s32 kind) {
    void* thing;
    s32 isWhole;
    s32 name;
    s32 flags;
    s32 i;

    if (!fn_7F197F08()->mIsChanged) {
        return;
    }
    if (kind == 0x40A || kind == 0x400) {
        self->mIsWhole = 0;
        isWhole = 1;
    } else {
        isWhole = 0;
    }
    thing = NewDemoAllChange(controlName, control->mBody, part, other, isWhole);
    if (thing != NULL) {
        ActorLink(self, thing);
    }
    if (kind == 0x404) {
        name = NAME(motions);
    } else if (kind == 0x40A) {
        name = NAME(model);
    } else {
        name = NAME(motions) ? NAME(motions) : NAME(model);
    }
    flags = 0x80000000;
    i = gSceneThingCount;
    while (--i >= 0) {
        if (part != 0 && part == gSceneThingsFrom[i]) {
            name = part;
            flags = gSceneThingsTo[i];
            break;
        }
        if (name != 0 && name == gSceneThingsFrom[i]) {
            flags = gSceneThingsTo[i];
            break;
        }
    }
    if (name != 0 && !(flags & 0x40000000)) {
        thing = NewSceneClothes(controlName, control, name, flags);
        if (thing != NULL) {
            ActorLink(self, thing);
        }
    }
}

/* Some models are drawn in their own way. */
static void SceneModelFlags(Object* object) {
    switch ((s32)object->mModel->mResource) {
    case 0x47D2CD:
        ObjectSharpenTexture(object, 0x9CE405);
        ObjectMarkPart(object, 0x9C46E9);
        break;
    case 0x47D2CC:
        ObjectSharpenTexture(object, 0x9CE405);
        ObjectMarkPart(object, 0x9C46A9);
        break;
    case 0x2362B6:
    case 0x41768A:
    case 0x417C0A:
    case 0x74882E:
    case 0x7362B5:
        ObjectMarkParts(object);
        break;
    case 0x3B7CDE:
        ObjectAddFlags(object, 0x50400000, 0);
        break;
    case 0x35A87A:
        ObjectAddFlags(object, 0x10400000, 0);
        break;
    case 0x25BB8A:
    case 0x253B8A:
    case 0x26BB8A:
    case 0x263B8A:
    case 0x273B8A:
    case 0xB1748D: {
        s32 bits = 0x1E003;
        s32 count = 0;

        switch ((s32)object->mModel->mResource) {
        case 0x253B8A:
        case 0x273B8A:
        case 0xB1748D:
            count = ItemCount(0x10);
            break;
        case 0x25BB8A:
            count = ItemCount(0x16);
            break;
        case 0x263B8A:
            count = ItemCount(0x17);
            break;
        case 0x26BB8A:
            count = ItemCount(0x1A);
            break;
        }
        fn_7F273234(count, &bits);
        fn_7F274A3C(object, bits);
        break;
    }
    case 0x6D1B9:
        object->mFlags |= kObjectNoCull;
        break;
    }
}

static s32 SceneActorMessage(SceneActor* self, s32 message, s32 value) {
    switch (message) {
    case kFigureHide:
        if (self->mIsWhole == 0) {
            if (value == 0) {
                self->mBody.mObject->mFlags &= ~(kObjectNotIn | kObjectNotIn << 1);
            } else {
                self->mBody.mObject->mFlags |= kObjectNotIn | kObjectNotIn << 1;
                ObjectDropLists(self->mBody.mObject, 1);
            }
        } else if (value == 0) {
            self->mBody.mShadow->mFlags &= ~0x300;
        } else {
            self->mBody.mShadow->mFlags |= 0x300;
        }
        break;
    case kFigureControl:
        return (s32)&self->mControl;
    case kFigureBody:
        return (s32)&self->mBody;
    case kFigureObject:
        return (s32)self->mBody.mObject;
    case kFigureMatrix:
        if (self->mIsWhole != 0 && value > 0x15) {
            value = 0;
        }
        if (value < 0) {
            return (s32)&self->mBody.mObject->mMatrix;
        }
        return (s32)&self->mBody.mObject->mParts[value].mMatrix;
    case kFigurePart:
        if (self->mIsWhole != 0 && value > 0x15) {
            value = 0;
        }
        if (value < 0) {
            return (s32)self->mBody.mObject->mParts;
        }
        return (s32)&self->mBody.mObject->mParts[value];
    case kFigureLighting:
        return (s32)&self->mLighting;
    case kFigureShadow:
        return (s32)self->mBody.mShadow;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneActor(s32 name, s32 control, s32 motions, s32 model, s32 flags) {
    SceneActor* self = ActorNew(6, 0x2000, sizeof(SceneActor), 0);

    self->mIsWhole = 0;
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneActorUpdate, (ActorFunc)SceneActorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneActorInit(self, name, control, motions, model, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneActorMessage);
    }
    return self;
}
