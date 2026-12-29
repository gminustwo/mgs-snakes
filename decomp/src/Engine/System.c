#include "Engine/System.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/MemoryMap.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Resident.h"
#include "Engine/Resource.h"

static ActorListEnd sSystem;                /* an actor without a family: the first to run in every frame */
s32 gFrames;

extern const s32 lbl_7F46B404;              /* the size of the stage's */

void fn_800069FC(void);
void fn_80006A04(void);

void fn_7F3C8758(void) {
}

void HeapsInit(void) {
    void* start = gMainHeapStart;

    HeapsClear();
    fn_7F3C8758();
    HeapInit(kHeapMain, 0, start, gMainHeapSize);
    HeapInit(kHeapStage, 0, gStageHeapStart, lbl_7F46B404);
}

void SystemMessagesClear(void) {
    MessagesClear();
}

void SystemReset(void) {
    ResourceClearAgain();
    HeapsInit();
    ResidentLoad();
    ResidentFarLoad();
}

void SystemUpdate(void* self) {
    gFrames++;
    PadsUpdate();
    HeapsFreeNow();
    if (gPause == 0) {
        MessagesDeliver();
    }
}

void SystemInit(void) {
    if (gMemoryStart == NULL) {
        MemoryMapInit();
    }
    ResidentClear();
    ResidentFarClear();
    SystemReset();
    ResourceClearLoaders();
    ActorListsInit();
    ResourceClear();
    PadsInit();
    ActorAdd(0, &sSystem, NULL);
    ActorSetGroups(&sSystem, 1);
    ActorSetFlags(&sSystem, 0x8000);
    ActorSetFuncs(&sSystem, SystemUpdate, NULL);
    gFrames = 0;
    fn_800069FC();
    fn_80006A04();
}
