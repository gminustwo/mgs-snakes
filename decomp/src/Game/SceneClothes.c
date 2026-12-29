#include "Engine/Actor.h"
#include "Game/ClothStrip.h"
#include "Game/Control.h"
#include "Game/GearKinds.h"
#include "Game/Hair.h"
#include "Game/HungCloth.h"
#include "Game/SceneClothes.h"

/* What hangs on a figure whose model a changed scene has replaced ("DemoAllChange"): Snake's bandana and gear, Meryl's and others' hair
   and clothes (whose is a guess where no file says it). */

enum {                              /* the flags of SceneNamesRead's pairs */
    kClothesOther = 1,
    kClothesUnused = 0x20000000,
    kClothesUsual = 0x80000000      /* the script says nothing about them */
};

static Vec4 sKnot = {0.0f, 60.0f, -90.0f, 1.0f};

static void SceneClothesMake(Actor* self, s32 name, Control* control, s32 model, s32 flags) {
    Body* body = control->mBody;
    s32 cloth;
    s32 push;

    flags &= ~kClothesUnused;
    switch (model) {
    case 0x3EA621:
    case 0x413AA8:
    case 0x55AAA5:
        ActorLink(self, NewClothStrip(0x265239, 2, body, 12, &sKnot, NULL, 1, 0, 1, 0x833F12, 1.0f));
        ActorLink(self, NewClothStrip(0x26523A, 3, body, 12, &sKnot, NULL, 1, 0, 1, 0x833F12, 1.0f));
        if (flags & kClothesUsual) {
            flags = 0xF0000;
        }
        NewGearSet(self, body, 1, flags);
        break;
    case 0x12A60D:
    case 0x5420BD:
        cloth = 0x73B954;
        ActorLink(self, NewClothStrip(cloth, 4, body, 2, NULL, NULL, 1, 0, 1, 0x3ABD31, 1.1f));
        break;
    case 0x26F2C6:
        if (flags & kClothesOther) {
            cloth = 0xA843F0;
            push = 0xC80A34;
            ActorLink(self, fn_7F2FD26C(name, cloth, 4, body, 12, NULL, NULL, 3, 0, 0, push, 0.9f));
        } else {
            cloth = 0x73B954;
            push = 0x3ABD31;
            ActorLink(self, NewClothStrip(cloth, 4, body, 2, NULL, NULL, 1, 0, 1, push, 1.1f));
        }
        cloth = 0x72830B;
        ActorLink(self, fn_7F306668(name, &cloth, 1, 3, body, 2, NULL, NULL, push, 0, 1.1f));
        break;
    }
}

void* NewSceneClothes(s32 name, Control* control, s32 model, s32 flags) {
    Actor* self = ActorNew(6, 0x2000, sizeof(Actor) + 8, 0);

    if (self != NULL) {
        ActorSetFuncs(self, NULL, NULL);
        self->mFlags |= 0x80;
        self->mSibling = NULL;
        self->mOwner = NULL;
        self->mChild = NULL;
        self->mMessage = ActorDefaultMessage;
        SceneClothesMake(self, name, control, model, flags);
    }
    return self;
}
