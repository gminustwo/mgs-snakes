#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/AshCloud.h"
#include "Game/EffectTools.h"
#include "Game/Situation.h"
#include "Game/SmokePlume.h"
#include "Game/SoundPlace.h"
#include "Game/Wind.h"
#include "Sdk/MTX.h"

/* What rains down after a big explosion (ash or bits of paper, a guess): 256 light bits that start from its place and are then kept in a
   box in front of the camera. The wind takes them along. */

#define PI 3.1415937f                       /* the game's */

enum { kBits = 256, kFadeTime = 180 };

typedef struct AshCloud {
    Actor mActor;                           /* 0x0000 */
    s32 mLife;                              /* 0x0030 */
    s32 mLength;                            /* 0x0034  mLife at the start */
    s32 mBegin;                             /* 0x0038  a fifth of it: until then the box gets fewer bits (a guess) */
    s32 mEnd;                               /* 0x003C  four fifths: after so many frames no bit comes back into the box */
    Vec4 mPlace;                            /* 0x0040 */
    Instances* mInstances;                  /* 0x0050 */
    Vec4 mWays[kBits];                      /* 0x0054  w: an angle, not used */
    Angles mTurns[kBits];                   /* 0x1054 */
    Angles mWind;                           /* 0x1854 */
    s32 mFirst;                             /* 0x185C  not 0: bits from there on are put back to the start when it starts again; nothing sets it */
    s32 mTime;                              /* 0x1860 */
} AshCloud;
CHECK_SIZEOF(AshCloud, 0x1864);

static AshCloud* sCloud;

/* in the box and not below the water (a guess: that height) */
static s32 IsInBox(Vec4* at, Vec4* low, Vec4* high) {
    s32 isIn = 1;

    if (at->y < lbl_80556DEC) {
        isIn = 0;
    }
    if (isIn) {
        isIn = BoxHolds(at, low, high);
    }
    return isIn;
}

static void VecAddTo(Vec4* to, Vec4* a, Vec4* b);

static void AshCloudUpdate(AshCloud* self) {
    Instance* instance;
    Angles* turn;
    s32 k;
    s32 i;
    s32 alpha, count;
    Vec4* at;
    Vec4* way;
    f32 zoom;
    Vec4 middle, low, high, wind;

    zoom = gChannels[kChannelMain].mZoom - 3.0f;
    if (zoom < 0.0f) {
        alpha = 128;
    } else if (zoom > 10.0f) {
        alpha = 0;
    } else {
        alpha = 128.0f * (10.0f - zoom) / 10.0f;
    }
    wind.x = 0.0f;
    wind.z = 0.0f;
    if (0.05f * lbl_80575900 > 0.0f) {
        wind.y = 0.05f * -lbl_80575900;
    } else {
        wind.y = 0.0f;
    }
    fn_7F1C6D5C(&self->mWind, &lbl_7F47ED38, 0.99f - 0.04f * lbl_80575D68);
    TransformMake(&lbl_7F493220, &self->mWind);
    TransformPoints(&wind, &wind, 1);
    middle.x = 0.0f;
    middle.y = 0.0f;
    middle.z = -1500.0f;
    TransformSet(&gChannels[kChannelMain].mCamera);
    TransformPoints(&middle, &middle, 1);
    if (self->mTime % 40 == 0 && self->mLife > 120) {
        SoundPlayAt(0x3A, &middle, 1);
    }
    self->mTime++;
    low.x = middle.x - 1000.0f;
    low.y = middle.y - 1000.0f;
    low.z = middle.z - 1000.0f;
    high.x = 1000.0f + middle.x;
    high.y = 1000.0f + middle.y;
    high.z = 1000.0f + middle.z;
    self->mInstances->mGroups = (s32)CurrentTexture(gTextureSet);
    if (self->mLife == self->mLength && self->mFirst) {
        s32 i;
        Instance* instance = self->mInstances->mInstances;
        Angles* turn = self->mTurns;

        instance += self->mFirst;
        turn += self->mFirst;
        for (i = self->mFirst; i < kBits; i++) {
            TransformMake(&self->mPlace, turn);
            TransformGet2(&instance->mMatrix);
            instance++;
            turn++;
        }
    }
    way = self->mWays;
    turn = self->mTurns;
    instance = self->mInstances->mInstances;
    if (self->mLife > self->mBegin) {
        count = ((self->mLength - self->mLife) << 8) / (self->mLength - self->mBegin);
        for (i = 0; i < count; i++) {
            at = &instance->mMatrix.mRow[3];
            instance->mAlpha = alpha;
            if (!IsInBox(at, &low, &high)) {
                at->x = 1000.0f * RandomBothWays() + middle.x;
                at->y = 1000.0f * RandomBothWays() + middle.y;
                at->z = 1000.0f * RandomBothWays() + middle.z;
                way->y = 0.0f;
                if (at->y < lbl_80556DEC) {
                    at->y = 1000.0f + middle.y;
                    instance->mAlpha = 0;
                }
            }
            VecAddTo(at, at, way);
            VecAddTo(at, at, &wind);
            way->y += kGravity * 0.05f;
            turn->z += 200;
            TransformMake(at, turn);
            TransformGet2(&instance->mMatrix);
            instance++;
            way++;
            turn++;
        }
        for (i = count; i < kBits; i++) {
            at = &instance->mMatrix.mRow[3];
            VecAddTo(at, at, way);
            VecAddTo(at, at, &wind);
            way->y += kGravity * 0.05f;
            turn->z += 200;
            TransformMake(at, turn);
            TransformGet2(&instance->mMatrix);
            instance->mAlpha = alpha;
            instance++;
            way++;
            turn++;
        }
        self->mFirst = 0;
    } else if (self->mLife < self->mLength - self->mEnd) {
        for (i = 0; i < kBits; i++) {
            at = (Vec4*)&instance->mMatrix + 3;
            if (!IsInBox(at, &low, &high)) {
                instance->mAlpha = 0;
                if (at->y < lbl_80556DEC) {
                    at->y = 1000.0f + middle.y;
                }
            }
            VecAddTo(at, at, way);
            VecAddTo(at, at, &wind);
            way->y += kGravity * 0.05f;
            turn->z += 200;
            TransformMake(at, turn);
            TransformGet2(&instance->mMatrix);
            instance++;
            way++;
            turn++;
        }
        self->mFirst = 0;
    } else {
        for (k = 0; k < kBits; k++) {
            at = &instance->mMatrix.mRow[3];
            if (!IsInBox(at, &low, &high)) {
                at->x = 1000.0f * RandomBothWays() + middle.x;
                at->y = 1000.0f * RandomBothWays() + middle.y;
                at->z = 1000.0f * RandomBothWays() + middle.z;
                way->y = 0.0f;
                if (at->y < lbl_80556DEC) {
                    at->y = 1000.0f + middle.y;
                    instance->mAlpha = 0;
                }
            }
            VecAddTo(at, at, way);
            VecAddTo(at, at, &wind);
            way->y += kGravity * 0.05f;
            turn->z += 200;
            TransformMake(at, turn);
            TransformGet2(&instance->mMatrix);
            instance++;
            way++;
            turn++;
        }
        self->mFirst = 0;
    }
    self->mLife--;
    if (self->mLife <= -1) {
        ActorEnd(self);
    }
}

static void VecAddTo(Vec4* to, Vec4* a, Vec4* b) {
    PSVECAdd(a, b, to);
}

static void AshCloudEnd(AshCloud* self) {
    InstancesHide(self->mInstances);
    InstancesFree(self->mInstances);
    sCloud = NULL;
}

static s32 AshCloudInit(AshCloud* self, Vec4* place) {
    s32 i;
    Instance* instance;
    Angles* turn;
    Vec4* way;
    Model* model;
    Instances* instances;
    Vec4 speed;
    Angles angles;

    model = ResourceGet(ResourceId(0xDF1CD0, 'k'));
    instances = self->mInstances = InstancesNew(model->mLevel->mParts->mMeshes, 2, kBits, 0, model);
    if (instances == NULL) {
        return -1;
    }
    InstancesShow(instances);
    speed.x = 0.0f;
    speed.y = 0.0f;
    angles.z = 0;
    instance = instances->mInstances;
    turn = self->mTurns;
    way = self->mWays;
    for (i = 0; i < kBits; i++) {
        turn->x = Random() & 0xFFF;
        turn->y = Random() & 0x7FF;
        turn->z = 0;
        TransformMake(place, turn);
        TransformGet2(&instance->mMatrix);
        instance->r = (u32)Random() % 20 + 200;
        instance->g = (u32)Random() % 20 + 200;
        instance->b = (u32)Random() % 20 + 200;
        instance->mAlpha = 128;
        speed.z = 20.0f * Random01() + 1.0f;
        angles.x = Random() & 0xFFF;
        angles.y = Random() & 0x7FF;
        TransformMake(&lbl_7F493220, &angles);
        TransformDirections(&speed, way, 1);
        way->w = 2.0f * PI * Random01();
        instance++;
        turn++;
        way++;
    }
    self->mTime = 0;
    return 0;
}

void* NewAshCloud(Vec4* place, s32 frames) {
    AshCloud* self;
    f32 length;

    if (sCloud != NULL) {
        length = frames + kFadeTime;
        sCloud->mLife = frames + kFadeTime;
        sCloud->mLength = (s32)length;
        sCloud->mBegin = (s32)(0.2f * length);
        sCloud->mEnd = (s32)(0.8f * length);
        sCloud->mPlace = *place;
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(AshCloud), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AshCloudUpdate, (ActorFunc)AshCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        sCloud = self;
        length = frames + kFadeTime;
        self->mLife = frames + kFadeTime;
        self->mLength = (s32)length;
        self->mBegin = (s32)(0.2f * length);
        self->mEnd = (s32)(0.8f * length);
        self->mFirst = 0;
        self->mPlace = *place;
        if (AshCloudInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
