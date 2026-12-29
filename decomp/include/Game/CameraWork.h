#ifndef GAME_CAMERAWORK_H
#define GAME_CAMERAWORK_H

#include "Engine/Actor.h"
#include "Game/Camera.h"

enum { kCameraIsGone = 0x40000000 };        /* Camera.mFlags: it was forgotten already */

struct Channel;
typedef void (*CameraLookFunc)(struct Channel* channel, Vec4* eye, Vec4* target, f32 zoom);

void CameraRemember(Camera* camera);        /* 7F024A58  puts it on the list that CameraFind goes through */
void CameraForget(u32 name);                /* 7F024A80 */

/* by view */
extern f32 gViewFirstSize[4], gViewSecondSize[4];   /* 7F4703F8, 7F470408  see ViewSetSizes */
extern f32 lbl_7F470418[4];                 /* what Snake's hands move gViewFirstSize to (a guess), 0: nothing */
extern s32 gViewIsShifted[4];               /* 8055769C */
extern Vec4 gViewShift[2];                  /* 805576AC */
extern s32 FirstPersonFlag[4];              /* 8055772C */
extern Angles FirstPersonPitch[2];          /* 8055774C  all of its angles; x: up is negative */

extern Actor* gCameraHolder;                /* 80557728  what CameraHold made last */

extern s32 lbl_80557734;            /* the camera's distance */

#endif
