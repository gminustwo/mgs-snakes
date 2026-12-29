#ifndef ENGINE_INSTANCES_H
#define ENGINE_INSTANCES_H

#include "Engine/DrawHook.h"

/* One mesh of a model drawn many times, each time at a place of its own and in a color of its own, without lights: grains, splinters,
   casings. */

typedef struct Instance {
    Matrix mMatrix;                 /* 0x00 */
    s32 r, g, b;                    /* 0x40  0 to 255 */
    s32 mAlpha;                     /* 0x4C  0 to 128; 0 is not opaque but nothing at all */
} Instance;
CHECK_SIZEOF(Instance, 0x50);

enum {
    kInstancesNotIn = 0x10,         /* << channel: not drawn there */
    kInstancesPlain = 0x100,        /* they don't hide what is behind them, whatever their alpha */
    kInstancesCutOut = 0x200        /* pixels with an alpha below 16 aren't drawn */
};

typedef struct Instances {
    s32 mFlags;                     /* 0x00 */
    s32 mCount;                     /* 0x04 */
    s32 mGroups;                    /* 0x08  the maps they are drawn in; 0 after InstancesNew */
    s32 xc_;                        /* 0x0C */
    s32 mTextureSet;                /* 0x10 */
    s16 mPositionCount;             /* 0x14 */
    s16 mNormalCount;               /* 0x16 */
    s16 mTexCoordCount;             /* 0x18 */
    s16 mListSize;                  /* 0x1A */
    void* mPositions;               /* 0x1C  the model's */
    void* mNormals;                 /* 0x20 */
    void* mTexCoords;               /* 0x24 */
    void* mList;                    /* 0x28  the mesh as a display list, made when it is drawn first */
    struct Texture* mTexture;       /* 0x2C */
    ModelMesh* mMesh;               /* 0x30 */
    u8 x34_[0x20];
    Instance mInstances[1];         /* 0x54  mCount */
} Instances;
CHECK_OFFSETOF(Instances, mInstances, 0x54);

void InstancesInit(void);
Instances* InstancesNew(ModelMesh* mesh, s32 flags, s32 count, s32 xc, Model* model);
void InstancesFree(Instances* instances);           /* at the end of the frame */
s32 InstancesShow(Instances* instances);            /* every frame from now on; -1 before InstancesInit */
void InstancesHide(Instances* instances);

#endif
