#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/HindBoss.h"
#include "Game/HindEnding.h"
#include "Game/HindWreck.h"
#include "Game/HitEffects.h"
#include "Game/HudFlags.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/Tank.h"
#include "Game/TankCamera.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* How the Hind flies in the fight on the roof: around it, past it, hit by a missile, and the two scenes in which the camera shows the
 * missile that hits it. One function for each, chosen by mMode, with mStep for its steps. */

void* fn_7F182B74(const Matrix* at, u8* state, u32 color, u32 color2);          /* smoke until *state is 3 */
extern Camera lbl_80557810;                                                     /* the first view's, its angles are used (a guess) */

static f32 WayTo(const Vec4* from, const Vec4* to, Angles* angles) {
    Vec4 way;
    f32 distance = PSVECDistance(from, to);

    PSVECSubtract(to, from, &way);
    angles->y = YawOf((s32)way.x, (s32)way.z) & 0xFFF;
    angles->x = YawOf((s32)distance, (s32)way.y) & 0xFFF;
    angles->z = 0;
    return distance;
}

static void NoListener(Angles* place, s32* yaw) {
}

void HindSoundFrom(s32 distance, Angles* way, s32 sound) {
    Vec4 at;
    Angles angles;
    s32 pan, volume;

    at.x = way->x;
    at.y = way->y;
    at.z = way->z;
    if ((gSnakeStatus & 0x40000000000LL) == 0 && (gGameStatus & 0x40) == 0 && FirstPersonFlag[0] == 0) {
        WayTo(&gSnakePosition, &at, &angles);
        angles.y -= lbl_80557810.mAngles.y - 0x400;
    } else {
        Vec4 from;
        Angles place;
        s32 yaw;

        NoListener(&place, &yaw);           /* the game's mistake: neither is set */
        from.x = place.x;
        from.y = place.y;
        from.z = place.z;
        WayTo(&from, &at, &angles);
        angles.y -= yaw - 0x400;
    }
    angles.y &= 0xFFF;
    pan = AngleCos(angles.y) * 31 / 4096;
    if (pan < 0) {
        pan += 0xFF;
    }
    volume = 63;
    if (distance > 4000) {
        volume = 63 - (distance - 4000) * 63 / 8000;
    }
    if (volume < 20) {
        volume = 20;
    }
    SoundPlay(pan, volume, sound);
}

static void MissileSplinters(HindBoss* self) {
    Matrix matrix;
    Angles turn;
    f32 scale;

    turn.x = RandomSigned(0x200) + 0x400;
    turn.y = RandomSigned(0x200);
    turn.z = RandomSigned(0x200);
    scale = 7.0f * self->mMissileScale;
    TransformMake(&self->mMissilePlace, &turn);
    TransformTurn(&self->mMissileTurn);
    TransformGet2(&matrix);
    fn_7F078D5C(&matrix, scale);
    fn_7F1E088C(&matrix);
}

static void MissileAim(HindBoss* self) {
    f32 z = (self->mMissileEnd.z - self->mMissileFrom.z) / 2.0f;
    f32 x = (self->mMissileEnd.x - self->mMissileFrom.x) / 2.0f;

    self->mMissileTurn.y = YawOf((s32)x, (s32)z) & 0xFFF;
    self->mMissileTurn.x = (YawOf((s32)SqrtAbs(z * z + x * x),
                                  (s32)((self->mMissileEnd.y - self->mMissileFrom.y) / 2.0f)) - 0x400) & 0xFFF;
    self->mMissileTurn.z = 0;
}

void HindBossSpeak(HindBoss* self, s32 text) {
    if (self->mPlayIsOver == 1) {
        return;
    }
    if (text < 0 || (u32)text > 20) {
        return;
    }
    if (fn_80051BB0(self->mVoice, 0, 0) == 0 && StreamState(self->mStream) == 3) {
        self->mVoice = fn_800501FC((u16)gHindSounds[text], 0x50, NULL, 0, 0, 0, 11, 0, 0, 0);
        if (self->mTexts[text] != 0) {
            self->mStream = StreamPlayVoice(self->mTexts[text], 0, kStreamFirst);
            if (self->mStream == -1) {
                self->mStream = StreamPlayVoice(self->mTexts[text], 0, kStreamSecond);
            }
        }
    }
}

static void HindMissAim(HindBoss* self) {
    self->mAimStep.x = RandomSigned(0x80);
    self->mAimStep.y = RandomSigned(0x80);
    self->mAimStep.z = RandomSigned(0x80);
    self->mAimOff.x = RandomSigned(0x200);
    self->mAimOff.y = RandomSigned(0x200);
    self->mAimOff.z = RandomSigned(0x200);
}

/* One n-th of the way, in whole millimeters; step: how far it went back. */
static void NumberGlide(f32* at, f32* to, f32* step, s32 n) {
    s32 next = (s32)((*at * (n - 1) + *to) / n);

    *step = *at - next;
    *at = next;
}

/* One n-th of the way, more of it in the hard games. */
static void HindGlide(Vec4* at, Vec4* to, s32 n) {
    switch (gState->mDifficulty) {
    case 10:
    case 20:
    case 30:
    default:
        n *= 2.0f;
        break;
    case 40:
    case 50:
        n *= 0.75f;
        break;
    }
    at->x = (at->x * (n - 1) + to->x) / n;
    at->y = (at->y * (n - 1) + to->y) / n;
    at->z = (at->z * (n - 1) + to->z) / n;
}

static void AnglesGlide(Angles* at, Angles* to, s32 n) {
    s16 x, y, z;

    at->x &= 0xFFF;
    at->y &= 0xFFF;
    at->z &= 0xFFF;
    to->x &= 0xFFF;
    to->y &= 0xFFF;
    to->z &= 0xFFF;
    x = to->x - at->x;
    y = to->y - at->y;
    z = to->z - at->z;
    if (x >= 0x800) {
        at->x += 0x1000;
    }
    if (y >= 0x800) {
        at->y += 0x1000;
    }
    if (z >= 0x800) {
        at->z += 0x1000;
    }
    if (x <= -0x800) {
        to->x += 0x1000;
    }
    if (y <= -0x800) {
        to->y += 0x1000;
    }
    if (z <= -0x800) {
        to->z += 0x1000;
    }
    at->y = (at->y * (n - 1) + to->y) / n;
    at->x = (at->x * 7 + to->x) / 8;
    at->z = (at->z * 7 + to->z) / 8;
}

static void HindBurn(HindBoss* self) {
    Vec4 at;

    at.x = self->mScale * RandomSigned(0x800);
    at.y = self->mScale * RandomSigned(0x800);
    at.z = self->mScale * RandomSigned(0x1000);
    TransformMake(&lbl_7F493220, &self->mControl.mRotation);
    TransformPoints(&at, &at, 1);
    VecAdd(&at, &self->mMiddle, &at);
    if ((RandomSigned(8) & 7) == 0) {
        u16 sound = fn_8004F994(0x7E4, 0, NULL, 0, 0);
        u8 volume = VolumeByDistance(&self->mControl.mPosition, 30, 99, 20000, 64000);

        fn_80052050(volume);
        fn_80050158(sound, volume, &self->mControl.mPosition, 2, 0, 0);
        fn_7F23ADAC(&at, 0, 5000, 7500, 5000, 0, 9, 9);
    }
}

#define SPEAK(n)                                                          \
    if (self->mTexts[n] != 0 && StreamPlayVoice(self->mTexts[n], 0, kStreamFirst) == -1) { \
        StreamPlayVoice(self->mTexts[n], 0, kStreamSecond);               \
    }

/* Snake's hands are empty while the missile is shown: no goggles, no Stinger or Nikita (guesses). */
#define HANDS_EMPTY()                        \
    self->mItem = gState->mItem;             \
    self->mWeapon = gState->mWeapon;         \
    switch (gState->mItem) {                 \
    case 12:                                 \
    case 13:                                 \
    case 14:                                 \
    case 15:                                 \
        gState->mItem = 0;                   \
        break;                               \
    }                                        \
    switch (gState->mWeapon) {               \
    case 4:                                  \
    case 7:                                  \
        gState->mWeapon = 0;                 \
        break;                               \
    }

#define HANDS_BACK()                         \
    HudFlagsClear(0x3F);                     \
    fn_7F02D178(1);                          \
    if (self->xb80_ != NULL) {               \
        ActorEnd(self->xb80_);               \
        self->xb80_ = NULL;                  \
    }                                        \
    switch (self->mWeapon) {                 \
    case 4:                                  \
    case 7:                                  \
        gState->mWeapon = self->mWeapon;     \
        break;                               \
    }                                        \
    switch (self->mItem) {                   \
    case 12:                                 \
    case 13:                                 \
    case 14:                                 \
    case 15:                                 \
        gState->mItem = self->mItem;         \
        break;                               \
    }

/* a new Vec4 ahead of the missile, turned as it is */
#define MISSILE_STEP(length)                 \
    Vec4 step;                               \
    Angles turn;                             \
                                             \
    step.x = 0.0f;                           \
    step.y = 0.0f;                           \
    step.z = length;                         \
    turn = self->mMissileTurn;               \
    TransformMake(&lbl_7F493220, &turn);     \
    TransformPoints(&step, &step, 1)

#define MISSILE_FLY()                                \
    self->mMissileBefore2 = self->mMissileBefore;    \
    self->mMissileBefore = self->mMissilePlace;      \
    self->mMissileFrom.x += step.x;                  \
    self->mMissileFrom.y += step.y;                  \
    self->mMissileFrom.z += step.z

#define MISSILE_SMOKE()                                                              \
    if (self->mTime & 1) {                                                           \
        self->mSmokeState[self->mSmokeNext] = 3;                                     \
        self->mSmokeTime[self->mSmokeNext] = 5;                                      \
        self->mSmokeMatrix[self->mSmokeNext] = matrix;                               \
        fn_7F182B74(&self->mSmokeMatrix[self->mSmokeNext], &self->mSmokeState[self->mSmokeNext], 0xD10404EF, 0xBE813AEF); \
        self->mSmokeNext++;                                                          \
    }                                                                                \
    if (self->mSmokeNext > 4) {                                                      \
        self->mSmokeNext = 0;                                                        \
    }

#define PLACE(v, px, py, pz) \
    v.x = px;                \
    v.y = py;                \
    v.z = pz

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

/* The first scene: a missile is shown that does not finish it. */
static void HindFlyHurt(HindBoss* self) {
    Matrix matrix;
    Vec4 way;
    s32 distance;
    s32 i;

    for (i = 0; i < 15; i++) {
        if (self->mSmokeTime[i] == 0) {
            self->mSmokeState[i] = 3;
        } else {
            self->mSmokeTime[i]--;
        }
    }
    distance = (s32)PSVECDistance(&self->mMissileEnd, &self->mMissilePlace);
    switch (self->mStep) {
    case 0:
        self->mSmokeNext = 0;
        memset(self->mSmokeTime, 0, 15);
        self->mTime = 150;
        self->mStep = 1;
        /* fall through */
    case 1:
        {
            Vec4 to;
            Angles turn;

            PLACE(way, 0.0f, 0.0f, 4096.0f);
            turn.x = 0;
            turn.y = self->mControl.mRotation.y;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            self->mGoalEnd.x += way.x;
            self->mGoalEnd.y = 30000.0f;
            self->mGoalEnd.z += way.z;
            PLACE(to, 130000.0f, 30000.0f, 20000.0f);
            HindGlide(&self->mGoalEnd, &to, 0x40);
            self->mLook = self->mGoalEnd;
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
            if (self->mTime < 0) {
                self->mTime = 150;
                self->mStep = 2;
                PLACE(self->mGoalEnd, 130000.0f, 23000.0f, 20000.0f);
            }
            break;
        }
    case 2:
        if (self->mTime < 0) {
            self->mStep = 17;
            self->mTime = 90;
            PLACE(self->mGoalEnd, 130000.0f, 23000.0f, 20000.0f);
        }
        HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
        self->mLook = self->mGoal;
        break;
    case 17:
        if (self->mTime > 1) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
        } else if (self->mTime > 0) {
            HANDS_EMPTY();
        } else if (gState->mLife != 0 && gPlayStopWait == 0) {
            SoundPlay(0, 63, 0x7E3);
            SPEAK(20);
            HudFlagsSet(0x3F);
            fn_7F02D178(0);
            self->mMissileView = 11;
            self->mStep = 18;
            self->mTime = 90;
            PLACE(self->mGoalEnd, 10000.0f, 23000.0f, -8000.0f);
            self->mGoal = self->mGoalEnd;
            self->mPlace = self->mGoal;
        } else {
            self->mMissileView = 0;
        }
        break;
    case 18:
        PLACE(self->mGoalEnd, 10000.0f, 23000.0f, -4000.0f);
        self->mGoal = self->mGoalEnd;
        self->mPlace = self->mGoal;
        self->mLook = ViewCamera(0)->mEye;
        gHindLight = 4.0f;
        self->mMissileView = 11;
        self->mMissileFrom = self->mPlace;
        self->mMissileFrom.x += 2000.0f;
        self->mMissileFrom.y -= 4000.0f;
        self->mMissileFrom.z += 4000.0f;
        self->mMissileTurn = self->mControl.mRotation;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x100);
        } else {
            self->mGoalEnd.x += 3000.0f;
            self->mGoalEnd.y += 3000.0f;
            self->mGoalEnd.z -= 10000.0f;
            SoundPlay(0, 63, 0x4C);
            SoundPlay(0, 63, 0x4D);
            self->mStep = 21;
            self->mTime = 70;
        }
        break;
    case 21:
        HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        self->mLook = ViewCamera(0)->mEye;
        self->mMissileView = 11;
        if (self->mTime > 0) {
            MISSILE_STEP(1000.0f);
            TransformGet2(&matrix);
            self->mMissileFrom.x += step.x;
            self->mMissileFrom.y += step.y;
            self->mMissileFrom.z += step.z;
            matrix.mRow[3].x = self->mMissileFrom.x;
            matrix.mRow[3].y = self->mMissileFrom.y;
            matrix.mRow[3].z = self->mMissileFrom.z;
            matrix.mRow[3].w = 1.0f;
            way = self->mMissilePlace;
            way.x += RandomSigned(0x100);
            way.y += RandomSigned(0x100);
            way.z += RandomSigned(0x100);
            MissileSplinters(self);
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x100);
            MISSILE_SMOKE();
        } else {
            HANDS_BACK();
            self->mMissileView = 0;
            PLACE(self->mGoalEnd, 130000.0f, 25000.0f, 15000.0f);
            self->mGoal = self->mGoalEnd;
            self->mPlace = self->mGoal;
            self->mStep = 5;
            self->mTime = 30;
            self->mMissileFrom = self->mPlace;
            self->mMissileFrom.x += 2000.0f;
            self->mMissileFrom.y -= 4000.0f;
            self->mMissileFrom.z += 4000.0f;
            PLACE(self->mMissileEnd, 4000.0f, 2000.0f, 6500.0f);
            MissileAim(self);
            gHindLight = 2.0f;
            for (i = 0; i < 15; i++) {
                self->mSmokeState[i] = 3;
                self->mSmokeTime[i] = 0;
            }
        }
        break;
    case 5:
        if (self->mTime > 0) {
            self->mMissileShown = 1;
            self->mMissileFrom = self->mPlace;
            MissileAim(self);
        } else {
            self->mStep = 6;
            self->mTime = 300;
            self->mCount = 44;
            self->mTime2 = self->mCount;
        }
        break;
    case 6:
        if (gFrames % 15 == 0) {
            SoundPlay(0, 63, 0x4F);
        }
        if (self->mTime > 0) {
            if (self->mTime2 > 0) {
                self->mTime2--;
            } else {
                self->mCount--;
                if (self->mCount < 1) {
                    self->mCount = 1;
                }
                self->mTime2 = self->mCount;
            }
            MissileAim(self);
            {
                MISSILE_STEP(310.0f);
                MISSILE_FLY();
            }
        } else {
            self->mStep = 7;
            self->mTime = 10000;
        }
        break;
    case 7:
        if (distance > 2500) {
            SoundPlay(0, 63, 0x4F);
            MissileAim(self);
            {
                MISSILE_STEP(310.0f);
                MISSILE_FLY();
            }
        } else {
            self->mShake = 0xFF;
            gPadMotors2[0] = self->mShake;
            self->mStep = 8;
            self->mTime = 50;
            self->mHitPlace = self->mMissileEnd;
            self->mMissileShown = 2;
            fn_800501FC(0x1F3, 0x50, NULL, 0, 0, 0, 11, 0, 0, 0);
            HindEndingStart();
        }
        break;
    case 8:
        if (self->mTime > 0) {
            MissileAim(self);
            self->mHitPlace.x -= 200.0f;
            RandomSigned(0x1000);
            RandomSigned(0x1000);
            TargetSetPlace(&self->mBlast, &self->mHitPlace, gCurrentMap);
            self->mShake -= 8;
            if (self->mShake < 0) {
                self->mShake = RandomUnsigned(0x80) + 0x80;
            }
        } else {
            self->x1580_ = 300;
            self->mEnding = kHindFights;
            self->mMode = 0;
            self->mStep = 0;
        }
        break;
    }
}

/* The second one: it is hit for the last time. */
static void HindFlyBeaten(HindBoss* self) {
    Matrix splinters;
    Matrix matrix;
    Vec4 way;
    Vec4 at;
    Angles angles;
    s32 distance = (s32)PSVECDistance(&self->mMissileEnd, &self->mMissilePlace);

    if (gFrames % 4 == 0) {
        HindBurn(self);
    }
    switch (self->mStep) {
    case 0:
        self->mGoalEnd.y = 23000.0f;
        HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        if (self->mGoal.y < 10000.0f) {
            self->mStep = 0;
        } else {
            self->mTime = 150;
            self->mStep = 1;
        }
        /* fall through */
    case 1:
        {
            Vec4 to;
            Angles turn;

            PLACE(way, 0.0f, 0.0f, 4096.0f);
            turn.x = 0;
            turn.y = self->mControl.mRotation.y;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            self->mGoalEnd.x += way.x;
            self->mGoalEnd.y = 30000.0f;
            self->mGoalEnd.z += way.z;
            PLACE(to, 100000.0f, 30000.0f, 25000.0f);
            HindGlide(&self->mGoalEnd, &to, 0x40);
            self->mLook = self->mGoalEnd;
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
            if (self->mTime < 0) {
                self->mTime = 150;
                self->mStep = 2;
                PLACE(self->mGoalEnd, 100000.0f, 23000.0f, 20000.0f);
            }
            break;
        }
    case 2:
        if (self->mTime < 0) {
            self->mStep = 17;
            self->mTime = 90;
            PLACE(self->mGoalEnd, 100000.0f, 23000.0f, 20000.0f);
        }
        HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
        self->mLook = self->mGoal;
        break;
    case 17:
        if (self->mTime > 1) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
        } else if (self->mTime > 0) {
            HANDS_EMPTY();
        } else if (gState->mLife != 0 && gPlayStopWait == 0) {
            HindBossSpeak(self, 26);        /* the game's mistake: there is no such text */
            HudFlagsSet(0x3F);
            fn_7F02D178(0);
            self->mMissileView = 12;
            self->mStep = 18;
            self->mTime = 90;
            PLACE(self->mGoalEnd, 10000.0f, 23000.0f, -10000.0f);
            self->mGoal = self->mGoalEnd;
            self->mPlace = self->mGoal;
        } else {
            self->mMissileView = 0;
        }
        break;
    case 18:
        PLACE(self->mGoalEnd, 10000.0f, 23000.0f, -14000.0f);
        self->mGoal = self->mGoalEnd;
        self->mPlace = self->mGoal;
        self->mLook = ViewCamera(0)->mEye;
        gHindLight = 4.0f;
        if (gFrames % 16 == 0 && RandomUnsigned(4) == 0) {
            angles.x = RandomSigned(0x400);
            angles.y = RandomUnsigned(0x1000);
            angles.z = 0;
            at.x = self->mControl.mPosition.x + RandomSigned(0x1000);
            at.y = self->mControl.mPosition.y - RandomUnsigned(0x800);
            at.z = self->mControl.mPosition.z + RandomSigned(0x1000);
            TransformMake(&at, &angles);
            TransformGet(&splinters);
            fn_7F1E088C(&splinters);
        }
        self->mMissileView = 12;
        self->mMissileFrom = self->mPlace;
        self->mMissileFrom.x += 2000.0f;
        self->mMissileFrom.y -= 4000.0f;
        self->mMissileFrom.z -= 4000.0f;
        self->mMissileTurn = self->mControl.mRotation;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x100);
        } else {
            self->mGoalEnd.x += 3000.0f;
            self->mGoalEnd.y += 3000.0f;
            self->mGoalEnd.z += 10000.0f;
            SoundPlay(0, 63, 0x4C);
            SoundPlay(0, 63, 0x4D);
            self->mStep = 21;
            self->mTime = 40;
        }
        break;
    case 21:
        HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        if (gFrames % 16 == 0 && RandomUnsigned(4) == 0) {
            angles.x = RandomSigned(0x400);
            angles.y = RandomUnsigned(0x1000);
            angles.z = 0;
            at.x = self->mControl.mPosition.x + RandomSigned(0x1000);
            at.y = self->mControl.mPosition.y - RandomUnsigned(0x800);
            at.z = self->mControl.mPosition.z + RandomSigned(0x1000);
            TransformMake(&at, &angles);
            TransformGet(&splinters);
            fn_7F1E088C(&splinters);
        }
        self->mLook = ViewCamera(0)->mEye;
        self->mMissileView = 12;
        if (self->mTime > 0) {
            MISSILE_STEP(1000.0f);
            self->mMissileFrom.x += step.x;
            self->mMissileFrom.y += step.y;
            self->mMissileFrom.z += step.z;
            TransformGet2(&matrix);
            matrix.mRow[3].x = self->mMissileFrom.x;
            matrix.mRow[3].y = self->mMissileFrom.y;
            matrix.mRow[3].z = self->mMissileFrom.z;
            matrix.mRow[3].w = 1.0f;
            way = self->mMissilePlace;
            way.x += RandomSigned(0x100);
            way.y += RandomSigned(0x100);
            way.z += RandomSigned(0x100);
            MissileSplinters(self);
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x100);
            MISSILE_SMOKE();
        } else {
            HANDS_BACK();
            self->mTargets[0].mFlags &= ~0x200;
            self->mTargets[1].mFlags &= ~0x200;
            self->mTargets[2].mFlags &= ~0x200;
            self->mMissileView = 0;
            PLACE(self->mGoalEnd, 100000.0f, 25000.0f, 7000.0f);
            self->mGoal = self->mGoalEnd;
            self->mPlace = self->mGoal;
            self->mStep = 5;
            self->mTime = 30;
            self->mMissileFrom = self->mPlace;
            self->mMissileFrom.x += 2000.0f;
            self->mMissileFrom.y -= 4000.0f;
            self->mMissileFrom.z -= 4000.0f;
            PLACE(self->mMissileEnd, 5000.0f, 500.0f, -3000.0f);
            MissileAim(self);
        }
        break;
    case 5:
        if (self->mTime > 0) {
            self->mMissileShown = 1;
            self->mMissileFrom = self->mPlace;
            MissileAim(self);
        } else {
            self->mStep = 6;
            self->mTime = 300;
            self->mCount = 44;
            self->mTime2 = self->mCount;
        }
        break;
    case 6:
        if (gFrames % 15 == 0) {
            SoundPlay(0, 63, 0x4F);
        }
        if (self->mTime > 0) {
            if (self->mTime2 > 0) {
                self->mTime2--;
            } else {
                self->mCount--;
                if (self->mCount < 1) {
                    self->mCount = 1;
                }
                self->mTime2 = self->mCount;
            }
            MissileAim(self);
            {
                MISSILE_STEP(310.0f);
                MISSILE_FLY();
            }
        } else {
            self->mStep = 7;
            self->mTime = 10000;
        }
        break;
    case 7:
        if (distance > 3000) {
            SoundPlay(0, 63, 0x4F);
            MissileAim(self);
            {
                MISSILE_STEP(310.0f);
                MISSILE_FLY();
            }
        } else {
            fn_800501FC(0x1F3, 0x50, NULL, 0, 0, 0, 11, 0, 0, 0);
            HindWreckStart();
            self->mMissileShown = 4;
            self->mStep = 8;
            self->mTime = 100;
            self->mHitPlace = self->mMissileEnd;
        }
        break;
    case 8:
        if (self->mTime > 0) {
            MissileAim(self);
            self->mHitPlace.x -= 200.0f;
            RandomSigned(0x1000);
            RandomSigned(0x1000);
            TargetSetPlace(&self->mBlast, &self->mHitPlace, gCurrentMap);
            self->mShake -= 8;
            if (self->mShake < 0) {
                self->mShake = RandomUnsigned(0x80) + 0x80;
            }
        } else {
            self->mStep = 9;
            self->mTime = 120;
        }
        break;
    case 9:
        if (self->mTime > 0) {
            self->mTime--;
        } else if (gState->mLife != 0 && gPlayStopWait == 0) {
            self->mEnding = kHindIsGone;
            self->x1580_ = 300;
        }
        break;
    }
    self->mGoalEnd.x += AngleSin(gFrames * 362) / 4;
    self->mGoalEnd.y += AngleSin(gFrames * 232) / 16;
    self->mGoalEnd.z += AngleSin(gFrames * 292) / 4;
}

/* Mode 4: thrown about by a hit. */
static void HindFlyHit(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        if (self->mLife > self->mLifeMost * 7 / 8) {
            self->xc18_ = 30;
            self->xc1c_ = RandomUnsigned(0x1000) % 2 + 130;
        }
        self->mSaidHit++;
        if (self->mLife > self->mLifeMost * 2 / 3) {
            switch (self->mSaidHit % 6) {
            case 0:
                HindBossSpeak(self, 1);
                break;
            case 1:
                HindBossSpeak(self, 6);
                break;
            case 2:
                HindBossSpeak(self, 0);
                break;
            case 3:
                HindBossSpeak(self, 4);
                break;
            case 4:
                HindBossSpeak(self, 6);
                break;
            case 5:
                HindBossSpeak(self, 4);
                break;
            }
        } else if (self->mLife > self->mLifeMost / 4) {
            switch (self->mSaidHit % 2) {
            case 0:
                HindBossSpeak(self, 5);
                break;
            case 1:
                HindBossSpeak(self, 4);
                break;
            }
        } else {
            switch (self->mSaidHit % 3) {
            case 0:
                HindBossSpeak(self, 6);
                break;
            case 1:
                HindBossSpeak(self, 4);
                break;
            case 2:
                HindBossSpeak(self, 7);
                break;
            }
        }
        self->mStep = 4;
        self->mTime = RandomUnsigned(16) + 32;
        self->xb70_ = 1;
        {
            f32 x, y, z;

            x = (RandomUnsigned(2) * 2 - 1) * (RandomUnsigned(0x1000) + 10000);
            y = -1000 - RandomUnsigned(0x1000);
            z = (RandomUnsigned(2) * 2 - 1) * (RandomUnsigned(0x1000) + 10000);
            self->mGoalEnd.x += x;
            self->mGoalEnd.y += y;
            self->mGoalEnd.z += z;
        }
        self->mAngle += RandomSigned(0x100);
        if (self->x1574_ != 0) {
            self->x1580_ = 150;
        }
        /* fall through */
    case 4:
        if (self->mTime > 0) {
            f32 x, z;

            x = self->mGoalEnd.x - self->mGoal.x;
            z = self->mGoalEnd.z - self->mGoal.z;
            SqrtAbs(x * x + z * z);
            HindGlide(&self->mGoalEnd, &self->mGoal, 0x20);
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        } else {
            self->mStep = 5;
            self->mTime = RandomUnsigned(16) + 32;
            self->mGoalEnd = self->mPlace;
        }
        break;
    case 5:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else {
            self->mWasHit = 0;
            if (self->mMode == 2) {
                self->mStep = 6;
                self->mTime = 0;
            } else if (self->mModeBefore == 1 && self->mStepBefore == 5) {
                self->mMode = self->mModeBefore;
                self->mStep = self->mStepBefore;
                self->mTime = 5;
            } else {
                self->mMode = self->mModeBefore;
                self->mStep = 0;
            }
        }
        break;
    }
}

/* Mode 2: shoots its gun at Snake from one side, then flies over him to the other. */
static void HindFlyPast(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 4;
        self->mTime = RandomUnsigned(16) + 30;
        if (self->mGoalEnd.z < 4000.0f || self->mControl.mPosition.z < 4000.0f) {
            self->mGoalEnd.y = 10000.0f;
        } else {
            self->mGoalEnd.y = (13000.0f + self->mGoalEnd.y) / 2.0f;
        }
        /* fall through */
    case 4:
        self->x850_ = 1;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else {
            self->mStep = 5;
            self->mTime = RandomUnsigned(16) + 20;
            self->mCount = RandomUnsigned(2);
            self->mGoalEnd.x = AngleCos(self->mAngle) * 25000 / 4096 + 9000;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 25000 / 4096 + 9000;
            if (self->mGoalEnd.z < 4000.0f || self->mControl.mPosition.z < 4000.0f) {
                self->mGoalEnd.y = (5000.0f + self->mGoalEnd.y) / 2.0f;
            } else {
                self->mGoalEnd.y = (13000.0f + self->mGoalEnd.y) / 2.0f;
            }
            HindMissAim(self);
        }
        break;
    case 5:
        if (self->mTime < 10) {
            self->x850_ = 1;
        }
        self->mLook.x = gSnakePosition.x + self->mAimOff.x + self->mAimStep.x * self->mTime;
        self->mLook.y = gSnakePosition.y + self->mAimOff.y + self->mAimStep.y * self->mTime;
        self->mLook.z = gSnakePosition.z + self->mAimOff.z + self->mAimStep.z * self->mTime;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else if (self->mCount > 0) {
            self->mCount--;
            self->mStep = 5;
            self->mTime = RandomUnsigned(16) + 40;
            if (RandomUnsigned(2) != 0) {
                self->mAngle = self->mAngle + 0x100 + RandomUnsigned(0x40);
            } else {
                self->mAngle = self->mAngle - 0x100 - RandomUnsigned(0x40);
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 25000 / 4096;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 25000 / 4096;
            if (self->mGoalEnd.z < 4000.0f || self->mControl.mPosition.z < 4000.0f) {
                self->mGoalEnd.y = (8000.0f + self->mGoalEnd.y) / 2.0f;
            } else {
                self->mGoalEnd.y = (15000.0f + self->mGoalEnd.y) / 2.0f;
            }
            HindMissAim(self);
        } else {
            self->mStep = 6;
            self->mTime = RandomUnsigned(16) + 16;
        }
        break;
    case 6:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        } else {
            self->mPassing = 1;
            self->mStep = 7;
            self->mTime = RandomUnsigned(0x20) + 70;
            self->mAngle += 0x800;
            self->mGoalEnd.x = AngleCos(self->mAngle) * 25000 / 4096 + 9000;
            self->mGoalEnd.y = 13000.0f;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 25000 / 4096 + 9000;
        }
        break;
    case 7:
        self->x850_ = 1;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        } else {
            self->mMode = 1;
            self->mStep = 0;
        }
        break;
    }
}

/* Mode 1: around the roof with its missiles, then it comes near. */
static void HindFlyMissiles(HindBoss* self) {
    s32 turn, angle, text;

    switch (self->mStep) {
    case 0:
        self->mStep = 4;
        self->mTime = 20;
        self->mGoalEnd = self->mPlace;
        self->mGoalEnd.y = 10000.0f;
        self->mTurnsOn = RandomUnsigned(2);
        /* fall through */
    case 4:
        self->x850_ = 1;
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else {
            self->mAngle &= 0xFFF;
            if (self->mAngle > 0x100 && self->mAngle < 0x700) {
                self->mStep = 4;
                self->mTime = 2;
                switch (gState->mDifficulty) {
                case 10:
                case 20:
                case 30:
                default:
                    turn = 8;
                    break;
                case 40:
                    turn = 16;
                    break;
                case 50:
                    turn = 16;
                    break;
                }
                if (self->mAngle < 0x400) {
                    self->mAngle -= turn;
                } else {
                    self->mAngle += turn;
                }
                self->mGoalEnd.y = 13000.0f;
            } else {
                self->mStep = 5;
                switch (gState->mDifficulty) {
                case 10:
                case 20:
                case 30:
                default:
                    self->mTime = RandomUnsigned(0x20) + 70;
                    self->mCount = RandomUnsigned(4) * 4 + 4;
                    break;
                case 40:
                    self->mTime = RandomUnsigned(16) + 20;
                    self->mCount = RandomUnsigned(2) + 3;
                    break;
                case 50:
                    self->mTime = RandomUnsigned(16) + 20;
                    self->mCount = RandomUnsigned(2) + 2;
                    break;
                }
                self->mGoalEnd.y = 13000.0f;
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 8;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 8;
        }
        break;
    case 5:
        if (self->mTime > 0) {
            switch (gState->mDifficulty) {
            case 10:
            case 20:
            case 30:
            default:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
                break;
            case 40:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
                break;
            case 50:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
                break;
            }
        } else if (self->mCount > 0) {
            self->mCount--;
            self->mStep = 5;
            switch (gState->mDifficulty) {
            case 10:
            case 20:
            case 30:
            default:
                self->mTime = RandomUnsigned(0x20) + 30;
                break;
            case 40:
                self->mTime = RandomUnsigned(16) + 20;
                break;
            case 50:
                self->mTime = RandomUnsigned(16) + 20;
                break;
            }
            if (self->mAngle > 0x100 && self->mAngle < 0x700) {
                if (self->mAngle > 0x400) {
                    self->mTurnsOn = 1;
                } else {
                    self->mTurnsOn = 0;
                }
                self->mCount = RandomUnsigned(4) * 2 + 4;
            } else if (self->mAngle > 0xA00 && self->mAngle < 0xE03) {
                if (gFrames % 64 == 0 && RandomUnsigned(2) == 0) {
                    self->mCount = RandomUnsigned(4) * 2 + 4;
                    self->mTurnsOn = 1 - self->mTurnsOn;
                }
            }
            if (self->mTurnsOn) {
                self->mAngle += 0x100;
            } else {
                self->mAngle -= 0x100;
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 30000 / 4096;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 30000 / 4096;
            self->mGoalEnd.y = (self->mGoalEnd.y - 15000.0f) / 2.0f;
        } else {
            self->mAngle &= 0xFFF;
            self->mCount = RandomUnsigned(2);
            self->mTime = RandomUnsigned(16) + 60;
            if (self->mTurnsOn) {
                self->mAngle += 0x100;
            } else {
                self->mAngle -= 0x100;
            }
            self->mStep = 6;
        }
        break;
    case 6:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else {
            self->xb74_ = 1;
            self->mStep = 7;
            self->mTime = RandomUnsigned(16) + 120;
            angle = self->mAngle;
            if (self->mTurnsOn) {
                angle += RandomUnsigned(0x100);
            } else {
                angle -= RandomUnsigned(0x100);
            }
            if (self->mAngle <= 500 || self->mAngle >= 1600) {
                self->mAngle = angle;
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 20000 / 4096;
            self->mGoalEnd.y = 10000.0f;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 20000 / 4096;
        }
        break;
    case 7:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x28);
        } else {
            self->mStep = 8;
            switch (gState->mDifficulty) {
            case 10:
            case 20:
            case 30:
            default:
                self->mTime = RandomUnsigned(8) + 32;
                self->mCount = RandomUnsigned(2) + 2;
                break;
            case 40:
                self->mTime = RandomUnsigned(8) + 32;
                self->mCount = RandomUnsigned(2) + 1;
                break;
            case 50:
                self->mTime = RandomUnsigned(4) + 32;
                self->mCount = RandomUnsigned(2) + 1;
                break;
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 25000 / 4096;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 25000 / 4096;
            self->mGoalEnd.y = (10000.0f + self->mGoalEnd.y) / 2.0f;
            text = 20;
            switch (self->mSaid++ % 2) {
            case 0:
                HindSoundFrom(0, &self->mFromListener, 0x7E2);
                text = 21;
                break;
            case 1:
                HindSoundFrom(0, &self->mFromListener, 0x7E3);
                text = 20;
                break;
            }
            SPEAK(text);
        }
        break;
    case 8:
        self->x850_ = 1;
        if (self->mTime > 0) {
            switch (gState->mDifficulty) {
            case 10:
            case 20:
            case 30:
            default:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
                break;
            case 40:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
                break;
            case 50:
                HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
                break;
            }
        } else if (self->mCount > 0) {
            self->mCount--;
            self->mStep = 8;
            self->mTime = RandomUnsigned(8) + 32;
            self->mTurnsOn = RandomUnsigned(2);
            if (self->mTurnsOn) {
                self->mAngle = self->mAngle + 0x200 - RandomSigned(0x80);
            } else {
                self->mAngle = self->mAngle - 0x200 + RandomSigned(0x80);
            }
            self->mGoalEnd.x = AngleCos(self->mAngle) * 25000 / 4096 + 5000;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 25000 / 4096 + 5000;
            if (self->mGoalEnd.z < 4000.0f) {
                self->mGoalEnd.y = (3000.0f + (10000.0f + self->mGoalEnd.y)) / 2.0f;
            } else {
                self->mGoalEnd.y = (10000.0f + self->mGoalEnd.y) / 2.0f;
            }
        } else if (self->mLife < self->mLifeMost / 5 && RandomUnsigned(4) < 3) {
            self->mStep = 5;
            self->mTime = RandomUnsigned(0x20) + 30;
            self->mCount = RandomUnsigned(4) * 4 + 4;
            self->mAngle &= 0xFFF;
            self->mAngle = self->mAngle / 512 * 512 + 256;
            self->mGoalEnd.x = AngleCos(self->mAngle) * 30000 / 4096;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 30000 / 4096;
            self->mGoalEnd.y = (10000.0f + self->mGoalEnd.y) / 2.0f;
        } else {
            self->mMode = 2;
            self->mStep = 0;
        }
        break;
    }
}

/* Mode 0, step 5: to the other side of the roof. */
static void HindGoAcross(HindBoss* self) {
    HindMissAim(self);
    self->mStep = 5;
    self->mTime = 100;
    self->mTurnsOn = RandomUnsigned(2);
    if (self->mTurnsOn) {
        self->mAngle = (self->mAngle + 0x800) & 0xFFF;
    } else {
        self->mAngle = (self->mAngle + 0x800) & 0xFFF;
    }
    if (self->mAngle > 0x100 && self->mAngle < 0x700) {
        if (self->mAngle < 0x400) {
            self->mAngle = 0x100;
        } else {
            self->mAngle = 0x700;
        }
    }
    self->mGoalEnd.x = AngleCos(self->mAngle) * 43;
    self->mGoalEnd.y = (10000.0f + self->mGoalEnd.y) / 2.0f;
    self->mGoalEnd.z = AngleSin(self->mAngle) * 43;
}

/* Mode 0, step 6: a bit further on the circle, high above. */
static void HindGoRound(HindBoss* self) {
    s32 turn;

    HindMissAim(self);
    self->mStep = 6;
    self->mTime = RandomUnsigned(8) + 16;
    switch (gState->mDifficulty) {
    case 10:
    case 20:
    case 30:
    default:
        if (self->mCount < 10 && self->mCount % 4 == 0 && RandomUnsigned(2) == 0) {
            self->mTurnsOn = 1 - self->mTurnsOn;
        }
        turn = 0x40;
        break;
    case 40:
        if ((self->mCount == 5 || self->mCount == 10) && RandomUnsigned(2) == 0) {
            self->mTurnsOn = 1 - self->mTurnsOn;
        }
        turn = 0x46;
        break;
    case 50:
        if ((self->mCount == 5 || self->mCount == 10) && RandomUnsigned(2) == 0) {
            self->mTurnsOn = 1 - self->mTurnsOn;
        }
        turn = 0x48;
        break;
    }
    if (self->mTurnsOn) {
        self->mAngle += turn;
    } else {
        self->mAngle -= turn;
    }
    self->mGoalEnd.x = (self->mCount / 2 + 29) * AngleCos(self->mAngle);
    self->mGoalEnd.y = 32000.0f;
    self->mGoalEnd.z = (self->mCount / 2 + 29) * AngleSin(self->mAngle);
}

/* Mode 0: circles high above. */
static void HindFlyRound(HindBoss* self) {
    switch (self->mStep) {
    case 0:
        self->mStep = 4;
        self->mTime = 0;
        self->mGoalEnd = self->mPlace;
        self->mGoalEnd.y = 13000.0f;
        /* fall through */
    case 4:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        } else {
            self->mStep = 7;
            self->mTime = 0;
        }
        break;
    case 5:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
            self->x850_ = 1;
        } else if (self->mLife > self->mLifeMost * 2 / 3) {
            if (AngleWay(self->mAngle, self->mControl.mTurn.y) > 0) {
                self->mTurnsOn = 1;
            } else {
                self->mTurnsOn = 0;
            }
            self->mCount = 24;
            HindGoRound(self);
        } else {
            self->mStep = 8;
            self->mTime = RandomUnsigned(16) + 32;
            self->mGoalEnd.x = AngleCos(self->mAngle) * 30000 / 4096;
            self->mGoalEnd.y = 25000.0f;
            self->mGoalEnd.z = AngleSin(self->mAngle) * 30000 / 4096;
            self->mAngle = (self->mAngle + (RandomUnsigned(2) * 2 - 1) * (RandomSigned(0x7E) + 700)) & 0xFFF;
        }
        break;
    case 6:
        if (self->mCount >= 10) {
            self->mLook = self->mGoalEnd;
        }
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x40);
        } else if (self->mCount > 0) {
            HindGoRound(self);
            self->mCount--;
        } else {
            self->mStep = 7;
            self->mTime = 10;
        }
        break;
    case 7:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x20);
        } else {
            HindGoAcross(self);
        }
        break;
    case 8:
        if (self->mTime > 0) {
            HindGlide(&self->mGoal, &self->mGoalEnd, 0x80);
        } else {
            self->mMode = 2;
            self->mStep = 0;
        }
        break;
    }
}

void HindBossFly(HindBoss* self) {
    Vec4 lean;
    Angles turn;
    Angles aim;
    Angles from = {0, 0, 0, 0};
    f32 step, up;
    s32 age, distance, change, z, x;
    Camera* camera;

    self->x850_ = 0;
    self->mAngle = (self->mAngle + 0x1000) & 0xFFF;
    self->mLook = gSnakePosition;
    self->mAge++;
    self->mTime--;
    self->mTime2--;
    if (self->mHurtTime > 0) {
        self->mHurtTime--;
    }
    if (self->mLife < self->mLifeMost / 3 && gFrames % 4 == 0) {
        HindBurn(self);
    }
    if (self->mMode != 4 && self->mEnding == kHindFights && self->mControl.mPosition.y > 9000.0f
        && (self->mHurtTime == 0 || (self->mLife <= self->mLifeMost * 2 / 3 && self->mHurtTime > 0))) {
        self->mHurtTime = -1;
        self->mEnding = kHindIsHurt;
        self->mMode = 0;
        self->mStep = 0;
    }
    switch (self->mEnding) {
    case kHindFights:
        if (self->mMode != 4 && self->mWasHit != 0) {
            self->mModeBefore = self->mMode;
            self->mStepBefore = self->mStep;
            self->mMode = 4;
            self->mStep = 0;
        }
        switch (self->mMode) {
        case 0:
            HindFlyRound(self);
            break;
        case 1:
            HindFlyMissiles(self);
            break;
        case 2:
            HindFlyPast(self);
            break;
        case 4:
            HindFlyHit(self);
            break;
        }
        break;
    case kHindIsHurt:
        switch (self->mMode) {
        case 0:
            HindFlyHurt(self);
            break;
        }
        break;
    case kHindIsBeaten:
        switch (self->mMode) {
        case 0:
            HindFlyBeaten(self);
            break;
        }
        break;
    case kHindIsGone:
        self->mEndsItself = 1;
        ActorEnd(self);
        break;
    }
    age = self->mAge;
    self->mGoal.x += AngleSin(age * 23) - AngleSin((age - 1) * 23);
    self->mGoal.z += AngleSin(age * 32) - AngleSin((age - 1) * 32);
    if (gMissilesFly & 1) {
        self->mIsLow = 1;
    } else if (self->mEnding == kHindFights && self->mGoalEnd.y > 0.0f) {
        camera = ViewCamera(0);
        if (self->mGoal.y > 20000.0f) {
            self->mGoal.y = 20000.0f;
        }
        if (camera->mEye.y < 10000.0f) {
            if (self->mIsLow == 0) {
                self->mIsLow = 1;
                self->mGoal.y += 5000.0f;
                self->mPlace.y = self->mGoal.y;
            }
            self->mGoal.y -= (self->mGoal.y - 15000.0f) / 16.0f;
        } else {
            if (self->mIsLow == 1) {
                self->mIsLow = 0;
                self->mGoal.y -= 5000.0f;
                self->mPlace.y = self->mGoal.y;
            }
            self->mGoal.y -= (self->mGoal.y - 10000.0f) / 16.0f;
        }
    }
    /* by way of an s32: more than an s16 holds is cut off, as in the game, not left to the compiler */
    if ((gSnakeStatus & 0x40000000000LL) != 0 || (gGameStatus & 0x40) != 0) {
        camera = ViewCamera(0);
        from.x = (s32)((31.0f * camera->mEye.x + self->mPlace.x) / 32.0f);
        from.y = (s32)camera->mEye.y;
        from.z = (s32)((31.0f * camera->mEye.z + self->mPlace.z) / 32.0f);
    } else {
        from.x = (s32)((31.0f * gSnakePosition.x + self->mPlace.x) / 32.0f);
        from.y = (s32)gSnakePosition.y;
        from.z = (s32)((31.0f * gSnakePosition.z + self->mPlace.z) / 32.0f);
    }
    distance = (s32)SqrtAbs(from.x * from.x + from.y * from.y + from.z * from.z);
    self->mFromListener = from;
    change = distance - self->mDistance;
    self->mDistance = distance;
    if (self->mReels) {
        NumberGlide(&self->mPlace.x, &self->mGoal.x, &step, 4);
        lean.x = step / 2.0f;
        NumberGlide(&self->mPlace.y, &self->mGoal.y, &up, 4);
        lean.y = 0.0f;
        NumberGlide(&self->mPlace.z, &self->mGoal.z, &step, 4);
        lean.z = -step / 2.0f;
    } else {
        NumberGlide(&self->mPlace.x, &self->mGoal.x, &step, 0x20);
        lean.x = step / 2.0f;
        NumberGlide(&self->mPlace.y, &self->mGoal.y, &up, 0x10);
        lean.y = 0.0f;
        NumberGlide(&self->mPlace.z, &self->mGoal.z, &step, 0x20);
        lean.z = -step / 2.0f;
    }
    if (lean.x > 128.0f) {
        lean.x = 128.0f;
    } else if (lean.x < -128.0f) {
        lean.x = -128.0f;
    }
    if (lean.z > 128.0f) {
        lean.z = 128.0f;
    } else if (lean.z < -128.0f) {
        lean.z = -128.0f;
    }
    z = (s32)((self->mLook.z - self->mPlace.z) / 2.0f);
    x = (s32)((self->mLook.x - self->mPlace.x) / 2.0f);
    turn.x = 0;
    turn.y = self->mControl.mRotation.y;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(&lean, &lean, 1);
    aim.x = lean.z;
    aim.y = YawOf(x, z) & 0xFFF;
    aim.z = lean.x;
    switch (self->mMode) {
    case 0:
        AnglesGlide(&self->mControl.mTurn, &aim, 0x40);
        break;
    case 1:
        AnglesGlide(&self->mControl.mTurn, &aim, 0x10);
        break;
    case 2:
        AnglesGlide(&self->mControl.mTurn, &aim, 0x20);
        break;
    case 4:
        switch (self->mStep) {
        case 4:
            {
                Angles to = aim;

                to.y += (self->mTime / 10 * 2 - 1) * 0x100;
                AnglesGlide(&self->mControl.mTurn, &to, 0x20);
            }
            /* fall through */
        case 5:
            {
                Angles to = aim;

                to.y -= (self->mTime / 10 * 2 - 1) * 0x80;
                AnglesGlide(&self->mControl.mTurn, &to, 0x20);
            }
            break;
        }
        break;
    }
    if (self->mReels) {
        if (gFrames % 16 == 0 || RandomUnsigned(16) == 0) {
            f32 at[4];                      /* nothing is done with it */
            s32 range = distance / 8;

            *(Vec4*)at = self->mControl.mPosition;
            at[0] += RandomUnsigned(0x8000) % range;
            at[1] += RandomUnsigned(0x8000) % range / 4;
            RandomUnsigned(0x8000);
            self->mControl.mTurn.x += RandomSigned(0x200);
            self->mControl.mTurn.y += RandomSigned(0x200);
            self->mShake = 0xFF;
        }
        self->mShake -= 8;
        AnglesGlide(&self->mControl.mTurn, &aim, 0x10);
    }
    if (self->xc18_ > 0) {
        self->xc18_--;
    }
    if (self->mIsAbove == -1) {
        self->mIsAbove = 1;
    }
    if (gState->mLife != 0 && gPlayStopWait == 0) {
        if (self->mIsAbove == 0 && self->mControl.mPosition.y > 0.0f) {
            self->mIsAbove = 1;
            self->xc00_ = 30;
        } else if (self->mIsAbove == 1 && self->mControl.mPosition.y < 0.0f) {
            Angles place;

            place.x = (s32)self->mControl.mPosition.x;
            place.y = (s32)self->mControl.mPosition.y;
            place.z = (s32)self->mControl.mPosition.z;
            HindSoundFrom(0, &place, 0x823);
            self->mIsNear = 1;
            self->mIsAbove = 0;
        }
        if (self->mControl.mPosition.y < 0.0f) {
            fn_7F24E030(1);
        } else {
            fn_7F24E030(0);
        }
    }
    if (self->mPassing == 2) {
        self->mPassing = 5;
    }
    if (self->mEnding >= kHindIsBeaten) {
        if (fn_7F0688B8() - self->mPassedAt > 11) {
            self->mPassedAt = fn_7F0688B8();
        }
    } else if (fn_7F0688B8() - self->mPassedAt > 7) {
        self->mPassedAt = fn_7F0688B8();
        switch (self->mPassing) {
        case 0:
            break;
        case 1:
            if (self->mStep < 17 && ABS(self->mPlace.x) < 10000.0f && ABS(self->mPlace.z) < 10000.0f) {
                self->mPassing = 2;
                SoundPlay(0, 63, 0x813);
            }
            break;
        case 5:
            if (change == 0) {
                self->mPassing = 0;
            }
            break;
        }
        if (self->mStep < 17) {
            f32 toX = 1749.0f - self->mControl.mPosition.x;
            f32 toZ = -3602.0f - self->mControl.mPosition.z;

            if (self->mControl.mPosition.y > 0.0f) {
                toX *= toX;
                toZ *= toZ;
                if (self->mIsNear == 0 && toX + toZ < 17000.0f * 17000.0f) {
                    self->mPassing = 2;
                    SoundPlay(0, 63, 0x813);
                    self->mIsNear = 1;
                } else if (toX + toZ > 15000.0f * 15000.0f) {
                    self->mIsNear = 0;
                }
            } else {
                self->mIsNear = 0;
            }
        } else {
            self->x1578_ = 0;
        }
    }
    if (self->xb70_ == 1) {
        self->xb70_ = 0;
    }
    if (self->xb74_ == 1) {
        self->xb74_ = 0;
        HindSoundFrom(0, &from, 0x814);
    }
    self->mRotorTurn.y -= self->mRotorSpeed;
    self->mTailRotorTurn.x -= self->mTailRotorSpeed;
}
