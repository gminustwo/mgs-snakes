#include "Runtime/String.h"
#include "Runtime/Trk.h"

enum { kTurnsToWait = 79999980 };
enum { kReadAnswer = 5, kWriteAnswer = 5 };            /* how long an answer has to be: TrkAsk doesn't look at it */

s32 TrkAccessFile(u32 file, u8* data, u32* size, s32* result, s32 answered, s32 read) {
    s32 reply;
    s32 id;
    TrkBuffer* buffer;
    u16 length;
    TrkBuffer* replyBuffer;
    s32 error;
    TrkFileMessage message;
    TrkFileReply* got;
    s32 console;
    u8 replyResult;
    u32 part;
    u32 at;
    s32 done;
    if (data == NULL || *size == 0) return 2;
    *result = 0;
    done = 0;
    at = 0;
    error = 0;
    while (!done && at < *size && error == 0 && *result == 0) {
        memset(&message, 0, sizeof(message));
        if (*size - at > kTrkMaxData) {
            part = kTrkMaxData;
        } else {
            part = *size - at;
        }
        message.mKind = read ? kTrkReadFile : kTrkWriteFile;
        message.mSize = read ? sizeof(message) : part + sizeof(message);
        message.mFile = file;
        message.mLength = part;
        TrkTakeBuffer(&id, &buffer);
        error = TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
        if (!read && error == 0) error = TrkAppendU8s(buffer, data + at, part);
        if (error == 0) {
            if (answered) {
                console = read && file == 0;            /* someone has to type: there is no end to that wait */
                error = TrkAsk(buffer, &reply, read ? kReadAnswer : kWriteAnswer, 3, console == 0);
                if (error == 0) replyBuffer = TrkGetBuffer(reply);
                got = (TrkFileReply*)replyBuffer->mData;            /* without an answer: the last one, or anything */
                replyResult = got->mResult;
                length = got->mLength;
                if (read && error == 0 && length <= part) {
                    TrkSeek(replyBuffer, sizeof(TrkMessage));
                    error = TrkReadU8s(replyBuffer, data + at, length);
                    if (error == kTrkEnd) error = 0;
                }
                if (length != part) {
                    if (!read || length >= part) {
                        if (replyResult == 0) replyResult = 1;
                    }
                    part = length;
                    done = 1;
                }
                *result = replyResult;
                TrkFreeBuffer(reply);
            } else {
                error = TrkSend(buffer);
            }
        }
        TrkFreeBuffer(id);
        at += part;
    }
    *size = at;
    return error;
}

s32 TrkAsk(TrkBuffer* buffer, s32* reply, u32 minLength, s32 retries, s32 limited) {
    s32 error;
    TrkBuffer* replyBuffer;
    u32 turns;
    s32 tries;
    u8 kind;
    u8 result;
    s32 bad;
    error = 0;
    bad = 1;
    *reply = kTrkNoBuffer;
    tries = retries + 1;
    while (tries != 0 && *reply == kTrkNoBuffer && error == 0) {
        TrkLog(1, "Calling MessageSend\n");
        error = TrkSend(buffer);
        if (error == 0) {
            if (limited) turns = 0;
            for (;;) {
                do {
                    *reply = TrkReceive();
                    if (*reply != kTrkNoBuffer) break;
                } while (!limited || ++turns < kTurnsToWait);
                if (*reply == kTrkNoBuffer) break;
                bad = 0;
                replyBuffer = TrkGetBuffer(*reply);
                TrkSeek(replyBuffer, 0);
                TrkDump(replyBuffer->mData, replyBuffer->mLength);
                kind = ((TrkMessage*)replyBuffer->mData)->mKind;
                TrkLog(1, "msg_command : 0x%02x hdr->cmdID 0x%02x\n", kind, kind);
                if (kind >= kTrkReply) break;
                TrkPostRequest(*reply);         /* a request instead: that is for later */
                *reply = kTrkNoBuffer;
            }
            if (*reply != kTrkNoBuffer) {
                if (replyBuffer->mLength < sizeof(TrkMessage)) bad = 1;
                if (error == 0 && !bad) {
                    result = ((TrkMessage*)replyBuffer->mData)->mResult;
                    TrkLog(1, "msg_error : 0x%02x\n", result);
                }
                if (error == 0 && !bad) {
                    if ((s32)kind != kTrkReply || (s32)result != kTrkOk) {
                        TrkLog(8, "RequestSend : Bad ack or non ack received msg_command : 0x%02x msg_error 0x%02x\n", kind, result);
                        bad = 1;
                    }
                }
                if (error != 0 || bad) {
                    TrkFreeBuffer(*reply);
                    *reply = kTrkNoBuffer;
                }
            }
        }
        tries--;
    }
    if (*reply == kTrkNoBuffer) error = kTrkNoAnswer;
    return error;
}

s32 TrkOpen(const char* name, u8 mode, u32* file, s32* result) {
    TrkOpenMessage message;
    s32 reply;
    s32 id;
    TrkBuffer* buffer;
    s32 error;
    TrkBuffer* replyBuffer;
    memset(&message, 0, sizeof(message));
    *file = 0;
    message.mKind = kTrkOpenFile;
    message.mSize = strlen(name) + 1 + sizeof(message);
    message.mMode = mode;
    message.mLength = strlen(name) + 1;
    TrkTakeBuffer(&id, &buffer);
    error = TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
    if (error == 0) error = TrkAppendU8s(buffer, (const u8*)name, strlen(name) + 1);
    if (error == 0) {
        *result = 0;
        error = TrkAsk(buffer, &reply, 7, 3, 0);
        if (error == 0) replyBuffer = TrkGetBuffer(reply);
        *result = ((TrkFileReply*)replyBuffer->mData)->mResult;     /* without an answer: anything */
        *file = ((TrkFileReply*)replyBuffer->mData)->mFile;
        TrkFreeBuffer(reply);
    }
    TrkFreeBuffer(id);
    return error;
}

s32 TrkClose(u32 file, s32* result) {
    TrkFileMessage message;
    s32 reply;
    s32 id;
    TrkBuffer* buffer;
    s32 error;
    TrkBuffer* replyBuffer;
    memset(&message, 0, sizeof(message));
    message.mKind = kTrkCloseFile;
    message.mSize = sizeof(message);
    message.mFile = file;
    error = TrkTakeBuffer(&id, &buffer);
    if (error == 0) error = TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
    if (error == 0) {
        *result = 0;
        error = TrkAsk(buffer, &reply, 3, 3, 0);
        if (error == 0) replyBuffer = TrkGetBuffer(reply);
        if (error == 0) *result = ((TrkFileReply*)replyBuffer->mData)->mResult;
        TrkFreeBuffer(reply);
    }
    TrkFreeBuffer(id);
    return error;
}

s32 TrkPlaceInFile(u32 file, u32* place, u8 from, s32* result) {
    TrkPlaceMessage message;
    s32 reply;
    s32 id;
    TrkBuffer* buffer;
    s32 error;
    TrkBuffer* replyBuffer;
    memset(&message, 0, sizeof(message));
    message.mKind = kTrkPlaceFile;
    message.mSize = sizeof(message);
    message.mFile = file;
    message.mPlace = *place;
    message.mFrom = from;
    error = TrkTakeBuffer(&id, &buffer);
    if (error == 0) error = TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
    if (error == 0) {
        *result = 0;
        *place = -1;
        error = TrkAsk(buffer, &reply, 3, 3, 0);
        if (error == 0) {
            replyBuffer = TrkGetBuffer(reply);
            if (replyBuffer != NULL) {
                *result = ((TrkFileReply*)replyBuffer->mData)->mResult;
                *place = ((TrkFileReply*)replyBuffer->mData)->mPlace;
            }
        }
        TrkFreeBuffer(reply);
    }
    TrkFreeBuffer(id);
    return error;
}
