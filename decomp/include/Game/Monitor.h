#ifndef GAME_MONITOR_H
#define GAME_MONITOR_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* The cutscene in which the player turns and changes surveillance cameras: the picture of up to five of them, with what a monitor and
   a recorder show on top of it. */

struct MonitorCamera;                                       /* the camera on the wall, NewMonitorCamera (Game/SceneActors.h) */

/* What a surveillance camera sees. Only what is used here is known. */
typedef struct MonitorView {
    u8 x00_[0x14];
    f32 mZoom;                      /* 0x14 */
    f32 mRoll;                      /* 0x18  radians */
    u8 x1c_[4];
    Vec4 mEye;                      /* 0x20 */
    Vec4 mTarget;                   /* 0x30 */
} MonitorView;

MonitorView* MonitorCameraView(struct MonitorCamera* camera);               /* 7F1AA8D4  Game/MonitorCamera.c */
s32 fn_7F1AA8DC(struct MonitorCamera* camera);                              /* its greatest zoom */
void MonitorCameraCorners(struct MonitorCamera* camera, Vec4* to);          /* 7F1AA8F8  what may be seen: four corners, and the first again */

extern s8 gMonitorIsRunning;                                /* 80575810  the scene shows surveillance cameras */

void* NewMonitor(s32 name);                                 /* 7F1B6E2C  NULL: there is one */
void MonitorGetAngles(Angles* to);                          /* 7F1B6034 */
f32 MonitorZoom(void);                                      /* 7F1B6064 */
s32 MonitorNumber(void);                                    /* 7F1B6078  the camera that is shown, 0 to 4 */
MonitorView* MonitorGetView(void);                          /* 7F1B608C  the same one's */
s32 MonitorAddCamera(struct MonitorCamera* camera, s32 number);     /* 7F1B60CC */
void MonitorRemoveCamera(struct MonitorCamera* camera);     /* 7F1B60F4 */

/* what covers its picture; kind: when it is drawn (7F234510) */
void* NewMonitorLines(s32 kind, s32 isOn);                  /* 7F1B7480  dark lines, and two bars that run down */
void* NewMonitorSwitch(s32 top, s32 bottom, s32 speed, s32 kind);   /* 7F1B7910  the picture opens from the middle and closes (a guess) */
void* NewGrayBars(s32 name, s32 kind);                      /* 7F1B7CC8  eight, from black to white */
void* NewViewVTRDisplay(s32 kind);                          /* 7F1B84C0  a recorder's time and signs */

#endif
