#include "Engine/BootPager.h"
#include "Game/Boot.h"
#include "Sdk/AR.h"
#include "Sdk/VM.h"

/* Main, and the memory the game's module lies in. */

enum { kPagedAt = 0x7F000000, kPagedSize = 0xA7C000 };

void fn_80006954(void) {
}

s32 BootMain(void) {
    GameBoot();
    return LoadGameModule();
}

s32 fn_8000697C(void* pixels, void* (*get)(u32 size), void (*release)(void* memory)) {
    return 0;
}

void fn_80006984(void) {
    VMStoreAll();
}

void* fn_800069A4(u32 size) {
    return (void*)kPagedAt;
}

void fn_800069AC(void) {
    VMSetup(0x1A0000, ARGetBaseAddress() + 0x580000, kPagedSize);
    VMSetPolicy(1);
    VMAramFree();
    VMAlloc(kPagedAt, kPagedSize);
}

void fn_800069FC(void) {
}

s32* fn_80006A00(s32* x) {
    return x;
}

void fn_80006A04(void) {
}
