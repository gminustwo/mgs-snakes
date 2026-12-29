#include "Engine/GameState.h"
#include "Game/BigExplosion.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"

enum { kPushed = 8 };

extern s32 gHudFlagsPushed;                             /* 80556D30  how many */
extern s32 gHudFlags2Stack[kPushed];                    /* 80556D34 */
extern s32 gHudFlagsStack[kPushed];                     /* 80556D54 */
extern s32 gStatusPushed;                               /* 80556D74 */
extern s32 gStatus2Stack[kPushed];                      /* 80556D78 */
extern s32 gStatusStack[kPushed];                       /* 80556D98 */
extern s32 lbl_80556DC0, lbl_80556DC4;
extern s32 lbl_80556DC8, lbl_80556DCC, lbl_80556DD0, lbl_80556DD4, lbl_80556DE0, lbl_80556DE8;
extern s32 lbl_80556DF0;

void fn_7F022060(void) {
    lbl_80556DC4++;
}

void fn_7F022078(void) {
    lbl_80556DC0++;
}

void NoiseMake(s32 strength, Vec4* at, s32 maps) {
    s32 zone;

    if (strength > gNoiseStrength) {
        gNoiseStrength = strength;
        gNoisePlace = *at;
        gNoiseMaps = maps;
        gNoiseMap = fn_7F103FC0(MapsGrounds(maps), at, &zone);
        gNoiseZone = zone;
        gNoiseBy = 0;
    }
}

void NoiseMakeBy(s32 strength, Vec4* at, s32 maps, s32 by) {
    s32 zone;

    if (strength > gNoiseStrength) {
        gNoiseStrength = strength;
        gNoisePlace = *at;
        gNoiseMaps = maps;
        gNoiseMap = fn_7F103FC0(MapsGrounds(maps), at, &zone);
        gNoiseZone = zone;
        gNoiseBy = by;
    }
}

void GameStatusPush(void) {
    gStatusStack[gStatusPushed] = gGameStatus;
    gStatus2Stack[gStatusPushed] = gGameStatus2;
    gStatusPushed++;
}

void GameStatusPop(void) {
    gStatusPushed--;
    gGameStatus = gStatusStack[gStatusPushed];
    gGameStatus2 = gStatus2Stack[gStatusPushed];
}

void HudFlagsPush(void) {
    gHudFlagsStack[gHudFlagsPushed] = HudWindowFlags;
    gHudFlags2Stack[gHudFlagsPushed] = gHudFlags2;
    gHudFlagsPushed++;
}

void HudFlagsPop(void) {
    s32 i, kept, old, flags;

    gHudFlagsPushed--;
    i = gHudFlagsPushed;
    kept = HudWindowFlags & 0x300000;
    old = gHudFlagsStack[i];
    flags = old & ~0x300000;
    flags |= kept;
    HudWindowFlags = flags;
    gHudFlags2 = gHudFlags2Stack[i];
}

s32 MapIsNormal(s32 bit) {
    return MapBit(MapNumber(bit)) == bit ? 1 : 0;
}

void SituationInit(void) {
    gState->x4ec_ = 0;
    gState->x13e_ = 0;
    lbl_80556E20 = lbl_80556E28;
    lbl_80556E28 = 0;
    lbl_80556E24 = 0;
    lbl_80556DF0 = 0;
    lbl_80556DEC = -1000000.0f;
    lbl_80556DE8 = 0;
    lbl_80556DE4 = 0;
    lbl_80556DE0 = 0;
    gNoiseStrength = 0;
    lbl_80556E14 = 0;
    gNoisePlace = lbl_7F493220;
    gNoiseMaps = 0;
    gNoiseMap = 0;
    gNoiseZone = -1;
    lbl_80556DDC = 0;
    lbl_80556DD8 = 0;
    lbl_80556DD4 = 0;
    gState->x108_ = 0;
    gStageNow = 0;
    gGameStatus = 0;
    gGameStatus2 = 0;
    HudWindowFlags = 0;
    gHudFlags2 = 0;
    gPlayStopWait = 0;
    gPlayStop = 0;
    lbl_80556E1C = -1;
    gPauseWanted = 0;
    gPauseStays = 0;
    gStatusPushed = 0;
    gHudFlagsPushed = 0;
    lbl_80556DD0 = 0;
    lbl_80556DCC = 0;
    lbl_80556DC8 = 0;
}

/* In one place of the story what is below -8100 counts as -3200. */
f32 fn_7F0224C0(f32 height) {
    if (gState->x15b0_ == 0x25 && height <= -8100.0f) {
        return -3200.0f;
    }
    return lbl_80556DEC;
}

s16 fn_7F022504(void) {
    return gState->x15b0_;
}
