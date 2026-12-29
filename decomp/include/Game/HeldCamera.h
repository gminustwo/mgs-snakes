#ifndef GAME_HELDCAMERA_H
#define GAME_HELDCAMERA_H

#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"

/* The camera as an item, held up by Snake (Game/HeldCamera.c). */
typedef struct HeldCamera {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Control* mControl;              /* 0x5C */
    Body** mHolder;                 /* 0x60 */
    s32* mPart;                     /* 0x64 */
    s32 x68_;                       /* 0x68 */
    Camera* mEyes;                  /* 0x6C  the camera that looks out of his eyes (a guess) */
    Camera* mCamera;                /* 0x70 */
    Pad* mPad;                      /* 0x74 */
    u16 mState;                     /* 0x78 */
    u16 mTime;                      /* 0x7A  frames in this state */
    s32 mView;                      /* 0x7C */
    s32 mLast;                      /* 0x80  0x80: no picture may be taken */
    s32 x84_;                       /* 0x84  what the message 2 says */
    ActorFunc mShow;                /* 0x88 */
    s32 mItem;                      /* 0x8C */
    s32 mFlags;                     /* 0x90  1: the display's flags are pushed */
    s32 mWait;                      /* 0x94  frames until the next picture */
    void* mZoom;                    /* 0x98  the actor that moves mCamera */
    void* mOverlay;                 /* 0x9C */
} HeldCamera;
CHECK_SIZEOF(HeldCamera, 0xA0);

void* NewHeldCamera(Control* control, Body** holder, s32* part, s32 x68);   /* 7F244340 */

#endif
