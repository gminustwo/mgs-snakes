#include "Engine/Actor.h"
#include "Game/Gear.h"
#include "Game/GearSet.h"
#include "Game/MerylAlly.h"
#include "Game/Wolf.h"

/* The loose pieces on the clothes of somebody in a cutscene. */

typedef struct WornGear {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
} WornGear;
CHECK_SIZEOF(WornGear, 0x34);

static void GearSetUpdate(WornGear* self) {
}

static void GearSetEnd(WornGear* self) {
}

static s32 GearSetInit(WornGear* self, s32 kind) {
    Body* body = self->mBody;

    switch (body->mObject->mModel->mResource) {
    case 0x112BEC:
    case 0x656E74:
        HazmatGear(self, body);
        break;
    case 0x26E012:
        ArcticGear(self, body);
        break;
    case 0x914575:
        ArmorGear(self, body);
        break;
    case 0x23E574:
        fn_7F130FA0(self, body);
        break;
    case 0x1031AB:
        fn_7F131004(self, body);
        break;
    case 0x903574:
    case 0xF13A39:
        ActorLink(self, MerylGear(body));
        break;
    case 0xD38DF3:
        ActorLink(self, WolfParkaGear(body));
        break;
    case 0x313BB2:
        ActorLink(self, WolfGear(body));
        break;
    default:
        switch (kind) {
        case 4:
            ActorLink(self, MerylGear(body));
            break;
        case 8:
            fn_7F131004(self, body);
            break;
        case 1:
            ActorLink(self, WolfGear(body));
            break;
        case 2:
            ActorLink(self, WolfParkaGear(body));
            break;
        }
        break;
    }
    return 0;
}

void* NewWornGear(Body* body, s32 kind) {
    WornGear* self = ActorNew(6, 0x2000, sizeof(WornGear), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GearSetUpdate, (ActorFunc)GearSetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBody = body;
        if (GearSetInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
