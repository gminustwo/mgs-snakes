#include "Engine/Refraction.h"
#include "Engine/System.h"
#include "Game/Effects.h"
#include "Game/SceneFx.h"

/* Optical camouflage in a cutscene: sparks between parts of the body, the camouflage flickers, and it fades. */
typedef struct SceneStealth {
    Actor mActor;                   /* 0x00 */
    Object* mObject;                /* 0x30 */
    s32 mLightTime, mLightLength;   /* 0x34  how long it flickers, 300 a second */
    s32 mTime, mLength;             /* 0x3C  of the fading */
    s32 mFrom, mTo;                 /* 0x44  0 to 255 */
    s32 mNow;                       /* 0x4C */
    Mtx mMatrix;                    /* 0x50 */
    s32 mWave;                      /* 0x80  goes up and down */
    s32 mIsUp;                      /* 0x84 */
} SceneStealth;
CHECK_SIZEOF(SceneStealth, 0x88);

/* An arc between two parts of the body. */
typedef struct StealthArc {
    s32 mFrom, mTo;                 /* 0x0 */
    s32 mSize;                      /* 0x8 */
} StealthArc;

enum { kArcs = 7 };
static StealthArc sArcs[kArcs] = {{3, 6, 20}, {7, 10, 20}, {1, 12, 200}, {0, 16, 30}, {0, 20, 30}, {0, 10, 30}, {0, 6, 30}};
static s32 sWaveStep = 10;
static s32 sWaveMost = 2048;

extern s32 lbl_805757F8;            /* 1 while the camouflage of a scene fades (a guess) */

void* fn_7F209DA0(Vec4* from, Vec4* to, s32 size, s32 r6, s32 r7, s32 frames);      /* an arc */


static void SceneStealthUpdate(SceneStealth* self) {
    if (self->mTime != self->mLength) {
        self->mTime += (gFrameTicks + 1) * 5;
        if (self->mTime >= self->mLength) {
            self->mTime = self->mLength;
        }
        FadeValue(&self->mNow, self->mFrom, self->mTo, self->mTime, self->mLength);
        RefractionSetAlpha(self->mObject, self->mNow);
    }
    if (self->mLightTime != self->mLightLength) {
        self->mLightTime += (gFrameTicks + 1) * 5;
        if (self->mLightTime >= self->mLightLength) {
            self->mLightTime = self->mLightLength;
            lbl_805757F8 = 0;
            RefractionSetAdded(self->mObject, 0);
        }
        if (self->mIsUp) {
            self->mWave += sWaveStep;
        } else {
            self->mWave -= sWaveStep;
        }
        if (self->mWave > sWaveMost) {
            self->mIsUp = 1 - self->mIsUp;
        } else if (self->mWave < -sWaveMost) {
            self->mIsUp = 1 - self->mIsUp;
        }
        PSMTXTrans(self->mMatrix, 0.0f, self->mWave, 0.0f);
        RefractionSetMatrix(self->mObject, self->mMatrix);
    }
}

static void SceneStealthEnd(SceneStealth* self) {
    lbl_805757F8 = 0;
}

static s32 SceneStealthInit(SceneStealth* self) {
    self->mTime = 0;
    self->mLength = 0;
    self->mLightTime = 0;
    self->mLightLength = 0;
    self->mWave = 0;
    self->mIsUp = 0;
    PSMTXIdentity(self->mMatrix);
    RefractionSwitchMatrix(self->mObject);
    RefractionSetMatrix(self->mObject, self->mMatrix);
    return 0;
}

/* value: the number again and 0: how long arcs run over the body, 1: how long it flickers, 2: the new alpha (0 to 127), the time it takes */
static s32 SceneStealthMessage(SceneStealth* self, s32 message, s32 value) {
    Vec4 color = {48.0f, 192.0f, 96.0f, 128.0f};
    s32* words = (s32*)value;
    s32 i;

    switch (message) {
    case 0:
        for (i = 0; i < kArcs; i++) {
            s32 from = sArcs[i].mFrom;
            s32 to = sArcs[i].mTo;

            fn_7F209DA0(&self->mObject->mParts[from].mMatrix.mRow[3],
                        &self->mObject->mParts[to].mMatrix.mRow[3], sArcs[i].mSize, 15, 0,
                        words[1] / 5);
            fn_7F1A5ECC(&self->mObject->mParts[from].mMatrix, color);
            fn_7F1A5ECC(&self->mObject->mParts[to].mMatrix, color);
        }
        break;
    case 1:
        RefractionSetAdded(self->mObject, 1);
        self->mLightTime = 0;
        self->mLightLength = words[1];
        break;
    case 2: {
        f32 part = self->mTime / self->mLength;     /* the division of integers is the game's */
        s32 from, length, to;

        to = words[1];
        to *= 2;
        if (to > 255) {
            to = 255;
        }
        from = self->mFrom + (s32)(part * (self->mTo - self->mFrom));
        length = words[2];
        if (length == 0) {
            self->mLength = 1;
        } else {
            self->mLength = length;
        }
        self->mFrom = from;
        self->mTo = to;
        self->mTime = 0;
        lbl_805757F8 = 1;
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneStealth(Object* object) {
    SceneStealth* self = ActorNew(8, 0x2000, sizeof(SceneStealth), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneStealthUpdate, (ActorFunc)SceneStealthEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mObject = object;
        if (SceneStealthInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneStealthMessage);
    }
    return self;
}
