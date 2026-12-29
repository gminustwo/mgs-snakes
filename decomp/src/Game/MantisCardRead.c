#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/MantisCardRead.h"
#include "Game/MemoryCard.h"
#include "Sdk/DVD.h"

/* Looks for the files of this and of four other games on both memory cards, for Psycho Mantis. */

typedef struct CardReader {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030  never set */
    s32 mStep;                      /* 0x00034 */
    s32 mIsBusy;                    /* 0x00038 */
    CardResult* mResult;            /* 0x0003C */
    Card mCard;                     /* 0x00040 */
} CardReader;
CHECK_OFFSETOF(CardReader, mCard, 0x40);
CHECK_SIZEOF(CardReader, 0x13720);

s32 CardReaderIsBusy(void* reader) {
    return ((CardReader*)reader)->mIsBusy;
}

void CardReaderEnd(void* reader) {
    ActorEnd(reader);
}

/* the codes of the games by the region of this one: America, Europe, Japan, "W" (a guess) */
static char* sGames[4][4] = {
    {"GALE", "GALP", "GALJ", "GALE"},
    {"GMSE", "GMSP", "GMSJ", "GMSE"},
    {"GZLE", "GZLP", "GZLJ", "GZLE"},
    {"GEDE", "GEDP", "GEDJ", "GEDE"},
};
static char* sCompany = "01";

static void CardReaderFindOthers(CardReader* self) {
    s32 i;
    s32 region;                     /* another letter: it stays unset */
    s32 slot;

    switch (fn_8004DB8C()->mGame[3]) {
    case 'E':
        region = 0;
        break;
    case 'P':
        region = 1;
        break;
    case 'J':
        region = 2;
        break;
    case 'W':
        region = 3;
        break;
    }
    for (i = 0; i < 4; i++) {
        for (slot = 0; slot < 2; slot++) {
            self->mCard.mSlot = slot;
            CardForgetFiles(&self->mCard);
            CardFindFiles(&self->mCard, "", sGames[i][region], sCompany);
            self->mResult->mHasSave[i] += self->mCard.mCount;
        }
    }
}

static s32 CardReaderFindOwn(CardReader* self) {
    DVDDiskID* id = fn_8004DB8C();
    s32 slot;

    CardForgetFiles(&self->mCard);
    for (slot = 0; slot < 2; slot++) {
        self->mCard.mSlot = slot;
        CardFindFiles(&self->mCard, "g", id->mGame, id->mCompany);
        CardFindFiles(&self->mCard, "p", id->mGame, id->mCompany);
    }
    if (self->mCard.mCount > 0) {
        self->mResult->mHasOwn = 1;
        self->mResult->mOwnCount = self->mCard.mCount;
    }
    return 0;
}

/* Whether there is a card. -1: the console is still looking. */
static s32 CardReaderLook(CardReader* self) {
    s32 slot;

    for (slot = 0; slot < 2; slot++) {
        self->mCard.mResults[slot] = CardLookIn(&self->mCard, slot);
        switch (self->mCard.mResults[slot]) {
        case kCardFatal:
        case kCardWrongDevice:
        case kCardNoCard:
            break;
        case kCardReady:
            self->mResult->mHasCard = 1;
            break;
        case kCardBusy:
            return -1;
        }
    }
    for (slot = 0; slot < 2; slot++) {
        self->mCard.mSlot = slot;
        switch (CardMount(&self->mCard)) {
        case kCardWrongDevice:
        case kCardNoCard:
        case kCardIoError:
        case kCardBroken:
        case kCardWrongEncoding:
        case kCardFatal:
            break;
        case kCardReady:
            self->mResult->mHasCard = 1;
            break;
        case kCardBusy:
            return -1;
        }
        CardUnmount(&self->mCard);
    }
    return 1;
}

static void CardReaderStep(CardReader* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 1;
        self->mResult->mHasCard = 0;
        break;
    case 1:
        if (CardReaderLook(self) != -1) {
            self->mStep = 2;
        }
        break;
    case 2:
        CardReaderFindOwn(self);
        self->mStep = 3;
        break;
    case 3:
        CardReaderFindOthers(self);
        self->mStep = 4;
        break;
    case 4:
        self->mIsBusy = 0;
        break;
    }
}

/* Goes through its messages and does nothing with them. */
static void CardReaderMessages(CardReader* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        message++;
    }
}

static void CardReaderUpdate(CardReader* self) {
    CardReaderMessages(self);
    CardReaderStep(self);
}

static void CardReaderFree(CardReader* self) {
    CardEnd();
}

void* NewCardReader(CardResult* to) {
    CardReader* self = ActorNew(6, 0x2000, sizeof(CardReader), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CardReaderUpdate, (ActorFunc)CardReaderFree);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStep = 0;
        self->mIsBusy = 1;
        self->mResult = to;
        CardBegin(&self->mCard);
    }
    return self;
}
