#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/CloudBlast.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Fireball.h"
#include "Game/HindWreck.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/PuffTrails.h"
#include "Game/SmokeBurst.h"
#include "Game/SoundPlace.h"

/* Where the Hind comes down when Liquid is beaten: a second of explosions and smoke at three places, in which the thing it hits (a guess)
 * changes to its broken model. Then map 2 takes the place of map 1. */

typedef struct HindWreck {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    Vec4 mPlaces[3];                /* 0x25C */
    void* mTrails[2];               /* 0x28C  clouds of fire at the last two places */
    s32 mModel;                     /* 0x294 */
    s32 mBrokenModel;               /* 0x298 */
    s32 mIsBroken;                  /* 0x29C  from the beginning */
    s32 mScript;                    /* 0x2A0  runs once, when it begins */
    s32 mTime;                      /* 0x2A4  frames that are left */
    u8 x2a8_[8];
} HindWreck;
CHECK_OFFSETOF(HindWreck, mPlaces, 0x25C);
CHECK_SIZEOF(HindWreck, 0x2B0);

static HindWreck* sWreck;           /* the one there is */
static Matrix sBlast4;
static Matrix sBlast3;
static Matrix sBlast2;
static Matrix sBlast1;

static void WreckStart(HindWreck* self) {
    PSMTX44Identity(&sBlast1);
    sBlast1.mRow[3].x = self->mPlaces[0].x;
    sBlast1.mRow[3].y = self->mPlaces[0].y;
    sBlast1.mRow[3].z = self->mPlaces[0].z;
    NewCloudBlast(&sBlast1, 0x1E18C3F4, 0x0F1836E9, 0x145A4C4F, 2);
    NewFireball(&sBlast1, 5.0f);
    self->mTime = 60;
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
        self->mScript = 0;
    }
}

static void WreckUpdate(HindWreck* self) {
    Control* control = &self->mControl;

    LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    if (self->mTime > 0) {
        switch (self->mTime) {
        case 60:
            {
                GameState* state = gState;
                s32 force;

                if (state->mDifficulty == 40 || state->mDifficulty == 50) {
                    force = state->mLife;
                } else {
                    force = state->mLife / 2.0f + 0.5f;
                }
                fn_7F23ADAC(&self->mPlaces[0], 1, 12500, 0, force, 0, 9, 30);
            }
            break;
        case 57:
            NewSmokeBurst(&self->mPlaces[0]);
            break;
        case 55:
            PSMTX44Identity(&sBlast2);
            sBlast2.mRow[3].x = 2700.0f + self->mPlaces[0].x;
            sBlast2.mRow[3].y = 1100.0f + self->mPlaces[0].y;
            sBlast2.mRow[3].z = 1300.0f + self->mPlaces[0].z;
            NewCloudBlast(&sBlast2, 0x1949ECFA, 0x0C312EC1, 0x0C574F5C, 1);
            break;
        case 52:
            PSMTX44Identity(&sBlast3);
            sBlast3.mRow[3].x = 4000.0f + self->mPlaces[0].x;
            sBlast3.mRow[3].y = 4000.0f + self->mPlaces[0].y;
            sBlast3.mRow[3].z = -1000.0f + self->mPlaces[0].z;
            NewCloudBlast(&sBlast3, 0x1949ECFA, 0x0C312EC1, 0x0C574F5C, 0);
            break;
        case 45:
            {
                Body* body;
                s32 others;

                fn_7F205744(&self->mPlaces[1], 3);
                SoundPlayAt(0x29, &self->mPlaces[1], 1);
                body = &self->mBody;
                fn_7F042AAC(body);
                fn_7F04272C(body, self->mBrokenModel, 2);
                fn_7F042B20(body, &self->mLighting);
                others = ~MapBit(1);
                gJoinedMaps[gShownGrounds] &= others;
                gJoinedMaps[gShownGrounds] |= MapBit(2);
            }
            break;
        case 40:
            {
                Matrix at;
                s32 size[2];

                PSMTX44Identity(&at);
                at.mRow[3].x = self->mPlaces[1].x;
                at.mRow[3].y = self->mPlaces[1].y;
                at.mRow[3].z = self->mPlaces[1].z;
                self->mTrails[0] = NewFirePuffTrail(&at);
                ActorSend(self->mTrails[0], 0, 0);
                size[1] = 700;
                ActorSend(self->mTrails[0], 3, (s32)size);
            }
            break;
        case 32:
            PSMTX44Identity(&sBlast4);
            sBlast4.mRow[3].x = -1400.0f + self->mPlaces[0].x;
            sBlast4.mRow[3].y = 1900.0f + self->mPlaces[0].y;
            sBlast4.mRow[3].z = -5200.0f + self->mPlaces[0].z;
            NewCloudBlast(&sBlast4, 0x0F49E2DC, 0x12312EC1, 0x083C4F56, 0);
            break;
        case 30:
            fn_7F205744(&self->mPlaces[2], 3);
            SoundPlayAt(0x41, &self->mPlaces[2], 1);
            break;
        case 27:
            {
                Matrix at;
                s32 size[2];

                PSMTX44Identity(&at);
                at.mRow[3].x = self->mPlaces[2].x;
                at.mRow[3].y = self->mPlaces[2].y;
                at.mRow[3].z = self->mPlaces[2].z;
                self->mTrails[1] = NewFirePuffTrail(&at);
                ActorSend(self->mTrails[1], 0, 0);
                size[1] = 900;
                ActorSend(self->mTrails[1], 3, (s32)size);
            }
            break;
        case 15:
            ActorSend(self->mTrails[0], 1, 0);
            break;
        case 6:
            ActorSend(self->mTrails[1], 1, 0);
            break;
        }
        self->mTime--;
    }
}

static void WreckEnd(HindWreck* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    sWreck = NULL;
}

static s32 WreckInit(HindWreck* self, s32 name, s32 map) {
    s32 values[4];
    Control* control;
    Body* body;
    s32 i;

    self->mIsBroken = ScriptNumber('b', 0);
    self->mScript = ScriptNumber('d', 0);
    control = &self->mControl;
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
    values[3] = 1;
    if (ScriptFind('r') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &control->mPosition);
    }
    if (ScriptFind('e') != NULL) {
        for (i = 0; i < 3; i++) {
            ScriptNextVector(values);
            IntsToVec4(values, &self->mPlaces[i]);
        }
    }
    body = &self->mBody;
    if (!self->mIsBroken) {
        fn_7F04272C(body, self->mModel, 2);
    } else {
        fn_7F04272C(body, self->mBrokenModel, 2);
    }
    fn_7F042B20(body, &self->mLighting);
    if (!self->mIsBroken) {
        gJoinedMaps[gShownGrounds] |= MapBit(1);
    } else {
        gJoinedMaps[gShownGrounds] |= MapBit(2);
    }
    return 0;
}

void* NewHindWreck(s32 name, s32 map) {
    HindWreck* self = ActorNew(6, 0x2000, sizeof(HindWreck), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WreckUpdate, (ActorFunc)WreckEnd);
        if (WreckInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sWreck = self;
    return self;
}

void HindWreckStart(void) {
    WreckStart(sWreck);
}
