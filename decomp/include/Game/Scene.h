#ifndef GAME_SCENE_H
#define GAME_SCENE_H

#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/MotionStream.h"
#include "Game/SceneArgs.h"

/* Cutscenes that run in the game's own graphics. They are read from the disk (demo.dat) like speech: for each frame a list of blocks
   says which figures there are, how each of their bones stands, what the camera sees, and what else begins or ends. */

typedef struct SceneBlock {
    s32 mKind;                      /* 0x00  kSceneAlways: read it also in a frame that is skipped */
    s32 mSize;                      /* 0x04  to the next block */
    s32 mName;                      /* 0x08 */
    s32 mIsRead;                    /* 0x0C */
    s32 mNumbers[4];                /* 0x10 */
} SceneBlock;
CHECK_SIZEOF(SceneBlock, 0x20);

enum { kSceneAlways = 0x80000000 };

enum {                              /* the kinds of blocks */
    kSceneOver,
    kSceneFrameEnd,
    kSceneCommand,
    kSceneView,                     /* what a camera sees */
    kSceneFigure,
    kScenePose,
    kSceneEffect,
    kScenePackedPoses,
    kSceneBlocks
};

/* How the parts of a figure stand is a BonePose (Game/MotionStream.h): a quaternion, a place or both for each part. Its mKind: */
enum { kPoseTurns = 1, kPosePlaces = 2, kPosePacked = 4 };

typedef struct SceneViewEntry {
    s32 mName;                      /* 0x0 */
    s32 mNumber;                    /* 0x4  which camera */
    s32 x8_;
    SceneBlock* mBlock;             /* 0xC */
} SceneViewEntry;

typedef struct SceneFigureEntry {
    s32 mName;                      /* 0x0 */
    void* mActor;                   /* 0x4 */
    s32 x8_;
} SceneFigureEntry;

typedef struct ScenePoseEntry {
    s32 mName;                      /* 0x0 */
    BonePose* mPose;                /* 0x4 */
} ScenePoseEntry;

typedef struct SceneEffectEntry {
    s32 mName;                      /* 0x0 */
    void* mActor;                   /* 0x4 */
} SceneEffectEntry;

typedef struct Scene {
    void* mActor;                   /* 0x0000  what plays it; owns the figures and effects */
    s32 mIsOver;                    /* 0x0004 */
    s32 mIsFrameDone;               /* 0x0008 */
    s32 mViewCount;                 /* 0x000C */
    s32 mFigureCount;               /* 0x0010 */
    s32 mPoseCount;                 /* 0x0014 */
    s32 mEffectCount;               /* 0x0018 */
    SceneViewEntry mViews[8];       /* 0x001C */
    SceneFigureEntry mFigures[256]; /* 0x009C */
    ScenePoseEntry mPoses[256];     /* 0x0C9C */
    SceneEffectEntry mEffects[512]; /* 0x149C */
    s32 mNumbers[64];               /* 0x249C  the script's "p" */
    s32 mIsChanged;                 /* 0x259C  figures have other models or things than recorded (Game/SceneNames.c) */
} Scene;
CHECK_OFFSETOF(Scene, mPoses, 0xC9C);
CHECK_SIZEOF(Scene, 0x25A0);

/* Game/ScenePlayer.c */
extern u8 lbl_805732E0;                                     /* bit 0: with lbl_805732DC, gear forgets how it swung (Game/GearPieces.c) */
extern s32 lbl_805732E8;                                    /* the name of the DemoEffect there is (Game/DemoEffect.c), or 0 */
extern s32 lbl_805732E4;                                    /* bit 0: strips of cloth begin anew (Game/ClothStrip.c) */
Scene* fn_7F197F08(void);                                   /* the one that runs, or NULL */
void* fn_7F1981B0(s32 name, s32 map);                       /* starts one, from a script */

/* Game/SceneBlocks.c */
void SceneReadCommand(Scene* scene, SceneBlock* block);     /* 7F1981D0 */
void SceneReadEffect(Scene* scene, SceneBlock* block);      /* 7F198264 */
void SceneEndEffect(void* effect);                          /* 7F198358 */

/* Game/SceneSettings.c. The effects of Game/SceneThings.h that only set something */
s32 fn_7F198404(void);                                      /* nothing */
s32 fn_7F19840C(const s32* values);                         /* the light of shaded objects */
s32 fn_7F198440(const s32* color, const Vec4* direction);   /* the light on balls */
s32 fn_7F198524(void);                                      /* the current map */
typedef struct ScenePlace {
    Vec mPosition;                  /* 0x00 */
    f32 xc_;
    Angles mTurn;                   /* 0x10 */
} ScenePlace;
void fn_7F198534(const ScenePlace* from, Matrix* to);

/* Game/SceneNames.c */
enum { kSceneNames = 32 };
void SceneReadView(Scene* scene, SceneBlock* block);        /* 7F198648 */
SceneBlock* fn_7F198680(s32 number);                        /* what that camera sees, or NULL */
void SceneNamesClear(void);                                 /* 7F1986F0 */
void SceneNamesRead(s32 letter);                            /* 7F198754  pairs from the script: a model or motion, and what comes in its place */
extern s32 gSceneNameCount;                                 /* 805732F0 */
extern s32 gSceneThingCount;                                /* 805732F4 */
extern s32 gSceneThingsTo[kSceneNames];                     /* 805732F8 */
extern s32 gSceneThingsFrom[kSceneNames];                   /* 80573378 */
extern s32 gSceneNamesTo[kSceneNames];                      /* 805733F8 */
extern s32 gSceneNamesFrom[kSceneNames];                    /* 80573478  the top byte: the letter, from 'a' on; the highest bit: see SceneFigureInit */

/* Game/ScenePoses.c */
void SceneReadPose(Scene* scene, SceneBlock* block);        /* 7F1987F4 */
void SceneReadPackedPoses(Scene* scene, SceneBlock* block); /* 7F198814 */
BonePose* fn_7F198874(s32 name);                           /* a figure's first one, or NULL */
BonePose* fn_7F198908(void);                               /* its next one */

/* Game/SceneFigures.c. More of them are in Game/SceneArgs.h */
void SceneReadFigure(Scene* scene, SceneBlock* block);      /* 7F199138 */
void SceneEndFigure(s32 name);                              /* 7F1992E4 */
void SceneTellFigure(s32 name, s32 value);                  /* 7F19938C  kFigureHide */

enum {                              /* what a figure is asked */
    kFigureHide = 1,
    kFigureControl = 2,
    kFigureBody = 3,
    kFigureMatrix = 4,
    kFigureObject = 5,
    kFigurePart = 6,
    kFigureLighting = 7,
    kFigureShadow = 8
};

/* Game/SceneRead.c */
void SceneRead(Scene* scene, SceneBlock* block, s32 isShown);   /* 7F19953C  one frame. Not shown: only the blocks with kSceneAlways */

/* Game/SceneThing.c */
void* SceneNewEffect(SceneBlock* block, void* owner);       /* 7F199678 */

/* Game/SceneList.c: things that are found by a number */
typedef struct SceneListed {
    Vec4 mAt;                       /* 0x00  what a gun shoots at (Game/DemoGun.c) */
    u8 x10_[8];
    s32 mNumber;                    /* 0x18 */
    struct SceneListed* mNext;      /* 0x1C */
} SceneListed;
void SceneListClear(void);                                  /* 7F1998C4 */
void fn_7F1998EC(s32 number, SceneListed* thing);           /* adds one */
void fn_7F199914(SceneListed* thing);                       /* takes it out */

/* Game/SceneActor.c */
void* NewSceneActor(s32 name, s32 control, s32 motions, s32 model, s32 flags);      /* 7F19A85C */

#endif
