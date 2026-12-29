#include "Game/BodyTie.h"
#include "Engine/Memory.h"

void BodyTieFree(BodyTie* self) {
    GV_FreeMemory(self);
}

BodyTie* NewBodyTie(Body* body, s32 part, Body* other, s32 otherPart, Vec4* offset) {
    BodyTie* self = GV_AllocMemory(sizeof(BodyTie));

    if (self == NULL) {
        return NULL;
    }
    MemClear(self, sizeof(BodyTie));
    self->mBody = body;
    self->mPart = part;
    self->mOther = other;
    self->mOtherPart = otherPart;
    self->mOffset = offset;
    return self;
}

void BodyTieSet(BodyTie* self, Body* other, s32 otherPart, Vec4* offset) {
    if (other != NULL) {
        self->mOther = other;
    }
    if (otherPart >= 0) {
        self->mOtherPart = otherPart;
    }
    if (offset != NULL) {
        self->mOffset = offset;
    }
    self->mTime = 0;
}
