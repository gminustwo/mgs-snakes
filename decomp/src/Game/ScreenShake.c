#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/ScreenShake.h"

typedef struct ScreenShake {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30  frames left */
    s32 mX, mY;                     /* 0x34  how far at most, 0: not that way */
    s32 mFades;                     /* 0x3C  1 */
} ScreenShake;
CHECK_SIZEOF(ScreenShake, 0x40);

static void ScreenShakeUpdate(ScreenShake* self) {
    Vec4 shift;

    if (--self->mTime <= 0) {
        ActorEnd(self);
        return;
    }
    shift.x = self->mX > 0 ? (f32)((u32)Random() % self->mX) : 0.0f;
    if (self->mY > 0) {
        shift.y = (u32)Random() % self->mY;
    } else {
        shift.y = 0.0f;
    }
    ViewSetShift(0, &shift.x);
    if (self->mFades == 1) {
        self->mX--;
        self->mY--;
    }
}

/* A script's command: t frames, x, y, m: it fades. */
void* NewScreenShakeByScript(void) {
    ScreenShake* self = ActorNew(5, 0x2000, sizeof(ScreenShake), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScreenShakeUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mTime = ScriptNumber('t', 0);
    self->mX = ScriptNumber('x', 0);
    self->mY = ScriptNumber('y', 0);
    self->mFades = ScriptNumber('m', 0);
    return self;
}

void* fn_7F27FAF4(s32 frames, s32 x, s32 y, s32 fades) {
    ScreenShake* self = ActorNew(5, 0x2000, sizeof(ScreenShake), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScreenShakeUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mTime = frames;
    self->mX = x;
    self->mY = y;
    self->mFades = fades;
    return self;
}
