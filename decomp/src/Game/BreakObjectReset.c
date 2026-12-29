#include "Game/BreakObject.h"

#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Game/Body.h"
#include "Game/BoxGround.h"
#include "Game/Control.h"
#include "Game/KetchupSpread.h"
#include "Game/LightsScaled.h"
#include "Game/PutTools.h"

/* Messages to a BreakObject, one of them breaks everything: the state in which a stage is entered again. */

static Vec4 sBitSize = {5.0f, 5.0f, 5.0f, 0.0f};

/* Puts a part on the ground near its thing. 0: there is no ground. */
static s32 BreakPartDrop(BreakObject* self, BreakThing* thing, s32 number) {
    ObjectPart* part = &thing->mObject->mParts[number];
    f32 spread = number & 1 ? 400.0f : 1200.0f;
    Vec4 at;
    Vec4 step;                      /* its w is never set */
    Vec4 size = {100.0f, 80.0f, 100.0f, 0.0f};
    Vec4 middle;
    s32 pitches = self->mFlags & kBreakLieFlat ? 0 : 0xFFF;
#ifndef __MWERKS__
    s32 yaw;
#endif

#ifdef __MWERKS__
    MatrixTurnXY(&part->mMatrix, &kIdentity, Random() & pitches, Random() & 0xFFF);     /* it makes the yaw first */
#else
    yaw = Random() & 0xFFF;                         /* the game's compiler would extend the local's sign once more */
    MatrixTurnXY(&part->mMatrix, &kIdentity, Random() & pitches, yaw);
#endif
    if (self->mFlags & kBreakRealSize) {
        PartBounds(&thing->mObject->mParts[number], &size, &middle, thing->mObject->mModel);
        PSVEC4Add(&thing->mPlace, &middle, &at);
    } else {
        at = thing->mPlace;
    }
    at.x += spread * RandomBothWays();
    at.z += spread * RandomBothWays();
    step.z = step.x = 0.0f;
    step.y = -2000.0f;
    if ((fn_7F32A51C(self->mBoxes, &at, &step, &lbl_7F48A658, &size) & 1) && fn_7F33B008(self->mBoxes, &at, NULL, 3000.0f, 0.0f) == 0) {
        if (self->mFlags & kBreakRealSize) {
            PSVEC4Subtract(&at, &middle, &at);
        }
        MatrixMove(&part->mMatrix, (Vec*)&at);
        return 1;
    }
    return 0;
}

void BreakAll(BreakObject* self) {
    Model* model = self->mBrokenModel;
    s32 count, i;
    BreakThing* thing;

    self->mCount &= ~kBreakAllRest;
    self->mNextBit &= ~kBreakAllRest;
    count = self->mCount;
    thing = self->mThings;
    while (--count >= 0) {
        BreakThingFree(thing);
        if (self->mCount <= 8 || !(count & 1)) {
            if (BreakThingSetModel(thing, model, kObjectPosed | 2, NULL) >= 0) {
                thing->mPieceCount = 0;
                i = model->mSkeleton;
                while (--i >= 0) {
                    if (BreakPartDrop(self, thing, i) == 0) {
                        thing->mObject->mParts[i].mFlags |= 0x3000;
                    }
                }
                if (self->mSpill == 3) {
                    NewKetchupSpread(self->mBoxes, &thing->mPlace, NULL, 0x70000A3A, 0.5f * (thing - self->mThings) + 2.0f);
                } else if (self->mSpill == 4) {
                    NewKetchupSpread(self->mBoxes, &thing->mPlace, NULL, 0x70000810, 0.5f * (thing - self->mThings) + 1.0f);
                }
                if (self->mInstances[0] != NULL) {
                    i = kBreakBits;
                    while (--i >= 0) {
                        Instance* bit = self->mBits[self->mNextBit].mInstance;

                        if (fn_7F33B0D0(&bit->mMatrix, &thing->mPlace, self->mFlags & kBreakLieFlat ? 0 : 0xFFF, 0xFFF, 800.0f, self->mBoxes,
                                        &sBitSize) != 0) {
                            bit->mAlpha = 0x80;
                            if (++self->mNextBit >= kBreakBits) {
                                self->mNextBit = 0;
                            }
                        }
                    }
                }
            }
            fn_7F33BF50(&thing->mPlace, &self->mLighting, 0.9f, self->mMap);
            LightsAt(&thing->mPlace, &self->mLighting, &self->mThings->mObject->mLights);
        }
        thing++;
    }
    self->mCount |= kBreakAllRest;
    self->mNextBit |= kBreakAllRest;
}

static void BreakFollowFeet(BreakObject* self, Body* body);

void BreakObjectMessages(BreakObject* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; message++, count--) {
        switch (message->mWords[0]) {
        case 0:
            self->mCount &= ~kBreakAllRest;
            if (self->mSpares != 0) {
                BreakFollowFeet(self, message->mWords[1] != 0 ? (Body*)message->mWords[1] : SnakeActorPtr);
            }
            break;
        case 2:
            break;
        case 3:                     /* others ask for a thing or the count: where to is the second word */
            *(BreakThing**)message->mWords[1] = &self->mThings[message->mWords[2]];
            break;
        case 4:
            *(s32**)message->mWords[1] = &self->mCount;
            break;
        case 1:
            BreakAll(self);
            break;
        }
    }
}

/* Two things that can't be seen go where a figure's feet are and push the others away. */
static void BreakFollowFeet(BreakObject* self, Body* body) {
    self->mSpares--;
    self->mSpareThings->mFollows = &body->mObject->mParts[16].mMatrix.mRow[3];
    self->mSpareThings->mTarget.mSize.x = 200.0f;
    self->mSpareThings->mMove = BreakThingFollows;
    self->mSpareThings++;
    self->mSpareThings->mFollows = &body->mObject->mParts[20].mMatrix.mRow[3];
    self->mSpareThings->mTarget.mSize.x = 200.0f;
    self->mSpareThings->mMove = BreakThingFollows;
    self->mSpareThings++;
    self->mCount += 2;
}
