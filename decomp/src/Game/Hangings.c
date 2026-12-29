#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/Hanging.h"
#include "Game/Scene.h"
#include "Game/Status.h"

/* One actor for all that hangs on somebody for a while: a C4 charge, a lamp, a magazine in the hand. A thing is known by its number: its
   kind (kHang...) in the top byte, below it how often the places have been used up, then its place. */

enum { kHangingsUsual = 40 };

#define KIND(number) ((number) >> 24)
#define PLACE(number) ((number) & 0xFFFF)

typedef union Hanging {
    HangSwing mSwing;
    HangBetween mBetween;
    HangLater mLater;
    HangLag mLag;
    HangFall mFall;
} Hanging;
CHECK_SIZEOF(Hanging, 0x19C);

typedef struct HangTimer {
    s32 mEffect;                    /* 0x0  1: it bleeds when it comes off */
    s32 mFrames;                    /* 0x4  until it comes off, -1: never */
} HangTimer;

typedef struct Hangings {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Object** mObjects;              /* 0x20 */
    Hanging* mThings;               /* 0x24 */
    u32* mNumbers;                  /* 0x28  0: free */
    HangTimer* mTimers;             /* 0x2C */
    u8* mIsAlwaysShown;             /* 0x30  not hidden where its body is */
    s32 mRound;                     /* 0x34 */
    s32 mNext;                      /* 0x38 */
    s32 mCount;                     /* 0x3C */
} Hangings;
CHECK_SIZEOF(Hangings, 0x40);

static Hangings* sHangings;         /* 80581370 */

void HangingRemoveObject(Hangings* self, s32 place);

/* It is in the maps its body is in, and hidden from the channels that see neither the body nor its shadow. */
#define FOLLOW(member) \
    self->mObjects[i]->mFlags &= ~0x3000; \
    if (self->mThings[i].member.mBody != NULL) { \
        s32 hidden = 0xF; \
 \
        self->mObjects[i]->mGroups = self->mThings[i].member.mBody->mObject->mGroups; \
        if (!self->mIsAlwaysShown[i]) { \
            Body* body = self->mThings[i].member.mBody; \
 \
            if (body->mShadow != NULL) { \
                hidden &= body->mShadow->mFlags >> 8 & 0xF; \
            } \
            hidden &= body->mObject->mFlags >> 12 & 0xF; \
            self->mObjects[i]->mFlags = self->mObjects[i]->mFlags & ~0xF000 | hidden << 12; \
        } \
    }

void HangingsUpdate(Hangings* self) {
    s32 isJump = 0;
    s32 count = self->mCount;
    s32 i;

    if (GameStatus(0x10000000) && (lbl_805732E4 & 1)) {
        isJump = 1;
    }
    for (i = 0; i < count; i++) {
        if (self->mObjects[i] == NULL) {
            continue;
        }
        switch (KIND(self->mNumbers[i])) {
        case kHangSwings:
            FOLLOW(mSwing);
            if (self->mThings[i].mSwing.mIsNew || isJump) {
                HangSwingReset(&self->mThings[i].mSwing);
                self->mThings[i].mSwing.mIsNew = 0;
            }
            HangSwingMove(self->mObjects[i], &self->mThings[i].mSwing);
            break;
        case kHangBetween:
            FOLLOW(mBetween);
            self->mThings[i].mBetween.mIsNew = 0;
            HangBetweenMove(self->mObjects[i], &self->mThings[i].mBetween);
            break;
        case kHangLater:
            FOLLOW(mLater);
            if (self->mThings[i].mLater.mIsNew || isJump) {
                HangLaterReset(&self->mThings[i].mLater);
                self->mThings[i].mLater.mIsNew = 0;
            }
            HangLaterMove(self->mObjects[i], &self->mThings[i].mLater);
            break;
        case kHangLaterFree:
            FOLLOW(mLater);
            if (self->mThings[i].mLater.mIsNew || isJump) {
                HangLaterReset(&self->mThings[i].mLater);
                self->mThings[i].mLater.mIsNew = 0;
            }
            HangLaterMoveFree(self->mObjects[i], &self->mThings[i].mLater);
            break;
        case kHangLags:
            FOLLOW(mLag);
            if (self->mThings[i].mLag.mIsNew || isJump) {
                HangLagReset(&self->mThings[i].mLag);
                self->mThings[i].mLag.mIsNew = 0;
            }
            HangLagMove(self->mObjects[i], &self->mThings[i].mLag);
            if (self->mTimers[i].mFrames > 0) {
                self->mTimers[i].mFrames--;
            }
            if (self->mTimers[i].mFrames == 0) {
                Vec4* from;

                if (self->mThings[i].mLag.mBody != NULL) {
                    from = &self->mThings[i].mLag.mBody->mObject->mMatrix.mRow[3];
                } else {
                    from = &self->mObjects[i]->mMatrix.mRow[3];
                }
                switch (self->mTimers[i].mEffect) {
                case 1:
                    fn_7F1E44B4(self->mThings[i].mLag.mPartMatrix, &self->mThings[i].mLag.mPlace, &self->mThings[i].mLag.mTurn.mRow[2]);
                    break;
                }
                HangLagFree(&self->mThings[i].mLag);
                self->mNumbers[i] &= 0xFFFFFF;
                self->mNumbers[i] |= kHangFalls << 24;
                HangFallStart(self->mObjects[i], &self->mThings[i].mFall, from);
                self->mTimers[i].mEffect = 0;
                self->mTimers[i].mFrames = -1;
            }
            break;
        case kHangFalls:
            if (!HangFallMove(self->mObjects[i], &self->mThings[i].mFall)) {
                HangingRemoveObject(self, i);
                self->mNumbers[i] = 0;
            }
            break;
        }
    }
}

void HangingsEnd(Hangings* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        if (self->mObjects[i] != NULL) {
            ObjectHide(self->mObjects[i]);
            ObjectFree(self->mObjects[i]);
            self->mObjects[i] = NULL;
            switch (KIND(self->mNumbers[i])) {
            case kHangSwings:
            case kHangBetween:
            case kHangFalls:
                self->mNumbers[i] = 0;
                break;
            case kHangLater:
            case kHangLaterFree:
                HangLaterFree(&sHangings->mThings[i].mLater);
                self->mNumbers[i] = 0;
                break;
            case kHangLags:
                HangLagFree(&sHangings->mThings[i].mLag);
                self->mNumbers[i] = 0;
                break;
            }
        }
    }
    GV_FreeMemory(self->mThings);
    sHangings = NULL;
}

/* All its lists are one block of memory. */
void HangingsInit(Hangings* self) {
    s32 size;

    self->mObjects = NULL;
    self->mNumbers = NULL;
    self->mCount = kHangingsUsual;
    self->mNext = 0;
    self->mRound = 0;
    if (ScriptFind('s') != NULL) {
        self->mCount = ScriptNextNumber();
    }
    size = self->mCount * (sizeof(Hanging) + sizeof(Object*) + sizeof(u32) + sizeof(HangTimer) + sizeof(u8));
    self->mThings = GV_AllocMemory(size);
    if (self->mThings != NULL) {
        MemClear(self->mThings, size);
        self->mObjects = (Object**)&self->mThings[self->mCount];
        self->mNumbers = (u32*)&self->mObjects[self->mCount];
        self->mTimers = (HangTimer*)&self->mNumbers[self->mCount];
        self->mIsAlwaysShown = (u8*)&self->mTimers[self->mCount];
    }
}

void* NewHangings(void) {
    if (sHangings != NULL) {
        return NULL;
    }
    if ((sHangings = ActorNew(8, 0x2000, sizeof(Hangings), 0)) != NULL) {
        ActorSetFuncs(sHangings, (ActorFunc)HangingsUpdate, (ActorFunc)HangingsEnd);
        HangingsInit(sHangings);
    }
    return sHangings;
}

/* The object of the next thing. 0: no room */
s32 HangingMakeObject(Hangings* self, s32 model) {
    s32 place = self->mNext;

    if ((self->mObjects[place] = ObjectNew(ResourceGet(ResourceId(model, 'k')), 0x22, 0)) == NULL) {
        return 0;
    }
    ObjectShow(self->mObjects[place]);
    self->mObjects[place]->mFlags |= 0x3000;
    return 1;
}

void HangingRemoveObject(Hangings* self, s32 place) {
    if (self->mObjects[place] != NULL) {
        ObjectHide(self->mObjects[place]);
        ObjectFree(self->mObjects[place]);
        self->mObjects[place] = NULL;
    }
}

void HangingWarm(Hangings* self, s32 place, s32 isWarm) {
    if (self->mObjects[place] != NULL) {
        if (isWarm) {
            self->mObjects[place]->mFlags |= kObjectWarm;
        } else {
            self->mObjects[place]->mFlags &= ~kObjectWarm;
        }
    }
}

/* Whatever is still at the next place goes. */
void HangingMakeRoom(Hangings* self) {
    s32 place = self->mNext;

    switch (KIND(self->mNumbers[place])) {
    case kHangSwings:
    case kHangBetween:
    case kHangFalls:
        HangingRemoveObject(self, self->mNext);
        self->mNumbers[place] = 0;
        self->mTimers[place].mEffect = 0;
        self->mTimers[place].mFrames = -1;
        break;
    case kHangLater:
    case kHangLaterFree:
        HangingRemoveObject(self, place);
        HangLaterFree(&self->mThings[place].mLater);
        self->mNumbers[place] = 0;
        self->mTimers[place].mEffect = 0;
        self->mTimers[place].mFrames = -1;
        break;
    case kHangLags:
        HangingRemoveObject(self, place);
        HangLagFree(&self->mThings[place].mLag);
        self->mNumbers[place] = 0;
        self->mTimers[place].mEffect = 0;
        self->mTimers[place].mFrames = -1;
        break;
    }
}

void fn_7F2F6B9C(s32 number) {
    if (sHangings != NULL && number == sHangings->mNumbers[PLACE(number)]) {
        switch (KIND(sHangings->mNumbers[PLACE(number)])) {
        case kHangSwings:
        case kHangBetween:
        case kHangFalls:
            HangingRemoveObject(sHangings, PLACE(number));
            sHangings->mNumbers[PLACE(number)] = 0;
            break;
        case kHangLater:
        case kHangLaterFree:
            HangingRemoveObject(sHangings, PLACE(number));
            HangLaterFree(&sHangings->mThings[PLACE(number)].mLater);
            sHangings->mNumbers[PLACE(number)] = 0;
            break;
        case kHangLags:
            HangingRemoveObject(sHangings, PLACE(number));
            HangLagFree(&sHangings->mThings[PLACE(number)].mLag);
            sHangings->mNumbers[PLACE(number)] = 0;
            break;
        }
    }
}

/* kind: 0 or less: all. Those that fall already stay. */
void HangingsRemoveFrom(s32 kind, Body* body) {
    s32 i;

    if (sHangings == NULL) {
        return;
    }
    for (i = 0; i < sHangings->mCount; i++) {
        if (kind > 0 && kind != KIND(sHangings->mNumbers[i])) {
            continue;
        }
        switch ((s32)KIND(sHangings->mNumbers[i])) {
        case kHangSwings:
            if (sHangings->mThings[i].mSwing.mBody == body) {
                HangingRemoveObject(sHangings, i);
                sHangings->mNumbers[i] = 0;
                sHangings->mTimers[i].mEffect = 0;
                sHangings->mTimers[i].mFrames = -1;
            }
            break;
        case kHangBetween:
            if (sHangings->mThings[i].mBetween.mBody == body) {
                HangingRemoveObject(sHangings, i);
                sHangings->mNumbers[i] = 0;
                sHangings->mTimers[i].mEffect = 0;
                sHangings->mTimers[i].mFrames = -1;
            }
            break;
        case kHangLater:
        case kHangLaterFree:
            if (sHangings->mThings[i].mLater.mBody == body) {
                HangingRemoveObject(sHangings, i);
                HangLaterFree(&sHangings->mThings[i].mLater);
                sHangings->mNumbers[i] = 0;
                sHangings->mTimers[i].mEffect = 0;
                sHangings->mTimers[i].mFrames = -1;
            }
            break;
        case kHangLags:
            if (sHangings->mThings[i].mLag.mBody == body) {
                HangingRemoveObject(sHangings, i);
                HangLagFree(&sHangings->mThings[i].mLag);
                sHangings->mNumbers[i] = 0;
                sHangings->mTimers[i].mEffect = 0;
                sHangings->mTimers[i].mFrames = -1;
            }
            break;
        }
    }
}

void fn_7F2F6F10(Body* body) {
    HangingsRemoveFrom(-1, body);
}

void fn_7F2F6FA4(s32 kind, Body* body, s32 effect, s32 frames, s32 spread) {
    Vec4* from;
    s32 i;

    if (sHangings == NULL) {
        return;
    }
    for (i = 0; i < sHangings->mCount; i++) {
        if (kind > 0 && kind != KIND(sHangings->mNumbers[i])) {
            continue;
        }
        switch ((s32)KIND(sHangings->mNumbers[i])) {
        case kHangSwings:
            if (sHangings->mThings[i].mSwing.mBody == body) {
                from = &body->mObject->mMatrix.mRow[3];
                sHangings->mNumbers[i] &= 0xFFFFFF;
                sHangings->mNumbers[i] |= kHangFalls << 24;
                HangFallStart(sHangings->mObjects[i], &sHangings->mThings[i].mFall, from);
            }
            break;
        case kHangBetween:
            if (sHangings->mThings[i].mBetween.mBody == body) {
                from = &body->mObject->mMatrix.mRow[3];
                sHangings->mNumbers[i] &= 0xFFFFFF;
                sHangings->mNumbers[i] |= kHangFalls << 24;
                HangFallStart(sHangings->mObjects[i], &sHangings->mThings[i].mFall, from);
            }
            break;
        case kHangLater:
        case kHangLaterFree:
            if (sHangings->mThings[i].mLater.mBody == body) {
                HangLaterFree(&sHangings->mThings[i].mLater);
                from = &body->mObject->mMatrix.mRow[3];
                sHangings->mNumbers[i] &= 0xFFFFFF;
                sHangings->mNumbers[i] |= kHangFalls << 24;
                HangFallStart(sHangings->mObjects[i], &sHangings->mThings[i].mFall, from);
            }
            break;
        case kHangLags:
            if (sHangings->mThings[i].mLag.mBody == body) {
                sHangings->mTimers[i].mEffect = effect;
                sHangings->mTimers[i].mFrames = frames + (s32)(spread * Random01());
            }
            break;
        }
    }
}

void fn_7F2F720C(Body* body, s32 effect, s32 frames, s32 spread) {
    fn_7F2F6FA4(-1, body, effect, frames, spread);
}

void fn_7F2F7248(s32 number, s32 isWarm) {
    if (sHangings != NULL && number == sHangings->mNumbers[PLACE(number)]) {
        switch ((s32)KIND(sHangings->mNumbers[PLACE(number)])) {
        case kHangSwings:
        case kHangBetween:
        case kHangLater:
        case kHangLags:
        case kHangFalls:
        case kHangLaterFree:
            HangingWarm(sHangings, PLACE(number), isWarm);
            break;
        }
    }
}

s32 HangingsAddLater(Hangings* self, s32 model, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 delay, s32 isAlwaysShown) {
    s32 number;

    HangingMakeRoom(self);
    if (!HangingMakeObject(self, model)) {
        return -1;
    }
    HangLaterSet(&self->mThings[self->mNext].mLater, self->mObjects[self->mNext], turn, body, part, place, delay);
    if (!HangLaterAlloc(&self->mThings[self->mNext].mLater)) {
        HangingRemoveObject(self, self->mNext);
        return -1;
    }
    number = self->mNumbers[self->mNext] = self->mNext | kHangLaterFree << 24 | self->mRound & 0xFF0000;
    self->mTimers[self->mNext].mEffect = 0;
    self->mTimers[self->mNext].mFrames = -1;
    self->mIsAlwaysShown[self->mNext] = isAlwaysShown;
    self->mNext++;
    if (self->mNext >= self->mCount) {
        self->mNext = 0;
        self->mRound += 0x10000;
    }
    return number;
}

s32 fn_7F2F7418(s32 model, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 delay) {
    s32 number = -1;

    if (sHangings != NULL) {
        number = HangingsAddLater(sHangings, model, turn, body, part, place, delay, 0);
    }
    return number;
}

s32 HangingsAddLag(Hangings* self, s32 model, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 angle, s32 delay,
                   s32 isAlwaysShown) {
    s32 number;

    HangingMakeRoom(self);
    if (!HangingMakeObject(self, model)) {
        return -1;
    }
    HangLagMeasure(self->mObjects[self->mNext], &self->mThings[self->mNext].mLag);
    HangLagSet(&self->mThings[self->mNext].mLag, self->mObjects[self->mNext], axis, turn, body, part, place, angle, delay);
    if (!HangLagAlloc(&self->mThings[self->mNext].mLag)) {
        HangingRemoveObject(self, self->mNext);
        return -1;
    }
    number = self->mNumbers[self->mNext] = self->mNext | kHangLags << 24 | self->mRound & 0xFF0000;
    self->mTimers[self->mNext].mEffect = 0;
    self->mTimers[self->mNext].mFrames = -1;
    self->mIsAlwaysShown[self->mNext] = isAlwaysShown;
    self->mNext++;
    if (self->mNext >= self->mCount) {
        self->mNext = 0;
        self->mRound += 0x10000;
    }
    return number;
}

s32 fn_7F2F7610(s32 model, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 angle, s32 delay) {
    s32 number = -1;

    if (sHangings != NULL) {
        number = HangingsAddLag(sHangings, model, axis, turn, body, part, place, angle, delay, 0);
    }
    return number;
}
