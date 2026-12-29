#include "Game/StageTexts.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Game/Texts.h"

/* Keeps which texts of the stage's script file go by which name. */

enum { kNames = 128 };

typedef struct StageTexts {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mNames[kNames];             /* 0x034  0: free, like the ones behind it */
    s16 mFirsts[kNames];            /* 0x234  the number of its first text */
    ScriptFile mFile;               /* 0x334 */
} StageTexts;
CHECK_SIZEOF(StageTexts, 0x354);

static StageTexts* sTexts;

char* StageText(s32 name, s32 number) {
    StageTexts* self = sTexts;
    s32 i;

    if (self != NULL) {
        for (i = 0; i < kNames; i++) {
            if ((u32)self->mNames[i] <= 1) {
                break;
            }
            if (self->mNames[i] == name) {
                u32 at = ReadLittle32(self->mFile.mTexts.mOffsets + (self->mFirsts[i] + number) * 4);

                return &self->mFile.mTexts.mStrings[at & 0x7FFFFFFF];
            }
        }
    }
    return NULL;
}

static void StageTextsRead(StageTexts* self) {
    s32 i, name, first;

    while (ScriptMore() != NULL) {
        name = ScriptNextNumber();
        first = ScriptNextShort();
        for (i = 0; i < kNames; i++) {
            if (self->mNames[i] == 0 || self->mNames[i] == 1) {
                self->mNames[i] = name;
                self->mFirsts[i] = first;
                break;
            }
        }
    }
}

static void StageTextsEnd(StageTexts* self) {
    sTexts = NULL;
}

static void StageTextsUpdate(StageTexts* self) {
}

void* NewStageTexts(s32 name) {
    StageTexts* self = sTexts;

    if (self == NULL) {
        self = ActorNew(6, 0x2000, sizeof(StageTexts), 0);
        ActorSetFuncs(self, (ActorFunc)StageTextsUpdate, (ActorFunc)StageTextsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        sTexts = self;
    }
    if (self != NULL) {
        MemClear(self->mNames, sizeof(self->mNames));
        self->mName = name;
        ScriptGetFile(&self->mFile);
        if (ScriptFind('s') != NULL) {
            StageTextsRead(self);
        }
        if (ScriptFind('b') != NULL) {
            StageTextsRead(self);
        }
    }
    return self;
}
