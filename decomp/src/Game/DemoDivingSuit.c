#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/DemoHair.h"
#include "Game/Effects.h"

/* What swings on Snake's diving suit in cutscenes: his fins and the hose for the air. */

typedef struct DemoDivingSuit {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
    void* mRightFin;                /* 0x38 */
    void* mLeftFin;                 /* 0x3C */
    void* mHose;                    /* 0x40 */
} DemoDivingSuit;
CHECK_SIZEOF(DemoDivingSuit, 0x44);

static void DemoDivingSuitUpdate(void* self) {
}

static void DemoDivingSuitEnd(DemoDivingSuit* self) {
    if (self->mRightFin != NULL) {
        ActorEndIfAlive(self->mRightFin);
        self->mRightFin = NULL;
    }
    if (self->mLeftFin != NULL) {
        ActorEndIfAlive(self->mLeftFin);
        self->mLeftFin = NULL;
    }
    if (self->mHose != NULL) {
        ActorEndIfAlive(self->mHose);
        self->mHose = NULL;
    }
}

static s32 DemoDivingSuitInit(DemoDivingSuit* self, s32 name, Body* body, s32 parts) {
    self->mName = name;
    self->mBody = body;
    if (parts & 1) {
        self->mLeftFin = HairNew(0xAB0106, NameHash("sna_scu_l_fin"), 1, body, &lbl_7F493220, &gNoAngles, 0, 0, 0, 1.2f);
        self->mRightFin = HairNew(0x2B0108, NameHash("sna_scu_r_fin"), 2, body, &lbl_7F493220, &gNoAngles, 0, 0, 0, 1.2f);
    }
    if (parts & 2) {
        self->mHose = HairNew(0x85706C, NameHash("sna_scu_air_hose"), 3, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x7E062D, 1.2f);
    }
    return 0;
}

void* NewDemoDivingSuit(s32 name, Body* body, s32 parts) {
    DemoDivingSuit* self = ActorNew(6, 0x2000, sizeof(DemoDivingSuit), 0);

    if (self != NULL) {
        ActorSetFuncs(self, DemoDivingSuitUpdate, (ActorFunc)DemoDivingSuitEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DemoDivingSuitInit(self, name, body, parts) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
