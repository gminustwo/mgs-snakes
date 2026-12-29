#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/Items.h"
#include "Game/ScriptPlace.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Runtime/String.h"

/* Small things that Snake's files share: the magazine, places from the script, the picture that trembles. */

void fn_7F28F58C(f32* y, s16* angle) {
    if (!GameStatus(0x40000000) && (gState->mFlags & 0x40)) {
        *y = -*y;
        if (angle != NULL) {
            *angle = -*angle;
        }
    }
}

void MagazineFill(s32 weapon, s32 most) {
    s32 hasOneMore;

    if (most > 0) {
        lbl_80580934 = most;
    }
    hasOneMore = 0;
    if ((gWeaponFlags[weapon] & 0x1000) && lbl_80580938 > 0) {      /* the round in the barrel stays */
        hasOneMore = 1;
    }
    lbl_80580938 = hasOneMore ? lbl_80580934 + 1 : lbl_80580934;
    if (lbl_80580938 > AmmoCount(weapon)) {
        lbl_80580938 = AmmoCount(weapon);
    }
}

s32 MagazineUse(void) {
    return --lbl_80580938;
}

void ScriptReadPlace(Vec4* to) {
    to->x = ScriptNextNumber();
    to->y = ScriptNextNumber();
    to->z = ScriptNextNumber();
    to->w = 1.0f;
}

s32 ScriptOptionPlace(char letter, Vec4* to) {
    if (!ScriptFind(letter)) {
        return 0;
    }
    ScriptReadPlace(to);
    return 1;
}

void ScriptReadAngles(Angles* to) {
    to->x = ScriptNextNumber();
    to->y = ScriptNextNumber();
    to->z = ScriptNextNumber();
    to->w = 0;
}

s32 ScriptOptionAngles(char letter, Angles* to) {
    if (!ScriptFind(letter)) {
        return 0;
    }
    ScriptReadAngles(to);
    return 1;
}

typedef struct Tremble {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30  frames; the picture trembles as many pixels, so less and less */
    s32 mView;                      /* 0x34 */
    s32 mIsOn;                      /* 0x38 */
    s32 mFlags;                     /* 0x3C  1: only every second frame */
    u64 mStatus;                    /* 0x40  only while Snake has one of these, 0: always */
} Tremble;
CHECK_SIZEOF(Tremble, 0x48);

static void TrembleUpdate(Tremble* self) {
    Vec4 shift;                     /* only x and y are used */
    s32 most;

    if (--self->mTime <= 0) {
        ActorEnd(self);
        return;
    }
    if (self->mStatus != 0 && !SnakeStatus(self->mStatus, 0)) {
        return;
    }
    self->mIsOn = (self->mFlags & 1) ? self->mIsOn ^ 1 : 1;
    most = self->mTime;
    if (self->mIsOn) {
        shift.x = rand() % most * 2 - most;
        shift.y = rand() % most * 2 - most;
        ViewSetShift(self->mView, &shift.x);
    }
}

void* NewTremble(s32 frames, u64 bits) {
    Tremble* self = ActorNew(5, 0x2000, sizeof(Tremble), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)TrembleUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mTime = frames;
    self->mStatus = bits;
    return self;
}
