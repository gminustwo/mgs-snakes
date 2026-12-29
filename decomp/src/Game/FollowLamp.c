#include "Game/FollowLamp.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/BeamSources.h"
#include "Game/LampFlare.h"
#include "Game/LightCone.h"

/* A lamp: a cone of light in the air, and a glare in the camera's lens once it is told to follow Snake. */

enum { kLampOut, kLampOn, kLampFollows };   /* FollowLamp.mState */

enum { kMessageOut = 0x12, kMessageFollow = 0x13, kMessage14 = 0x14, kMessageOff = 0x15 };

typedef struct FollowLamp {
    ActorListEnd mActor;                    /* 0x000 */
    Lighting mLighting;                     /* 0x020 */
    Model* mModel;                          /* 0x0A0 */
    Object* mObject;                        /* 0x0A4  never seen: hidden in both channels */
    Matrix* mMatrix;                        /* 0x0A8  what the lamp hangs on */
    Vec4* mFrom;                            /* 0x0AC  or NULL */
    s32 mName;                              /* 0x0B0 */
    s32 mState;                             /* 0x0B4 */
    s32 xb8_;                               /* 0x0B8  the first of "n" */
    s32 mLight;                             /* 0x0BC  the cone's name, and a zone's */
    s16 mPitch, mYaw;                       /* 0x0C0  where Snake was; 65536 is a full turn */
    s16 mPitchNow, mYawNow;                 /* 0x0C4  goes there, but turns nothing */
    Vec4 mPlace;                            /* 0x0C8 */
    void* mLights;                          /* 0x0D8  "l"; nobody uses it here */
    s32 mMap;                               /* 0x0DC */
    void* mFlare;                           /* 0x0E0 */
    s32 xe4_;
    void* xe8_;                             /* 0x0E8  another actor; never set here */
    void* mCone;                            /* 0x0EC */
    Vec4 mStart;                            /* 0x0F0  the cone's place on mMatrix, */
    Vec4 mEnd;                              /* 0x100  and the flare's */
    s32 mHasZone;                           /* 0x110  1: Snake only sees the flare from the zone mLight */
    s32 mHidesAll;                          /* 0x114  see fn_7F341278 */
    s32 mIsOff;                             /* 0x118 */
} FollowLamp;
CHECK_OFFSETOF(FollowLamp, mPlace, 0xC8);
CHECK_SIZEOF(FollowLamp, 0x11C);

#define kHalfTurn 32768.0f

static void LampAim(FollowLamp* self, Vec4* from, Vec4* to, s16* pitch, s16* yaw) {
    Vec4 way;
    f32 xx, zz;

    PSVEC4Subtract(to, from, &way);
    VecNormalize(&way, &way);
    *yaw = kHalfTurn / 3.1415927f * Atan2F(way.x, way.z);
    xx = way.x * way.x;
    zz = way.z * way.z;
    *pitch = kHalfTurn / 3.1415927f * Atan2F(way.y, sqrtf(xx + zz));
}

static void FollowLampEnd(FollowLamp* self) {
    BeamSourceRemove(&self->mMatrix->mRow[3]);
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->xe8_ != NULL) {
        ActorEndIfAlive(self->xe8_);
    }
    if (self->mCone != NULL) {
        ActorEndIfAlive(self->mCone);
    }
}

static void LampFollow(FollowLamp* self) {
    if (self->mState != kLampOut && self->mFlare == NULL) {
        self->mFlare = fn_7F341278(self->mMatrix, self->mFrom, &self->mEnd, 0x30, 50.0f, self->mLight, self->mHasZone, self->mHidesAll,
            &self->mIsOff);
        if (gSnakeControl != NULL) {
            LampAim(self, &self->mPlace, &gSnakeControl->mPosition, &self->mPitch, &self->mYaw);
        } else {
            LampAim(self, &self->mPlace, &lbl_7F493220, &self->mPitch, &self->mYaw);
        }
        self->mState = kLampFollows;
    }
}

static s32 LampStep(s32 way, s32 halves);
static void LampGoOut(FollowLamp* self);

static void FollowLampUpdate(FollowLamp* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        switch (message->mWords[0]) {
        case 0:
            break;
        case kMessageOut:
            LampGoOut(self);
            break;
        case kMessageFollow:
            LampFollow(self);
            break;
        case kMessageOff:
            self->mIsOff = message->mWords[1];
            break;
        }
    }
    if (self->mState == kLampFollows) {
        if (!(gState->x108_ & 0x1F) && gSnakeControl != NULL) {
            s16 pitch, yaw;

            LampAim(self, &self->mPlace, &gSnakeControl->mPosition, &pitch, &yaw);
            if ((yaw - self->mYaw) / 4096) {
                fn_7F34A00C(self->mName);
            }
        }
        if (self->mPitch != self->mPitchNow || self->mYaw != self->mYawNow) {
            self->mPitchNow += LampStep(self->mPitch - self->mPitchNow, 2);
            self->mYawNow += LampStep(self->mYaw - self->mYawNow, 2);
        }
    }
}

/* Half of the way, that often, but not down to 0. */
static s32 LampStep(s32 way, s32 halves) {
    while (way / 2 != 0 && --halves >= 0) {
        way /= 2;
    }
    return way;
}

static void LampGoOut(FollowLamp* self) {
    self->mState = kLampOut;
    if (self->mFlare != NULL) {
        ActorEndIfAlive(self->mFlare);
        self->mFlare = NULL;
    }
    if (self->xe8_ != NULL) {
        ActorEndIfAlive(self->xe8_);
        self->xe8_ = NULL;
    }
    if (self->mCone != NULL) {
        ActorEndIfAlive(self->mCone);
        self->mCone = NULL;
    }
}

static s32 LampInitOn(FollowLamp* self, s32 model, s32 light, Vec4* at, Vec4* to, s32 hasCone, s32 length, s32 size, s32 lastSize,
                      s32 shown, Vec4* start, Vec4* end, Object* object, s32 hasZone, s32 alpha, Control* from) {
    self->mStart = lbl_7F493220;
    self->mLights = NULL;
    self->mMatrix = NULL;
    self->mHasZone = hasZone;
    self->mHidesAll = 1;
    self->mIsOff = 0;
    self->mModel = ResourceGet(ResourceId(model, 'k'));
    self->mObject = ObjectNew(self->mModel, 0x22, 0);
    ObjectShow(self->mObject);
    self->mObject->mFlags |= 3 * kObjectNotIn;
    ObjectSetLighting(self->mObject, &self->mLighting);
    self->xb8_ = 0;
    self->mLight = light;
    self->mPlace = *at;
    LightsAt(&self->mPlace, &self->mLighting, NULL);
    LampAim(self, &self->mPlace, to, &self->mPitch, &self->mYaw);
    self->mYawNow = self->mYaw;
    self->mPitchNow = self->mPitch;
    self->mStart = *start;
    self->mStart.w = 1.0f;
    self->mEnd = *end;
    self->mEnd.w = 1.0f;
    if (object != NULL) {
        self->mMatrix = &object->mMatrix;
    }
    self->mFrom = (Vec4*)from;
    BeamSourceAdd(&self->mMatrix->mRow[3], &gNoAngles);
    if (hasCone) {
        self->mCone = NewLightCone(self->mLight, gCurrentMap, self->mMatrix, &self->mStart, NULL, -6.0f, length, lastSize, shown, size,
            alpha, 0, &self->mIsOff);
    }
    self->mName = light;
    self->mMap = gCurrentMap;
    self->mState = kLampOn;
    return 0;
}

/* The options: l lights, m its model, n two names, p the place, a where it looks, c, s, x, w, v: what NewLightCone wants, e the lamp's
 * place on the object o */
static s32 LampInit(FollowLamp* self, s32 name, s32 map) {
    s32 hasCone = 1;
    s32 length = 15000;
    s32 lastSize = 1000;
    s32 size = 300;
    s32 shown = 16;
    s32 place[4];                           /* the last one is never set */
    Vec4 to;
    s32 lights;

    self->mStart = lbl_7F493220;
    self->mLights = NULL;
    self->mMatrix = NULL;
    self->mHidesAll = 0;
    self->mIsOff = 0;
    self->mFrom = NULL;
    lights = ScriptNumber('l', 0);
    if (lights) {
        self->mLights = ResourceGet(ResourceId(lights, 'l'));
    }
    if (ScriptFind('m') != NULL) {
        self->mModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        self->mObject = ObjectNew(self->mModel, 0x22, 0);
        ObjectShow(self->mObject);
        self->mObject->mFlags |= 3 * kObjectNotIn;
        ObjectSetLighting(self->mObject, &self->mLighting);
    } else {
        return -1;
    }
    if (ScriptFind('n') != NULL) {
        self->xb8_ = ScriptNextNumber();
        self->mLight = ScriptNextNumber();
        self->mHasZone = 1;
    } else {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &self->mPlace);
        LightsAt(&self->mPlace, &self->mLighting, NULL);
    }
    if (ScriptFind('a') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &to);
        LampAim(self, &self->mPlace, &to, &self->mPitch, &self->mYaw);
        self->mYawNow = self->mYaw;
        self->mPitchNow = self->mPitch;
    }
    if (ScriptFind('c') != NULL) {
        hasCone = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        length = ScriptNextNumber();
    }
    if (ScriptFind('x') != NULL) {
        size = ScriptNextNumber();
    }
    if (ScriptFind('w') != NULL) {
        lastSize = ScriptNextNumber();
    }
    if (ScriptFind('v') != NULL) {
        shown = ScriptNextNumber();
    }
    if (ScriptFind('e') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &self->mStart);
        self->mStart.w = 1.0f;
    }
    if (ScriptFind('o') != NULL) {
        self->mMatrix = &ChannelFindObjectNamed(&gChannels[0], ScriptNextNumber())->mParts[0].mMatrix;
    } else {
        return -1;
    }
    self->mEnd = self->mStart;
    self->mEnd.w = 1.0f;
    BeamSourceAdd(&self->mMatrix->mRow[3], &gNoAngles);
    if (hasCone) {
        self->mCone = NewLightCone(self->mLight, map, self->mMatrix, &self->mStart, NULL, 0.0f, length, lastSize, shown, size, 0x40, 1,
            &self->mIsOff);
    }
    self->mName = name;
    self->mMap = map;
    self->mState = kLampOn;
    return 0;
}

void* NewFollowLamp(s32 name, s32 map) {
    FollowLamp* self = ActorNew(6, 0x2000, sizeof(FollowLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FollowLampUpdate, (ActorFunc)FollowLampEnd);
        if (LampInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F349EDC(s32 model, s32 light, Vec4* at, Vec4* to, s32 hasCone, s32 length, s32 size, s32 lastSize, s32 shown, Vec4* start,
                  Vec4* end, Object* object, s32 hasZone, s32 alpha, Control* from) {
    FollowLamp* self = ActorNew(6, 0x2000, sizeof(FollowLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FollowLampUpdate, (ActorFunc)FollowLampEnd);
        if (LampInitOn(self, model, light, at, to, hasCone, length, size, lastSize, shown, start, end, object, hasZone, alpha, from) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void fn_7F349FCC(s32 light) {
    Message message;
    s32 words[1];

    words[0] = kMessageOut;
    message.mTo = light;
    message.mWords = words;
    message.mWordCount = 1;
    MessageSend(&message);
}

void fn_7F34A00C(s32 light) {
    Message message;
    s32 words[1];

    words[0] = kMessageFollow;
    message.mTo = light;
    message.mWords = words;
    message.mWordCount = 1;
    MessageSend(&message);
}

void fn_7F34A04C(s32 light, s32 value) {
    Message message;
    s32 words[2];

    words[0] = kMessage14;
    words[1] = value;
    message.mTo = light;
    message.mWords = words;
    message.mWordCount = 2;
    MessageSend(&message);
}

void fn_7F34A090(s32 light, s32 isOff) {
    Message message;
    s32 words[2];

    words[0] = kMessageOff;
    words[1] = isOff;
    message.mTo = light;
    message.mWords = words;
    message.mWordCount = 2;
    MessageSend(&message);
}
