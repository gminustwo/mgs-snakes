#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* A stage's cameras. The script makes them; Snake walks into the area of one, or the script turns it on, and it films until another
 * one takes over. Two views, one for each channel. */

typedef struct Camera {
    Vec4 mEye;                      /* 0x00 */
    Vec4 mTarget;                   /* 0x10 */
    f32 mZoom;                      /* 0x20 */
    s32 mHeld;                      /* 0x24  1: the eye stands still, 2: the target follows (a guess) */
    u32 mStarted;                   /* 0x28  the later one wins among equals (a guess) */
    u32 mIsOn;                      /* 0x2C */
    struct Camera* x30_;            /* 0x30  the next one of that view and priority, the later ones first */
    void* mBlendIn;                 /* 0x34  functions for the way there, of the eye and of the target (a guess) */
    void* mBlendTarget;             /* 0x38 */
    u16 mFramesIn;                  /* 0x3C */
    u16 mFramesTarget;              /* 0x3E */
    Vec4 mEyeMin, mEyeMax;          /* 0x40  where it may go */
    Vec4 mTargetMin, mTargetMax;    /* 0x60 */
    Angles mAngles;                 /* 0x80 */
    s32 mDistance;                  /* 0x88  from the eye to the target */
    s32 mName;                      /* 0x8C */
    u32 mFlags;                     /* 0x90 */
    s32 mView;                      /* 0x94 */
    s32 mPriority;                  /* 0x98 */
    s32 mFrame;                     /* 0x9C  when it was turned off */
    u8 mEdge;                       /* 0xA0  0: none; 1, 2: it goes along with Snake on x or z between two places */
    u8 xa1_;                        /* 0xA1 */
    u8 xa2_, xa3_;                  /* 0xA2 */
    f32 mEdgeFrom;                  /* 0xA4 */
    f32 mEdgeTo;                    /* 0xA8 */
    f32 mEdgeStep;                  /* 0xAC */
    f32 mEdgePart;                  /* 0xB0 */
    s32 mEdgeTurn;                  /* 0xB4 */
    s32 mEdgeDistance;              /* 0xB8 */
    struct Camera* mOther;          /* 0xBC  what it changes with, see CameraRunCommand */
    s32 mOtherNumber;               /* 0xC0 */
    Angles mEdgeAngles;             /* 0xC4 */
} Camera;
CHECK_SIZEOF(Camera, 0xCC);

enum {
    kCameraEyeStays = 2,
    kCameraEyeBounds = 0x10,
    kCameraTargetBounds = 0x20,
    kCameraRead = 0x2000,           /* the script has set it up once */
    kCameraMovesOn = 0x4000,        /* it was on already when it was turned on */
    kCameraEdgeX = 0x100000,
    kCameraEdgeZ = 0x400000,
    kCameraHasOther = 0x2000000
};

struct CameraView;
/* One step of the way from what the view shows to a camera; the last one clears kViewBlends. */
typedef void (*CameraBlendFunc)(struct CameraView* view, Camera* now, Camera* to);

/* What the actor of all cameras knows about a view. */
typedef struct CameraView {
    Camera mLists[9];               /* 0x000  heads of the lists of its cameras, the highest number counts first */
    u8 x72c_[4];
    Camera mNow;                    /* 0x730  on its way to mCamera */
    u8 x7fc_[4];
    Camera mShown;                  /* 0x800  mNow, shaken and shifted: what ViewGet returns */
    Camera* mCamera;                /* 0x8CC */
    CameraBlendFunc mBlend;         /* 0x8D0 */
    s32 mBlendFrames;               /* 0x8D4  left of it */
    u32 mFlags;                     /* 0x8D8  kView... */
    void* mLook;                    /* 0x8DC  what sets the channel's camera */
} CameraView;
CHECK_SIZEOF(CameraView, 0x8E0);
CHECK_OFFSETOF(CameraView, mCamera, 0x8CC);

enum {                              /* as far as they are known */
    kViewChanges = 1,               /* its camera is chosen anew */
    kViewStopped = 0x10,            /* it stays as it is */
    kViewBlends = 0x100,
    kViewCuts = 0x2000              /* a guess: the next step goes there at once */
};

typedef struct CameraWork {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    CameraView mViews[2];           /* 0x20 */
} CameraWork;

extern CameraWork* gCameraWork;                             /* 80557610  NULL: none */
extern Vec4 gCameraFollowed[2];                             /* 8055775C  what each view's camera follows (Snake) */

Camera* CameraFind(s32 name);                               /* 7F024B78  NULL: none */
Camera* ViewGet(s32 index);                                 /* 7F026F5C  eye, target, zoom and what follows, now */
Camera* ViewCamera(s32 view);                               /* 7F026F84 */
void ViewChange(s32 view);                                  /* 7F026B18  its camera is chosen anew */
void ViewsInit(void);                                       /* 7F0256F8 */
void BlendCut(CameraView* view, Camera* now, Camera* to);   /* 7F025BD4  a CameraBlendFunc: at once */
void BlendBy4(CameraView* view, Camera* now, Camera* to);   /* 7F025C1C  the usual way (Game/CameraBlend.c), */
void BlendToEye(CameraView* view, Camera* now, Camera* to); /* 7F026180  and into the first person */
CameraWork* NewCameraWork(void);                            /* 7F02583C */
s32 CameraMakeOther(Camera* camera, s32 number);            /* 7F027088  -1: no memory */
void CameraFreeOther(Camera* camera);                       /* 7F0270E4 */
void CameraSetBlend(Camera* camera, s32 in, s32 target, s32 frames, s32 targetFrames);      /* 7F026928 */
void ViewSetBlendIn(s32 view, void* func, u16 frames);      /* 7F026FB0 */
void ViewSetBlendTarget(s32 view, void* func, u16 frames);  /* 7F026FD4 */
void CameraGetPose(Camera* camera, Vec4* target, Angles* angles, s32* distance);            /* 7F026CD8  from the eye and target */
void CameraGetAngles(Camera* camera, Vec4* target, Angles* angles, s32* distance);          /* 7F026D8C  the same, not the distance */
void CameraPlaceEye(Camera* camera, Vec4* target, Angles* angles, s32* distance);           /* 7F026E70  from the others */
void* CameraHold(Camera* camera, s32 frames, u32 started);  /* 7F03AC98  a copy goes on for that long */
void CameraPlaceTarget(Camera* camera, Vec4* target, Angles* angles, s32* distance);        /* 7F026E24 */
void CameraCopyPose(Camera* to, Camera* from);              /* 7F026FF8  eye, target, angles, distance, zoom */
void CameraSet(Camera* camera, Vec4* eye, Vec4* target, f32 zoom, s32 held, s32 isOn);      /* 7F026AC0 */
void CameraSetKind(Camera* camera, s32 held, s32 flags);    /* 7F026EBC */
void CameraSetEyeBounds(Camera* camera, Vec* bounds);       /* 7F026EC8  least, most */
void CameraSetTargetBounds(Camera* camera, Vec* bounds);    /* 7F026EFC */
void CameraSetAngles(Camera* camera, Angles* angles);       /* 7F026F30 */
void CameraSetDistance(Camera* camera, s32 distance);       /* 7F026F4C */
void CameraSetZoom(Camera* camera, f32 zoom);               /* 7F026F54 */
void ViewStop(s32 view);                                    /* 7F026BB8  stays as it is until ViewGoOn */
void ViewGoOn(s32 view);                                    /* 7F026B70 */
void fn_7F026B44(s32 view);                                 /* sets kViewCuts */
void fn_7F02705C(s32 view);                                 /* sets 0x8000 of its flags */
void VecClamp(Vec4* v, Vec4* min, Vec4* max);               /* 7F026BE4  x, y, z */
void VecClampAround(Vec4* v, Vec4* middle, Vec4* range);    /* 7F026C6C */
Camera* CameraNew(s32 name, s32 view, s32 priority, u32 started);   /* 7F03ABC8  an actor with a camera that isn't the script's; NULL: there is one */
void* NewCameraActor(s32 name);                             /* 7F03AB00  the script's command: it says the rest */
Camera* fn_7F024B28(s32 name, s32 view);                    /* the view's one of that name, or NULL */
void fn_7F02593C(Camera* camera, s32 name, s32 view, s32 priority, u32 started);    /* the view gets it */
void fn_7F0259FC(Camera* camera);                           /* the view loses it */
extern s32 gCameraHeld[2];                                  /* 80557720  each view's frames left of it */

void ViewSetSizes(s32 view, f32 first, f32 second);         /* 7F013444  below 0: left as it is */
void ViewSetShift(s32 view, f32* by);                       /* 7F013490 */
s32 ViewsAbove(f32 height);                                 /* 7F117284  bits for Object's mHidden: the views from above it */

#endif
