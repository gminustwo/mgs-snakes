#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/BookObject.h"
#include "Game/Map.h"
#include "Game/Situation.h"

/* The book that lies on the ground (Game/BookObject.h). */

#define PI 3.14159265f

enum { kBookFile = 0x8E265D };

/* What it lies on moves or goes: a RiderFunc. */
static void BookFloorMoved(void* thing, void* actor, s32 value, s32 what) {
    BookObject* self = actor;

    if (what & 0x3000) {
        ActorSendToOwner(self, 0, 0);
        self->mBody.mState = kBookFalls;
        self->mGoes = 1;
        self->mBody.mMove.mStep.y = 1.0f;
        self->mBody.mMove.mTurn.x = (Random() & 0xE0) - 0x80;
        self->mBody.mMove.mTurn.y = (Random() & 0xE0) - 0x80;
        self->mBody.mOpenStep = -PI / 9.0f;
        self->mBody.mState = kBookThrown;
        RiderRemove(self->mFloor.mMoving, &self->mRider);
        self->mFloor.mFlags &= ~kMovingThing;
    }
}

static void BookTakeFloor(BookObject* self) {
    ControlWall floors[2];
    s32 kinds[2];

    if (fn_7F106A30(self->mGrounds, &self->mBody.mMove.mPlace, 0xF, 0x2000000) & 1) {
        fn_7F106DDC(floors, kinds);
        self->mFloor = floors[0];
        if (WallIsMoving(&self->mFloor)) {
            RiderAdd(self->mFloor.mMoving, &self->mRider, BookFloorMoved, self, 0);
        }
    }
}

static s32 BookInitTarget(BookBody* self, u32 map, ModelPart* parts, s32 n) {
    Vec4 size;
    Vec4 middle;
    Vec4 max;
    Vec4 min;
    Target* target = &self->mTargets[n];

    max = (Vec4){parts[n].mMax.x, parts[n].mMax.y, parts[n].mMax.z, 0.0f};
    min = (Vec4){parts[n].mMin.x, parts[n].mMin.y, parts[n].mMin.z, 0.0f};
    PSVEC4Subtract(&max, &min, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Add(&max, &min, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(target, 0x2100000 | kTargetTurned | 1, map, 3, &size, &middle);
    TargetSetDamage(target, &self->mDamage[n], 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, BookHit, self);
    TargetAdd(target);
    TargetSetMatrix(target, &self->mObject->mParts[n], gCurrentMap);
    return 0;
}

static s32 BookInitPages(BookObject* self) {
    s32 i;
    BookPage* page;

    if ((self->mPageModel = ResourceGet(ResourceId(kBookFile, 'k'))) == NULL) {
        return Complain("No Page KMS-MODEL (not in data.cnf) :: NewPutBookObject\n");
    }
    if ((self->mPageShapes = ResourceGet(ResourceId(kBookFile, 'c'))) == NULL) {
        return Complain("No Page CV2-MODEL (not in data.cnf) :: NewPutBookObject\n");
    }
    page = self->mPages;
    i = kBookPages;
    while (--i >= 0) {
        page->mFrames = -11;
        page->mMorph = NULL;
        page->mObject = NULL;
        page++;
    }
    self->mFlags |= 0x8000000;
    return 0;
}

static s32 BookInitBody(BookObject* self, Object* object, s32 map, const Angles* angles) {
    BookBody* body = &self->mBody;

    self->mStartY = object->mMatrix.mRow[3].y;
    if ((body->mObject = ObjectNew(object->mModel, 0x22, 0)) == NULL) {
        return Complain("Can't initialize DG_OBJS(Maybe no memory) :: NewPutBookObject\n");
    }
    ObjectShow(body->mObject);
    ObjectUseTextures(body->mObject, map);
    ObjectSetLighting(body->mObject, &body->mLighting);
    body->mObject->x14c_ |= 8;
    switch (fn_7F022504()) {
    case 5:
    case 13:
    case 38:
    case 39:
        ObjectSetKind(body->mObject, 3);
        break;
    }
    LightsAt(&body->mObject->mMatrix.mRow[3], &body->mLighting, &body->mObject->mLights);
    body->mState = kBookLies;
    body->mOwner = self;
    body->mLift = 4.0f * Random01();
    body->mStartY = object->mMatrix.mRow[3].y;
    body->mOpen = 15.0f * PI / 16.0f;
    body->mOpenStep = 0.0f;
    self->mGoes = 0;
    body->mStart.x = body->mMove.mAngles.x = angles->x + 0x400;
    body->mStart.y = body->mMove.mAngles.y = angles->y;
    body->mStart.z = body->mMove.mAngles.z = angles->z;
    body->mMove.mPlace = object->mMatrix.mRow[3];
    MatrixTurnBy(&body->mObject->mMatrix, &kIdentity, &body->mMove.mAngles);
    MatrixMoveBy(&body->mObject->mMatrix, &body->mMove.mPlace);
    BookPlaceCovers(body);
    BookInitTarget(body, map, object->mModel->mLevel->mParts, 0);
    BookInitTarget(body, map, object->mModel->mLevel->mParts, 1);
    return 0;
}

static void BookMessages(BookObject* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);
    s32 i;

    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            break;
        }
        message++;
    }
}

static void BookBodyEnd(BookBody* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
        self->mObject = NULL;
    }
    TargetEnd(&self->mTargets[0]);
    TargetEnd(&self->mTargets[1]);
}

void BookPageEnd(BookPage* page) {
    if (page->mObject != NULL) {
        ObjectHide(page->mObject);
        ObjectFree(page->mObject);
        page->mObject = NULL;
        if (page->mMorph != NULL) {
            MeshMorphFree(page->mMorph);
        }
        page->mMorph = NULL;
    }
}

static void BookObjectEnd(BookObject* self) {
    s32 i;
    BookPage* page;

    BookBodyEnd(&self->mBody);
    if (WallIsMoving(&self->mFloor)) {
        RiderRemove(self->mFloor.mMoving, &self->mRider);
    }
    page = self->mPages;
    i = kBookPages;
    while (--i >= 0) {
        BookPageEnd(page);
        page++;
    }
}

static void BookObjectUpdate(BookObject* self) {
    BookMessages(self);
    if (self->mWait > 0) {
        self->mWait--;
    }
    if (self->mBlinks != 0) {
        if (gFrames & 1) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    }
    if (self->mBody.mState > 0) {
        BookBodyMove(self);
    }
    if (!(self->mFlags & 0x8000000)) {
        BookPagesMove(self);
    }
    LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mBody.mLighting, &self->mBody.mObject->mLights);
}

static s32 BookObjectInit(BookObject* self, Object* object, const Angles* angles) {
    self->mGrounds = MapsGrounds(gCurrentMap);
    self->mMap = gCurrentMap;
    if (BookInitBody(self, object, gCurrentMap, angles) != 0) {
        return -1;
    }
    if (BookInitPages(self) != 0) {
        return -1;
    }
    BookTakeFloor(self);
    return 0;
}

static s32 BookObjectMessage(void* actor, s32 message, s32 value) {
    BookObject* self = actor;

    switch (message) {
    case 1:
        self->mBlinks = 1;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewBookObject(Body* body, const Angles* angles) {
    BookObject* self = ActorNew(6, 0x2000, sizeof(BookObject), 0x10);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BookObjectUpdate, (ActorFunc)BookObjectEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetMessage(self, BookObjectMessage);
        if (BookObjectInit(self, body->mObject, angles) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
