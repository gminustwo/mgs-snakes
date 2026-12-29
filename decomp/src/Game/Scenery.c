#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Runtime/String.h"

/* A model that a stage's script puts somewhere. It may have several, one for each distance from the camera, and be hidden, moved and
   turned by messages. */

enum { kSceneryModels = 4 };

enum {                              /* option 'f' */
    kSceneryLit = 1,                /* by the lights around it, every frame */
    kSceneryFlag2 = 2,
    kSceneryByDistance = 4,
    kSceneryOnGrounds = 8,          /* see fn_7F27F810 */
    kSceneryBoxScaled = 0x10,       /* its middle is scaled as it is */
    kSceneryHalfLit = 0x20,
    kScenery40 = 0x40,
    kSceneryNoFog = 0x80,
    kSceneryWarm = 0x100,
    kSceneryBoxTurned = 0x200,
    kSceneryGlows = 0x400,          /* brighter through one of the goggles (item 12) */
    kScenery200 = 0x800,
    kSceneryColored = 0x1000,       /* option 'b' was there */
    kSceneryHidden = 0x10000000
};

typedef struct Scenery {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Body mBodies[kSceneryModels];   /* 0x020 */
    Lighting mLighting;             /* 0x0D0 */
    Vec4 mPosition;                 /* 0x150 */
    Vec4 mColor;                    /* 0x160  the light that comes from everywhere */
    Angles mRotation;               /* 0x170 */
    Vec4 mScale;                    /* 0x178 */
    s32 mFlags;                     /* 0x188 */
    s32 mName;                      /* 0x18C */
    s32 mCount;                     /* 0x190  its models */
    s32 mDistances[kSceneryModels]; /* 0x194  from there on the next one is seen */
    s32 mHiddenBits;                /* 0x1A4  what an object's flags get when it isn't seen */
    s16 mScrollU, mScrollV;         /* 0x1A8  4096 is the whole picture */
    s16 mScrolls;                   /* 0x1AC */
    Control mControl;               /* 0x1B0 */
    u8 x290_[0xB0];                 /* 0x290  what of the map notices it (a guess) */
} Scenery;
CHECK_SIZEOF(Scenery, 0x340);
CHECK_OFFSETOF(Scenery, mFlags, 0x188);

static Scenery* sScenery;           /* 80570A50  the one that the two commands hide and show */

/* A script's command */
s32 SceneryHideCommand(char* at) {
    if (sScenery != NULL) {
        sScenery->mFlags |= kSceneryHidden;
        sScenery->mBodies[0].mObject->mFlags |= 0x3000;
        return 0;
    }
    return -1;
}

s32 SceneryShowCommand(char* at) {
    if (sScenery != NULL) {
        sScenery->mFlags &= ~kSceneryHidden;
        sScenery->mBodies[0].mObject->mFlags &= ~0x3000;
        return 0;
    }
    return -1;
}

static void SceneryPlace(Scenery* self) {
    Matrix matrix;
    s32 i;

    fn_7F173F74(&matrix, &self->mRotation);
    fn_7F173EE0(&matrix, &self->mScale);
    fn_7F173EC4(&self->mPosition, &matrix);
    TransformSet(&matrix);
    for (i = 0; i < self->mCount; i++) {
        TransformToObject(self->mBodies[i].mObject);
    }
}

static void SceneryReadMessages(Scenery* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mFlags |= kSceneryHidden;
            self->mBodies[0].mObject->mFlags |= 0x3000;
            break;
        case 1:
            self->mFlags &= ~kSceneryHidden;
            self->mBodies[0].mObject->mFlags &= ~0x3000;
            break;
        case 2:
            if (message->mWordCount >= 4) {
                self->mRotation.x = message->mWords[1];
                self->mRotation.y = message->mWords[2];
                self->mRotation.z = message->mWords[3];
            }
            SceneryPlace(self);
            break;
        case 3:
            if (message->mWordCount >= 4) {
                self->mPosition.x = message->mWords[1];
                self->mPosition.y = message->mWords[2];
                self->mPosition.z = message->mWords[3];
            }
            SceneryPlace(self);
            break;
        case 5:
            ActorEnd(self);
            break;
        }
        message--;
    }
}

/* From the camera; its zoom brings things nearer. */
static s32 SceneryDistance(Vec4* at) {
    Vec4 way;
    Camera* view = ViewGet(0);

    PSVEC4Subtract(at, &view->mEye, &way);
    return VecLength(&way) / (view->mZoom / 2.0f);
}

static void SceneryChoose(Scenery* self) {
    s32 distance = SceneryDistance(&self->mPosition);
    s32 seen = 0;
    s32 i;

    for (i = 0; i < self->mCount - 1; i++) {
        if (distance > self->mDistances[i]) {
            seen = i + 1;
        }
    }
    for (i = 0; i < self->mCount; i++) {
        if (i == seen && !(self->mFlags & kSceneryHidden)) {
            self->mBodies[i].mObject->mFlags &= ~self->mHiddenBits;
        } else {
            self->mBodies[i].mObject->mFlags |= self->mHiddenBits;
        }
    }
}

#define UP_TO(x, most) ((x) < (most) ? (x) : (most))

static void SceneryUpdate(Scenery* self) {
    s32 glows;
    s32 i;

    SceneryReadMessages(self);
    if (self->mFlags & kSceneryByDistance) {
        SceneryChoose(self);
    }
    glows = (self->mFlags & kSceneryGlows) && SnakeItemInUse() == 12 ? 1 : 0;
    if ((self->mFlags & (kSceneryColored | kSceneryLit)) || glows) {
        for (i = 0; i < self->mCount; i++) {
            LightsAt(&self->mPosition, &self->mLighting, &self->mBodies[i].mObject->mLights);
        }
    }
    if (self->mFlags & kSceneryColored) {
        self->mLighting.mColors[3].x = self->mColor.x;
        self->mLighting.mColors[3].y = self->mColor.y;
        self->mLighting.mColors[3].z = self->mColor.z;
    }
    if (glows) {
        self->mLighting.mColors[3].x = UP_TO(42.0f + self->mLighting.mColors[3].x, 255.0f);
        self->mLighting.mColors[3].y = UP_TO(42.0f + self->mLighting.mColors[3].y, 255.0f);
        self->mLighting.mColors[3].z = UP_TO(42.0f + self->mLighting.mColors[3].z, 255.0f);
    }
    if (self->mScrolls) {
        for (i = 0; i < self->mCount; i++) {
            ObjectScrollTexture(self->mBodies[i].mObject, self->mScrollU, self->mScrollV);
        }
    }
}

static void SceneryEnd(Scenery* self) {
    s32 i;

    if (self == sScenery) {
        sScenery = NULL;
    }
    for (i = 0; i < self->mCount; i++) {
        if (self->mScrolls) {
            GV_FreeMemory(self->mBodies[i].mObject->mParts[0].xdc_[2]);
        }
        fn_7F042AAC(&self->mBodies[i]);
    }
    fn_7F023E10(&self->mControl);
}

static s32 SceneryInit(Scenery* self, s32 name, s32 map) {
    Object* object;
    s32 k;
    s32 count;
    char* at;
    s32 isScaled;
    s32 models[kSceneryModels];
    s32 values[4];
    s32 v;
    s32 u;
    s32 i;
    s32 j;

    isScaled = 0;
    self->mName = name;
    self->mScrollU = 0;
    self->mScrollV = 0;
    self->mFlags = ScriptNumber('f', 0);
    if (ScriptFind('b') != NULL) {
        values[3] = 1;
        ScriptNextVector(values);
        IntsToVec4(values, &self->mColor);
        self->mFlags |= kSceneryColored;
    }
    gCurrentMap = map;
    if ((at = ScriptFind('m')) != NULL) {
        if ((self->mCount = fn_7F174A8C(at, models)) == 0) {
            return -1;
        }
        for (i = 0; i < self->mCount; i++) {
            if (self->mFlags & (kSceneryHalfLit | kSceneryLit)) {
                fn_7F04272C(&self->mBodies[i], models[i], 0x12);
            } else {
                fn_7F04272C(&self->mBodies[i], models[i], 0x11);
            }
            if (self->mFlags & (kSceneryColored | kSceneryGlows | kSceneryHalfLit | kSceneryLit)) {
                fn_7F042B20(&self->mBodies[i], &self->mLighting);
            }
            ObjectUseTextures(self->mBodies[i].mObject, gCurrentMap);
            if (i != 0) {
                self->mBodies[i].mObject->mFlags |= 0x3000;
            }
        }
    } else {
        return -1;
    }
    count = 0;
    if ((at = ScriptFind('t')) != NULL) {
        count = fn_7F174A8C(at, self->mDistances);
    }
    if (count != self->mCount - 1) {
        return -1;
    }
    if ((at = ScriptFind('p')) != NULL) {
        ScriptVector(at, &self->mPosition);
    } else {
        self->mPosition = lbl_7F493220;
    }
    if ((at = ScriptFind('r')) != NULL) {
        ScriptShorts(at, (s16*)&self->mRotation);
    } else {
        self->mRotation = gNoAngles;
    }
    if ((at = ScriptFind('s')) != NULL) {
        ScriptVector(at, &self->mScale);
        self->mScale.x /= 100.0f;
        self->mScale.y /= 100.0f;
        self->mScale.z /= 100.0f;
        isScaled = 1;
    } else {
        self->mScale.x = self->mScale.y = self->mScale.z = 1.0f;
    }
    if ((self->mHiddenBits = (f32)ScriptNumber('i', 0)) == 0) {
        self->mHiddenBits = 0x3000;
    }
    if (self->mFlags & (kSceneryLit | kSceneryFlag2)) {
        for (i = 0; i < self->mCount; i++) {
            self->mBodies[i].mObject->mFlags |= 0x1000000;
        }
        if (self->mFlags & kSceneryNoFog) {
            for (i = 0; i < self->mCount; i++) {
                self->mBodies[i].mObject->mFlags |= kObjectNoFog;
            }
        }
        if (self->mFlags & kSceneryWarm) {
            for (i = 0; i < self->mCount; i++) {
                self->mBodies[i].mObject->mFlags |= kObjectWarm;
            }
        }
        if (self->mFlags & kScenery200) {
            for (i = 0; i < self->mCount; i++) {
                self->mBodies[i].mObject->mFlags |= 0x200;
            }
        }
    }
    if (self->mFlags & kSceneryOnGrounds) {
        for (i = 0; i < self->mCount; i++) {
            fn_7F27F810(MapsGrounds(map), self->mBodies[i].mObject, 0, 0);
        }
    }
    if (self->mFlags & kSceneryBoxTurned) {
        TransformMake(&lbl_7F493220, &self->mRotation);
        for (i = 0; i < self->mCount; i++) {
            TransformPoints(&self->mBodies[i].mObject->mCenter, &self->mBodies[i].mObject->mCenter, 1);
        }
    }
    TransformMake(&self->mPosition, &self->mRotation);
    for (i = 0; i < self->mCount; i++) {
        TransformToObject(self->mBodies[i].mObject);
        ObjectSpreadPlace(self->mBodies[i].mObject);
    }
    if (self->mFlags & kSceneryHalfLit) {
        self->mLighting.mColors[3].z = self->mLighting.mColors[3].y = self->mLighting.mColors[3].x = 128.0f;
    }
    if (self->mFlags & kSceneryBoxScaled) {
        for (k = 0; k < self->mCount; k++) {
            object = self->mBodies[k].mObject;
            object->mCenter.x *= self->mScale.x;
            object->mCenter.y *= self->mScale.y;
            object->mCenter.z *= self->mScale.z;
        }
    }
    self->mScrolls = 0;
    if (ScriptFind('a') != NULL) {
        self->mScrolls = 1;
        self->mScrollU = ScriptNextNumber();
        self->mScrollV = ScriptNextNumber();
        u = ScriptNextNumber();
        v = ScriptNextNumber();
        for (j = 0; j < self->mCount; j++) {
            Object* moving = self->mBodies[j].mObject;
            s16* point;

            /* texture coordinates of its own: they move */
            moving->mParts[0].xdc_[2] = GV_AllocMemory(moving->mModel->mTexCoordCount * 4);
            memcpy(moving->mParts[0].xdc_[2], moving->mModel->mTexCoords, moving->mModel->mTexCoordCount * 4);
            for (k = 0; k < moving->mPartCount; k++) {
                moving->mParts[k].xdc_[2] = moving->mParts[0].xdc_[2];
            }
            point = moving->mParts[0].xdc_[2];
            for (k = 0; k < moving->mModel->mTexCoordCount; k++) {
                point[0] += u;
                point[1] += v;
                point += 2;
            }
        }
    }
    SceneryPlace(self);
    if (isScaled) {
        for (j = 0; j < self->mCount; j++) {
            self->mBodies[j].mObject->mParts[0].mMatrix = self->mBodies[j].mObject->mMatrix;
            ObjectMakeBox(self->mBodies[j].mObject);
        }
    }
    if (ScriptFind('e') != NULL && ScriptNextNumber() == 1) {
        fn_7F022FB4(&self->mControl, self->mName, map, 0);
        fn_7F023E5C(&self->mControl, &self->mBodies[0]);
    }
    return 0;
}

void* NewScenery(s32 name, s32 map) {
    Scenery* self = ActorNew(6, 0x2000, sizeof(Scenery), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneryUpdate, (ActorFunc)SceneryEnd);
        if (SceneryInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The same for the one that the commands know. */
void* NewSceneryForCommands(s32 name, s32 map) {
    Scenery* self = ActorNew(6, 0x2000, sizeof(Scenery), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneryUpdate, (ActorFunc)SceneryEnd);
        if (SceneryInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sScenery = self;
    }
    return self;
}
