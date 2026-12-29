#include "Sdk/OS.h"

void OSInitMessageQueue(OSMessageQueue* queue, void** messages, s32 size) {
    OSInitThreadQueue(&queue->mSenders);
    OSInitThreadQueue(&queue->mReceivers);
    queue->mMessages = messages;
    queue->mSize = size;
    queue->mFirst = 0;
    queue->mUsed = 0;
}

s32 OSSendMessage(OSMessageQueue* queue, void* message, s32 wait) {
    s32 waits;
    s32 last;
    s32 enabled = OSDisableInterrupts();

    waits = wait & 1;
    while (queue->mSize <= queue->mUsed) {
        if (!waits) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        OSSleepThread(&queue->mSenders);
    }
    last = (queue->mFirst + queue->mUsed) % queue->mSize;
    queue->mMessages[last] = message;
    queue->mUsed++;
    OSWakeupThread(&queue->mReceivers);
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 OSReceiveMessage(OSMessageQueue* queue, void** message, s32 wait) {
    s32 waits;
    s32 enabled = OSDisableInterrupts();

    waits = wait & 1;
    while (queue->mUsed == 0) {
        if (!waits) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        OSSleepThread(&queue->mReceivers);
    }
    if (message != NULL) *message = queue->mMessages[queue->mFirst];
    queue->mFirst = (queue->mFirst + 1) % queue->mSize;
    queue->mUsed--;
    OSWakeupThread(&queue->mSenders);
    OSRestoreInterrupts(enabled);
    return 1;
}
