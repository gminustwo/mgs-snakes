#include "Engine/Actor.h"
#include "Game/SceneWind.h"
#include "Game/SmokePlume.h"
#include "Sdk/MTX.h"

enum { kSceneWindOff = 1 };

typedef struct SceneWind {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Vec4 mFrom;                     /* 0x70 */
    Vec4 x80_;                      /* 0x80  only set */
    Vec4 mWind;                     /* 0x90 */
    Matrix* mGoal;                  /* 0xA0  a guess: never set here. mFrom is its place then */
    u16 mFlags;                     /* 0xA4 */
    u16 xa6_;                       /* 0xA6  3 */
    struct SceneWind* mNext;        /* 0xA8 */
    Vec4 mBefore;                   /* 0xAC */
} SceneWind;
CHECK_SIZEOF(SceneWind, 0xBC);

static SceneWind* sWinds;           /* 8057F920 */

static void SceneWindUpdate(SceneWind* self) {
    f32 length;
    Vec4 way;

    if (self->mFlags & kSceneWindOff) {
        self->mWind.x = 0.0f;
        self->mWind.y = 0.0f;
        self->mWind.z = 0.0f;
        PSVEC4Scale(&self->mMatrix.mRow[2], &lbl_7F47ED28, 0.0f);
    } else {
        if (self->mGoal == NULL) {
            length = self->mMatrix.mRow[3].y - self->mFrom.y;
        } else {
            self->mFrom = self->mGoal->mRow[3];
            PSVEC4Subtract(&self->mMatrix.mRow[3], &self->mFrom, &way);
            length = sqrtf(PSVECDotProduct(&way, &way));
        }
        PSVEC4Scale(&self->mMatrix.mRow[2], &self->mWind, length);
        PSVEC4Scale(&self->mMatrix.mRow[2], &lbl_7F47ED28, length);
    }
}

static void SceneWindAdd(SceneWind* self) {
    self->mNext = sWinds;
    sWinds = self->mNext;           /* a mistake of the game's: the list stays empty */
}

static void SceneWindRemove(SceneWind* self) {
    SceneWind* wind;

    if (sWinds == self) {
        sWinds = self->mNext;
        return;
    }
    for (wind = sWinds; wind != NULL; wind = wind->mNext) {
        if (wind->mNext == self) {
            wind->mNext = self->mNext;
        }
    }
}

static void SceneWindEnd(SceneWind* self) {
    self->mFlags |= kSceneWindOff;
    lbl_7F47ED28.x = self->mBefore.x;
    lbl_7F47ED28.y = self->mBefore.y;
    lbl_7F47ED28.z = self->mBefore.z;
    lbl_7F47ED28.w = self->mBefore.w;
    SceneWindRemove(self);
}

static s32 SceneWindMessage(void* actor, s32 message, s32 value) {
    SceneWind* self = actor;
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mFlags &= ~kSceneWindOff;
        break;
    case 1:
        self->mFlags |= kSceneWindOff;
        break;
    case 2:
        self->mFrom = self->mMatrix.mRow[3];
        break;
    case 3:
        self->x80_.x = values[1];
        self->x80_.y = values[2];
        self->x80_.z = values[3];
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(actor, message, value);
    }
    return 0;
}

void* NewSceneWind(const Matrix* at) {
    SceneWind* self = ActorNew(6, 0x2000, sizeof(SceneWind), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneWindUpdate, (ActorFunc)SceneWindEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFlags = 0;
        self->xa6_ = 3;
        self->mFrom = at->mRow[3];
        self->x80_ = lbl_7F493220;
        self->mWind = lbl_7F493220;
        self->mWind.w = 0.0f;
        self->mMatrix = *at;
        self->mBefore.x = lbl_7F47ED28.x;
        self->mBefore.y = lbl_7F47ED28.y;
        self->mBefore.z = lbl_7F47ED28.z;
        self->mBefore.w = lbl_7F47ED28.w;
        ActorSetMessage(self, SceneWindMessage);
        SceneWindAdd(self);
    }
    return self;
}
