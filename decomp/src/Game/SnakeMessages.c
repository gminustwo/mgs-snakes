#include "Game/SnakeOrder.h"
#include "Game/StatusSet.h"
#include "Game/Effects.h"
#include "Runtime/String.h"

/* What the scripts tell Snake. He keeps a message until he can follow it. */

enum {                                              /* a message's first word, as far as it is known */
    kSnakeScene = 0,                                /* fn_7F29A220 */
    kSnakePlace = 1,                                /* x, y, z */
    kSnakeMove = 2,                                 /* pairs: which of x, y, z, and its value */
    kSnakeHud = 3,
    kSnakeSet488 = 4,
    kSnakeHide = 8,
    kSnakeMark = 9,
    kSnakeTurn = 14
};

void fn_7F29A564(SnakeActor* self) {
    Message* message;
    Message* to;
    s32 count;
    s32 kind;
    s32 hasBegun;
    SnakeOrder* order;
    SnakeOrder* found;

    SnakeOwnClear(0x10000000000000LL);
    if (SnakeOwnHas(0x800)) {
        return;
    }
    count = MessagesFor(self->mControl.mName, &message);
    message = message + count - 1;
    to = &self->mMessages[self->mMessageCount];
    lbl_805809AC = 1;
    hasBegun = 0;
    while (--count >= 0) {
        if (self->mMessageCount == 12) {
            break;
        }
        if (hasBegun == 0 && !SnakeSharedHas(0x8000)) {
            kind = message->mWords[0];
            if ((kind == 0 || kind == 10 || kind == 12) && !SnakeSharedHas(0x2000) && (!SnakeOwnHas(0x40) || SnakeOwnHas(0x80))) {
                if (fn_7F29A0C4(self, kind, message)) {
                    SnakeSharedSet(0x2000);
                    SnakeOwnSet(0x10000000000000LL);
                    TargetForget(&self->mTarget);
                    self->mTouched.mHit = 0;
                    SnakeSharedClear(0x600);
                    hasBegun = 1;
                }
                if (kind == 0) {
                    SnakeOwnSet(0x2040010);
                }
            } else if (!SnakeOwnHas(0x8000000000LL) && kind == 5) {
                found = NULL;
                for (order = lbl_80580ADC.mNext; order != NULL; order = order->mNext) {
                    if (kind == order->mNumber) {
                        found = order;
                        break;
                    }
                }
                if (found != NULL && found->mRun(self, message, message->mWordCount) > 0) {
                    SnakeSharedSet(0x2000);
                    SnakeOwnSet(0x10000000000000LL);
                    TargetForget(&self->mTarget);
                    self->mTouched.mHit = 0;
                    SnakeSharedClear(0x600);
                    SnakeOwnSet(0x2040010);
                    hasBegun = 1;
                }
            }
        }
        *to = *message;
        memmove(self->mWords[self->mMessageCount], message->mWords, message->mWordCount * 4);
        to->mWords = self->mWords[self->mMessageCount];
        to++;
        self->mMessageCount++;
        message--;
    }
    lbl_805809AC = 0;
}

void fn_7F29A888(SnakeActor* self) {
    Message* from;
    Message* to;
    s32 left;
    s32 count;
    s32 kind;
    s32 hasBegun;
    s32 result;
    s32* words;
    Vec4 at;

    if (SnakeOwnHas(0x400)) {
        return;
    }
    to = self->mMessages;
    left = self->mMessageCount;
    from = to;
    hasBegun = 0;
    count = 0;
    while (--left >= 0) {
        words = from->mWords;
        kind = words[0];
        switch (kind) {
        case kSnakeScene:
            if (hasBegun == 0) {
                result = fn_7F29A220(self, from);
                if (result >= 0) {
                    from->mWordCount = 0;
                    if (result != 0) {
                        hasBegun = 1;
                    }
                }
            }
            break;
        case kSnakePlace:
            at.x = words[1];
            at.y = words[2];
            at.z = words[3];
            fn_7F297054(self, &self->mControl, &at);
            fn_7F024198(&self->mControl, &at, 0);
            from->mWordCount = 0;
            break;
        case kSnakeMove: {
            s32 i;
            s32* pair = words + 1;

            at = self->mControl.mPosition;
            for (i = from->mWordCount - 1; i >= 2; i -= 2, pair += 2) {
                switch (pair[0]) {
                case 0:
                    at.x = pair[1];
                    break;
                case 1:
                    at.y = pair[1];
                    break;
                case 2:
                    at.z = pair[1];
                    break;
                }
            }
            fn_7F297054(self, &self->mControl, &at);
            fn_7F024198(&self->mControl, &at, 0);
            from->mWordCount = 0;
            break;
        }
        case kSnakeHud:
            if (words[1] == 0xE4E) {
                HudFlags2Clear(3);
            } else {
                HudFlags2Set(3);
            }
            break;
        case kSnakeSet488:
            lbl_80580B64->x488_ = words[1];
            from->mWordCount = 0;
            break;
        case kSnakeHide:
            if (words[1] == 0) {
                SnakeOwnSet(0x40000000000LL);
            } else {
                SnakeOwnClear(0x40000000000LL);
            }
            from->mWordCount = 0;
            break;
        case kSnakeTurn:
            self->mControl.mTurn.y = words[1];
            from->mWordCount = 0;
            break;
        case kSnakeMark: {
            s32 mark = 0;

            ActorLink(self, self->x1004_ = fn_7F22DD68(&self->mBody.mObject->mParts[12], NULL, &self->mControl));
            switch (from->mWords[1]) {
            case 0:
                mark |= 0xA0008005;
                break;
            case 1:
                mark |= 0xA0008004;
                break;
            }
            fn_7F22DA88(self->x1004_, mark);
            from->mWordCount = 0;
            break;
        }
        default:
            if (SnakeOwnHas(0x8000000000LL)) {
                if (SnakeOwnHas(0x10000000000000LL)) {
                    SnakeSharedClear(0x2000);
                }
                from->mWordCount = 0;
            } else if (hasBegun != 0) {
                if (kind != 10 && kind != 12) {
                    if (SnakeOwnHas(0x10000000000000LL)) {
                        SnakeSharedClear(0x2000);
                    }
                    from->mWordCount = 0;
                }
            } else {
                s32 wordCount = from->mWordCount;
                SnakeOrder* found = NULL;
                SnakeOrder* order;

                for (order = lbl_80580ADC.mNext; order != NULL; order = order->mNext) {
                    if (kind == order->mNumber) {
                        found = order;
                        break;
                    }
                }
                if (found != NULL) {
                    result = found->mRun(self, from, wordCount);
                    if (result != 0) {
                        from->mWordCount = 0;
                        if (result == 1) {
                            hasBegun = 1;
                        }
                    }
                    if (result != 1 && SnakeOwnHas(0x10000000000000LL)) {
                        SnakeSharedClear(0x2000);
                    }
                }
            }
            break;
        }
        if (from->mWordCount != 0) {
            words = self->mWords[count];
            *to = *from;
            memmove(words, from->mWords, from->mWordCount * 4);
            to->mWords = words;
            count++;
            to++;
        }
        from++;
    }
    self->mMessageCount = count;
}
