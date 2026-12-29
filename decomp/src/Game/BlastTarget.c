#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A place that blows up when the right kind of weapon hits it: at once, and twice more somewhere near. */

typedef struct BlastTarget {
    ActorListEnd mActor;            /* 0x000 */
    Matrix mMatrix;                 /* 0x020 */
    Target mTarget;                 /* 0x060 */
    TargetDamage mDamage;           /* 0x120 */
    Vec4 mPosition;                 /* 0x140 */
    u8 x150_[8];
    s32 mMap;                       /* 0x158 */
    s32 x15c_;                      /* 0x15C */
    s32 mFrame;                     /* 0x160  since it was hit, 0: not yet */
    u8 x164_[0xC];
} BlastTarget;
CHECK_SIZEOF(BlastTarget, 0x170);

enum { kSecondBlast = 8, kThirdBlast = 16 };

static const u8 sShake1[] = {4, 2, 0, 0};
static const u8 sShake2[] = {5, 4, 2, 4, 0, 0};

static void BlastTargetHit(Target* attack, Target* target, void* data) {
    BlastTarget* self = data;

    if ((self->mTarget.mHit & 1) && self->mFrame == 0) {
        Matrix at = lbl_7F471C90;

        if (!(attack->mKind & 0x4000000000000000LL)) {
            TargetForget(target);
            return;
        }
        at.mRow[3].x = self->mPosition.x;
        at.mRow[3].y = self->mPosition.y;
        at.mRow[3].z = self->mPosition.z;
        fn_7F205744(&at.mRow[3], 3);
        if (gFrames & 1) {
            SoundPlayScaled(0x29, &at.mRow[3], 1, 1.3f);
        } else {
            SoundPlayScaled(0x41, &at.mRow[3], 1, 1.3f);
        }
        NewPadVibration(sShake1, 1);
        NewPadVibration(sShake2, 2);
        self->mFrame = 1;
        self->x15c_ = 0;
        TargetForget(target);
    }
}

static void BlastTargetUpdate(BlastTarget* self) {
    MapSetCurrent(self->mMap);
    if (self->mFrame != 0) {
        if (self->mFrame < kThirdBlast) {
            self->mFrame++;
            if (self->mFrame == kSecondBlast || self->mFrame == kThirdBlast) {
                Matrix at = lbl_7F471C90;

                at.mRow[3].x = self->mPosition.x;
                at.mRow[3].y = self->mPosition.y;
                at.mRow[3].z = self->mPosition.z;
                at.mRow[3].x += RandomSigned(2048);
                at.mRow[3].y += RandomSigned(2048);
                at.mRow[3].z += RandomSigned(2048);
                fn_7F205744(&at.mRow[3], 3);
                NewPadVibration(sShake1, 1);
                NewPadVibration(sShake2, 2);
            }
        }
        if (self->mFrame == kThirdBlast) {
            ActorEnd(self);
        }
    }
}

static void BlastTargetEnd(BlastTarget* self) {
    TargetEnd(&self->mTarget);
}

static Vec4 sOffset = {0.0f, 0.0f, 0.0f, 0.0f};

static s32 BlastTargetInitTarget(BlastTarget* self, s32 map) {
    Target* target;
    Vec4 size;
    s16 place[4];

    size.x = 3000.0f;
    size.y = 2000.0f;
    size.z = 8000.0f;
    ScriptShorts(ScriptFind('t'), place);
    self->mPosition.x = place[0];
    self->mPosition.y = place[1];
    self->mPosition.z = place[2];
    target = &self->mTarget;
    TargetInit(target, 0x11, map, 1, &size, &sOffset);
    TargetSetDamage(target, &self->mDamage, 1, 1, 0, 0, &lbl_7F493220);
    TargetAdd(target);
    TargetSetFunc(target, BlastTargetHit, self);
    TargetSetPlace(target, &self->mPosition, gCurrentMap);
    self->x15c_ = 0;
    return 0;
}

/* The game's mistake: three shorts are read into a vector of floats. */
static s32 BlastTargetInitMatrix(BlastTarget* self) {
    Matrix matrix;
    Vec4 place;
    Angles angles;

    ScriptShorts(ScriptFind('d'), (s16*)&angles);
    ScriptShorts(ScriptFind('p'), (s16*)&place);
    TransformMake(&place, &angles);
    TransformGet(&matrix);
    self->mMatrix = matrix;
    return 0;
}

static s32 BlastTargetInit(BlastTarget* self, s32 name, s32 map) {
    MapSetCurrent(map);
    if (BlastTargetInitTarget(self, map) < 0) {
        return -1;
    }
    if (BlastTargetInitMatrix(self) < 0) {
        return -1;
    }
    self->mMap = gCurrentMap;
    self->mFrame = 0;
    return 0;
}

void* NewBlastTarget(s32 name, s32 map) {
    BlastTarget* self = ActorNew(8, 0x2000, sizeof(BlastTarget), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)BlastTargetUpdate, (ActorFunc)BlastTargetEnd);
    if (BlastTargetInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
