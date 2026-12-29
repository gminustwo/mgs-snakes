#define DVD_BOOL u8         /* the module's: see Sdk/DVD.h */
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Actor.h"
#include "Game/ActorTable.h"
#include "Game/EventTrap.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/Stage.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"

/* The script's commands for the game itself: making actors, sending messages, traps, and going to another stage. */

/* What a load command asks for. The game has its stages on two disks: when the wrong one is in, it goes to a stage that asks for the other
 * one ("disk1", "disk2") and remembers this until that calls "load" with "p". */
typedef struct StageLoad {
    char mName[8];                  /* 0x00 */
    char mArguments[4][8];          /* 0x08  "a": only two are used */
    s32 mArgumentCount;             /* 0x28 */
    s32 mStart[4];                  /* 0x2C  "p" */
    s32 mHow;                       /* 0x3C  "s" */
    char mReturn[8];                /* 0x40  "r" */
    s32 mScript;                    /* 0x48  "c" */
    s32 mMap;                       /* 0x4C  "m" */
    u8 mHasArguments;               /* 0x50 */
    u8 mHasScript;                  /* 0x51 */
    u8 mForce;                      /* 0x52  "g": also while Snake is dead (a guess) */
    u8 mHasMap;                     /* 0x53 */
    u8 mIsPlain;                    /* 0x54  no "n", or it is 0 */
    u8 mHasStart;                   /* 0x55 */
    u8 mHasReturn;                  /* 0x56 */
    u8 mHasHow;                     /* 0x57 */
    u8 mDisks;                      /* 0x58  "d": bit 0 for disk 1, bit 1 for disk 2 */
    u8 x59_[3];
} StageLoad;
CHECK_SIZEOF(StageLoad, 0x5C);

extern StageLoad gStageLoads[2];    /* 80556718  the one put off, the one that asks for the disk */

typedef void* (*NewActorFunc)(s32 name, s32 map);
typedef s32 (*GameFunc)(void);


s32 lbl_7F46FBB0 = 1;               /* 0 (a guess: 1): how it goes back to the "r" stage */

s32 StageTextCommand(char* at) {
    ScriptNextString();
    return 0;
}

/* -1: not on the list */
static s32 StageDisksFor(const char* name) {
    StageDisks* list;
    s32 disks = -1;
    s32 hash, i;

    list = gState->mStageDisks;
    hash = NameHash(name);
    for (i = 0; i < 150; i++) {
        if (hash == list[i].mName) {
            disks = list[i].mDisks;
            break;
        }
    }
    return disks;
}

static void StageLoadRead(StageLoad* load, const char* name) {
    char* text;

    memset(load, 0, sizeof(StageLoad));
    if (ScriptFind('a')) {
        do {
            text = ScriptString(ScriptMore());
            if (text != NULL && load->mArgumentCount <= 1) {
                strcpy(load->mArguments[load->mArgumentCount], text);
                load->mArgumentCount++;
            }
        } while (text != NULL);
        load->mHasArguments = 1;
    }
    if (ScriptFind('g')) {
        load->mForce = 1;
    }
    if (name != NULL) {
        strcpy(load->mName, name);
    }
    if (ScriptFind('m')) {
        load->mMap = ScriptNextNumber();
        load->mHasMap = 1;
    }
    if (ScriptFind('p')) {
        ScriptNextVector(load->mStart);
        load->mHasStart = 1;
    }
    if (ScriptFind('s')) {
        load->mHow = ScriptNextNumber();
        load->mHasHow = 1;
    }
    if (!ScriptFind('n')) {
        load->mIsPlain = 1;
    } else if (ScriptMore() && ScriptNextNumber() == 0) {
        load->mIsPlain = 1;
    }
    if (ScriptFind('r')) {
        strcpy(load->mReturn, ScriptNextString());
        load->mHasReturn = 1;
        if (ScriptMore()) {
            lbl_7F46FBB0 = 1;
        }
    }
    if (ScriptFind('c')) {
        load->mScript = ScriptNextNumber();
        load->mHasScript = 1;
    }
    if (ScriptFind('d')) {
        load->mDisks = ScriptNextNumber();
    }
}

static s32 StageLoadStart(StageLoad* load) {
    s32 i;

    StageArgumentsClear();
    if (load->mHasArguments) {
        for (i = 0; i < load->mArgumentCount; i++) {
            char* text = load->mArguments[i];

            if (text != NULL && i <= 1) {
                StageArgumentSet(i, text);
            }
        }
    }
    if (PlayHasStopped()) {
        if (!(gPlayStop & 0x80)) {
            return 0;
        }
        if (load->mForce) {
            PlayStopForLoad();
            gPlayStop &= ~0x80;
        } else {
            return 0;
        }
    }
    if (load->mName[0] == '\0') {
        gStageLoad = 1;
    } else {
        s32* before = gState->mStagesBefore;

        memmove(&before[1], before, 3 * sizeof(s32));
        gState->mStageBefore = gState->mStagesBefore[0] = gState->mStage;
        StageNameSet(gState->mStage, load->mName);
        if (load->mHasMap) {
            gState->mMap = load->mMap;
        }
        if (load->mHasStart) {
            gState->mStart[0] = load->mStart[0];
            gState->mStart[1] = load->mStart[1];
            gState->mStart[2] = load->mStart[2];
        }
        if (load->mHasHow) {
            gStageLoad = load->mHow;
            if (gStageLoad != 0) {
                gStageLoad |= 0x80;
            }
        } else {
            gStageLoad = 1;
        }
    }
    if (load->mIsPlain) {
        gStageLoad |= 0x10;
    }
    if (load->mHasReturn) {
        StageReturnSet(load->mReturn);
    }
    if (load->mHasScript) {
        ScriptSetName(load->mScript);
    }
    return 0;
}

s32 StageLoadAgain(void) {
    return StageLoadStart(&gStageLoads[0]);
}

void StageLoadForget(void) {
    memset(gStageLoads, 0, sizeof(gStageLoads));
}

/* Goes to the stage that asks for the other disk, and this one is put off. */
static s32 StageLoadAskDisk(const StageLoad* load, s32 disk) {
    StageLoad* ask;

    gStageLoads[0] = *load;
    ask = &gStageLoads[1];
    memset(ask, 0, sizeof(StageLoad));
    sprintf(ask->mName, "disk%d", disk);
    return StageLoadStart(ask);
}

static s32 DiskFor(s32 disks) {
    switch (disks) {
    default:
        return 1;
    case 2:
        return 2;
    }
}

/* 0: disk 1 is in, 1: disk 2 */
static s32 DiskInDrive(void) {
    DVDDiskID disk;

    disk = *fn_8004DB8C();
    for (disk.mDisk = 0; disk.mDisk < 2; disk.mDisk++) {
        if (DVDCompareDiskID(&disk, DVDGetCurrentDiskID())) {
            return disk.mDisk;
        }
    }
    return 0;
}

s32 StageLoadCommand(char* at) {
    StageLoad load;
    char* name;
    s32 disk = DiskInDrive();

    if (ScriptFind('p')) {
        StageLoadAgain();
        return 0;
    }
    name = ScriptNextString();
    StageDisksFor(name);
    StageLoadRead(&load, name);
    gState->mNeededDisks = load.mDisks;
    if (load.mDisks != 0 && !(load.mDisks & (1 << disk))) {
        s32 needed = DiskFor(load.mDisks);

        return StageLoadAskDisk(&load, needed);
    }
    return StageLoadStart(&load);
}

/* Makes an actor: what its maker is called, then the name it gets. */
s32 ActorCommand(char* at) {
    NewActorFunc make = (NewActorFunc)ActorTableFind(ScriptNextNumber());
    s32 name, map, current;

    if (make == NULL) {
        return -1;
    }
    name = ScriptNextNumber();
    map = gActorMap;
    current = gCurrentMap;
    make(name, map);
    gActorMap = map;
    gCurrentMap = current;
    return 0;
}

/* Calls a function of the game, for its result. */
s32 CommandCommand(char* at) {
    GameFunc func = (GameFunc)ActorTableFind(ScriptNextNumber());
    s32 current;

    if (func == NULL) {
        return -1;
    }
    current = gCurrentMap;
    gScript.mResult = func();
    gCurrentMap = current;
    return 0;
}

s32 MessageCommand(char* at) {
    s32 words[16];
    Message message;
    s32* word;
    s32 count;
    message.mTo = ScriptNextNumber();
    word = message.mWords = words;
    count = 0;
    while (ScriptMore()) {
        *word++ = ScriptNextNumber();
        count++;
    }
    message.mWordCount = count;
    return MessageSend(&message) >> 31;
}

s32 MapCommand(char* at) {
    return 0;
}

#define TRAP_LIST(list)                                                                         \
    for (i = 0; ScriptMore();) {                                                                \
        trap.list[1 + i++] = ScriptNextNumber();                                                \
        if (i == 3) {                                                                           \
            break;                                                                              \
        }                                                                                       \
    }                                                                                           \
    trap.list[0] = i

s32 TrapCommand(char* at) {
    EventTrap trap __attribute__((aligned(16)));
    u16 options, conditions;
    s32 i;

    trap.mName = ScriptNextNumber();
    trap.mEvent = ScriptNextNumber();
    trap.mMessage = ScriptNumber('m', 0x88DD18);
    trap.mMap = MapsGrounds(gActorMap);
    trap.mDelay = ScriptNumber('d', 0);
    options = 0;
    conditions = 0;
    if (trap.mEvent == 0x3F) {
        trap.mEvent = 0x3F;
    }
    if (ScriptFind('a')) {
        conditions |= kTrapA;
    }
    if (ScriptFind('d')) {
        conditions |= kTrapDirection;
        for (i = 0; ScriptMore();) {
            trap.mDirection[i] = ScriptNextNumber();
            trap.mRange[i] = ScriptNextNumber();
            i++;
            if (i == 3) {
                break;
            }
        }
        trap.mDirections = i;
    }
    if (ScriptFind('b')) {
        conditions |= kTrapButton;
        TRAP_LIST(mButtons);
        trap.mHold = 0;
        if (ScriptFind('H')) {
            trap.mHold = ScriptNextNumber();
        }
    } else if (ScriptFind('k')) {
        conditions |= kTrapButton;
        for (i = 0; ScriptMore();) {
            u16 bit = ScriptNextNumber();
            s32 k;

            for (k = 0; k < kButtons; k++) {
                if (bit == gButtonBits[k]) {
                    break;
                }
            }
            if (k == kButtons) {
                k = -1;
            }
            trap.mButtons[1 + i++] = k;
            if (i == 3) {
                break;
            }
        }
        trap.mButtons[0] = i;
        trap.mHold = 0;
        if (ScriptFind('H')) {
            trap.mHold = ScriptNextNumber();
        }
    }
    if (ScriptFind('s')) {
        conditions |= kTrapStance;
        TRAP_LIST(mStances);
    }
    if (ScriptFind('i')) {
        conditions |= kTrapItem;
        TRAP_LIST(mItems);
    }
    if (ScriptFind('w')) {
        conditions |= kTrapWeapon;
        TRAP_LIST(mWeapons);
    }
    if (ScriptFind('L')) {
        conditions |= kTrapLength;
        trap.mLength = ScriptNextNumber();
    }
    if (ScriptFind('c')) {
        options |= kTrapOnce;
    }
    if (ScriptFind('I')) {
        options |= kTrapOption4;
    }
    if (ScriptFind('A')) {
        options |= kTrapOption8;
    }
    if (ScriptFind('e')) {
        s32 kind;
        void* code;

        ScriptRead(ScriptMore(), &kind, &code);
        trap.mCode = code;
    } else if (ScriptFind('p')) {
        options |= kTrapCalls;
        trap.mCode = (void*)ScriptNextNumber();
    }
    trap.mOptions = options;
    trap.mConditions = conditions;
    trap.x16_ = 0;
    fn_7F0FFD60(&trap, at);
    return 0;
}

/* The stage once more. */
s32 RestartCommand(char* at) {
    if (PlayHasStopped()) {
        return 0;
    }
    gStageLoad = 0x40;
    if (ScriptFind('s')) {
        gStageLoad |= 0x10;
    }
    return 0;
}

void fn_7F019AC0(void) {
}

static ScriptCommand sCommands[] = {
    {0x3822C7, MessageCommand},          /* mesg */
    {0x082BC9, CommandCommand},          /* command */
    {0x6592A7, ActorCommand},            /* chara */
    {0x3BD490, TrapCommand},             /* trap */
    {0x37C884, StageLoadCommand},        /* load */
    {0x8B3DF5, StageTextCommand},
    {0x01C090, MapCommand},              /* map */
    {0x6BB005, RestartCommand}           /* restart */
};

static ScriptCommands sCommandList = {NULL, 8, sCommands};

void StageCommandsInit(void) {
    fn_7F019AC0();
    ScriptAddCommands(&sCommandList);
}
