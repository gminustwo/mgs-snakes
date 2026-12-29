#ifndef GAME_MEMORYCARD_H
#define GAME_MEMORYCARD_H

#include "Engine/GameState.h"
#include "Sdk/CARD.h"

/* A memory card, and how the game's files are written to it (Game/MemoryCard.c). The screens for it are in Game/CardMenu.h. */

/* What kind of file is meant. */
enum {
    kCardGame,                      /* a save */
    kCardPhoto
};

/* What CardRead returns besides the library's numbers. */
enum {
    kCardOtherVersion = 100,        /* it isn't one of this game's saves */
    kCardWrongSum = 101
};

/* What a save begins with. Its name is made from it (CardMakeName). */
typedef struct SaveHead {
    s8 mKind;                       /* 0x00  'g' */
    u8 mDifficulty;                 /* 0x01  GameState.mDifficulty */
    u8 mStory;                      /* 0x02  GameState.x15b0_ */
    u8 x03_;
    u16 mYear;                      /* 0x04 */
    u8 mMonth, mDay;                /* 0x06  from 1 */
    s32 mFrames;                    /* 0x08  how long the play lasts */
    s16 mHasSecrets;                /* 0x0C  1: GameState.x00_ is above 0 */
    s16 x0e_, x10_;
    u8 x12_[2];
} SaveHead;
CHECK_SIZEOF(SaveHead, 0x14);

/* The play itself. Both parts are scrambled. */
typedef struct SaveData {
    GameState mState;               /* 0x0000 */
    s8 mMark;                       /* 0x1B64  0xAA */
    s32 mVersion;                   /* 0x1B68  gScriptVersion */
    u8 mMark2;                      /* 0x1B6C  0x55 */
    u8 mSeed[4];                    /* 0x1B6D  for the scrambling */
    u8 mSum[4];                     /* 0x1B71  of both parts */
    u8 mVars[kScriptVarsSize];      /* 0x1B75  the scripts' own variables */
} SaveData;
CHECK_OFFSETOF(SaveData, mVars, 0x1B75);
CHECK_SIZEOF(SaveData, 0x3778);

/* What every file begins with: what the console's own menu shows of it. */
typedef struct CardCover {
    char mTitle[0x20];              /* 0x0000 */
    char mComment[0x20];            /* 0x0020 */
    u8 mBanner[0x1800];             /* 0x0040  96 x 32, 16 bits */
    u8 mIcon[0x400];                /* 0x1840  32 x 32, 8 bits */
    u8 mPalette[0x200];             /* 0x1C40 */
} CardCover;
CHECK_SIZEOF(CardCover, 0x1E40);

typedef struct Card {
    s8 mSlot;                       /* 0x00000  0, 1; -1: none chosen yet */
    s8 mIsThere[2];                 /* 0x00001  1: there is a card in this slot */
    u8 x03_[2];
    s8 mHasRoom;                    /* 0x00005  for a new file */
    s8 mIsFound[kCardMostFiles];    /* 0x00006  1: this entry of mFiles is used */
    CARDStat mFiles[kCardMostFiles];        /* 0x00088  "p12PHOTO 003": a letter for the kind of file, how far the story was, the title */
    SaveHead mHeads[kCardMostFiles];        /* 0x0361C  a guess: nothing here touches them */
    s8 mCount;                      /* 0x04008  files */
    s8 mFound;                      /* 0x04009  the same */
    s8 mChosen;                     /* 0x0400A  mCount: a new one */
    s8 x400b_;                      /* 0x0400B  not 0: nothing can be chosen (a guess) */
    u8 mWasRemoved;                 /* 0x0400C  1: taken out while something was done with it, which then stops */
    s8 mMounted;                    /* 0x0400D  the slot that is in use */
    s8 mIsMounted;                  /* 0x0400E */
    s8 mHasBlocks;                  /* 0x0400F  enough of them are free */
    s32 mFreeBytes;                 /* 0x04010 */
    s32 mFreeFiles;                 /* 0x04014 */
    u64 mSerial;                    /* 0x04018  to see whether it is still the same card */
    char mSaveName[kCardNameSize];  /* 0x04020 */
    CARDFileInfo mFile;             /* 0x04040 */
    CARDStat mStatus;               /* 0x04054  mFile's */
    s8 mIsOpen;                     /* 0x040C0  1: it was there, -1: it is new, or closed again */
    u32 mSectorSize;                /* 0x040C4 */
    s32 mSectors;                   /* 0x040C8  the file's without the cover, which has one */
    void* mData;                    /* 0x040CC  a photo to write or to read into */
    u8 x40d0_[0x10];
    SaveHead mHead;                 /* 0x040E0  the save from here on: 0x37A0 bytes */
    u8 x40f4_[0xC];
    SaveData mSave;                 /* 0x04100 */
    u8 x7878_[8];
    s16 mResults[2];                /* 0x07880  of each slot: kCardReady and the others */
    u8 x7884_[0x1C];
    CardCover mCover;               /* 0x078A0 */
    u8 mWork[kCardWorkSize];        /* 0x096E0  the library's */
} Card;
CHECK_OFFSETOF(Card, mFiles, 0x88);
CHECK_OFFSETOF(Card, mCount, 0x4008);
CHECK_OFFSETOF(Card, mSaveName, 0x4020);
CHECK_OFFSETOF(Card, mIsOpen, 0x40C0);
CHECK_OFFSETOF(Card, mData, 0x40CC);
CHECK_OFFSETOF(Card, mHead, 0x40E0);
CHECK_OFFSETOF(Card, mSave, 0x4100);
CHECK_OFFSETOF(Card, mResults, 0x7880);
CHECK_OFFSETOF(Card, mWork, 0x96E0);
CHECK_SIZEOF(Card, 0x136E0);

void CardsInit(void);                                       /* 7F312110 */
void CardBegin(Card* card);                                 /* 7F3121BC  the one that is used from now on */
void CardEnd(void);                                         /* 7F312224 */
s32 CardHasSaves(void);                                     /* 7F31223C  what CardSetHasSaves was told */
s32 CardSetHasSaves(s32 has);                               /* 7F31224C  returns 1 */
u8 CardSecrets(void);                                       /* 7F31225C  GameState.x0a_ of all saves together (a guess: what finished plays opened) */
void CardSetSecrets(u8 secrets);                            /* 7F31226C */
void CardAddSecrets(void);                                  /* 7F312278  this play's */

/* These return the library's numbers (Sdk/CARD.h), 0: done. A card is mounted only while they run. */
void CardRemember(Card* card, s32 slot);                    /* 7F3122A0  which card it is, */
u8 CardIsSame(Card* card, s32 slot);                        /* 7F31232C  1: it still is */
s32 CardLookIn(Card* card, s32 slot);                       /* 7F3123F0  sets mIsThere */
void CardLook(Card* card);                                  /* 7F312474  sets mIsThere and mResults of both */
s32 CardProbe(s32 slot);                                    /* 7F312524 */
s32 CardMount(Card* card);                                  /* 7F3125F4 */
s32 CardUnmount(Card* card);                                /* 7F3126D8 */
s32 CardFormat(Card* card);                                 /* 7F31272C */
s32 CardDelete(Card* card);                                 /* 7F3127D8  the file mSaveName */
void CardForgetFiles(Card* card);                           /* 7F312888 */
s32 CardFindFiles(Card* card, const char* prefix, const char* game, const char* company);                   /* 7F3128C4  adds them */
s32 CardFindFilesIn(Card* card, const char* prefix, const char* game, const char* company, s32 slot);       /* 7F3128EC */
s32 CardCheckRoom(Card* card, s32 slot);                    /* 7F312AE0  sets mHasRoom; kCardNoSpace: there is none */
s32 CardWrite(Card* card, s32 kind);                        /* 7F312C68  the play or mData */
s32 CardRead(Card* card, s32 kind);                         /* 7F312EB8  the chosen file: the play or into mData */
s32 CardRename(Card* card, const char* from, const char* to);       /* 7F31376C */
void CardRestoreDisks(void);                                 /* 7F313DD0  a script command: GameState.mNeededDisks from the last checkpoint */

#endif
