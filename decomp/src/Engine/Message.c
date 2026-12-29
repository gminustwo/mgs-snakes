#include "Engine/Message.h"
#include "Engine/Actor.h"
#include "Engine/Scratchpad.h"
#include "Runtime/String.h"

/* An actor that waits for a name and how it goes on, taken from the messages of this frame. */
typedef struct Wake {
    s32 mName;                              /* 0x0  0: the end of the list */
    s32 mEnds;                              /* 0x4 */
} Wake;

static Message sFound[kMessages];           /* what the last MessagesFor put together */
static s32 sReading;                        /* the queue that is read; the other one is written */
static MessageQueue sQueues[2];


static void ActorWake(void* p) {
    volatile Actor* actor = p;              /* the game reads the flags again each time */
    Wake* wake;

    if (!(actor->mFlags & (kActorWaits | kActorEndsOn))) {
        return;
    }
    wake = (Wake*)gScratchpad;
    for (;;) {
        if (wake->mName == 0) {
            return;
        }
        if (wake->mEnds == 0) {
            if ((actor->mFlags & kActorWaits) && (u32)actor->mWait == wake->mName) {
                ActorClearFlags((void*)actor, kActorWaits);
                return;
            }
        } else if (wake->mEnds == 1) {
            if ((actor->mFlags & kActorEndsOn) && (u32)actor->mWait == wake->mName) {
                ActorEnd((void*)actor);
                return;
            }
        }
        wake++;
    }
}

static void ActorsWake(MessageQueue* queue) {
    Wake* wake = (Wake*)gScratchpad;
    Message* message = queue->mMessages;
    s32 left;

    if ((left = queue->mCount) <= 0) {
        return;
    }
    do {
        wake->mName = message->mTo;
        if (message->mFlags & kMessageEnds) {
            wake->mEnds = 1;
        } else {
            wake->mEnds = 0;
        }
        wake++;
        left -= message->mCount;
        message += message->mCount;
    } while (left > 0);
    wake->mName = 0;
    ActorsForEach(ActorWake);
}

void MessagesClear(void) {
    sQueues[0].mCount = 0;
    sQueues[1].mCount = 0;
    sReading = 0;
}

void MessagesDeliver(void) {
    MessageQueue* queue = &sQueues[sReading];

    sReading = 1 - sReading;
    queue->mCount = 0;
    queue->mNextWord = queue->mWords;
    queue->mWordsUsed = 0;
    ActorsWake(&sQueues[sReading]);
}

static inline void MakeRoom(Message* at, s32 count) {
    at += count;
    while (--count >= 0) {
        at[0] = at[-1];
        at--;
    }
}

static inline s32* CopyWords(MessageQueue* queue, const s32* words, s32 count) {
    s32* to;
    s32* first;
    s32 i;

    if (queue->mWordsUsed + count >= kMessageWords) {
        return NULL;
    }
    to = queue->mNextWord;
    first = to;
    for (i = 0; i < count; i++) {
        *to++ = *words++;
    }
    queue->mNextWord = to;
    return first;
}

s32 MessageSend(Message* message) {
    MessageQueue* queue = &sQueues[1 - sReading];
    Message* at;
    s32* words;
    s32 left, name, others, flags, i;

    left = queue->mCount;
    if (left >= kMessages) {
        return -1;
    }
    at = queue->mMessages;
    queue->mCount = left + 1;
    words = CopyWords(queue, message->mWords, message->mWordCount);
    if (words == NULL) {
        queue->mCount = left;
        return -1;
    }
    name = message->mTo;
    others = 0;
    flags = 0;
    for (i = left; i > 0; i--) {
        if (at->mTo == name) {
            others = at->mCount;
            flags = at->mFlags;
            MakeRoom(at, left);
            break;
        }
        at++;
        left--;
    }
    at->mTo = name;
    at->mWordCount = message->mWordCount;
    at->mWords = words;
    at->mCount = others + 1;
    at->mFlags = flags;
    if (words[0] == 0xFFFFFF) {
        at->mFlags |= kMessageEnds;
    }
    return 0;
}

static inline s32 IsFor(s32 to, s32 name) {
    if (!(to & 0xFF000000)) {
        if (to == (name & 0xFFFFFF)) {
            return 1;
        }
    } else if (to == name) {
        return 1;
    }
    return 0;
}

s32 MessagesFor(s32 name, Message** out) {
    MessageQueue* queue;
    Message* message;
    s32 left;
    Message* to;
    s32 found;

    if (gPause != 0) {
        return 0;
    }
    queue = &sQueues[sReading];
    left = queue->mCount;
    if (left == 0) {
        return 0;
    }
    message = queue->mMessages;
    if (!(name & 0xFF000000)) {
        while (--left >= 0) {
            if (message->mTo == name) {
                *out = message;
                message->mFlags = kMessageRead;
                return message->mCount;
            }
            message++;
        }
    } else {
        found = 0;
        to = sFound;
        while (left > 0) {
            if (IsFor(message->mTo, name)) {
                message->mFlags = kMessageRead;
                memcpy(to, message, message->mCount * sizeof(Message));
                found += message->mCount;
                to += message->mCount;
            }
            left -= message->mCount;
            message += message->mCount;
        }
        if (found > 0) {
            *out = sFound;
            return found;
        }
    }
    return 0;
}
