#include "Game/ShadowGround.h"
#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Shadow.h"

/* The ground that shadows fall on. The stage's own ground is too fine for it: this is a simpler model of it that nobody sees, or an object
 * that is there anyway. */

typedef struct ShadowGround {
    Actor mActor;                   /* 0x000 */
    u8 x30_[0xE0];                  /* 0x030  not used here; as large as a Control */
    Object* mObject;                /* 0x110 */
    s32 mGroup;                     /* 0x114 */
    s32 mMap;                       /* 0x118 */
    s32 x11c_;
    s32 mIsThere;                   /* 0x120  mObject isn't its own */
    s32 x124_;
} ShadowGround;
CHECK_SIZEOF(ShadowGround, 0x128);

static void ShadowGroundUpdate(ShadowGround* self) {
}

static void ShadowGroundEnd(ShadowGround* self) {
    if (self->mIsThere == 0 && self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

/* "m": the model, "a": 1: it is there, "p": moves it. With isOnParent model and parent are given instead. */
static s32 ShadowGroundInit(ShadowGround* self, s32 group, s32 map, s32 isOnParent, Matrix* parent, s32 model) {
    Object* object;
    s32 name = 0;
    s32 isThere = 0;
    void* file;

    self->mGroup = group;
    self->mMap = map;
    if (isOnParent == 0) {
        if (ScriptFind('m') != NULL) {
            name = ScriptNextNumber();
        }
    } else {
        name = model;
    }
    if (ScriptFind('a') != NULL) {
        isThere = ScriptNextNumber();
    }
    self->mIsThere = isThere;
    if (isThere) {
        Object* found = ChannelFindObject(gChannels, name);

        self->mObject = object = found;
        ObjectUseTextures(object, map);
        object->mShadowGroup = group;
        object->mFlags &= ~kObjectCastsShadow;
        object->mFlags |= kObjectShadowToo;
    } else {
        file = ResourceGet(ResourceId(name, 'k'));
        if (file == NULL) {
            return -1;
        }
        object = ObjectNew(file, kObjectShadowOnly | 0x90, 0);
        self->mObject = object;
        ObjectUseTextures(object, map);
        object->mShadowGroup = group;
        ObjectShow(object);
    }
    gShadowKind = 1;
    if (isOnParent == 0) {
        if (ScriptFind('p') != NULL) {
            object->mMatrix.mRow[3].x += ScriptNextNumber();
            object->mMatrix.mRow[3].y += ScriptNextNumber();
            object->mMatrix.mRow[3].z += ScriptNextNumber();
        }
    } else {
        object->mParent = parent;
    }
    return 0;
}

static s32 ShadowGroundInitScene(ShadowGround* self, s32 group, const Vec4* offset, s32 model, s32 isThere) {
    Object* object;
    void* file;

    self->mGroup = group;
    self->mMap = gTextureSet;
    self->mIsThere = isThere;
    if (isThere) {
        Object* found = ChannelFindObject(gChannels, model);

        self->mObject = object = found;
        ObjectUseTextures(object, gTextureSet);
        object->mShadowGroup = group;
        object->mFlags &= ~kObjectCastsShadow;
        object->mFlags |= kObjectShadowToo;
    } else {
        file = ResourceGet(ResourceId(model, 'k'));
        if (file == NULL) {
            return -1;
        }
        object = ObjectNew(file, kObjectShadowOnly | 0x90, 0);
        self->mObject = object;
        ObjectUseTextures(object, gTextureSet);
        object->mShadowGroup = group;
        ObjectShow(object);
    }
    object->mMatrix.mRow[3].x += offset->x;
    object->mMatrix.mRow[3].y += offset->y;
    object->mMatrix.mRow[3].z += offset->z;
    gShadowKind = 1;
    return 0;
}

void* NewShadowGround(s32 group, s32 map) {
    ShadowGround* self = ActorNew(8, 0x2000, sizeof(ShadowGround), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShadowGroundUpdate, (ActorFunc)ShadowGroundEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShadowGroundInit(self, group, map, 0, NULL, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewSceneShadowGround(s32 group, const Vec4* offset, s32 model, s32 isThere) {
    ShadowGround* self = ActorNew(8, 0x2000, sizeof(ShadowGround), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShadowGroundUpdate, (ActorFunc)ShadowGroundEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShadowGroundInitScene(self, group, offset, model, isThere) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
