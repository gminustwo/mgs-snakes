#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Bullet.h"
#include "Game/C4.h"
#include "Game/C4Wall.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Hanging.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Walls.h"
#include "Game/WaterEntry.h"
#include "Sdk/MTX.h"

enum { kWeaponC4 = 9, kModelC4 = 0x19932 };

static Vec4 sOffset = {47.5f, -131.5f, 7.5f, 0.0f};
static Vec4 sBodyOffset = {-123.0f, 25.0f, -156.0f, 0.0f};
static Angles sTurn = {-1024, 762, 0, 0};

static void C4ListAdd(C4* self) {
    C4List* list = lbl_8057F940;
    C4* at;

    if (list == NULL) {
        return;
    }
    at = &list->mHead;
    while (at->mNext != NULL) {
        at = at->mNext;
    }
    at->mNext = self;
    self->mNext = NULL;
    self->mNumber = list->mNextNumber;
    list->mCount++;
    list->mNextNumber++;
    if (!(self->mFlags & kC4Prepared)) {
        lbl_80580946++;
    }
}

static void C4ListRemove(C4* self) {
    C4List* list = lbl_8057F940;
    C4* at;
    C4* before;
    s32 isThere;

    if (list != NULL) {
        at = list->mHead.mNext;
        before = &list->mHead;
        isThere = 0;
        while (at != NULL) {
            if (at->mNumber == self->mNumber) {
                isThere = 1;
                before->mNext = at->mNext;
                break;
            }
            before = at;
            at = at->mNext;
        }
        if (!isThere) {
            return;
        }
        list->mCount--;
    }
    if (!(self->mFlags & kC4Prepared)) {
        lbl_80580946--;
    }
}

/* Tells the script: its name; 0: goes off, 1: was hit, 2: neither; its place. */
static void C4Tell(C4* self) {
    if ((self->mFlags & kC4Asks) && (self->mTime <= 0 || (self->mFlags & kC4GoesOff))) {
        self->mScript = lbl_8057F92C;
    }
    if (self->mScript != 0) {
        s32 values[5];
        ScriptArgs args;

        args.mCount = 5;
        args.mValues = values;
        values[0] = self->mName;
        if (self->mFlags & kC4GoesOff) {
            values[1] = 0;
        } else if (self->mFlags & kC4IsHit) {
            values[1] = 1;
        } else {
            values[1] = 2;
        }
        if ((self->mFlags & kC4Asks) && self->mTime <= 0) {
            values[1] = 0;
        }
        values[2] = self->mMatrix.mRow[3].x;
        values[3] = self->mMatrix.mRow[3].y;
        values[4] = self->mMatrix.mRow[3].z;
        if (!PlayHasStopped()) {
            GameScriptCall(self->mScript, &args);
        }
    }
}

static void C4Together(C4* self);

/* Something hits it: explosions set it off, bullets harm those of the script. */
static void C4Hit(Target* attack, Target* target, void* data) {
    C4* self = data;

    if (self->mFlags & (kC4IsHit | kC4GoesOff)) {
        return;
    }
    if (!(target->mHit & 1)) {
        return;
    }
    if (target->mKind & 0x203E0) {
        self->mFlags |= kC4GoesOff | kC4TargetOff;
        self->mFuse = 8;
        TargetEnd(target);
        C4Together(self);
        return;
    } else if (target->mKind & 0x800000004801ELL) {
        self->mFlags |= kC4GoesOff | kC4TargetOff;
        self->mFuse = 1;
        TargetEnd(target);
        C4Together(self);
        return;
    } else if ((target->mKind & 0x4000) && (self->mFlags & kC4Prepared) && !(self->mFlags & kC4Safe) && !(self->mFlags & kC4IsHit)) {
        self->mHits |= 1;
        self->mDamage += attack->mDamage->mForce;
        ActorSendToChildren(self, 2, self->mDamage);
        if (self->mDamage >= 1800) {
            self->mFlags |= kC4IsHit;
            if (self->mKind == kC4OnBody) {
                if (self->mDoll != -1) {
                    fn_7F2F7248(self->mDoll, 0);
                }
            } else {
                self->mBody.mObject->mFlags &= ~kObjectWarm;
            }
            self->x254_ = 0;
            ActorSendToChildren(self, 4, self->mDamage);
            C4Tell(self);
        }
    }
    target->mHit &= ~1LL;
    target->mKind = 0;
}

/* Another one that goes off within 1.5 m: this one's explosion is another kind then. */
static void C4Together(C4* self) {
    Vec4 place;
    Vec4 other;
    Vec4 way;
    C4* last = NULL;
    C4* at = lbl_8057F944;

    place.x = self->mMatrix.mRow[3].x;
    place.y = self->mMatrix.mRow[3].y;
    place.z = self->mMatrix.mRow[3].z;
    while (self->mBlast == 0 && at != NULL) {
        other.x = at->mMatrix.mRow[3].x;
        other.y = at->mMatrix.mRow[3].y;
        other.z = at->mMatrix.mRow[3].z;
        VecSubtract(&place, &other, &way);
        if (VecLength(&way) < 1500.0f) {
            self->mBlast = 2;
        }
        last = at;
        at = at->mNextBlast;
    }
    if (self->mBlast == 0) {
        if (last != NULL) {
            last->mNextBlast = self;
        } else {
            lbl_8057F944 = self;
        }
        self->mNextBlast = NULL;
    }
}

/* The wall or floor it is on moved, or went. */
static void C4Ride(void* thing, void* data, s32 value, s32 what) {
    C4* self = data;

    if (what & 0x3000) {
        self->mFlags |= kC4Falls;
        RiderRemove(self->mHolder, &self->mRider);
        self->mHolder = NULL;
    } else {
        Matrix from = self->mMatrix;
        Matrix to;

        RiderMoveMatrix(thing, &from, &to);
        TransformSet(&to);
        TransformGet2(&self->mMatrix);
        TransformGet2(&self->mBody.mObject->mMatrix);
        TransformMove(&self->mOffset);
        TransformGet2(&to);
        if (self->mFlags & kC4Prepared) {
            TargetSetMatrix(&self->mTarget, &to, self->mMap);
        } else {
            TargetSetMatrixPlace(&self->mTarget, &to, self->mMap);
        }
    }
}

static void C4Fall(C4* self) {
    PlaceControl control __attribute__((aligned(16)));
    Matrix matrix;
    Vec4 place;

    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    MemClear(&control, sizeof(control));
    fn_7F022FB4(&control.mControl, 0, self->mMap, 0);
    fn_7F023F7C(&control.mControl, 40, 400, 300);
    fn_7F023FB4(&control.mControl, 0.0f, place.y - 40.0f);
    fn_7F023FC0(&control.mControl, 0x100, 0x2000000);
    control.mControl.xc0_ |= 0x40;
    control.mControl.mMapBit = self->mMap;
    control.mControl.mMap = MapsGrounds(self->mMap);
    control.mControl.mPosition = place;
    control.mControl.mRotation.x = 0;
    control.mControl.mRotation.y = 0;
    control.mControl.mRotation.z = 0x300;
    control.mControl.mTurn = control.mControl.mRotation;
    control.mControl.mStep.y = -64.0f;
    fn_7F023170(&control.mControl);
    if (control.mControl.mOnGround & 1) {
        self->mFlags &= ~kC4Falls;
        if (control.mControl.mGroundKinds[0] & 0x100) {
            self->mFuse = 1;
            self->mFlags |= kC4Quiet;
        }
    }
    if (control.mControl.mPosition.y < -4800.0f || control.mControl.mPosition.y < lbl_80556DEC) {
        self->mFuse = 1;
        self->mFlags |= kC4Quiet;
    }
    TransformToObject(self->mBody.mObject);
    TransformGet2(&self->mMatrix);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
    fn_7F023E10(&control.mControl);
}

/* From the script: 0 with 0: shots don't harm it, else they do; 1: it goes off. */
static void C4Messages(C4* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (--count >= 0) {
        s32* words = message->mWords;

        if (words[0] == 0) {
            if (words[1] == 0) {
                self->mFlags |= kC4Safe;
            } else {
                self->mFlags &= ~kC4Safe;
            }
        } else if (words[0] == 1) {
            if (!(self->mFlags & (kC4IsHit | kC4GoesOff | kC4HasTime))) {
                self->mFlags |= kC4GoesOff | kC4TargetOff;
                self->mFuse = 1;
                TargetEnd(&self->mTarget);
            }
        }
        message++;
    }
}

#define EXPLODE(r7, r8)                                                                                     \
    if (self->mMatrix.mRow[3].y < lbl_80556DEC && lbl_8058096C != NULL) {                                   \
        lbl_8058096C(&self->mMatrix.mRow[3], self->mSide, 1000, 2000, 40, 10, kWeaponC4, self->mBlast);     \
    } else {                                                                                                \
        fn_7F23B458(&self->mMatrix, self->mSide, 1500, 3000, r7, r8, kWeaponC4, self->mBlast);              \
    }

static void C4Update(C4* self) {
    if (self->mFlags & kC4Prepared) {
        C4Messages(self);
    }
    if (self->mKind != kC4OnBody && self->mKind != kC4OnThing) {
        MapSetCurrent(self->mMap);
        if (self->mFlags & kC4HidesAbove) {
            self->mBody.mObject->mFlags = ViewsAbove(self->mBody.mObject->mMatrix.mRow[3].y);
        }
    } else if (self->mKind == kC4OnThing) {
        Matrix matrix;

        MapSetCurrent(*self->mThingMap);
        TransformSet(self->mThingAt);
        TransformTurn(&self->mTurn);
        TransformMove(&self->mOffset);
        TransformToObject(self->mBody.mObject);
        ObjectUseTextures(self->mBody.mObject, *self->mThingMap);
        if (self->mThing->mFlags & 0x3000) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
        if (!(self->mFlags & kC4Prepared)) {
            TransformTurn(&sTurn);
            TransformGet2(&self->mMatrix);
            TransformMove(&sOffset);
            TransformGet2(&matrix);
        } else {
            TransformGet2(&self->mMatrix);
            matrix = self->mMatrix;
        }
        TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
    } else {
        C4Holder* holder = self->mHolder;
        Body* body = holder->mBody;
        Matrix matrix;

        MapSetCurrent(body->mTextureSet);
        self->mMap = body->mTextureSet;
        TransformSet(&body->mObject->mParts[self->mPart].mMatrix);
        if (!(self->mFlags & kC4Prepared)) {
            TransformMove(&self->mOffset);
            TransformTurn(&sTurn);
            TransformGet2(&self->mMatrix);
            TransformMove(&sOffset);
            TransformGet2(&matrix);
        } else {
            TransformMove(&self->mOffset);
            TransformTurn(&self->mTurn);
            TransformGet2(&self->mMatrix);
            matrix = self->mMatrix;
        }
        TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
        if (!(holder->mFlags & 0x100000)) {
            if (self->mFlags & kC4Replaced) {
                C4Hold* hold;

                fn_7F2F6B9C(self->mDoll);
                hold = self->mHold;
                self->mDoll = fn_7F2F7418(hold->mModel, &hold->mTurn, holder->mBody, hold->mPart, &hold->mOffset, 0);
                holder->mFlags |= 0x100000;
            } else {
                ActorEnd(self);
                return;
            }
        }
    }
    if (self->mFlags & kC4Falls) {
        C4Fall(self);
    }
    if ((self->mFlags & kC4Prepared) && (self->mFlags & kC4HasTime) && self->mTime > 0
        && !(self->mFlags & (kC4IsHit | kC4GoesOff)) && --self->mTime <= 0) {
        self->mFlags |= kC4GoesOff | kC4TargetOff;
        self->mFuse = 1;
        TargetEnd(&self->mTarget);
    }
    if (self->mLoose.mFlags & 1) {
        self->mFlags |= kC4Quiet | kC4GoesOff;
        self->mFuse = 1;
    }
    if (self->mFuse > 0 && --self->mFuse == 0) {
        if (self->mFlags & kC4Prepared) {
            if (!PlayHasStopped()) {
                if (self->mMatrix.mRow[3].y < lbl_80556DEC && lbl_8058096C != NULL) {
                    lbl_8058096C(&self->mMatrix.mRow[3], self->mSide, 1000, 2000, 40, 10, kWeaponC4, self->mBlast);
                } else {
                    fn_7F23B458(&self->mMatrix, self->mSide, 1500, 3000, 0, 0, kWeaponC4, self->mBlast);
                }
            }
        } else if (!(self->mFlags & kC4Quiet)) {
            EXPLODE(40, 10);
        }
        self->mFlags |= kC4GoesOff;
        C4Tell(self);
        ActorEnd(self);
    }
    if (!(self->mFlags & kC4Prepared)) {
        if ((self->mFlags & kC4OnSignal) || lbl_8057F928 != 0) {
            HudFlagsSet(0x30000);
            if (self->mDelay <= 0) {
                self->mFlags |= kC4GoesOff | kC4TargetOff;
                EXPLODE(40, 10);
                TargetEnd(&self->mTarget);
                C4Tell(self);
                ActorEnd(self);
            } else {
                self->mDelay--;
            }
        }
    }
}

static void C4End(C4* self) {
    fn_7F348C1C(&self->mMatrix.mRow[3]);
    if (self->mKind != kC4OnBody) {
        if (self->mKind == kC4OnThing) {
            fn_7F042AAC(&self->mBody);
        } else {
            RiderRemove(self->mHolder, &self->mRider);
            fn_7F042AAC(&self->mBody);
        }
    } else {
        ((C4Holder*)self->mHolder)->mFlags &= ~0x100000;
        if (self->mDoll != -1) {
            fn_7F2F6B9C(self->mDoll);
        }
    }
    if (!(self->mFlags & kC4Prepared)) {
        LooseThingRemove(&self->mLoose);
    }
    if (!(self->mFlags & kC4TargetOff)) {
        TargetEnd(&self->mTarget);
    }
    if (self->mHold != NULL) {
        GV_FreeMemory(self->mHold);
    }
    C4ListRemove(self);
    HudFlagsClear(0x30000);
}

/* fromScript 1: the option Z may say how big it is */
static void C4InitTarget(C4* self, Matrix* at, s32 fromScript) {
    Target* target = &self->mTarget;
    Matrix matrix;
    Vec4 size;
    Vec4 place;
    Vec4 offset;

    TransformSet(at);
    TransformPoints(&self->mOffset, &place, 1);
    if (self->mFlags & kC4Prepared) {
        if (fromScript == 1 && ScriptFind('Z') != NULL) {
            size.x = ScriptNextNumber();
            size.y = ScriptNextNumber();
            size.z = ScriptNextNumber() / 2.0f;
            offset.x = 0.0f;
            offset.y = 0.0f;
            offset.z = size.z;
        } else {
            size.x = 125.0f;
            size.y = 150.0f;
            size.z = 75.0f;
            size.x *= self->mSize;
            size.y *= self->mSize;
            size.z *= self->mSize;
            offset.x = 0.0f;
            offset.y = 0.0f;
            offset.z = size.z;
        }
        TargetInit(target, 0x2105011, 0, 6, &size, &offset);
        matrix = *at;
        MatrixSetPlace(&place, &matrix);
        TargetSetMatrix(target, &matrix, gCurrentMap);
    } else {
        offset.x = 0.0f;
        offset.y = 0.0f;
        offset.z = 30.0f;
        size.x = 25.0f;
        size.y = 51.0f;
        size.z = 112.0f;
        TargetInit(target, 0x2105011, 0, 7, &size, &lbl_7F493220);
        target->mOffset = offset;
        matrix = *at;
        MatrixSetPlace(&place, &matrix);
        TargetSetMatrix(target, &matrix, gCurrentMap);
    }
    TargetSetFunc(target, C4Hit, self);
    TargetAdd(target);
}

static s32 C4Init(C4* self, s32 side, Matrix* at, void* wall, u32 kind) {
    Body* body;
    Vec4 place;
    s32 places[2];

    self->mMatrix = *at;
    self->mSide = side;
    self->mKind = kind;
    self->mFlags = 1;
    self->mScript = 0;
    self->mName = kWeaponC4;
    self->mModel = kModelC4;
    self->mSize = 1.0f;
    if (kind != kC4OnBody && kind != kC4OnThing) {
        s32 grounds;
        s32 maps;
        Object* object;

        fn_7F04272C(&self->mBody, kModelC4, 0x132);
        if (self->mBody.mObject == NULL) {
            return -1;
        }
        self->mBody.mObject->mMatrix = *at;
        fn_7F042B20(&self->mBody, &self->mLighting);
        PlacesBeside(&at->mRow[3], 0, 150, places);
        grounds = MapBit(PlaceMap(places[0]));
        grounds |= MapBit(PlaceMap(places[1]));
        maps = GroundsMaps(grounds);
        object = self->mBody.mObject;
        ObjectUseTextures(object, maps);
        LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
        self->mMap = gCurrentMap;
        self->mDoll = -1;
        if (WallIsMoving(wall)) {
            self->mHolder = ((ControlWall*)wall)->mMoving;
            RiderAdd(((ControlWall*)wall)->mMoving, &self->mRider, C4Ride, self, 0);
        } else {
            self->mHolder = NULL;
        }
        body = &self->mBody;
        self->mOffset = sOffset;
    } else {
        self->mHolder = wall;
        body = ((C4Holder*)wall)->mBody;
        MatrixGetPlace(at, &place);
        self->mDoll = fn_7F2F7418(kModelC4, &sTurn, body, 0, &sBodyOffset, 4);
        self->mMatrix = body->mObject->mParts[0].mMatrix;
        self->mOffset = sBodyOffset;
    }
    C4InitTarget(self, at, 0);
    self->mLoose.mKind = kWeaponC4;
    self->mLoose.mPosition = &body->mObject->mMatrix.mRow[3];
    LooseThingAdd(&self->mLoose);
    C4ListAdd(self);
    self->mTime = -1;
    self->mBlast = 0;
    self->mNextBlast = NULL;
    switch (fn_7F022504()) {
    case 5:
    case 13:
    case 38:
    case 39:
        ObjectSetKind(body->mObject, 3);
        break;
    }
    return 0;
}

void* NewC4(Matrix* at, s32 side, void* wall, s32 kind) {
    C4* self = ActorNew(8, 0x2000, sizeof(C4), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)C4Update, (ActorFunc)C4End);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (C4Init(self, side, at, wall, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (gState->x168_ < 30000) {
            gState->x168_++;
        }
        fn_7F2568E4(kWeaponC4);
    }
    return self;
}
