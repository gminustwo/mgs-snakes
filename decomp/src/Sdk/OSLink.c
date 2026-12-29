#include "Sdk/OS.h"
#include "Runtime/String.h"

/* Modules: programs that are linked to each other while they run. The game itself is one. */

typedef struct OSModuleQueue {
    OSModule* mHead;
    OSModule* mTail;
} OSModuleQueue;

/* In low memory, where a debugger finds them: the list of loaded modules, and the text with their names. */
#ifdef __MWERKS__
OSModuleQueue gModules : 0x800030C8;
u32 gModuleNames : 0x800030D0;
#else
#define gModules (*(OSModuleQueue*)0x800030C8)
#define gModuleNames (*(u32*)0x800030D0)
#endif

#define SECTION_START(section) ((section)->mStart & ~1)

/* What the linker leaves to do, mostly as the processor's ABI numbers it. */
enum {
    kRelocNone = 0, kRelocWord = 1, kRelocBranch = 2, kRelocHalf = 3, kRelocLow = 4, kRelocHigh = 5, kRelocHighAdjusted = 6,
    kRelocBranch14 = 7, kRelocRelative = 10, kRelocRelative14 = 11,
    kRelocSkip = 201, kRelocSection = 202, kRelocEnd = 203
};

/* A place for a debugger to stop at. */
#ifdef __MWERKS__
#pragma auto_inline off
#endif
static void ModuleLinked(OSModule* module) {}
#ifdef __MWERKS__
#pragma auto_inline on
#endif

/* Fills in what `module` uses of `from`; NULL: of the main program. 0: it uses nothing of it. */
static s32 Relocate(OSModule* from, OSModule* module) {
    u32 id;
    OSImport* import;
    OSRelocation* reloc;
    OSSection* section;
    OSSection* written;
    u32* at;
    u32 start;
    u32 value;

    id = from != NULL ? from->mId : 0;
    for (import = module->mImports; import < (OSImport*)((u32)module->mImports + module->mImportSize); import++) {
        if (import->mId == id) goto found;
    }
    return 0;

found:
    written = NULL;
    for (reloc = import->mRelocations; reloc->mType != kRelocEnd; reloc++) {
        at = (u32*)((u32)at + reloc->mSkip);
        if (id != 0) {
            section = &from->mSections[reloc->mSection];
            start = SECTION_START(section);
        } else {
            start = 0;
        }
        switch (reloc->mType) {
        case kRelocNone:
            break;
        case kRelocWord:
            value = start + reloc->mAddend;
            *at = value;
            break;
        case kRelocBranch:
            value = start + reloc->mAddend;
            *at = (*at & ~0x03FFFFFC) | (value & 0x03FFFFFC);
            break;
        case kRelocHalf:
            value = start + reloc->mAddend;
            *(u16*)at = (u16)value;
            break;
        case kRelocLow:
            value = start + reloc->mAddend;
            *(u16*)at = (u16)value;
            break;
        case kRelocHigh:
            value = start + reloc->mAddend;
            *(u16*)at = (u16)(value >> 16);
            break;
        case kRelocHighAdjusted:
            value = start + reloc->mAddend;
            *(u16*)at = (u16)((value >> 16) + (value & 0x8000 ? 1 : 0));
            break;
        case kRelocBranch14:
        case kRelocBranch14 + 1:
        case kRelocBranch14 + 2:
            value = start + reloc->mAddend;
            *at = (*at & ~0xFFFC) | (value & 0xFFFC);
            break;
        case kRelocRelative:
            value = start + reloc->mAddend - (u32)at;
            *at = (*at & ~0x03FFFFFC) | (value & 0x03FFFFFC);
            break;
        case kRelocRelative14:
        case kRelocRelative14 + 1:
        case kRelocRelative14 + 2:
            value = start + reloc->mAddend - (u32)at;
            *at = (*at & ~0xFFFC) | (value & 0xFFFC);
            break;
        case kRelocSkip:
            break;
        case kRelocSection:
            section = &module->mSections[reloc->mSection];
            at = (u32*)SECTION_START(section);
            if (written != NULL) {
                start = SECTION_START(written);
                DCFlushRange((void*)start, written->mSize);
                ICInvalidateRange((void*)start, written->mSize);
            }
            written = section->mStart & 1 ? section : NULL;     /* only code has to leave the caches */
            break;
        default:
            OSReport("OSLink: unknown relocation type %3d\n", reloc->mType);
            break;
        }
    }
    if (written != NULL) {
        start = SECTION_START(written);
        DCFlushRange((void*)start, written->mSize);
        ICInvalidateRange((void*)start, written->mSize);
    }
    return 1;
}

/* fixed: the module never leaves, so what it uses of the main program and itself is forgotten afterwards. */
static s32 Link(void* file, void* bss, s32 fixed) {
    OSModule* module = file;
    u32 i;
    OSSection* section;
    OSImport* import;
    OSModule* other;

    module->mBssSection = 0;
    if (module->mVersion > 3 || module->mVersion >= 2 && (module->mAlign != 0 && (u32)module % module->mAlign != 0 ||
                                                         module->mBssAlign != 0 && (u32)bss % module->mBssAlign != 0)) {
        return 0;
    }

    {
        OSModule* last = gModules.mTail;

        if (last == NULL) gModules.mHead = module;
        else last->mNext = module;
        module->mPrev = last;
        module->mNext = NULL;
        gModules.mTail = module;
    }

    module->mSections = (OSSection*)((u32)module->mSections + (u32)module);
    module->mRelocations += (u32)module;
    module->mImports = (OSImport*)((u32)module->mImports + (u32)module);
    if (module->mVersion >= 3) module->mFixSize += (u32)module;
    for (i = 1; i < module->mSectionCount; i++) {
        section = &module->mSections[i];
        if (section->mStart != 0) {
            section->mStart += (u32)module;
        } else if (section->mSize != 0) {
            module->mBssSection = (u8)i;
            section->mStart = (u32)bss;
        }
    }
    for (import = module->mImports; import < (OSImport*)((u32)module->mImports + module->mImportSize); import++) {
        import->mRelocations = (OSRelocation*)((u32)import->mRelocations + (u32)module);
    }
    if (module->mPrologSection != 0) module->mProlog += SECTION_START(&module->mSections[module->mPrologSection]);
    if (module->mEpilogSection != 0) module->mEpilog += SECTION_START(&module->mSections[module->mEpilogSection]);
    if (module->mUnresolvedSection != 0) module->mUnresolved += SECTION_START(&module->mSections[module->mUnresolvedSection]);
    if (gModuleNames != 0) module->mName += gModuleNames;

    Relocate(NULL, module);
    for (other = gModules.mHead; other != NULL; other = other->mNext) {
        Relocate(module, other);
        if (other != module) Relocate(other, module);
    }
    if (fixed) {
        for (import = module->mImports; import < (OSImport*)((u32)module->mImports + module->mImportSize); import++) {
            if (import->mId == 0 || import->mId == module->mId) {
                module->mImportSize = (u32)import - (u32)module->mImports;
                break;
            }
        }
    }
    memset(bss, 0, module->mBssSize);
    ModuleLinked(module);
    return 1;
}

s32 OSLink(OSModule* module, void* bss) {
    return Link(module, bss, 0);
}

void OSInitModules(void) {
    gModules.mHead = gModules.mTail = NULL;
    gModuleNames = 0;
}
