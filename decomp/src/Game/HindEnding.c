#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/CloudBlast.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Fireball.h"
#include "Game/HindEnding.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* What the missile hits in the two endings of the fight against the Hind (Game/HindBossFly.c): it blows up, pieces fly about and fade, a
 * broken model stays, and map 4 takes the place of map 3. */

enum { kPieces = 17 };

typedef struct HindEnding {
    struct Actor* mNext;            /* 0x0000  an Actor's first fields */
    u8 mActor[0x1C];
    PlaceControl mWhole;            /* 0x0020 */
    Body mBody;                     /* 0x01B0 */
    Lighting mLight;                /* 0x01DC */
    u8 x25c_[4];
    PlaceControl mPieces[kPieces];  /* 0x0260 */
    Body mPieceBodies[kPieces];     /* 0x1CF0 */
    Lighting mPieceLights[kPieces]; /* 0x1FDC */
    Vec4 mBlastAt;                  /* 0x285C */
    s32 x286c_[2];
    s32 mModel;                     /* 0x2874 */
    s32 mBrokenModel;               /* 0x2878 */
    s32 mPieceCount;                /* 0x287C */
    s32 mPieceModels[kPieces];      /* 0x2880 */
    s32 mIsBroken;                  /* 0x28C4  from the beginning */
    s32 mScript;                    /* 0x28C8  runs when it blows up */
    s32 mTime;                      /* 0x28CC  frames that are left of it */
    s32 mMap;                       /* 0x28D0 */
    u8 x28d4_[0xC];
} HindEnding;
CHECK_OFFSETOF(HindEnding, mPieceLights, 0x1FDC);
CHECK_OFFSETOF(HindEnding, mPieceModels, 0x2880);
CHECK_SIZEOF(HindEnding, 0x28E0);

static HindEnding* sHindEnding;     /* the one there is */
static Matrix sBlast4;
static Matrix sBlast3;
static Matrix sBlast2;
static Matrix sBlast1;

static void EndingBegin(HindEnding* self) {
    PSMTX44Identity(&sBlast1);
    sBlast1.mRow[3].x = self->mBlastAt.x;
    sBlast1.mRow[3].y = self->mBlastAt.y;
    sBlast1.mRow[3].z = self->mBlastAt.z;
    NewFireball(&sBlast1, 3.6f);
    self->mTime = 80;
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
        self->mScript = 0;
    }
}

static void EndingUpdate(HindEnding* self) {
    Control* control;
    s32 i;
    Body* body;

    control = &self->mWhole.mControl;
    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    for (i = 0; i < self->mPieceCount; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            LightsAt(&self->mPieces[i].mControl.mPosition, &self->mPieceLights[i], &self->mPieceBodies[i].mObject->mLights);
            fn_7F023170(&self->mPieces[i].mControl);
            fn_7F0427FC(&self->mPieceBodies[i]);
        }
    }
    if (self->mTime > 0) {
        switch (self->mTime) {
        case 80:
            {
                s32 force;

                if (gState->mDifficulty == 40 || gState->mDifficulty == 50) {
                    force = gState->mLife;
                } else {
                    force = gState->mLife / 2.0f + 0.5f;
                }
                fn_7F23ADAC(&self->mBlastAt, 1, 10000, 0, force, 0, 9, 30);
            }
            break;
        case 79:
            break;
        case 78:
            {
                s32 others;

                body = &self->mBody;
                fn_7F042AAC(body);
                fn_7F04272C(body, self->mBrokenModel, 2);
                fn_7F042B20(body, &self->mLight);
                LightsAt(&control->mPosition, &self->mLight, &body->mObject->mLights);
                fn_7F023170(control);
                fn_7F0427FC(body);
                for (i = 0; i < self->mPieceCount; i++) {
                    fn_7F04272C(&self->mPieceBodies[i], self->mPieceModels[i], 2);
                    fn_7F042B20(&self->mPieceBodies[i], &self->mPieceLights[i]);
                    if (self->mPieceBodies[i].mObject != NULL) {
                        Vec4 way;

                        LightsAt(&self->mPieces[i].mControl.mPosition, &self->mPieceLights[i], &self->mPieceBodies[i].mObject->mLights);
                        fn_7F023170(&self->mPieces[i].mControl);
                        fn_7F0427FC(&self->mPieceBodies[i]);
                        PSVEC4Subtract(&gSnakePosition, &self->mPieces[i].mControl.mPosition, &way);
                        VecNormalize(&way, &way);
                        way.x += 0.75 * RandomBothWays();
                        way.z += 0.75 * RandomBothWays();
                        if (way.y < 0.0f) {
                            way.y = -way.y;
                        }
                        VecNormalize(&way, &way);
                        way.w = 1.0f;
                        PSVEC4Scale(&way, &self->mPieces[i].mControl.mStep, 150.0f + 150.0f * Random01());
                        self->mPieces[i].mControl.mStep.y += 60.0f + 140.0f * Random01();
                        self->mPieces[i].mControl.mTurn.x = 2048.0f * RandomBothWays();
                        self->mPieces[i].mControl.mTurn.y = 2048.0f * RandomBothWays();
                        self->mPieces[i].mControl.mTurn.z = 2048.0f * RandomBothWays();
                    }
                }
                others = ~MapBit(3);
                gJoinedMaps[gShownGrounds] &= others;
                gJoinedMaps[gShownGrounds] |= MapBit(4);
            }
            break;
        case 75:
            PSMTX44Identity(&sBlast2);
            sBlast2.mRow[3].x = 2700.0f + self->mBlastAt.x;
            sBlast2.mRow[3].y = 1100.0f + self->mBlastAt.y;
            sBlast2.mRow[3].z = self->mBlastAt.z - 1300.0f;
            NewCloudBlast(&sBlast2, 0x1949ECFA, 0x0C312EC1, 0x0C574F5C, 1);
            break;
        case 72:
            PSMTX44Identity(&sBlast3);
            sBlast3.mRow[3].x = self->mBlastAt.x - 1500.0f;
            sBlast3.mRow[3].y = 4000.0f + self->mBlastAt.y;
            sBlast3.mRow[3].z = self->mBlastAt.z - 1000.0f;
            NewCloudBlast(&sBlast3, 0x1949ECFA, 0x0C312EC1, 0x0C574F5C, 0);
            break;
        case 52:
            PSMTX44Identity(&sBlast4);
            sBlast4.mRow[3].x = self->mBlastAt.x - 1400.0f;
            sBlast4.mRow[3].y = 1900.0f + self->mBlastAt.y;
            sBlast4.mRow[3].z = self->mBlastAt.z - 5200.0f;
            NewCloudBlast(&sBlast4, 0x0F49E2DC, 0x12312EC1, 0x083C4F56, 0);
            for (i = 0; i < self->mPieceCount; i++) {
                self->mPieces[i].mControl.mTurn.x = 2048.0f * RandomBothWays();
                self->mPieces[i].mControl.mTurn.y = 2048.0f * RandomBothWays();
                self->mPieces[i].mControl.mTurn.z = 2048.0f * RandomBothWays();
            }
            break;
        case 1:
            for (i = 0; i < self->mPieceCount; i++) {
                if (self->mPieceBodies[i].mObject != NULL) {
                    fn_7F023E10(&self->mPieces[i].mControl);
                    fn_7F042AAC(&self->mPieceBodies[i]);
                }
            }
            break;
        }
        if (self->mTime < 30) {
            for (i = 0; i < self->mPieceCount; i++) {
                if (self->mPieceBodies[i].mObject != NULL && self->mPieces[i].mControl.mStep.y > -30.0f) {
                    self->mPieces[i].mControl.mStep.y -= 8.0;
                }
            }
            if (self->mTime > 1 && self->mTime <= 18) {
                for (i = 0; i < self->mPieceCount; i++) {
                    if (self->mPieceBodies[i].mObject != NULL && self->mPieceBodies[i].mObject->mColor.a >= 15) {
                        self->mPieceBodies[i].mObject->mColor.a -= 15;
                    }
                }
            }
        }
        self->mTime--;
    }
}

static void EndingEnd(HindEnding* self) {
    s32 i;

    fn_7F023E10(&self->mWhole.mControl);
    fn_7F042AAC(&self->mBody);
    for (i = 0; i < self->mPieceCount; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            fn_7F042AAC(&self->mPieceBodies[i]);
        }
        fn_7F023E10(&self->mPieces[i].mControl);
    }
    sHindEnding = NULL;
}

static s32 EndingInit(HindEnding* self, u32 name, s32 map) {
    s32 values[4];
    s32 i;
    Control* control;
    Body* body;
    char* at;
    Control* piece;

    self->mMap = map;
    self->mIsBroken = ScriptNumber('b', 0);
    self->mScript = ScriptNumber('d', 0);
    control = &self->mWhole.mControl;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, 0, -1);
    control->mFlags &= ~3;
    control->x30_ = 0;
    control->mStep = lbl_7F493220;
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mModel = ScriptNextNumber();
    self->mBrokenModel = ScriptNextNumber();
    i = 0;
    while ((at = ScriptMore()) != NULL) {
        self->mPieceModels[i] = (f32)ScriptValue(at);
        i++;
    }
    self->mPieceCount = i;
    if (self->mIsBroken == 0) {
        for (i = 0; i < self->mPieceCount; i++) {
            piece = &self->mPieces[i].mControl;
            fn_7F022FB4(piece, name, map, 0);
            fn_7F023F7C(piece, -1, 0, -1);
            piece->mFlags |= 0x403;
            piece->x30_ = 0;
            piece->mStep = lbl_7F493220;
        }
    }
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &control->mPosition);
        for (i = 0; i < self->mPieceCount; i++) {
            ScriptNextVector(values);
            if (self->mIsBroken == 0) {
                IntsToVec4(values, &self->mPieces[i].mControl.mPosition);
            }
        }
    }
    if (ScriptFind('e') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &self->mBlastAt);
    }
    body = &self->mBody;
    if (self->mIsBroken == 0) {
        fn_7F04272C(body, self->mModel, 2);
    } else {
        fn_7F04272C(body, self->mBrokenModel, 2);
    }
    fn_7F042B20(body, &self->mLight);
    if (self->mIsBroken == 0) {
        gJoinedMaps[gShownGrounds] |= MapBit(3);
    } else {
        gJoinedMaps[gShownGrounds] |= MapBit(4);
        self->mPieceCount = 0;
    }
    return 0;
}

void* NewHindEnding(s32 name, s32 map) {
    HindEnding* self = ActorNew(6, 0x2000, sizeof(HindEnding), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)EndingUpdate, (ActorFunc)EndingEnd);
        if (EndingInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sHindEnding = self;
    return self;
}

void HindEndingStart(void) {
    EndingBegin(sHindEnding);
}
