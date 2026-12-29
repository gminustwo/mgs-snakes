#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/QuickChange.h"
#include "Game/ScriptEvents.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeHands.h"
#include "Game/SnakeReset.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

/* The weapon and the item in Snake's hands: he takes what the player has chosen (gState) as soon as he can. */

enum {                                              /* SnakeWeapon.mFlags, SnakeItem.mFlags */
    kGearEyes = 0x40,                               /* of a weapon: he looks through his own eyes */
    kItemEyes = 4,                                  /* of an item: the same */
    kItemWorn = 8,
    kItemHolds = 0x20,                              /* he does nothing else with it (a guess) */
    kGearStops = 0x420,                             /* he begins anew when it goes (a guess) */
    kGearOtherState = 0x800000                      /* uses x9e0_, not mWeaponState */
};


void SnakeTakeWeapon(SnakeActor* self, s32 keepsAct) {
    void* actor;
    SnakeWeapon* kind;
    void* (*make)(Control*, Body**, s32*, s32*, s32);

    kind = &lbl_7F485120[gState->mWeapon];
    if (!(gState->mFlags & 0x200)) {
        if (gState->mWeapon != 0 && gState->mLastWeapon != gState->mWeapon) {
            lbl_80580938 = 0;
        }
    } else if (gState->mWeapon != 0 && gState->mLastWeapon != 0 && gState->mLastWeapon != gState->mWeapon) {
        lbl_80580938 = 0;
    }
    make = kind->mNew;
    if (make != NULL) {
        if (kind->mFlags & kGearOtherState) {
            actor = make(&self->mControl, &self->x9c0_, &self->x9c4_, &self->x9e0_, 2);
        } else {
            actor = make(&self->mControl, &self->x9c0_, &self->x9c4_, &self->mWeaponState, 2);
        }
        self->mWeaponState = 0;
    } else {
        actor = NULL;
    }
    if (actor == NULL && make != NULL) {
        return;
    }
    if (kind->mAct != NULL) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, kind->mAct);
    } else if (self->mWeaponKind != NULL && (self->mWeaponKind->mFlags & kGearStops)) {
        if (keepsAct == 0) {
            s32 names[3] = {0x42D644, 0x407324, 0x1E7764};

            SnakeLeanReset(self);
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
            self->mActName = names[self->xf40_];
        } else if (!SnakeOwnHas2(2)) {
            self->mActTime = 0;
            self->xa50_ = 0;
        }
    } else if (!SnakeOwnHas2(2)) {
        self->mActTime = 0;
        self->xa50_ = 0;
    }
    if ((SnakeWeaponFlags(self) & kGearEyes) && !(kind->mFlags & kGearEyes)) {
        SnakeEyesOff(self);
    }
    if (self->mWeaponKind != NULL && self->mWeaponKind->x10_ != NULL) {
        self->mWeaponKind->x10_(self, 0);
    }
    self->mWeapon = gState->mWeapon;
    self->mWeaponActor = actor;
    self->mWeaponKind = kind;
    gWeaponChanged = 0;
    SnakeLetGo(self);
    SnakeBeginUpperAct(self, NULL);
    SnakeArmsMotion(self, 0);
    self->xac1_ = 0;
    fn_7F293FE8(self);
    fn_7F07AA5C(0, 0x8000000000000100LL);
    ScriptEventCall(5);
}

void SnakeChangeWeapon(SnakeActor* self) {
    s32 keepsAct;

    if (SnakeSharedHas(1) && !(SnakeWeaponFlags(self) & kGearEyes) && !(SnakeItemFlags(self) & kItemEyes)
        && (AmmoCount(self->mWeapon) > 0 || !(SnakeWeaponFlags(self) & 0x2000000))) {
        SnakeSharedSet(0x2000000);
    }
    if (SnakeItemFlags(self) & (kItemEyes | kItemWorn)) {
        SnakeSharedSet(0x2000000);
    }
    if (SnakeSharedHas(0x10000000000LL) && self->mUnhurt == 0) {
        SnakeOwnSet(0x100);
    }
    keepsAct = 0;
    if (SnakeSharedHas(0x40000000040LL)) {
        if (!SnakeOwnHas(0x21000)) {
            SnakeSharedSet(0x100000000LL);
            keepsAct = 1;
        } else if (SnakeOwnHas(0x20000)) {
            SnakeSharedSet(0x100000000LL);
            keepsAct = 0;
        } else {
            SnakeSharedSet(0x2000000);
        }
    }
    if (gWeaponChanged == 0 && gState->mWeapon != self->mWeapon) {
        gState->mLastWeapon = self->mWeapon;
        gWeaponChanged = 1;
    }
    if (lbl_7F4860E0 >= 0) {
        gState->mLastWeapon = lbl_7F4860E0;
        lbl_7F4860E0 = -1;
    }
    if (gWeaponChanged == 0 || SnakeSharedHas(0x2000000) || SnakeOwnHas2(0x10) || SnakeOwnHas(0x100)) {
        if (PlayHasStopped() == 0 || gWeaponChanged != 1 || SnakeSharedHas(0x8000) || gState->mWeapon != 0) {
            return;
        }
    }
    if (self->mWeapon == gState->mWeapon && !(gWeaponFlags[gState->mWeapon] & 8)) {
        gWeaponChanged = 0;
        return;
    }
    if (self->mWeaponActor != NULL) {
        ActorEndNowIfAlive(self->mWeaponActor);
        self->mWeaponActor = NULL;
        fn_7F2568F0();
    }
    SnakeTakeWeapon(self, keepsAct);
    SnakeSetWeaponMotions(self->mWeapon);
    if (SnakeOwnHas(0x20000)) {
        SnakeSharedSet(0x400000000LL);
    }
}

void SnakeTakeItem(SnakeActor* self, SnakeItem* kind, s32 keepsAct) {
    void* actor;
    u32 before;
    s32 hasNewAct;
    void* (*make)(Control*, Body**, s32*, s32*);

    hasNewAct = 0;
    make = kind->mNew;
    before = self->mItem;
    if (make != NULL) {
        self->x9dc_ = kind->mPart;
        actor = make(&self->mControl, &self->x9d8_, &self->x9dc_, &self->mItemState);
    } else {
        actor = NULL;
    }
    if (actor == NULL && make != NULL) {
        return;
    }
    if (kind->mAct != NULL) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, kind->mAct);
        if (kind->mAct == BoxPullOverAct) {
            SnakeSharedSet(0x80000000000LL);
        }
        hasNewAct = 1;
    } else if (self->mItemKind != NULL && (self->mItemKind->mFlags & kItemHolds) && keepsAct == 0) {
        SnakeLeanReset(self);
        if (gSnakeStatus & 0x200000000000LL) {
            SnakeBeginAct(self, SwimStandAct);
        } else {
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
        }
        hasNewAct = 1;
    }
    if ((SnakeItemFlags(self) & kItemEyes) && !(kind->mFlags & kItemEyes)) {
        SnakeEyesOff(self);
    }
    if (self->mItemKind != NULL && self->mItemKind->x14_ != NULL) {
        self->mItemKind->x14_(self, 0);
    }
    self->mItem = gState->mItem;
    self->mItemActor = actor;
    self->mItemKind = kind;
    if (hasNewAct != 0) {
        SnakeLetGo(self);
        SnakeBeginUpperAct(self, NULL);
        SnakeArmsMotion(self, 0);
    }
    if (keepsAct == 0 && ((gItemFlags[before] | gItemFlags[gState->mItem]) & 0x100)) {
        s32 word = 0;

        SnakeSendMessage(0xD9D9A0, &word, 1);
    }
    if ((s32)before == 6 || gState->mItem == 6) {
        fn_7F28FD64(self->xfac_);
    }
    ScriptEventCall(4);
}

void SnakeChangeItem(SnakeActor* self) {
    SnakeItem* kind;
    s32 keepsAct;

    if (SnakeSharedHas(1) && !(SnakeWeaponFlags(self) & kGearEyes) && !(SnakeItemFlags(self) & kItemEyes)) {
        SnakeSharedSet(0x4000000);
    }
    if (SnakeSharedHas(0x10000000000LL) && self->mUnhurt == 0) {
        SnakeOwnSet(0x200);
    }
    keepsAct = 0;
    if (SnakeSharedHas(0x40000000040LL)) {
        if (!SnakeOwnHas(0x21000)) {
            SnakeSharedSet(0x200000000LL);
            keepsAct = 1;
        } else if (SnakeOwnHas(0x20000)) {
            if (!(gItemFlags[gState->mLastItem] & kItemHolds)) {
                SnakeSharedSet(0x200000000LL);
                keepsAct = 1;
            } else {
                SnakeSharedSet(0x4000000);
            }
        } else {
            SnakeSharedSet(0x4000000);
        }
    }
    if (gItemChanged == 0 && gState->mItem != self->mItem) {
        gState->mLastItem = self->mItem;
        gItemChanged = 1;
    }
    if (lbl_7F4860E1 >= 0) {
        gState->mLastItem = lbl_7F4860E1;
        lbl_7F4860E1 = -1;
    }
    if (gState->mItem != self->mItem) {
        kind = &lbl_7F4852D8[gState->mItem];
        if (SnakeSharedHas(0x4000000) || SnakeOwnHas(0x200) || SnakeOwnHas2(0x20)) {
            if ((PlayHasStopped() && SnakeSharedHas(0x8000)) || (kind->mFlags & kItemHolds)) {
                return;
            }
        }
        if (self->mItemActor != NULL) {
            ActorEndNowIfAlive(self->mItemActor);
            self->mItemActor = NULL;
        }
        SnakeTakeItem(self, kind, keepsAct);
    }
}

void SnakePutWeaponAway(SnakeActor* self) {
    gWeaponChanged = 1;
    gState->mWeapon = 0;
    if (self->mWeapon != 0) {
        gState->mLastWeapon = self->mWeapon;
    }
    if (self->mWeaponActor != NULL) {
        ActorEndNowIfAlive(self->mWeaponActor);
        self->mWeaponActor = NULL;
    }
    SnakeTakeWeapon(self, 1);
    SnakeSetWeaponMotions(self->mWeapon);
}

void SnakePutItemAway(SnakeActor* self) {
    SnakeItem* kind;

    gState->mItem = 0;
    if (self->mItem != 0) {
        gState->mLastItem = self->mItem;
    }
    kind = &lbl_7F4852D8[gState->mItem];
    if (self->mItemActor != NULL) {
        ActorEndNowIfAlive(self->mItemActor);
        self->mItemActor = NULL;
    }
    SnakeTakeItem(self, kind, 1);
}

void fn_7F29E0A8(SnakeActor* self) {
    fn_7F2994D4(self);
}

void fn_7F29E0C8(SnakeActor* self) {
    lbl_80580B64->mGoalYaw = self->mPad->mDirection;
    fn_7F29A03C(self);
}

void fn_7F29E100(SnakeActor* self) {
    SnakePutWeaponAway(self);
}

void fn_7F29E120(SnakeActor* self) {
    SnakePutItemAway(self);
}

s32 fn_7F29E140(SnakeActor* self) {
    return fn_7F29ADE0(self);
}

s32 fn_7F29E160(void) {
    SnakeActor* self = lbl_80580B64;

    if (SnakeWeaponFlags(self) & kGearEyes) {
        SnakePutWeaponAway(self);
    }
    if (SnakeItemFlags(self) & (kItemEyes | kItemWorn)) {
        SnakePutItemAway(self);
    }
    return 1;
}

s32 fn_7F29E1C4(void) {
    SnakeActor* self = lbl_80580B64;

    if (SnakeWeaponFlags(self) & kGearEyes) {
        SnakePutWeaponAway(self);
    }
    if ((SnakeItemFlags(self) & (kItemEyes | kItemWorn)) && !(SnakeItemFlags(self) & kItemWorn)) {
        SnakePutItemAway(self);
    }
    return 1;
}
