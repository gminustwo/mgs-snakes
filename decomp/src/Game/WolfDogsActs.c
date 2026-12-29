#include "Game/WolfDogs.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Meryl.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TankCamera.h"

/* What the wolf dogs do, a function for each act. An act goes through steps (mSteps); fn_7F44112C and its like play a motion and take the
 * next step when it ends. Lengths are in millimeters; the places are those of the cave. */

/* A place (a Vec4 or a MapZone) in whole numbers. */
#define SET_SHORTS(to, from) \
    ((to).x = (s32)(from)->x, (to).y = (s32)(from)->y, (to).z = (s32)(from)->z)

#define SNAKE_X (gState->mPlace[0])
#define SNAKE_Z (gState->mPlace[2])

/* the middle of the cave (a guess) */
#define SNAKE_IN_MIDDLE() (SNAKE_X > -3500 && SNAKE_X < 7000 && SNAKE_Z > 2000 && SNAKE_Z < 7500)

/* how high one part of Snake's body is above another: small when he lies (a guess) */
#define SNAKE_HEIGHT() \
    (SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].y - SnakeActorPtr->mObject->mParts[15].mMatrix.mRow[3].y)

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

#define IABS(x) ((x) < 0 ? -(x) : (x))

#define kTargetBits 0x2004001
#define kTargetStill (kTargetOff | 0x20)

static Vec4 sBreathAt1 = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sBreathFlags1 = 9;

/* 0 goes to its place at the back wall and waits, 1 goes along. */
void fn_7F442808(WolfDogs* self, s32 i) {
    Body* body = &self->mBodies[i];
    Control* control = &self->mControls[i].mControl;
    u32 map = control->mMap;
    Vec4 goal;                      /* its w is never set */
    Angles turn, from, to;
    MapZone* zone;
    s32 place, goalPlace, length;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        fn_7F43F738(self, 28, i);
    case 1:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        goal.x = i * 300 - 10600;
        goal.y = 0.0f;
        goal.z = -400.0f;
        goalPlace = fn_7F1025F8(map, &goal, -1);
        place = fn_7F1029CC(self->mPlaces[i], goalPlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        length = fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        switch (i) {
        case 0:
            if (length < 1000 && self->mPlaces[i] == goalPlace) {
                if (self->mApart[0] < 2000) {
                    if (self->mFrames[i] % 64 == 0) {
                        fn_7F43D6D0(self, i, &control->mPosition, 0x7C9, 0);
                    }
                    fn_7F44112C(self, 2, 5, i);
                } else {
                    self->mSteps[i] = 5;
                }
            } else {
                if (self->mFrames[i] % 16 == 0) {
                    fn_7F43D6D0(self, i, &control->mPosition, 0x7CB, 0);
                }
                fn_7F44112C(self, 0, 1, i);
            }
            break;
        case 1:
            if (length < 1000 && self->mPlaces[i] == goalPlace) {
                self->mSteps[i] = 5;
                fn_7F43D6D0(self, i, &control->mPosition, 0x7B1, 0);
            } else {
                if (self->mFrames[i] % 16 == 0) {
                    fn_7F43D6D0(self, i, &control->mPosition, 0x7CB, 0);
                }
                fn_7F44112C(self, 0, 1, i);
            }
            break;
        }
        break;
    case 5:
        if (self->x31cc_ >= 0) {
            self->mSteps[i] = 14;
            break;
        }
        to.x = -7500;
        to.y = 0;
        to.z = 5600;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        fn_7F44112C(self, 25, 14, i);
        if (RandomUnsigned(16) == 0) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sBreathAt1, &sBreathFlags1);
        }
        break;
    case 14:
        self->mSteps[i] = 37;
        to.x = -7500;
        to.y = 0;
        to.z = 5600;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B8, 0);
    case 37:
        control->x38_[0] = 250.0f;
        fn_7F44112C(self, 5, 17, i);
        break;
    case 17:
        control->x38_[0] = 500.0f;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B6, 0);
        if (self->mIsAngry != 1) {
            self->mActs[i] = 3;
        } else {
            self->mActs[i] = 6;
        }
        self->mSteps[i] = 0;
        self->mIsTame[i] = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}

static Vec4 sBreathAt2 = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sBreathFlags2 = 9;

/* The same at another place. */
void fn_7F442D00(WolfDogs* self, s32 i) {
    Control* control;
    Body* body;
    Angles turn, from, to;
    s32 length;

    body = &self->mBodies[i];
    control = &self->mControls[i].mControl;
    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        fn_7F43F738(self, 28, i);
    case 1:
        to.x = -7000;
        to.y = 0;
        to.z = 5500;
        SET_SHORTS(from, &control->mPosition);
        length = fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 4);
        switch (i) {
        case 0:
            if (length < 1000) {
                if (self->mApart[0] < 2000) {
                    if (self->mFrames[i] % 64 == 0) {
                        fn_7F43D6D0(self, i, &control->mPosition, 0x7C9, 0);
                    }
                    fn_7F44112C(self, 2, 5, i);
                } else {
                    self->mSteps[i] = 5;
                }
            } else {
                if (self->mFrames[i] % 16 == 0) {
                    fn_7F43D6D0(self, i, &control->mPosition, 0x7CB, 0);
                }
                fn_7F44112C(self, 0, 1, i);
            }
            break;
        case 1:
            if (length < 1000) {
                self->mSteps[i] = 5;
                fn_7F43D6D0(self, i, &control->mPosition, 0x7B1, 0);
            } else {
                if (self->mFrames[i] % 16 == 0) {
                    fn_7F43D6D0(self, i, &control->mPosition, 0x7CB, 0);
                }
                fn_7F44112C(self, 0, 1, i);
            }
            break;
        }
        break;
    case 5:
        to.x = i * 300 - 10600;
        to.y = 0;
        to.z = -400;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        fn_7F44112C(self, 25, 14, i);
        if (RandomUnsigned(16) == 0) {
            fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sBreathAt2, &sBreathFlags2);
        }
        break;
    case 14:
        self->mSteps[i] = 37;
        to.x = i * 300 - 10600;
        to.y = 0;
        to.z = -400;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B8, 0);
    case 37:
        control->x38_[0] = 250.0f;
        fn_7F44112C(self, 5, 17, i);
        break;
    case 17:
        control->x38_[0] = 500.0f;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B6, 0);
        if (self->mIsAngry != 1) {
            self->mActs[i] = 3;
        } else {
            self->mActs[i] = 6;
        }
        self->mSteps[i] = 0;
        self->mIsTame[i] = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}

static Vec4 sBreathAt3 = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sBreathFlags3 = 9;
static Vec4 sBreathAt4 = {0.0f, 10.0f, 50.0f, 0.0f};
static s32 sBreathFlags4 = 9;

/* It attacks Snake: runs to him, growls, jumps at him or bites him where he lies. */
void fn_7F443118(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    MapZone* zone;
    u32 map = control->mMap;
    Body* body = &self->mBodies[i];
    Angles turn, from, to;
    s32 place, count;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        self->xd74_[i] = control->mPosition;
        fn_7F43F738(self, 28, i);
        self->mTimes[i] = i * 40 + 20;
        control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
    case 1:
        if (self->mDistances[i] < 3000) {
            self->mTimes[i] = i * 40 + 20;
            self->mSteps[i] = 6;
            self->xd74_[i] = control->mPosition;
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        } else if (self->mTimes[i]-- > 0) {
            if (self->mFrames[i] % 64 == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7C9, 0);
            }
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
            fn_7F44112C(self, 2, 1, i);
        } else {
            self->mSteps[i] = 2;
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
        }
        break;
    case 2:
        if (self->x31cc_ >= 0) {
            self->mSteps[i] = 4;
        } else if (self->mDistances[i] < 5000) {
            self->mTimes[i] = i * 40 + 20;
            self->mSteps[i] = 6;
            self->xd74_[i] = control->mPosition;
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        } else {
            fn_7F44112C(self, 25, 4, i);
            if (RandomUnsigned(16) == 0) {
                fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sBreathAt3, &sBreathFlags3);
            }
        }
        break;
    case 4:
        control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        self->mSteps[i] = 5;
        if (self->mScene == 0 && fn_7F43F774(self, 6, i) != 0) {
            break;
        }
    case 5:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        self->mSnakePlace = fn_7F1025F8(map, &gSnakePosition, -1);
        place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        if (i == 0 && self->mApart[0] < 1000 && self->x31cc_ < 0) {
            /* 1 is in the way: by another zone */
            for (count = 0; count < 6; count++) {
                if (zone->mNext[count] == 0xFF) {
                    break;
                }
            }
            self->mSnakePlace = zone->mNext[RandomUnsigned(0x1000) % count];
            self->mSnakePlace = fn_7F1025F8(map, &control->mPosition, self->mSnakePlace);
            place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
            zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        }
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        if (self->mDistances[i] < 400 && fn_7F440198(self, i) != 0) {
            self->xd74_[i] = control->mPosition;
            if (SNAKE_HEIGHT() > 700.0f) {
                self->mSteps[i] = 20;
            } else {
                self->mSteps[i] = 27;
            }
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        } else if (self->mFrames[i] % 256 < 100 && self->mDistances[i] < i * 500 + 2000
                   && ABS(self->mControls[0].mControl.mPosition.x - self->mControls[1].mControl.mPosition.x) > 500.0f
                   && ABS(self->mControls[0].mControl.mPosition.z - self->mControls[1].mControl.mPosition.z) > 500.0f) {
            self->mTimes[i] = i * 80 + 40;
            self->mSteps[i] = 6;
            self->xd74_[i] = control->mPosition;
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, turn.y, 0x200);
        } else {
            fn_7F43F010(self, i);
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, turn.y, 0x200);
            fn_7F44112C(self, 0, 4, i);
        }
        break;
    case 6:
        if (self->mTimes[i]-- > 0) {
            if (self->mFrames[i] % 64 == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7C9, 0);
            }
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
            fn_7F44112C(self, 2, 6, i);
        } else if ((SNAKE_X > -3500 && SNAKE_X < 7000 && SNAKE_Z > 2000 && SNAKE_Z < 7500)
                   || (SNAKE_X > -14000 && SNAKE_X < -4000 && SNAKE_Z > -2000 && SNAKE_Z < 8000)
                   || (SNAKE_X > 2000 && SNAKE_X < 10000 && SNAKE_Z > -2000 && SNAKE_Z < 1500)) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            control->mTurn = self->mToSnake[i];
            control->mTurn.x = 0;
            self->mSteps[i] = 7;
        } else {
            self->mFrames[i] = 0;
            switch (RandomUnsigned(2)) {
            case 0:
                self->mSteps[i] = 11;
                break;
            case 1:
                self->mSteps[i] = 13;
                break;
            }
        }
        break;
    case 7:
        if (self->x31cc_ >= 0) {
            self->mSteps[i] = 32;
        } else {
            if (RandomUnsigned(16) == 0) {
                fn_7F20C798(&body->mObject->mParts[17].mMatrix, &sBreathAt4, &sBreathFlags4);
            }
            fn_7F44112C(self, 25, 32, i);
        }
        break;
    case 11:
        if (self->mFrames[i] < 16 && self->mFrames[i] % 6 == 0) {
            switch (i) {
            case 0:
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CB, 0);
                break;
            case 1:
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CB, 0);
                break;
            }
        } else if (self->mFrames[i] == 16) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B8, 0);
        }
        fn_7F44112C(self, 4, 17, i);
        if (gState->mDifficulty < 40) {
            fn_7F43FEC8(self, i, 15);
        } else {
            fn_7F43FEC8(self, i, 25);
        }
        if (self->mDistances[i] < 400 && fn_7F440198(self, i) != 0) {
            self->xd74_[i] = control->mPosition;
            if (SNAKE_HEIGHT() > 700.0f) {
                self->mSteps[i] = 20;
            } else {
                self->mSteps[i] = 27;
            }
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        }
        break;
    case 13:
        fn_7F44112C(self, 17, 17, i);
        if (gState->mDifficulty < 40) {
            fn_7F43FEC8(self, i, 15);
        } else {
            fn_7F43FEC8(self, i, 25);
        }
        if (self->mDistances[i] < 400 && fn_7F440198(self, i) != 0) {
            self->xd74_[i] = control->mPosition;
            if (SNAKE_HEIGHT() > 700.0f) {
                self->mSteps[i] = 20;
            } else {
                self->mSteps[i] = 27;
            }
            control->mTurn.y = fn_7F43DA60(control->mRotation.y, self->mToSnake[i].y, 0x200);
        }
        break;
    case 17:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        self->mGoal = gSnakePosition;
        self->mGoalPlace = fn_7F1025F8(map, &self->mGoal, -1);
        zone = ZoneAt(PlaceMap(self->mGoalPlace & 0xFF), PlaceZone(self->mGoalPlace & 0xFF));
        for (count = 0; count < 6; count++) {
            if (zone->mNext[count] == 0xFF) {
                break;
            }
        }
        self->mGoalPlace = zone->mNext[RandomUnsigned(0x1000) % count];
        self->mGoalPlace = fn_7F1025F8(map, &self->mGoal, self->mGoalPlace);
        place = fn_7F1029CC(self->mPlaces[i], self->mGoalPlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        fn_7F43F010(self, i);
        fn_7F44112C(self, 0, 4, i);
        break;
    case 20:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        fn_7F44112C(self, 19, 20, i);
        if (self->x31b0_ > 1 || self->mDistances[i] > 200) {
            self->mSteps[i] = 4;
        }
        if (self->mFrames[i] % 48 == 0) {
            fn_7F441754(self, i);
        }
        if (SNAKE_HEIGHT() < 900.0f) {
            self->mSteps[i] = 4;
        }
        if (gState->mDifficulty < 40) {
            fn_7F4401C4(self, i, 3);
        } else {
            fn_7F4401C4(self, i, 5);
        }
        break;
    case 27: {
        s32 frame = gFrames % 32;

        /* they take turns */
        if ((frame < 16 && i == 0 && self->mActs[1] == 6 && self->mSteps[1] == 27)
            || (frame >= 16 && i == 1 && self->mActs[0] == 6 && self->mSteps[0] == 27)) {
            self->mSteps[i] = 4;
            break;
        }
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        fn_7F44112C(self, 6, 27, i);
        if (self->x31b0_ > 1 || self->mDistances[i] > 500) {
            self->mSteps[i] = 4;
        }
        if (self->mFrames[i] % 48 == 0) {
            fn_7F441754(self, i);
        }
        if (SNAKE_HEIGHT() > 900.0f) {
            self->mSteps[i] = 4;
        }
        if (gState->mDifficulty < 40) {
            fn_7F4401C4(self, i, 3);
        } else {
            fn_7F4401C4(self, i, 5);
        }
        break;
    }
    case 32:
        if (RandomUnsigned(2) != 0) {
            self->mFrames[i] = 0;
            self->mSteps[i] = 11;
        } else {
            self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
            place = fn_7F1029CC(self->mPlaces[i], self->mPlaces[i], &control->mPosition);
            zone = ZoneAt(PlaceMap(place), PlaceZone(place));
            SET_SHORTS(to, zone);
            SET_SHORTS(from, &control->mPosition);
            fn_7F440300(&from, &to, &turn);
            turn.x = 0;
            fn_7F43D888(&control->mTurn, &turn, 16);
            fn_7F43F010(self, i);
            fn_7F44112C(self, 0, 0, i);
        }
        break;
    }
}

/* 0 or 1 walks the way that the script gave it, sniffs, sits down and sleeps. */
void fn_7F444100(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    Angles turn, from;
    s16* next = &self->mWayNexts[i];
    s32 length;

    SET_SHORTS(from, &control->mPosition);
    length = fn_7F440300(&from, &self->mWays[i][*next], &turn);
    turn.x = self->x3040_[i];
    if (self->mSteps[i] != 17) {
        fn_7F43D888(&control->mTurn, &turn, 64);
    }
    if (length < 500) {
        self->mWayBefores[i] = *next;
        (*next)++;
        if (*next >= self->mWayCounts[i]) {
            *next = 0;
        }
        length = fn_7F440300(&self->mWays[i][self->mWayBefores[i]], &self->mWays[i][*next], &turn);
        self->x3040_[i] = turn.x;
    }
    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
    case 1:
        self->mTurns[i][16].y = AngleSin(self->x30ec_[i]) / 16;
        self->x30ec_[i] = self->x30ec_[i] + 16 + i * 4;
        fn_7F4413B4(self, 1, 1, 5, i, 16);
        self->xd74_[i] = control->mPosition;
        break;
    case 5:
        if (length > 3000) {
            self->x30ec_[i] = 0;
            self->mTimes[i] = 0;
            self->mSteps[i] = 20;
            break;
        }
        self->x30ec_[i] = 0;
        self->mTimes[i] = 8;
    case 14:
        self->mTimes[i]--;
        self->mSteps[i] = 17;
    case 17:
        self->mTurns[i][16].y = self->mTurns[i][16].y * 7 / 8;
        self->x30ec_[i] = 0;
        fn_7F441060(&self->mGlows[i], 0x80, 16);
        if (self->mTimes[i] > 0) {
            fn_7F44112C(self, 9, 14, i);
        } else if (RandomUnsigned(64) != 0) {
            fn_7F4413B4(self, 9, 1, 5, i, 4);
        } else {
            fn_7F4413B4(self, 9, 1, 27, i, 2);
        }
        break;
    case 20:
        self->mTurns[i][16].y = self->mTurns[i][16].y * 7 / 8;
        self->x30ec_[i] = 0;
        fn_7F44112C(self, 8, 1, i);
        break;
    case 27:
        self->mBreaths[i] = 5;
        self->x30ec_[i] = 0;
        self->mTimes[i] = 15;
        fn_7F4412B8(self, 14, 13, 32, i);
        break;
    case 32:
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B9, 0);
    case 33:
        self->mTimes[i]--;
        self->mSteps[i] = 34;
        fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B9, 0);
    case 34:
        if (self->mTimes[i] > 0 || self->mDistances[i] > 1000) {
            fn_7F44112C(self, 13, 33, i);
            fn_7F43DB94(&control->mPosition);
        } else {
            self->mBreaths[i] = 1;
            if (i == 2) {
                self->mSteps[i] = 35;
            } else {
                fn_7F44112C(self, 15, 35, i);
            }
        }
        break;
    case 35:
        if (i != 2 && self->mScene == 0 && control->mPosition.x < 8100.0f && control->mPosition.x > 4000.0f
            && control->mPosition.z < 1200.0f && SNAKE_X > 6000 && SNAKE_Z < 2000) {
            self->mActs[i] = 12;
            self->mSteps[i] = 17;
        } else if (i != 2 && self->mScene == 0 && control->mPosition.x < 8100.0f && control->mPosition.x > 4000.0f
                   && control->mPosition.z < 1200.0f && SNAKE_X < 6000 && SNAKE_Z < 2000) {
            self->mActs[i] = 13;
            self->mSteps[i] = 17;
        } else {
            fn_7F44112C(self, 16, 36, i);
        }
        break;
    case 44:
        self->mBreaths[i] = 5;
        if (self->mTimes[i] != self->mSleepTime) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B2, 0);
        }
        self->x30ec_[i] = 0;
        self->mTimes[i] = self->mSleepTime;
        fn_7F4412B8(self, 28, 13, 45, i);
        break;
    case 45:
        if (self->x30ec_[i] == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B9, 0);
            self->x30ec_[i] = 1;
            fn_7F22DA88(self->mSigns[i], 0);
            self->mTargets[i].mFlags |= 0x20;
            self->mAimTargets[i].mFlags = 1;
        }
        if (self->mTimes[i] > 0) {
            fn_7F43DB94(&control->mPosition);
            fn_7F44112C(self, 13, 45, i);
            self->mTimes[i]--;
        } else {
            fn_7F22DA88(self->mSigns[i], -1);
            self->mTargets[i].mFlags &= ~0x20;
            self->mAimTargets[i].mFlags = 2;
            self->mBreaths[i] = 1;
            fn_7F44112C(self, 15, 35, i);
        }
        break;
    case 36:
        self->mActs[i] = 3;
        self->mSteps[i] = 0;
        break;
    }
}

/* It stands and sniffs for a while. */
void fn_7F4447A4(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        self->x30ec_[i] = 0;
        self->mTimes[i] = RandomUnsigned(10) + 6;
        self->xd74_[i].x = control->mPosition.x;
        self->xd74_[i].z = control->mPosition.z;
    case 1:
        self->mTimes[i]--;
        self->mSteps[i] = 5;
    case 5:
        if (self->mTimes[i] > 0) {
            fn_7F441060(&self->mGlows[i], 0x10, 16);
            fn_7F44112C(self, 9, 1, i);
        } else {
            self->mActs[i] = 0;
            self->mSteps[i] = 0;
        }
        break;
    }
}

/* A tame one comes to Snake, or all of them to Meryl, and sits down there. */
void fn_7F4448A4(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    s32 other = -1;
    u32 map = control->mMap;
    Vec4 goal;
    Angles turn, from, door, to, meryl;
    MapZone* zone;
    s32 place, count;

    if (self->x31b8_ == 1) {
        if (control->mPosition.x < 5500.0f) {
            self->mActs[i] = 22;
            self->mSteps[i] = 1;
            return;
        }
        self->mTarget = gMerylPosition;
        FloatsToShorts(&self->mTarget.x, &meryl.x);
        door.x = 8500;
        door.y = 0;
        door.z = -9500;
        SET_SHORTS(from, &control->mPosition);
        self->mDistances[i] = fn_7F440300(&from, &meryl, &self->mToSnake[i]);
        other = fn_7F440300(&from, &door, &turn);
        ShortsToFloats(&door.x, &goal.x);
    } else {
        self->mTarget.x = gState->mPlace[0];
        self->mTarget.y = gState->mPlace[1];
        self->mTarget.z = gState->mPlace[2];
        goal = self->mTarget;
    }
    if (self->x3158_[i] > 0) {
        self->x3158_[i]--;
    }
    switch (self->mSteps[i]) {
    case 0:
        fn_7F22DA88(self->mSigns[i], -1);
        self->mSteps[i] = 1;
        self->x30ec_[i] = RandomUnsigned(16) * 2 + 10;
        self->x3158_[i] = 120;
        fn_7F440560(self, i, 8);
    case 1:
        if (self->mScene == 0 && i != 2 && self->mDistances[i] > 1500 && self->x31b8_ != 1 && fn_7F43F774(self, 5, i) != 0) {
            break;
        }
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        self->mSnakePlace = fn_7F1025F8(map, &goal, -1);
        place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        self->x30ec_[i]--;
        if (self->x31b8_ == 0 && self->x30ec_[i] < 0 && self->mDistances[i] < i * 500 + 1500) {
            if ((i == 0 && self->mApart[0] < 1000)
                || (i == 1 && self->mApart[0] < 1000 && self->mMotionNumbers[0] != self->mMotionTable[12])
                || (i == 2 && self->mApart[1] < 1000 && self->mMotionNumbers[0] != self->mMotionTable[12])
                || (i == 2 && self->mApart[2] < 1000 && self->mMotionNumbers[1] != self->mMotionTable[12])) {
                for (count = 0; count < 6; count++) {
                    if (zone->mNext[count] == 0xFF) {
                        break;
                    }
                }
                self->mSnakePlace = zone->mNext[RandomUnsigned(0x1000) % count];
                self->mSnakePlace = fn_7F1025F8(map, &control->mPosition, self->mSnakePlace);
                place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
                ZoneAt(PlaceMap(place), PlaceZone(place));      /* looked up, but not used */
                fn_7F44112C(self, 12, 1, i);
            } else {
                self->mSteps[i] = 5;
                self->x3158_[i] = 120;
                fn_7F440560(self, i, 8);
            }
        } else if (self->x31b8_ == 1 && (self->mDistances[i] < i * 200 + 1500 || other < 4000)) {
            if ((i == 0 && self->mApart[0] < 1000)
                || (i == 1 && self->mApart[0] < 1000 && self->mMotionNumbers[0] != self->mMotionTable[12])
                || (i == 2 && self->mApart[1] < 1000 && self->mMotionNumbers[0] != self->mMotionTable[12])
                || (i == 2 && self->mApart[2] < 1000 && self->mMotionNumbers[1] != self->mMotionTable[12])) {
                for (count = 0; count < 6; count++) {
                    if (zone->mNext[count] == 0xFF) {
                        break;
                    }
                }
                self->mSnakePlace = zone->mNext[RandomUnsigned(0x1000) % count];
                self->mSnakePlace = fn_7F1025F8(map, &control->mPosition, self->mSnakePlace);
                place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
                ZoneAt(PlaceMap(place), PlaceZone(place));
                fn_7F44112C(self, 12, 1, i);
            } else {
                self->mSteps[i] = 5;
                self->x3158_[i] = 120;
                fn_7F440560(self, i, 8);
            }
        } else {
            fn_7F44112C(self, 12, 1, i);
            if (i != 2 && self->mDistances[i] < 5000 && self->x3074_[i] > 90) {
                self->mSteps[i] = 5;
            }
        }
        break;
    case 5:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        fn_7F44112C(self, 10, 14, i);
        break;
    case 14:
        self->mSteps[i] = 15;
        if (self->mFrames[i] % 256 < 20) {
            self->x3158_[i] = 120;
            fn_7F440560(self, i, 8);
        }
        self->x31c0_ = 0;
        if (gState->mItem == 41 && self->x31b8_ != 1 && self->mFunction != -1) {
            ScriptCall(self->mFunction, NULL);
            self->mFunction = -1;
        }
    case 15:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        if ((gFrames & 0x1F) == 0 && RandomUnsigned(2) != 0) {
            switch (RandomUnsigned(0x1000) % 3) {
            case 0:
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CD, 0);
                break;
            case 1:
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CD, 0);
                break;
            case 2:
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7CD, 0);
                break;
            }
        }
        fn_7F4413B4(self, 11, 14, 17, i, 4);
        if (self->x31b8_ != 1) {
            self->mTimes[i]--;
            if (self->mTimes[i] < 0 && self->mDistances[i] > i * 500 + 5000) {
                self->mSteps[i] = 1;
                self->mTimes[i] = RandomUnsigned(128) + 60;
            }
        }
        if (self->mDistances[i] < 1000 && self->x344c_ != gSnakePosition.y) {
            self->mSteps[i] = 0;
        }
        break;
    case 17:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        if (i == 2 && self->mFrames[i] % 128 == 0 && RandomUnsigned(4) == 0) {
            self->mSteps[i] = 0;
        }
        if (self->mFrames[i] % 1024 == 0 && RandomUnsigned(8) == 0) {
            self->mSteps[i] = 27;
        }
        fn_7F4413B4(self, 20, 14, 17, i, 4);
        if (self->x31b8_ != 1) {
            self->mTimes[i]--;
            if (self->mTimes[i] < 0 && self->mDistances[i] > i * 500 + 5000) {
                self->mSteps[i] = 1;
                self->mTimes[i] = RandomUnsigned(128) + 60;
            }
        }
        if (self->mDistances[i] < 1000 && self->x344c_ != gSnakePosition.y) {
            self->mSteps[i] = 0;
        }
        break;
    case 27:
        self->mBreaths[i] = 5;
        fn_7F4412B8(self, 14, 13, 34, i);
        break;
    case 34:
        fn_7F441060(&self->mGlows[i], 0, 32);
        if (self->mDistances[i] < i * 500 + 4000 && self->mDistances[i] > 1000) {
            fn_7F43DB94(&self->mControls[i].mControl.mPosition);
            if (RandomUnsigned(16) == 0) {
                fn_7F4412B8(self, 13, 30, 35, i);
            } else {
                fn_7F4412B8(self, 13, 13, 34, i);
            }
        } else {
            self->mBreaths[i] = 1;
            if (i == 2) {
                self->mSteps[i] = 36;
            } else {
                fn_7F4412B8(self, 15, 16, 36, i);
            }
        }
        break;
    case 35:
        self->mBreaths[i] = 5;
        fn_7F43DB94(&self->mControls[i].mControl.mPosition);
        fn_7F4412B8(self, 30, 13, 34, i);
        break;
    case 36:
        self->mBreaths[i] = 1;
        fn_7F44112C(self, 16, 0, i);
        break;
    }
    if (i == 2 && (self->mSteps[i] == 15 || self->mSteps[i] == 17)) {
        self->x3474_--;
        if (self->x3474_ < 120 && self->x3474_ >= 80) {
            self->mTurns[i][15].z += 8;
            self->mTurns[i][16].z += 8;
        }
        if (self->x3474_ < 10) {
            self->mTurns[i][15].z -= 16;
            self->mTurns[i][16].z -= 16;
        }
        if (self->x3474_ < 0) {
            self->x3474_ = RandomUnsigned(0x200) + 0x200;
            fn_7F43F738(self, 28, i);
        }
    }
}

/* It goes to a place of its own and barks from there. */
void fn_7F445500(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    Angles turn, to, from;
    s32 length;

    switch (self->mSteps[i]) {
    case 1:
        if (i == 2) {
            to.x = 10000;
            to.y = 0;
            to.z = -250;
            SET_SHORTS(from, &control->mPosition);
            length = fn_7F440300(&from, &to, &turn);
            turn.x = 0;
            fn_7F43D888(&control->mTurn, &turn, 4);
            if (length < 1000) {
                self->mSteps[i] = 20;
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            } else {
                fn_7F43F010(self, i);
                fn_7F44112C(self, 0, 1, i);
            }
        } else {
            to.x = 0;
            to.y = 0;
            to.z = -500;
            SET_SHORTS(from, &control->mPosition);
            length = fn_7F440300(&from, &to, &turn);
            turn.x = 0;
            fn_7F43D888(&control->mTurn, &turn, 4);
            if (length < 1000) {
                self->mSteps[i] = 5;
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B1, 0);
            } else {
                fn_7F43F010(self, i);
                fn_7F44112C(self, 0, 1, i);
            }
        }
        break;
    case 5:
        to.x = 9500;
        to.y = 0;
        to.z = 0;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        fn_7F44112C(self, 21, 14, i);
        if (i != 2) {
            control->x38_[0] = 250.0f;
        }
        break;
    case 14:
        to.x = i * 1500 + 9000;
        to.y = 0;
        to.z = i * 600 - 300;
        SET_SHORTS(from, &control->mPosition);
        length = fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        if (length < 1000) {
            self->mSteps[i] = 17;
            break;
        }
        if (self->mFrames[i] % 16 == 0) {
            fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B7, 0);
        }
        if (self->mFrames[i] % 160 == 0 && self->mIsTame[i] == 0) {
            if (i == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B4, 0);
            } else {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7B5, 0);
            }
        }
        fn_7F44112C(self, 22, 14, i);
        break;
    case 17:
        fn_7F44112C(self, 23, 20, i);
        break;
    case 20:
        if (i != 2) {
            control->x38_[0] = 500.0f;
        }
        self->mActs[i] = 5;
        self->mSteps[i] = 0;
        break;
    }
}

/* Tells the stage's script which items carry the scent now. */
void fn_7F445920(WolfDogs* self) {
    ScriptArgs args;
    s32 value = self->mItemsMarked;

    args.mCount = 1;
    args.mValues = &value;
    if (self->mItemFunction != -1) {
        ScriptCall(self->mItemFunction, &args);
    }
}

/* 2 comes to Snake while the others stand and growl: it bites him, or lifts its leg at the box he is in. */
void fn_7F445968(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    u32 map = control->mMap;
    Angles turn, from, to;
    MapZone* zone;
    s32 place;

    if (i != 2) {
        switch (self->mSteps[i]) {
        case 0:
            self->mSteps[i] = 1;
            self->xd74_[i] = control->mPosition;
            fn_7F43F738(self, 28, i);
            control->mTurn.y = self->mToSnake[i].y;
        case 1:
            if (self->mFrames[i] % 64 == 0) {
                fn_7F43D6D0(self, i, &self->mControls[i].mControl.mPosition, 0x7C9, 0);
            }
            fn_7F44112C(self, 2, 5, i);
            break;
        case 5:
            if (self->x31c8_ != -1) {
                if (self->mTimes[2] < 0 && (gMerylHold & 1) != 0) {
                    self->mActs[i] = 5;
                    self->mSteps[i] = 0;
                } else {
                    self->mSteps[i] = 1;
                }
            } else {
                self->mSteps[i] = 1;
            }
            break;
        }
        return;
    }
    switch (self->mSteps[i]) {
    case 0:
        SituationFlagsSet(0x8000);
        fn_7F02D178(0);
        HudFlagsSet(0xF);
        GameStatusSet(0x22000000);
        self->mSteps[i] = 1;
        self->xd74_[i] = control->mPosition;
        fn_7F43F738(self, 28, i);
        control->mTurn.y = self->mToSnake[i].y;
        self->mTimes[i] = 60;
        self->x31c8_ = -1;
    case 1:
        self->mTimes[i]--;
        if (gState->mItem == 16 || gState->mItem == 22 || gState->mItem == 23) {
            to.x = gState->mPlace[0];
            to.y = gState->mPlace[1];
            to.z = gState->mPlace[2];
            if (to.x < 10000) {
                to.x += 500;
            } else {
                to.x -= 500;
            }
            if (self->mDistances[i] < 900) {
                self->xd74_[i] = control->mPosition;
                if (self->mTimes[i] < 0) {
                    Angles goal, here, way;
                    s32 left, right;

                    goal.x = gState->mPlace[0];
                    goal.y = gState->mPlace[1];
                    goal.z = gState->mPlace[2];
                    SET_SHORTS(here, &control->mPosition);
                    fn_7F440300(&here, &goal, &way);
                    left = IABS((way.y + 0x800) % 4096) - control->mRotation.y;
                    right = IABS((way.y - 0x800) % 4096) - control->mRotation.y;
                    self->x3478_ = 0;
                    if (left > right) {
                        self->mSteps[i] = 7;
                    } else {
                        self->mSteps[i] = 9;
                    }
                }
                break;
            }
        } else {
            if (self->x31c8_ != -1) {
                self->x31c8_--;
                fn_7F44112C(self, 6, 1, i);
                if (self->x31c8_ <= 0 && self->mTimes[i] < 0) {
                    self->mSteps[i] = 6;
                    control->mTurn.y = self->mToSnake[i].y;
                    fn_7F441874(self, i);
                    if (gState->mDifficulty < 40) {
                        fn_7F4401C4(self, i, 3);
                    } else {
                        fn_7F4401C4(self, i, 5);
                    }
                    gMerylHold &= ~1;
                    fn_7F02D178(1);
                    SituationFlagsClear(0x8000);
                    HudFlagsClear(0xF);
                    GameStatusClear(0x22000000);
                }
                break;
            }
            if (self->mDistances[i] < 300) {
                self->x31c8_ = 60;
                self->xd74_[i] = control->mPosition;
                break;
            }
            if (self->mDistances[i] < 3000) {
                control->mTurn.y = self->mToSnake[i].y;
                if ((gFrames & 0xF) == 0 && RandomUnsigned(2) == 0) {
                    SoundPlay(0, 0x3F, 0x7BF);
                }
                fn_7F44112C(self, 12, 1, i);
                break;
            }
            self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
            self->mSnakePlace = fn_7F1025F8(map, &gSnakePosition, -1);
            place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
            zone = ZoneAt(PlaceMap(place), PlaceZone(place));
            SET_SHORTS(to, zone);
        }
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        fn_7F44112C(self, 12, 1, i);
        if ((gFrames & 0xF) == 0 && RandomUnsigned(4) == 0) {
            SoundPlay(0, 0x3F, 0x7BF);
        }
        break;
    case 6:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        fn_7F44112C(self, 6, 14, i);
        break;
    case 7:
        self->x3478_++;
        self->x347c_ |= 1;
        self->x347c_ |= 2;
        self->x347c_ |= 8;
        if (self->x3478_ == 1) {
            SoundPlayAt(0x7C6, &gSnakePosition, 0);
        }
        if (self->x3478_ > 130) {
            self->x347c_ |= 4;
        }
        if (self->x3478_ > 140) {
            self->x347c_ &= ~4;
            self->x347c_ &= ~1;
            self->x347c_ &= ~2;
            self->x347c_ &= ~8;
        }
        control->mTurn = self->mToSnake[i];
        control->mTurn.y -= 0x400;
        control->mTurn.x = 0;
        fn_7F44112C(self, 26, 14, i);
        break;
    case 9:
        self->x3478_++;
        self->x347c_ |= 1;
        self->x347c_ |= 2;
        if (self->x3478_ == 1) {
            SoundPlayAt(0x7C6, &gSnakePosition, 0);
        }
        if (self->x3478_ > 130) {
            self->x347c_ |= 4;
        }
        if (self->x3478_ > 140) {
            self->x347c_ &= ~4;
            self->x347c_ &= ~1;
            self->x347c_ &= ~2;
        }
        control->mTurn = self->mToSnake[i];
        control->mTurn.y += 0x400;
        control->mTurn.x = 0;
        fn_7F44112C(self, 27, 14, i);
        break;
    case 14:
        if (gState->mItem == 16) {
            self->mItemsMarked |= 1;
        }
        if (gState->mItem == 22) {
            self->mItemsMarked |= 2;
        }
        if (gState->mItem == 23) {
            self->mItemsMarked |= 4;
        }
        fn_7F445920(self);
        fn_7F02D178(1);
        SituationFlagsClear(0x8000);
        HudFlagsClear(0xF);
        GameStatusClear(0x22000000);
        self->mActs[i] = 5;
        self->mSteps[i] = 0;
        if (self->mActs[0] != 5 && self->mActs[0] != 15 && self->mActs[0] != 9) {
            self->mActs[0] = 5;
            self->mSteps[0] = 0;
        }
        if (self->mActs[1] != 5 && self->mActs[1] != 15 && self->mActs[1] != 9) {
            self->mActs[1] = 5;
            self->mSteps[1] = 0;
        }
        break;
    }
}

/* It was hit and gets up again. */
void fn_7F4462B8(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;

    switch (self->mSteps[i]) {
    case 0:
        self->mFrames[i] = 0;
        self->mBreaths[i] = 5;
        self->mSteps[i] = 1;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B2, 0);
        if ((gGameStatus & 0x20) != 0) {
            self->x3134_[i] = 400;
        }
    case 1:
        if (self->mFrames[i]++ == 36 && self->x34c8_[i] == 2) {
            if (i == 2) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x874, 0);
            } else {
                fn_7F43D6D0(self, i, &control->mPosition, 0x873, 0);
            }
        }
        self->mGlows[i] = 0;
        if (self->x3134_[i] == 400) {
            if (self->x34c8_[i] == 1) {
                fn_7F44112C(self, 7, 17, i);
            } else {
                self->mAimTargets[i].mFlags = 1;
                self->mTargets[i].mFlags |= kTargetStill;
                fn_7F44112C(self, 3, 17, i);
            }
        } else {
            if (self->x34c8_[i] == 1) {
                fn_7F44112C(self, 7, 5, i);
            } else {
                self->mAimTargets[i].mFlags = 1;
                self->mTargets[i].mFlags |= kTargetStill;
                fn_7F44112C(self, 3, 5, i);
            }
        }
        break;
    case 5:
        if (self->mDistances[i] > 3000) {
            Angles turn, from, to;

            SET_SHORTS(from, &control->mPosition);
            to.x = gState->mPlace[0];
            to.y = gState->mPlace[1];
            to.z = gState->mPlace[2];
            fn_7F440300(&from, &to, &turn);
            turn.x = 0;
            fn_7F43D888(&control->mTurn, &turn, 16);
        }
        if (i == 2 && self->x34c8_[i] == 2) {
            fn_7F44112C(self, 15, 14, i);
        } else {
            self->mSteps[i] = 14;
        }
        self->mBreaths[i] = 1;
        break;
    case 14:
        self->x34c8_[i] = 0;
        fn_7F441228(self, 2, 40, i);
        self->mIsAngry = 1;
        self->x31ac_ = 0x600;
        if (i != 2 && self->mScene == 0 && control->mPosition.x < 8100.0f && control->mPosition.x > 4000.0f
            && control->mPosition.z < 1200.0f && SNAKE_X > 6000 && SNAKE_Z < 2000) {
            self->mActs[i] = 12;
            self->mSteps[i] = 17;
        } else if (i != 2 && self->mScene == 0 && control->mPosition.x < 8100.0f && control->mPosition.x > 4000.0f
                   && control->mPosition.z < 1200.0f && SNAKE_X < 6000 && SNAKE_Z < 2000) {
            self->mActs[i] = 13;
            self->mSteps[i] = 17;
        } else if ((gMerylHold & 1) != 0 && SNAKE_IN_MIDDLE() && self->x31d4_ != 0) {
            self->mActs[i] = 18;
            self->mSteps[i] = 1;
            self->mIsTame[i] = 0;
        } else if (self->x31b8_ != 0) {
            self->mActs[i] = 5;
            self->mSteps[i] = 0;
            self->mIsTame[i] = 1;
        } else {
            self->mActs[i] = 6;
            self->mSteps[i] = 0;
        }
        self->x3068_[i] = 0;
        fn_7F43FCAC(self, i);
        self->mAimTargets[i].mFlags = 2;
        self->mTargets[i].mFlags &= ~kTargetStill;
        break;
    case 17:
        self->x34c8_[i] = 0;
        self->mAimTargets[i].mFlags = 2;
        self->mTargets[i].mFlags &= ~kTargetStill;
        self->mActs[i] = 4;
        self->mSteps[i] = 0;
        break;
    }
}

/* It is beaten: it falls, flickers and is gone; while there are any left another one comes from the far end. */
void fn_7F4467E4(WolfDogs* self, s32 i) {
    Control* control;
    Target* target;
    Target* head;

    target = &self->mTargets[i];
    head = &self->mHeadTargets[i];
    control = &self->mControls[i].mControl;
    self->mGlows[i] = 0;
    fn_7F024060(control, 1);
    switch (self->mSteps[i]) {
    case 0:
        self->mFrames[i] = 0;
        self->mBreaths[i] = 5;
        self->mSteps[i] = 1;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B3, 0);
        target->mFlags |= 0x100;
        head->mFlags |= 0x100;
    case 1:
        if (self->mFrames[i]++ == 36) {
            if (i == 2) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x874, 0);
            } else {
                fn_7F43D6D0(self, i, &control->mPosition, 0x873, 0);
            }
        }
        fn_7F44112C(self, 24, 5, i);
        break;
    case 5:
        self->mFrames[i] = 0;
        self->mSteps[i] = 6;
        gState->x182_++;
    case 6:
        self->mBodies[i].mMotion = NULL;
        if (self->mFrames[i] % 8 < 2) {
            fn_7F43F07C(self, i);
        } else {
            fn_7F43F0A8(self, i);
        }
        if (self->mFrames[i] > 120) {
            if (self->mDeaths >= self->mDeathsMost || self->x31b8_ == 1) {
                fn_7F43F07C(self, i);
                TargetClearFlags(target, kTargetBits);
                TargetClearFlags(head, kTargetBits);
                self->mActs[i] = 15;
                self->mSteps[i] = 0;
                self->mIsGone[i] = 1;
            } else {
                self->mDeaths++;
                self->mSteps[i] = 14;
            }
        }
        break;
    case 14:
        if (SNAKE_X < -2800) {
            control->mPosition.x = 500.0f;
            control->mPosition.y = 1200.0f;
            control->mPosition.z = -1000.0f;
        } else {
            control->mPosition.x = -5300.0f;
            control->mPosition.y = 1200.0f;
            control->mPosition.z = 1000.0f;
        }
        self->mSteps[i] = 17;
        self->mBodies[i].mMotion = self->mMotions[i];
        fn_7F43F0A8(self, i);
        TargetAddFlags(target, kTargetBits);
        target->mFlags &= ~kTargetStill;
        target->mDamage->mLife = self->mLifeMost;
        target->mDamage->x16_ = 0;
        TargetAddFlags(head, kTargetBits);
        head->mFlags &= ~kTargetStill;
        head->mDamage->mLife = self->mLifeMost;
        head->mDamage->x16_ = 0;
        break;
    case 17:
        fn_7F43F0A8(self, i);
        if (self->mIsAngry != 1) {
            self->mActs[i] = 3;
        } else {
            self->mActs[i] = 6;
        }
        self->mSteps[i] = 0;
        fn_7F43FCAC(self, i);
        self->mAimTargets[i].mFlags = 2;
        target->mFlags &= ~0x100;
        head->mFlags &= ~0x100;
        break;
    }
}

/* 2 strays about: after one of the others, away from them, or to Snake when he is in the middle of the cave. */
void fn_7F446BA8(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    u32 map = control->mMap;
    Angles turn, from, to;
    MapZone* zone;
    s32 count, place;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
    case 1:
        if (self->mFrames[i] % 64 == 0 && RandomUnsigned(16) == 0 && fn_7F43DC78(self) == 0) {
            self->mActs[i] = 1;
            self->mSteps[i] = 0;
            break;
        }
        if (self->mFrames[i] % 64 == 0 && RandomUnsigned(24) == 0 && fn_7F43DC78(self) == 0) {
            self->mSteps[i] = 27;
            break;
        }
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        if (self->mScene == 0 && SNAKE_IN_MIDDLE()) {
            self->mGoal = gSnakePosition;
        } else {
            self->mGoalPlace = fn_7F1025F8(map, &self->mGoal, self->mGoalPlace);
            if (self->x3484_ < 0) {
                if (self->x3480_ == 3 && self->mScene == 0) {
                    self->x3484_ = 600;
                }
                if ((gFrames & 0xFF) == 0 && RandomUnsigned(32) == 0) {
                    self->mFollowed = 1 - self->mFollowed;
                    self->mGoal = self->mControls[self->mFollowed].mControl.mPosition;
                }
                if (RandomUnsigned(2) == 0) {
                    self->mGoal = self->mControls[self->mFollowed].mControl.mPosition;
                    zone = ZoneAt(PlaceMap(self->mGoalPlace & 0xFF), PlaceZone(self->mGoalPlace & 0xFF));
                    for (count = 0; count < 6; count++) {
                        if (zone->mNext[count] == 0xFF) {
                            break;
                        }
                    }
                    self->mGoalPlace = zone->mNext[RandomUnsigned(0x1000) % count];
                }
            } else {
                self->x3484_--;
                self->mGoal.x = 10555.0f;
                self->mGoal.y = -17550.0f;      /* so low in the game too */
                self->mGoal.z = -7000.0f;
            }
        }
        self->mGoalPlace = fn_7F1025F8(map, &self->mGoal, self->mGoalPlace);
        place = fn_7F1029CC(self->mPlaces[i], self->mGoalPlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        if (self->mScene != 0) {
            if (self->mFrames[i] % 32 == 0) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7CC, 0);
            } else if (self->mFrames[i] % 32 == 8) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7CC, 0);
            }
            if ((gFrames & 7) == 0 && RandomUnsigned(8) == 0) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7BF, 0);
            }
            fn_7F44112C(self, 0, 1, i);
            break;
        }
        if (SNAKE_IN_MIDDLE()) {
            self->mSteps[i] = 38;
            break;
        }
        if ((gFrames & 7) == 0 && RandomUnsigned(8) == 0) {
            fn_7F43D6D0(self, i, &control->mPosition, 0x7BF, 0);
        }
        if (self->mFrames[i] % 16 == 0) {
            fn_7F43D6D0(self, i, &control->mPosition, 0x7CE, 0);
        }
        fn_7F44112C(self, 0, 1, i);
        break;
    case 5:
        self->mSteps[i] = 6;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B8, 0);
    case 6:
        fn_7F44112C(self, 5, 7, i);
        break;
    case 7:
        self->mSteps[i] = 1;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B6, 0);
        break;
    case 38:
        self->mSteps[i] = 39;
        self->mTarget.x = gState->mPlace[0];
        self->mTarget.y = gState->mPlace[1];
        self->mTarget.z = gState->mPlace[2];
    case 39:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        self->mSnakePlace = fn_7F1025F8(map, &gSnakePosition, -1);
        place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        if (self->mDistances[i] < 2000) {
            self->mSteps[i] = 40;
        } else {
            fn_7F44112C(self, 12, 1, i);
        }
        break;
    case 40:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        fn_7F44112C(self, 10, 41, i);
        self->x3474_ = RandomUnsigned(128) + 120;
        break;
    case 41:
        self->mSteps[i] = 42;
    case 42:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        if (self->mDistances[i] > 4000 || (self->mDistances[i] < 1000 && self->x344c_ != gState->mPlace[1])) {
            self->mSteps[i] = 1;
        }
        fn_7F4413B4(self, 11, 41, 43, i, 4);
        if (self->mFrames[i] % 64 == 0 && RandomUnsigned(4) == 0) {
            fn_7F43D6D0(self, i, &control->mPosition, 0x7BE, 0);
        }
        break;
    case 43:
        control->mTurn = self->mToSnake[i];
        control->mTurn.x = 0;
        if (self->mDistances[i] > 4000 || (self->mDistances[i] < 1000 && self->x344c_ != gState->mPlace[1])) {
            self->mSteps[i] = 1;
        }
        fn_7F4413B4(self, 20, 41, 43, i, 4);
        break;
    case 27:
        self->mBreaths[i] = 5;
        self->x30ec_[i] = 0;
        self->mTimes[i] = 30;
        fn_7F43DB94(&control->mPosition);
        fn_7F4412B8(self, 14, 13, 32, i);
        break;
    case 32:
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B9, 0);
    case 33:
        self->mTimes[i]--;
        self->mSteps[i] = 34;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B9, 0);
    case 34:
        if ((self->mTimes[i] > 0 || self->mDistances[i] > 1000) && self->mIsAngry == 0) {
            fn_7F44112C(self, 13, 33, i);
            fn_7F43DB94(&control->mPosition);
        } else {
            self->mBreaths[i] = 1;
            if (i == 2) {
                self->mSteps[i] = 35;
            } else {
                fn_7F44112C(self, 15, 35, i);
            }
        }
        break;
    case 35:
        fn_7F44112C(self, 16, 1, i);
        break;
    case 44:
        self->mBreaths[i] = 5;
        if (self->mTimes[i] != self->mSleepTime) {
            fn_7F43D6D0(self, i, &control->mPosition, 0x7B2, 0);
        }
        self->x30ec_[i] = 0;
        self->mTimes[i] = self->mSleepTime;
        fn_7F4412B8(self, 28, 13, 45, i);
        break;
    case 45:
        if (self->x30ec_[i] == 0) {
            fn_7F43D6D0(self, i, &control->mPosition, 0x7B9, 0);
            self->x30ec_[i] = 1;
            fn_7F22DA88(self->mSigns[i], 0);
            self->mTargets[i].mFlags |= 0x20;
            self->mAimTargets[i].mFlags = 1;
        }
        if (self->mTimes[i] > 0) {
            fn_7F43DB94(&control->mPosition);
            fn_7F44112C(self, 13, 45, i);
            self->mTimes[i]--;
        } else {
            fn_7F22DA88(self->mSigns[i], -1);
            self->mTargets[i].mFlags &= ~0x20;
            self->mAimTargets[i].mFlags = 2;
            self->mBreaths[i] = 1;
            fn_7F44112C(self, 16, 1, i);
        }
        break;
    }
    if (i == 2 && (self->mSteps[i] == 41 || self->mSteps[i] == 42 || self->mSteps[i] == 43)) {
        self->x3474_--;
        if (self->x3474_ < 120 && self->x3474_ >= 80) {
            self->mTurns[i][15].z += 8;
            self->mTurns[i][16].z += 8;
        }
        if (self->x3474_ < 20) {
            self->mTurns[i][15].z -= 16;
            self->mTurns[i][16].z -= 16;
        }
        if (self->x3474_ < 0) {
            self->x3474_ = RandomUnsigned(0x200) + 0x200;
            fn_7F43F738(self, 28, i);
        }
    }
}

/* Something startles it: a sign over its head for a moment, then it is angry. */
void fn_7F447788(WolfDogs* self, s32 i) {
    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        self->mFrames[i] = 0;
        self->mBreaths[i] = 5;
        fn_7F22DA88(self->mSigns[i], 0xA000800D);
    case 1:
        if (self->mFrames[i]++ >= 12) {
            fn_7F22DA88(self->mSigns[i], 3);
            self->mSteps[i] = 5;
        }
        break;
    case 5:
        self->mBreaths[i] = 1;
        fn_7F22DA88(self->mSigns[i], 0xC0000000);
        fn_7F441228(self, 2, 40, i);
        self->mIsAngry = 1;
        self->mActs[i] = 6;
        self->mSteps[i] = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}

/* It runs away from Snake, by one of the holes in the walls, and comes out somewhere else. */
void fn_7F447888(WolfDogs* self, s32 i) {
    Control* control = &self->mControls[i].mControl;
    u32 map = control->mMap;
    Vec4 snake, way, toSnake;
    Angles turn, from, to;
    MapZone* zone;
    s32 place, length;
    Vec4* goal;

    switch (self->mSteps[i]) {
    case 0:
        self->mSteps[i] = 1;
        fn_7F43F738(self, 28, i);
        self->x31cc_ = -1;
        if (self->x31b8_ == 1 && control->mPosition.z < 2000.0f && control->mPosition.x > 6000.0f) {
            fn_7F441708(self, 5, 0);
            self->mIsAngry = 0;
            self->x31ac_ = 0;
        } else if (self->x31b8_ != 1 && control->mPosition.z < 2000.0f && control->mPosition.x < 6000.0f) {
            fn_7F441708(self, 3, 0);
            self->mIsAngry = 0;
            self->x31ac_ = 0;
        }
    case 1:
        if (control->mPosition.z > 2000.0f && SNAKE_X >= -2800) {
            self->x34d4_[i].x = -7000.0f;
            self->x34d4_[i].y = 0.0f;
            self->x34d4_[i].z = 5500.0f;
            self->mSteps[i] = 5;
        } else if (control->mPosition.z > 2000.0f && SNAKE_X < -2800) {
            self->x34d4_[i].x = -7000.0f;
            self->x34d4_[i].y = 0.0f;
            self->x34d4_[i].z = 5500.0f;
            self->mSteps[i] = 14;
        } else if (control->mPosition.z <= 2000.0f && SNAKE_X < -2800) {
            self->x34d4_[i].x = 2000.0f;
            self->x34d4_[i].y = 0.0f;
            self->x34d4_[i].z = -5000.0f;
            self->mSteps[i] = 5;
        } else {
            self->x34d4_[i].x = -6000.0f;
            self->x34d4_[i].y = 0.0f;
            self->x34d4_[i].z = -5000.0f;
            self->mSteps[i] = 5;
        }
    case 5:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        goal = &self->x34d4_[i];
        self->mSnakePlace = fn_7F1025F8(map, goal, -1);
        place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        VecSubtract(goal, &control->mPosition, &way);
        length = VecLength(&way);
        snake.x = gState->mPlace[0];
        snake.y = gState->mPlace[1];
        snake.z = gState->mPlace[2];
        VecSubtract(&snake, &control->mPosition, &toSnake);
        if ((s32)VecLength(&toSnake) > 4000) {
            self->mIsAngry = 0;
            self->x31ac_ = 0;
        }
        if (length < 1000) {
            if (self->x31b8_ != 1) {
                fn_7F441708(self, 3, 0);
                self->mControls[i].mControl.mPosition.x = -9000.0f;
                self->mControls[i].mControl.mPosition.z = -750.0f;
            } else {
                fn_7F441708(self, 5, 0);
                self->mControls[i].mControl.mPosition.x = 8500.0f;
                self->mControls[i].mControl.mPosition.z = -50.0f;
            }
            self->mIsAngry = 0;
            self->x31ac_ = 0;
        } else {
            if (self->mFrames[i] % 16 == 0) {
                fn_7F43D6D0(self, i, &control->mPosition, 0x7CB, 0);
            }
            fn_7F44112C(self, 0, 5, i);
        }
        break;
    case 14:
        self->mPlaces[i] = fn_7F1025F8(map, &control->mPosition, self->mPlaces[i]);
        goal = &self->x34d4_[i];
        self->mSnakePlace = fn_7F1025F8(map, goal, -1);
        place = fn_7F1029CC(self->mPlaces[i], self->mSnakePlace, &control->mPosition);
        zone = ZoneAt(PlaceMap(place), PlaceZone(place));
        SET_SHORTS(to, zone);
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &turn);
        turn.x = 0;
        fn_7F43D888(&control->mTurn, &turn, 16);
        VecSubtract(goal, &control->mPosition, &way);
        if ((s32)VecLength(&way) < 1000) {
            self->mSteps[i] = 15;
        }
        break;
    case 15:
        self->mSteps[i] = 37;
        to.x = i * 300 - 10600;
        to.y = 0;
        to.z = -400;
        SET_SHORTS(from, &control->mPosition);
        fn_7F440300(&from, &to, &control->mTurn);
        control->mRotation = control->mTurn;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B8, 0);
    case 37:
        control->x38_[0] = 250.0f;
        fn_7F44112C(self, 5, 17, i);
        break;
    case 17:
        control->x38_[0] = 500.0f;
        fn_7F43D6D0(self, i, &control->mPosition, 0x7B6, 0);
        if (self->x31b8_ != 1) {
            fn_7F441708(self, 3, 0);
        } else {
            fn_7F441708(self, 5, 0);
        }
        self->mIsAngry = 0;
        self->x31ac_ = 0;
        fn_7F43FCAC(self, i);
        break;
    }
}
