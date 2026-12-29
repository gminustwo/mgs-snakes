#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/PadVibration.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* What small things do when something hits them: where they fly, and the pad shakes. */

static s32 lbl_80581618;            /* gState->x108_ when the pad shook last */
static Vec4 lbl_8058161C;

Vec4* fn_7F33C2D4(Vec4* at, Target* attack) {
    f32 reach;

    if (attack->mKind & 0x203E0) {
        reach = 3000.0f;
    } else if (attack->mKind & 0x323000203E0LL) {
        reach = 800.0f;
    } else {
        return NULL;
    }
    PSVEC4Subtract(at, &attack->mPosition, &lbl_8058161C);
    if ((s32)(lbl_8058161C.x / reach) != 0 || (s32)(lbl_8058161C.y / 2000.0f) != 0 || (s32)(lbl_8058161C.z / reach) != 0) {
        return NULL;
    }
    VecNormalize(&lbl_8058161C, &lbl_8058161C);
    PSVEC4Scale(&lbl_8058161C, &lbl_8058161C, 1000.0f);
    return &lbl_8058161C;
}

void fn_7F33C404(Vec4* at, Target* attack) {
    if (gState->x108_ - lbl_80581618 > 1) {
        if (attack->mKind & 0x30000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                NewPadVibrationTimed(0xE85AE6, 0);
                lbl_80581618 = gState->x108_;
            } else if (gWeaponFlags[SnakeStance()] & 0x20000) {
                NewPadVibrationTimed(0xE85AE5, 0);
                lbl_80581618 = gState->x108_;
            } else {
                NewPadVibrationTimed(0xE85AE4, 0);
                lbl_80581618 = gState->x108_;
            }
        } else if (attack->mKind & 0x200000000LL) {
            if (attack->mKind & 0x10000000) {
                NewPadVibrationTimed(0xF3179D, 0);
                lbl_80581618 = gState->x108_;
            } else {
                NewPadVibrationTimed(0xF3179E, 0);
                lbl_80581618 = gState->x108_;
            }
        }
    }
}
