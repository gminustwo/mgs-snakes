#include "Runtime/Trk.h"

s32 TrkNotify(s32 kind) {
    s32 reply;
    s32 id;
    TrkBuffer* buffer;
    s32 error = TrkTakeBuffer(&id, &buffer);
    if (error == 0) {
        if (error == 0) {
            if (kind == kTrkStopped) {
                TrkAddStop(buffer);
            } else {
                TrkAddFault(buffer);
            }
        }
        error = TrkAsk(buffer, &reply, 2, 3, 1);
        if (error == 0) TrkFreeBuffer(reply);
        TrkFreeBuffer(id);
    }
    return error;
}
