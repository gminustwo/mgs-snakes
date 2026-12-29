#ifndef GAME_CARDMENU_H
#define GAME_CARDMENU_H

#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Game/MemoryCard.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"

/* What the screens for memory cards share (Game/CardMenu.c from 7F314128 on): the list of files on a card (Game/MemoryCard.h), and the box
   with a question. The names are guesses. */

enum { kCardRows = 11 };            /* pictures there are for */

/* CardMenu.mKind */
enum {
    kCardLoads,
    kCardSaves,
    kCardSavesToo,                  /* opened by a script instead of the codec */
    kCardLoadsPhoto                 /* a guess */
};

/* The pictures of a row of the list. */
enum {
    kRowRoot,                       /* the others hang on it; hidden when there is no such file */
    kRowTitle,                      /* the photos' name */
    kRowBack,                       /* its texture says how hard the play is */
    kRowSeconds,
    kRowMinutes,
    kRowHours,
    kRowDay,                        /* the month and the day, but in Europe the year */
    kRowYear,                       /* the year, but in Europe the day and the month */
    kRowNumber,                     /* counts the files from 0 */
    kCardRowPictures
};

typedef struct CardMenu {
    Card* mCard;                    /* 0x000 */
    PadRepeat* mPad;                /* 0x004 */
    s32 mIsNo;                      /* 0x008  the answer that is marked when a file was chosen */
    s32 mFirst;                     /* 0x00C  the first file that is shown */
    s32 mStep;                      /* 0x010  of choosing a file: 0 reads the names, 2 takes the buttons */
    char mPrefix[4];                /* 0x014  the letter that its files begin with */
    s32 mKind;                      /* 0x018  kCard... */
    s32* mBoxKind;                  /* 0x01C  points to nothing: see fn_7F31922C */
    s32 mLayout;                    /* 0x020 */
    u8 x24_[8];
    s32* mQueue;                    /* 0x02C  movements that wait */
    s32* mQueueWrite;               /* 0x030 */
    s32* mQueueRead;                /* 0x034 */
    const LetterSizes* mLetters;    /* 0x038 */
    s32 mKeepsPlaces;               /* 0x03C  of the letters */
    s32 mRows;                      /* 0x040  how many are shown */
    s32 mPageRows;                  /* 0x044  how many it goes on by */
    s32 mSlotShown[2];              /* 0x048 */
    u8 mIsFrameShown;               /* 0x050 */
    u8 mIsNoFiles;                  /* 0x051  which of two movements was last: with files or without */
    u8 x52_;                        /* 0x052  1: a third part is shown */
    u8 x53_;                        /* 0x053  1: saved */
    u8 x54_;
    u8 mIsNewPage;                  /* 0x055 */
    u8 x56_[2];
    void (*mShow)(struct CardMenu* menu);       /* 0x058  fn_7F314578: photos, fn_7F3147A8: saves */
    Picture* mMoreAbove;            /* 0x05C */
    Picture* mMoreBelow;            /* 0x060 */
    Picture* mPage;                 /* 0x064  numbers */
    Picture* mPages;                /* 0x068 */
    Picture* mStage;                /* 0x06C  of the chosen file: a row of small pictures, one for each part of the story */
    Picture* x70_;                  /* 0x070  only the photos' layout has it */
    Picture* mPhoto;                /* 0x074  what fn_7F31912C and fn_7F3191E4 work on */
    Picture* x78_[5];
    Picture* mRow[kCardRows][kCardRowPictures];     /* 0x08C */
} CardMenu;
CHECK_OFFSETOF(CardMenu, mRows, 0x40);
CHECK_OFFSETOF(CardMenu, mShow, 0x58);
CHECK_OFFSETOF(CardMenu, mPhoto, 0x74);
CHECK_SIZEOF(CardMenu, 0x218);

/* A question or a message with up to three answers. */
typedef struct CardBox {
    Picture* mPicture;              /* 0x000  fades with this one */
    Picture* mCursor;               /* 0x004 */
    u8 mHasCursor;                  /* 0x008 */
    u8 mIsShown;                    /* 0x009 */
    u8 x0a_[2];
    s32 mKind;                      /* 0x00C  what it says */
    s32 mChoice;                    /* 0x010 */
    s32 mChoices;                   /* 0x014  how many there are */
    s32 mWait;                      /* 0x018  frames until something begins that takes long */
    s32* mTextKind;                 /* 0x01C  fn_7F314EB4's first argument */
    void* mWindows[4];              /* 0x020  TextWindow: the text and the three answers */
    s32 mColors[3];                 /* 0x030  of the answers */
    u8 x3c_[4];
    char mText[0x400];              /* 0x040 */
} CardBox;
CHECK_SIZEOF(CardBox, 0x440);

u32 fn_7F314128(const void* data, s32 size);                /* a check sum */

s32 fn_7F314178(char* at);                                  /* a script command (0x82A05E is its neighbor in the table 7F46ECFC): the options of a save */


/* movements of the layout that wait for their turn: up to ten names */
void fn_7F314338(s32* queue, s32* write, s32* read);        /* empties it */
void fn_7F31435C(s32 name, s32* queue, s32* write, s32* read);          /* adds one */
s32 fn_7F31438C(s32* queue, s32* read);                     /* takes the next one */

/* texts */
char* fn_7F314EB4(s32 kind, s32 name, s32 number);          /* one of them */
char* fn_7F314F14(s32 kind, s32 number);                    /* the same, by the language */
void fn_7F3143B8(void* window, const char* text, s32 x, s32 y, s32 width, s32 height);
void fn_7F314524(void* window, s32 x, s32 y, s32 width, s32 height, s32 fromWidth, s32 fromHeight, s32 fromX, s32 fromY, s32 color);
s32 fn_7F317C5C(s32 what);

/* the list */
void fn_7F318E44(CardMenu* menu, Card* card, PadRepeat* pad, char prefix);
void fn_7F318E70(CardMenu* menu, s32 layout, s32* queue, s32* write, s32* read, const LetterSizes* sizes, s32 x3c, s32 rows, s32 x44);
void fn_7F318EE8(CardMenu* menu, void (*show)(CardMenu* menu), s32 r5);
void fn_7F31922C(CardMenu* menu, s32 x18, s32 r5);          /* keeps the address of its own r5: the game's mistake */
void fn_7F314578(CardMenu* menu);                           /* writes the names, */
void fn_7F3147A8(CardMenu* menu);                           /* the same for saves, with their dates */
void fn_7F31912C(CardMenu* menu, void* pixels);             /* shows a photo of 512 x 366 */
void fn_7F3191E4(CardMenu* menu, GXTexObj* texture);        /* another texture for mPhoto, */
void fn_7F319208(CardMenu* menu, GXTexObj* texture);        /* and for x70_ */
s32 fn_7F314D8C(CardMenu* menu);                            /* 1: a button was pressed that goes on */
s32 fn_7F316F60(Card* card, const char* prefix, const char* game, const char* company);       /* reads the files anew */
s32 fn_7F316FB0(CardMenu* menu);                            /* these six: 0: not done yet, 1: done, below 0: something else is to be done */
s32 fn_7F316694(CardMenu* menu);                            /* loads or saves the chosen file */
s32 fn_7F31676C(CardMenu* menu);
s32 fn_7F3169AC(CardMenu* menu);
s32 fn_7F317894(CardMenu* menu);
s32 fn_7F3179F0(CardMenu* menu);
void fn_7F317238(CardMenu* menu);
void fn_7F31733C(CardMenu* menu, s32 r4);
void fn_7F3175D0(CardMenu* menu);
void fn_7F3177EC(CardMenu* menu);
void fn_7F317840(CardMenu* menu);

/* the box */
void fn_7F314F54(CardBox* box, s8 slot);                    /* writes its texts */
s32 fn_7F315620(CardBox* box, PadRepeat* pad);              /* its buttons: the answer, -1: none yet, -2: back */
void fn_7F315530(Card* card, s32* kind);                    /* the kind for the card's result */
s32 fn_7F315A30(Card* card, CardBox* box, PadRepeat* pad, s32* queue, s32* write, s32* read, CardMenu* menu);     /* its frame; the answer, -1: none yet */
void fn_7F319298(CardBox* box);                             /* its end */
s32 fn_7F319320(CardBox* box, s32* kind);                   /* < 0: no */
void fn_7F319418(s32 layout, CardBox* box, s32 picture);

extern const s32 lbl_7F468BD8[2];                           /* movements: for each slot, */
extern const s32 lbl_7F468BE0[10];                          /* for each row, */
extern const s32 lbl_7F468C08[10];                          /* for each row: the list goes (a guess), */
extern const s32 lbl_7F468C60[2];                           /* for each slot */
extern const s32 lbl_7F468CC4[7];                           /* the texts of each language but the first */

void* fn_7F319648(s32 name, s32 map);                       /* a script's command: the menu that loads */
void* fn_7F319718(s32 name, s32 map);                       /* the codec's, which saves; it looks at none of them */
void* fn_7F319808(s32 name, s32 map);                       /* a script's that saves */

#endif
