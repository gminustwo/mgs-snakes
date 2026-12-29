#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Game/ScreenHaze.h"

/* Gives the screen's haze (Game/ScreenHaze.c) a puff every now and then, for as long as a message says. */

typedef struct HazeSource {
    Actor mActor;                   /* 0x00 */
    s32 mIsOn;                      /* 0x30 */
    s32 mWait;                      /* 0x34  between two puffs, 1/300 s, and up to a tenth more or less */
    f32 mLeft;                      /* 0x38  until the next one */
    Matrix mAt;                     /* 0x3C */
    f32 mTime;                      /* 0x7C  until it stops */
    s32 mLife;                      /* 0x80  of a puff */
    f32 mRise;                      /* 0x84 */
    f32 mSize;                      /* 0x88 */
    f32 x8c;                        /* 0x8C  nobody here reads it */
} HazeSource;
CHECK_SIZEOF(HazeSource, 0x90);

static s32 HazeSourceStart(HazeSource* self, s32 life, s32 time, f32 rise, f32 size, f32 x8c) {
    self->mTime = time;
    self->mLife = life;
    self->mRise = rise;
    self->mSize = size;
    self->x8c = x8c;
    self->mLeft = 0.0f;
    return 0;
}

static void HazeSourceUpdate(HazeSource* self) {
    ScreenHaze* haze = ScreenHazeGet();
    Vec4 at;                        /* its w is never set */

    if (self->mIsOn && haze != NULL) {
        at.x = self->mAt.mRow[3].x;
        at.y = self->mAt.mRow[3].y;
        at.z = self->mAt.mRow[3].z;
        if (self->mTime > 0.0f) {
            self->mLeft -= 5.0f * lbl_7F47E5D0;
            self->mTime -= 5.0f * lbl_7F47E5D0;
            if (self->mLeft <= 0.0f) {
                f32 wait = self->mWait;

                self->mLeft += 0.1f * wait * RandomBothWays() + wait;
                ScreenHazePuff(haze, &at, self->mLife, self->mRise, self->mSize);
            }
        }
    }
}

static void HazeSourceEnd(HazeSource* self) {
}

static s32 HazeSourceMessage(HazeSource* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mIsOn = 1;
        self->mWait = 50;
        HazeSourceStart(self, values[1], values[2], values[3], values[4] / 100.0f, values[5]);
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewHazeSource(const Matrix* at) {
    HazeSource* self = ActorNew(9, 0x2000, sizeof(HazeSource), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)HazeSourceUpdate, (ActorFunc)HazeSourceEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    ActorSetMessage(self, (ActorMessageFunc)HazeSourceMessage);
    return self;
}
