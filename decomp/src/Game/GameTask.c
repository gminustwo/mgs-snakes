#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Prim.h"
#include "Engine/Resident.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/gcn_dgd.h"
#include "Game/ActorTable.h"
#include "Game/AimTarget.h"
#include "Game/BoxSweep.h"
#include "Game/Camera.h"
#include "Game/Caption.h"
#include "Game/ChannelTextures.h"
#include "Game/Control.h"
#include "Game/Font.h"
#include "Game/GameOver.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/MoviePlayer.h"
#include "Game/PadVibration.h"
#include "Game/Picture.h"
#include "Game/Radar.h"
#include "Game/ScriptEvents.h"
#include "Game/Situation.h"
#include "Game/SnakeReset.h"
#include "Game/SoundPlace.h"
#include "Game/Spots.h"
#include "Game/Stage.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Game/Target.h"
#include "Game/Texts.h"
#include "Game/ZoneDoor.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Driver.h"

/* The game's main actor and the script commands that go with it. */

enum {                              /* sounds and music, guesses from where they are used */
    kSoundPause = 0x1FFFF01, kSoundGoOn = 0x1FFFF02, kSoundPauseEnd = 0x1FFFF03, kSoundPauseByScript = 0x1FFFF0B
};

enum {                              /* gStageLoad */
    kLoadStage = 1, kLoadSaves = 0x10, kLoadSameStage = 0x40, kLoadRestores = 0x100, kLoadRetries = 0x200
};

enum { kPauseByPlayer = 2, kPauseByStop = 4 };      /* gPause */

enum { kGameState_NoPause = 1, kGameState_NoClock = 0x4000 };      /* GameState.mFlags */

enum { kScriptOn = 0xE4E, kScriptOff = 0x1C926 };   /* the hashes that the scripts have for them */

typedef struct GameTask {
    ActorListEnd mActor;            /* 0x00  without the part for its children */
    s32 mState;                     /* 0x20  0: a stage starts, 1: it runs */
    s32 mWait;                      /* 0x24  frames until the next one is loaded, 0: not yet */
} GameTask;
CHECK_SIZEOF(GameTask, 0x28);

extern s32 sResetFrames;            /* 80556CA0  how long Start, B and X are held */
extern s32 sResetWasPressed;        /* 80556CA4  the console's button */
extern GameTask sGameTask;          /* 80556CE0 */
extern s32 sMarks[2];               /* 80556D08  this frame's, the last one's */
extern s32 lbl_7F46FBB0;            /* Game/StageCommands.c */
extern s32 lbl_8058094C;

s32 gPadMotors[kPads] = {0, 0, 0, 0};
s32 gPadMotors2[kPads] = {0, 0, 0, 0};
static s32 sMotorAdded[kPads] = {0, 0, 0, 0};
static s32 sMotor2Added[kPads] = {0, 0, 0, 0};

void fn_80006984(void);
void fn_7F105B6C(void);
void fn_7F1C6744(void);
void fn_7F2DF4A4(void);

void StageCommandsInit(void);         /* 7F019AC4 */

static void ClockInit(void);

static void MemoryReset(void) {
    SystemMessagesClear();
    DrawReset();
    ScriptReset();
    MapFilesClear();
    SoundTablesInit();
    fn_7F2DF4A4();
}

static void FilesReset(void) {
    MapFilesReset();
    TexturesReset();
    SystemReset();
    ActorTableClearAgain();
}

static void PadMotorsClear(void);

static void StageEnd(void) {
    RadarClear();
    PadMotorsClear();
    srand(0);
}

static void StageInit(void) {
    ActorTableInit();
    SituationInit();
    ScriptEventsClear();
    AimTargetsInit();
    SpotListsInit();
    ZoneDoorsInit();
    MapsInit();
    ControlsInit();
    PadVibrationsInit();
    NewTargets();
    BoxSwitcherInit();
    fn_7F105B6C();
    NewCameraWork();
    PadsClear();
    SnakeStageReset();
    StreamsInit();
    UnusedClear();
    lbl_80556CAC = 0;
    NewPictureScreen();
    fn_7F32B560();
    fn_7F1C6744();
    lbl_8058A860 = TextureArchiveTpl(0x573DE0);
    lbl_8058A85C = TextureArchiveTpl(0x1C6F3);
}

static void PauseEnd(void) {
    PauseClear(kPauseByPlayer);
    SoundCommandNow(kSoundPauseEnd);
    SoundCommandNow(kSoundGoOn);
    fn_7F39A0F4(5, 0);
}

static void PauseStart(void) {
    if (!GameStatus(0x200)) {
        SoundCommandNow(kSoundPause);
        PauseSet(kPauseByPlayer);
        fn_7F399F58(1, 0);
    }
}

static void PauseToggle(void) {
    if (!(gPause & ~kPauseByPlayer)) {
        if (!(gPause & kPauseByPlayer)) {
            PauseStart();
        } else {
            PauseEnd();
        }
    }
}

void PadMotorSet(s32 pad, s32 strength) {
    gPadMotors[pad] = strength;
}

void PadMotor2Set(s32 pad, s32 strength) {
    gPadMotors2[pad] = strength;
}

void PadMotorAdd(s32 pad, s32 strength) {
    sMotorAdded[pad] += strength;
}

void PadMotor2Add(s32 pad, s32 strength) {
    sMotor2Added[pad] += strength;
}

static void PadMotorsClear(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gPadMotors[i] = 0;
        gPadMotors2[i] = 0;
        sMotorAdded[i] = 0;
        sMotor2Added[i] = 0;
    }
}

void PlayEnd(void* by) {
    s32 i;

    if (gPlayStop == 0 && gPlayStopWait == 0) {
        gPlayStopWait = 4;
        gPlayStop |= kPlayStopped;
        GameStatusSet(0x80000200);
        HudFlagsSet(0x70008);
        for (i = 0; i < kPads; i++) {
            PadOffInPause(i);
        }
    }
}

void PlayEndAfter(s32 frames) {
    if (frames > 0) {
        gPlayStopWait = frames;
        gPlayStop |= kPlayStopped;
        GameStatusSet(0x80000200);
        HudFlagsSet(0x70008);
    }
}

s32 PlayHasStopped(void) {
    if (!GameStatus(0x80000000) && gPlayStop == 0 && gPlayStopWait == 0) {
        return 0;
    }
    return 1;
}

void PlayOver(void* by) {
    if (gStageLoad == 0 && !(gPlayStop & (kPlayStopped | kPlayIsOver))) {
        PlayEnd(by);
        gPlayStopWait = -1;
        gPlayStop |= kPlayIsOver;
    }
}

void PlayOverContinue(void* by) {
    if ((gPlayStop & (kPlayStopped | kPlayIsOver)) == (kPlayStopped | kPlayIsOver) && !(gPlayStop & kPlayOverGoesOn)) {
        gPlayStop |= kPlayOverGoesOn;
        gPlayStopWait = 2;
    }
}

void PlayStopForLoad(void) {
    s32 i;

    gPlayStopWait = 0;
    gPlayStop |= kPlayStageLoads;
    for (i = 0; i < kPads; i++) {
        PadOnAfterPause(i);
        PadOnByScript(i, 0);
        PadOn(i);
    }
}

void StageReload(s32 returns) {
    char* place;
    char* saved;

    gStageLoad = kLoadStage;
    StageNameSet(gState->mStage, GameStateSavedField(gState->mAreaName));
    place = gState->mPlaceName;
    saved = GameStateSavedField(place);
    if (strcmp(place, saved) != 0) {
        StageReturnSet(saved);
    }
    if (returns) {
        gStageReturns = 1;
    }
}

/* The counts that a retry doesn't set back. */
#define KEEP(field) GameStateSaveField(&gState->field, sizeof(gState->field))

void PlayRetry(s32 title) {
    lbl_8057F918 = 0;
    if (title == 0) {
        PauseClear(0xE);
        SoundCommandNow(kSoundGoOn);
        gState->x158_++;
        gState->x140_ = 0;
        lbl_8058094C = 0;
        KEEP(x140_);
        KEEP(mFrames);
        KEEP(mSaves);
        KEEP(x158_);
        KEEP(x168_);
        KEEP(x16a_);
        KEEP(x16c_);
        KEEP(x16e_);
        KEEP(x15b8_[0]);
        KEEP(x15b8_[1]);
        KEEP(x15b8_[2]);
        KEEP(x15b8_[3]);
        KEEP(x180_);
        KEEP(x1b60_);
        if (gState->mStage != *(s32*)GameStateSavedField(&gState->mStage)) {
            StageReload(0);
        } else {
            gStageLoad = kLoadSameStage;
        }
        gStageLoad |= kLoadRestores | kLoadRetries;
    } else {
        PauseClear(0xE);
        SoundCommandNow(kSoundGoOn);
        gState->mStageBefore = gState->mStage;
        StageNameSet(gState->mStage, "n_title");
        StageReturnSet("r_title");
        StageArgumentsClear();
        gStageLoad = kLoadStage;
        ScriptSetName(0x180720);
    }
}

s32 GameScriptRun(char* code, ScriptArgs* args) {
    return ScriptRun(code, args);
}

s32 GameScriptRunInPlay(char* code, ScriptArgs* args) {
    if (gStageLoad != 0) {
        return 0;
    }
    return ScriptRun(code, args);
}

s32 GameScriptCall(s32 name, ScriptArgs* args) {
    return ScriptCall(name, args);
}

s32 GameScriptCallInPlay(s32 name, ScriptArgs* args) {
    if (gStageLoad != 0) {
        return 0;
    }
    return ScriptCall(name, args);
}

/* The old stage's things go, the new one's files are asked for. 0: not yet, a stream still plays */
static s32 StageChange(void) {
    char name[16];
    s32 loads = 0;

    if (StreamsCount() > 0) {
        return 0;
    }
    fn_8004C788();
    fn_8004C388();
    gVBlanks = 0;
    MemoryReset();
    StageEnd();
    if (!(gStageLoad & kLoadSameStage)) {
        ScriptEventCall(0);
        loads = 1;
        strcpy(name, StageNameGet());
    } else {
        ScriptEventCall(1);
    }
    if (gStageLoad & kLoadSaves) {
        GameStateSave();
    } else if (gStageLoad & kLoadRestores) {
        GameStateRestore();
    }
    if (gStageLoad & kLoadRetries) {
        gState->x138_ &= ~1;
        ScriptEventCall(3);
    }
    if (loads) {
        if (gStageReturns == 1) {
            ResidentBack();
            ResidentFarBack();
            TextKindsClear();
        }
        FilesReset();
        NewMoviePlayer(name);
    }
    PrimMemoryReset();
    ObjectDrawInit();
    fn_7F3B9B88();
    return 1;
}

static s32 StageStart(GameTask* self);
static s32 StageRun(GameTask* self);

static void GameTaskUpdate(GameTask* self) {
    switch (self->mState) {
        case 0:
            if (!StageStart(self)) {
                self->mState = 1;
            }
            break;
        case 1:
            if (self->mWait <= 0) {
                if (!StageRun(self)) {
                    PauseClear(0xE);
                    SoundCommandNow(kSoundGoOn);
                    ActorsEnd(2);
                    self->mWait = 3;
                    lbl_7F4934CC = 0x7FFF0000;
                    if (StreamsCount() > 0) {
                        StreamsStop();
                    }
                }
            } else if (--self->mWait <= 0) {
                if (!StageChange()) {
                    self->mWait = 1;
                } else {
                    self->mState = 0;
                    GameStatusClear(0x10000000);
                }
            }
            TextureArchiveFind(0x382235);
            sResetFrames = PadRaw(0x1600, 1, 0) == 0x1600 ? sResetFrames + 1 : 0;
            if ((u8)OSGetResetButtonState()) {
                sResetWasPressed = 1;
            } else if (sResetWasPressed == 1) {
                sResetFrames = 60;
            }
            break;
    }
    if (!(gPause & 0x1A) && !(gState->mFlags & kGameState_NoClock)) {
        gState->mFrames++;
    }
}

/* One frame. 0: the stage is over. self isn't used */
static s32 StageRun(GameTask* self) {
    s32 i;

    sMarks[1] = sMarks[0];
    sMarks[0] = 0;
    if (!(gState->mFlags & kGameState_NoPause) && !HudFlagsGet(0x80000)) {
        for (i = 0; i < 2; i++) {
            s32 strength = 0;

            if (!GameStatus(0x1000)) {
                strength = gPadMotors[i];
            }
            if (!GameStatus(0x2000)) {
                strength += sMotorAdded[i];
            }
            if (strength >= 0) {
                PadVibrate(i, strength);
            }
            gPadMotors2[i] = 0;
            gPadMotors[i] = 0;
            sMotor2Added[i] = 0;
            sMotorAdded[i] = 0;
        }
        PadVibrate(2, 0);
        PadVibrate(3, 0);
    } else {
        PadsStopMotors();
    }
    lbl_80556E14 = gNoiseStrength;
    gNoiseStrength = 0;
    if (gPlayStopWait != 0) {
        if (gPlayStopWait > 0) {
            PauseClear(0x1F);
            SoundCommandNow(kSoundGoOn);
        }
        gStageLoad = 0;
        if (gPlayStopWait > 0 && --gPlayStopWait == 0) {
            PauseSet(kPauseByStop);
            if (!(gPlayStop & kPlayEventSent)) {
                ScriptEventCall(2);
                gPlayStop |= kPlayEventSent;
            }
            if (!(gPlayStop & kPlayOverShown)) {
                if (NewGameOver(0) != NULL) {
                    gPlayStopWait = -1;
                    gPlayStop |= kPlayOverShown;
                    GameStatusSet(0x4000);
                    CaptionHide();
                } else {
                    ActorsEnd(4);
                    PauseClear(kPauseByStop);
                    gPlayStopWait = 1;
                }
            } else {
                fn_7F2E58D8();
                NewGameOver(1);
            }
        }
        return 1;
    }
    if (gPauseWanted != 0 && !(gPause & ~kPauseByPlayer)) {
        if (gPauseWanted == 1) {
            SoundCommandNow(kSoundPauseByScript);
            PauseSet(kPauseByPlayer);
        } else if (gPauseWanted == 2) {
            PauseEnd();
        }
    }
    if (gStageLoad != 0 && !(gPause & kPauseByPlayer)
        && (!PlayHasStopped() || (PlayHasStopped() && (gPlayStop & kPlayStageLoads)))) {
        gPauseWanted = 0;
        gPauseStays = 0;
        return 0;
    }
    if (!(gPause & ~kPauseByPlayer) && !HudFlagsGet(0x700) && !(gGameStatus & 0xF0000200) && lbl_7F4934CC == 0
        && gPauseWanted == 0 && (gPads[0].mPressed & kPadStart) && (gPauseStays <= 0 || (gPause & kPauseByPlayer))) {
        PauseToggle();
    }
    gPauseWanted = 0;
    if (gPauseStays > 0) {
        gPauseStays--;
    }
    if (!(gPause & kPauseByPlayer) && !(gState->mFlags & kGameState_NoClock)) {
        gState->x108_++;
    }
    return 1;
}

/* Its files are there: runs the script. 1: not yet, a movie plays */
static s32 StageStart(GameTask* self) {
    if (gMovieState == 0) {
        return 1;
    }
    fn_80006984();
    gStageLoad = 0;
    self->mWait = 0;
    gState->mFlags &= ~kGameState_NoClock;
    lbl_7F4934CC = 1;
    StageInit();
    FontSet(2, ScriptFont());
    if (gStageReturns != 0) {
        gStageLoad = lbl_7F46FBB0 != 0 ? kLoadStage : kLoadStage | kLoadSaves;
        gStageReturns = 0;
        lbl_7F46FBB0 = 0;
    }
    gStageNow = gState->mStage;
    ScriptRunMain();
    return 0;
}

void GameTaskInit(void) {
    ActorTableClear();
    StageCommandsInit();
    TextKindsClear();
    gState->mFrames = 0;
    gStageLoad = 0;
    gMovieState = 0;
    gStageReturns = 0;
    sMarks[1] = 0;
    sMarks[0] = 0;
    ClockInit();
    ActorInsert(0, (Actor*)&sGameTask, 0xF0);
    ActorSetFuncs(&sGameTask, (ActorFunc)GameTaskUpdate, NULL);
    MemoryReset();
    FilesReset();
    sGameTask.mState = 0;
    sGameTask.mWait = 0;
    StageNameSet(0, "init");
    StageLoadForget();
    NewMoviePlayer("init");
}

/* Saves the variables named, or everything. */
static s32 SaveVarCommand(char* at) {
    at = ScriptMore();
    if (at == NULL) {
        GameStateSave();
    } else {
        while (*at != 0) {
            at = ScriptSaveVar(at);
        }
    }
    return 0;
}

static s32 SavedVarCommand(char* at) {
    return ScriptSavedVar(ScriptMore());
}

/* An option that is "on" or "off"; nothing without it. */
#define ON_OFF(letter, on, off)                 \
    name = ScriptNumber(letter, 0);             \
    if (name == kScriptOn) {                    \
        on;                                     \
    } else if (name == kScriptOff) {            \
        off;                                    \
    }

/* What the display shows and the player may do. */
static s32 ShowCommand(char* at) {
    s32 name;

    ON_OFF('m', HudFlags2Clear(3), HudFlags2Set(3))
    ON_OFF('g', HudFlags2Clear(8), HudFlags2Set(8))
    ON_OFF('r', HudFlags2Clear(4), HudFlags2Set(4))
    ON_OFF('s', HudFlags2Clear(0x20), HudFlags2Set(0x20))
    ON_OFF('v', HudFlags2Clear(0x80000), HudFlags2Set(0x80000))
    ON_OFF('A', HudFlags2Clear(0x40000), HudFlags2Set(0x40000))
    ON_OFF('p', GameStatus2Clear(0x200), GameStatus2Set(0x200))
    ON_OFF('j', GameStatus2Set(0x80), GameStatus2Clear(0x80))
    ON_OFF('c', GameStatus2Set(0x10), GameStatus2Clear(0x10))
    ON_OFF('d', HudFlags2Clear(0x30000), HudFlags2Set(0x30000))
    ON_OFF('n', HudFlags2Set(0x4000), HudFlags2Clear(0x4000))
    return 0;
}

s32 PadOffCommand(void) {
    GameStatusSet(0x8000000);
    return 0;
}

s32 PadOnCommand(void) {
    GameStatusClear(0x18000000);
    return 0;
}

static s32 Status22SetCommand(char* at) {
    GameStatusSet(0x22000000);
    return 0;
}

static s32 Status22ClearCommand(char* at) {
    GameStatusClear(0x22000000);
    return 0;
}

/* gGameStatus into a variable */
static s32 StatusGetCommand(char* at) {
    ScriptRef ref;

    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, gGameStatus);
    return 1;
}

/* "e": code to run, with "n" there is the "game over" screen at once; "p": a function to call */
static s32 GameOverCommand(char* at) {
    s32 what;

    PlayOver(NULL);
    if (ScriptFind('l') != NULL) {
        gPlayStop |= kPlayOverByL;
    }
    what = ScriptNumber('e', -1);
    if (what != -1) {
        GameScriptRun((char*)what, NULL);
        if (ScriptFind('n') != NULL) {
            NewGameOver(0);
            gPlayStop |= kPlayOverShown;
            gPlayStopWait = 0;
        }
        return 1;
    }
    what = ScriptNumber('p', -1);
    if (what != -1) {
        GameScriptCall(what, NULL);
    }
    return 1;
}

static s32 GameOverContinueCommand(char* at) {
    PlayOverContinue(NULL);
    return 1;
}

static s32 HasStoppedCommand(char* at) {
    return PlayHasStopped();
}

static s32 PauseCommand(char* at) {
    if (PlayHasStopped() || gStageLoad != 0) {
        return 0;
    }
    gPauseWanted = 1;
    return 0;
}

static s32 PauseEndCommand(char* at) {
    if (PlayHasStopped() || gStageLoad != 0) {
        return 0;
    }
    gPauseWanted = 2;
    return 0;
}

static void ClockInit(void) {
    gClock.x0_ = 0;
    gClock.mSecond = 0;
    gClock.mMinute = 0;
    gClock.mHour = 0;
    gClock.mDay = 1;
    gClock.mMonth = 1;
    gClock.mYear = 0;
}
