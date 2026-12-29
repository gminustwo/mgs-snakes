#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/SoundPlace.h"

/* The states of a guard with a way of his own (WatcherWork.x308_): what he notices (mNoticed) begins one of them, most in files of their
 * own, and when it is over he goes back to his way. Near to Game/WatcherPartner.c, with other numbers and another order. What the bits
 * and most of the states are is unknown. */

enum {                              /* WatcherWork.x308_; the others: something he noticed */
    kStateWay = 0,                  /* goes along his way */
    kStateDown = 1,                 /* he is hurt or lay down (a guess) */
    kStateDone = 8                  /* he fights or raises the alarm (a guess) */
};

/* What comes before everything else. */
static void NoticeAlarm(WatcherWork* work) {
    if (work->mNoticed & 0x1800) {
        work->x308_ = kStateDone;
        fn_7F13DA00(work);
    } else if (work->mAlarm >= 2) {
        work->x308_ = kStateDone;
        if (work->x304_ == 2) {
            fn_7F13DB28(work);
        } else {
            fn_7F13D8F0(work);
        }
    } else if (work->x186_ == 3) {
        work->x308_ = kStateDone;
        if (work->x304_ == 2) {
            fn_7F13DB28(work);
        } else {
            fn_7F13D8F0(work);
        }
    }
}

/* What he does about what he noticed while he is in one of the states: the first ones that hold are overruled by later ones. */
static void Notice15(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice13(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice7(WatcherWork* work) {
    if (work->mNoticed & 1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice3(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice9(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice10(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        fn_7F1298AC(work);
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        fn_7F1298AC(work);
        work->x308_ = 6;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        fn_7F1298AC(work);
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        fn_7F1298AC(work);
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        fn_7F1298AC(work);
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        fn_7F1298AC(work);
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice6(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->x186_ != 2 && (work->mNoticed & 1)) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice12(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice14(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice4(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        work->x308_ = 2;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice2(WatcherWork* work) {
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice11(WatcherWork* work) {
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice5(WatcherWork* work) {
    if (work->mAlarm > 8) {
        work->x324_ &= ~0x800;
        work->x308_ = kStateDone;
        fn_7F13D8F0(work);
    }
}

static void Notice1(WatcherWork* work) {
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 5;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

/* The same on his way. The squad's script hears of it: which of these it was. */
static void NoticeOwn(WatcherWork* work) {
    s32 what = 0;

    if (work->mNoticed & 0x8000000) {
        work->x308_ = 15;
        fn_7F14808C(work);
        what = 9;
    }
    if (work->mNoticed & 0x1000000) {
        work->x308_ = 13;
        fn_7F1457F4(work);
        what = 7;
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
        what = 1;
    }
    if (work->mNoticed & 0x8000) {
        work->x308_ = 9;
        fn_7F141894(work);
        what = 4;
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
        what = 3;
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 6;
        fn_7F147958(work);
        what = 5;
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 12;
        fn_7F16A398(work);
        what = 6;
    }
    if (work->mNoticed & 0x2000000) {
        work->x308_ = 14;
        fn_7F136674(work);
        what = 8;
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 4;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        if (work->x330_ & 0x400) {
            if (work->x284_ != work->x2d8_->x138_ && work->x288_ != work->x2d8_->x138_) {
                work->x308_ = 2;
                fn_7F13FB78(work);
            } else {
                work->mNoticed &= ~0x40;
            }
        } else {
            work->x308_ = 2;
            fn_7F13FB78(work);
        }
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
        what = 2;
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = 5;
        fn_7F144464(work);
    }
    if (work->x330_ & 0x400) {
        if (work->mNoticed & 0x1800) {
            work->x308_ = 3;
            fn_7F146A0C(work);
            what = 1;
        }
    } else if (work->mNoticed & 0x1800) {
        work->x308_ = kStateDone;
        fn_7F13DA00(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateDone;
        fn_7F13D8F0(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateDone;
        fn_7F13D8F0(work);
    }
    if (fn_7F12948C(work->mActs) && what != 0) {
        s32* call = work->x398_;

        call[2] = work->mControl->mPosition.x;
        call[3] = work->mControl->mPosition.y;
        call[4] = work->mControl->mPosition.z;
        call[5] = what;
        call[1] = 4;
        fn_7F129B98(call);
    }
}

/* After a frame of each of the other states: back to his way if the state is over, then what he noticed. */
static void After15(WatcherWork* work) {
    if (!(work->x254_ & 0x8000000)) {
        fn_7F168C44(work);
    }
    Notice15(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x1000000)) {
        fn_7F168C44(work);
    }
    Notice13(work);
}

static void After7(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F168C44(work);
    }
    Notice7(work);
}

static void After3(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F168C44(work);
    }
    Notice3(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x8000)) {
        fn_7F168C44(work);
    }
    Notice9(work);
}

static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F168C44(work);
    }
    Notice10(work);
}

static void After6(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F168C44(work);
    }
    Notice6(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x400000)) {
        fn_7F168C44(work);
    }
    Notice12(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x2000000)) {
        fn_7F168C44(work);
    }
    Notice14(work);
}

static void After4(WatcherWork* work) {
    if (!(work->x254_ & 0x80)) {
        fn_7F168C44(work);
    }
    Notice4(work);
}

static void After2(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F168C44(work);
    }
    Notice2(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F168C44(work);
    }
    Notice11(work);
}

static void After5(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F168C44(work);
    }
    Notice5(work);
}

static void After1(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F168C44(work);
    }
    Notice1(work);
}

static void AfterDone(WatcherWork* work) {
    if (work->x324_ & 0x10000) {
        work->x324_ = 0;
        fn_7F168C44(work);
    }
}

#define RUN_STATE(work)              \
    switch ((work)->x308_) {         \
    case kStateWay:                  \
        fn_7F16709C(work);           \
        NoticeOwn(work);             \
        break;                       \
    case 15:                         \
        fn_7F148018(work);           \
        After15(work);               \
        break;                       \
    case 13:                         \
        fn_7F145740(work);           \
        After13(work);               \
        break;                       \
    case 7:                          \
        fn_7F1485EC(work);           \
        After7(work);                \
        break;                       \
    case 3:                          \
        fn_7F14693C(work);           \
        After3(work);                \
        break;                       \
    case 9:                          \
        fn_7F1417B0(work);           \
        After9(work);                \
        break;                       \
    case 10:                         \
        fn_7F14A928(work);           \
        After10(work);               \
        break;                       \
    case 6:                          \
        fn_7F1478BC(work);           \
        After6(work);                \
        break;                       \
    case 12:                         \
        fn_7F16A280(work);           \
        After12(work);               \
        break;                       \
    case 14:                         \
        fn_7F1363D8(work);           \
        After14(work);               \
        break;                       \
    case 4:                          \
        fn_7F139838(work);           \
        After4(work);                \
        break;                       \
    case 2:                          \
        fn_7F13F9A4(work);           \
        After2(work);                \
        break;                       \
    case 11:                         \
        fn_7F138248(work);           \
        After11(work);               \
        break;                       \
    case 5:                          \
        fn_7F144218(work);           \
        After5(work);                \
        break;                       \
    case kStateDown:                 \
        fn_7F13AC14(work);           \
        After1(work);                \
        break;                       \
    case kStateDone:                 \
        fn_7F13D678(work);           \
        AfterDone(work);             \
        break;                       \
    }

void fn_7F1689B4(WatcherWork* work) {
    RUN_STATE(work)
}

void fn_7F168AFC(WatcherWork* work) {
    RUN_STATE(work)
}

void fn_7F168C44(WatcherWork* work) {
    work->x304_ = 0;
    if (!fn_7F12948C(work->mActs) && work->x254_ == 0x200) {
        work->x308_ = 5;
        return;
    }
    fn_7F1292D0(work);
    work->x254_ = 0;
    work->mActs->mObey = fn_7F164CF4;
    work->mLookColor = 1;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    if (work->mActs->xf0e_ & 0xF) {
        work->x308_ = kStateDown;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    if (fn_7F165444(work)) {
        return;
    }
    if (fn_7F170398() & 0x4000) {
        if (work->mWay->mNow != 0) {
            fn_7F12D748(work->mWay, &work->mGoal);
        } else {
            fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
        }
    } else {
        fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    }
    work->x308_ = kStateWay;
    work->x30c_ = 0;
    work->x314_ = 0;
}

void fn_7F168D74(WatcherWork* work) {
    work->x304_ = 0;
    if (work->x324_ & 1) {
        work->x308_ = kStateDone;
        fn_7F13D8F0(work);
        return;
    }
    if (work->x258_ != 1 && work->x258_ != 2 && work->x254_ == 0x200) {
        work->x308_ = 5;
        fn_7F1445C0(work);
        return;
    }
    if (fn_7F12AAE8(work)) {
        work->x308_ = 5;
        fn_7F144464(work);
        return;
    }
    if (work->x258_ == 1 || work->x258_ == 2 || work->x258_ == 8) {
        work->x308_ = 7;
        fn_7F148690(work);
    } else {
        work->x308_ = kStateDown;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

void fn_7F168E5C(WatcherWork* work) {
    work->x304_ = 0;
    if (!fn_7F12948C(work->mActs) && work->x254_ == 0x200) {
        work->x308_ = 5;
        return;
    }
    fn_7F1292D0(work);
    work->x254_ = 0;
    work->mActs->mObey = fn_7F164CF4;
    work->mLookColor = 1;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    if (work->mActs->xf0e_ & 0xF) {
        work->x308_ = kStateDown;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    if (fn_7F165444(work)) {
        return;
    }
    fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    fn_7F165558(work);
    if (work->mWay->xc00_ == 0x16) {
        work->mActs->mFlags |= 0x100000000000LL;
    }
    work->mActs->mOrders = 0x16;
    fn_7F1159D8(work->mActs, fn_7F128EBC, fn_7F126174(work->mActs), work->mActs->mOrders);
    fn_7F1651C8(work);
    work->mActs->mWantedYaw = work->mWay->xc04_;
    work->x308_ = kStateWay;
    work->x30c_ = fn_7F1657CC(work);
    work->x314_ = 0;
}
