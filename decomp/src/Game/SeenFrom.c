#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/gcn_dgd.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Effects.h"

/* A model that is shown only while the camera's eye is on one side of up to eight planes, as a wall that would be in the way. Without a
 * model of its own it only calls a function of the script when that changes. Messages turn it off and on. */

enum { kSeenFromPlanes = 8 };

enum { kSeenFromOff = 1 };          /* mState */

typedef struct SeenFrom {
    ActorListEnd mActor;                    /* 0x000 */
    Body mBody;                             /* 0x020 */
    Vec4 mNormals[kSeenFromPlanes];         /* 0x04C */
    Vec4 mPoints[kSeenFromPlanes];          /* 0x0CC  one on each plane */
    Vec4 mPlanes[kSeenFromPlanes];          /* 0x14C  the normal, w: minus the distance from 0 */
    s32 mName;                              /* 0x1CC */
    u8 x1d0_[4];
    s32 mCount;                             /* 0x1D4 */
    s32 mAny;                               /* 0x1D8  one plane is enough */
    s32 mHidden;                            /* 0x1DC  0x1000 << channel, as in the object's flags */
    s32 mScript;                            /* 0x1E0  0: none. Is given mHidden */
    s32 mState;                             /* 0x1E4 */
    s32 mBehind;                            /* 0x1E8  the other side of the planes counts */
    s32 mHasBody;                           /* 0x1EC */
} SeenFrom;
CHECK_SIZEOF(SeenFrom, 0x1F0);

static s32 ViewIsOn(s32 view);

static s32 SeenFromIsSeen(SeenFrom* self, s32 view) {
    s32 all = 1;
    s32 any = 0;
    Vec4* eye = &ViewGet(view)->mEye;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        f32 distance = self->mPlanes[i].x * eye->x + self->mPlanes[i].y * eye->y + self->mPlanes[i].z * eye->z + self->mPlanes[i].w;
        s32 isIn;

        if (self->mBehind == 0) {
            isIn = distance > 0.0f ? 1 : 0;
        } else {
            isIn = distance < 0.0f ? 1 : 0;
        }
        all &= isIn;
        any |= isIn;
    }
    return self->mAny == 0 ? all : any;
}

/* 1: something changed */
static s32 SeenFromLook(SeenFrom* self) {
    s32 view;
    s32 bit;
    s32 hasChanged;

    if (self->mState & kSeenFromOff) {
        if ((self->mHidden & 0x3000) != 0x3000) {
            self->mHidden |= 0x3000;
            if (self->mHasBody) {
                self->mBody.mObject->mFlags |= 0x3000;
            }
        }
        return 0;
    }
    hasChanged = 0;
    for (view = 0; view < 2; view++) {
        if (!ViewIsOn(view)) {
            continue;
        }
        bit = 0x1000 << view;
        if (SeenFromIsSeen(self, view)) {
            if (self->mHidden & bit) {
                self->mHidden &= ~bit;
                if (self->mHasBody) {
                    self->mBody.mObject->mFlags &= ~bit;
                }
                hasChanged = 1;
            }
        } else if (!(self->mHidden & bit)) {
            self->mHidden |= bit;
            if (self->mHasBody) {
                self->mBody.mObject->mFlags |= bit;
            }
            hasChanged = 1;
        }
    }
    return hasChanged;
}

static s32 ViewIsOn(s32 view) {
    return !(gCameraWork->mViews[view].mFlags & kViewStopped);
}

static void SeenFromMessages(SeenFrom* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 1:
            self->mState |= kSeenFromOff;
            break;
        case 2:
            self->mState &= ~kSeenFromOff;
            break;
        }
        message--;
    }
}

static void SeenFromUpdate(SeenFrom* self) {
    ScriptArgs args;

    SeenFromMessages(self);
    if (SeenFromLook(self)) {
        if (self->mScript) {
            args.mCount = 1;
            args.mValues = &self->mHidden;
            ScriptCall(self->mScript, &args);
        }
        lbl_7F4934CC = 1;
    }
}

static void SeenFromEnd(SeenFrom* self) {
    if (self->mHasBody) {
        fn_7F042AAC(&self->mBody);
    }
}

#define SET(v, a, b, c) \
    (v).x = a;          \
    (v).y = b;          \
    (v).z = c

static s32 SeenFromInit(SeenFrom* self, s32 name, s32 map) {
    Vec4 position;
    s32 model;
    s32 i;
    char* at;

    self->mName = name;
    self->mCount = 1;
    if (ScriptFind('m') != NULL) {
        self->mHasBody = 1;
        model = ScriptNumber('m', 0);
        if (model != 0) {
            fn_7F04272C(&self->mBody, model, 0x19);
        } else {
            return -1;
        }
        fn_7F173C6C(&self->mBody, map);
    } else {
        self->mBody.mObject = NULL;
        self->mHasBody = 0;
    }
    at = ScriptFind('p');
    if (at != NULL) {
        ScriptVector(at, &position);
    } else {
        return -1;
    }
    if (ScriptFind('e') != NULL) {
        self->mCount = ScriptNextNumber();
        self->mAny = ScriptNextNumber();
    }
    if (ScriptFind('h') != NULL) {
        self->mPoints[0].x = 0.0f;
        self->mPoints[0].y = ScriptNextNumber();
        self->mPoints[0].z = 0.0f;
    }
    SET(self->mNormals[0], 0.0f, -1.0f, 0.0f);
    if (ScriptFind('c') != NULL) {
        for (i = 0; i < self->mCount; i++) {
            self->mPoints[i].x = ScriptNextNumber();
            self->mPoints[i].y = ScriptNextNumber();
            self->mPoints[i].z = ScriptNextNumber();
        }
    }
    if (ScriptFind('n') != NULL) {
        for (i = 0; i < self->mCount; i++) {
            self->mNormals[i].x = ScriptNextNumber();
            self->mNormals[i].y = ScriptNextNumber();
            self->mNormals[i].z = ScriptNextNumber();
            VecNormalize(&self->mNormals[i], &self->mNormals[i]);
        }
    }
    if (ScriptFind('a') != NULL) {
        for (i = 0; i < self->mCount; i++) {
            switch (ScriptNextNumber()) {
            case 0:
                SET(self->mNormals[i], 1.0f, 0.0f, 0.0f);
                break;
            case 1:
                SET(self->mNormals[i], -1.0f, 0.0f, 0.0f);
                break;
            case 2:
                SET(self->mNormals[i], 0.0f, 1.0f, 0.0f);
                break;
            case 3:
            default:
                SET(self->mNormals[i], 0.0f, -1.0f, 0.0f);
                break;
            case 4:
                SET(self->mNormals[i], 0.0f, 0.0f, 1.0f);
                break;
            case 5:
                SET(self->mNormals[i], 0.0f, 0.0f, -1.0f);
                break;
            }
        }
    }
    for (i = 0; i < self->mCount; i++) {
        self->mPlanes[i] = self->mNormals[i];
        self->mPlanes[i].w = -(self->mPlanes[i].x * self->mPoints[i].x + self->mPlanes[i].y * self->mPoints[i].y +
                               self->mPlanes[i].z * self->mPoints[i].z);
    }
    if (self->mHasBody) {
        TransformMake(&position, &gNoAngles);
        TransformToObject(self->mBody.mObject);
    }
    if (ScriptFind('v') != NULL) {
        self->mScript = ScriptNextNumber();
    } else {
        self->mScript = 0;
    }
    self->mBehind = ScriptNumber('r', 0);
    self->mHidden = 0;
    self->mState = 0;
    return 0;
}

void* NewSeenFrom(s32 name, s32 map) {
    SeenFrom* self = ActorNew(8, 0x2000, sizeof(SeenFrom), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SeenFromUpdate, (ActorFunc)SeenFromEnd);
        if (SeenFromInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
