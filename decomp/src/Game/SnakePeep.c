#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* While Snake looks through his own eyes a script puts them somewhere else, at a hole in a wall (a guess). A sound can go with it. */

#define kPeeps 0x800000000000000LL  /* of SnakeActor.mStatus */

typedef struct SnakePeep {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Vec4 mPlace;                    /* 0x20 */
    s32 mHasBegun;                  /* 0x30 */
    s32 mSound;                     /* 0x34 */
} SnakePeep;
CHECK_SIZEOF(SnakePeep, 0x38);

static void SnakePeepUpdate(SnakePeep* self) {
    Vec4* eye;

    if (lbl_80580B64 == NULL || !SnakeOwnHas(kPeeps)) {
        lbl_80580A7C = lbl_7F493220;
        ActorEnd(self);
    } else if (!SnakeStatus(1, 0) || lbl_80580B64->mUpperAct != NULL) {
        lbl_80580A7C = lbl_7F493220;
        self->mHasBegun = 0;
    } else {
        lbl_7F4860C4[0] = 1;
        if (self->mHasBegun == 0) {
            eye = &ViewGet(0)->mEye;
            PSVEC4Subtract(&self->mPlace, eye, &lbl_80580A7C);
            SoundPlayAt(self->mSound, &self->mPlace, 1);
            self->mHasBegun = 1;
        }
    }
}

/* The script's command 0xEB9F12. "i": 1 or 0x88DD18: it begins, 0 or 0x346D94: it ends; "c": the place, "s": the sound */
s32 SnakePeepCommand(void) {
    s32 place[4];
    s32 how, begins, sound;
    SnakePeep* self;

    if (lbl_80580B64 == NULL) {
        return 0;
    }
    how = ScriptNumber('i', 0);
    if (how == 1 || how == 0x88DD18) {
        begins = 1;
    } else if (how == 0 || how == 0x346D94) {
        begins = 0;
    } else {
        return 0;
    }
    if (begins == 0) {
        SnakeOwnClear(kPeeps);
        lbl_80580A7C = lbl_7F493220;
        return 0;
    }
    if (ScriptFind('c')) {
        ScriptNextVector(place);
    }
    sound = ScriptNumber('s', 0);
    if (!SnakeOwnHas(kPeeps) && SnakeStatus(2, 0)) {
        SnakeOwnSet(kPeeps);
        if (sound != 0) {
            self = ActorNew(8, 0x2000, sizeof(SnakePeep), 0);
            if (self != NULL) {
                ActorSetFuncs(self, (ActorFunc)SnakePeepUpdate, NULL);
                self->mSound = sound;
                IntsToVec4(place, &self->mPlace);
            }
        }
    } else if (SnakeOwnHas(kPeeps)) {
        SnakeOwnClear(kPeeps);
    }
    return 0;
}
