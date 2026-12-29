#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Game/PadVibration.h"
#include "Game/VibrationControl.h"

enum { kVibrationMagic = 0x9A2112, kVibrationVersion = 2 };
enum { kFileNoNumbers = 1, kFileReady = 0x1000 };

static u8* VibrationFileTable(VibrationFile* file, s32 number, s32 noNumbers) {
    u8* table = NULL;
    s32 i;

    if (noNumbers) {
        if (number < 0 || number >= file->mCount) {
            return NULL;
        }
        table = file->mTables[number];
    } else {
        for (i = 0; i < file->mCount; i++) {
            if (number == file->mNumbers[i]) {
                table = file->mTables[i];
                break;
            }
        }
    }
    return table;
}

static u8* VibrationFileFind(VibrationFile* file, s32 name) {
    s32* names = file->mNames;
    u8* table = NULL;
    s32 i;

    if (names == NULL) {
        return NULL;
    }
    for (i = 0; i < file->mCount; i++) {
        if (name == names[i]) {
            table = file->mTables[i];
            break;
        }
    }
    return table;
}

VibrationFile* VibrationFileGet(s32 name) {
    VibrationFile* file = ResourceGet(ResourceId(name, 'v'));
    s32 i;

    if (file == NULL) {
        return NULL;
    }
    if (file->mMagic != kVibrationMagic) {
        return NULL;
    }
    if (file->mVersion != kVibrationVersion) {
        return NULL;
    }
    if (!(file->mFlags & kFileReady)) {
        if (file->mFlags & kFileNoNumbers) {
            file->mNumbers = NULL;
        } else {
            file->mNumbers = (u16*)((char*)file + (s32)file->mNumbers);
        }
        if (file->mNames != NULL) {
            file->mNames = (s32*)((char*)file + (s32)file->mNames);
        }
        file->mTables = (u8**)((char*)file + (s32)file->mTables);
        for (i = 0; i < file->mCount; i++) {
            file->mTables[i] = (u8*)file + (s32)file->mTables[i];
        }
    }
    file->mFlags |= kFileReady;
    return file;
}

/* A file of its own, or an entry of one of the four that hold many. */
u8* VibrationTableFind(s32 name) {
    u8* table;
    VibrationFile* file;

    if ((table = ResourceGet(ResourceId(name, 'v'))) != NULL) {
        return table;
    }
    if ((file = VibrationFileGet(0x6237C5)) != NULL) {
        if ((table = VibrationFileFind(file, name)) != NULL) {
            return table;
        }
    }
    if ((file = VibrationFileGet(0xF44C6F)) != NULL) {
        if ((table = VibrationFileFind(file, name)) != NULL) {
            return table;
        }
    }
    if ((file = VibrationFileGet(0x62196B)) != NULL) {
        if ((table = VibrationFileFind(file, name)) != NULL) {
            return table;
        }
    }
    if ((file = VibrationFileGet(0xC74C60)) != NULL) {
        if ((table = VibrationFileFind(file, name)) != NULL) {
            return table;
        }
    }
    return NULL;
}

s32 VibrationControlInit(void* owner, VibrationControl* control, s32 file) {
    MemClear(control, sizeof(VibrationControl));
    control->mFile = VibrationFileGet(file);
    control->mOwner = owner;
    control->mControls[0] = 0;
    control->mControls[1] = 0;
    control->mSlot = 0;
    control->mMotion = NULL;
    control->mVibration = NULL;
    return 0;
}

void VibrationControlSetMotion(VibrationControl* control, Motion* motion) {
    control->mMotion = motion;
}

/* Starts it again when the motion does. */
void VibrationControlUpdate(VibrationControl* control) {
    s32 number = control->mNumber;

    if (number >= 0) {
        if (control->mMotion->mLayers[0].mFlags & 1) {
            VibrationControlStart(control, number, 0);
        }
    }
}

void VibrationControlStart(VibrationControl* control, s32 number, s32 flags) {
    VibrationFile* file = control->mFile;
    u8* table;
    s32 noNumbers;

    if (file == NULL) {
        control->mNumber = -1;
        control->mVibration = NULL;
        return;
    }
    noNumbers = file->mFlags & kFileNoNumbers;
    if (number >= 0 && (table = VibrationFileTable(file, number, noNumbers)) != NULL) {
        s32 next, slot;

        slot = control->mSlot;
        control->mSlot = next = 1 - slot;
        if (control->mControls[slot] & kPlays) {
            control->mControls[slot] |= kStop;
        }
        control->mControls[next] = flags | kPlays;
        control->mNumber = number;
        control->mVibration = NewPadVibrationControlled(table, &control->mControls[next]);
        if (control->mVibration != NULL) {
            ActorLink(control->mOwner, control->mVibration);
        }
    } else {
        if (control->mControls[0] & kPlays) {
            control->mControls[0] &= ~kLoops;
        }
        if (control->mControls[1] & kPlays) {
            control->mControls[1] &= ~kLoops;
        }
        control->mVibration = NULL;
        control->mNumber = -1;
    }
}

void VibrationControlStop(VibrationControl* control) {
    if (control->mControls[0] & kPlays) {
        control->mControls[0] |= kStop;
    }
    if (control->mControls[1] & kPlays) {
        control->mControls[1] |= kStop;
    }
}

void VibrationControlAddFlags(VibrationControl* control, s32 flags) {
    control->mControls[control->mSlot] |= flags;
}

void VibrationControlClearFlags(VibrationControl* control, s32 flags) {
    control->mControls[control->mSlot] &= ~flags;
}

void VibrationStart(VibrationFile* file, s32 name, s32 index, s32* control) {
    u8* table;

    if (file == NULL) {
        file = VibrationFileGet(name);
    }
    if (file == NULL) {
        return;
    }
    table = file->mTables[index];
    if (control != NULL) {
        *control = kPlays;
    }
    NewPadVibrationControlled(table, control);
}
