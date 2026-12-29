#include "Sdk/CARDPriv.h"
#include "Sdk/EXI.h"
#include "Runtime/String.h"

/* A memory card gives its contents only to somebody who answers its question. What it says until then is covered with
   pseudorandom bits, whose state both sides count on for every bit sent; the answer is worked out by the sound processor. */

#define kUnlockAddress 0x7FEC8000u          /* a read around here starts it */
#define kUnlockMask 0xFFFFF000u
enum { kStatusUnlocked = 0x40 };
enum { kMailStart = 0xFF000000 };

typedef struct CardQuestion {           /* for the sound processor */
    u32* mInput;
    u32 mInputBytes;
    u32 mAramAddress;
    u32* mOutput;
} CardQuestion;

extern u8 gCardDspProgram[0x160];           /* 801E6380  the game keeps its contents */

#define ALIGN_32(address) (((address) + 31) & ~31)
#define QUESTION_INPUT(question) ((u32*)ALIGN_32((u32)((question) + 1)))

static volatile u32 sRandom = 1;         /* a guess: the game reads it again after each write */

static inline s32 Random(void) {
    sRandom = sRandom * 1103515245 + 12345;
    return (sRandom >> 16) & 0x7FFF;
}

static inline void SeedRandom(u32 seed) { sRandom = seed; }

/* One bit further, down or up */
static inline u32 ScrambleDown(u32 state, u32 bits) {
    u32 mix;
    u32 i;
    for (i = 0; i < bits; i++) {
        mix = ~(state ^ (state >> 7) ^ (state >> 15) ^ (state >> 23));
        state = (state >> 1) | ((mix << 30) & 0x40000000);
    }
    return state;
}

static inline u32 ScrambleUp(u32 from, u32 bits) {
    u32 state;
    u32 mix;
    u32 i;
    state = from;
    for (i = 0; i < bits; i++) {
        mix = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
        state = (state << 1) | ((mix >> 30) & 2);
    }
    return state;
}

static u32 CardReverseBits(u32 bits) {
    u32 bit;
    u32 out;
    u32 i;
    u32 up;
    u32 down;
    up = 0;
    down = 1;
    out = 0;
    for (i = 0; i < 32; i++) {
        if (i > 15) {
            if (i == 31) {
                out |= (bits >> 31) & 1;
            } else {
                bit = (bits & (1 << i)) >> down;
                out |= bit;
                down += 2;
            }
        } else {
            bit = (bits & (1 << i)) << (31 - i - up);
            out |= bit;
            up++;
        }
    }
    return out;
}

static s32 CardReadLocked(s32 slot, u32 address, void* to, s32 size, s32 mode) {
    CARDControl* card;
    s32 failed;
    u8 command[5];
    card = &gCards[slot];
    if (!EXISelect(slot, 0, 4)) return kCardNoCard;
    address &= kUnlockMask;
    memset(command, 0, 5);
    command[0] = 0x52;
    if (mode == 0) {
        command[1] = (address >> 29) & 3;
        command[2] = (address >> 21) & 0xFF;
        command[3] = (address >> 19) & 3;
        command[4] = (address >> 12) & 0x7F;
    } else {
        command[1] = (address >> 24) & 0xFF;
        command[2] = (address >> 16) & 0xFF;
    }
    failed = !EXIImmEx(slot, command, 5, kExiWrite);
    failed |= !EXIImmEx(slot, card->mWorkArea + sizeof(CARDIdBlock), card->mLatency, kExiWrite);
    failed |= !EXIImmEx(slot, to, size, kExiRead);
    failed |= !EXIDeselect(slot);
    return failed ? kCardNoCard : kCardReady;
}

/* How many bytes to read for nothing: 4 to 32 */
static s32 CardRandomLength(void) {
    u32 tick;
    s32 random;
    s32 length;
    u32 shift = 1;
    u32 tries = 0;
    tick = OSGetTick();
    SeedRandom(tick);
    random = Random();
    length = (random & 31) + 1;
    while (length < 4 && tries < 10) {
        tick = OSGetTick();
        length = tick << shift;
        shift++;
        if (shift > 16) shift = 1;
        SeedRandom(length);
        random = Random();
        length = (random & 31) + 1;
        tries++;
    }
    if (length < 4) length = 4;
    return length;
}

static void CardDspStarted(DSPTask* task);
static void CardDspDone(DSPTask* task);

/* The address of the first read is where the bits start */
static inline u32 CardFirstAddress(void) {
    u32 tick;
    s32 random;
    u32 address;
    tick = OSGetTick();
    SeedRandom(tick);
    address = kUnlockAddress;
    random = Random();
    address |= random;
    address &= kUnlockMask;
    return address;
}

s32 CARDUnlock(s32 slot, u8* serial) {
    u32 address;
    u32 state;
    u32 bit;
    u32 idC, idA, idB;
    u32 asked[2];
    s32 length;
    s32 size;
    u8 buffer[64];
    CARDControl* card = &gCards[slot];
    DSPTask* task = &card->mTask;
    CardQuestion* question = (CardQuestion*)card->mWorkArea;
    u8* input;
    u8* output;
    const u32* words;
    u32* number;

    input = (u8*)question + sizeof(CardQuestion);
    input = (u8*)ALIGN_32((u32)input);
    output = input + 32;

    address = CardFirstAddress();
    length = CardRandomLength();
    size = length;
    if (CardReadLocked(slot, address, buffer, size, 0) < 0) return kCardNoCard;
    size = (length << 3) + 1;
    address = ScrambleDown(address, size);
    bit = ~(address ^ (address >> 7) ^ (address >> 15) ^ (address >> 23));
    card->mScramble = address | (bit << 31);
    card->mScramble = CardReverseBits(card->mScramble);

    length = CardRandomLength();
    size = length + 20;
    if (CardReadLocked(slot, 0, buffer, size, 1) < 0) return kCardNoCard;
    words = (const u32*)buffer;
    idA = *words++;
    idB = *words++;
    idC = *words++;
    asked[0] = *words++;
    asked[1] = *words++;

    idA ^= card->mScramble;
    state = ScrambleUp(card->mScramble, 32);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);
    idB ^= card->mScramble;
    state = ScrambleUp(card->mScramble, 32);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);
    idC ^= card->mScramble;
    state = ScrambleUp(card->mScramble, 32);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);
    asked[0] ^= card->mScramble;
    state = ScrambleUp(card->mScramble, 32);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);
    asked[1] ^= card->mScramble;
    size = length << 3;
    state = ScrambleUp(card->mScramble, size);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);
    state = ScrambleUp(card->mScramble, 33);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);

    ((u32*)input)[0] = asked[0];
    ((u32*)input)[1] = asked[1];
    question->mInput = (u32*)input;
    question->mInputBytes = 8;
    question->mOutput = (u32*)output;
    question->mAramAddress = 0;
    DCFlushRange(input, 8);
    DCInvalidateRange(output, 4);
    DCFlushRange(question, sizeof(CardQuestion));

    task->mPriority = 255;
    task->mCode = (u32)gCardDspProgram - 0x80000000;
    task->mCodeLength = sizeof(gCardDspProgram);
    task->mCodeAddress = 0;
    task->mInitVector = 16;
    task->mOnInit = CardDspStarted;
    task->mOnResume = NULL;
    task->mOnDone = CardDspDone;
    task->mOnRequest = NULL;
    DSPAddTask(task);

    number = (u32*)serial;
    number[0] = idA;
    number[1] = idB;
    number[2] = idC;
    return kCardReady;
}

static void CardDspStarted(DSPTask* task) {
    s32 slot;
    CARDControl* card;
    CardQuestion* question;
    for (slot = 0; slot < kCardSlots; slot++) {
        card = &gCards[slot];
        if (&card->mTask == task) break;
    }
    question = (CardQuestion*)card->mWorkArea;
    DSPSendMailToDSP(kMailStart);
    while (DSPCheckMailToDSP()) {}
    DSPSendMailToDSP((u32)question);
    while (DSPCheckMailToDSP()) {}
}

/* Two reads, whose addresses carry the answer */
static void CardDspDone(DSPTask* task) {
    u8 buffer[64];
    u8 status;
    u32 address;
    u32 state;
    s32 length;
    s32 size;
    s32 result;
    s32 slot;
    u32 answer;
    CARDControl* card;
    u32 bit;
    CardQuestion* question;
    u32* input;
    u32* output;

    for (slot = 0; slot < kCardSlots; slot++) {
        card = &gCards[slot];
        if (&card->mTask == task) break;
    }
    question = (CardQuestion*)card->mWorkArea;
    input = QUESTION_INPUT(question);
    output = input + 8;
    answer = *output;

    length = CardRandomLength();
    size = length;
    address = (answer ^ card->mScramble) & 0xFFFF0000;
    if (CardReadLocked(slot, address, buffer, size, 1) < 0) {
        EXIUnlock(slot);
        CARDMountCallback(slot, kCardNoCard);
        return;
    }
    state = ScrambleUp(card->mScramble, ((4 + length + card->mLatency) << 3) + 1);
    bit = ~(state ^ (state << 7) ^ (state << 15) ^ (state << 23));
    card->mScramble = state | (bit >> 31);

    length = CardRandomLength();
    size = length;
    address = ((answer << 16) ^ card->mScramble) & 0xFFFF0000;
    if (CardReadLocked(slot, address, buffer, size, 1) < 0) {
        EXIUnlock(slot);
        CARDMountCallback(slot, kCardNoCard);
        return;
    }
    result = CARDReadStatus(slot, &status);
    if (!EXIProbe(slot)) {
        EXIUnlock(slot);
        CARDMountCallback(slot, kCardNoCard);
        return;
    }
    if (result == kCardReady && !(status & kStatusUnlocked)) {
        EXIUnlock(slot);
        result = kCardIoError;
    }
    CARDMountCallback(slot, result);
}
