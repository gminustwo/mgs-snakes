#include "Engine/Script.h"
#include "Game/MaterialSounds.h"

enum {
    kMaterials = 256,
    kSounds = 12,                   /* of each */
    kNoMaterial = 0xFFFF,
    kNoSound = 0xFFFF,
    kUsualSound = 0xFFFE            /* the material's own number */
};

typedef struct Material {
    u16 mMaterial;                  /* 0x0 */
    s8 mSet;                        /* 0x2  -1: free */
    u8 mWhich;                      /* 0x3  not 0: its sound goes by the second number */
    MaterialSound* mSounds;         /* 0x4 */
} Material;
CHECK_SIZEOF(Material, 8);

static struct {
    Material mMaterials[kMaterials];                /* 0x000 */
    MaterialSound mSounds[kMaterials][kSounds];     /* 0x800 */
} sMaterials;

void MaterialSoundsClear(void) {
    s32 i;

    for (i = 0; i < kMaterials; i++) {
        sMaterials.mMaterials[i].mMaterial = kNoMaterial;
        sMaterials.mMaterials[i].mSet = -1;
        sMaterials.mMaterials[i].mWhich = 0xFF;
        sMaterials.mMaterials[i].mSounds = sMaterials.mSounds[i];
    }
}

static void MaterialRemove(s32 set, s32 material) {
    s32 i;

    for (i = 0; i < kMaterials; i++) {
        if (set == sMaterials.mMaterials[i].mSet && material == sMaterials.mMaterials[i].mMaterial) {
            sMaterials.mMaterials[i].mSet = -1;
            sMaterials.mMaterials[i].mMaterial = kNoMaterial;
            sMaterials.mMaterials[i].mWhich = 0xFF;
        }
    }
}

static Material* MaterialNew(void) {
    s32 i;

    for (i = 0; i < kMaterials; i++) {
        if (sMaterials.mMaterials[i].mMaterial == kNoMaterial) {
            return &sMaterials.mMaterials[i];
        }
    }
    return NULL;
}

/* first, second: which of its sounds; the material takes one of the two. < 0: none */
void fn_7F114248(MaterialSound* out, s32 material, s32 set, s32 first, s32 second) {
    s32 i;

    for (i = 0; i < kMaterials; i++) {
        if (set == sMaterials.mMaterials[i].mSet && material == sMaterials.mMaterials[i].mMaterial) {
            if (sMaterials.mMaterials[i].mWhich == 0) {
                if (first < 0) {
                    out->mSound = kNoSound;
                    return;
                }
                *out = sMaterials.mMaterials[i].mSounds[first];
            } else {
                if (second < 0) {
                    out->mSound = kNoSound;
                    return;
                }
                *out = sMaterials.mMaterials[i].mSounds[second];
            }
            if (out->mSound == kUsualSound) {
                break;
            }
            return;
        }
    }
    out->mSound = material & 0xFFF;
    out->mResult = 0;
    out->x3_ = 0;
}

s32 MaterialSoundsCommand(char* at) {
    Material* new;
    s32 set, which, material;
    s32 i;

    if (ScriptFind('c') != NULL) {
        MaterialSoundsClear();
    }
    which = 0;
    if (ScriptFind('i') != NULL) {
        set = ScriptNextNumber();
    } else {
        return 0;
    }
    if (ScriptFind('t') != NULL) {
        which = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        material = ScriptNextNumber();
    } else {
        return 0;
    }
    MaterialRemove(set, material);
    new = MaterialNew();
    if (new == NULL) {
        return -1;
    }
    new->mSet = set;
    new->mWhich = which;
    new->mMaterial = material;
    if (ScriptFind('d') != NULL) {
        for (i = 0; i < kSounds; i++) {
            new->mSounds[i].mSound = ScriptNextNumber();
            new->mSounds[i].mResult = ScriptNextNumber();
        }
    }
    return 0;
}
