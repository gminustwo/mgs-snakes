#include "Engine/Channel.h"
#include "Game/PrimTools.h"

Prim* PrimEnd(Prim* prim) {
    if (prim != NULL) {
        PrimHide(prim);
        PrimFree(prim);
        prim = NULL;
    }
    return prim;
}

u32 ColorPack(u8 r, u8 g, u8 b, u8 a) {
    return r << 24 | g << 16 | b << 8 | a;
}
