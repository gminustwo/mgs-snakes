#include "Game/MemoryCard.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/ScriptCode.h"
#include "Game/CardMenu.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"

/* The game's files on a memory card. A card is mounted for each action anew. A file is a cover for the console's own menu in the first sector
   and then the play or a photo. */

enum { kProbeTries = 100 };
enum { kSectorAtLeast = 512 };                  /* what is read is a multiple of it */
enum { kMostSeconds = 99 * 3600 + 59 * 60 + 59 };

void fn_80006A08(s32 on);                       /* sets 801E8068: 1 while something is written */

static u8 sIsUsed;                              /* 80581468  one of the screens is there */
static u8 sIsReady;                             /* 80581469 */
static s32 sNeedsFiles;                         /* 8058146C  a guess: nothing reads it */
static s32 sNeedsSectors;                       /* 80581470 */
static s32 sPhotoSize;                          /* 80581474 */
static s32 sPlaySize;                           /* 80581478 */
static u8 sSecrets;                             /* 8058147C */
static s32 sHasSaves;                           /* 80581480 */
static Card* sCard;                             /* 80581484 */

/* A field of another copy of gState. The second cast keeps the compiler from working out the first field's place, 0, by itself. */
#define FIELD_IN(state, field)  (*(s16*)((char*)(state) + ((s32)&gState->field - (s32)(char*)gState)))
#define LONG_IN(state, field)   (*(s32*)((char*)(state) + ((s32)&gState->field - (s32)(char*)gState)))

static s32 CardProbeSizes(s32 slot, s32* megabits, s32* sectorSize);
static s32 FormatMounted(Card* card);
static s32 DeleteNamed(Card* card);
static s32 FindFiles(Card* card, const char* prefix, const char* game, const char* company);
static s32 CheckBlocks(Card* card);
static s32 OpenFile(Card* card, const char* name, u8 isNew, s32 size);
static s32 WriteFile(Card* card, const void* data, s32 size, s32 kind);
static s32 WriteCover(Card* card, s32 kind);
static s32 ReadFile(Card* card, void* to, s32 size);
static s32 CloseFile(Card* card);
static s32 GiveNewName(Card* card);
static s32 GivePhotoName(Card* card);
static void MakeHead(SaveHead* head);
static void PackPlay(SaveData* save);
static s32 UnpackPlay(SaveData* save);
static void MakeSaveName(Card* card);
static void MakeName(Card* card, char* name);
static void TakeChosenName(Card* card);
static void MakeTexts(char* title, char* comment, s32 kind, const char* name);
static void DifficultyLetter(s32 difficulty, char* letter);
static void WasRemoved(s32 slot, s32 result);

void CardsInit(void) {
    if (!sIsReady) {
        CARDInit();
        sHasSaves = 0;
        sSecrets = 0;
        sIsReady = 1;
        sIsUsed = 0;
        sCard = NULL;
        sNeedsSectors = 3;
        sNeedsFiles = 3;
        sPlaySize = 0x37A0;
        sPhotoSize = 0x3FFF;
    }
}

void CardBegin(Card* card) {
    s32 i;

    card->mMounted = 0;
    card->mIsMounted = 0;
    card->x400b_ = 0;
    card->mIsThere[0] = 0;
    card->mIsThere[1] = 0;
    card->mSlot = -1;
    card->mHasBlocks = -1;
    card->mWasRemoved = 0;
    card->mCount = 0;
    card->mFound = 0;
    card->mChosen = 0;
    for (i = 0; i < kCardMostFiles; i++) {
        card->mIsFound[i] = 0;
    }
    sCard = card;
    sIsUsed = 1;
}

void CardEnd(void) {
    sCard = NULL;
    sIsUsed = 0;
}

s32 CardHasSaves(void) {
    return sHasSaves;
}

s32 CardSetHasSaves(s32 has) {
    sHasSaves = has;
    return 1;
}

u8 CardSecrets(void) {
    return sSecrets;
}

void CardSetSecrets(u8 secrets) {
    sSecrets = secrets;
}

void CardAddSecrets(void) {
    sSecrets |= gState->x0a_;
}

void CardRemember(Card* card, s32 slot) {
    if (sIsUsed) {
        switch (CardMount(card)) {
        case kCardReady:
            CARDGetSerialNo(slot, &card->mSerial);
            break;
        case kCardBusy:
        case kCardWrongDevice:
        case kCardNoCard:
        case kCardIoError:
        case kCardBroken:
        case kCardWrongEncoding:
        case kCardFatal:
            break;
        }
        CardUnmount(card);
    }
}

u8 CardIsSame(Card* card, s32 slot) {
    s32 result = 1;
    u64 serial;

    if (sIsUsed) {
        result = CardMount(card);
        switch (result) {
        case kCardReady:
            CARDGetSerialNo(slot, &serial);
            if (serial != card->mSerial) {
                result = 0;
            } else {
                result = 1;
            }
            break;
        case kCardBusy:
        case kCardWrongDevice:
        case kCardNoCard:
        case kCardIoError:
        case kCardBroken:
        case kCardWrongEncoding:
        case kCardFatal:
            break;
        }
        CardUnmount(card);
    }
    return result;
}

s32 CardLookIn(Card* card, s32 slot) {
    s32 result = CardProbe(slot);

    switch (result) {
    case kCardReady:
    case kCardWrongDevice:
        card->mIsThere[slot] = 1;
        break;
    case kCardBusy:
    case kCardNoCard:
    case kCardFatal:
        card->mIsThere[slot] = 0;
        break;
    }
    return result;
}

void CardLook(Card* card) {
    s32 i;
    s32 result;

    if (sIsUsed) {
        for (i = 0; i < 2; i++) {
            result = CardProbe(i);
            switch (result) {
            case kCardReady:
            case kCardWrongDevice:
                card->mIsThere[i] = 1;
                break;
            case kCardBusy:
            case kCardNoCard:
            case kCardFatal:
                card->mIsThere[i] = 0;
                break;
            }
            card->mResults[i] = result;
        }
    }
}

s32 CardProbe(s32 slot) {
    s32 megabits;
    s32 sectorSize;
    s32 i;
    s32 result = kCardFatal;

    if (sIsUsed) {
        for (i = 0; i < kProbeTries; i++) {
            result = CARDProbeEx(slot, &megabits, &sectorSize);
            if (result == kCardReady) {
                break;
            }
        }
    }
    return result;
}

static s32 CardProbeSizes(s32 slot, s32* megabits, s32* sectorSize) {
    s32 i;
    s32 result = kCardFatal;

    if (sIsUsed) {
        for (i = 0; i < kProbeTries; i++) {
            result = CARDProbeEx(slot, megabits, sectorSize);
            if (result == kCardReady) {
                break;
            }
        }
    }
    return result;
}

s32 CardMount(Card* card) {
    s32 megabits;
    s32 sectorSize;
    s32 result = kCardFatal;

    if (sIsUsed && card->mIsMounted == 0 && (card->mSlot == 0 || card->mSlot == 1)) {
        result = CardProbeSizes(card->mSlot, &megabits, &sectorSize);
        if (result == kCardReady) {
            result = CARDMount(card->mSlot, card->mWork, WasRemoved);
            if (result == kCardReady || result == kCardBroken || result == kCardWrongEncoding) {
                card->mMounted = card->mSlot;
                card->mIsMounted = 1;
                result = CARDCheck(card->mSlot);
                if (result == kCardReady) {
                    CARDGetSectorSize(card->mMounted, &card->mSectorSize);
                }
            }
        }
    }
    return result;
}

s32 CardUnmount(Card* card) {
    s32 result = 0;

    if (card->mIsMounted) {
        result = CARDUnmount(card->mMounted);
    }
    card->mIsMounted = 0;
    card->mWasRemoved = 0;
    card->mIsOpen = 0;
    return result;
}

s32 CardFormat(Card* card) {
    s32 result = CardMount(card);

    switch (result) {
    case kCardReady:
    case kCardBroken:
    case kCardWrongEncoding:
        result = FormatMounted(card);
        break;
    case kCardBusy:
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardFatal:
        break;
    }
    CardUnmount(card);
    return result;
}

static s32 FormatMounted(Card* card) {
    return CARDFormat(card->mMounted);
}

s32 CardDelete(Card* card) {
    s32 result = CardMount(card);

    switch (result) {
    case kCardReady:
        result = DeleteNamed(card);
        break;
    case kCardBusy:
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardBroken:
    case kCardWrongEncoding:
    case kCardFatal:
        break;
    }
    CardUnmount(card);
    return result;
}

static s32 DeleteNamed(Card* card) {
    return CARDDelete(card->mMounted, card->mSaveName);
}

void CardForgetFiles(Card* card) {
    s32 i;

    if (sIsUsed) {
        card->mFound = 0;
        card->mCount = 0;
        for (i = 0; i < kCardMostFiles; i++) {
            card->mIsFound[i] = 0;
        }
    }
}

s32 CardFindFiles(Card* card, const char* prefix, const char* game, const char* company) {
    return CardFindFilesIn(card, prefix, game, company, card->mSlot);
}

s32 CardFindFilesIn(Card* card, const char* prefix, const char* game, const char* company, s32 slot) {
    s32 result;

    card->mSlot = slot;
    result = CardMount(card);
    switch (result) {
    case kCardReady:
        result = FindFiles(card, prefix, game, company);
        break;
    case kCardBusy:
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardBroken:
    case kCardWrongEncoding:
    case kCardFatal:
        break;
    }
    card->mResults[slot] = result;
    CardUnmount(card);
    return result;
}

/* Those of this game whose names begin with the prefix. */
static s32 FindFiles(Card* card, const char* prefix, const char* game, const char* company) {
    s32 result = kCardFatal;
    s32 i;
    s32 found;
    CARDStat* file;
    u32 length;

    if (sIsUsed) {
        for (i = 0; i < kCardMostFiles; i++) {
            found = card->mFound;
            file = &card->mFiles[found];
            length = strlen(prefix);
            result = CARDGetStatus(card->mMounted, i, file);
            switch (result) {
            case kCardReady:
                if (strncmp(file->mCompany, company, 2) == 0 && strncmp(file->mGame, game, 4) == 0 &&
                    strncmp(file->mName, prefix, length) == 0) {
                    card->mIsFound[found] = 1;
                    card->mFound++;
                    card->mCount++;
                }
                break;
            case kCardNoFile:
                result = kCardReady;
                break;
            case kCardBusy:
            case kCardNoCard:
            case kCardNoPermission:
            case kCardFatal:
                break;
            }
        }
    }
    return result;
}

s32 CardCheckRoom(Card* card, s32 slot) {
    s32 result;

    card->mSlot = slot;
    result = CardMount(card);
    switch (result) {
    case kCardReady:
        result = CheckBlocks(card);
        switch (result) {
        case kCardReady:
            if (card->mHasBlocks) {
                card->mHasRoom = 1;
                result = kCardReady;
            } else {
                card->mHasRoom = 0;
                result = kCardNoSpace;
            }
            break;
        case kCardBusy:
        case kCardNoCard:
        case kCardBroken:
        case kCardFatal:
            break;
        }
        break;
    case kCardBusy:
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardBroken:
    case kCardWrongEncoding:
    case kCardFatal:
        break;
    }
    CardUnmount(card);
    card->mResults[slot] = result;
    return result;
}

static s32 CheckBlocks(Card* card) {
    s32 result = kCardFatal;

    if (sIsUsed) {
        result = CARDFreeBlocks(card->mMounted, &card->mFreeBytes, &card->mFreeFiles);
        if (result == kCardReady) {
            if (card->mFreeFiles > 0 && card->mFreeBytes >= sNeedsSectors * card->mSectorSize) {
                card->mHasBlocks = 1;
            } else {
                card->mHasBlocks = 0;
            }
        }
    }
    return result;
}

s32 CardWrite(Card* card, s32 kind) {
    s32 result = kCardFatal;

    fn_80006A08(1);
    if (sIsUsed) {
        result = CardMount(card);
        switch (result) {
        case kCardReady:
            CARDFreeBlocks(card->mMounted, &card->mFreeBytes, &card->mFreeFiles);
            if (kind == kCardGame) {
                if (card->mChosen == card->mCount) {
                    PackPlay(&card->mSave);
                    MakeHead(&card->mHead);
                    MakeSaveName(card);
                } else {
                    TakeChosenName(card);
                }
            }
            if (kind == kCardGame) {
                result = OpenFile(card, card->mSaveName, 1, sPlaySize);
            } else if (card->mChosen == card->mCount) {
                result = OpenFile(card, card->mSaveName, 1, sPhotoSize);
            } else {
                result = OpenFile(card, card->mFiles[card->mChosen].mName, 1, sPhotoSize);
            }
            if (result == kCardReady) {
                if (kind == kCardGame) {
                    PackPlay(&card->mSave);
                    MakeHead(&card->mHead);
                    result = WriteFile(card, &card->mHead, sPlaySize, kind);
                } else {
                    result = WriteFile(card, card->mData, sPhotoSize, kind);
                }
                if (result == kCardReady) {
                    result = CloseFile(card);
                    if (result == kCardReady) {
                        if (kind == kCardGame) {
                            result = GiveNewName(card);
                        } else if (card->mChosen != card->mCount) {
                            result = GivePhotoName(card);
                        }
                    }
                }
            }
            break;
        case kCardBusy:
        case kCardWrongDevice:
        case kCardNoCard:
        case kCardIoError:
        case kCardBroken:
        case kCardWrongEncoding:
        case kCardFatal:
            break;
        }
        CardUnmount(card);
    }
    card->mResults[card->mSlot] = result;
    fn_80006A08(0);
    return result;
}

s32 CardRead(Card* card, s32 kind) {
    s32 result = kCardFatal;

    if (sIsUsed) {
        result = CardMount(card);
        switch (result) {
        case kCardReady:
            TakeChosenName(card);
            if (kind == kCardGame) {
                result = OpenFile(card, card->mSaveName, 0, sPlaySize);
            } else {
                result = OpenFile(card, card->mSaveName, 0, sPhotoSize);
            }
            if (result == kCardReady) {
                if (kind == kCardGame) {
                    result = ReadFile(card, &card->mHead, sPlaySize);
                } else {
                    result = ReadFile(card, card->mData, sPhotoSize);
                }
                if (result == kCardReady) {
                    result = CloseFile(card);
                    if (result == kCardReady && kind == kCardGame) {
                        result = UnpackPlay(&card->mSave);
                    }
                }
            }
            break;
        case kCardBusy:
        case kCardWrongDevice:
        case kCardNoCard:
        case kCardIoError:
        case kCardBroken:
        case kCardWrongEncoding:
        case kCardFatal:
            break;
        }
        CardUnmount(card);
    }
    card->mResults[card->mSlot] = result;
    return result;
}

/* Opens it, or makes a new one. */
static s32 OpenFile(Card* card, const char* name, u8 isNew, s32 size) {
    s32 result;

    card->mIsOpen = -1;
    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    result = CARDOpen(card->mMounted, name, &card->mFile);
    switch (result) {
    case kCardReady:
        card->mSectors = 1.0f + (f32)size / (f32)card->mSectorSize;
        result = CARDGetStatus(card->mMounted, card->mFile.mFile, &card->mStatus);
        if (result == kCardReady) {
            card->mIsOpen = 1;
        }
        break;
    case kCardNoFile:
        if (isNew) {
            card->mSectors = 1.0f + (f32)size / (f32)card->mSectorSize;
            result = CARDCreate(card->mMounted, name, (card->mSectors + 1) * card->mSectorSize, &card->mFile);
            if (result == kCardReady) {
                result = CARDGetStatus(card->mMounted, card->mFile.mFile, &card->mStatus);
            }
        }
        break;
    case kCardBusy:
    case kCardNoCard:
    case kCardBroken:
    case kCardNoPermission:
    case kCardFatal:
        break;
    }
    return result;
}

static s32 WriteFile(Card* card, const void* data, s32 size, s32 kind) {
    s32 result = kCardFatal;
    void* buffer;

    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    if (card->mIsOpen) {
        result = WriteCover(card, kind);
        if (result == kCardReady) {
            buffer = GV_AllocMemory(card->mSectorSize * card->mSectors);
            memcpy(buffer, data, size);
            DCStoreRange(buffer, card->mSectorSize * card->mSectors);
            if (!card->mWasRemoved) {
                result = CARDWrite(&card->mFile, buffer, card->mSectorSize * card->mSectors, card->mSectorSize);
            }
            GV_FreeMemory(buffer);
        }
    }
    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        result = kCardNoCard;
    }
    return result;
}

/* The console's macros for the fields of CARDStat. */
#define SET_BANNER_FORMAT(status, format)   ((status)->mBannerFormat = (u8)(((status)->mBannerFormat & ~3) | (format)))
#define SET_ICON_ANIMATION(status, how)     ((status)->mBannerFormat = (u8)(((status)->mBannerFormat & ~4) | (how)))
#define SET_ICON_FORMAT(status, n, format)  \
    ((status)->mIconFormat = (u16)(((status)->mIconFormat & ~(3 << 2 * (n))) | ((format) << 2 * (n))))
#define SET_ICON_SPEED(status, n, speed)    \
    ((status)->mIconSpeed = (u16)(((status)->mIconSpeed & ~(3 << 2 * (n))) | ((speed) << 2 * (n))))

typedef struct Palette {
    u16 mCount;                     /* 0x0 */
    u8 mUnpacked;                   /* 0x2 */
    u8 x3_;
    u32 mFormat;                    /* 0x4 */
    void* mData;                    /* 0x8 */
} Palette;
CHECK_SIZEOF(Palette, 0xC);

enum { kCoverPictures = 7 };        /* the banner and six icons */

/* What the console's menu shows of the file. The pictures are in a texture file: the icon says which secrets the play has. */
static s32 WriteCover(Card* card, s32 kind) {
    void* pixels[kCoverPictures];
    void* colors[kCoverPictures];
    TPLImage* images[kCoverPictures];
    Palette* palettes[kCoverPictures];
    s32 result = kCardFatal;
    TPLFile* file;
    TPLEntry* entries;
    u32 i;
    s32 icon;
    void* buffer;

    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    card->mStatus.mCommentStart = 0;
    card->mStatus.mIconStart = 0x40;
    SET_BANNER_FORMAT(&card->mStatus, 2);
    SET_ICON_ANIMATION(&card->mStatus, 0);
    SET_ICON_FORMAT(&card->mStatus, 0, 1);
    SET_ICON_SPEED(&card->mStatus, 0, 3);
    SET_ICON_FORMAT(&card->mStatus, 1, 0);
    SET_ICON_SPEED(&card->mStatus, 1, 0);
    MakeTexts(card->mCover.mTitle, card->mCover.mComment, kind, card->mSaveName);
    file = ResourceGet(ResourceId(0x1B4F4D, 'r'));
    entries = (TPLEntry*)((u32)file->mEntries + (u32)file);
    for (i = 0; i < file->mCount; i++) {
        if (entries[i].mImage != NULL) {
            images[i] = (TPLImage*)((char*)file + (u32)entries[i].mImage);
            pixels[i] = (char*)file + (u32)images[i]->mData;
        }
        if (entries[i].mPalette != NULL) {
            palettes[i] = (Palette*)((char*)file + (u32)entries[i].mPalette);
            colors[i] = (char*)file + (u32)palettes[i]->mData;
        }
    }
    memcpy(card->mCover.mBanner, pixels[0], sizeof(card->mCover.mBanner));
    DCStoreRange(card->mCover.mBanner, sizeof(card->mCover.mBanner));
    if (kind == kCardGame) {
        if (!(gState->x0a_ & 1)) {
            icon = 6;
        } else if ((gState->x0a_ & 1) && (gState->x0a_ & 0x10) && !(gState->x0a_ & 0x40)) {
            icon = 2;
        } else if ((gState->x0a_ & 1) && (gState->x0a_ & 0x40) && !(gState->x0a_ & 0x10)) {
            icon = 5;
        } else if ((gState->x0a_ & 1) && (gState->x0a_ & 0x40) && (gState->x0a_ & 0x10)) {
            icon = 4;
        } else {
            icon = 1;
        }
    } else {
        icon = 3;
    }
    memcpy(card->mCover.mIcon, pixels[icon], sizeof(card->mCover.mIcon));
    DCStoreRange(card->mCover.mIcon, sizeof(card->mCover.mIcon));
    memcpy(card->mCover.mPalette, colors[icon], sizeof(card->mCover.mPalette));
    DCStoreRange(card->mCover.mPalette, sizeof(card->mCover.mPalette));
    if (card->mIsOpen) {
        buffer = GV_AllocMemory(card->mSectorSize);
        memset(buffer, 0, card->mSectorSize);
        memcpy(buffer, &card->mCover, sizeof(CardCover));
        DCStoreRange(buffer, card->mSectorSize);
        result = CARDWrite(&card->mFile, buffer, card->mSectorSize, 0);
        GV_FreeMemory(buffer);
        if (result == kCardReady) {
            result = CARDSetStatus(card->mMounted, card->mFile.mFile, &card->mStatus);
        }
    }
    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        result = kCardNoCard;
    }
    return result;
}

static s32 ReadFile(Card* card, void* to, s32 size) {
    s32 result = kCardFatal;
    s32 bytes;
    f32 sectors;
    void* buffer;

    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    if (card->mIsOpen) {
        sectors = size / (f32)kSectorAtLeast;
        bytes = (s32)(1.0f + sectors) * kSectorAtLeast;
        buffer = GV_AllocMemory(bytes);
        if (!card->mWasRemoved) {
            result = CARDRead(&card->mFile, buffer, bytes, card->mSectorSize);
            if (result == kCardReady) {
                DCInvalidateRange(buffer, bytes);
                memcpy(to, buffer, size);
            }
        }
        GV_FreeMemory(buffer);
    }
    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        result = kCardNoCard;
    }
    return result;
}

static s32 CloseFile(Card* card) {
    s32 result = kCardFatal;

    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    if (card->mIsOpen) {
        result = CARDClose(&card->mFile);
        card->mIsOpen = -1;
    }
    return result;
}

s32 CardRename(Card* card, const char* from, const char* to) {
    s32 result = CardMount(card);

    switch (result) {
    case kCardReady:
        result = CARDRename(card->mMounted, from, to);
        break;
    case kCardBusy:
    case kCardWrongDevice:
    case kCardNoCard:
    case kCardIoError:
    case kCardBroken:
    case kCardWrongEncoding:
    case kCardFatal:
        break;
    }
    CardUnmount(card);
    return result;
}

static s32 GiveNewName(Card* card) {
    char name[kCardNameSize];

    MakeName(card, name);
    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    return CARDRename(card->mMounted, card->mSaveName, name);
}

static s32 GivePhotoName(Card* card) {
    s32 result;

    if (card->mWasRemoved) {
        card->mWasRemoved = 0;
        return kCardNoCard;
    }
    result = CARDRename(card->mMounted, card->mFiles[card->mChosen].mName, card->mSaveName);
    switch (result) {
    case kCardReady:
    case kCardExists:
        result = kCardReady;
        break;
    }
    return result;
}

static void MakeHead(SaveHead* head) {
    OSCalendarTime now;
    GameState* saved;

    OSTicksToCalendarTime(OSGetTime(), &now);
    memset(head, 0, sizeof(SaveHead));
    saved = GameStateSaved();
    head->mKind = 'g';
    head->mDifficulty = FIELD_IN(saved, mDifficulty);
    head->mStory = FIELD_IN(saved, x15b0_);
    head->mYear = now.mYear;
    head->mMonth = now.mMonth + 1;
    head->mDay = now.mDay;
    head->mFrames = gState->mFrames;
    if (FIELD_IN(saved, x00_) > 0) {
        head->mHasSecrets = 1;
    } else {
        head->mHasSecrets = 0;
    }
    head->x0e_ = 0;
    head->x10_ = 0;
}

/* A shift register that takes the parity of 14 of its bits in. */
static u32 NextRandom(u32 x) {
    u32 bit = x >> 31 ^ x >> 25 ^ x >> 22 ^ x >> 21 ^ x >> 15 ^ x >> 11 ^ x >> 10 ^ x >> 9 ^ x >> 7 ^ x >> 6 ^ x >> 4 ^ x >> 3 ^ x >> 1 ^ x;
    u32 next = x << 1;

    next = (next & ~1) | (bit & 1);
    return next;
}

static void Scramble(u8* data, s32 size, u32* seed) {
    u8* at = data;
    s32 left = size;
    u8 last = 0;

    while (left > 0) {
        *seed = NextRandom(*seed);
        *at += last + *seed;
        last = *at;
        at++;
        left--;
    }
}

static void Unscramble(u8* data, s32 size, u32* seed) {
    u8* at = data;
    s32 left = size;
    u8 last = 0;
    u8 byte;

    while (left > 0) {
        *seed = NextRandom(*seed);
        byte = *at;
        *at = byte - (last + *seed);
        last = byte;
        at++;
        left--;
    }
}

static void PackPlay(SaveData* save) {
    u32 sum;
    u32 seed;
    GameState* state;
    u8* vars;

    memset(save, 0, sizeof(SaveData));
    state = GameStateSaved();
    vars = ScriptVarsSaved();
    memcpy(&save->mState, state, sizeof(GameState));
    DCStoreRange(&save->mState, sizeof(GameState));
    memcpy(save->mVars, vars, kScriptVarsSize);
    DCStoreRange(save->mVars, kScriptVarsSize);
    LONG_IN(save, mFrames) = gState->mFrames;
    FIELD_IN(save, x15b2_) &= ~0x300;
    FIELD_IN(save, mSaves) = gState->mSaves;
    sum = fn_7F314128(&save->mState, sizeof(GameState));
    sum ^= fn_7F314128(save->mVars, kScriptVarsSize);
    save->mMark = 0xAA;
    save->mMark2 = 0x55;
    memcpy(&save->mVersion, &gScriptVersion, 4);
    seed = 0;
    memcpy(save->mSum, &sum, 4);
    memcpy(save->mSeed, &seed, 4);
    Scramble((u8*)&save->mState, sizeof(GameState), &seed);
    Scramble(save->mVars, kScriptVarsSize, &seed);
}

/* Into the last checkpoint: the game goes on from there. */
static s32 UnpackPlay(SaveData* save) {
    u32 sum;
    u32 seed;
    s32 version;
    u32 newSum;
    GameState* state;
    u8* vars;

    memcpy(&sum, save->mSum, 4);
    memcpy(&seed, save->mSeed, 4);
    memcpy(&version, &save->mVersion, 4);
    if (version != gScriptVersion) {
        return kCardOtherVersion;
    }
    if (save->mMark != (s8)0xAA || (s32)save->mMark2 != 0x55) {
        return kCardOtherVersion;
    }
    Unscramble((u8*)&save->mState, sizeof(GameState), &seed);
    Unscramble(save->mVars, kScriptVarsSize, &seed);
    state = GameStateSaved();
    vars = ScriptVarsSaved();
    memcpy(state, &save->mState, sizeof(GameState));
    DCStoreRange(state, sizeof(GameState));
    memcpy(vars, save->mVars, kScriptVarsSize);
    DCStoreRange(vars, kScriptVarsSize);
    newSum = fn_7F314128(state, sizeof(GameState));
    newSum ^= fn_7F314128(vars, kScriptVarsSize);
    if (newSum != sum) {
        return kCardWrongSum;
    }
    gState->x15b2_ |= FIELD_IN(state, x15b2_);
    return kCardReady;
}

void CardRestoreDisks(void) {
    gState->mNeededDisks = *(s16*)GameStateSavedField(&gState->mNeededDisks);
}

static void MakeSaveName(Card* card) {
    MakeName(card, card->mSaveName);
}

/* All that the list of the saves shows is in the name: how hard, how far, the date, the time played. The rest makes it the only one. */
static void MakeName(Card* card, char* name) {
    OSCalendarTime now;
    char letter;                    /* not set for a difficulty that there isn't */
    s32 time;

    OSTicksToCalendarTime(OSGetTime(), &now);
    DifficultyLetter(card->mHead.mDifficulty, &letter);
    time = gState->mFrames / 60 < kMostSeconds ? gState->mFrames / 60 : kMostSeconds;
    sprintf(name, "%c%c%02d%04d%02d%02d%04d%02d%02d%02d%02d%03d%cF", 'g', letter, card->mHead.mStory, card->mHead.mYear, card->mHead.mMonth,
            card->mHead.mDay, time / 3600, time / 60 % 60, time % 60, now.mMinute, now.mSecond, now.mMilli, (s8)gState->x0a_);
}

static void TakeChosenName(Card* card) {
    sprintf(card->mSaveName, "%s", card->mFiles[card->mChosen].mName);
}

static void MakeTexts(char* title, char* comment, s32 kind, const char* name) {
    OSCalendarTime now;
    s32 time;

    OSTicksToCalendarTime(OSGetTime(), &now);
    switch (kind) {
    case kCardGame:
        sprintf(title, "MGS: The Twin Snakes Game");
        time = gState->mFrames / 60 < kMostSeconds ? gState->mFrames / 60 : kMostSeconds;
        sprintf(comment, "%04d-%02d-%02d %04d:%02d:%02d", now.mYear, now.mMonth + 1, now.mDay, time / 3600, time / 60 % 60, time % 60);
        break;
    case kCardPhoto:
        sprintf(title, "MGS: The Twin Snakes Photo");
        sprintf(comment, "%9s", name + 3);
        break;
    }
}

static void DifficultyLetter(s32 difficulty, char* letter) {
    switch (difficulty) {
    case 10:
        *letter = 'V';
        break;
    case 20:
        *letter = 'E';
        break;
    case 30:
        *letter = 'N';
        break;
    case 40:
        *letter = 'H';
        break;
    case 50:
        *letter = 'X';
        break;
    }
}

static void WasRemoved(s32 slot, s32 result) {
    sCard->mIsMounted = 0;
    sCard->mWasRemoved = 1;
    sCard->mIsOpen = -1;
}
