#include "Game/SnakeOrder.h"

/* What Snake does when his life is gone (fn_7F2B76A4), where it isn't the usual (7F2B3D30): in the water, for example (a guess). */

void fn_7F28EF3C(SnakeEndAct* end, SnakeAct act, s32 (*ask)(SnakeActor* self)) {
    end->mAct = act;
    end->mAsk = ask;
    end->mNext = lbl_80580AC8;
    lbl_80580AC8 = end;
}

void fn_7F28EF58(SnakeEndAct* end) {
    SnakeEndAct* before = (SnakeEndAct*)&lbl_80580AC8;      /* its mNext is all that is used */
    SnakeEndAct* it;

    while ((it = before->mNext) != NULL) {
        if (it == end) {
            before->mNext = end->mNext;
            return;
        }
        before = it;
    }
}
