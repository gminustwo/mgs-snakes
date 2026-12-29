#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Game/BoxGround.h"
#include "Game/BreakPotato.h"
#include "Game/LightsScaled.h"
#include "Game/MantisThing.h"

/* The box of potatoes as an actor, and what its potatoes do: they fall and bounce, burst, and lie still. */

static void PotatoBoxEnd(BreakPotato* self) {
    s32 i = self->mPotatoCount;
    Potato* potato = self->mPotatoes;

    while (--i >= 0) {
        if (potato->mPieceCount != 0) {
            GV_FreeMemory(potato->mPieces);
        } else {
            TargetEnd(&potato->mTarget);
        }
        if (potato->mObject != NULL) {
            ObjectHide(potato->mObject);
            ObjectFree(potato->mObject);
        }
        potato++;
    }
    if (self->mPotatoes != NULL) {
        GV_FreeMemory(self->mPotatoes);
    }
    if (self->mSpot.mValue & 0x30000000) {
        CommonSpotRemove(&self->mSpot);
    }
    i = kPotatoFlaps;
    while (--i >= 0) {
        PrimDelete(self->mBox.mHoles[i]);
    }
    i = self->mBox.mObject->mPartCount;
    while (--i >= 0) {
        if (self->mParts[i] != NULL) {
            fn_7F32A140(self->mParts[i]);
        }
    }
    if (self->mBox.mObject != NULL) {
        ObjectHide(self->mBox.mObject);
        ObjectFree(self->mBox.mObject);
    }
    TargetEnd(&self->mBox.mTarget);
}

static void PotatoBoxUpdate(BreakPotato* self) {
    s32 i;
    Potato* potato;

    fn_7F3383AC(self);
    LightsAt(&self->mBox.mPlace, &self->mBox.mLighting, &self->mBox.mObject->mLights);
    if (self->mBox.mAct != NULL) {
        self->mBox.mAct(self);
    }
    if (self->mBox.mLife <= 0) {
        i = self->mFootCount;
        potato = self->mFeet;
        while (--i >= 0) {
            self->mMoving += potato->mAct(self, potato);
            potato++;
        }
        if (self->mMoving != 0) {
            PotatoesPushApart(self, 9216.0f);
            self->mMoving = 0;
            i = self->mPotatoCount;
            potato = self->mPotatoes;
            while (--i >= 0) {
                fn_7F33BF50(&potato->mPlace, &potato->mLighting, 1.0f, self->mMaps);
                LightsAt(&potato->mPlace, &potato->mLighting, &potato->mObject->mLights);
                if (potato->mAct != NULL && potato->mAct != PotatoRests) {
                    self->mMoving += potato->mAct(self, potato);
                }
                potato++;
            }
        }
    }
}

static s32 BreakPotatoInit(BreakPotato* self, s32 name, s32 maps) {
    self->mName = name;
    self->mMaps = maps;
    if (PotatoBoxInit(self, maps) != 0) {
        return -1;
    }
    if (PotatoesInit(self, maps) != 0) {
        return -1;
    }
    if (PotatoBoxInitWalls(self) != 0) {
        return -1;
    }
    if (PotatoBoxInitHoles(self) != 0) {
        return -1;
    }
    PotatoBoxInitSpot(self);
    PotatoBoxInitFallen(self);
    return 0;
}

void* NewBreakPotato(s32 name, s32 maps) {
    BreakPotato* self = ActorNew(6, 0x2000, sizeof(BreakPotato), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PotatoBoxUpdate, (ActorFunc)PotatoBoxEnd);
        if (BreakPotatoInit(self, name, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

s32 PotatoPieceFalls(BreakPotato* self, PotatoPiece* piece) {
    piece->mPitch += piece->mPitchSpeed;
    piece->mYaw += piece->mYawSpeed;
    piece->mSpeed.y -= 6.0f;
    MatrixTurnXY(piece->mMatrix, &kIdentity, piece->mPitch, piece->mYaw);
    switch (fn_7F32A51C(self->mWalls, &piece->mPlace, &piece->mSpeed, &gPotatoBounce, &gPotatoPieceSizes[self->mKind])) {
    case 1:
    case 3:
        PSVEC4Scale(&piece->mSpeed, &piece->mSpeed, 0.8f);
        if (piece->mSpeed.y < 6.0f && (s32)piece->mSpeed.x == 0 && (s32)piece->mSpeed.z == 0) {
            piece->mAct = NULL;
        }
        piece->mPitchSpeed = -1.48f * (piece->mPitchSpeed * 15 / 16);
        piece->mYawSpeed = piece->mYawSpeed * 15 / 16;
        break;
    case 2:
        break;
    case 0:
        PSVEC4Add(&piece->mPlace, &piece->mSpeed, &piece->mPlace);
        break;
    }
    MatrixMove(piece->mMatrix, (Vec*)&piece->mPlace);
    return 1;
}

s32 PotatoFollows(BreakPotato* self, Potato* potato) {
    PSVEC4Subtract(&potato->mPlace, potato->mFollows, &potato->mSpeed);
    PSVEC4Scale(&potato->mSpeed, &potato->mSpeed, 0.001f);
    potato->mPlace = *potato->mFollows;
    return PotatoPushOthers(self, potato, 200.0f);
}

s32 PotatoRests(BreakPotato* self, Potato* potato) {
    return 0;
}

s32 PotatoBurst(BreakPotato* self, Potato* potato) {
    s32 i;
    PotatoPiece* piece;
    s32 isMoving = 0;

    piece = potato->mPieces;
    i = potato->mPieceCount;
    while (--i >= 0) {
        if (piece->mAct != NULL) {
            isMoving |= piece->mAct(self, piece);
        }
        piece++;
    }
    if (!isMoving) {
        potato->mAct = NULL;
        potato->mPieceCount = 0;
        GV_FreeMemory(potato->mPieces);
        return 0;
    }
    return 1;
}

s32 PotatoFalls(BreakPotato* self, Potato* potato) {
    s32 isOnBox = 0;

    MatrixTurnXY(&potato->mObject->mMatrix, &kIdentity, potato->mPitch, potato->mYaw);
    potato->mSpeed.y -= 6.0f;
    switch (fn_7F32A51C(self->mWalls, &potato->mPlace, &potato->mSpeed, &gPotatoBounce, &gPotatoSizes[self->mKind])) {
    case 1:
    case 3:
        if (lbl_805814F0 == self->mParts[0] || lbl_805814F0 == self->mParts[1] || lbl_805814F0 == self->mParts[2] ||
            lbl_805814F0 == self->mParts[3] || lbl_805814F0 == self->mParts[4]) {
            Vec4 push;

            potato->mSpeed.y += 10.0f;
            PSVEC4Scale(&self->mBox.mObject->mMatrix.mRow[1], &push, 5.0f * Random01() + 10.0f);
            PSVEC4Add(&potato->mSpeed, &push, &potato->mSpeed);
            isOnBox = 1;
        }
        PSVEC4Scale(&potato->mSpeed, &potato->mSpeed, 0.85f);
        if (potato->mSpeed.y > 10.0f && !isOnBox) {
            SoundPlaySpaced(0x21F, &potato->mPlace, 1, 10);
        }
        if (potato->mRestTime > 0 && potato->mSpeed.y < 12.0f) {
            potato->mSpeed.y = 0.0f;
        }
        if (potato->mSpeed.y < 6.0f) {
            potato->mRestTime = 3;
            potato->mPitchSpeed = 40.0f * potato->mSpeed.x;
            potato->mYawSpeed = 40.0f * potato->mSpeed.z;
            if ((s32)potato->mSpeed.x == 0 && (s32)potato->mSpeed.z == 0 &&
                !fn_7F33B008(self->mWalls, &potato->mPlace, &potato->mSpeed, 1000.0f, 25.0f)) {
                potato->mAct = PotatoRests;
            }
        } else {
            potato->mPitchSpeed = 0;
        }
        break;
    case 2:
        break;
    case 0:
        if (potato->mRestTime > 0) {
            potato->mRestTime--;
        }
        potato->mPitch += potato->mPitchSpeed = potato->mPitchSpeed * 15 / 16;
        potato->mYaw += potato->mYawSpeed = potato->mYawSpeed * 15 / 16;
        PSVEC4Add(&potato->mPlace, &potato->mSpeed, &potato->mPlace);
        break;
    }
    potato->mIsPushed = 0;
    MatrixMove(&potato->mObject->mMatrix, (Vec*)&potato->mPlace);
    TargetSetPlace(&potato->mTarget, &potato->mPlace, self->mMaps);
    return 1;
}
