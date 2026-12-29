#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/DataFiles.h"
#include "Game/HitEffects.h"
#include "Game/HudFlags.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"

enum { kSplinters = 0x27 };                                 /* the sound of 7F01821C and 7F01831C */

extern DataFile gDataFiles[];                               /* 7F47A630 */

static HitEffectFunc sEffects[16];                          /* 80556670 */
s32 gHitResult;
static HitEffect2Func sEffects2[17];                        /* 805566B4 */

void HudFlagsClear(s32 bits) {
    HudWindowFlags &= ~bits;
}

void HudFlagsSet(s32 bits) {
    HudWindowFlags |= bits;
}

s32 DataFilePlace(s32 file, s32 offset) {
    s32 place = gDataFiles[file].mPlace;

    if (place < 0) {
        return -1;
    }
    return place + (offset & 0xFFFFFF);
}

void HitEffectAdd(HitEffectFunc func, s32 kind) {
    sEffects[kind] = func;
    lbl_80556DDC |= 1 << kind;
}

void HitEffect(s32 kind, const Matrix* at, const Vec4* direction) {
    gHitResult = 0;
    if (lbl_80556DDC & (1 << kind)) {
        sEffects[kind](at, direction, kind);
    }
}

static void HitSound(const Matrix* at, s32 weapon, s32 material) {
    MaterialSound sound;
    Vec4 place;

    gHitResult = 0;
    fn_7F114248(&sound, material, 0, weapon, weapon);
    if (sound.mSound != 0xFFFF) {
        MatrixGetPlace(at, &place);
        if (material == kSplinters) {
            SoundCommandAt(sound.mSound, &place, 1);
        } else {
            SoundPlayAt(sound.mSound, &place, 1);
        }
        gHitResult = sound.mResult;
    }
}

static const Matrix* HitSplinters(const Matrix* at, Vec4* direction, s32 weapon) {
    Matrix mirrored = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
    Vec4 place = {0.0f, 0.0f, 0.0f, 1.0f};

    MatrixGetPlace(at, &place);
    MirrorMatrix(direction, (Matrix*)at, &mirrored);
    MatrixSetPlace(&place, &mirrored);
    fn_7F1E088C(&mirrored);
    HitSound(at, weapon, kSplinters);
    return at;
}

s32 HitSplintersCommand(char* at) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)HitSplinters, ScriptNextNumber());
}

static const Matrix* HitSplintersSound(const Matrix* at, Vec4* direction, s32 weapon) {
    HitSound(at, weapon, kSplinters);
    return at;
}

s32 HitSplintersSoundCommand(char* at) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)HitSplintersSound, ScriptNextNumber());
}

void HitEffect2Add(HitEffect2Func func, s32 kind) {
    sEffects2[kind] = func;
    lbl_80556DD8 |= 1 << kind;
}

void HitEffect2(s32 kind, Matrix* at, struct ControlWall* wall, struct ControlWall* floor) {
    if (lbl_80556DD8 & (1 << kind)) {
        sEffects2[kind](at, wall, floor);
    }
}

s32 HudFlagsGet(s32 bits) {
    s32 flags = HudWindowFlags | gHudFlags2;

    return flags & bits;
}
