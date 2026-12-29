#include "Engine/GameState.h"
#include "Game/Effects.h"
#include "Game/LifeBar.h"
#include "Game/Motion.h"

/* Small things that several figures' actors use. */

/* Sets up somebody's life at the edge of the screen; setup NULL: nothing. */
void fn_7F0DCDF4(LifeBarSetup* setup, const char* name) {
    if (setup != NULL) {
        LifeBar* bar = setup->mBar;
        s32 level = gState->mDifficulty / 10;

        fn_7F27E314(bar, name, setup->mX, setup->mY, setup->mWidth, setup->mLife[level - 1], setup->mMaxLife[level - 1], setup->x38_, setup->x3c_,
                    setup->x40_);
        if (setup->mHasStamina) {
            fn_7F27E598(bar, setup->mStamina, setup->mMaxStamina, setup->x54_, setup->x3c_);
        }
        fn_7F27E4C4(bar, setup->mColor);
        fn_7F27E0C8(bar);
        if (setup->mShown) {
            fn_7F27E638(bar);
        } else {
            fn_7F27E648(bar);
        }
    }
}

/* Every frame. frames: how long it is still shown, 300 when a value has changed; NULL: always. */
void fn_7F0DCEC8(LifeBar* bar, s32 life, s32 stamina, s16* frames) {
    if (bar->mLife != life) {
        bar->mLife = life;
        if (frames != NULL) {
            *frames = 300;
        }
    }
    if (bar->mStamina != stamina && (bar->mFlags & 0x20)) {
        bar->mStamina = stamina;
        if (frames != NULL) {
            *frames = 300;
        }
    }
    if (frames != NULL) {
        if (*frames > 0) {
            fn_7F27E638(bar);
            (*frames)--;
        } else {
            fn_7F27E648(bar);
        }
    } else {
        fn_7F27E638(bar);
    }
}

void fn_7F0DCF70(Body* body, s32 r4, s32 r5, s32 map, f32 f1) {
    Vec4 at;

    MatrixReadPlace(&body->mObject->mParts[0].mMatrix, &at);
    fn_7F1E1F58(&at, r4, r5, f1, map);
    MatrixReadPlace(&body->mObject->mParts[2].mMatrix, &at);
    fn_7F1E1F58(&at, r4, r5, f1, map);
    MatrixReadPlace(&body->mObject->mParts[11].mMatrix, &at);
    fn_7F1E1F58(&at, r4, r5, f1, map);
}

/* His or her breath in the cold, once in each round of the motion, at three quarters of it. *isDue: not yet in this one. */
void fn_7F0DD028(Body* body, s32* isDue, Vec4* offset, s32* part) {
    MotionLayer* layer = body->mMotion->mLayers;

    if (*isDue) {
        if (layer->mTime > 3.0f * layer->mLength / 4.0f) {
            *isDue = 0;
            fn_7F20C798(&body->mObject->mParts[12].mMatrix, offset, part);
        }
    } else if (layer->mTime < 3.0f * layer->mLength / 4.0f) {
        *isDue = 1;
    }
}
