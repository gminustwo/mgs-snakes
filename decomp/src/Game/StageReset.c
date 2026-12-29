#include "Engine/Math.h"
#include "Game/BeamSources.h"
#include "Game/Pickup.h"
#include "Game/SmokePlume.h"
#include "Game/StageReset.h"
#include "Game/Wake.h"
#include "Game/WaterEffects.h"
#include "Game/WhiteFlash.h"
#include "Game/Wind.h"

/* Before a stage starts, what the effects share is put back. */


static void WaterColumnsForget(void) {
    s32* slot = gWaterColumnUsed;
    s32 i;

    for (i = 0; i < kWaterColumnSlots; i++) {
        *slot++ = 0;
    }
}

void fn_7F1C6744(void) {
    s32 i;

    lbl_80575D68 = 1.0f;
    gPickupReach.x = 300.0f;
    gPickupReach.y = 1500.0f;
    gPickupReach.z = 300.0f;
    gPickupReach.w = 1.0f;
    WaterColumnsForget();
    lbl_80575D64 = 0;
    lbl_80575D60 = 0;
    lbl_80575D5C = 0;
    lbl_80575D58 = 0;
    gWakeCount = 0;
    gWakeEverywhere = 0;
    lbl_80575D4C = 0;
    for (i = 0; i < kBeamSources; i++) {
        lbl_80575C4C[i] = NULL;
        lbl_80575B4C[i] = NULL;
        lbl_80575A4C[i] = NULL;
        lbl_8057594C[i] = NULL;
    }
    lbl_80575948 = 0;
    lbl_7F47ED28 = lbl_7F493220;
    lbl_7F47ED38 = gNoAngles;
    lbl_80575900 = 0;
    lbl_7F47ED40 = 1;
    lbl_80575904 = 0;
}
