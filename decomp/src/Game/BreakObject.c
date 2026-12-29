#include "Game/BreakObject.h"

#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Game/BoxGround.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* How the pieces and the bits of broken things fly, bounce and come to rest, and whole things that fall. */

#define PI 3.1415927f
#define TURN(turn) (angle = PI * ((turn) & 0xFFF) / 2048.0f, angle > PI ? angle - 2.0f * PI : angle)

static Vec4 sPieceBounce = {1.0f + 0.28f, 1.0f + 0.28f, 1.0f + 0.28f, 0.0f};
static Vec4 sBitBounce = {1.0f + 0.58f, 1.0f + 0.58f, 1.0f + 0.58f, 0.0f};
static Vec4 sBitSize = {4.0f, 4.0f, 4.0f, 0.0f};
static Vec4 sPieceSize = {10.0f, 10.0f, 10.0f, 0.0f};

s32 gBreakSoundWait;
s32 gBreakObjects;

static void ShortsToVec(Vec4* to, const s16* from);
static void AnglesScale(Angles* to, const Angles* from, s32 scale);
static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by);
static void AnglesAdd(Angles* to, const Angles* a, const Angles* b);

static void BreakBaseFree(BreakObject* self, BreakBase* base) {
    if (base != NULL) {
        if (base->mBox != NULL) {
            fn_7F32A140(base->mBox);
        }
        if (base->mObject != NULL) {
            if (!(self->mFlags & kBreakNoObject)) {
                ObjectHide(base->mObject);
            }
            ObjectFree(base->mObject);
        }
        TargetEnd(&base->mTarget);
        GV_FreeMemory(base);
    }
}

void BreakThingFree(BreakThing* thing) {
    if (thing->mPieceCount > 0) {
        GV_FreeMemory(thing->mPieces);
    } else {
        TargetEnd(&thing->mTarget);
    }
    if (thing->mObject != NULL) {
        ObjectHide(thing->mObject);
        ObjectFree(thing->mObject);
        thing->mObject = NULL;
    }
    thing->mPieceCount = 0;
}

static void BreakThingsFree(BreakObject* self, BreakThing* things, s32 count, s32 spares) {
    BreakThing* thing;

    if (things != NULL) {
        count = (count & ~kBreakAllRest) - spares;
        thing = things;
        while (--count >= 0) {
            BreakThingFree(thing);
            thing++;
        }
        GV_FreeMemory(things);
    }
}

void BreakObjectEnd(BreakObject* self) {
    BreakBaseFree(self, self->mBase);
    BreakThingsFree(self, self->mThings, self->mCount, self->mSpares);
    gBreakObjects = 0;
    gBreakSoundWait = 0;
    if (self->mSpot.mValue & 0x30000000) {
        CommonSpotRemove(&self->mSpot);
    }
    if (self->mInstances[0] != NULL) {
        InstancesHide(self->mInstances[0]);
        InstancesFree(self->mInstances[0]);
    }
    if (self->mInstances[1] != NULL) {
        InstancesHide(self->mInstances[1]);
        InstancesFree(self->mInstances[1]);
    }
}

static void BreakSoundWait(void);

void BreakObjectUpdate(BreakObject* self) {
    BreakSoundWait();
    BreakObjectMessages(self);
    if (self->mTime > 0) {
        self->mTime--;
        if (!(self->mCount & kBreakAllRest)) {
            BreakThingsMove(self);
        }
        if (!(self->mNextBit & kBreakAllRest)) {
            BreakBitsMove(self, self->mBits, kBreakBits);
        }
    }
}

static s32 BreakObjectInit(BreakObject* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    if (BreakObjectInitBoxes(self, map) < 0) {
        return -1;
    }
    if (BreakObjectInitThings(self, map) < 0) {
        return -1;
    }
    BreakObjectInitSpot(self);
    BreakObjectInitBroken(self);
    gBreakObjects++;
    return 0;
}

void* NewBreakObject(s32 name, s32 map) {
    BreakObject* self = ActorNew(6, 0x2000, sizeof(BreakObject), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BreakObjectUpdate, (ActorFunc)BreakObjectEnd);
        if (BreakObjectInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void BreakSoundWait(void) {
    if (gBreakSoundWait != 0) {
        gBreakSoundWait--;
    }
}

f32 PartBounds(ObjectPart* part, Vec4* size, Vec4* middle, Model* model) {
    s32 j;
    ModelMesh* mesh;
    s32 i, k;
    ModelStrip* strip;
    Vec4 at;
    Vec4 low;
    Vec4 high;
    s16 position[3];

    mesh = part->mModel->mMeshes;
    low.x = low.y = low.z = 60000.0f;
    high.x = high.y = high.z = -60000.0f;
    for (i = 0; i < part->mModel->mMeshCount; i++, mesh++) {
        for (j = 0; j < mesh->mStripCount; j++) {
            strip = &mesh->mStrips[j];
            for (k = 0; k < strip->mPointCount; k++) {
                s16* from = &((s16*)model->mPositions)[strip->x0_[k] * 3];

                position[0] = from[0];
                position[1] = from[1];
                position[2] = from[2];
                ShortsToVec(&at, position);
                at.w = 0.0f;
                MatrixApply(&part->mMatrix, &at, &at);
                BoxExtend(&low, &high, &at);
            }
        }
    }
    PSVEC4Subtract(&high, &low, size);
    PSVEC4Scale(size, size, 0.5f);
    PSVEC4Add(&high, &low, middle);
    PSVEC4Scale(middle, middle, 0.5f);
    return -low.y;
}

static void ShortsToVec(Vec4* to, const s16* from) {
    to->x = from[0];
    to->y = from[1];
    to->z = from[2];
}

/* Turns an angle to the next multiple of step (plus offset, which is less than that). 0: it is there. */
static s32 AngleSettle(s16* angle, s16* turn, s32 step, s32 offset) {
    s32 now, way, next, goal, n;

    goal = 0;
    now = *angle;
    *angle = now & 0xFFF;
    now = *angle;
    while (now > goal + step / 2) {
        goal += step;
    }
    goal |= offset;
    way = goal - now;
    n = 3;
    while (way / 2 != 0 && --n >= 0) {
        way /= 2;
    }
    next = *angle + (*turn = way);
    now = *angle;
    if ((next >= goal && now <= goal) || (next <= goal && now >= goal)) {
        *angle = goal;
        *turn = 0;
        return 0;
    }
    *angle = next;
    return 1;
}

void BreakBitsStart(BreakObject* self, s32 count, Vec4* at, Vec4* push, f32 spread, f32 up) {
    self->mNextBit &= ~kBreakAllRest;
    while (--count >= 0) {
        BreakBit* bit = &self->mBits[self->mNextBit];
        Vec4 step;                  /* its w is never set */

        step.x = spread * RandomBothWays();
        step.y = spread * Random01() + up;
        step.z = spread * RandomBothWays();
        bit->mState = kBreakFlies;
        bit->mPitch = Random() & 0xFFF;
        bit->mYaw = Random() & 0xFFF;
        PSVEC4Add(at, &step, &bit->mPlace);
        PSVEC4Add(push, &step, &bit->mStep);
        MatrixTurnXY(&bit->mInstance->mMatrix, &kIdentity, bit->mPitch, bit->mYaw);
        MatrixMove(&bit->mInstance->mMatrix, (Vec*)&bit->mPlace);
        bit->mInstance->mAlpha = 0x80;
        if (++self->mNextBit >= kBreakBits) {
            self->mNextBit = 0;
        }
    }
}

static void BreakBitSettle(BreakObject* self, BreakBit* bit) {
    if (AngleSettle(&bit->mPitch, &bit->mPitchTurn, 0x800, 0) == 0) {
        bit->mPlace.y += 2.0f * Random01();
        bit->mState = kBreakRests;
    }
    bit->mYaw += bit->mYawTurn = bit->mYawTurn * 15 / 16;
    bit->mStep.y = -6.0f;
    MatrixTurnXY(&bit->mInstance->mMatrix, &kIdentity, bit->mPitch, bit->mYaw);
    if (fn_7F32A51C(self->mBoxes, &bit->mPlace, &bit->mStep, &lbl_7F48A658, &sBitSize) == 0) {
        PSVEC4Add(&bit->mPlace, &bit->mStep, &bit->mPlace);
        bit->mState = kBreakSettles;
    }
    MatrixMove(&bit->mInstance->mMatrix, (Vec*)&bit->mPlace);
}

static void BreakBitFly(BreakObject* self, BreakBit* bit) {
    MatrixTurnXY(&bit->mInstance->mMatrix, &kIdentity, bit->mPitch += bit->mPitchTurn, bit->mYaw += bit->mYawTurn);
    bit->mStep.y -= 3.0f;
    switch (fn_7F32A51C(self->mBoxes, &bit->mPlace, &bit->mStep, &sBitBounce, &sBitSize)) {
    case 1:
    case 3:
        PSVEC4Scale(&bit->mStep, &bit->mStep, 0.6f);
        if (bit->mStep.y < 12.0f && (s32)bit->mStep.x == 0 && (s32)bit->mStep.z == 0) {
            bit->mState = self->mFlags & kBreakLieFlat ? kBreakSettles : kBreakRests;
        } else if (bit->mStep.y < 40.0f) {
            bit->mPitchTurn = (Random() & 0x40) - 0x20;
        } else {
            bit->mPitchTurn = -bit->mPitchTurn * 15 / 16;
        }
        break;
    case 2:
        break;
    case 0:
        PSVEC4Add(&bit->mPlace, &bit->mStep, &bit->mPlace);
        break;
    }
    MatrixMove(&bit->mInstance->mMatrix, (Vec*)&bit->mPlace);
}

void BreakBitsMove(BreakObject* self, BreakBit* bits, s32 count) {
    s32 any = 0;

    while (--count >= 0) {
        switch (bits->mState) {
        case kBreakFlies:
            BreakBitFly(self, bits);
            break;
        case kBreakSettles:
            BreakBitSettle(self, bits);
            break;
        }
        any |= bits->mState;
        bits++;
    }
    if (any == 0) {
        self->mNextBit |= kBreakAllRest;
    }
}

static void BreakPieceFly(BreakObject* self, BreakPiece* piece) {
    Vec4 size;
    Vec4 middle;
    Vec4 at;                        /* without kBreakRealSize it is never set */
    Vec4* half;

    if (self->mFlags & kBreakLieFlat) {
        if (self->mFlags & kBreakLieFlatX) {
            AngleSettle(&piece->mAngles.x, &piece->mTurn.x, 0x400, 0x400);
            AngleSettle(&piece->mAngles.z, &piece->mTurn.z, 0x1000, 0);
        }
        if (self->mFlags & kBreakLieFlatZ) {
            AngleSettle(&piece->mAngles.x, &piece->mTurn.x, 0x1000, 0);
            AngleSettle(&piece->mAngles.z, &piece->mTurn.z, 0x400, 0x400);
        }
    } else {
        AnglesAdd(&piece->mAngles, &piece->mAngles, &piece->mTurn);
    }
    MatrixTurn(&piece->mPart->mMatrix, &kIdentity, &piece->mAngles);
    piece->mStep.y -= 3.0f;
    if (self->mFlags & kBreakRealSize) {
        half = &size;
        PartBounds(piece->mPart, half, &middle, self->mBrokenModel);
        PSVEC4Add(&piece->mPlace, &middle, &at);
    } else {
        half = &sPieceSize;
    }
    switch (fn_7F32A51C(self->mBoxes, &at, &piece->mStep, &sPieceBounce, half)) {
    case 1:
    case 3:
        PSVEC4Scale(&piece->mStep, &piece->mStep, 0.6f);
        if (piece->mStep.y > 20.0f) {
            piece->mTurn.x = (Random() & 0x3F) - 0x20;
            piece->mTurn.z = (Random() & 0x3F) - 0x20;
        } else if (piece->mStep.y > 6.0f) {
            if (piece->mIsLoud != 0 && gBreakSoundWait == 0) {
                piece->mIsLoud = 0;
                gBreakSoundWait = gBreakObjects * 8;
                if (self->mFlags & kBreakFallSounds) {
                    SoundPlayAt(self->mFallSound + (Random() & 3), &piece->mPlace, 0);
                } else {
                    SoundPlayAt(self->mFallSound, &piece->mPlace, 0);
                }
            }
            AnglesScale(&piece->mTurn, &piece->mTurn, 0xF0);
        } else if ((s32)piece->mStep.x == 0 && (s32)piece->mStep.z == 0) {
            piece->mState = self->mFlags & kBreakLieFlat ? kBreakSettles : kBreakRests;
        }
        if (fn_7F33B008(self->mBoxes, &at, &piece->mStep, 1000.0f, 25.0f) != 0) {
            piece->mStep.y = 20.0f;
            piece->mTurn.x = (Random() & 0x3F) - 0x20;
            piece->mTurn.z = (Random() & 0x3F) - 0x20;
            piece->mState = kBreakFlies;
        }
        break;
    case 2:
        piece->mTurn.x = piece->mTurn.y = piece->mTurn.z = 0;
        PSVEC4Add(&piece->mPlace, &piece->mStep, &piece->mPlace);
        break;
    case 0:
        PSVEC4Add(&piece->mPlace, &piece->mStep, &piece->mPlace);
        break;
    }
    MatrixMove(&piece->mPart->mMatrix, (Vec*)&piece->mPlace);
}

static void AnglesScale(Angles* to, const Angles* from, s32 scale) {
    to->x = from->x * scale / 256;
    to->y = from->y * scale / 256;
    to->z = from->z * scale / 256;
}

static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by) {
    f32 angle;

    MatrixTurnZ(from, to, TURN(by->z));
    MatrixTurnX(to, to, TURN(by->x));
    MatrixTurnY(to, to, TURN(by->y));
}

static void AnglesAdd(Angles* to, const Angles* a, const Angles* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
}

static void BreakPieceSettle(BreakObject* self, BreakPiece* piece) {
    Vec4 size;
    Vec4 middle;
    Vec4 at;                        /* without kBreakRealSize it is never set */
    Vec4* half;

    if ((self->mFlags & kBreakLieFlatX) && AngleSettle(&piece->mAngles.z, &piece->mTurn.z, 0x1000, 0) == 0
        && AngleSettle(&piece->mAngles.x, &piece->mTurn.x, 0x400, 0x400) == 0) {
        piece->mPlace.y += 2.0f * Random01();
        piece->mState = kBreakRests;
    }
    if ((self->mFlags & kBreakLieFlatZ) && AngleSettle(&piece->mAngles.x, &piece->mTurn.x, 0x1000, 0) == 0
        && AngleSettle(&piece->mAngles.z, &piece->mTurn.z, 0x400, 0x400) == 0) {
        piece->mPlace.y += 2.0f * Random01();
        piece->mState = kBreakRests;
    }
    piece->mAngles.y += piece->mTurn.y = piece->mTurn.y * 15 / 16;
    piece->mStep.y = -6.0f;
    MatrixTurn(&piece->mPart->mMatrix, &kIdentity, &piece->mAngles);
    if (self->mFlags & kBreakRealSize) {
        half = &size;
        PartBounds(piece->mPart, half, &middle, self->mBrokenModel);
        PSVEC4Add(&piece->mPlace, &middle, &at);
    } else {
        half = &sPieceSize;
    }
    if (fn_7F32A51C(self->mBoxes, &at, &piece->mStep, &lbl_7F48A658, half) != 0) {
        PSVEC4Subtract(&at, &middle, &piece->mPlace);
        piece->mPlace.y += 1.0f;
    } else {
        PSVEC4Add(&piece->mPlace, &piece->mStep, &piece->mPlace);
        piece->mState = kBreakSettles;
    }
    MatrixMove(&piece->mPart->mMatrix, (Vec*)&piece->mPlace);
}

s32 BreakThingBroken(BreakObject* self, BreakThing* thing) {
    s32 count;
    BreakPiece* piece = thing->mPieces;
    s32 any = 0;

    LightsAt(&thing->mObject->mMatrix.mRow[3], &self->mLighting, &thing->mObject->mLights);
    count = thing->mPieceCount;
    while (--count >= 0) {
        if (piece->mState == kBreakFlies) {
            BreakPieceFly(self, piece);
        } else if (piece->mState == kBreakSettles) {
            BreakPieceSettle(self, piece);
        }
        any += piece->mState;
        piece++;
    }
    if (any != 0) {
        ObjectMakeBox(thing->mObject);
    }
    if (any == 0) {
        thing->mMove = NULL;
        if (thing->mPieceCount > 0) {
            GV_FreeMemory(thing->mPieces);
        }
        thing->mPieces = NULL;
        thing->mPieceCount = 0;
    }
    return 1;
}

s32 BreakThingFalls(BreakObject* self, BreakThing* thing) {
    Vec4 size;
    Vec4 middle;
    Vec4 at;                        /* these two are only set with kBreakRealSize */
    Vec4* half;

    LightsAt(&thing->mObject->mMatrix.mRow[3], &self->mLighting, &thing->mObject->mLights);
    if (thing->mObject == NULL || (self->mFlags & kBreakThingsStay)) {
        thing->mMove = BreakThingRests;
    } else {
        MatrixTurn(&thing->mObject->mMatrix, &kIdentity, &thing->mAngles);
        thing->mStep.y -= 3.0f;
        if (self->mFlags & kBreakRealSize) {
            half = &size;
            PartBounds(thing->mObject->mParts, half, &middle, self->mBrokenModel);
            PSVEC4Add(&thing->mPlace, &middle, &at);
        } else {
            half = &self->mSize;
        }
        switch (fn_7F32A51C(self->mBoxes, &thing->mPlace, &thing->mStep, &sPieceBounce, half)) {
        case 1:
        case 3:
            PSVEC4Scale(&thing->mStep, &thing->mStep, 0.6f);
            if (thing->mStep.y < 3.0f) {
                thing->mAngles.x = (s32)(thing->mPlace.x / thing->mTarget.mSize.x) & 0xFFF;
                if ((s32)thing->mStep.x == 0 && (s32)thing->mStep.z == 0) {
                    thing->mPlace.y += 1.0f;
                    thing->mMove = BreakThingRests;
                }
                thing->mStep.y = 0.0f;
            } else {
                thing->mTurn.x = -1.28f * thing->mTurn.x;
            }
        case 2:
            PSVEC4Subtract(&at, &middle, &thing->mPlace);
            break;
        case 0:
            AnglesScale(&thing->mTurn, &thing->mTurn, 0xF0);
            AnglesAdd(&thing->mAngles, &thing->mAngles, &thing->mTurn);
            PSVEC4Add(&thing->mPlace, &thing->mStep, &thing->mPlace);
            break;
        }
        MatrixMove(&thing->mObject->mMatrix, (Vec*)&thing->mPlace);
        TargetSetPlace(&thing->mTarget, &thing->mPlace, gCurrentMap);
    }
    return 1;
}
