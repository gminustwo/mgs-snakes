#include "Game/ClothMemory.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"

/* Nobody is known to set any of these. */

static struct {
    void* x00_; s32 x04_;
    void* x08_; s32 x0c_;
    void* x10_;
    void* x14_; s32 x18_;
    void* x1c_; s32 x20_;
    void* x24_; s32 x28_;
    void* x2c_; s32 x30_;
    void* x34_; s32 x38_;
    void* x3c_; s32 x40_;
    void* x44_; s32 x48_;
    void* x4c_; s32 x50_;
    void* x54_; s32 x58_;
    void* x5c_;
    void* x60_;
    void* x64_;
} sMemory;

static struct {
    Prim* mPrim;
} sPrims;

#define FREE(p)              \
    if (p != NULL) {         \
        GV_FreeMemory(p);    \
    }

void ClothFreeMemory(void) {
    FREE(sMemory.x00_);
    FREE(sMemory.x08_);
    FREE(sMemory.x10_);
    FREE(sMemory.x14_);
    FREE(sMemory.x24_);
    FREE(sMemory.x1c_);
    FREE(sMemory.x2c_);
    FREE(sMemory.x34_);
    FREE(sMemory.x3c_);
    FREE(sMemory.x44_);
    FREE(sMemory.x4c_);
    FREE(sMemory.x54_);
    FREE(sMemory.x5c_);
    FREE(sMemory.x60_);
    FREE(sMemory.x64_);
}

void ClothDeletePrim(void) {
    if (sPrims.mPrim != NULL) {
        PrimDelete(sPrims.mPrim);
    }
}
