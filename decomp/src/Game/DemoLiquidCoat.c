#include "Engine/Actor.h"
#include "Game/DemoHair.h"
#include "Game/Effects.h"

/* What swings on Liquid in cutscenes: the parts of his coat, his dog tags, his hair with and without the coat. */

typedef struct DemoLiquidCoat {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
} DemoLiquidCoat;
CHECK_SIZEOF(DemoLiquidCoat, 0x38);

enum {
    kLiquidCoat = 1, kLiquidTags = 2, kLiquidHair = 4,
    kLiquidCoat2 = 8,               /* another version of the coat's parts */
    kLiquidHair2 = 0x10             /* and of the hair, by itself */
};

static s32 DemoLiquidCoatInit(DemoLiquidCoat* self, s32 name, Body* body, s32 parts) {
    self->mName = name;
    self->mBody = body;
    if (parts & kLiquidCoat) {
        ActorLink(self, HairNew(0x1EA9C7, 0xE346C1, 0, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.4f));
    }
    if (parts & kLiquidCoat2) {
        ActorLink(self, HairNew(0x2D0ED2, 0x886AAB, 0, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
    }
    if (parts & kLiquidTags) {
        ActorLink(self, HairNew(0x1DCE8E, 0x11FD24, 12, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
    }
    if (parts & kLiquidHair) {
        if (parts & kLiquidCoat) {
            ActorLink(self, HairNew(0x4328C8, 0x731910, 17, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
        } else if (parts & kLiquidCoat2) {
            ActorLink(self, HairNew(0x4328C8, 0xC0422F, 16, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xFAB74F, 1.0f));
        } else {
            ActorLink(self, HairNew(0x4328C8, 0x290CBA, 17, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x5E05F4, 1.0f));
        }
    } else if (parts & kLiquidHair2) {
        ActorLink(self, HairNew(0x4328C8, 0xC0422F, 16, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x5E05F4, 1.0f));
    }
    return 0;
}

void* NewDemoLiquidCoat(s32 name, Body* body, s32 parts) {
    DemoLiquidCoat* self = ActorNew(6, 0x2000, sizeof(DemoLiquidCoat), 0);

    if (self != NULL) {
        ActorSetFuncs(self, NULL, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DemoLiquidCoatInit(self, name, body, parts) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
