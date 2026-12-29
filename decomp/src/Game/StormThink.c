#include "Game/StormWork.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Nikita.h"
#include "Game/SquadCommand.h"
#include "Game/Status.h"
#include "Game/StormActs.h"
#include "Game/StormTools.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What the guards of Game/StormSquad.h do from step to step, and the frame that calls it (fn_7F3959B8). The first steps are in
 * StormWork.c. WatcherWork.x308_ and x30c_ say which step it is, x314_ how long it lasts. Here WatcherActs.mOrders is the number of an
 * act and no set of bits. */

/* He goes on with another step. */
#define GO_ON(work, state, step) ((work)->x308_ = (state), (work)->x30c_ = (step), (work)->x314_ = 0)

/* Where he goes: to Snake, to the other one he fights, or where everybody goes. */
#define FIND_GOAL(work)                                                     \
    if (fn_7F16E37C() & 1) {                                                \
        fn_7F12D90C((work)->mState, &(work)->mGoal, (work)->mSquad);        \
    } else if (fn_7F16E37C() & 2) {                                         \
        fn_7F12DB14(&(work)->x194_, &(work)->mGoal);                        \
    } else {                                                                \
        fn_7F37AE88(&(work)->mGoal, (work)->mSquad);                        \
    }

/* A bit of Random that is as often 0 as 1 */
#define COIN() (Random() >> 8 & 1)

/* Throws a grenade to where Snake is, or to one certain place. */
static void Throw(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mGoTo = gSnakePosition;
        work->mActs->mOrders = 0x10;
        work->mActs->mGoTo.y = gSnakeControl->mGround;
        if (work->x330_ & 0x8000) {
            work->mActs->mOrders = 0x11;
            work->x330_ &= ~0x8000;
            work->mActs->mGoTo = gStormThrowAt[0];
            work->mActs->mAimAt = work->mActs->mGoTo;
        }
        storm->x20_ = 0;
    }
    if (work->x330_ & 0x2000) {
        Vec4 way;

        VecSubtract(&work->mActs->mAimAt, &work->mControl->mPosition, &way);
        work->mControl->mTurn.y = VecYaw(&way);
    }
    if (work->mActs->xf4c_ == 2) {
        storm->x20_ = 1;
    }
    if (work->mActs->xf4c_ == 1 || work->x314_ > 300) {
        if (storm->x20_ == 1) {
            FIND_GOAL(work);
            if (!fn_7F379C54(work)) {
                fn_7F38D1A0(work, 180);
            }
        }
        fn_7F38AABC(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* Another thing that is thrown at him; he follows Snake with it as long as he sees him. */
static void ThrowAtSnake(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    work->mActs->mOrders = 0x45;
    if (work->x314_ == 0 || work->x186_ >= 2) {
        work->mActs->mGoTo = gSnakePosition;
        storm->x20_ = 0;
    }
    if (work->x314_ >= 110) {
        storm->mFlags |= 0x2000;
    }
    if (work->mActs->xf4c_ == 1 || work->x314_ > 300) {
        work->mActs->mOrders = 6;
        fn_7F38AB90(work);
        return;
    }
    work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &work->mActs->mGoTo);
    work->x314_++;
}

/* Steps to one side, shoots from there and comes back. */
static void LeanOut(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if ((work->x314_ % 60 == 0 || work->mStormSquad->x228_ == 0)
        && fn_7F38A3A4(work->mControl->mPlace, work->mSquad->mPlace)) {
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        work->mActs->mOrders = 2;
        fn_7F38D1A0(work, 180);
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    if (work->x314_ == 0) {
        storm->x20_ = 0;
        work->x318_ = 0;
        if ((storm->x3e_ & 0xFF) == 3) {
            work->mActs->mOrders = 0x31;
        } else {
            work->mActs->mOrders = 0x34;
        }
    }
    switch (storm->x20_) {
    case 0:
        if ((storm->x3e_ & 0xFF) == 3) {
            work->mActs->mOrders = 0x31;
        } else {
            work->mActs->mOrders = 0x34;
        }
        if (work->mActs->xf4c_ != 0) {
            storm->x20_++;
        }
        break;
    case 1:
        if ((storm->x3e_ & 0xFF) == 3) {
            work->mActs->mOrders = 0x32;
        } else {
            work->mActs->mOrders = 0x35;
        }
        fn_7F38B164(work, 0);
        fn_7F38CF54(work, &work->mActs->mAimAt);
        if (work->x318_ > 120) {
            storm->x20_++;
            if (storm->x2e_ == 0) {
                fn_7F38D1A0(work, 180);
            }
        }
        work->x318_++;
        break;
    case 2:
        if ((storm->x3e_ & 0xFF) == 3) {
            work->mActs->mOrders = 0x33;
        } else {
            work->mActs->mOrders = 0x36;
        }
        storm->x20_++;
        break;
    case 3:
        if (work->mActs->xf4c_ != 0) {
            if ((storm->mFlags & 0x10) && work->mSnakeDistance <= work->mLookLength) {
                fn_7F38AB90(work);
            } else {
                fn_7F38A9EC(work);
            }
            return;
        }
        break;
    }
    if (!(storm->mFlags & 0x10)) {
        fn_7F38A9EC(work);
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* Goes for Snake. */
static void GoToSnake(WatcherWork* work) {
    s32 reach = 1000;
    StormMember* storm = work->mStorm;
    s32 way;

    if (fn_7F16E37C() & 1) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        fn_7F38B1F4(work);
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
        fn_7F38B22C(work);
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
        fn_7F38B264(work);
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (fn_7F38C2DC(work)) {
        reach = 1500;
    }
    if (storm->mOrder > 1) {
        reach += 1000;
    }
    if ((gSnakeStatus & 0x20) && storm->mOrder == 0) {
        storm->mFlags |= 1;
        work->mActs->mOrders = 0xD;
    } else {
        storm->mFlags &= ~1;
        work->mActs->mOrders = 2;
    }
    if (work->x314_ % 60 == 0 && fn_7F38A59C(work)) {
        fn_7F38AE78(work);
        return;
    }
    if (work->mStormSquad->mFlags & 1) {
        if (storm->mWalk < 5000) {
            if (storm->mOrder == 0) {
                fn_7F38DE18(work);
            } else {
                fn_7F38DDFC(work);
            }
            return;
        }
        if (storm->mOrder == 0 && work->x314_ > 60 && (PlaceZoneAt(work->mState->x14_)->mFlags & 1)) {
            work->mStormSquad->mFlags &= ~1;
        }
    }
    if ((work->mStormSquad->mFlags & 0x100) && !(gSnakeStatus & 0x2000) && storm->mOrder == 0) {
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way == 1 && fn_7F379D3C(work)) {
        way = -2;
    }
    if (storm->mOrder > 0 && way != -2 && fn_7F38A490(work)) {
        fn_7F38AFE0(work);
        return;
    }
    if (work->mSquad->mFlags & 0x800000) {
        if (storm->mOrder <= 0 || storm->x24_ < reach + 500 || storm->mWalk <= work->mStormSquad->x22c_ + 2000) {
            work->x334_ = 0;
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
            work->x314_++;
            return;
        }
    }
    if (work->x186_ == 3 && !(gSnakeStatus & 0x1000) && !(gSnakeStatus & 0x2000)) {
        fn_7F38A9EC(work);
        return;
    }
    if (!(gSnakeStatus & 0x1000)) {
        if (fn_7F38D3C8(work)) {
            return;
        }
    } else if (work->mStormSquad->mFlags & 2) {
        if (gSnakeStatus & 0x2000) {
            if (work->mSnakeDistance < 2500) {
                work->mActs->mOrders = 0x20;
            }
        } else if (work->mStormSquad->x232_ % 12 == 0 && storm->mOrder == 0
                   && gSnakePosition.y < work->mControl->mPosition.y - 500.0f) {
            fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
            if (!(PlaceZoneAt(work->mState->x14_)->mFlags & 1)) {
                GO_ON(work, kStormGo, 0x3C);
                return;
            }
        } else if (storm->mOrder != 0 && fn_7F38D3C8(work)) {
            return;
        }
    }
    if (fn_7F16E37C() & 1) {
        MapZone* zone = fn_7F033764(gSnakeControl->mMap, PlaceZone(lbl_80580B20));

        if (work->x314_ > 90) {
            if (storm->mOrder == 0 && (work->mStormSquad->mFlags & 0x200)) {
                fn_7F38AC04(work);
                return;
            }
            if ((storm->mFlags & 8) && !(zone->mFlags & 0x40)) {
                fn_7F38AA98(work);
                return;
            }
        }
    }
    if (fn_7F38D31C(work)) {
        fn_7F38AB90(work);
        return;
    }
    if (fn_7F16E37C() & 1) {
        if (work->x314_ >= 12 || (storm->mFlags & 0x10) || work->x186_ >= 2) {
            work->mActs->mWantedYaw = work->x184_;
        } else if (work->x314_ % 60 == 10 && work->mSnakeDistance < work->mLookLength - 1000) {
            Control* control = work->mControl;
            Vec4 eye = control->mPosition;
            Vec4 at;
            s32 turn;

            eye.y += 1000.0f;
            at = lbl_80580A90;
            if (!fn_7F10B744(control->mMap, &eye, &at, 0xF, 0x10000, 0x20)) {
                work->mActs->mWantedYaw = work->x184_;
            } else {
                turn = fn_7F379FC0(work->mControl->mTurn.y, work->x184_);
                turn = __abs(turn);
                if (turn < 0x400) {
                    work->mActs->mWantedYaw = work->x184_;
                }
            }
        } else {
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
        }
        if (storm->mFlags & 0x10) {
            work->mActs->xf4e_ = kGoesAiming;
            fn_7F379E04(work);
            if (work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft) {
                fn_7F38AB2C(work, work->mActs->xf4e_);
                return;
            }
        }
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->mActs->mWantedYaw = work->x194_.x18_;
    } else {
        work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (fn_7F38C734(work)) {
        return;
    }
    if (work->mStormSquad->mFlags == 0 && fn_7F38B298(work)) {
        return;
    }
    if (work->x314_ > 60 && fn_7F38D2B4(work)) {
        fn_7F38AC04(work);
        return;
    }
    work->x314_++;
    if ((work->mStormSquad->mFlags & 0x100) && storm->mOrder > 0) {
        return;
    }
    if (work->mActs->mTraits & 0x10) {
        return;
    }
    if (fn_7F38D31C(work)) {
        fn_7F38AB90(work);
        return;
    }
    if (storm->x3a_ > work->mStormSquad->x21a_) {
        fn_7F38CD54(work);
    }
}

/* Stands and shoots at him, or goes round to another zone. */
static void Fight(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    s32 n;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    n = work->x314_;
    if (fn_7F16E37C() & 1) {
        fn_7F38B1F4(work);
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
        fn_7F38B22C(work);
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
        fn_7F38B264(work);
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mActs->mTraits & 0x10) {
        storm->mFlags &= ~1;
    }
    if ((work->mSquad->mFlags & 0x800000) && storm->mWalk < work->mStormSquad->x22c_ + 1000) {
        work->mActs->mOrders = 2;
        work->x314_ = 0;
        work->x308_ = kStormGo;
        work->x30c_ = 0x2A;
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        return;
    }
    if (work->x314_ % 60 == 0 && fn_7F38A59C(work)) {
        fn_7F38AE78(work);
        return;
    }
    if (work->mStormSquad->mFlags & 1) {
        if (storm->mWalk < 5000) {
            if (storm->mOrder == 0) {
                fn_7F38DE18(work);
            } else {
                fn_7F38DDFC(work);
            }
            return;
        }
        if (storm->mOrder == 0 && work->x314_ > 60
            && (fn_7F033764(work->mControl->mMap, PlaceZone(work->mState->x14_))->mFlags & 1)) {
            work->mStormSquad->mFlags &= ~1;
        }
    }
    if ((work->mStormSquad->mFlags & 2) && !(gSnakeStatus & 0x2000) && work->x186_ != 3 && work->mStormSquad->x232_ % 12 == 0
        && storm->mOrder == 0 && gSnakePosition.y < work->mControl->mPosition.y - 500.0f) {
        GO_ON(work, kStormGo, 0x3C);
        return;
    }
    fn_7F38C2DC(work);
    if (fn_7F16E37C() & 1) {
        if (work->x186_ != 3
            && ((work->mStormSquad->x21e_ <= work->mStormSquad->x21c_ && storm->mOrder <= work->mStormSquad->x21c_)
                || storm->mWalk > work->mStormSquad->x22c_ + 1000)
            && fn_7F38D3C8(work)) {
            if (n > 60 && (work->x30c_ == 0x13 || work->x30c_ == 0x14)) {
                fn_7F37AFA8(work, 0x138, 300);
            }
            return;
        }
    } else if (fn_7F16E37C() & 2) {
        if (work->x194_.mSeen != 3 && fn_7F38D3C8(work)) {
            return;
        }
    } else if (work->mControl->mPlace != work->mStormSquad->mSnakePlace && fn_7F38D3C8(work)) {
        return;
    }
    if ((fn_7F16E37C() & 1) && (work->mSnakeDistance < work->mLookLength * 3 / 4 || storm->x2e_ > 12) && storm->x3a_ > 60
        && !(gSnakeStatus & 0x4000000000LL) && !(gSnakeStatus & 0x10A2) && work->x314_ % 30 == 29
        && work->mStormSquad->x208_ == 0) {
        s32 place;
        WatcherWork* other;
        s32 away;
        s32 canGo = 0;
        s32 steps;

        if (PlaceZone(work->mControl->mPlace) == PlaceZone(lbl_80580B20)) {
            n = fn_7F38BB70(&work->mControl->mPosition, work->mControl->mPlace);
            place = n;
            if (PlaceZone(n) != 0xFF) {
                canGo = 1;
            }
        } else {
            s32 zone;

            place = fn_7F379FDC(work->mControl->mMap, work->mControl->mPlace, lbl_80580B20);
            zone = fn_7F1037F8(work->mControl->mMap, PlaceZone(work->mControl->mPlace), PlaceZone(lbl_80580B20), &steps);
            n = fn_7F0337D4(work->mControl->mMap, zone, zone);
            if (fn_7F3795F0(work->mControl->mMap, lbl_80580B20, work->mControl->mPlace)
                >= fn_7F3795F0(work->mControl->mMap, lbl_80580B20, place)) {
                place = n;
            }
            canGo = 1;
            if (ZoneDoorOnWay(n, work->mControl->mPlace) != NULL) {
                canGo = 0;
            } else if (fn_7F12D0BC(n)) {
                canGo = 0;
            }
        }
        other = fn_7F37A734(work, 1);
        if (other != NULL) {
            if (PlaceZone(n) == PlaceZone(other->mControl->mPlace) && PlaceZone(place) == PlaceZone(other->mControl->mPlace)) {
                s32 zone;

                zone = ZoneAwayFromTwo(work->mControl->mMap, PlaceZone(work->mControl->mPlace), PlaceZone(lbl_80580B20),
                                       PlaceZone(other->mControl->mPlace), &steps);
                away = fn_7F0337D4(work->mControl->mMap, zone, zone);
                if (PlaceZone(away) != PlaceZone(work->mControl->mPlace)) {
                    fn_7F38AEB8(work);
                    storm->mPlace = away;
                    return;
                }
            } else {
                fn_7F38AEB8(work);
                if (canGo == 1) {
                    if (place == work->mControl->mPlace) {
                        storm->mPlace = n;
                    } else {
                        storm->mPlace = place;
                    }
                }
                return;
            }
        } else {
            fn_7F38AEB8(work);
            if (canGo == 1) {
                if (place == work->mControl->mPlace) {
                    storm->mPlace = n;
                } else {
                    storm->mPlace = place;
                }
            }
            return;
        }
    }
    if (fn_7F38C898(work)) {
        return;
    }
    if (fn_7F38D31C(work)) {
        if (work->x186_ == 3 && (work->mActs->mTraits & 0x4000)) {
            fn_7F38AB10(work);
        } else {
            fn_7F38AB90(work);
        }
        return;
    }
    if ((work->x314_ & 0x3F) == 60 && work->mSnakeDistance < 2000) {
        storm->mFlags &= ~1;
    }
    if (work->mActs->mTraits & 8) {
        if (fn_7F38BE6C(work) == 1) {
            if (COIN() && storm->x20_ < 60) {
                storm->x20_++;
            }
        } else if (COIN() && storm->x20_ > 0) {
            storm->x20_--;
        }
        if (gSnakeStatus & 0x10000000000LL) {
            storm->x20_ = 0;
        }
    } else {
        storm->x20_ = 0;
    }
    if (storm->x20_ > 30 && work->mStormSquad->x208_ == 0) {
        n = 1;
    } else {
        n = 0;
    }
    if (storm->mFlags & 1) {
        if (n == 1) {
            work->mActs->mOrders = 0x22;
        } else {
            work->mActs->mOrders = 0xD;
        }
    } else {
        if (n == 1) {
            work->mActs->mOrders = 0x21;
        } else {
            work->mActs->mOrders = 2;
        }
    }
    if (n == 1 && work->x314_ >= 180) {
        fn_7F38D1A0(work, 120);
    }
    if (fn_7F38C734(work)) {
        return;
    }
    if (fn_7F38B298(work)) {
        return;
    }
    if (fn_7F16E37C() & 1) {
        work->mActs->mWantedYaw = work->x184_;
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->mActs->mWantedYaw = work->x194_.x18_;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    }
    if (work->mActs->xf4c_ != 0) {
        work->mActs->mOrders = 2;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
    if ((work->mStormSquad->mFlags & 0x100) && storm->mOrder > 0) {
        return;
    }
    if (storm->x3a_ > 60) {
        fn_7F16E364(4);
    }
    if ((work->mActs->mTraits & 0x10) && work->mActs->xfd8_ == 3) {
        return;
    }
    if (n != 1 && work->mActs->mOrders != 0x48) {
        fn_7F38CA50(work, 1);
    }
    if (fn_7F16E37C() & 1) {
        fn_7F033764(gSnakeControl->mMap, PlaceZone(lbl_80580B20));
        if (work->x314_ > 90 && storm->mOrder == 0 && (work->mStormSquad->mFlags & 0x200)) {
            fn_7F38AC04(work);
        }
    }
}

/* Aims to one side and to the other, two seconds each, then six seconds straight on. */
static void LookAround(WatcherWork* work) {
    s32 time = work->x314_ % 480;

    work->x334_ |= 0x800;
    if (time < 120) {
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x100;
    } else if (time < 240) {
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x100;
    }
}

/* The same as Fight against x194_ */
static void FightOther(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    fn_7F12DB14(&work->x194_, &work->mGoal);
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    fn_7F38C2DC(work);
    if (work->mActs->xf4c_ != 0) {
        work->x314_ = 0;
        return;
    }
    if (work->x194_.mSeen != 3 && storm->mWalk > work->mStormSquad->x22c_ + 1000) {
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    if (storm->mOrder == 0 && work->x314_ % 300 > 180) {
        work->mActs->mOrders = 2;
        work->mActs->mWantedYaw = work->x194_.x18_;
        if (!(work->mActs->mTraits & 0x10) || work->mActs->xfd8_ != 3) {
            fn_7F38B22C(work);
            work->mActs->mAimYaw = work->mActs->mWantedYaw;
            fn_7F38CA50(work, 2);
        }
    } else {
        work->mActs->mOrders = 0x46;
        LookAround(work);
        work->mActs->mWantedYaw = work->x194_.x18_;
    }
    if (fn_7F38C734(work)) {
        return;
    }
    work->x314_++;
}

/* and as GoToSnake */
static void GoToOther(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    work->mActs->mOrders = 0x46;
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) == 1) {
        fn_7F379D3C(work);
    }
    if (work->x186_ == 3 && !(gSnakeStatus & 0x2000)) {
        fn_7F38A9EC(work);
        return;
    }
    if (fn_7F38D3C8(work)) {
        return;
    }
    if (fn_7F38C734(work)) {
        return;
    }
    if (storm->mOrder == 0 && work->x314_ % 300 > 180) {
        work->mActs->mOrders = 2;
        work->mActs->mWantedYaw = work->x194_.x18_;
        if (!(work->mActs->mTraits & 0x10) || work->mActs->xfd8_ != 3) {
            fn_7F38B22C(work);
            work->mActs->mAimYaw = work->mActs->mWantedYaw;
            if (work->x314_ % 300 > 210) {
                fn_7F38CA50(work, 2);
            }
        }
    } else {
        work->mActs->mOrders = 0x46;
        LookAround(work);
        work->mActs->mWantedYaw = work->x194_.x18_;
    }
    work->x314_++;
}

/* Waits x20_ frames, then fights on. */
static void Wait(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x186_ >= 2) {
        fn_7F38B164(work, 0);
    }
    if (work->x314_ > storm->x20_) {
        fn_7F38A9EC(work);
        work->mActs->mOrders = 2;
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    storm->mFlags &= ~1;
    work->mActs->mOrders = 2;
    if (fn_7F38D31C(work)) {
        fn_7F38AB90(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
    if (fn_7F38C734(work)) {
        return;
    }
    if (work->x186_ == 3) {
        fn_7F38CD54(work);
    }
}

static void Wait55(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ > storm->x20_) {
        fn_7F38AEFC(work);
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    storm->mFlags &= ~1;
    work->mActs->mOrders = 0x3B;
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
    if (work->x186_ == 3) {
        fn_7F38CD54(work);
    }
}

/* Shoots at the Nikita missile. */
static void AimAtNikita(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    Vec4 way;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->x54_ = 10;
    work->x334_ |= 0x4000;
    work->mActs->mAimAt = gNikitaPlace;
    storm->mFlags &= ~1;
    work->mActs->mOrders = 0x3B;
    if (!fn_7F37ADF4(work) && work->x314_ > 90) {
        fn_7F38A9EC(work);
        return;
    }
    PSVEC4Subtract(&gNikitaPlace, &work->mControl->mPosition, &way);
    work->mActs->mWantedYaw = VecYaw(&way);
    work->x314_++;
}

/* Kicks the door open that Snake is behind (a guess). */
static void OpenDoor(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    ZoneDoor* door;
    Vec4 at;
    s32 yaw;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mActs->mTraits & 8) {
        if (work->x314_ == 0) {
            storm->mFlags &= ~1;
            if (fn_7F38B04C(&at, &yaw) != NULL) {
                work->mActs->mOrders = 0x2A;
                work->mActs->xf52_ = yaw;
            } else {
                fn_7F38A9EC(work);
                work->mActs->mOrders = 2;
                return;
            }
        }
    } else {
        if (work->x314_ == 0) {
            door = fn_7F38B04C(&at, &yaw);
            if (door != NULL) {
                ZoneDoorAsk(door, 100, 5, 0);
                work->mActs->xf52_ = yaw;
            } else {
                fn_7F38A9EC(work);
                work->mActs->mOrders = 2;
                return;
            }
        }
        storm->mFlags &= ~1;
        work->mActs->mOrders = 0x3A;
    }
    if (!(work->mStormSquad->mFlags & 0x100) || (gSnakeStatus & 0x2000) || work->mActs->xf4c_ != 0) {
        if ((work->mStormSquad->mFlags & 0x100) && !(gSnakeStatus & 0x2000) && storm->mOrder == 0 && fn_7F38B0E0(work)) {
            return;
        }
        fn_7F38A9EC(work);
        return;
    }
    if (work->x186_ == 3) {
        work->mActs->mWantedYaw = work->x184_;
    } else {
        work->mActs->mWantedYaw = work->mActs->xf52_;
    }
    work->x314_++;
}

/* Stays at his place x294_; when somebody else is there he goes to the other one, x44_. */
static void KeepPlace(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    work->mActs->mOrders = 2;
    if (fn_7F38A4B4(work)) {
        fn_7F38AD38(work, &storm->x44_);
        storm->x3e_ = kStormFight;
        storm->x3f_ = 0x47;
        return;
    }
    if (work->x186_ >= 2) {
        fn_7F38B164(work, 0);
    }
    if (storm->mWalk > work->mLookLength - 1000) {
        fn_7F38A9EC(work);
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    if (fn_7F38D31C(work)) {
        fn_7F38AB90(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
    if (!fn_7F38C734(work)) {
        fn_7F38CD54(work);
    }
}

/* Stays at x44_ until his own place is free. */
static void KeepOtherPlace(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    work->mActs->mOrders = 2;
    if (!fn_7F38A4B4(work)) {
        fn_7F38AD38(work, &work->x294_);
        storm->x3e_ = kStormFight;
        storm->x3f_ = 0x46;
        return;
    }
    if (work->x186_ >= 2) {
        fn_7F38B164(work, 0);
    }
    if (storm->mWalk > work->mLookLength - 1000) {
        fn_7F38A9EC(work);
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
    if (fn_7F38C734(work)) {
        return;
    }
}

static void Stand2B(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    if (fn_7F38C2DC(work)) {
        fn_7F38A9EC(work);
        return;
    }
    fn_7F38B164(work, 0);
    if (work->mActs->xf4c_ != 0) {
        work->x314_ = 0;
        return;
    }
    if (lbl_80571118 >= 0 && work->x314_ > 30 && storm->x2e_ > work->mStormSquad->x21d_) {
        fn_7F38ADF8(work);
        return;
    }
    if (storm->mWalk > work->mStormSquad->x22c_ + 2000 && fn_7F38D3C8(work)) {
        return;
    }
    if (work->x314_ == 0) {
        storm->x20_ = 0;
    } else if (work->mActs->mOrders != work->mActs->xfd8_) {
        if (storm->x20_ > 12) {
            storm->x20_ = 0;
        } else {
            storm->x20_++;
            work->mActs->mOrders = work->mActs->xfd8_;
        }
    } else {
        storm->x20_ = 0;
    }
    if (work->x314_ < 12) {
        work->mActs->mOrders = 2;
    } else if (work->x314_ > 30 && work->mActs->mOrders == 2) {
        if (work->x308_ == kStormFight) {
            fn_7F38A9EC(work);
        } else {
            work->x30c_ = 0x2A;
        }
        work->x314_ = 0;
        return;
    }
    fn_7F38CD54(work);
    work->mActs->mWantedYaw = work->x184_;
    if ((storm->mFlags & 0x10) && (work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft)) {
        fn_7F38AB2C(work, work->mActs->xf4e_);
        return;
    }
    if (fn_7F38C734(work)) {
        return;
    }
    work->x314_++;
}

/* Snake is below: he goes to the edge above him. */
static void GoAbove(WatcherWork* work) {
    Control* control;
    StormMember* storm = work->mStorm;
    Vec4 at, next, own;
    f32 distance;

    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    work->mActs->xf4e_ = kGoesAiming;
    work->mActs->mOrders = 0xA;
    if (work->x314_ == 0) {
        work->x318_ = 0;
    }
    control = work->mControl;
    if ((gSnakeStatus & 0x2000) && work->mSnakeDistance < 2500) {
        at = lbl_80580A90;
        work->mActs->mOrders = 0x20;
        work->x314_++;
        work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &at);
        work->mActs->xf52_ = work->mActs->mWantedYaw;
        return;
    }
    at = gSnakePosition;
    at.y += 1200.0f;
    if (at.y > 500.0f + work->mControl->mPosition.y) {
        at.y = 500.0f + work->mControl->mPosition.y;
    }
    work->mActs->mAimAt = at;
    work->x28c_ = 0;
    fn_7F38CF54(work, &at);
    work->x334_ |= 0x4000;
    own = work->mState->mAt;
    distance = VecDistance(&at, &own);
    if (!(work->mStormSquad->mFlags & 2) || !(gSnakePosition.y < work->mControl->mPosition.y - 500.0f)) {
        fn_7F38A9EC(work);
        return;
    }
    if (PlaceZone(work->mControl->mPlace) != PlaceZone(work->mSquad->mPlace)) {
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    if (work->x318_ > 0) {
        work->mActs->mOrders = 2;
    } else if (distance > 1000.0f) {
        fn_7F38A8C4(control->mMap, control->mPlace, &at, &next);
        if (VecDistance(&next, &own) < 1500.0f && work->x186_ != 3
            && fn_7F129B3C(work->mControl->mMap, &work->mControl->mPosition, &at)) {
            work->mActs->mOrders = 2;
            work->x318_ = 60;
            work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &next);
            work->x314_++;
            return;
        }
        work->mActs->xf4e_ = kGoesAiming;
        work->mActs->mOrders = 0xA;
        work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &at);
    } else if (work->x186_ != 3 && fn_7F129B3C(work->mControl->mMap, &work->mControl->mPosition, &at)) {
        work->x318_ = 60;
    } else {
        GO_ON(work, kStormFight, 0x3B);
        return;
    }
    if (work->mStormSquad->x232_ % 12 == 0 && storm->mOrder > 0) {
        GO_ON(work, kStormGo, 0x2A);
        return;
    }
    if (work->x318_ > 0) {
        work->x318_--;
    }
    work->mActs->xf52_ = work->mActs->mWantedYaw;
    work->x314_++;
}

/* Snake's zone or one next to it: he goes to the side where no other one is (a guess). */
static void ChooseWay(WatcherWork* work) {
    s32 side = 0;
    StormMember* storm = work->mStorm;
    s32 beside;                     /* the zones on both sides of him */
    s32 i;
    s32 sides;
    Vec4 at[2];

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 2;
        storm->x18_ = 0;
        if (fn_7F38BA28(work)) {
            if (fn_7F1027E8(work->mControl->mPlace, storm->x14_) <= 2) {
                beside = fn_7F38B4F4(work, at, 1500.0f);
                if (PlaceZone(beside) == PlaceZone(storm->x14_)) {
                    side = 1;
                } else if (fn_7F0F7714(beside) == fn_7F0F7714(storm->x14_)) {
                    side = 2;
                }
            }
            sides = fn_7F38B8D4(work, 2100.0f);
            if (side == 1 || side == 2) {
                if ((side == 1 && (sides & 2)) || (side == 2 && (sides & 1))) {
                    fn_7F38ECE8(work);
                    if (fn_7F38D31C(work)) {
                        work->x28c_ = 0;
                        fn_7F38AB90(work);
                        work->x314_ = 0;
                    } else {
                        fn_7F38AC58(work, 60);
                    }
                    return;
                }
            } else {
                GO_ON(work, kStormGo, 0x25);
                return;
            }
        } else {
            beside = fn_7F38B4F4(work, at, 2000.0f);
            for (i = 0; i < 2; i++) {
                s32 zone;
                s32 length;

                if (i == 0) {
                    zone = PlaceZone(beside);
                } else {
                    zone = fn_7F0F7714(beside);
                }
                length = fn_7F3795F0(work->mControl->mMap, work->mControl->mPlace, fn_7F38A9A0(zone));
                if (length > 0 && length <= 2) {
                    work->x308_ = kStormGo;
                    storm->mPlace = fn_7F38A9A0(zone);
                    work->x30c_ = 0x35;
                    work->x314_ = 0;
                    fn_7F38ECE8(work);
                    return;
                }
            }
            work->x308_ = kStormGo;
            storm->mPlace = 0xFF;
            work->x30c_ = 0x35;
            work->x314_ = 0;
            return;
        }
    }
    fn_7F38AC58(work, 60);
}

/* Goes to a wall and moves along it. */
static void GoAlongWall(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    f32 speed;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->x28c_ = 0;
        storm->x20_ = 0;
    }
    if (storm->x20_ > 0) {
        if (storm->x18_ & 2) {
            work->mActs->mWantedYaw = 0;
        } else if (storm->x18_ & 4) {
            work->mActs->mWantedYaw = 0x400;
        } else if (storm->x18_ & 8) {
            work->mActs->mWantedYaw = 0x800;
        } else if (storm->x18_ & 0x10) {
            work->mActs->mWantedYaw = 0xC01;
        }
    }
    switch (storm->x20_) {
    case 0:
        work->mActs->mOrders = 0xA;
        if (fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 200) < 0) {
            storm->x20_++;
        }
        work->mActs->mWantedYaw = work->mGoal.x10_;
        break;
    case 1:
        work->mActs->mOrders = 0xA;
        if (work->mControl->mWallCount != 0) {
            storm->x20_++;
        }
        break;
    case 2:
        work->mActs->mOrders = 0x1F;
        work->mActs->mWantedYaw += 0x800;
        if (120 - work->x314_ < 6) {
            speed = 50.0f;
        } else {
            speed = -25.0f;
        }
        work->mControl->mStep.x = speed * fn_7F174330(work->mActs->mWantedYaw);
        work->mControl->mStep.z = speed * fn_7F17438C(work->mActs->mWantedYaw);
        break;
    }
    storm->mFlags &= ~1;
    if (!(storm->x18_ & 0x1E) || work->x314_ > 120) {
        FIND_GOAL(work);
        fn_7F38A9EC(work);
        return;
    }
    work->x314_++;
}

static void Stand26(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    fn_7F38ECE8(work);
    storm->mFlags &= ~1;
    FIND_GOAL(work);
    if (work->x314_ == 0) {
        fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_);
        fn_7F38AB90(work);
        return;
    }
    work->mActs->xf4c_ = 0;
    if (work->x314_ > 60 && work->x314_ % 12 == 0 && !fn_7F38BC34(work, 0, 0x40)) {
        work->mActs->xf4c_ = 1;
    }
    if (work->mActs->xf4c_ != 0) {
        GO_ON(work, kStormGo, 0x2A);
        return;
    }
    work->mActs->mOrders = 2;
    if (fn_7F38ADF0(work)) {
        return;
    }
    work->mActs->mControl->mTurn.y = work->x184_;
    work->x314_++;
}

/* Loads his gun if it is empty, then looks out. */
static void LoadAndLook(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    fn_7F38BC34(work, 0, 0x40);
    fn_7F38ECE8(work);
    storm->mFlags |= 1;
    FIND_GOAL(work);
    if (work->x314_ == 0) {
        storm->x20_ = 0;
        fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_);
    }
    if (work->mActs->xf4c_ != 0) {
        storm->x20_ = 1;
    }
    if (work->x314_ < 12) {
        work->mActs->mOrders = 2;
    } else if (work->x314_ < 13) {
        if (work->x28c_ > work->mShots) {
            work->mActs->mOrders = 7;
            work->x28c_ = 0;
        } else {
            work->mActs->mOrders = 0x12;
            storm->x20_ = 1;
        }
        if (storm->x3a_ != 0) {
            fn_7F38AC58(work, 60);
        }
    } else if (storm->x20_ != 0) {
        if (work->x314_ > 120) {
            fn_7F38AC58(work, 60);
            return;
        }
        work->mActs->mOrders = 0x12;
    }
    if (fn_7F38ADF0(work)) {
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* Has act 5, and the others wait for him. */
static void Act2F(WatcherWork* work) {
    work->mStorm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ > 30 && work->mStormSquad->x21e_ == 0) {
        work->mActs->xf4c_ = 1;
    }
    if (work->x314_ == 0) {
        work->mStormSquad->x225_ = 240;
        work->mActs->mOrders = 5;
    }
    if (work->mActs->xf4c_ != 0) {
        fn_7F38A9EC(work);
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* Throws his magazine away (a guess). */
static void Act39(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x23;
    }
    if (work->x314_ > 60 || work->mActs->xf4c_ != 0) {
        work->mActs->mFace->mHasMagazine = 0;
        fn_7F38ADF8(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Act3F(WatcherWork* work) {
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x29;
    }
    if (work->mActs->xf4c_ != 0) {
        fn_7F38A9EC(work);
        return;
    }
    work->x314_++;
}

static void GoSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x13:
        fn_7F38D8A0(work);
        break;
    case 0x14:
        fn_7F38DE90(work);
        break;
    case 0x25:
        fn_7F38E924(work);
        break;
    case 0x3D:
        fn_7F38ED10(work);
        break;
    case 0x2A:
        if ((fn_7F16E37C() & 1) && work->x186_ == 3) {
            GoToSnake(work);
        } else if ((fn_7F16E37C() & 2) && work->x194_.mSeen == 3) {
            GoToOther(work);
        } else {
            GoToSnake(work);
        }
        break;
    case 0x2B:
        Stand2B(work);
        break;
    case 0x2D:
        fn_7F38FDE0(work);
        break;
    case 0x2F:
        Act2F(work);
        break;
    case 0x31:
        fn_7F38FC30(work);
        break;
    case 0x33:
        fn_7F38E310(work);
        break;
    case 0x34:
        fn_7F38E5AC(work);
        break;
    case 0x35:
        fn_7F38EED0(work);
        break;
    case 0x37:
        fn_7F38F374(work);
        break;
    case 0x38:
        fn_7F38F488(work);
        break;
    case 0x3C:
        GoAbove(work);
        break;
    case 0x45:
        fn_7F38EED0(work);
        if (!fn_7F38C508(work)) {
            fn_7F38AABC(work);
        }
        break;
    }
}

static void FightSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x19:
        if ((fn_7F16E37C() & 1) && work->x186_ == 3) {
            Fight(work);
        } else if ((fn_7F16E37C() & 2) && work->x194_.mSeen == 3) {
            FightOther(work);
        } else {
            Fight(work);
        }
        break;
    case 0x1A:
        fn_7F38F728(work);
        break;
    case 0x26:
        Stand26(work);
        break;
    case 0x2E:
        LoadAndLook(work);
        break;
    case 0x28:
        fn_7F38FA40(work);
        break;
    case 0x2B:
        Stand2B(work);
        break;
    case 0x30:
        ChooseWay(work);
        break;
    case 0x36:
        GoAlongWall(work);
        break;
    case 0x39:
        Act39(work);
        break;
    case 0x3A:
        Wait(work);
        break;
    case 0x55:
        Wait55(work);
        break;
    case 0x57:
        AimAtNikita(work);
        break;
    case 0x3B:
        fn_7F38F8A8(work);
        break;
    case 0x40:
        Throw(work);
        break;
    case 0x3F:
        Act3F(work);
        break;
    case 0x42:
        LeanOut(work);
        break;
    case 0x46:
        KeepPlace(work);
        break;
    case 0x47:
        KeepOtherPlace(work);
        break;
    case 0x4A:
        OpenDoor(work);
        break;
    case 0x59:
        ThrowAtSnake(work);
        break;
    }
}

/* Has act 0x13. When Snake lies there or the like, and others are near, he goes for him. */
static void ActE(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x13;
    }
    if (work->mActs->xf4c_ != 0) {
        if ((gSnakeStatus & 0x800000000LL) && !(work->mActs->mTraits & 8) && work->mStormSquad->x21e_ > 1
            && (storm->mOrder == 0 || ((storm->x30_ & 0x2000) && storm->mOrder == 1))) {
            fn_7F38AE30(work);
        } else {
            fn_7F38A9EC(work);
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void ActF(WatcherWork* work) {
    Vec4 way;

    work->mStorm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x13;
    }
    if (work->mActs->xf4c_ != 0) {
        if (lbl_80571118 >= 0) {
            fn_7F38AEB8(work);
        } else {
            fn_7F38A9EC(work);
        }
        work->x314_ = 0;
        return;
    }
    PSVEC4Subtract(&work->mStormSquad->x20_, &work->mControl->mPosition, &way);
    work->mActs->mWantedYaw = VecYaw(&way);
    work->x314_++;
}

/* Sees something and goes to a zone away from Snake. */
static void Act54(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    work->mStormSquad->x23c_ = 240;
    storm->x54_ = 240;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x13;
    }
    if (work->mActs->xf4c_ != 0) {
        storm->mPlace = fn_7F38C304(lbl_80580B20, 10, work);
        work->x308_ = kStormGo;
        work->x30c_ = 0x35;
        storm->mFlags |= 0x800;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void Act5B(WatcherWork* work) {
    work->mActs->mOrders = 0x4B;
    if (work->mActs->xf4c_ != 0) {
        fn_7F38A9EC(work);
        work->mActs->mOrders = 2;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Act56(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mStormSquad->x23c_ = 180;
        work->mActs->mOrders = 0x14;
    }
    if (work->mActs->xf4c_ != 0) {
        switch (storm->x3f_) {
        case 1:
            fn_7F38AC7C(work, 60);
            break;
        case 2:
            fn_7F38ACA0(work);
            break;
        default:
            fn_7F38AC7C(work, 30);
            break;
        }
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Act43(WatcherWork* work) {
    work->mStorm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x39;
        if (work->mSquad->mTeams[work->x130_]->mGroups[work->x132_]->mCount > 0) {
            fn_7F16D01C(0x160, work);
        }
    }
    if (work->mActs->xf4c_ != 0) {
        fn_7F38A9EC(work);
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void ActSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0xE:
        ActE(work);
        break;
    case 0x43:
        Act43(work);
        break;
    case 0xF:
        ActF(work);
        break;
    case 0x54:
        Act54(work);
        break;
    case 0x56:
        Act56(work);
        break;
    case 0x5B:
        Act5B(work);
        break;
    default:
        ActE(work);
        break;
    }
}

/* Shoots at where Snake is thought to be, the worse the farther he is. */
static void ShootThere(WatcherWork* work) {
    s32 range;
    StormMember* storm = work->mStorm;
    s32 yaw;
    s32 half;
    f32 spread;
    Vec4 at;
    Vec4 way;

    if ((work->x314_ % 60 == 0 || work->mStormSquad->x228_ == 0)
        && fn_7F38A3A4(work->mControl->mPlace, work->mSquad->mPlace)) {
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        work->mActs->mOrders = 2;
        fn_7F38D1A0(work, 180);
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    if (work->x314_ % 60 == 0) {
        if (gSnakeStatus & 0x20) {
            at = work->mState->mAt;
            at.y += 50.0f;
            if (!fn_7F10B744(work->mControl->mMap, &at, &lbl_80580A90, 5, 0x44, 0x44)) {
                storm->mFlags &= ~0x100;
                storm->mFlags &= ~1;
                fn_7F38D1A0(work, 180);
            } else {
                storm->mFlags &= ~0x100;
                storm->mFlags &= ~1;
            }
        } else if (gSnakeStatus & 0x4010) {
            storm->mFlags &= ~0x100;
            at = work->mState->mAt;
            at.y += 750.0f;
            if (!fn_7F10B744(work->mControl->mMap, &at, &lbl_80580A90, 5, 0x44, 0x44)) {
                storm->mFlags |= 1;
            } else {
                storm->mFlags &= ~1;
            }
        } else {
            storm->mFlags &= ~0x100;
            if (lbl_80571118 >= 1 && !(work->mActs->mTraits & 0x10)) {
                if (COIN()) {
                    storm->mFlags |= 1;
                } else {
                    storm->mFlags &= ~1;
                }
            } else {
                storm->mFlags &= ~1;
            }
        }
    }
    if (work->mActs->mTraits & 0x10) {
        storm->mFlags &= ~0x100;
        storm->mFlags &= ~1;
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mActs->mTraits & 0x10) {
        work->mActs->mOrders = 2;
    } else if (work->mActs->mTraits & 0x4000) {
        if (storm->mFlags & 0x101) {
            work->mActs->mOrders = 0xD;
        } else {
            work->mActs->mOrders = 2;
        }
    } else if (storm->mFlags & 0x100) {
        work->mActs->mOrders = 0x3B;
    } else if (storm->mFlags & 1) {
        work->mActs->mOrders = 0xD;
    } else {
        work->mActs->mOrders = 2;
    }
    if (storm->mOrder > 0 && fn_7F38A490(work)) {
        fn_7F38AFE0(work);
        return;
    }
    if ((work->mStormSquad->mFlags & 2) && gSnakePosition.y < work->mControl->mPosition.y - 500.0f
        && work->mStormSquad->x232_ % 18 == 0 && storm->mOrder == 0) {
        GO_ON(work, kStormGo, 0x3C);
        return;
    }
    fn_7F38C2DC(work);
    if (work->x314_ == 0 || work->mStormSquad->x228_ < 12) {
        if (storm->mFlags & 0x400) {
            storm->mAt = gSnakePosition;
            storm->mAt.y = gSnakeControl->mGround;
        } else if (fn_7F38A68C(work, lbl_80580B20, &storm->mAt)) {
            fn_7F38A7C4(work, &storm->mAt);
        }
        if (gSnakeStatus & 0x4030) {
            storm->mAt.y += 500.0f;
        } else {
            storm->mAt.y += 1500.0f;
        }
    }
    if ((storm->x3a_ != 0 && !(storm->mFlags & 0x100)) || (gSnakeStatus & 0x80)) {
        storm->mAt = lbl_80580A90;
    }
    at = storm->mAt;
    work->mActs->mAimAt = at;
    PSVEC4Subtract(&storm->mAt, &work->mControl->mPosition, &way);
    yaw = VecYaw(&way);
    spread = 1000.0f;
    spread *= VecDistance(&at, &work->mControl->mPosition) / 10000.0f;
    range = spread;
    half = range / 2;
    at.x += rand() % range - half;
    at.y += rand() % range - half;
    at.z += rand() % range - half;
    if (storm->mOrder <= 1) {
        if (!(storm->mFlags & 8) && work->x186_ != 3
            && (!(work->mStormSquad->mFlags & 0x80) || fn_7F1027E8(work->mControl->mPlace, work->mStormSquad->mBoxPlace) > 1)
            && fn_7F38D3C8(work)) {
            if (gState->x4ec_ != 0x400) {
                fn_7F37AFA8(work, 0x138, 300);
            }
            return;
        }
        if ((!(work->mStormSquad->mFlags & 0x80) || fn_7F1027E8(work->mControl->mPlace, work->mStormSquad->mBoxPlace) > 1)
            && storm->x3a_ > 60) {
            fn_7F38A9EC(work);
        }
    } else if (!(storm->mFlags & 8)
               && ((work->mStormSquad->x21e_ <= work->mStormSquad->x21c_ && storm->mOrder <= work->mStormSquad->x21c_)
                   || storm->mWalk > work->mStormSquad->x22c_ + 2000)
               && fn_7F38D3C8(work)) {
        if (work->x314_ > 60) {
            fn_7F37AFA8(work, 0x138, 300);
        }
        return;
    }
    work->mActs->mWantedYaw = yaw;
    work->x334_ |= 0x4000;
    if (work->mStormSquad->x228_ >= 480 && work->x314_ > 120 && storm->mOrder == 0 && work->x28c_ >= work->mShots
        && (!(work->mActs->mTraits & 0x10) || work->mActs->xfd8_ == 2)) {
        work->x28c_ = 0;
        fn_7F38AC04(work);
        return;
    }
    if (work->x28c_ >= work->mShots && (!(work->mActs->mTraits & 0x10) || work->mActs->xfd8_ == 2)) {
        if (work->mActs->mTraits & 0x10) {
            fn_7F38AC04(work);
        } else {
            fn_7F38AB90(work);
        }
        return;
    }
    if (work->mActs->xf4c_ != 0) {
        work->mActs->mOrders = 2;
        work->x314_ = 0;
        return;
    }
    if (work->x314_ > work->mStormSquad->x21a_) {
        if (work->mActs->mTraits & 0x10) {
            if (work->mActs->xfd8_ != 3) {
                fn_7F38CA50(work, 3);
            }
        } else if (storm->mFlags & 0x100) {
            fn_7F38CD54(work);
        } else {
            fn_7F38CF54(work, &at);
        }
    }
    if (fn_7F38C734(work)) {
        return;
    }
    work->x314_++;
}

static void ThrowSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x41:
        ShootThere(work);
        break;
    }
}

/* Goes on until a door opens. */
static void Back44(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    fn_7F38B164(work, 0);
    work->mActs->mOrders = 0xA;
    storm->mFlags &= ~1;
    if (work->x314_ == 0) {
        storm->x20_ = 0;
    }
    if (work->x314_ % 30 == 0) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    }
    FIND_GOAL(work);
    if (storm->x3a_ > 12 && fn_7F1027E8(lbl_80580B20, work->mControl->mPlace) <= 2) {
        fn_7F38ACC8(work, 60, kStormGo, 0x37);
        return;
    }
    if (!fn_7F38A490(work) || fn_7F379C54(work)) {
        work->mStormSquad->mFlags &= ~0x40;
        fn_7F38AABC(work);
        return;
    }
    fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_);
    fn_7F379E04(work);
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Back2A(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mOrders = 2;
    if (!fn_7F38A490(work)) {
        fn_7F38AABC(work);
        return;
    }
    if (storm->x3a_ > 12) {
        fn_7F38CA50(work, 1);
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Back3A(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (work->x186_ >= 2) {
        fn_7F38B164(work, 0);
    }
    if (!fn_7F38A490(work)) {
        fn_7F38AABC(work);
        return;
    }
    if (work->x314_ > storm->x20_) {
        fn_7F38AD10(work);
        fn_7F379A28(work, &storm->mAt);
        storm->x3e_ = -1;
        storm->x3f_ = -1;
        return;
    }
    storm->mFlags &= ~1;
    work->mActs->mOrders = 2;
    fn_7F38CA50(work, 7);
    work->x28c_ = 0;
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void BackSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x44:
        Back44(work);
        break;
    case 0x2A:
        Back2A(work);
        break;
    case 0x3A:
        Back3A(work);
        break;
    }
}

static void GoHidden3E(WatcherWork* work) {
    GO_ON(work, kStormHidden, 0x3E);
}

static void GoHidden19(WatcherWork* work);

static void Hidden4C(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mOrders = 0xA;
    if (work->x314_ == 0) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    }
    if (fn_7F1328C4(work->mState->x14_)->mFlags & 1) {
        fn_7F38A8C4(work->mControl->mMap, PlaceZone(work->mControl->mPlace), &gSnakePosition, &storm->mAt);
        fn_7F379A28(work, &storm->mAt);
        GO_ON(work, kStormHidden, 0x38);
        return;
    }
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0
        || (fn_7F1328C4(work->mState->x14_)->mFlags & 1)) {
        GO_ON(work, kStormHidden, 0x38);
        return;
    }
    if (work->x314_ % 18 == 0) {
        fn_7F379E04(work);
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Hidden38(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mOrders = 0xA;
    if (work->x314_ == 0) {
        fn_7F38A8C4(work->mControl->mMap, PlaceZone(work->mControl->mPlace), &gSnakePosition, &storm->mAt);
        fn_7F379A28(work, &storm->mAt);
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mState->mAt, work->mControl->x40_ + 100) < 0) {
        work->mActs->mSlow = 0.0f;
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        work->x308_ = kStormHidden;
        if (work->mActs->mTraits & 0x10000000) {
            work->x30c_ = 0x19;
        } else if ((work->mActs->mTraits & 8) || (work->mActs->mTraits & 0x10)) {
            work->x30c_ = 0x3E;
        } else {
            work->x30c_ = 0x19;
        }
        work->x314_ = 0;
        return;
    }
    fn_7F379E04(work);
    if (work->mActs->xf4e_ == kGoesFast) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

/* Has act 0xF, and decides then what to do about Snake. */
static void Hidden3E(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (work->x314_ == 10) {
        Vec4 at = work->mState->mAt;

        at.y += 50.0f;
        if (fn_7F10B744(work->mControl->mMap, &at, &lbl_80580A90, 5, 0x44, 0x44)) {
            work->mStormSquad->mFlags &= ~1;
            work->mActs->mOrders = 2;
            fn_7F38AABC(work);
            return;
        }
    }
    if (work->x314_ == 10 && (work->mActs->mTraits & 8)) {
        work->mActs->mOrders = 0xF;
    } else if (work->x314_ == 20) {
        work->mActs->mOrders = 0xF;
    }
    if (work->mActs->xf4c_ != 0 || !(fn_7F1328C4(lbl_80580B20)->mFlags & 8)) {
        if (fn_7F1328C4(lbl_80580B20)->mFlags & 8) {
            if (storm->mOrder == 0) {
                if (fn_7F3795F0(work->mControl->mMap, work->mControl->mPlace, lbl_80580B20) <= 1) {
                    if (work->mActs->mTraits & 0x10000000) {
                        GoHidden19(work);
                        work->x28c_ = 0;
                        work->x314_ = 0;
                    } else if ((work->mActs->mTraits & 8) || (work->mActs->mTraits & 0x10)) {
                        GoHidden3E(work);
                    } else {
                        GoHidden19(work);
                        work->x28c_ = 0;
                        work->x314_ = 0;
                    }
                } else {
                    fn_7F38DE18(work);
                }
            } else {
                fn_7F38DDFC(work);
            }
        } else {
            work->mActs->mOrders = 2;
            fn_7F38AABC(work);
        }
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void GoHidden19(WatcherWork* work) {
    GO_ON(work, kStormHidden, 0x19);
}

/* Shoots at him until the magazine is empty. */
static void Hidden19(WatcherWork* work) {
    work->mStorm->mFlags |= 1;
    if (work->x314_ == 10) {
        Vec4 at = work->mState->mAt;

        at.y += 50.0f;
        if (fn_7F10B744(work->mControl->mMap, &at, &lbl_80580A90, 5, 0x44, 0x44)) {
            work->mStormSquad->mFlags &= ~1;
            work->mActs->mOrders = 2;
            fn_7F38AABC(work);
            return;
        }
    }
    work->mActs->mOrders = 0x3B;
    if (work->x28c_ >= work->mShots) {
        work->x28c_ = 0;
        work->x30c_ = 0x28;
        work->x314_ = 0;
        return;
    }
    fn_7F37AAC0(work, &gSnakePosition, 0);
    if (!(fn_7F1328C4(lbl_80580B20)->mFlags & 8)) {
        work->mActs->mOrders = 2;
        fn_7F38AABC(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* The others stand back, in a zone next to theirs if they are too near. */
static void Hidden4(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    s32 zones[6];
    s32 count;

    work->mActs->mOrders = 2;
    work->mActs->mWantedYaw = work->x184_;
    if (storm->mOrder > 0 && fn_7F3795F0(work->mControl->mMap, work->mControl->mPlace, lbl_80580B20) <= 1) {
        work->x308_ = kStormGo;
        count = ZoneNeighborsOf(work->mControl->mMap, PlaceZone(work->mControl->mPlace), zones);
        storm->mPlace = PlaceOnMapOf(PlaceZone(zones[((u32)Random() >> 8) % count]), work->mControl->mPlace);
        work->x30c_ = 0x35;
        work->x314_ = 0;
        return;
    }
    if (storm->x24_ >= 3000) {
        GO_ON(work, kStormGo, 0x13);
        return;
    }
    work->x314_++;
}

/* Loads his gun. */
static void Hidden28(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags |= 1;
    work->mActs->mOrders = 7;
    if (work->mActs->xf4c_ != 0) {
        if (fn_7F1328C4(lbl_80580B20)->mFlags & 8) {
            if (storm->mOrder == 0) {
                if (fn_7F3795F0(work->mControl->mMap, work->mControl->mPlace, lbl_80580B20) <= 1) {
                    work->x30c_ = 0x3E;
                    work->mActs->mOrders = 0xF;
                    work->x314_ = 0;
                } else {
                    fn_7F38DE18(work);
                }
            } else {
                fn_7F38DDFC(work);
            }
        } else {
            work->mActs->mOrders = 2;
            fn_7F38AABC(work);
        }
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void HiddenSteps(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->x324_ &= ~0x40;
    switch (work->x30c_) {
    case 4:
        Hidden4(work);
        if (storm->mOrder == 0 && (fn_7F1328C4(lbl_80580B20)->mFlags & 8)) {
            fn_7F38DE18(work);
        }
        if (!(work->mStormSquad->mFlags & 1)) {
            fn_7F38AABC(work);
        }
        break;
    case 0x4C:
        Hidden4C(work);
        if (!(work->mStormSquad->mFlags & 1)) {
            fn_7F38AABC(work);
        }
        break;
    case 0x38:
        Hidden38(work);
        if (!(work->mStormSquad->mFlags & 1)) {
            fn_7F38AABC(work);
        }
        break;
    case 0x3E:
        Hidden3E(work);
        break;
    case 0x19:
        Hidden19(work);
        break;
    case 0x28:
        Hidden28(work);
        break;
    }
}

/* His goal is his post. */
static void FindPost(WatcherWork* work) {
    PlaceControl control __attribute__((aligned(16)));

    work->mGoal.mAt = work->mStormSquad->mBoxEnds[work->mNumber];
    control.mControl.mPosition = work->mStormSquad->mBoxEnds[work->mNumber];
    fn_7F023EA8(&control.mControl);
    work->mGoal.mPlace = control.mControl.mPlace;
    work->mGoal.mMap = control.mControl.mMapBit;
}

static void GoToPost(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    fn_7F38AD38(work, &work->mStormSquad->mBoxEnds[work->mNumber]);
    work->x308_ = kStormPost;
    storm->x3e_ = kStormThrow;
    storm->x3f_ = 0x41;
}

/* The first two go to their posts while Snake is in the box, and leave them after that. */
static void CheckPost(WatcherWork* work) {
    if (work->mNumber <= 1) {
        if ((work->mStormSquad->mFlags & 0x80) && work->x308_ == kStormFight && work->x30c_ == 0x19 && work->x186_ == 3
            && work->mControl->mMapBit == lbl_80580AA8
            && VecDistance(&work->mGoal.mAt, &work->mStormSquad->mBoxEnds[work->mNumber]) > 1000.0f) {
            GoToPost(work);
        }
        if (!(work->mStormSquad->mFlags & 0x80) && work->x308_ == kStormPost) {
            fn_7F38AABC(work);
        }
    }
}

static void Post48(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (work->x314_ == 0) {
        if (COIN()) {
            storm->mFlags |= 1;
        } else {
            storm->mFlags &= ~1;
        }
    } else if (work->x314_ % 120 == 0 && COIN()) {
        if (storm->mFlags & 1) {
            storm->mFlags &= ~1;
        } else {
            storm->mFlags |= 1;
        }
    }
    if (storm->mFlags & 1) {
        work->mActs->mOrders = 0xD;
    } else {
        work->mActs->mOrders = 2;
    }
    if (VecDistance(&work->mState->mAt, &work->mStormSquad->mBoxEnds[work->mNumber]) > 1000.0f) {
        GoToPost(work);
        return;
    }
    if (!(work->mStormSquad->mFlags & 0x80)) {
        fn_7F38A9EC(work);
        return;
    }
    if (work->x28c_ >= work->mShots) {
        work->x28c_ = 0;
        storm->mFlags |= 1;
        work->mActs->mOrders = 0xD;
        work->x30c_ = 0x49;
        return;
    }
    fn_7F38CE14(work);
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void Post49(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mOrders = 7;
    if (work->mActs->xf4c_ != 0) {
        if (work->x186_ != 3) {
            storm->mFlags |= 1;
        } else {
            storm->mFlags &= ~1;
        }
        GO_ON(work, kStormPost, 0x48);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void PostSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x37:
        if (work->x314_ % 60 == 0) {
            FindPost(work);
        }
        fn_7F38F374(work);
        break;
    case 0x38:
        if (work->x314_ % 60 == 0) {
            FindPost(work);
        }
        fn_7F38F488(work);
        break;
    case 0x48:
        Post48(work);
        break;
    case 0x49:
        Post49(work);
        break;
    }
}

/* Runs to one who sleeps or the like, */
static void Wake37(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->mActs->mOrders = 0xA;
    storm->mFlags &= ~1;
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if (work->x314_ == 0) {
            work->mActs->mOrders = 2;
        }
        work->x30c_ = 0x38;
        work->x314_ = 0;
        return;
    }
    work->mActs->xf4e_ = kGoesRunning;
    work->x314_++;
}

/* up to him, */
static void Wake38(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mOrders = 0xA;
    work->mActs->mWantedYaw = work->mGoal.x10_;
    if (fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 250) < 0) {
        work->mActs->mOrders = 2;
        work->x30c_ = 0x4B;
        work->x314_ = 0;
        return;
    }
    work->mActs->xf4e_ = kGoesRunning;
    work->mActs->xf52_ = work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* and kicks him. */
static void Wake4B(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->mFlags &= ~1;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x28;
        work->mActs->mBlowTarget = &work->x1c4_->mActs->mTarget;
        storm->x20_ = 0;
    }
    if (work->mActs->xf4c_ == 1) {
        if (fn_7F16E37C() & 1) {
            fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        } else if (fn_7F16E37C() & 2) {
            fn_7F12DB14(&work->x194_, &work->mGoal);
        }
        GO_ON(work, kStormGo, 0x2A);
        return;
    }
    work->x314_++;
}

static void WakeSteps(WatcherWork* work) {
    if (work->x1c4_ != NULL && !fn_7F379AB8(work->x1c4_)) {
        if (fn_7F16E37C() & 1) {
            fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        } else if (fn_7F16E37C() & 2) {
            fn_7F12DB14(&work->x194_, &work->mGoal);
        }
        GO_ON(work, kStormGo, 0x2A);
        return;
    }
    switch (work->x30c_) {
    case 0x37:
        Wake37(work);
        break;
    case 0x38:
        Wake38(work);
        break;
    case 0x4B:
        Wake4B(work);
        break;
    }
}

/* 1: he doesn't see Snake any more, or an arm of his is hurt */
static s32 EndsHold(WatcherWork* work) {
    s32 hasShield;

    if (work->x186_ != 3 || (hasShield = work->mActs->mTraits & 0x10) != 0) {
        return 1;
    }
    if (work->mActs->xf0e_ & 1) {
        return 1;
    }
    if ((work->mActs->xf0e_ & 2) && (work->x28c_ >= work->mShots || hasShield)) {
        return 1;
    }
    return 0;
}

static void Hold19(WatcherWork* work) {
    work->mActs->mOrders = 0x49;
    work->mActs->mWantedYaw = work->x184_;
    fn_7F38B1F4(work);
    if (work->x314_ > 3000 || EndsHold(work)) {
        fn_7F38AAD8(work);
        return;
    }
    if (work->x28c_ >= work->mShots) {
        work->mActs->mOrders = 6;
        work->x28c_ = 0;
        work->x308_ = kStormHold;
        work->x30c_ = 0x28;
        work->x314_ = 0;
        return;
    }
    if (work->x186_ == 3) {
        fn_7F38CD54(work);
    }
    work->x314_++;
}

static void Hold5A(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x4A;
    }
    if (work->mActs->xf4c_ != 0) {
        fn_7F38A9EC(work);
        return;
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    work->x314_++;
}

/* Loads his gun. */
static void Hold28(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    storm->mFlags &= ~1;
    work->mActs->mOrders = 6;
    if (work->mActs->xf4c_ != 0) {
        fn_7F38AAF4(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

static void HoldSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0x19:
        Hold19(work);
        break;
    case 0x5A:
        Hold5A(work);
        break;
    case 0x28:
        Hold28(work);
        break;
    }
}

void fn_7F3959B8(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->x324_ &= ~0x40;
    if (work->mActs->mTraits & 0x20) {
        if (work->x39c_[0xF] <= 1) {
            fn_7F37A194(work);
        }
    } else {
        fn_7F37A194(work);
    }
    fn_7F38A31C(work);
    if (work->x186_ == 3 || !(gSnakeStatus & 0x200000000000LL)) {
        s32 flags = 1;

        if (PlaceZone(storm->x1c_) != 0xFF) {
            flags = fn_7F1328C4(storm->x1c_)->mFlags;
        }
        if ((work->x32c_ & 0x10000000) || !(gSnakeStatus & 0x4000000000000000LL)) {
            if ((storm->mFlags & 8) || (storm->mFlags & 0x10) || (storm->mFlags & 0x200)
                || (storm->x1c_ == work->mSquad->mPlace && !(flags & 1)) || (work->mStormSquad->mFlags & 0x303)) {
                if (work->mAlarm < 0x100) {
                    work->mAlarm += 0x10;
                }
                storm->x1c_ = work->mSquad->mPlace;
            }
        }
    }
    storm->mFlags &= ~0x2000;
    CheckPost(work);
    fn_7F38C62C(work);
    fn_7F38C674(work);
    fn_7F38C6D8(work);
    switch (work->x308_) {
    case kStormGo:
        GoSteps(work);
        break;
    case kStormFight:
        FightSteps(work);
        break;
    case kStormAct:
        ActSteps(work);
        break;
    case kStormThrow:
        ThrowSteps(work);
        break;
    case kStormBack:
        BackSteps(work);
        break;
    case kStormHidden:
        HiddenSteps(work);
        break;
    case kStormPost:
        PostSteps(work);
        break;
    case kStormWake:
        WakeSteps(work);
        break;
    case kStormHold:
        HoldSteps(work);
        break;
    }
    if (work->x186_ == 3) {
        work->mAlarm = 0x400;
        storm->x1c_ = work->mSquad->mPlace;
    }
    fn_7F38BF1C(work);
    if (storm->x54_ > 0) {
        storm->x54_--;
    }
}
