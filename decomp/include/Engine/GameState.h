#ifndef ENGINE_GAMESTATE_H
#define ENGINE_GAMESTATE_H

#include "types.h"

typedef struct StageDisks {
    s32 mName;                      /* 0x0  hash of the stage's name */
    s32 mDisks;                     /* 0x4  bit 0: disk 1 has it, bit 1: disk 2 */
} StageDisks;

enum { kWeaponSlots = 36, kItemSlots = 48 };

/* Counts of what somebody has. -1: hasn't got this one */
typedef struct Belongings {
    s16 mAmmo[kWeaponSlots];        /* 0x00 */
    s16 mAmmoMost[kWeaponSlots];    /* 0x48 */
    s16 mItems[kItemSlots];         /* 0x90 */
    s16 mItemsMost[kItemSlots];     /* 0xF0 */
} Belongings;

/* What the game keeps about a play: its scripts read and write it by offset (Engine/Script.h), and so does the C code. A save holds
   all of it. Fill in a field where the padding is when you know one. */
typedef struct GameState {
    s16 x00_;                       /* 0x000  the title menu counts it up and down with the secrets (Game/TitleMenu.c) */
    u8 x02_[4];
    s16 x06_;                       /* 0x006  which clothes Meryl wears (Game/MerylAlly.c) */
    u8 x08_[2];
    s16 x0a_;                       /* 0x00A  bits 0, 4 and 6 choose a save's icon; the secrets a finished play opened (a guess) */
    s16 mFlags;                     /* 0x00C */
    u8 x0e_[2];
    s32 x10_;                       /* 0x010  an option that a save brings back (Game/CardMenu.c) */
    u8 x14_[4];
    s16 mDifficulty;                /* 0x018  -1 (a guess), 10, 20, 30, 40, 50 */
    s16 mCodecChoice;               /* 0x01A  the answer that the player chose on the codec, -1: none */
    s16 mScreenX, mScreenY;         /* 0x01C  ScreenSetOffset: where the picture sits on the television */
    char mPlaceName[0x10];          /* 0x020  guess: goes with the stage's name */
    char mAreaName[0x10];           /* 0x030  "area01a" */
    char mArguments[2][0x10];       /* 0x040  the load command's "a" */
    s32 mDogTags[32];               /* 0x060  bits of those that Snake has (Game/DogTags.c) */
    s32 mStage;                     /* 0x0E0  hash of its name */
    s32 mMap;                       /* 0x0E4 */
    s32 mStagesBefore[4];           /* 0x0E8  the last one first */
    s32 mStageBefore;               /* 0x0F8  mStagesBefore[0] again */
    s32 mStart[3];                  /* 0x0FC  where Snake starts */
    s32 x108_;                      /* 0x108 */
    s32 mPlace[3];                  /* 0x10C  a guess: where Snake is */
    s16 mFacing;                    /* 0x118  guess: Snake's */
    s16 x11a_;                      /* 0x11A  what Snake does with somebody: 0x13, 0x14, 0x16 (Game/MerylAllyMoves.c) */
    u8 x11c_[2];
    s16 mLife;                      /* 0x11E  Snake's */
    s16 mMaxLife;                   /* 0x120 */
    s16 mAir;                       /* 0x122  how long Snake can stay under water (a guess), */
    s16 mMaxAir;                    /* 0x124  and how long at most */
    s16 x126_;                      /* 0x126 */
    s16 mWeapon;                    /* 0x128 */
    s16 mItem;                      /* 0x12A */
    s16 mHasCold;                   /* 0x12C  1: Snake sneezes (Game/SnakeCold.c), */
    s16 x12e_;                      /* 0x12E  frames he stands still before he does; 120: he is in the spray of a fire extinguisher */
    s32 x130_;                      /* 0x130 */
    s32 mColdSince;                 /* 0x134  mFrames then */
    s16 x138_;                      /* 0x138  bit 0 goes when a retry starts */
    s16 mLastWeapon;                /* 0x13A  what the quick change takes up again (Game/QuickChange.c), 0: nothing */
    s16 mLastItem;                  /* 0x13C */
    s16 x13e_;                      /* 0x13E */
    s16 x140_;                      /* 0x140 */
    u8 x142_[2];
    s16 mGripMost[3];               /* 0x144  how long Snake can hang by his hands, by level */
    u8 x14a_[2];
    s16 mGripMost2[3];              /* 0x14C  the same two while his status hasn't the bit 0x2000000000 */
    u8 x152_[2];
    s16 mGripCount;                 /* 0x154  what he practised: 100 and 200 are the next levels */
    s16 mGripCount2;                /* 0x156 */
    s16 x158_;                      /* 0x158  Psycho Mantis has something to say about this one, */
    u8 x15a_[4];
    s16 mSaves;                     /* 0x15E  how often the game was saved */
    s32 mFrames;                    /* 0x160  how long the play lasts */
    u8 x164_[4];
    s16 x168_;                      /* 0x168  a retry keeps this and the next ones */
    s16 x16a_;                      /* 0x16A  this one */
    s16 x16c_;                      /* 0x16C  one more when Ocelot is beaten (a guess: the kills) */
    s16 x16e_;                      /* 0x16E */
    u8 x170_[0x10];
    s16 x180_;                      /* 0x180 */
    s16 x182_;                      /* 0x182  one more for each wolf dog that is beaten (Game/WolfDogsActs.c) */
    Belongings mUsual;              /* 0x184  a guess: when it is used */
    Belongings mOwn;                /* 0x2D4  Snake's */
    s16 mTakenAmmo[kWeaponSlots];   /* 0x424  mOwn's while the enemy has it */
    s16 mTakenItems[kItemSlots];    /* 0x46C */
    s32 mCameraEye[3];              /* 0x4CC  what the first view shows, whole millimeters */
    s32 mCameraTarget[3];           /* 0x4D8 */
    s32 mCameraPitch;               /* 0x4E4 */
    s32 mCameraYaw;                 /* 0x4E8 */
    s32 x4ec_;                      /* 0x4EC */
    s16 mCodecFrequency;            /* 0x4F0  14000 to 14199: 140.00 to 141.99 */
    s16 x4f2_;                      /* 0x4F2  counts the stages entered (a guess), for WatcherRecord.mWhen */
    u8 mWatchers[0x1080];           /* 0x4F4  96 WatcherRecords (Game/Watcher.h) */
    s16 x1574_;                     /* 0x1574  for how many of x4f2_ a record holds */
    s16 x1576_;                     /* 0x1576  the record written last */
    u8 x1578_[4];
    u8 x157c_[0x2C];                /* 0x157C  what GameStateNewGame leaves alone */
    s32 x15a8_[2];                  /* 0x15A8  the first: bits of the marks on the map that are shown (Game/MapModel.c, a guess) */
    s16 x15b0_;                     /* 0x15B0  how far the story has got (a guess) */
    s16 x15b2_;                     /* 0x15B2  kept by GameStateNewGame */
    s16 x15b4_, x15b6_;             /* 0x15B4 */
    s16 x15b8_[4];                  /* 0x15B8 */
    u8 x15c0_[4];
    s32 x15c4_;                     /* 0x15C4 */
    s32 x15c8_;                     /* 0x15C8  0 when Snake has eaten item 24 (Game/ItemWindow.c) */
    s32 x15cc_;                     /* 0x15CC  not 0: Snake may be in the box (Game/LoneGuard.c, a guess) */
    s32 x15d0_;                     /* 0x15D0  frames that a guard of Game/WatcherActor.c is in the box 0x8E42A8 */
    s32 x15d4_;                     /* 0x15D4  flags; 0x10: see fn_7F13AE54 (Game/Watcher.h) */
    u8 x15d8_[2];
    s16 x15da_;                     /* 0x15DA  Meryl's end depends on it (Game/MerylMoves.c): from 126 on another one */
    s16 x15dc_;                     /* 0x15DC  Game/Baker.c: 1: he died though Ocelot isn't beaten */
    u8 x15de_[6];
    s32 mFloorsOpen[48];            /* 0x15E4  not 0: the map shows this floor (Game/MapModel.c) */
    StageDisks mStageDisks[150];    /* 0x16A4 */
    s32 mFrost;                     /* 0x1B54  how far the frost on the screen has got, 0 to 3600 (Game/ScreenFrost.c, a guess) */
    s32 mFootprintsGone;            /* 0x1B58  Game/Footprints.c: how many of the trail have faded */
    s16 mNeededDisks;               /* 0x1B5C  mDisks of the stage being loaded */
    s16 x1b5e_;                     /* 0x1B5E  Escort.mState (Game/Escort.c), for the scripts */
    s16 x1b60_;                     /* 0x1B60  and about this one */
    s16 x1b62_;                     /* 0x1B62  1: the jail's fight goes on after its first words (7F0AD9A0) */
} GameState;
CHECK_OFFSETOF(GameState, mStage, 0xE0);
CHECK_OFFSETOF(GameState, mStart, 0xFC);
CHECK_OFFSETOF(GameState, mWeapon, 0x128);
CHECK_OFFSETOF(GameState, mOwn, 0x2D4);
CHECK_OFFSETOF(GameState, mCameraEye, 0x4CC);
CHECK_OFFSETOF(GameState, x157c_, 0x157C);
CHECK_OFFSETOF(GameState, x15dc_, 0x15DC);
CHECK_OFFSETOF(GameState, mStageDisks, 0x16A4);
CHECK_OFFSETOF(GameState, mNeededDisks, 0x1B5C);
CHECK_OFFSETOF(GameState, x15b2_, 0x15B2);
CHECK_SIZEOF(GameState, 0x1B64);

enum { kScriptVarsSize = 0x1C00 };

extern GameState* gState;           /* 7F493638  now */
extern GameState* gStateSaved;      /* 7F49363C  at the last checkpoint: where a retry goes on */
extern u8* gScriptVars;             /* 7F493640  the scripts' own variables, now */
extern u8* gScriptVarsSaved;        /* 7F493644 */

void GameStateClear(void);                          /* 7F3C6BB4 */
void GameStateNewGame(void);                        /* 7F3C6C00  clears the most of it */
void GameStateSave(void);                           /* 7F3C6C98 */
void GameStateRestore(void);                        /* 7F3C6CF4 */
void GameStateSaveField(void* field, s32 size);     /* 7F3C6D50  a part of gState into gStateSaved */
void* GameStateSavedField(void* field);             /* 7F3C6D94  where gStateSaved has a part of gState */
GameState* GameStateSaved(void);                    /* 7F3C74A8 */
u8* ScriptVarsSaved(void);                          /* 7F3C74B8 */

extern s32 lbl_8059F24C;            /* bit 0: hides the mist and gives the reflections lights of their own (special goggles, a guess) */

s32 PlayHasStopped(void);           /* 7F01F590  Game/GameTask.c */

#endif
