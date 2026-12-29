#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/DemoHair.h"
#include "Game/Effects.h"

/* What swings on Ocelot in cutscenes: his coat and his hair. */

typedef struct DemoOcelotCoat {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
} DemoOcelotCoat;
CHECK_SIZEOF(DemoOcelotCoat, 0x38);

static void DemoOcelotCoatUpdate(void* self) {
}

static void DemoOcelotCoatEnd(void* self) {
}

static s32 DemoOcelotCoatInit(DemoOcelotCoat* self, s32 name, Body* body, s32 parts) {
    self->mName = name;
    self->mBody = body;
    if (parts & 1) {
        ActorLink(self, HairNew(0xC72CB4, NameHash("rev_coat_parts"), 4, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.3f));
    }
    if (parts & 2) {
        ActorLink(self, HairNew(0xC72CB4, NameHash("rev_def_hair"), 7, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.3f));
    }
    return 0;
}

void* NewDemoOcelotCoat(s32 name, Body* body, s32 parts) {
    DemoOcelotCoat* self = ActorNew(6, 0x2000, sizeof(DemoOcelotCoat), 0);

    if (self != NULL) {
        ActorSetFuncs(self, DemoOcelotCoatUpdate, DemoOcelotCoatEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DemoOcelotCoatInit(self, name, body, parts) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
