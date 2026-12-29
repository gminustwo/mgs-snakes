#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/Gear.h"

/* Hangs a piece of gear on somebody whom the script names. */

typedef struct GearActor {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    u8 x34_[4];
    Body* mBody;                    /* 0x38 */
} GearActor;
CHECK_SIZEOF(GearActor, 0x3C);

static void GearActorUpdate(GearActor* self) {
}

static void GearActorEnd(GearActor* self) {
}

static const Angles kAngles = {0, 0, 0, 0};
static const Vec4 kPlace = {0.0f, 0.0f, 20.0f, 0.0f};
static const Vec4 kPlace2 = {0.0f, 0.0f, 0.0f, 0.0f};
static const GearFixed kGear[] = {{0x59351F, 0, &kAngles, 12, &kPlace, 12, &kPlace2}};

static void* GearActorMakeGear(Body* body) {
    void* gear = NULL;

    if (ResourceGet(ResourceId(0x59351F, 'k')) != NULL) {
        gear = fn_7F2F8060(body, 0, 0, kGear, 1, NULL, 0);
    }
    return gear;
}

static s32 GearActorInit(GearActor* self, s32 name) {
    Control* control;

    self->mName = name;
    if (ScriptFind('a') != NULL) {
        control = ControlFind(ScriptNextNumber());
        if (control != NULL) {
            self->mBody = control->mBody;
            if (self->mBody == NULL) {
                self->mBody = (Body*)((u8*)control + 0x190);        /* he hasn't told his control yet: where Snake's is (SnakeActor.h) */
            }
        }
    }
    ActorLink(self, GearActorMakeGear(self->mBody));
    return 0;
}

void* NewGearActor(s32 name) {
    GearActor* self = ActorNew(6, 0x2000, sizeof(GearActor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GearActorUpdate, (ActorFunc)GearActorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GearActorInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
