#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Shadow.h"
#include "Game/ShadowGround.h"

/* An older kind of Game/ShadowGround.c, for ShadowPassOld. */

typedef struct ShadowGroundOld {
    Actor mActor;                   /* 0x000 */
    u8 x30_[0xD0];                  /* 0x030  not used here */
    Object* mObject;                /* 0x100 */
    s32 mGroup;                     /* 0x104 */
    s32 mMap;                       /* 0x108 */
    s32 x10c_;
} ShadowGroundOld;
CHECK_SIZEOF(ShadowGroundOld, 0x110);

static void ShadowGroundOldUpdate(ShadowGroundOld* self) {
    ActorWait(self, 0);
}

static void ShadowGroundOldEnd(ShadowGroundOld* self) {
    ObjectHide(self->mObject);
    ObjectFree(self->mObject);
}

/* The options are for one that a script makes; nothing here does. */
static s32 ShadowGroundOldInit(ShadowGroundOld* self, s32 group, s32 map, s32 isOnParent, Matrix* parent, s32 model) {
    Object* object;
    s32 name = 0;

    self->mGroup = group;
    self->mMap = map;
    if (isOnParent == 0) {
        if (ScriptFind('m') != NULL) {
            name = ScriptNextNumber();
        }
    } else {
        name = model;
    }
    object = ObjectNew(ResourceGet(ResourceId(name, 'k')), kObjectShadowOnly | 0x90, 0);
    self->mObject = object;
    ObjectUseTextures(object, map);
    ObjectShow(object);
    object->mShadowGroup = group;
    gShadowKind = 2;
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

void* NewShadowGroundOld(s32 group, Matrix* parent, s32 model) {
    ShadowGroundOld* self = ActorNew(6, 0x2000, sizeof(ShadowGroundOld), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShadowGroundOldUpdate, (ActorFunc)ShadowGroundOldEnd);
        if (ShadowGroundOldInit(self, group, gCurrentMap, 1, parent, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
