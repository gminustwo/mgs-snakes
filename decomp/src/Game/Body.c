#include "Game/Body.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"

/* What most actors with a model are made of: an object, the motion it plays, and where the motion takes it. */


void fn_7F04272C(Body* body, s32 name, s32 flags) {
    s32 i;

    body->mObject = ObjectNew(ResourceGet(ResourceId(name, 'k')), flags, 0);
    if (body->mObject == NULL) {
        return;
    }
    for (i = 0; i < body->mObject->mPartCount; i++) {
        body->mObject->mParts[i].mMatrix.mRow[3].x = body->mObject->mParts[i].mModel->x20_.x;
        body->mObject->mParts[i].mMatrix.mRow[3].y = body->mObject->mParts[i].mModel->x20_.y;
        body->mObject->mParts[i].mMatrix.mRow[3].z = body->mObject->mParts[i].mModel->x20_.z;
    }
    ObjectShow(body->mObject);
    body->mFlags = 0;
    body->mTextureSet = 0x7FFFFFFF;
}

void fn_7F0427FC(Body* body) {
    TransformToObject(body->mObject);
    if (body->mTextureSet != gCurrentMap) {
        body->mTextureSet = gCurrentMap;
        ObjectUseTextures(body->mObject, gCurrentMap);
        if (body->mShadow != NULL) {
            body->mShadow->mTextures = CurrentTexture(gCurrentMap);
        }
    }
    if (body->mMotion != NULL) {
        fn_7F10F9E8(body->mMotion, body->mObject, body->mShadow);
        ObjectPose(body->mMotion, body->mObject);
        body->mHeight = body->mMotion->mHeight;
        if (body->mStep != NULL && !(body->mFlags & 1)) {
            body->mStep->x = body->mMotion->mStep.x;
            body->mStep->z = body->mMotion->mStep.z;
            body->mStep->w = body->mMotion->mStep.w;
        }
        if (body->mShadow != NULL) {
            TransformGet2(&body->mShadow->mMatrix);
            body->mShadow->mBuffer = 1 - body->mShadow->mBuffer;
            fn_7F1103C8(body->mMotion, body->mShadow);
        }
    }
}

void fn_7F04291C(Body* body) {
    if (body->mMotion != NULL) {
        fn_7F10F9E8(body->mMotion, body->mObject, body->mShadow);
        body->mHeight = body->mMotion->mHeight;
        if (body->mStep != NULL && !(body->mFlags & 1)) {
            body->mStep->x += body->mMotion->mStep.x;
            body->mStep->z += body->mMotion->mStep.z;
            body->mStep->w += body->mMotion->mStep.w;
        }
    }
}

void fn_7F0429C4(Body* body) {
    TransformToObject(body->mObject);
    if (body->mTextureSet != gCurrentMap) {
        body->mTextureSet = gCurrentMap;
        ObjectUseTextures(body->mObject, gCurrentMap);
        if (body->mShadow != NULL) {
            body->mShadow->mTextures = CurrentTexture(gCurrentMap);
        }
    }
    if (body->mMotion != NULL) {
        ObjectPose(body->mMotion, body->mObject);
        if (body->mStep != NULL) {
            body->mStep->x = 0.0f;
            body->mStep->z = 0.0f;
            body->mStep->w = 0.0f;
        }
        if (body->mShadow != NULL) {
            TransformGet2(&body->mShadow->mMatrix);
            body->mShadow->mBuffer = 1 - body->mShadow->mBuffer;
            fn_7F1103C8(body->mMotion, body->mShadow);
        }
    }
}

void fn_7F042AAC(Body* body) {
    if (body->mMotion != NULL) {
        fn_7F11073C(body->mMotion);
        body->mMotion = NULL;
    }
    if (body->mObject != NULL) {
        ObjectHide(body->mObject);
        ObjectFree(body->mObject);
        body->mObject = NULL;
    }
    if (body->mShadow != NULL) {
        body->mShadow = NULL;
    }
}

void fn_7F042B20(Body* body, Lighting* light) {
    if (body->mObject != NULL) {
        ObjectSetLighting(body->mObject, light);
    }
    if (body->mShadow != NULL) {
        body->mShadow->mLight = light;
    }
}

void fn_7F042B6C(Body* body, Vec4* step) {
    body->mStep = step;
}

/* The body hangs on a part of another one and is lit as it is. No parent or part < 0: it is free again. */
void fn_7F042B74(Body* body, Body* parent, s32 part) {
    Object* object = body->mObject;

    if (parent == NULL || part < 0) {
        object->mParent = NULL;
        ObjectSetLighting(object, NULL);
        LightSourcesClear(&object->mLights, 1);
    } else {
        Object* to = parent->mObject;

        object->mParent = &to->mParts[part].mMatrix;
        ObjectSetLighting(object, to->mLight);
        object->mLights = to->mLights;
    }
}

void fn_7F042C1C(Body* body, void* turns) {
    body->mObject->mTurns = turns;
}

void BodyNothing(Body* body, s32 name, s32 flags) {
}

void fn_7F042C2C(Body* body, s32 layers, s32 name, s32 flags) {
    if (body->mMotion != NULL) {
        fn_7F11073C(body->mMotion);
    }
    if (layers <= 0) {
        layers = 1;
    }
    body->mMotion = fn_7F10F760(body->mObject, layers, name, flags);
}

/* The first layer always moves all bones. */
void fn_7F042C94(Body* body, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    if (body->mMotion != NULL) {
        if (layer == 0) {
            bones = -1;
        }
        if (number >= 0) {
            fn_7F110778(body->mMotion, layer, number, r6, bones);
        } else {
            fn_7F110AA0(body->mMotion, layer);
        }
        if (frames != 0) {
            fn_7F110B00(body->mMotion, frames, bones);
        }
    }
}
