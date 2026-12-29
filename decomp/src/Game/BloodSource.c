#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Game/BloodSource.h"
#include "Game/BloodSpatter.h"
#include "Game/BloodSplat.h"
#include "Game/BloodStreak.h"
#include "Game/SceneColor.h"
#include "Runtime/Math.h"

/* Game/SceneEffects.c makes it for a cutscene. */

typedef struct BloodSource {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 mCount;                     /* 0x70  always 0 */
    u32 mColor;                     /* 0x74 */
    s32 mFollows;                   /* 0x78 */
    s32 mShines;                    /* 0x7C */
} BloodSource;
CHECK_SIZEOF(BloodSource, 0x80);

enum { kSpots = 64 };               /* of one Game/BloodSpatter.c at most */

static void BloodSourceUpdate(BloodSource* self) {
    if (self->mCount > 0) {
        self->mCount = 0;
    }
}

static void BloodSourceEnd(BloodSource* self) {
    self->mCount = 0;
}

static void BloodSourceInit(BloodSource* self, const Matrix* at) {
    self->mAt = *at;
    self->mCount = 0;
    SCENE_COLOR_SET(self->mColor, 0x80, 0, 0, 0x80);
    self->mFollows = 0;
    self->mShines = 0;
}

static s32 BloodSourceMessage(BloodSource* self, s32 message, s32* words) {
    f32 many, length, spread, frames;
    s32 i, whole, count;
    void* spots;

    switch (message) {
    case 0x8000:
        self->mAt = *(Matrix*)words;
        break;
    case 0:
        if (words[2] < 0) {
            words[2] = 0;
        } else if (words[2] > 180) {
            words[2] = 180;
        }
        many = (f32)words[1] / 1000.0f;
        many += (f32)words[2] / 30.0f;
        many *= 0.5f;
        whole = many;
        length = words[1];
        spread = words[2];
        for (i = 0; i < whole; i++) {
            spots = NewBloodSpatter(&self->mAt, self->mColor, kSpots, self->mFollows, self->mShines, length, spread);
            ActorLink(self, spots);
        }
        if (many) {
            many = fmod(many, 1.0);
            count = 64.0f * many;
            if (count > 0 && count <= kSpots) {
                ActorLink(self, NewBloodSpatter(&self->mAt, self->mColor, count, self->mFollows, self->mShines, length, spread));
            }
        }
        break;
    case 1:
        frames = (f32)words[3] / 5.0f;
        if (frames < 1.0f) {
            frames = 1.0f;
        }
        if (words[1] < 0) {
            words[1] = 1;
        }
        if (words[2] < 0) {
            words[2] = 1;
        }
        ActorLink(self, NewBloodStreak(&self->mAt, self->mColor, 4, self->mFollows, self->mShines, words[1], words[2], frames));
        break;
    case 2:
        frames = (f32)words[3] / 5.0f;
        if (frames < 1.0f) {
            frames = 1.0f;
        }
        if (words[1] < 0) {
            words[1] = 1;
        }
        if (words[2] < 0) {
            words[2] = 1;
        }
        if (words[4] < 0) {
            words[4] = 0;
        } else if (words[4] > 7) {
            words[4] = 7;
        }
        ActorLink(self, NewBloodSplat(&self->mAt, self->mColor, words[4], self->mFollows, self->mShines, words[1], words[2], frames));
        break;
    case 3:
        SCENE_COLOR_READ(self->mColor, words)
        break;
    case 4:
        self->mFollows = 1;
        break;
    case 5:
        self->mFollows = 0;
        break;
    case 6:
        self->mShines = 0;
        break;
    case 7:
        self->mShines = 1;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewBloodSource(const Matrix* at) {
    BloodSource* self;

    if (gState->mFlags & 8) {       /* no blood */
        return NULL;
    }
    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(BloodSource), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSourceUpdate, (ActorFunc)BloodSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BloodSourceInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)BloodSourceMessage);
    }
    return self;
}
