#include "Engine/Display.h"
#include "Game/Boot.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"

/* Reads the game's module and starts it. */

enum { kModuleAt = 0x7F008000, kModuleRoom = 0x7C2000, kModuleLimit = 0x4A4800 };

typedef struct ModuleNames {
    const char* mModule;
    const char* mNames;             /* of its functions, for a debugger */
} ModuleNames;

static ModuleNames sNames[4] = {
    {"shared/mgso.rel", "shared/mgso.str"},
    {"shared/mgso_pal.rel", "shared/mgso_pal.str"},
    {"shared/mgso.rel", "shared/mgso.str"},
    {"shared/mgso_kor.rel", "shared/mgso_kor.str"},
};
static s32 (*sProlog)(void);

void fn_800066EC(void) {
}

static s32 LoadNames(const char* name) {
    return 0;
}

OSModule* LoadModule(const char* name, void* at, u32 limit) {
    DVDFileInfo file;
    u32 size;
    OSModule* module = NULL;
    void* buffer;
    void* bss;

    if (DVDOpen(name, &file)) {
        size = (file.mLength + 31) & ~31;
        if (size <= limit) {
            buffer = fn_8004DD4C(size, 1, "rel_loader.c", 123);
            if (buffer != NULL) {
                if (DVDReadPrio(&file, buffer, size, 0, 2)) {
                    module = at;
                    memcpy(at, buffer, size);
                    fn_8004DDC0(buffer, "rel_loader.c", 131);
                    bss = fn_8004DD4C(((OSModule*)at)->mBssSize, 1, "rel_loader.c", 132);
                    OSLink(at, bss);
                }
            }
        }
    }
    return module;
}

static s32 RunModule(OSModule* module) {
    sProlog = (s32 (*)(void))module->mProlog;
    return ((s32 (*)(void))module->mProlog)();
}

s32 LoadGameModule(void) {
    static const GXColor sTextColor = {0x80, 0x80, 0x80, 0xFF};
    static const GXColor sBackColor = {0, 0, 0, 0xFF};
    char text[0x100];
    s32 result = 0;
    const char* names;
    const char* name;
    OSModule* module;
    u32 size;

    switch (fn_8004DB8C()->mGame[3]) {
    case 'E':
        names = sNames[0].mNames;
        name = sNames[0].mModule;
        break;
    case 'P':
        names = sNames[1].mNames;
        name = sNames[1].mModule;
        break;
    case 'J':
        names = sNames[2].mNames;
        name = sNames[2].mModule;
        break;
    case 'W':
        names = sNames[3].mNames;
        name = sNames[3].mModule;
        break;
    }
    LoadNames(names);
    module = LoadModule(name, (void*)kModuleAt, kModuleRoom);
    if (module != NULL) {
        size = module->mFixSize - (u32)module;
        if (size > kModuleLimit) {
            sprintf(text, "ERROR: module '%s' is too big\nlimit is %d\nsize is %d\nover by %d", name, kModuleLimit, size, size - kModuleLimit);
            OSFatal(sTextColor, sBackColor, text);
        } else {
            result = RunModule(module);
        }
    }
    return result;
}
