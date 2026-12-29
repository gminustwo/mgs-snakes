#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/gcn_dgd.h"
#include "Game/DemoSkip.h"
#include "Game/StreamSound.h"
#include "Sound/Playing.h"

/* While a demo or the like runs: a button ends it. Its sound and the picture fade, then a function of the script is called. */

enum { kSkipFrames = 30 };

enum {                              /* mKind: which buttons */
    kSkipByTwo = 0,                 /* 0x20 as well */
    kSkipByOne = 1                  /* only 0x100000 */
};

typedef struct DemoSkip {
    ActorListEnd mActor;            /* 0x00 */
    s32 mDelay;                     /* 0x20  frames until the buttons count */
    s32 mName;                      /* 0x24 */
    s32 mFunction;                  /* 0x28 */
    s32 mTime;                      /* 0x2C  since the button, 0: not yet */
    u8 mKind;                       /* 0x30 */
    u8 mAtOnce;                     /* 0x31  "b": without the fading */
    u8 x32_[2];
} DemoSkip;
CHECK_SIZEOF(DemoSkip, 0x34);

static DemoSkip* sDemoSkip;         /* 80580E88 */

u8 fn_7F2DA0F8(void) {
    s32 dark;

    if (sDemoSkip != NULL) {
        dark = sDemoSkip->mTime * 255 / kSkipFrames;
        if (dark > 255) {
            dark = 255;
        }
        if (sDemoSkip->mAtOnce) {
            dark = 0;
        }
    } else {
        dark = 0;
    }
    return dark;
}

static void DemoSkipSound(s32 r5, s32 r6) {
    fn_80051688(StreamSoundVoice(), 8, r5, r6);
}

static void DemoSkipUpdate(DemoSkip* self) {
    if (self->mDelay > 0) {
        self->mDelay--;
        return;
    }
    if (self->mTime != 0) {
        self->mTime++;
        if (self->mTime == 8) {
            DemoSkipSound(15, 50);
        } else if (self->mTime == 23) {
            DemoSkipSound(8, 0);
        } else if (self->mTime > kSkipFrames) {
            if (lbl_805732DC) {
                lbl_7F4934CC = 0x7FFF0000;
            }
            ActorEnd(self);
            ScriptCall(self->mFunction, NULL);
        }
    } else {
        switch (self->mKind) {
        case kSkipByTwo:
            if (GvPads[0].mReleased & 0x100020) {
                if (self->mAtOnce) {
                    self->mTime = kSkipFrames;
                } else {
                    self->mTime = 1;
                }
            }
            break;
        case kSkipByOne:
            if (GvPads[0].mReleased & 0x100000) {
                if (self->mAtOnce) {
                    self->mTime = kSkipFrames;
                } else {
                    self->mTime = 1;
                }
            }
            break;
        }
    }
}

static void DemoSkipEnd(void* data) {
    sDemoSkip = NULL;
}

/* NULL: there is one already */
void* NewDemoSkip(s32 name, s32 where) {
    DemoSkip* self = NULL;

    if (sDemoSkip == NULL) {
        self = ActorNew(3, 0x2000, sizeof(DemoSkip), 0);
        if (self != NULL) {
            sDemoSkip = self;
            ScriptFind('p');
            self->mFunction = ScriptNextNumber();
            self->mAtOnce = ScriptNumber('b', 0);
            self->mName = name;
            self->mDelay = 10;
            self->mKind = kSkipByTwo;
            ActorSetFuncs(self, (ActorFunc)DemoSkipUpdate, DemoSkipEnd);
            ActorEndOn(self, name);
        }
    }
    return self;
}

void* NewDemoSkipByOne(s32 name, s32 where) {
    DemoSkip* self = NULL;

    if (sDemoSkip == NULL) {
        self = ActorNew(3, 0x2000, sizeof(DemoSkip), 0);
        if (self != NULL) {
            sDemoSkip = self;
            ScriptFind('p');
            self->mFunction = ScriptNextNumber();
            self->mAtOnce = ScriptNumber('b', 0);
            self->mName = name;
            self->mDelay = 10;
            self->mKind = kSkipByOne;
            ActorSetFuncs(self, (ActorFunc)DemoSkipUpdate, DemoSkipEnd);
            ActorEndOn(self, name);
        }
    }
    return self;
}
