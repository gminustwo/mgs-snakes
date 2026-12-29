#include "Engine/Display.h"
#include "Game/GameTask.h"
#include "Game/MemoryCard.h"
#include "Game/Motion.h"
#include "Game/SoundRules.h"
#include "Sound/Driver.h"
#include "Sound/Playing.h"
#include "types.h"
#include "Engine/Actor.h"
#include "Engine/ByteOrder.h"
#include "Engine/MemoryMap.h"
#include "Engine/Prim.h"
#include "Engine/Resident.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Thread.h"
#include "Engine/gcn_dgd.h"
#include "Game/DataRead.h"
#include "Game/MapLoad.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* The game's entry: a thread of its own that sets everything up and then runs the actors frame after frame. */

extern s32 lbl_8054A180;            /* the arguments of main, kept but not used */
extern s32 lbl_8054A184;

void fn_8000D478(void);

void fn_7F0FEDB8(void* r3);
void fn_80007190(void);
void fn_80007180(void);
void GameMain(s32 count, char** arguments);

void main(void) {
    char* arguments = NULL;

    GameMain(0, &arguments);
}

void fn_7F00811C(void) {
}

/* What is left of a debugging aid: follows the chain of stack frames and does nothing with it. */
void fn_7F008120(void) {
    u32* frame;
    u32 i = 0;

    frame = (u32*)OSGetStackPointer();
    while (frame != NULL && (u32)frame != 0xFFFFFFFF && i++ < 16) {
        frame = (u32*)*frame;
    }
}

static void GameThread(void) {
    s32 i;

    MusicClear();
    for (i = 0; i < lbl_8054A184; i++) {
    }
    fn_7F0FEDB8(gMainHeapStart);
    SystemInit();
    DataFilesInit();
    DrawInit();
    MapFilesInit();
    fn_8004BCB0();
    MusicInit();
    fn_8004EEAC(fn_7F39B184());
    SoundRulesInit();
    fn_7F396E64();
    fn_7F396F84(1);
    ScriptInit();
    fn_7F10F5E0();
    GameTaskInit();
    ResidentMark();
    ResidentFarMark();
    PrimDrawInit();
    fn_7F2EAF78();
    CardsInit();
    fn_80007190();
    rand();
    for (;;) {
        fn_80007180();
        ActorsRun();
    }
}

void GameMain(s32 count, char** arguments) {
    u8 stack[0x6000];

    lbl_8054A184 = count;
    lbl_8054A180 = (s32)arguments;
    ByteOrderSet(1);
    fn_8000DA28("MGS2MAIN", (void (*)(s32, void*))GameThread, 0x12, stack, sizeof(stack), NULL);
    for (;;) {
        fn_8000D478();
    }
}
