#include "types.h"
#include "Game/BlastAttack.h"
#include "Game/Wading.h"
#include "Game/WaterEntry.h"

/* The script's command 0xA1FF5: this stage has water, so what falls into it splashes. */
s32 WaterEffectsCommand(void) {
    lbl_80580974 = (void* (*)(Vec4*, f32, f32, s32))WaterSplashSized;
    lbl_8058096C = NewBlastAttack;
    return 0;
}
