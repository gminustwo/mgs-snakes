#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/MapGraph.h"
#include "Game/Picture.h"
#include "Game/Status.h"

/* The frame of the screen that shows a map, a file of pictures: it opens, stays, and closes when it is told to. Its three bars are an actor of their
   own (Game/MapGraph.c). */

enum {                              /* the names of its movements */
    kMoveOpen = 0x8A3FB, kMoveOpen2 = 0x15C261, kMoveStay = 0x5D259C, kMoveClose = 0x54A0F8
};

enum { kStarts = 1, kRuns = 2 };    /* mFlags: mMove is to be started; it was, and the next one follows */

typedef struct MapScreen {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    Pair* mMark;                    /* 0x34  isn't used */
    u8 x38_[4];
    s32 mMove;                      /* 0x3C */
    s32 mFlags;                     /* 0x40 */
    u8 x44_[4];
    Angles mAngles;                 /* 0x48  the camera's in the last frame */
    s32* mWhich;                    /* 0x50 */
    u8* mCanChoose;                 /* 0x54  isn't used */
    s32 x58_;                       /* 0x58  1 */
    u8 x5c_[4];
    void (*mUpdate)(struct MapScreen* self);    /* 0x60 */
} MapScreen;
CHECK_SIZEOF(MapScreen, 0x64);

static s32 MapScreenMove(MapScreen* self);

static s32 MapScreenMessage(MapScreen* self, s32 message, s32 value) {
    switch (message) {
    case 1:
        self->mFlags |= kStarts;
        self->mFlags &= ~kRuns;
        self->mMove = kMoveClose;
        fn_7F2E4C28(self->mLayout);
        self->mUpdate = (void (*)(MapScreen*))MapScreenMove;
        ActorSendToChildren(self, 1, 0);
        break;
    case 2:
        ActorSendToOwner(self, 2, 1);
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static void MapScreenStay(MapScreen* self) {
    Camera* camera = ViewCamera(0);

    MapScreenMove(self);
    self->mAngles = camera->mAngles;
}

static void MapScreenUpdate(MapScreen* self) {
    if (HudWindowFlags & 0x400 || HudWindowFlags & 0x8000 || GameStatus(0x78000000)) {
        Picture* picture = fn_7F2E4FB0(self->mLayout, 0x2A4634);

        if (picture == NULL) {
            return;
        }
        picture->mFlags |= kPictureUnseen;
    }
    self->mUpdate(self);
}

static s32 MapScreenMove(MapScreen* self) {
    s32 left = fn_7F2E50A0(self->mLayout);

    if (left != kLayoutMoves && self->mFlags & kRuns) {
        switch (self->mMove) {
        case kMoveOpen:
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            self->mMove = kMoveOpen2;
            break;
        case kMoveOpen2:
            self->mMove = kMoveStay;
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            self->mUpdate = MapScreenStay;
            ActorSendToOwner(self, 0x80, 0);
            break;
        case kMoveStay:
            self->mMove = kMoveStay;
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            break;
        case kMoveClose:
            ActorSendToOwner(self, 2, 2);
            ActorEnd(self);
            break;
        }
    }
    if (left != kLayoutMoves && self->mFlags & kStarts && left == 0) {
        fn_7F2E4C98(self->mLayout, self->mMove);
        self->mFlags &= ~kStarts;
        self->mFlags |= kRuns;
    }
    return 0;
}

static void MapScreenEnd(MapScreen* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 MapScreenInit(MapScreen* self, s8 r4) {
    void* graph;

    self->mLayout = fn_7F2E4A7C(NameHash("map_screen"), 4, 0, 0, 1);
    if (self->mLayout < 0) {
        return -1;
    }
    self->mMove = kMoveOpen;
    self->mFlags = kStarts;
    self->mUpdate = (void (*)(MapScreen*))MapScreenMove;
    ActorSetMessage(self, (ActorMessageFunc)MapScreenMessage);
    graph = NewMapGraph(self->mWhich);
    if (graph == NULL) {
        return -1;
    }
    ActorLink(self, graph);
    self->x58_ = 1;
    return 0;
}

void* NewMapScreen(Pair* mark, s32* which, s8 r5, u8* canChoose) {
    MapScreen* self = ActorNew(1, 0x2000, sizeof(MapScreen), 0xC8);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MapScreenUpdate, (ActorFunc)MapScreenEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mMark = mark;
    self->mWhich = which;
    self->mCanChoose = canChoose;
    if (MapScreenInit(self, r5) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
