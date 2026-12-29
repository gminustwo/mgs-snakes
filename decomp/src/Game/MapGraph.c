#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/MapGraph.h"
#include "Game/Picture.h"
#include "Game/Status.h"

/* Three bars on the screen that shows a map (Game/MapScreen.c). */

enum {                              /* the names of the movements of its file of pictures, as in Game/MapScreen.c */
    kMoveOpen = 0x8A3FB, kMoveOpen2 = 0x15C261, kMoveStay = 0x5D259C, kMoveClose = 0x54A0F8
};

enum { kStarts = 1, kRuns = 2, kHasBars = 4 };      /* mFlags */

enum { kBars = 3 };

typedef struct GraphBar {
    Picture* mPicture;              /* 0x0  a line; mTo.x is where the bar ends */
    f32 mGoal;                      /* 0x4 */
    f32 mPace;                      /* 0x8 */
} GraphBar;

typedef struct MapGraph {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    GraphBar mBars[kBars];          /* 0x34 */
    s32 mTurn;                      /* 0x58  the bar whose length counts now */
    Angles mAngles;                 /* 0x5C  the camera's in the last frame */
    s32 mMove;                      /* 0x64 */
    s32 mFlags;                     /* 0x68 */
    s32* mWhich;                    /* 0x6C  or NULL */
    s32 mLast;                      /* 0x70  *mWhich in the last frame */
    f32 mStrength;                  /* 0x74  1 after a change, then less and less */
    void (*mUpdate)(struct MapGraph* self);     /* 0x78 */
} MapGraph;
CHECK_SIZEOF(MapGraph, 0x7C);

static s32 MapGraphMove(MapGraph* self);

static s32 MapGraphMessage(MapGraph* self, s32 message, s32 value) {
    switch (message) {
    case 1:
        self->mMove = kMoveClose;
        self->mFlags |= kStarts;
        self->mFlags &= ~kRuns;
        fn_7F2E4C28(self->mLayout);
        self->mUpdate = (void (*)(MapGraph*))MapGraphMove;
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static void MapGraphFindBars(MapGraph* self) {
    s32 name, i;

    if (self->mFlags & kHasBars) {
        return;
    }
    for (i = 0, name = 0x524E06; i < kBars; name++, i++) {
        Picture* picture = fn_7F2E4FB0(self->mLayout, name);

        if (picture == NULL) {
            fn_7F275ECC("graph");
            return;
        }
        picture->mFlags &= ~kPictureUnseen;
        self->mBars[i].mPicture = picture;
        self->mBars[i].mGoal = 0.0f;
        self->mBars[i].mPicture->mLine.mColors[0].a = 0x40;
        self->mBars[i].mPicture->mLine.mColors[1].a = 0x40;
    }
    self->mFlags |= kHasBars;
}

static void MapGraphBars(MapGraph* self) {
    f32 y;
    f32 goal, length;
    s32 i;
    f32 step, x;
    Camera* camera = ViewCamera(0);

    x = camera->mAngles.x - self->mAngles.x;
    y = camera->mAngles.y - self->mAngles.y;
    x *= 6.1766386f;
    y *= 6.1766386f;
    x = AbsF(x);
    y = AbsF(y);
    if (x > 153.0f) {
        x = 153.0f;
    }
    if (y > 153.0f) {
        y = 153.0f;
    }
    for (i = 0; i < kBars; i++) {
        Picture* picture = self->mBars[i].mPicture;

        if (self->mBars[i].mGoal > picture->mLine.mTo.x - 4.0f && self->mBars[i].mGoal < 4.0f + picture->mLine.mTo.x ||
            self->mBars[i].mGoal == 0.0f || picture->mLine.mFrom.x == picture->mLine.mTo.x) {
            length = (self->mBars[self->mTurn].mPicture->mLine.mTo.x - self->mBars[self->mTurn].mPicture->mLine.mFrom.x) / 24.0f;
            switch (i) {
            case 0:
                self->mBars[i].mPace = 1.6f + Random01();
                goal = 48.0f + (picture->mLine.mFrom.x + (s32)(x + y) % 128);
                goal += self->mStrength * (16.0f * (6.0f * Random01()));
                break;
            case 1:
                self->mBars[i].mPace = 3.0f * Random01() + 1.6f;
                goal = 16.0f + (picture->mLine.mFrom.x + (s32)(self->mBars[0].mGoal / 2.0f) % 128);
                goal += self->mStrength * (16.0f * (10.0f * Random01()));
                break;
            default:
                self->mBars[i].mPace = (self->mBars[0].mPace + self->mBars[1].mPace) * Random01() + 1.0f;
                goal = 32.0f + (picture->mLine.mFrom.x + (s32)y % 128);
                goal += self->mStrength * (16.0f * (24.0f * Random01()));
                break;
            }
            goal -= length * self->mStrength;
            if (goal) {         /* surely meant to be < 0: this way the goal is always 0 */
                goal = 0.0f;
            } else if (goal > 128.0f) {
                goal = 128.0f;
            }
            self->mBars[i].mGoal = goal;
        }
        step = AbsF((self->mBars[i].mGoal - picture->mLine.mTo.x) / self->mBars[i].mPace);
        step = -step;
        picture->mLine.mTo.x += step;
        if (picture->mLine.mTo.x >= 128.0f) {
            picture->mLine.mTo.x = 128.0f;
        }
        if (picture->mLine.mFrom.x >= picture->mLine.mTo.x) {
            picture->mLine.mTo.x = picture->mLine.mFrom.x;
        }
        self->mBars[i].mPicture->mLine.mColors[0].a = 0x40;
        self->mBars[i].mPicture->mLine.mColors[1].a = 0x40;
    }
    self->mTurn++;
    self->mTurn %= kBars;
}

static void MapGraphWatch(MapGraph* self);

static void MapGraphStay(MapGraph* self) {
    Camera* camera = ViewCamera(0);

    MapGraphMove(self);
    MapGraphWatch(self);
    MapGraphBars(self);
    self->mAngles = camera->mAngles;
}

static void MapGraphWatch(MapGraph* self) {
    if (self->mWhich == NULL) {
        return;
    }
    if (self->mLast != *self->mWhich) {
        self->mStrength = 1.0f;
        self->mLast = *self->mWhich;
    } else if (self->mStrength > 0.05f) {
        self->mStrength -= 0.01f;
    }
}

static void MapGraphUpdate(MapGraph* self) {
    if (HudWindowFlags & 0x400 || HudWindowFlags & 0x8000 || GameStatus(0x78000000)) {
        Picture* picture = fn_7F2E4FB0(self->mLayout, 0x2A4634);

        if (picture == NULL) {
            return;
        }
        picture->mFlags |= kPictureUnseen;
    }
    self->mUpdate(self);
}

static s32 MapGraphMove(MapGraph* self) {
    s32 left = fn_7F2E50A0(self->mLayout);

    if (left != kLayoutMoves && self->mFlags & kRuns) {
        switch (self->mMove) {
        case kMoveOpen:
            self->mMove = kMoveOpen2;
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            MapGraphFindBars(self);
            break;
        case kMoveOpen2:
            self->mMove = kMoveStay;
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            self->mUpdate = MapGraphStay;
        case kMoveStay:
            self->mMove = kMoveStay;
            self->mFlags |= kStarts;
            self->mFlags &= ~kRuns;
            break;
        case kMoveClose:
            ActorSendToOwner(self, 2, 1);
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

static void MapGraphEnd(MapGraph* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 MapGraphInit(MapGraph* self) {
    self->mLayout = fn_7F2E4A7C(NameHash("map_screen"), 4, 1, 0, 1);
    if (self->mLayout < 0) {
        return -1;
    }
    self->mMove = kMoveOpen;
    self->mFlags = kStarts;
    self->mUpdate = (void (*)(MapGraph*))MapGraphMove;
    self->mLast = 0xFF;
    ActorSetMessage(self, (ActorMessageFunc)MapGraphMessage);
    return 0;
}

void* NewMapGraph(s32* which) {
    MapGraph* self = ActorNew(1, 0x2000, sizeof(MapGraph), 0xC8);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MapGraphUpdate, (ActorFunc)MapGraphEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mWhich = which;
    if (MapGraphInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
