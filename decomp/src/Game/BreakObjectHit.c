#include "Game/BreakObject.h"

#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/KetchupSpread.h"
#include "Game/PutTools.h"
#include "Game/Shreds.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* What happens to things that are hit, and how whole ones move. */

static void BreakThingsPush(BreakObject* self, f32 unused);

s32 BreakThingFollows(BreakObject* self, BreakThing* thing) {
    PSVEC4Subtract(thing->mFollows, &thing->mPlace, &thing->mStep);
    PSVEC4Scale(&thing->mStep, &thing->mStep, 0.01f);
    thing->mPlace = *thing->mFollows;
    return 1;
}

s32 BreakThingRests(BreakObject* self, BreakThing* thing) {
    return 0;
}

void BreakThingsMove(BreakObject* self) {
    s32 count;
    s32 any = 0;
    BreakThing* thing;

    if (self->mFlags & kBreakThingsMeet) {
        BreakThingsPush(self, 6400.0f);
    }
    count = self->mCount;
    thing = self->mThings;
    while (--count >= 0) {
        if (thing->mMove != NULL && thing->mMove != BreakThingRests) {
            any |= thing->mMove(self, thing);
        }
        thing++;
    }
    if (any == 0) {
        self->mCount |= kBreakAllRest;
    }
}

void BreakThingHit(Target* attack, Target* target, void* data) {
    BreakThing* thing = data;
    BreakObject* self = thing->mOwner;
    BreakPiece* piece;
    s32 count;
    ModelPart* modelPart;
    ObjectPart* part;
    s32 flags;
    Model* model;
    Vec4* push;
    Vec4 step;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (!(self->mFlags & kBreakBulletsOnly) && (attack->mKind & 0x323000203E0LL)) {
        push = fn_7F33C2D4(&target->mPosition, attack);
        if (push == NULL) {
            return;
        }
        fn_7F33C404(&target->mPosition, attack);
    } else if (attack->mKind & 0x20BE0) {
        push = fn_7F33C2D4(&target->mPosition, attack);
        if (push == NULL) {
            return;
        }
    } else if (attack->mKind & 0x800000004801ELL) {
        push = &attack->mDamage->x00_;
    } else {
        return;
    }
    PSVEC4Scale(push, &step, 0.05f);
    model = thing->mOwner->mBrokenModel;
    flags = (thing->mObject->mFlags & 3) | kObjectPosed;
    if ((thing->mPieces = GV_AllocMemory(model->mSkeleton * sizeof(BreakPiece))) == NULL) {
        return;
    }
    if (BreakThingSetModel(thing, model, flags, BreakThingBroken) >= 0) {
        self->mCount &= ~kBreakAllRest;
        TargetEnd(&thing->mTarget);
        if (self->mFlags & kBreakSounds) {
            SoundPlayAt(self->mBreakSound + (Random() & 3), &thing->mPlace, 1);
        } else {
            SoundPlayAt(self->mBreakSound, &thing->mPlace, 1);
        }
        if (self->mSpot.mValue & 0x10000001) {
            NoiseMake(6, &thing->mPlace, self->mMap);
            self->mSpot.mPosition = thing->mPlace;
            self->mSpot.mValue = 4;
        }
        thing->mPieceCount = model->mSkeleton;
        piece = thing->mPieces;
        modelPart = model->mLevel->mParts;
        part = thing->mObject->mParts;
        count = thing->mPieceCount;
        while (--count >= 0) {
            piece->mPart = part;
            if (self->mFlags & kBreakBurst) {
                piece->mPlace.x = modelPart->x20_.x + (thing->mPlace.x + model->mCenter.x);
                piece->mPlace.y = modelPart->x20_.y + (thing->mPlace.y + model->mCenter.y);
                piece->mPlace.z = modelPart->x20_.z + (thing->mPlace.z + model->mCenter.z);
                piece->mStep.x = 80.0f * RandomBothWays();
                piece->mStep.y = 80.0f * Random01() + self->mPushUp;
                piece->mStep.z = 80.0f * RandomBothWays();
            } else {
                piece->mPlace.x = modelPart->x20_.x + (thing->mPlace.x + model->mCenter.x);
                piece->mPlace.y = modelPart->x20_.y + (thing->mPlace.y + model->mCenter.y);
                piece->mPlace.z = modelPart->x20_.z + (thing->mPlace.z + model->mCenter.z);
                piece->mStep.x = -(modelPart->mMax.x + modelPart->mMin.x) * RandomBothWays();
                piece->mStep.y = (modelPart->mMax.y + modelPart->mMin.y) * Random01() + self->mPushUp;
                piece->mStep.z = -(modelPart->mMax.z + modelPart->mMin.z) * RandomBothWays();
            }
            PSVEC4Scale(&piece->mStep, &piece->mStep, self->mPush);
            PSVEC4Add(&piece->mStep, &step, &piece->mStep);
            piece->mStep.y = AbsF(piece->mStep.y);
            piece->mTurn.x = (Random() & 0x3F) - 0x20;
            piece->mTurn.z = (Random() & 0x3F) - 0x20;
            piece->mTurn.y = (Random() & 0x3F) - 0x20;
            piece->mState = kBreakFlies;
            piece->mIsLoud = 1;
            piece++;
            modelPart++;
            part++;
        }
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        gCurrentMap = self->mMap;
        self->mTime = 1200;
        if (self->mSpill == 2) {
            NewShreds(&thing->mObject->mMatrix);
        } else if (self->mSpill == 3) {
            NewKetchupSpread(self->mBoxes, &thing->mPlace, push, 0x70000A3A, 0.5f * (thing - self->mThings) + 2.0f);
        } else if (self->mSpill == 4) {
            NewKetchupSpread(self->mBoxes, &thing->mPlace, push, 0x70000810, 0.5f * (thing - self->mThings) + 1.0f);
        } else if (self->mSpill == 5) {
            fn_7F1EDD18(&thing->mPlace, &step, 3);
        } else if (self->mSpill == 6) {
            fn_7F1EDD18(&thing->mPlace, &step, 4);
        } else if (self->mSpill >= 0) {
            fn_7F1EDD18(&thing->mPlace, &step, self->mSpill);
        }
        if (self->mInstances[0] != NULL) {
            BreakBitsStart(self, 32, &thing->mPlace, &lbl_7F493220, 0.5f * self->mSize.x * self->mPush, 20.0f);
        }
    } else {
        GV_FreeMemory(thing->mPieces);
    }
}

/* Things that touch give each other what they have of speed towards the other one. */
static void BreakThingsPush(BreakObject* self, f32 unused) {
    s32 i, k;
    BreakThing* a;
    BreakThing* b;
    Vec4 way;
    f32 x, y, z, square, reach;

    i = self->mCount;
    a = self->mThings;
    while (--i >= 0) {
        if (a->mMove != NULL) {
            k = i;
            b = a + 1;
            while (--k >= 0) {
                if (b->mMove != NULL) {
                    VecBetween(&way, &a->mPlace, &b->mPlace);
                    x = way.x * way.x;
                    y = way.y * way.y;
                    z = way.z * way.z;
                    square = x + y + z;
                    reach = a->mTarget.mSize.x + b->mTarget.mSize.x;
                    if (square <= reach * reach) {
                        if (b->mMove == BreakThingRests) {
                            b->mMove = BreakThingFalls;
                        }
                        if (a->mMove == BreakThingRests) {
                            a->mMove = BreakThingFalls;
                        }
                        PSVEC4Scale(&way, &way, (way.x * (a->mStep.x - b->mStep.x) + way.y * (a->mStep.y - b->mStep.y)
                                                 + way.z * (a->mStep.z - b->mStep.z)) / square);
                        PSVEC4Add(&b->mStep, &way, &b->mStep);
                        PSVEC4Subtract(&a->mStep, &way, &a->mStep);
                    }
                }
                b++;
            }
        }
        a++;
    }
}

