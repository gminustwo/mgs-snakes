#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/gcn_dgd.h"
#include "Game/CardMenu.h"
#include "Game/CodecTools.h"
#include "Game/Font.h"
#include "Game/GameTask.h"
#include "Game/Layout.h"
#include "Game/NewGameCommands.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/StageTexts.h"
#include "Game/StatusSet.h"
#include "Game/Texts.h"
#include "Game/TextWindow.h"
#include "Game/TitleScreen.h"
#include "Sdk/DVD.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"
#include "Sound/Playing.h"

/* What the screens for memory cards share: the list of files, the box with a question, the pictures of the two slots; and the screen that
   loads and saves a play. A screen is a layout (Game/Layout.h) whose parts are moved by queued movements; every state waits until the
   queue is empty. */

/* CardScreen.mState */
enum {
    kCardBegins,
    kCardChoosesCard,
    kCardShowsCard,
    kCardReadsFiles,
    kCardShowsFiles,
    kCardAsksFile,
    kCardChoosesFile,
    kCardWarns,
    kCardWaits,
    kCardWorks,
    kCardLoaded,                    /* asks something about the play that was loaded; mResult is the answer */
    kCardUnused,
    kCardIsEmpty,                   /* there are no files */
    kCardSaved,
    kCardLoadFailed,
    kCardSaveFailed,
    kCardError,
    kCardAsks,
    kCardAnswers,
    kCardLeaves,
    kCardCloses,
    kCardEnds
};

typedef struct CardScreen {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030 */
    s32 mKind;                      /* 0x00034  kCardLoads ... */
    s32 mIsMoving;                  /* 0x00038  the layout is */
    s32 mLayout;                    /* 0x0003C */
    s32 mQueue[10];                 /* 0x00040  movements that wait */
    s32 mQueueWrite;                /* 0x00068 */
    s32 mQueueRead;                 /* 0x0006C */
    s32 mIsTwoLines;                /* 0x00070  the line at the bottom */
    s32 mWait;                      /* 0x00074  frames */
    s32 mSaves;                     /* 0x00078  1: something was saved */
    u8 x7c_;
    void* mWindow;                  /* 0x00080  the text of the line at the bottom */
    s32 mScript;                    /* 0x00084  the script's function that is called at the end, 0 or 1: none */
    s32 mResult;                    /* 0x00088  its argument: -1: nothing was loaded, 0, 1: the answer, 2: the save had the bit 2, nothing was asked */
    u32 mState;                     /* 0x0008C */
    s32 mHasText;                   /* 0x00090  that line is shown */
    s32 mIsNo;                      /* 0x00094  the answer in kCardLoaded */
    PadRepeat mPad;                 /* 0x00098 */
    CardMenu mMenu;                 /* 0x00128 */
    Card mCard;                     /* 0x00340 */
    CardBox mBox;                   /* 0x13A20 */
} CardScreen;
CHECK_OFFSETOF(CardScreen, mMenu, 0x128);
CHECK_OFFSETOF(CardScreen, mCard, 0x340);
CHECK_OFFSETOF(CardScreen, mBox, 0x13A20);
CHECK_SIZEOF(CardScreen, 0x13E60);

/* The pictures in the layout for each row, by their names; the second one of each row isn't in the saves' layout. */
static const s32 kRowPictures[kCardRows][kCardRowPictures] = {
    {0x5CE356, 0x2B54B2, 0x9A49B0, 0xA1CF6A, 0x9BF22A, 0x19DFA4, 0x3712DB, 0xDA7E1D, 0x3127AE},
    {0x5CE357, 0x2B54B3, 0x9A49B1, 0xA1CF6B, 0x9BF22B, 0x19DFA5, 0x3712DC, 0xDA7E1E, 0x3127AF},
    {0x5CE358, 0x2B54B4, 0x9A49B2, 0xA1CF6C, 0x9BF22C, 0x19DFA6, 0x3712DD, 0xDA7E1F, 0x3127B0},
    {0x5CE359, 0x2B54B5, 0x9A49B3, 0xA1CF6D, 0x9BF22D, 0x19DFA7, 0x3712DE, 0xDA7E20, 0x3127B1},
    {0x5CE35A, 0x2B54B6, 0x9A49B4, 0xA1CF6E, 0x9BF22E, 0x19DFA8, 0x3712DF, 0xDA7E21, 0x3127B2},
    {0x5CE35B, 0x2B54B7, 0x9A49B5, 0xA1CF6F, 0x9BF22F, 0x19DFA9, 0x3712E0, 0xDA7E22, 0x3127B3},
    {0x5CE35C, 0x2B54B8, 0x9A49B6, 0xA1CF70, 0x9BF230, 0x19DFAA, 0x3712E1, 0xDA7E23, 0x3127B4},
    {0x5CE35D, 0x2B54B9, 0x9A49B7, 0xA1CF71, 0x9BF231, 0x19DFAB, 0x3712E2, 0xDA7E24, 0x3127B5},
    {0x5CE35E, 0x2B54BA, 0x9A49B8, 0xA1CF72, 0x9BF232, 0x19DFAC, 0x3712E3, 0xDA7E25, 0x3127B6},
    {0x9C6AFB, 0x6A9675, 0x493643, 0x39ED84, 0x7E4583, 0x3BF4B3, 0xE25B96, 0x4FC3EB, 0x24F5F6}
};

/* Movements. The mark goes away from the slot, */
const s32 lbl_7F468BD8[2] = {0x5A7E60, 0x5A7E61};
/* comes to a row, */
const s32 lbl_7F468BE0[10] = {0x732F7, 0x732F8, 0x732F9, 0x732FA, 0x732FB, 0x732FC, 0x732FD, 0x732FE, 0x732FF, 0x73316};
/* leaves it, */
const s32 lbl_7F468C08[10] = {0xA4E93A, 0xA4E93B, 0xA4E93C, 0xA4E93D, 0xA4E93E, 0xA4E93F, 0xA4E940, 0xA4E941, 0xA4E942, 0x9D2784};
/* the row is chosen, */
static const s32 kRowChosen[10] = {0x9D623A, 0x9D623B, 0x9D623C, 0x9D623D, 0x9D623E, 0x9D623F, 0x9D6240, 0x9D6241, 0x9D6242, 0xAC4783};
/* the mark goes over to the other slot, */
static const s32 kSlotMarked[2] = {0xBB3478, 0xBB34F7};
/* the slot's files come */
const s32 lbl_7F468C60[2] = {0xBB0F14, 0xBB0F15};
/* The textures behind a save, by how hard it is: very easy, easy, normal, hard, extreme. */
static const s32 kLevelTextures[5] = {0x9EAE98, 0x4D507E, 0xF8F5FB, 0xAD433E, 0xF7A94F};
/* From a row to the next, and to the one before it. */
static const s32 kRowDown[9] = {0x5CB222, 0x5CB227, 0x5CB22C, 0x5CB231, 0x5CB236, 0x5CB23B, 0x5CB240, 0x5CB245, 0x7BC4A2};
static const s32 kRowUp[9] = {0x5CB21F, 0x5CB224, 0x5CB229, 0x5CB22E, 0x5CB233, 0x5CB238, 0x5CB23D, 0x5CB242, 0x9647FB};
/* The names of each language's texts, from language 1 on. */
const s32 lbl_7F468CC4[7] = {0xE825A0, 0xE825A1, 0xE825A2, 0xE825A4, 0xE825AE, 0, 0xE825A5};

#define MENU_MOVE(name)     fn_7F31435C(name, menu->mQueue, menu->mQueueWrite, menu->mQueueRead)
#define MOVE(name)          fn_7F31435C(name, self->mQueue, &self->mQueueWrite, &self->mQueueRead)

#define SOUND_MOVE()        SoundPlay(0x20, 0x3F, 0xF8)
#define SOUND_YES()         SoundPlay(0x20, 0x3F, 0xF9)
#define SOUND_NO()          SoundPlay(0x20, 0x3F, 0xF7)

#define BRIGHT(alpha)       ((alpha) << 24 | 0x8C8C8C)
#define DARK(alpha)         ((alpha) << 24 | 0x323232)

#define DIGIT(c)            ((c) - '0')

u32 fn_7F314128(const void* data, s32 size) {
    const s8* at = data;
    u32 sum = 0xFFFFFFFF;
    u32 left = size;
    u32 low;
    s32 i;

    while (left != 0) {
        sum ^= *at++;
        for (i = 0; i < 8; i++) {
            low = sum & 1;
            sum >>= 1;
            if (low) {
                sum ^= 0xEDB88320;
            }
        }
        left--;
    }
    return sum ^ -1LL;
}

/* A retry's or a save's state comes back, but the options stay as the player has set them since. */
s32 fn_7F314178(char* at) {
    s32 flags = gState->mFlags;
    s32 x10 = gState->x10_;
    s16 x = gState->mScreenX;
    s16 y = gState->mScreenY;
    s16 changed = gState->x15b2_;
    u8 language = GameLanguage;

    GameStateRestore();
    if (changed & 0x100) {
        if (flags & 0x400) {
            gState->mFlags |= 0x400;
        } else {
            gState->mFlags &= ~0x400;
        }
        gState->mFlags = (gState->mFlags & 0x3800) | (flags & ~0x3800);
        gState->x10_ = x10;
        GameLanguage = language;
    }
    if (changed & 0x200) {
        gState->mScreenX = x;
        gState->mScreenY = y;
    }
    gState->x15b2_ |= changed;
    ScreenSetOffset(gState->mScreenX, gState->mScreenY, 0);
    if (OSGetSoundMode() == 0) {
        SoundCommandNow(0xFF000005);
        fn_8004F038(1, 0, 1);
    } else if (gState->mFlags & 0x400) {
        SoundCommandNow(0xFF000006);
        fn_8004F038(4, 0, 1);
    } else {
        SoundCommandNow(0xFF000006);
        fn_8004F038(2, 0, 1);
    }
    ScriptLanguageCommand();
    return 0;
}

s32 fn_7F31430C(char* at) {
    fn_7F314178(at);
    StageReload(1);
    return 0;
}

void fn_7F314338(s32* queue, s32* write, s32* read) {
    s32 i;

    *write = 0;
    *read = 0;
    for (i = 0; i < 10; i++) {
        *queue++ = 0;
    }
}

void fn_7F31435C(s32 name, s32* queue, s32* write, s32* read) {
    queue[*write] = name;
    (*write)++;
    if (*write >= 10) {
        *write = 0;
    }
}

s32 fn_7F31438C(s32* queue, s32* read) {
    s32* next = &queue[(*read)++];

    if (*read >= 10) {
        *read = 0;
    }
    return *next;
}

void fn_7F3143B8(void* window, const char* text, s32 x, s32 y, s32 width, s32 height) {
    fn_7F19C738(window);
    fn_7F19C814(window, x, y, width, height, 0, 0, text);
}

/* Which of the small pictures stands for a part of the story. */
static s32 CardStoryPicture(s32 story) {
    switch (story) {
    case 0:
    case 46:
    default:
        return 28;
    case 1:
        return 0;
    case 2:
    case 3:
        return 1;
    case 4:
    case 9:
        return 2;
    case 5:
        return 3;
    case 6:
        return 4;
    case 7:
    case 8:
        return 5;
    case 10:
    case 11:
        return 6;
    case 12:
        return 7;
    case 13:
        return 8;
    case 14:
    case 15:
        return 9;
    case 16:
    case 17:
        return 10;
    case 18:
        return 11;
    case 19:
        return 12;
    case 20:
        return 13;
    case 21:
        return 14;
    case 22:
        return 15;
    case 23:
    case 24:
    case 29:
        return 16;
    case 25:
        return 17;
    case 26:
        return 18;
    case 27:
    case 28:
        return 19;
    case 30:
        return 20;
    case 31:
        return 21;
    case 32:
    case 33:
    case 34:
    case 35:
        return 22;
    case 36:
        return 23;
    case 37:
        return 24;
    case 38:
    case 39:
        return 25;
    case 40:
    case 41:
        return 26;
    case 42:
    case 43:
    case 44:
    case 45:
        return 27;
    }
}

void fn_7F314524(void* window, s32 x, s32 y, s32 width, s32 height, s32 fromWidth, s32 fromHeight, s32 fromX, s32 fromY, s32 color) {
    fn_7F19C9BC(window, x, y, x + width, y + height, fromX, fromY, fromX + fromWidth, fromY + fromHeight, color);
}

void fn_7F314578(CardMenu* menu) {
    Card* card;
    Picture* stage;
    s32 i, file;
    Picture* root;
    Picture* title;
    const char* text;
    char* newFile;
    s32 page, pages, rows;

    page = menu->mCard->mChosen / menu->mRows + 1;
    if (menu->x54_) {
        pages = menu->mCard->mCount / menu->mRows + 1;
    } else {
        pages = (menu->mCard->mCount - 1) / menu->mRows + 1;
    }
    stage = menu->mStage;
    stage->mFlags |= kPictureUnseen;
    PictureSetNumber(menu->mPage, page, &lbl_7F468460, 1);
    PictureSetNumber(menu->mPages, pages, &lbl_7F468460, 1);
    file = menu->mFirst;
    card = menu->mCard;
    rows = menu->mRows;
    for (i = 0; i < rows; i++, file++) {
        root = menu->mRow[i][kRowRoot];
        if (file < card->mCount) {
            text = &card->mFiles[file].mName[3];
            if (file == card->mChosen) {
                stage->mPart.mTop = stage->mPart.mHeight
                    * CardStoryPicture(DIGIT(card->mFiles[file].mName[1]) * 10 + DIGIT(card->mFiles[file].mName[2]));
                stage->mFlags &= ~kPictureUnseen;
            }
            title = menu->mRow[i][kRowTitle];
            root->mFlags &= ~kPictureUnseen;
            PictureSetText(title, text, menu->mLetters, menu->mKeepsPlaces);
            PictureSpreadAlpha(title);
        } else if (menu->mKind != kCardLoads && menu->mKind != kCardLoadsPhoto && file == card->mCount) {
            if (card->mHasRoom == 0 || menu->x53_ != 0) {
                root->mFlags |= kPictureUnseen;
            } else {
                newFile = "New File";
                if (file == card->mChosen) {
                    stage->mPart.mTop = stage->mPart.mHeight * 28;
                    stage->mFlags &= ~kPictureUnseen;
                }
                title = menu->mRow[i][kRowTitle];
                root->mFlags &= ~kPictureUnseen;
                PictureSetText(title, newFile, menu->mLetters, menu->mKeepsPlaces);
                PictureSpreadAlpha(title);
            }
        } else {
            root->mFlags |= kPictureUnseen;
        }
    }
}

#define FOUR(a, b, c, d)    (DIGIT(a) * 1000 + DIGIT(b) * 100 + DIGIT(c) * 10 + DIGIT(d))
#define TWO(a, b)           (DIGIT(a) * 10 + DIGIT(b))

/* A save's name: "g", how hard, two digits of the story, the year, month and day, four digits of hours, minutes, seconds. Its byte 0x1B:
   bit 0: its picture is yellow, blue and green are halved (what for isn't known); bit 1: see LoadMenuUpdate. */
void fn_7F3147A8(CardMenu* menu) {
    Card* card;
    Picture* stage;
    Picture* root;
    Picture* back;
    const char* name;
    const LetterSizes* letters = menu->mLetters;
    s32 keeps = menu->mKeepsPlaces;
    s32 kind = menu->mKind;
    s32 file, i, rows, level;
    s32 page, pages, left;

    page = menu->mCard->mChosen / menu->mRows + 1;
    pages = (menu->mCard->mCount - 1) / menu->mRows + 1;
    stage = menu->mStage;
    stage->mFlags |= kPictureUnseen;
    PictureSetNumber(menu->mPage, page, letters, keeps);
    PictureSetNumber(menu->mPages, pages, letters, keeps);
    if (menu->mFirst == 0) {
        menu->mMoreAbove->mFlags |= kPictureUnseen;
    } else {
        menu->mMoreAbove->mFlags &= ~kPictureUnseen;
    }
    left = menu->mCard->mCount - menu->mFirst - 1;
    if (left < menu->mRows) {
        menu->mMoreBelow->mFlags |= kPictureUnseen;
    } else if (left == menu->mRows && (kind == kCardLoads || kind == kCardLoadsPhoto)) {
        menu->mMoreBelow->mFlags |= kPictureUnseen;
    } else {
        menu->mMoreBelow->mFlags &= ~kPictureUnseen;
    }
    file = menu->mFirst;
    card = menu->mCard;
    rows = menu->mRows;
    for (i = 0; i <= rows; i++, file++) {
        root = menu->mRow[i][kRowRoot];
        if (file < card->mCount) {
            name = card->mFiles[file].mName;
            if (file == card->mChosen) {
                stage->mPart.mTop = stage->mPart.mHeight * CardStoryPicture(TWO(name[2], name[3]));
                stage->mFlags &= ~kPictureUnseen;
            }
            back = menu->mRow[i][kRowBack];
            root->mFlags &= ~kPictureUnseen;
            level = name[0x1B] & 1;
            if (level) {
                back->g = back->b = 0.5 * back->r;
                PictureSpreadColor(back);
            } else {
                back->g = back->b = back->r;
                PictureSpreadColor(back);
            }
            PictureSpreadAlpha(back);
            switch (name[1]) {
            case 'V':
                level = 0;
                break;
            case 'E':
                level = 1;
                break;
            case 'N':
                level = 2;
                break;
            case 'H':
                level = 3;
                break;
            case 'X':
                level = 4;
                break;
            }
            fn_7F2E3F94(back, kLevelTextures[level], back->mSet);
            PictureShowChildren(back, 1);
            if (level != 4) {
                back->mPart.mHeight = 14 * 16;
                if (fn_8004DB8C()->mGame[3] == 'J') {
                    back->mPart.mTop = back->mPart.mHeight;
                }
            }
            PictureSetNumber(menu->mRow[i][kRowNumber], i + menu->mFirst, letters, keeps);
            if (fn_8004DB8C()->mGame[3] != 'P') {
                PictureSetNumber(menu->mRow[i][kRowYear], FOUR(name[4], name[5], name[6], name[7]), letters, keeps);
                PictureSetNumber(menu->mRow[i][kRowDay], FOUR(name[8], name[9], name[10], name[11]), letters, keeps);
            } else {        /* Europe has the day before the month, and the year last */
                PictureSetNumber(menu->mRow[i][kRowYear], FOUR(name[10], name[11], name[8], name[9]), letters, keeps);
                PictureSetNumber(menu->mRow[i][kRowDay], FOUR(name[4], name[5], name[6], name[7]), letters, keeps);
            }
            PictureSetNumber(menu->mRow[i][kRowHours], FOUR(name[12], name[13], name[14], name[15]), letters, keeps);
            PictureSetNumber(menu->mRow[i][kRowMinutes], TWO(name[16], name[17]), letters, keeps);
            PictureSetNumber(menu->mRow[i][kRowSeconds], TWO(name[18], name[19]), letters, keeps);
        } else if (menu->mKind != kCardLoads && file == card->mCount) {
            if (card->mHasRoom == 0 || menu->x53_ != 0) {
                root->mFlags |= kPictureUnseen;
            } else {
                if (file == card->mChosen) {
                    stage->mPart.mTop = stage->mPart.mHeight * 28;
                    stage->mFlags &= ~kPictureUnseen;
                }
                back = menu->mRow[i][kRowBack];
                root->mFlags &= ~kPictureUnseen;
                fn_7F2E3F94(back, 0x57A07B, back->mSet);
                PictureShowChildren(back, 0);
            }
        } else {
            root->mFlags |= kPictureUnseen;
        }
    }
}

s32 fn_7F314D8C(CardMenu* menu) {
    switch (menu->mPad->mPressed & 0xA0) {
    case 0x80:
        SOUND_YES();
        return 1;
    case 0x20:
        SOUND_NO();
        return 1;
    }
    return 0;
}

/* Copies a text and writes the slot's letter for "<A or B>" in it. */
static void CardTextSetSlot(const char* from, char* to, s8 slot) {
    *to = 0;
    while (*from != 0) {
        if (from[0] == '<' && from[1] == 'A' && from[2] == ' ' && from[3] == 'o' && from[4] == 'r' && from[5] == ' ' && from[6] == 'B'
            && from[7] == '>') {
            if (slot == 0) {
                *to = 'A';
            } else {
                *to = 'B';
            }
            from += 7;
        } else {
            *to = *from;
        }
        from++;
        to++;
    }
    *to = 0;
}

char* fn_7F314EB4(s32 kind, s32 name, s32 number) {
    switch (kind) {
    case kCardLoads:
    case kCardLoadsPhoto:
    case 4:
        return StageText(name, number);
    case kCardSaves:
    case kCardSavesToo:
        return TextGet(name, number);
    }
    return NULL;
}

/* The same with the name of the language's texts. */
char* fn_7F314F14(s32 kind, s32 number) {
    return fn_7F314EB4(kind, lbl_7F468CC4[GameLanguage - 1], number);
}

#define BOX_CHOICES(n)                     \
    box->mChoices = n;                     \
    box->mHasCursor = 1
#define BOX_NO_CHOICES()                   \
    box->mChoices = 0;                     \
    box->mHasCursor = 0

void fn_7F314F54(CardBox* box, s8 slot) {
    char* text;
    s32 kind = *box->mTextKind;
    char* second;
    char* first;
    char* third;

    third = second = first = "";
    switch (box->mKind) {
    case 0:
        text = fn_7F314F14(*box->mTextKind, 10);
        first = fn_7F314F14(*box->mTextKind, 2);
        if (*box->mTextKind == 1 || *box->mTextKind == 2 || *box->mTextKind == 4) {
            second = fn_7F314F14(*box->mTextKind, 3);
        } else {
            second = fn_7F314F14(*box->mTextKind, 39);
        }
        box->mChoices = 2;
        box->mChoice = 0;
        box->mHasCursor = 1;
        break;
    case 2:
        text = fn_7F314F14(*box->mTextKind, 11);
        first = fn_7F314F14(kind, 2);
        second = fn_7F314F14(kind, 4);
        if (kind == 4) {
            third = fn_7F314F14(kind, 7);
            box->mChoices = 3;
        } else {
            box->mChoices = 2;
        }
        box->mHasCursor = 1;
        break;
    case 3:
        text = fn_7F314F14(*box->mTextKind, 45);
        first = fn_7F314F14(kind, 2);
        second = fn_7F314F14(kind, 4);
        BOX_CHOICES(2);
        break;
    case 4:
        text = fn_7F314F14(*box->mTextKind, 12);
        first = fn_7F314F14(kind, 2);
        if (kind == 1 || kind == 2 || kind == 4) {
            second = fn_7F314F14(kind, 3);
        } else {
            second = fn_7F314F14(kind, 39);
        }
        BOX_CHOICES(2);
        break;
    case 5:
        text = fn_7F314F14(*box->mTextKind, 14);
        first = fn_7F314F14(kind, 2);
        if (kind == 0 || kind == 3) {
            second = fn_7F314F14(kind, 5);
        } else if (kind == 1 || kind == 2 || kind == 4) {
            second = fn_7F314F14(kind, 3);
        }
        third = fn_7F314F14(kind, 6);
        BOX_CHOICES(3);
        break;
    case 6:
        text = fn_7F314F14(*box->mTextKind, 15);
        first = fn_7F314F14(kind, 9);
        second = fn_7F314F14(kind, 8);
        BOX_CHOICES(2);
        break;
    case 7:
        text = fn_7F314F14(*box->mTextKind, 16);
        BOX_NO_CHOICES();
        break;
    case 8:
        text = fn_7F314F14(*box->mTextKind, 17);
        BOX_NO_CHOICES();
        break;
    case 9:
        text = fn_7F314F14(*box->mTextKind, 18);
        BOX_NO_CHOICES();
        break;
    case 10:
        text = fn_7F314F14(*box->mTextKind, 20);
        BOX_NO_CHOICES();
        break;
    case 11:
        text = fn_7F314F14(*box->mTextKind, 25);
        BOX_NO_CHOICES();
        break;
    case 12:
        text = fn_7F314F14(*box->mTextKind, 26);
        first = fn_7F314F14(kind, 2);
        second = fn_7F314F14(kind, 39);
        third = fn_7F314F14(kind, 38);
        BOX_CHOICES(3);
        break;
    case 13:
        text = fn_7F314F14(*box->mTextKind, 33);
        first = fn_7F314F14(kind, 9);
        second = fn_7F314F14(kind, 8);
        BOX_CHOICES(2);
        break;
    case 14:
        text = fn_7F314F14(*box->mTextKind, 34);
        BOX_NO_CHOICES();
        break;
    case 16:
        text = fn_7F314F14(*box->mTextKind, 36);
        BOX_NO_CHOICES();
        break;
    case 15:
        text = fn_7F314F14(*box->mTextKind, 35);
        BOX_NO_CHOICES();
        break;
    case 17:
        text = fn_7F314F14(*box->mTextKind, 23);
        BOX_NO_CHOICES();
        break;
    case 22:
        text = fn_7F314F14(*box->mTextKind, 46);
        BOX_NO_CHOICES();
        break;
    case 18:
        text = fn_7F314F14(*box->mTextKind, 44);
        BOX_NO_CHOICES();
        break;
    case 19:
        text = fn_7F314F14(*box->mTextKind, 47);
        BOX_NO_CHOICES();
        break;
    case 21:
        text = fn_7F314F14(*box->mTextKind, 43);
        BOX_NO_CHOICES();
        break;
    case 20:
        text = fn_7F314F14(*box->mTextKind, 13);
        first = fn_7F314F14(kind, 2);
        if (kind == 1 || kind == 2 || kind == 4) {
            second = fn_7F314F14(kind, 3);
        } else {
            second = fn_7F314F14(kind, 39);
        }
        BOX_CHOICES(2);
        break;
    }
    box->mChoice = 0;
    CardTextSetSlot(text, box->mText, slot);
    fn_7F3143B8(box->mWindows[0], box->mText, 0, 0, 720, 300);
    fn_7F3143B8(box->mWindows[1], first, 0, 0, 720, 32);
    fn_7F3143B8(box->mWindows[2], second, 0, 0, 720, 32);
    fn_7F3143B8(box->mWindows[3], third, 0, 0, 720, 32);
}

void fn_7F315530(Card* card, s32* kind) {
    if (card->mResults[0] == kCardNoCard && card->mResults[1] == kCardNoCard) {
        *kind = 0;
        return;
    }
    switch (card->mResults[card->mSlot]) {
    case -14:
    case -12:
    case -11:
    case kCardNoPermission:
    case kCardNoEntry:
    case kCardExists:
    case kCardNoFile:
    case kCardBusy:
    case kCardReady:
    case 1:
        break;
    case kCardWrongDevice:
        *kind = 4;
        break;
    case kCardNoSpace:
        *kind = 2;
        break;
    case kCardWrongEncoding:
        *kind = 5;
        break;
    case kCardBroken:
        *kind = 5;
        break;
    case kCardIoError:
    case kCardFatal:
        *kind = 20;
        break;
    case kCardNoCard:
        *kind = 0;
        break;
    case kCardOtherVersion:
    case kCardWrongSum:
        *kind = 12;
        break;
    }
}

/* The box's buttons: the answer, -1: none yet, -2: back. */
s32 fn_7F315620(CardBox* box, PadRepeat* pad) {
    switch (pad->mPressed & 0x50A0) {
    case 0x1000:
        SOUND_MOVE();
        box->mChoice--;
        if (box->mChoice < 0) {
            box->mChoice = box->mChoices - 1;
        }
        break;
    case 0x4000:
        SOUND_MOVE();
        box->mChoice++;
        if (box->mChoice >= box->mChoices) {
            box->mChoice = 0;
        }
        break;
    case 0x80:
        SOUND_YES();
        return box->mChoice;
    case 0x20:
        SOUND_NO();
        return -2;
    }
    return -1;
}

static void CardDrawBox(CardScreen* self) {
    s32 height;
    s32 width;

    self->mBox.mCursor->mAt.x = 25.0f;
    self->mBox.mCursor->a = self->mBox.mPicture->a;
    if (self->mBox.mHasCursor == 0) {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    } else if (self->mBox.mHasCursor != 0) {
        self->mBox.mCursor->mFlags &= ~kPictureUnseen;
    }
    if (self->mBox.mChoice == 0) {
        self->mBox.mCursor->mAt.y = 183.0f;
        self->mBox.mColors[0] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 1) {
        self->mBox.mCursor->mAt.y = 211.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 2) {
        self->mBox.mCursor->mAt.y = 239.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = BRIGHT(self->mBox.mPicture->a);
    }
    if (self->mBox.mKind == 2) {
        height = 275;
    } else {
        height = 300;
    }
    switch (self->mBox.mKind) {
    case 2:
    case 5:
        switch (GameLanguage) {
        case 5:
            width = 384;
            break;
        case 2:
        case 3:
        case 4:
            width = 400;
            break;
        default:
            width = 480;
            break;
        }
        break;
    default:
        width = 480;
        break;
    }
    fn_7F314524(self->mBox.mWindows[0], 120, 55, 480, height, 720, 300, 0, 0, BRIGHT(self->mBox.mPicture->a));
    fn_7F314524(self->mBox.mWindows[1], 150, 250, 480, 32, 720, 32, 0, 0, self->mBox.mColors[0]);
    fn_7F314524(self->mBox.mWindows[2], 150, 282, 480, 32, 720, 32, 0, 0, self->mBox.mColors[1]);
    fn_7F314524(self->mBox.mWindows[3], 150, 314, width, 32, 720, 32, 0, 0, self->mBox.mColors[2]);
}

#define BOX_MOVE(name)      fn_7F31435C(name, queue, write, read)
#define BOX_ASK(what)                      \
    box->mKind = what;                     \
    box->mChoice = 0;                      \
    fn_7F314F54(box, card->mSlot)

s32 fn_7F315A30(Card* card, CardBox* box, PadRepeat* pad, s32* queue, s32* write, s32* read, CardMenu* menu) {
    s32 answer = -1;
    DVDDiskID* disk;

    switch (box->mKind) {
    case 4:
    case 20:
        if (card->mIsThere[card->mSlot] != 1) {
            answer = 3;
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        case 1:
            answer = 1;
            BOX_MOVE(0x43AC4F);
            break;
        }
        break;
    case 2:
    case 3:
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        case 1:
            answer = 1;
            BOX_MOVE(0x43AC4F);
            fn_7F317840(menu);
            break;
        case 2:
            answer = 2;
            break;
        }
        break;
    case 0:
        if (card->mIsThere[0] == 1 || card->mIsThere[1] == 1) {
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        case 1:
            answer = 1;
            BOX_MOVE(0x43AC4F);
            break;
        }
        break;
    case 5:
        if (card->mIsThere[card->mSlot] != 1) {
            answer = 3;
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        case 1:
            answer = 1;
            BOX_MOVE(0x43AC4F);
            break;
        case 2:
            box->mChoice = 0;
            box->mKind = 6;
            fn_7F314F54(box, card->mSlot);
            break;
        }
        break;
    case 6:
        if (card->mIsThere[card->mSlot] != 1) {
            answer = 2;
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            box->mChoice = 0;
            box->mKind = 5;
            fn_7F314F54(box, card->mSlot);
            break;
        case 1:
            box->mKind = 7;
            box->mChoice = -1;
            box->mWait = 5;
            fn_7F314F54(box, card->mSlot);
            break;
        }
        break;
    case 7:
        box->mWait--;
        if (box->mWait < 0) {
            switch (CardFormat(card)) {
            case 0:
                box->mKind = 9;
                break;
            default:
                box->mKind = 8;
                break;
            }
            fn_7F314F54(box, card->mSlot);
        }
        break;
    case 12:
        if (card->mIsThere[card->mSlot] != 1) {
            answer = 3;
            if (menu->mShow != fn_7F314578) {
                MENU_MOVE(lbl_7F468C08[card->mChosen - menu->mFirst]);
            }
            BOX_MOVE(lbl_7F468BD8[card->mSlot]);
            fn_7F3175D0(menu);
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            BOX_MOVE(0x43AC4F);
            break;
        case 1:
            answer = 1;
            BOX_MOVE(0x43AC4F);
            fn_7F317840(menu);
            if (menu->mShow != fn_7F314578) {
                MENU_MOVE(lbl_7F468C08[card->mChosen - menu->mFirst]);
            }
            break;
        case 2:
            box->mKind = 13;
            box->mChoice = 0;
            fn_7F314F54(box, card->mSlot);
            break;
        }
        break;
    case 13:
        if (card->mIsThere[card->mSlot] != 1) {
            answer = 2;
            if (menu->mShow != fn_7F314578) {
                MENU_MOVE(lbl_7F468C08[card->mChosen - menu->mFirst]);
            }
            BOX_MOVE(lbl_7F468BD8[card->mSlot]);
            fn_7F3175D0(menu);
            BOX_MOVE(0x43AC4F);
            break;
        }
        switch (fn_7F315620(box, pad)) {
        case 0:
            answer = 0;
            box->mChoice = 0;
            box->mKind = 12;
            fn_7F314F54(box, card->mSlot);
            break;
        case 1:
            box->mKind = 14;
            box->mWait = 5;
            fn_7F314F54(box, card->mSlot);
            box->mChoice = -1;
            break;
        }
        break;
    case 14:
        box->mWait--;
        if (box->mWait < 0) {
            disk = fn_8004DB8C();
            switch (CardDelete(card)) {
            case 0:
                CardForgetFiles(card);
                CardFindFiles(card, menu->mPrefix, disk->mGame, disk->mCompany);
                card->mChosen = 0;
                box->mKind = 15;
                break;
            default:
                box->mKind = 16;
                break;
            }
            box->mChoice = 0;
            fn_7F314F54(box, card->mSlot);
        }
        break;
    case 15:
    case 16:
        if (pad->mPressed & 0x80) {
            answer = 0;
            SOUND_YES();
            if (menu->mShow != fn_7F314578) {
                fn_7F317840(menu);
                MENU_MOVE(lbl_7F468C08[card->mChosen - menu->mFirst]);
            }
            BOX_MOVE(lbl_7F468BD8[card->mSlot]);
            BOX_MOVE(0x43AC4F);
        }
        break;
    }
    return answer;
}

#define BOX_FRAME()                                                                                            \
    fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)

/* What the player answers in the box, by what it asks. */
static void CardAnswer(CardScreen* self) {
    CardLook(&self->mCard);
    switch (self->mBox.mKind) {
    case 4:
    case 20:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardReadsFiles;
            break;
        case 1:
        case 3:
            self->mState = kCardChoosesCard;
            break;
        case 2:
            break;
        }
        break;
    case 2:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardReadsFiles;
            break;
        case 1:
            if (self->mCard.mCount > 0) {
                self->mState = kCardShowsFiles;
            } else {
                self->mState = kCardChoosesCard;
            }
            break;
        case 2:
            OSResetSystem(1, OSGetResetCode(), 1);
            break;
        }
        break;
    case 0:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardChoosesCard;
            break;
        case 1:
            self->mResult = -1;
            self->mState = kCardLeaves;
            if (self->mKind == kCardLoads) {
                TitleSend(kTitleFadeIn);
            }
            break;
        }
        break;
    case 5:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardReadsFiles;
            break;
        case 1:
            self->mState = kCardChoosesCard;
            break;
        case 2:
            break;
        case 3:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case 6:
        switch (BOX_FRAME()) {
        case 2:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case 7:
        BOX_FRAME();
        break;
    case 8:
    case 9:
        if (self->mPad.mPressed & 0x80) {
            SOUND_YES();
            MOVE(0x43AC4F);
            self->mState = kCardChoosesCard;
        }
        break;
    case 12:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardWarns;
            break;
        case 1:
            self->mState = kCardAsksFile;
            break;
        case 2:
            break;
        case 3:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case 13:
        switch (BOX_FRAME()) {
        case 2:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case 14:
        BOX_FRAME();
        break;
    case 16:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case 15:
        switch (BOX_FRAME()) {
        case 0:
            self->mState = kCardReadsFiles;
            break;
        }
        break;
    case 17:
    case 18:
    case 19:
    case 22:
        if (self->mPad.mPressed & 0x80) {
            SOUND_YES();
            MOVE(0x43AC4F);
            self->mState = kCardBegins;
        }
        break;
    }
}

static void CardCallScript(CardScreen* self) {
    ScriptArgs args;
    s32 value;

    if (self->mScript != 0 && self->mScript != 1) {
        args.mCount = 1;
        args.mValues = &value;
        value = self->mResult;
        ScriptCall(self->mScript, &args);
    }
}

static void CardTellOwner(CardScreen* self) {
    ActorSendToOwner(self, 2, self->mSaves - 1);
}

s32 fn_7F316694(CardMenu* menu) {
    Card* card = menu->mCard;

    if (!CardIsSame(card, card->mSlot)) {
        return -2;
    }
    if (menu->mKind == kCardLoads || menu->mKind == kCardLoadsPhoto) {
        switch (CardRead(card, kCardGame)) {
        case 0:
            return 1;
        default:
            return -1;
        }
    }
    gState->mSaves++;
    switch (CardWrite(card, kCardGame)) {
    case 0:
        return 1;
    default:
        gState->mSaves--;
        return -1;
    }
}

s32 fn_7F31676C(CardMenu* menu) {
    Card* card = menu->mCard;
    s32 pressed = menu->mPad->mPressed;
    s32 row = card->mChosen - menu->mFirst;

    if (CardProbe(card->mSlot) != 0) {
        card->mWasRemoved = 0;
        MENU_MOVE(0x124C8C);
        if (menu->mShow != fn_7F314578) {
            MENU_MOVE(lbl_7F468C08[row]);
        }
        return -2;
    }
    switch (pressed) {
    case 0x80:
        SOUND_YES();
        if (menu->mIsNo == 1) {
            MENU_MOVE(0x124C8C);
            if (menu->mShow != fn_7F314578) {
                MENU_MOVE(lbl_7F468C08[row]);
            }
            return -2;
        }
        MENU_MOVE(0x124C8C);
        return 1;
    case 0x20:
        SOUND_NO();
        MENU_MOVE(0x124C8C);
        if (menu->mShow != fn_7F314578) {
            MENU_MOVE(lbl_7F468C08[row]);
        }
        return -2;
    case 0x2000:
    case 0x8000:
        SOUND_MOVE();
        menu->mIsNo ^= 1;
        if (menu->mIsNo == 1) {
            MENU_MOVE(0x5FF838);
        } else {
            MENU_MOVE(0x5A5685);
        }
        break;
    }
    return 0;
}

s32 fn_7F3169AC(CardMenu* menu) {
    Card* card = menu->mCard;
    s32 buttons = menu->mPad->mRepeated;
    s32 more = menu->mKind;             /* 1: there may be a new file behind the others */
    DVDDiskID* disk;

    switch (more) {
    case kCardSavesToo:
        more = 1;
        break;
    case kCardLoadsPhoto:
        more = 0;
        break;
    }
    if (card->mHasRoom == 0) {
        more = 0;
    }
    if (CardProbe(card->mSlot) != 0 || !CardIsSame(card, card->mSlot)) {
        card->mWasRemoved = 0;
        if (menu->mShow == fn_7F314578) {
            MENU_MOVE(0x124C8C);
        }
        MENU_MOVE(lbl_7F468BD8[card->mSlot]);
        return -2;
    }
    switch (menu->mStep) {
    case 0:
        disk = fn_8004DB8C();
        card->mResults[card->mSlot] = 0;
        CardForgetFiles(card);
        CardFindFiles(card, menu->mPrefix, disk->mGame, disk->mCompany);
        if (card->mResults[card->mSlot] != 0) {
            MENU_MOVE(lbl_7F468BD8[card->mSlot]);
            return -2;
        }
        menu->mStep = 1;
        break;
    case 1:
        menu->mStep = 2;
        break;
    case 2:
        switch (buttons & 0x50A0) {
        case 0x20:
            SOUND_NO();
            MENU_MOVE(lbl_7F468BD8[card->mSlot]);
            return -2;
        case 0x80:
            SOUND_YES();
            if (card->x400b_ != 0) {
                MENU_MOVE(lbl_7F468BD8[card->mSlot]);
                return -2;
            }
            if (menu->mShow != fn_7F314578) {
                MENU_MOVE(kRowChosen[card->mChosen - menu->mFirst]);
                MENU_MOVE(0xF394B1);
            } else if (menu->mKind == kCardSaves) {
                MENU_MOVE(0xF394B1);
            }
            menu->mIsNo = 0;
            menu->mStep = 0;
            return 1;
        case 0x1000:
            if (card->x400b_ == 0) {
                SOUND_MOVE();
                if (card->mChosen > 0) {
                    card->mChosen--;
                    if (menu->mShow == fn_7F314578) {
                        if (card->mChosen >= menu->mFirst) {
                            MENU_MOVE(kRowUp[card->mChosen - menu->mFirst]);
                            menu->mIsNewPage = 0;
                        } else {
                            menu->mFirst -= menu->mPageRows;
                            if (menu->mFirst < 0) {
                                menu->mFirst = 0;
                            }
                            MENU_MOVE(0x626FBC);
                            menu->mIsNewPage = 1;
                        }
                    } else if (card->mChosen >= menu->mFirst) {
                        MENU_MOVE(kRowUp[card->mChosen - menu->mFirst]);
                    } else {
                        menu->mFirst -= menu->mPageRows;
                        if (menu->mFirst < 0) {
                            menu->mFirst = 0;
                        }
                    }
                    menu->mShow(menu);
                    return 2;
                }
            }
            break;
        case 0x4000:
            SOUND_MOVE();
            if (card->x400b_ == 0 && card->mChosen < card->mCount - (1 - more)) {
                if (menu->mShow == fn_7F314578) {
                    if (card->mChosen - menu->mFirst < menu->mRows - 1) {
                        MENU_MOVE(kRowDown[card->mChosen - menu->mFirst]);
                        card->mChosen++;
                        menu->mIsNewPage = 0;
                    } else {
                        card->mChosen++;
                        menu->mFirst += menu->mPageRows;
                        MENU_MOVE(0x600C78);
                        menu->mIsNewPage = 1;
                    }
                } else if (card->mChosen - menu->mFirst < menu->mRows) {
                    MENU_MOVE(kRowDown[card->mChosen - menu->mFirst]);
                    card->mChosen++;
                } else {
                    card->mChosen++;
                    menu->mFirst += menu->mPageRows;
                }
                menu->mShow(menu);
                return 2;
            }
            break;
        }
        break;
    }
    return 0;
}

s32 fn_7F316F60(Card* card, const char* prefix, const char* game, const char* company) {
    CardForgetFiles(card);
    CardFindFiles(card, prefix, game, company);
    return 1;
}

s32 fn_7F316FB0(CardMenu* menu) {
    DVDDiskID* disk = fn_8004DB8C();
    Card* card = menu->mCard;

    card->x400b_ = 0;
    card->mResults[card->mSlot] = 0;
    CardRemember(card, card->mSlot);
    fn_7F316F60(card, menu->mPrefix, disk->mGame, disk->mCompany);
    switch (card->mResults[card->mSlot]) {
    case kCardReady:
        if (menu->mKind == kCardSaves || menu->mKind == kCardSavesToo) {
            CardCheckRoom(card, card->mSlot);
        }
        break;
    case kCardBusy:
        return -2;
    }
    switch (card->mResults[card->mSlot]) {
    case kCardReady:
        break;
    case kCardNoFile:
        break;
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardBroken:
    case kCardNoSpace:
    case kCardWrongEncoding:
    case kCardFatal:
        return -1;
    case kCardBusy:
        return -2;
    }
    card->mChosen = 0;
    menu->mFirst = 0;
    if (card->mCount > 0 || menu->mKind == kCardSaves || menu->mKind == kCardSavesToo) {
        if (menu->mKind == kCardSaves || menu->mKind == kCardSavesToo) {
            card->mChosen = card->mCount;
            if (menu->mShow != fn_7F314578 && card->mChosen >= menu->mRows) {
                menu->mFirst = card->mChosen - menu->mRows;
            }
        }
        if (menu->mShow != fn_7F314578) {
            MENU_MOVE(lbl_7F468C60[card->mSlot]);
            MENU_MOVE(lbl_7F468BE0[card->mChosen - menu->mFirst]);
        }
        return 1;
    }
    MENU_MOVE(lbl_7F468C60[card->mSlot]);
    if (menu->mShow != fn_7F314578 && menu->mKind != kCardLoadsPhoto) {
        MENU_MOVE(lbl_7F468BE0[0]);
    }
    return 2;
}

void fn_7F317238(CardMenu* menu) {
    if (menu->mIsFrameShown && menu->mIsNoFiles && menu->x52_) {
        MENU_MOVE(0xA7AF9D);
        menu->mIsFrameShown = 0;
        menu->x52_ = 0;
        menu->mIsNoFiles = 0;
    } else if (menu->mIsFrameShown && !menu->mIsNoFiles && menu->x52_) {
        MENU_MOVE(0x58C164);
        menu->mIsFrameShown = 0;
        menu->x52_ = 0;
    } else if (menu->mIsFrameShown && menu->mIsNoFiles && !menu->x52_) {
        MENU_MOVE(0x17E978);
        menu->mIsFrameShown = 0;
        menu->mIsNoFiles = 0;
    }
}

void fn_7F31733C(CardMenu* menu, s32 isBox) {
    Card* card = menu->mCard;

    if (isBox == 0) {
        if (!menu->mIsFrameShown && !menu->mIsNoFiles && !menu->x52_ && card->mIsThere[0] == 1 && card->mIsThere[1] == 1) {
            MENU_MOVE(0xE2EEAD);
            menu->mIsFrameShown = 1;
            menu->x52_ = 1;
            menu->mIsNoFiles = 1;
        }
        if (!menu->mIsFrameShown && !menu->x52_ && (card->mIsThere[0] != 1 || card->mIsThere[1] != 1)) {
            MENU_MOVE(0x97D19F);
            menu->mIsFrameShown = 1;
            menu->x52_ = 1;
        }
        if (!menu->mIsNoFiles && card->mIsThere[0] == 1 && card->mIsThere[1] == 1) {
            MENU_MOVE(0x2995F9);
            menu->mIsNoFiles = 1;
        } else if (menu->mIsNoFiles && (card->mIsThere[0] != 1 || card->mIsThere[1] != 1)) {
            MENU_MOVE(0xBF671);
            menu->mIsNoFiles = 0;
        }
    } else if (isBox == 1) {
        if (!menu->mIsFrameShown && !menu->mIsNoFiles && !menu->x52_ && card->mIsThere[0] != 1 && card->mIsThere[1] != 1) {
            MENU_MOVE(0x91E190);
            menu->mIsFrameShown = 1;
            menu->mIsNoFiles = 1;
        } else if (!menu->mIsFrameShown && !menu->mIsNoFiles && !menu->x52_) {
            MENU_MOVE(0xE2EEAD);
            menu->mIsFrameShown = 1;
            menu->x52_ = 1;
            menu->mIsNoFiles = 1;
        } else if (!menu->mIsFrameShown && !menu->x52_) {
            MENU_MOVE(0x97D19F);
            menu->mIsFrameShown = 1;
            menu->x52_ = 1;
        }
        if (!menu->mIsNoFiles) {
            MENU_MOVE(0x2995F9);
            menu->mIsNoFiles = 1;
        }
    }
}

void fn_7F3175D0(CardMenu* menu) {
    if (menu->mSlotShown[0] && menu->mSlotShown[1]) {
        MENU_MOVE(0xAB49BF);
        menu->mSlotShown[0] = 0;
        menu->mSlotShown[1] = 0;
        return;
    }
    if (menu->mSlotShown[0]) {
        MENU_MOVE(0x9A88F2);
        menu->mSlotShown[0] = 0;
    }
    if (menu->mSlotShown[1]) {
        MENU_MOVE(0x9A88F3);
        menu->mSlotShown[1] = 0;
    }
}

/* The pictures of the slots come and go with the cards. */
static void CardShowSlots(CardMenu* menu) {
    Card* card = menu->mCard;

    if (!menu->mSlotShown[0] && card->mIsThere[0] == 1 && !menu->mSlotShown[1] && card->mIsThere[1] == 1) {
        MENU_MOVE(0xA688B8);
        menu->mSlotShown[0] = 1;
        menu->mSlotShown[1] = 1;
        return;
    }
    if (!menu->mSlotShown[0] && card->mIsThere[0] == 1) {
        MENU_MOVE(0x18286F);
        menu->mSlotShown[0] = 1;
    } else if (menu->mSlotShown[0] && card->mIsThere[0] != 1) {
        MENU_MOVE(0x9A88F2);
        menu->mSlotShown[0] = 0;
    }
    if (!menu->mSlotShown[1] && card->mIsThere[1] == 1) {
        MENU_MOVE(0x182870);
        menu->mSlotShown[1] = 1;
    } else if (menu->mSlotShown[1] && card->mIsThere[1] != 1) {
        MENU_MOVE(0x9A88F3);
        menu->mSlotShown[1] = 0;
    }
}

void fn_7F3177EC(CardMenu* menu) {
    if (menu->x52_) {
        MENU_MOVE(0x757DF1);
        menu->x52_ = 0;
    }
}

void fn_7F317840(CardMenu* menu) {
    if (!menu->x52_) {
        MENU_MOVE(0x788D30);
        menu->x52_ = 1;
    }
}

s32 fn_7F317894(CardMenu* menu) {
    Card* card = menu->mCard;

    CardLook(card);
    if (card->mResults[0] == kCardBusy || card->mResults[1] == kCardBusy) {
        return -3;
    }
    CardShowSlots(menu);
    if (card->mIsThere[0] != 1 && card->mIsThere[1] != 1) {
        fn_7F31733C(menu, 1);
        return -2;
    }
    if (card->mSlot == -1) {
        if (card->mIsThere[0] == 1) {
            card->mSlot = 0;
        } else {
            card->mSlot = 1;
        }
    } else if (card->mIsThere[0] != 1 && card->mSlot == 0) {
        card->mSlot = 1;
    } else if (card->mIsThere[1] != 1 && card->mSlot == 1) {
        card->mSlot = 0;
    }
    if (card->mSlot == 0) {
        MENU_MOVE(0x59CE9A);
        card->mSlot = 0;
    } else {
        MENU_MOVE(0x59CE9B);
        card->mSlot = 1;
    }
    fn_7F31733C(menu, 0);
    return 0;
}

s32 fn_7F3179F0(CardMenu* menu) {
    Card* card = menu->mCard;
    s32 before = card->mSlot;
    s32 pressed = menu->mPad->mPressed;

    CardLook(card);
    if (card->mIsThere[0] != 1 && card->mIsThere[1] != 1) {
        return fn_7F317894(menu);
    }
    if (card->mIsThere[0] != 1 && card->mSlot == 0) {
        card->mSlot = 1;
    } else if (card->mIsThere[1] != 1 && card->mSlot == 1) {
        card->mSlot = 0;
    }
    if (before != card->mSlot) {
        MENU_MOVE(kSlotMarked[card->mSlot]);
    }
    CardShowSlots(menu);
    fn_7F31733C(menu, 0);
    switch (pressed) {
    case 0x20:
        SOUND_NO();
        return -1;
    case 0x80:
        SOUND_YES();
        if (card->mSlot == 0 && menu->mSlotShown[1]) {
            MENU_MOVE(0x9A88F3);
            menu->mSlotShown[1] = 0;
        } else if (card->mSlot == 1 && menu->mSlotShown[0]) {
            MENU_MOVE(0x9A88F2);
            menu->mSlotShown[0] = 0;
        }
        return 1;
    case 0x1000:
    case 0x4000:
        SOUND_MOVE();
        if (card->mIsThere[0] == 1 || card->mIsThere[1] == 1) {
            if (card->mSlot == 0) {
                if (card->mIsThere[1] == 1) {
                    card->mSlot = 1;
                    MENU_MOVE(kSlotMarked[1]);
                }
            } else if (card->mSlot == 1) {
                if (card->mIsThere[0] == 1) {
                    card->mSlot = 0;
                    MENU_MOVE(kSlotMarked[0]);
                }
            }
        }
        break;
    }
    return 0;
}

/* Whether a text of the line at the bottom has two lines in the player's language. */
s32 fn_7F317C5C(s32 what) {
    switch (what) {
    case 0:
        switch (GameLanguage) {
        case 3:
            return 1;
        }
        break;
    case 1:
        switch (GameLanguage) {
        case 4:
        case 7:
            return 1;
        }
        break;
    case 2:
        switch (GameLanguage) {
        case 3:
        case 6:
            break;
        case 2:
        case 4:
        case 5:
        case 7:
            return 1;
        }
        break;
    case 3:
        switch (GameLanguage) {
        case 3:
        case 7:
            return 1;
        }
        break;
    case 4:
        switch (GameLanguage) {
        case 4:
            return 1;
        }
        break;
    case 5:
        switch (GameLanguage) {
        case 3:
        case 6:
            break;
        case 2:
        case 4:
        case 5:
        case 7:
            return 1;
        }
        break;
    }
    return 0;
}

#define SHOW_TEXT(text)     fn_7F3143B8(self->mWindow, text, 0, 0, 720, gFontMargin + 38)

static void LoadMenuUpdate(CardScreen* self) {
    char* text;
    CARDStat* file;
    DVDDiskID* disk;

    switch (self->mState) {
    case kCardBegins:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mCard.mSlot = -1;
        self->mState = kCardChoosesCard;
        self->mMenu.x53_ = 0;
        break;
    case kCardChoosesCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F317894(&self->mMenu)) {
        case -1:
            break;
        case 0:
            fn_7F317840(&self->mMenu);
            self->mState = kCardShowsCard;
            break;
        case -2:
            self->mState = kCardError;
            break;
        case -3:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case kCardShowsCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3179F0(&self->mMenu)) {
        case 0:
            break;
        case 1:
            self->mState = kCardReadsFiles;
            break;
        case -1:
            self->mResult = -1;
            self->mState = kCardLeaves;
            if (self->mKind == kCardLoads) {
                TitleSend(kTitleFadeIn);
            }
            break;
        case -2:
            self->mState = kCardError;
            break;
        }
        break;
    case kCardReadsFiles:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F316FB0(&self->mMenu)) {
        case 0:
            break;
        case 1:
            self->mState = kCardAsksFile;
            if (self->mMenu.mIsNoFiles
                && ((self->mCard.mCount == 0 && (self->mKind == kCardSaves || self->mKind == kCardSavesToo))
                    || (self->mMenu.mKind == kCardLoads && self->mCard.mCount == 1))) {
                MOVE(0xBF671);
                self->mMenu.mIsNoFiles = 0;
            } else if (!self->mMenu.mIsNoFiles
                && ((self->mCard.mCount > 0 && (self->mKind == kCardSaves || self->mKind == kCardSavesToo))
                    || (self->mMenu.mKind == kCardLoads && self->mCard.mCount > 1))) {
                MOVE(0x2995F9);
                self->mMenu.mIsNoFiles = 1;
            }
            break;
        case 2:
            text = fn_7F314F14(self->mKind, 1);
            SHOW_TEXT(text);
            self->mIsTwoLines = 0;
            self->mState = kCardIsEmpty;
            if (self->mMenu.mIsNoFiles) {
                MOVE(0xBF671);
                self->mMenu.mIsNoFiles = 0;
            }
            break;
        case -1:
            self->mState = kCardError;
            break;
        case -2:
            self->mState = kCardReadsFiles;
            break;
        }
        break;
    case kCardShowsFiles:
        self->mBox.mIsShown = 0;
        MOVE(lbl_7F468C60[self->mCard.mSlot]);
        MOVE(lbl_7F468BE0[self->mCard.mChosen - self->mMenu.mFirst]);
        self->mState = kCardAsksFile;
        break;
    case kCardAsksFile:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3169AC(&self->mMenu)) {
        case 1:
            if (self->mKind == kCardLoads) {
                text = fn_7F314F14(self->mKind, 24);
                SHOW_TEXT(text);
                self->mIsTwoLines = fn_7F317C5C(0);
            } else {
                if (self->mCard.mChosen < self->mCard.mCount) {
                    text = fn_7F314F14(self->mKind, 32);
                    self->mIsTwoLines = fn_7F317C5C(1);
                } else {
                    text = fn_7F314F14(self->mKind, 19);
                    self->mIsTwoLines = fn_7F317C5C(2);
                }
                SHOW_TEXT(text);
            }
            self->mState = kCardChoosesFile;
            break;
        case -2:
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case kCardChoosesFile:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F31676C(&self->mMenu)) {
        case 1:
            SHOW_TEXT("");
            self->mState = kCardWarns;
            break;
        case -2:
            self->mHasText = 0;
            self->mState = kCardAsksFile;
            break;
        }
        break;
    case kCardWarns:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        if (self->mKind == kCardLoads) {
            self->mBox.mKind = 11;
            self->mState = kCardWaits;
            self->mWait = 30;
        } else {
            self->mBox.mKind = 10;
            self->mState = kCardWorks;
        }
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        MOVE(0x265FB5);
        break;
    case kCardWaits:
        self->mWait--;
        if (self->mWait < 0) {
            self->mState = kCardWorks;
        }
        break;
    case kCardWorks:
        self->mHasText = 1;
        self->mBox.mIsShown = 1;
        switch (fn_7F316694(&self->mMenu)) {
        case 0:
            break;
        case 1:
            if (self->mKind == kCardLoads) {
                file = &self->mCard.mFiles[self->mCard.mChosen];
                MOVE(0x9EC033);
                if (file->mName[0x1B] & 2) {
                    TitleSend(kTitleFadeIn);
                    self->mResult = 2;
                    if (self->mMenu.mShow != fn_7F314578) {
                        MOVE(lbl_7F468C08[self->mCard.mChosen - self->mMenu.mFirst]);
                    }
                    MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                    self->mState = kCardLeaves;
                } else {
                    text = fn_7F314F14(self->mKind, 27);
                    SHOW_TEXT(text);
                    self->mIsTwoLines = fn_7F317C5C(5);
                    MOVE(0xF394B1);
                    self->mState = kCardLoaded;
                }
            } else {
                disk = fn_8004DB8C();
                fn_7F316F60(&self->mCard, self->mMenu.mPrefix, disk->mGame, disk->mCompany);
                self->mMenu.x53_ = 1;
                self->mState = kCardSaved;
                text = fn_7F314F14(self->mKind, 22);
                SHOW_TEXT(text);
                self->mIsTwoLines = 0;
                MOVE(0x9EC033);
                self->mSaves = 1;
            }
            break;
        case -1:
            switch (self->mCard.mResults[self->mCard.mSlot]) {
            case 1:
            case 0:
            case -1:
            case -2:
            case -3:
            case -4:
            case -5:
            case -6:
            case -7:
            case -8:
            case -9:
            case -10:
            case -11:
            case -12:
            case -13:
            case -14:
            case -128:
                if (self->mKind == kCardLoads || self->mKind == kCardLoadsPhoto) {
                    self->mState = kCardLoadFailed;
                } else {
                    self->mState = kCardSaveFailed;
                }
                MOVE(lbl_7F468C08[self->mCard.mChosen - self->mMenu.mFirst]);
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                fn_7F3175D0(&self->mMenu);
                MOVE(0x9EC033);
                break;
            case kCardOtherVersion:
            case kCardWrongSum:
                self->mState = kCardError;
                MOVE(0x9EC033);
                break;
            }
            break;
        case -2:
            self->mState = kCardAsksFile;
            MOVE(0x9EC033);
            break;
        }
        break;
    case kCardSaved:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F314D8C(&self->mMenu)) {
        case 0:
            break;
        default:
            self->mHasText = 0;
            if (self->mMenu.mShow != fn_7F314578) {
                MOVE(lbl_7F468C08[self->mCard.mChosen - self->mMenu.mFirst]);
            }
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            self->mState = kCardLeaves;
            break;
        }
        break;
    case kCardLoaded:
        self->mBox.mIsShown = 0;
        self->mHasText = 1;
        switch ((s32)self->mPad.mPressed) {
        case 0x20:
            SOUND_NO();
            MOVE(0x124C8C);
            if (self->mMenu.mShow != fn_7F314578) {
                MOVE(lbl_7F468C08[self->mCard.mChosen - self->mMenu.mFirst]);
            }
            self->mState = kCardAsksFile;
            break;
        case 0x80:
            SOUND_YES();
            TitleSend(kTitleEnd);
            if (self->mIsNo == 0) {
                self->mResult = 1;
            } else {
                self->mResult = 0;
            }
            MOVE(0x124C8C);
            if (self->mMenu.mShow != fn_7F314578) {
                MOVE(lbl_7F468C08[self->mCard.mChosen - self->mMenu.mFirst]);
            }
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            self->mState = kCardLeaves;
            break;
        case 0x2000:
        case 0x8000:
            SOUND_MOVE();
            self->mIsNo ^= 1;
            if (self->mIsNo == 1) {
                MOVE(0x5FF838);
            } else {
                MOVE(0x5A5685);
            }
            break;
        }
        break;
    case kCardIsEmpty:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        if (CardProbe(self->mCard.mSlot) != 0) {
            self->mCard.mWasRemoved = 0;
            if (self->mMenu.mShow == fn_7F314578) {
                MOVE(0x124C8C);
            }
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            self->mState = kCardChoosesCard;
            break;
        }
        switch (fn_7F314D8C(&self->mMenu)) {
        case 0:
            break;
        default:
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            self->mState = kCardChoosesCard;
            break;
        }
        break;
    case kCardLoadFailed:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kCardAsks;
        self->mBox.mKind = 22;
        break;
    case kCardSaveFailed:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kCardAsks;
        self->mBox.mKind = 17;
        break;
    case kCardError:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kCardAsks;
        fn_7F315530(&self->mCard, &self->mBox.mKind);
        break;
    case kCardAsks:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mChoice = 0;
        fn_7F31733C(&self->mMenu, 1);
        fn_7F3177EC(&self->mMenu);
        MOVE(0x49CACD);
        self->x7c_ = 0;
        self->mState = kCardAnswers;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        break;
    case kCardAnswers:
        self->mBox.mIsShown = 1;
        CardAnswer(self);
        break;
    case kCardLeaves:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kCardCloses;
        fn_7F3175D0(&self->mMenu);
        fn_7F317238(&self->mMenu);
        if (self->mKind == kCardLoads) {
            MOVE(0x5BC175);
        } else {
            MOVE(0xB0C98F);
        }
        self->mWait = 5;
        break;
    case kCardCloses:
        self->mWait--;
        if (self->mWait <= 0) {
            if (self->mKind == kCardSaves) {
                CardTellOwner(self);
            }
            self->mState = kCardEnds;
        }
        break;
    case kCardEnds:
        self->mHasText = 0;
        if (self->mKind == kCardSaves) {
            CardTellOwner(self);
        }
        CardCallScript(self);
        ActorEnd(self);
        break;
    }
}

/* The names in the list are written when a movement of it ends. */
static void CardLayoutEvent(void* data, s32 event) {
    CardScreen* self = data;
    Picture* chosen;
    Picture* first;
    GXColor color;

    switch (event) {
    case 0xBB0F14:
    case 0xBB0F15:
        first = self->mMenu.mRow[0][kRowBack];
        chosen = self->mMenu.mRow[self->mCard.mChosen - self->mMenu.mFirst][kRowBack];
        color = *(GXColor*)&chosen->r;
        if (first->a > chosen->a) {
            *(GXColor*)&chosen->r = *(GXColor*)&first->r;
            *(GXColor*)&first->r = color;
        }
    case 0x5A7E60:
    case 0x5A7E61:
        fn_7F3147A8(&self->mMenu);
        break;
    default:
        switch (self->mState) {
        case kCardAsksFile:
        case kCardChoosesFile:
        case kCardWorks:
        case kCardLoaded:
        case kCardIsEmpty:
        case kCardSaved:
        case kCardError:
        case kCardLeaves:
            fn_7F3147A8(&self->mMenu);
            break;
        case kCardBegins:
        case kCardChoosesCard:
        case kCardShowsCard:
        case kCardReadsFiles:
        case kCardShowsFiles:
        case kCardWarns:
        case kCardWaits:
        case kCardUnused:
        case kCardLoadFailed:
        case kCardSaveFailed:
        case kCardAsks:
        case kCardAnswers:
            break;
        }
        break;
    }
}

/* Looks at its messages and does nothing with them. */
static void CardMessages(CardScreen* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        message++;
    }
}

static void CardScreenUpdate(CardScreen* self) {
    CardMessages(self);
    CardProbe(0);
    CardProbe(1);
    if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mIsMoving = 0;
        if (self->mQueueWrite != self->mQueueRead) {
            fn_7F2E4C98(self->mLayout, fn_7F31438C(self->mQueue, &self->mQueueRead));
            self->mIsMoving = 1;
        }
    } else {
        self->mIsMoving = 1;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
    if (self->mIsMoving == 0) {
        LoadMenuUpdate(self);
    }
    if (self->mBox.mIsShown != 0) {
        CardDrawBox(self);
    } else {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    }
    if (self->mHasText != 0) {
        if (self->mIsTwoLines != 0) {
            fn_7F314524(self->mWindow, 131, 310, 480, 52, 720, 80, 0, 0, 0x80909090);
        } else {
            s32 height = gFontMargin + 38;

            fn_7F314524(self->mWindow, 131, 320, 480, height * 16 / 24, 720, height, 0, 0, 0x80909090);
        }
    }
}

static void CardScreenEnd(CardScreen* self) {
    CardEnd();
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    fn_7F319298(&self->mBox);
}

void fn_7F318E44(CardMenu* menu, Card* card, PadRepeat* pad, char prefix) {
    menu->mCard = card;
    menu->mPad = pad;
    menu->mIsNo = 0;
    menu->mFirst = 0;
    menu->mStep = 0;
    menu->mPrefix[0] = prefix;
    menu->mPrefix[1] = 0;
    menu->x53_ = 0;
    menu->x54_ = 0;
}

void fn_7F318E70(CardMenu* menu, s32 layout, s32* queue, s32* write, s32* read, const LetterSizes* letters, s32 keepsPlaces, s32 rows,
                 s32 pageRows) {
    fn_7F314338(queue, write, read);
    menu->mLayout = layout;
    menu->mQueue = queue;
    menu->mQueueWrite = write;
    menu->mQueueRead = read;
    menu->mLetters = letters;
    menu->mKeepsPlaces = keepsPlaces;
    menu->mRows = rows;
    menu->mPageRows = pageRows;
}

void fn_7F318EE8(CardMenu* menu, void (*show)(CardMenu* menu), s32 hasMore) {
    s32 i, k;
    s32 rows = menu->mRows;
    s32 layout = menu->mLayout;

    menu->mShow = show;
    if (show == fn_7F314578) {
        menu->mStage = fn_7F2E4FB0(layout, 0x38E71E);
        menu->x70_ = fn_7F2E4FB0(layout, 0x949711);
        menu->mPhoto = fn_7F2E4FB0(layout, 0xBB3B70);
        for (i = 0; i <= rows; i++) {
            for (k = 0; k <= 1; k++) {
                menu->mRow[i][k] = fn_7F2E4FB0(layout, kRowPictures[i][k]);
            }
        }
    } else if (show == fn_7F3147A8) {
        menu->mStage = fn_7F2E4FB0(layout, 0x38E71E);
        menu->mMoreAbove = fn_7F2E4FB0(layout, 0x30307B);
        menu->mMoreBelow = fn_7F2E4FB0(layout, 0xB9780E);
        if (hasMore) {
            menu->x78_[0] = fn_7F2E4FB0(layout, 0x25516A);
            menu->x78_[1] = fn_7F2E4FB0(layout, 0x780F65);
            menu->x78_[2] = fn_7F2E4FB0(layout, 0x1CF27F);
            menu->x78_[3] = fn_7F2E4FB0(layout, 0x798F30);
            menu->x78_[4] = fn_7F2E4FB0(layout, 0xC0DE3A);
        }
        menu->x70_ = NULL;
        for (i = 0; i <= rows; i++) {
            menu->mRow[i][kRowRoot] = fn_7F2E4FB0(layout, kRowPictures[i][0]);
            for (k = 2; k <= 8; k++) {
                menu->mRow[i][k] = fn_7F2E4FB0(layout, kRowPictures[i][k]);
            }
        }
    }
    menu->mPage = fn_7F2E4FB0(layout, 0x808C44);
    menu->mPages = fn_7F2E4FB0(layout, 0x808C46);
    menu->mSlotShown[0] = 0;
    menu->mSlotShown[0] = 0;        /* the game's mistake: the other one is meant */
    menu->mIsFrameShown = 0;
    menu->x52_ = 0;
    menu->mIsNoFiles = 0;
}

void fn_7F31912C(CardMenu* menu, void* pixels) {
    Picture* photo = menu->mPhoto;

    GXInitTexObj(&photo->mTexture, pixels, 512, 366, 6, 0, 0, 0);
    GXInitTexObjLOD(&photo->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    photo->mFlags &= ~kPictureNoTexture;
    photo->mPart.mLeft = photo->mWhole.mLeft = 0;
    photo->mPart.mTop = photo->mWhole.mTop = 0;
    photo->mPart.mWidth = photo->mWhole.mWidth = 512;
    photo->mPart.mHeight = photo->mWhole.mHeight = 368;
    photo->mFound = NULL;
    photo->mSet = 0;
}

void fn_7F3191E4(CardMenu* menu, GXTexObj* texture) {
    fn_7F2E4010(menu->mPhoto, texture);
}

void fn_7F319208(CardMenu* menu, GXTexObj* texture) {
    fn_7F2E4010(menu->x70_, texture);
}

void fn_7F31922C(CardMenu* menu, s32 kind, s32 boxKind) {
    menu->mKind = kind;
    menu->mBoxKind = &boxKind;
}

static void CardReadOptions(CardScreen* self) {
    self->mLayout = -1;
    self->mScript = 0;
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
}

void fn_7F319298(CardBox* box) {
    if (box->mWindows[0] != NULL) {
        ActorEndIfAlive(box->mWindows[0]);
        box->mWindows[0] = NULL;
    }
    if (box->mWindows[1] != NULL) {
        ActorEndIfAlive(box->mWindows[1]);
        box->mWindows[1] = NULL;
    }
    if (box->mWindows[2] != NULL) {
        ActorEndIfAlive(box->mWindows[2]);
        box->mWindows[2] = NULL;
    }
    if (box->mWindows[3] != NULL) {
        ActorEndIfAlive(box->mWindows[3]);
        box->mWindows[3] = NULL;
    }
}

s32 fn_7F319320(CardBox* box, s32* textKind) {
    box->mColors[0] = 0x90909080;
    box->mColors[1] = 0x90909080;
    box->mColors[2] = 0x90909080;
    box->mChoice = 0;
    box->mHasCursor = 0;
    box->mIsShown = 0;
    box->mTextKind = textKind;
    if (*box->mTextKind == kCardSaves) {
        box->mWindows[0] = fn_7F19CF78(512, 512);
        box->mWindows[1] = fn_7F19CF78(512, 32);
        box->mWindows[2] = fn_7F19CF78(512, 32);
        box->mWindows[3] = fn_7F19CF78(576, 32);
    } else {
        box->mWindows[0] = fn_7F19CE98(512, 512, 0);
        box->mWindows[1] = fn_7F19CE98(512, 32, 1);
        box->mWindows[2] = fn_7F19CE98(512, 32, 1);
        box->mWindows[3] = fn_7F19CE98(576, 32, 1);
    }
    return 0;
}

void fn_7F319418(s32 layout, CardBox* box, s32 picture) {
    box->mCursor = fn_7F2E4FB0(layout, 0x8ADB1F);
    box->mPicture = fn_7F2E4FB0(layout, picture);
}

static s32 CardScreenInit(CardScreen* self, s32 name) {
    s32 move;

    self->mName = name;
    self->mState = kCardBegins;
    self->mResult = 0;
    self->mSaves = 0;
    CardReadOptions(self);
    switch (self->mKind) {
    case kCardLoads:
    case kCardSavesToo:
        self->mLayout = fn_7F2E4AE4(0x97EBA6, 4, 0, 0);
        self->mWindow = fn_7F19CE98(512, 64, 1);
        break;
    case kCardSaves:
        self->mLayout = fn_7F2E4AE4(0x97EBA6, 4, 3, 0x2000);
        self->mWindow = fn_7F19CF78(512, 64);
        break;
    }
    ActorLink(self, self->mWindow);
    fn_7F318E44(&self->mMenu, &self->mCard, &self->mPad, 'g');
    fn_7F318E70(&self->mMenu, self->mLayout, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &lbl_7F468460, 1, 7, 1);
    fn_7F318EE8(&self->mMenu, fn_7F3147A8, 0);
    fn_7F31922C(&self->mMenu, self->mKind, self->mBox.mKind);
    switch (self->mKind) {
    case kCardLoads:
        move = 0x7FEE8D;
        break;
    case kCardSaves:
    case kCardSavesToo:
        move = 0xD4F6A7;
        break;
    }
    MOVE(move);
    fn_7F2E57F8(self->mLayout);
    fn_7F2E4B6C(self->mLayout, self, CardLayoutEvent);
    CardBegin(&self->mCard);
    if (fn_7F319320(&self->mBox, &self->mKind) < 0) {
        return -1;
    }
    fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
    return 0;
}

void* fn_7F319648(s32 name, s32 map) {
    CardScreen* self = ActorNew(6, 0x2000, sizeof(CardScreen), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CardScreenUpdate, (ActorFunc)CardScreenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        self->mKind = kCardLoads;
        if (CardScreenInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
        GameStatusSet(0x200);
        TitleSend(kTitleFadeOut);
    }
    return self;
}

void* fn_7F319718(s32 name, s32 map) {
    CardScreen* self = GV_AllocMemory(sizeof(CardScreen));

    if (self != NULL) {
        MemClear(self, sizeof(CardScreen));
        ActorSetFree(self, CodecFreeLater);
        ActorSetFlags(self, 0x4000);
        ActorSetGroups(self, 7);
        ActorInsert(1, &self->mActor, 0x1FF);
        ActorSetFuncs(self, (ActorFunc)CardScreenUpdate, (ActorFunc)CardScreenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mKind = kCardSaves;
        if (CardScreenInit(self, 0x14E6D9) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F319808(s32 name, s32 map) {
    CardScreen* self = ActorNew(6, 0x2000, sizeof(CardScreen), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CardScreenUpdate, (ActorFunc)CardScreenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        self->mKind = kCardSavesToo;
        if (CardScreenInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
        GameStatusSet(0x200);
        TitleSend(kTitleFadeOut);
    }
    return self;
}
