#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/LooseThing.h"

/* The list of what lies or flies around: grenades, claymores, books and the like. Messages to the name 0x2DABF2 set flags in all things of
   a kind, so that a script can take them away. */

enum { kLooseThingsName = 0x2DABF2 };

typedef struct LooseThings {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    u64 mKinds[5];                  /* 0x20  a bit for each LooseThing.mKind that gets the flag 1, 2, 4, 0x10, 0x20 */
} LooseThings;
CHECK_SIZEOF(LooseThings, 0x48);

void LooseThingInit(LooseThing* thing, s32 kind, Vec4* position, Vec4* step) {
    thing->mKind = kind;
    thing->mPosition = position;
    thing->mStep = step;
    thing->mFlags = 0;
}

void LooseThingAdd(LooseThing* thing) {
    thing->mNext = lbl_805809C0;
    lbl_805809C0 = thing;
}

s32 LooseThingRemove(LooseThing* thing) {
    LooseThing** link = &lbl_805809C0;
    LooseThing* next = *link;

    while (next != NULL) {
        if (next == thing) {
            *link = next->mNext;
            return 1;
        }
        link = &next->mNext;
        next = *link;
    }
    return 0;
}

static void LooseThingsMessages(LooseThings* self) {
    Message* message;
    s32 count = MessagesFor(kLooseThingsName, &message);

    while (--count >= 0) {
        s32 what = message->mWords[0];
        u64 kinds;

        if (message->mWordCount >= 2) {
            kinds = 1LL << message->mWords[1];
        } else {
            kinds = -1LL;
        }
        switch (what) {
        case 0:
            self->mKinds[0] |= kinds;
            break;
        case 1:
            self->mKinds[1] |= kinds;
            break;
        case 2:
            self->mKinds[2] |= kinds;
            break;
        case 3:
            self->mKinds[3] |= kinds;
            break;
        case 4:
            self->mKinds[4] |= kinds;
            break;
        }
        message++;
    }
}

static void LooseThingsUpdate(LooseThings* self) {
    LooseThing* thing;
    LooseThing* next;

    self->mKinds[0] = 0;
    self->mKinds[1] = 0;
    self->mKinds[2] = 0;
    self->mKinds[3] = 0;
    self->mKinds[4] = 0;
    LooseThingsMessages(self);
    next = lbl_805809C0;
    while (next != NULL) {
        u64 kind;

        thing = next;
        next = next->mNext;
        kind = 1LL << thing->mKind;
        if (kind & self->mKinds[0]) {
            thing->mFlags |= 1;
        }
        if (kind & self->mKinds[1]) {
            thing->mFlags |= 2;
        }
        if (kind & self->mKinds[2]) {
            thing->mFlags |= 4;
        }
        if (kind & self->mKinds[3]) {
            thing->mFlags |= 0x10;
        }
        if (kind & self->mKinds[4]) {
            thing->mFlags |= 0x20;
        }
    }
    ActorWait(self, kLooseThingsName);
}

static void LooseThingsEnd(LooseThings* self) {
}

void* NewLooseThings(void) {
    LooseThings* self = ActorNew(10, 0x2000, sizeof(LooseThings), 0);

    ActorSetFuncs(self, (ActorFunc)LooseThingsUpdate, (ActorFunc)LooseThingsEnd);
    lbl_805809C0 = NULL;
    return self;
}
