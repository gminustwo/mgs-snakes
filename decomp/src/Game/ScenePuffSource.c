#include "Engine/Actor.h"
#include "Game/PuffSource.h"
#include "Game/ScenePuffSource.h"

/* A cutscene's smoke: hands the scene's messages on to a PuffSource, with the numbers that a scene has nothing to say about filled in. */
typedef struct ScenePuffSource {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    s16 x70_;                       /* 0x70  -1 */
    s16 mCount;                     /* 0x72 */
    s32 mColor;                     /* 0x74 */
    Vec4 x78_;                      /* 0x78 */
    Vec4 x88_;                      /* 0x88 */
    void* mSource;                  /* 0x98 */
    u8 mIsOn;                       /* 0x9C */
} ScenePuffSource;
CHECK_SIZEOF(ScenePuffSource, 0xA0);

static void ScenePuffSourceUpdate(ScenePuffSource* self) {
}

static void ScenePuffSourceEnd(ScenePuffSource* self) {
    if (self->mSource != NULL) {
        ActorEnd(self->mSource);
    }
}

static s32 ScenePuffSourceInit(ScenePuffSource* self) {
    self->mSource = NewPuffSource(&self->mMatrix, self->mCount, 1, self->mColor, 0x20B2978C, 0x98909E, 0);
    return self->mSource != NULL ? 0 : -1;
}

static f32 sAlphas[21] = {1.0f, 1.0f, 1.0f, 0.9f, 0.9f, 0.9f, 0.8f, 0.8f, 0.6f, 0.4f, 0.4f, 0.4f, 0.3f, 0.3f, 0.3f, 0.2f, 0.2f, 0.2f, 0.1f, 0.1f,
                          0.0f};
static f32 sSpeeds[21] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};

static s32 ScenePuffSourceMessage(ScenePuffSource* self, s32 message, s32 value) {
    s32* from = (s32*)value;
    PuffSourceStart start;

    switch (message) {
    case 0:
        start.x00_ = from[0];
        start.mCount = from[1];
        start.mTime = from[4];
        start.mAngle = 360;
        start.mLife[0] = from[3];
        start.mLife[1] = from[3];
        start.mSpeed[0] = 1000;
        start.mSpeed[1] = 2000;
        start.mPitch = 0;
        start.mYaw = 0;
        start.mPitchOff[0] = from[6];
        start.mPitchOff[1] = from[7];
        start.mYawOff[0] = 0;
        start.mYawOff[1] = 360;
        start.mRadius = 100.0f * from[5];
        start.mSize[0] = 50.0f * from[2];
        start.mSize[1] = 100.0f * from[2];
        start.mGrowth[0] = 2500;
        start.mGrowth[1] = 5000;
        start.mRise = 1500;
        start.mAlphas = sAlphas;
        start.mSpeeds = sSpeeds;
        self->mIsOn = 1;
        ActorSend(self->mSource, 0, (s32)&start);
        break;
    case 1:
        self->mIsOn = 0;
        ActorSend(self->mSource, 1, value);
        break;
    case 2:
        ActorSend(self->mSource, 2, value);
        break;
    case 0x8000:
        ActorSend(self->mSource, 0x8000, value);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)from);
    }
    return 0;
}

void* NewScenePuffSource(Matrix* at, s32 count, s32 color) {
    ScenePuffSource* self = ActorNew(9, kActorNoLowMemory, sizeof(ScenePuffSource), 0);

    if (self != NULL) {
        self->x70_ = -1;
        self->mCount = count;
        self->mMatrix = *at;
        self->mColor = color;
        self->mIsOn = 0;
        self->x78_ = lbl_7F493220;
        self->x88_ = lbl_7F493220;
        ActorSetFuncs(self, (ActorFunc)ScenePuffSourceUpdate, (ActorFunc)ScenePuffSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScenePuffSourceInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScenePuffSourceMessage);
    }
    return self;
}
