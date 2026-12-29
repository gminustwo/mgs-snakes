#ifndef ENGINE_MESSAGE_H
#define ENGINE_MESSAGE_H

#include "types.h"

/* Messages between actors that don't know each other: sent to a name (NameHash) in one frame, read by whoever has that name in the
 * next. A name with a map or the like in its top byte is only for that one; without, for all of them. */

enum {
    kMessages = 128,
    kMessageWords = 512,
    kMessageRead = 1,                       /* mFlags: somebody has looked at it */
    kMessageEnds = 0x80                     /* its first word is 0xFFFFFF: ends the actors that wait for the name (ActorEndOn) */
};

typedef struct Message {
    s32 mTo;                                /* 0x0 */
    s16 mCount;                             /* 0x4  how many follow for the same name, this one included */
    s16 mFlags;                             /* 0x6 */
    s32* mWords;                            /* 0x8 */
    s32 mWordCount;                         /* 0xC */
} Message;
CHECK_SIZEOF(Message, 0x10);

typedef struct MessageQueue {
    Message mMessages[kMessages];           /* 0x000 */
    s32 mCount;                             /* 0x800 */
    s32 mWords[kMessageWords];              /* 0x804 */
    s32* mNextWord;                         /* 0x1004 */
    s32 mWordsUsed;                         /* 0x1008  stays 0 */
    s32 x100c_;
} MessageQueue;
CHECK_SIZEOF(MessageQueue, 0x1010);

void MessagesClear(void);                   /* 7F3C9414 */
void MessagesDeliver(void);                 /* 7F3C9434  once per frame */
s32 MessageSend(Message* message);    /* 7F3C9494  mTo, mWords and mWordCount are read, the words copied; -1: no room */
s32 MessagesFor(s32 name, Message** out);   /* 7F3C9624  how many there are, none while the game pauses */

#endif
