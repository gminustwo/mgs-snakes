#include "Engine/Actor.h"
#include "Game/DemoHair.h"
#include "Game/Effects.h"

/* What swings on one figure in cutscenes, in three versions of its model (who that is isn't known): two things alike, left and right by
   their names' hashes, and a third one. */

typedef struct DemoStraps {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
} DemoStraps;
CHECK_SIZEOF(DemoStraps, 0x38);

static void DemoStrapsUpdate(void* self) {
}

static void DemoStrapsEnd(void* self) {
}

static s32 DemoStrapsInit(DemoStraps* self, s32 name, Body* body, s32 parts) {
    self->mName = name;
    self->mBody = body;
    if (parts & 1) {
        ActorLink(self, HairNew(0xD8C45F, 0xC01FCF, 5, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
        ActorLink(self, HairNew(0xD8F45F, 0x201FD0, 6, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
        ActorLink(self, HairNew(0xF5F8EA, 0x59B903, 19, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
    } else if (parts & 2) {
        ActorLink(self, HairNew(0xD8C45F, 0x2D20B1, 5, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
        ActorLink(self, HairNew(0xD8F45F, 0x3320B1, 6, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
        ActorLink(self, HairNew(0xF5F8EA, 0x66BA44, 19, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
    } else if (parts & 4) {
        ActorLink(self, HairNew(0xD8C45F, 0x63841E, 5, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
        ActorLink(self, HairNew(0xD8F45F, 0x69841E, 6, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x761136, 1.2f));
    }
    return 0;
}

void* NewDemoStraps(s32 name, Body* body, s32 parts) {
    DemoStraps* self = ActorNew(6, 0x2000, sizeof(DemoStraps), 0);

    if (self != NULL) {
        ActorSetFuncs(self, DemoStrapsUpdate, DemoStrapsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DemoStrapsInit(self, name, body, parts) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
