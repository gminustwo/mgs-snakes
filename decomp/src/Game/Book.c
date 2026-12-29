#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Book.h"
#include "Game/BookObject.h"
#include "Game/Bullet.h"
#include "Game/Ground.h"
#include "Game/LooseThing.h"
#include "Game/Map.h"
#include "Game/Spots.h"

/* A book that lies on the ground for guards to find. What is seen of it is another actor, its child (NewBookObject). */

enum { kBooks = 16, kBookLife = 7200, kBookFades = 7110, kWeaponBook = 21 };

typedef struct Book {
    Actor mActor;                   /* 0x00 */
    u8 x30_[0x84];
    Spot mSpot;                     /* 0xB4  mValue & 0x40000000: it goes; 0x1000: not to be found (a guess) */
    LooseThing mThing;              /* 0xD4 */
    s32 mMaps;                      /* 0xE8 */
    s32 mTime;                      /* 0xEC */
} Book;
CHECK_SIZEOF(Book, 0xF0);

u8 gBooks;

static void BookUpdate(Book* self) {
    self->mTime++;
    if (self->mTime == kBookFades) {
        ActorSendToChildren(self, 1, 0);
    }
    if (self->mTime >= kBookLife || (self->mThing.mFlags & 1)) {
        ActorEnd(self);
    } else if (self->mSpot.mValue & 0x40000000) {
        ActorEnd(self);
    }
}

static void BookEnd(Book* self) {
    CommonSpotRemove(&self->mSpot);
    LooseThingRemove(&self->mThing);
    gBooks--;
}

static s32 BookInit(Book* self, Body* body, const Angles* angles) {
    Vec4 at;
    s32 map, zone;
    s32 grounds;
    s32 maps;
    s32 place;

    MatrixGetPlace(&body->mObject->mMatrix, &at);
    fn_7F103FE4(&at, &map, &zone);
    grounds = MapBitAgain(map);
    maps = GroundsMaps(grounds);
    place = fn_7F1025F8(grounds, &at, zone);
    SpotInit(&self->mSpot, &at, place, 0x20);
    CommonSpotAdd(&self->mSpot);
    self->mMaps = maps;
    MapSetCurrent(self->mMaps);
    ActorLink(self, NewBookObject(body, angles));
    MapSetCurrent(gCurrentMap);
    self->mThing.mKind = kWeaponBook;
    self->mThing.mPosition = &self->mSpot.mPosition;
    self->mThing.mStep = NULL;
    LooseThingAdd(&self->mThing);
    self->mTime = 0;
    gBooks++;
    return 0;
}

static s32 BookMessage(void* actor, s32 message, s32 value) {
    Book* self = actor;

    switch (message) {
    case 0:
        self->mSpot.mValue |= 0x1000;
        break;
    case 1:
        self->mTime = kBookFades - 1;
        break;
    case 2:
        self->mSpot.mValue &= ~0x1000;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewBook(Body* body, const Angles* angles) {
    Book* self;

    if (gBooks >= kBooks) {
        return NULL;
    }
    self = ActorNew(5, 0x2000, sizeof(Book), 0x18);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BookUpdate, (ActorFunc)BookEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetMessage(self, BookMessage);
        if (BookInit(self, body, angles) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (gState->x168_ < 30000) {
            gState->x168_++;
        }
        fn_7F2568E4(kWeaponBook);
    }
    return self;
}
