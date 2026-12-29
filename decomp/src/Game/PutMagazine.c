#include "Engine/Memory.h"
#include "Game/PutMagazine.h"

/* The actor of the magazines (PutMagazine.h). */

PutMagazines* lbl_80581600;

void MagazineFree(Magazine* magazine) {
    s32 i;

    if (magazine->mObject != NULL) {
        for (i = kMagazineCopies; --i >= 0;) {
            if (magazine->mCopies[i].mMemory[0] != NULL) {
                MeshCopyFree(&magazine->mCopies[i]);
                magazine->mCopies[i].mMemory[0] = NULL;
            }
        }
        ObjectHide(magazine->mObject);
        ObjectFree(magazine->mObject);
        magazine->mObject = NULL;
    }
    TargetEnd(&magazine->mTargets[0]);
    TargetEnd(&magazine->mTargets[1]);
}

void MagazinePageFree(MagazinePage* page) {
    if (page->mObject != NULL) {
        ObjectHide(page->mObject);
        ObjectFree(page->mObject);
        page->mObject = NULL;
        if (page->mMorph != NULL) {
            MeshMorphFree(page->mMorph);
        }
        page->mMorph = NULL;
    }
}

static void PutMagazinesEnd(PutMagazines* self) {
    s32 i;
    Magazine* magazine;

    self->mCount &= ~kNothingMoves;
    self->mDustNext &= ~kNothingMoves;
    self->mPageFlags &= ~kNothingMoves;
    self->x3f4_ &= ~kNothingMoves;
    if (self->mDust2 != NULL) {
        InstancesHide(self->mDust2);
        InstancesFree(self->mDust2);
    }
    if (self->mDust1 != NULL) {
        InstancesHide(self->mDust1);
        InstancesFree(self->mDust1);
    }
    for (i = kPages; --i >= 0;) {
        MagazinePageFree(&self->mPages[i]);
    }
    if (self->mMagazines != NULL) {
        magazine = self->mMagazines;
        for (i = self->mCount; --i >= 0; magazine++) {
            MagazineFree(magazine);
        }
        GV_FreeMemory(self->mMagazines);
    }
    if (self->mSpot.mValue & 0x30000000) {
        CommonSpotRemove(&self->mSpot);
    }
    lbl_80581600 = NULL;
}

static void PutMagazinesUpdate(PutMagazines* self) {
    MagazinesMessages(self);
    if (!(self->mCount & kNothingMoves)) {
        MagazinesUpdate(self);
    }
    if (!(self->mPageFlags & kNothingMoves)) {
        MagazinePagesUpdate(self);
    }
    if (!(self->mDustNext & kNothingMoves)) {
        MagazineDustUpdate(self);
    }
}

static s32 PutMagazinesInit(PutMagazines* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    if (MagazinesFindBoxes(self) != 0) {
        return -1;
    }
    if (MagazinesMake(self, map) != 0) {
        return -1;
    }
    if (MagazinesMakePages(self) != 0) {
        return -1;
    }
    if (MagazinesMakeDust(self, map) != 0) {
        return -1;
    }
    MagazinesMakeSpot(self);
    MagazinesScatterFirst(self);
    lbl_80581600 = self;
    return 0;
}

void* NewPutMagazines(s32 name, s32 map) {
    PutMagazines* self = ActorNew(6, 0x2000, sizeof(PutMagazines), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PutMagazinesUpdate, (ActorFunc)PutMagazinesEnd);
        if (PutMagazinesInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
