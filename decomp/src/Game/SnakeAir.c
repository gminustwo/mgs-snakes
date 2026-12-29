#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/LifeBar.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The air that Snake has while he is under water or in gas, and its bar. When there is none left, he loses life. */

enum { kPartHead = 12 };              /* as in Game/Wading.c */
enum { kGasMask = 11 };             /* of gItemNames */
enum { kAirShown = 240 };           /* frames that a full bar stays */

/* mFlags */
enum { kAirHidden = 1, kAirAlways = 2 };

typedef struct SnakeAir {
    Actor mActor;                   /* 0x00 */
    LifeBar mBar;                   /* 0x30 */
    s32 x98_;
    f32 mPressed;                   /* 0x9C  counts down from 6 when the button is pressed; 0 at rest */
    s32 mFullTime;                  /* 0xA0  frames since it was full again */
    s32 mFlags;                     /* 0xA4 */
    f32 mAir;                       /* 0xA8  gState's with its fraction */
    s32 mName;                      /* 0xAC */
    s32 mWidth;                     /* 0xB0 */
    u8 xb4_[0xC];
} SnakeAir;
CHECK_SIZEOF(SnakeAir, 0xC0);
CHECK_OFFSETOF(SnakeAir, mPressed, 0x9C);

static SnakeAir* sSnakeAir;
static u32 sAirButton;              /* what the player presses to hold on longer (a guess) */
static f32 sAirGain;                /* these two only ever get -1; above 0 they would let him have air */
static f32 sAirChange;

static void AirReadMessages(SnakeAir* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            gState->mMaxAir = message->mWords[1];
            gState->mAir = gState->mMaxAir;
            fn_7F27E1C0(&self->mBar);
            fn_7F27E314(&self->mBar, "O2", 16, self->mWidth, 3, gState->mMaxAir, gState->mMaxAir, 0, 30, 3);
            self->mAir = gState->mMaxAir;
            fn_7F27E4C4(&self->mBar, 3);
            fn_7F27E0C8(&self->mBar);
            sAirGain = sAirChange = -1.0f;
            break;
        }
        message--;
    }
}

static void SnakeAirUpdate(SnakeAir* self) {
    LifeBar* bar;
    s32 isUnder = 0;
    f32 before, air, loss, gain;

    AirReadMessages(self);
    bar = &self->mBar;
    if (PlayHasStopped() != 0 || (self->mFlags & kAirHidden)) {
        fn_7F27E648(bar);
        return;
    }
    before = self->mAir;
    air = before + (gState->mAir - (s32)before);
    loss = before - air;
    gain = 0.0f;
    self->mBar.mFlags &= ~0x10;
    if (SnakeStatus(2, 0) != 0 && lbl_80556DEC > lbl_80580B64->xad4_) {
        isUnder = 1;
    }
    if (loss > 0.1f || SnakeStatus(0x2000000000000000LL, 0) != 0 ||
        lbl_80556DEC > SnakeActorPtr->mObject->mParts[kPartHead].mMatrix.mRow[3].y || isUnder) {
        if (gGameStatus & 0x8000000) {
            return;
        }
        fn_7F27E638(bar);
        self->mFullTime = 0;
        if ((lbl_80580B64 != NULL && (lbl_80580B64->mPad->mPressed & sAirButton) && self->mPressed < 0.0f) ||
            (SnakeStatus(0, 0x8000000000000200LL) != 0 && (gPads[0].mPressed & sAirButton))) {
            self->mPressed = 6.0f;
        }
        if (fn_7F2BBB3C() != 0 && self->mPressed <= 0.0f) {
            loss += 1.0f;
            if (gState->mLife < gState->mMaxLife) {
                loss += 1.0f;
            }
        }
        if (self->mPressed >= 0.0f) {
            f32 change;

            if (sAirGain > 0.0f) {
                change = sAirGain;
                gain += change / 6.0f;
                sAirChange = -1.0f;
            } else {
                change = sAirChange > 0.0f ? sAirChange : -1.0f;
            }
            self->mPressed -= 1.0f;
            if (change < 0.0f) {
                gain = 0.0f;
                loss = 0.0f;
            }
        }
        if (gState->mItem == kGasMask && SnakeActorPtr->mObject->mParts[kPartHead].mMatrix.mRow[3].y <= lbl_80556DEC) {
            loss *= 0.5;
        }
        air = gain + (before - loss);
        if (air < bar->mLeastLife) {
            air = bar->mLeastLife;
        } else if (air > bar->mFullLife) {
            air = bar->mFullLife;
        }
        bar->mLife = air;
        self->mAir = air;
        if (bar->mLife == bar->mLeastLife) {
            if (self->mPressed <= 0.0f && (fn_7F2BBB3C() != 0 || SnakeStatus(0, 0x8000000000000200LL) != 0) && gFrames % 15 == 0) {
                lbl_8058093C--;
            }
            if (gFrames % 90 == 0 && SnakeStatus(0x1000000, 0) == 0) {
                SoundPlay(0x20, 0x3F, 0x6A);
                if (lbl_80580B64 != NULL) {
                    lbl_80580B64->x2c6_ |= 0x10;
                }
            }
        } else if (bar->mLife < bar->mFullLife / 3) {
            if (gFrames % 90 == 0) {
                if (SnakeStatus(0x1000000, 0) == 0) {
                    SoundPlay(0x20, 0x3F, 0x6A);
                }
                self->mBar.mFlags |= 0x10;
            }
        }
    } else {
        if (air < bar->mFullLife) {
            if (SnakeStatus(0x10000000000LL, 0) == 0) {
                air += 0.008f * bar->mFullLife;
            }
        } else {
            air = bar->mFullLife;
            if (self->mFullTime < kAirShown) {
                if (++self->mFullTime >= kAirShown) {
                    fn_7F27E648(bar);
                }
            }
        }
        bar->mLife = air;
        self->mAir = air;
        self->mPressed = 0.0f;
    }
    if (SnakeItemInUse() == 0x25) {
        bar->mLife = bar->mFullLife;
    }
    gState->mAir = bar->mLife;
    if (self->mFlags & kAirAlways) {
        fn_7F27E638(bar);
    }
}

static void SnakeAirEnd(SnakeAir* self) {
    fn_7F27E1C0(&self->mBar);
    sSnakeAir = NULL;
}

static s32 SnakeAirInit(SnakeAir* self, s32 name) {
    LifeBar* bar;
    s32 most, width;

    self->mName = name;
    most = gState->mMaxAir;
    if (ScriptFind('m') != NULL) {
        most = ScriptNextNumber();
    }
    bar = &self->mBar;
    gState->mAir = most;
    gState->mMaxAir = most;
    self->mAir = most;
    gState->mAir = ScriptNumber('s', gState->mAir);
    width = ScriptNumber('l', gState->mMaxAir / 15);
    self->mWidth = width;
    fn_7F27E314(bar, "O2", 16, width, 3, gState->mAir, gState->mMaxAir, 0, 30, 3);
    fn_7F27E4C4(bar, 3);
    fn_7F27E0C8(bar);
    sAirChange = -1.0f;
    sAirGain = -1.0f;
    sAirButton = 0x10;
    return 0;
}

void* NewSnakeAir(s32 name) {
    SnakeAir* self = ActorNew(5, 0x2000, sizeof(SnakeAir), 40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SnakeAirUpdate, (ActorFunc)SnakeAirEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SnakeAirInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sSnakeAir = self;
    return self;
}
