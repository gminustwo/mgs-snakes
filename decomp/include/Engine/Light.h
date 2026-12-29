#ifndef ENGINE_LIGHT_H
#define ENGINE_LIGHT_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* The lights of a stage come in files ('l', by ModelLoad.c's LightsLoad), others are added for one frame (a shot, a fire). For each thing
   that is drawn the strongest three at its place are put into a Lighting, and what they are into a LightSources: the graphics chip gets
   its lights made from both. */

struct Object;

/* What a thing is lit by. Without a LightSources x, y, z is the direction of a light, not its place. Matrices, as the PlayStation 2 had
   them. */
typedef struct Lighting {
    union {
        struct {
            f32 mX[4];              /* 0x00  where up to three lights are */
            f32 mY[4];              /* 0x10 */
            f32 mZ[4];              /* 0x20 */
            f32 mPower[4];          /* 0x30  the strongest first */
        };
        Matrix mPlaces;
    };
    union {
        Vec4 mColors[4];            /* 0x40  0 to 255; the last one comes from everywhere */
        Matrix mColorRows;
    };
} Lighting;
CHECK_SIZEOF(Lighting, 0x80);

enum { kLightsAtOnce = 3 };

enum {                              /* kinds of lights: a LightSet's and a LightSources' */
    kLightPoint = 1,
    kLightSpot = 2,
    kLightLine = 4,
    kLightDark = 0x10,              /* no light: a place where the others are weaker */
    kLightSetChanged = 0x8000,      /* in a LightSet: LightsSwitch changed one with kLightTells */
    kLightLamp = 0x10000            /* only in a LightSources: set by hand, gets weaker with the distance */
};

typedef struct LightSources {
    s32 mKinds[4];                  /* 0x00 */
    void* mLights[4];               /* 0x10  PointLight, SpotLight ... */
    Vec4 mPlaces[4];                /* 0x20  w: how far away it is. x, y, z only for kLightLine: the nearest point on it */
    s16 mCount;                     /* 0x60 */
    s16 mMode;                      /* 0x62  3: LightGetShade is what comes from everywhere */
} LightSources;
CHECK_SIZEOF(LightSources, 0x64);

/* A light's flags. */
enum {
    kLightObjects = 0x100,          /* it counts for LightsAt */
    kLightTells = 0x200,
    kLightShadows = 0x400,          /* it counts for LightBrightest (a guess: what shadows fall away from) */
    kLightOff = 0x8000
};

typedef union LightColor {
    GXColor c;
    s32 mAll;                       /* red is the highest byte */
} LightColor;

typedef struct PointLight {
    Vec4 mPlace;                    /* 0x00  w: its power */
    LightColor mColor;              /* 0x10 */
    f32 mRadius;                    /* 0x14  nothing is left of it at twice this distance */
    f32 mReach;                     /* 0x18  half the box that it is looked for in */
    s32 mFlags;                     /* 0x1C */
} PointLight;
CHECK_SIZEOF(PointLight, 0x20);

typedef struct SpotLight {
    Vec4 mMax;                      /* 0x00 */
    Vec4 mMin;                      /* 0x10 */
    Vec4 mPlace;                    /* 0x20  w: its power */
    Vec mDirection;                 /* 0x30 */
    f32 mLength;                    /* 0x3C  as mRadius above */
    LightColor mColor;              /* 0x40 */
    f32 mInner;                     /* 0x44  cosines: bright up to here */
    f32 mOuter;                     /* 0x48  dark from here on */
    s32 mFlags;                     /* 0x4C */
} SpotLight;
CHECK_SIZEOF(SpotLight, 0x50);

/* A tube */
typedef struct LineLight {
    Vec4 mMax;                      /* 0x00 */
    Vec4 mMin;                      /* 0x10 */
    Vec4 mPlace;                    /* 0x20  one end; w: its power */
    Vec mDirection;                 /* 0x30 */
    f32 mLength;                    /* 0x3C */
    LightColor mColor;              /* 0x40 */
    f32 mRadius;                    /* 0x44 */
    u8 x48_[4];
    s32 mFlags;                     /* 0x4C */
} LineLight;
CHECK_SIZEOF(LineLight, 0x50);

typedef struct DarkPlace {
    Vec4 mMax;                      /* 0x00 */
    Vec4 mMin;                      /* 0x10 */
    Vec4 mPlace;                    /* 0x20 */
    f32 mRadius;                    /* 0x30 */
    s32 mFlags;                     /* 0x34 */
    u8 x38_[8];
} DarkPlace;
CHECK_SIZEOF(DarkPlace, 0x40);

/* Lights of one kind and the box they shine in. */
typedef struct LightSet {
    Vec4 mMax;                      /* 0x00 */
    Vec4 mMin;                      /* 0x10 */
    s32 mCount;                     /* 0x20 */
    s32 mKind;                      /* 0x24 */
    void* mLights;                  /* 0x28 */
    u8 x2c_[4];
} LightSet;
CHECK_SIZEOF(LightSet, 0x30);

/* An 'l' file */
typedef struct LightResource {
    u8 x00_[0x18];
    s32 mSetCount;                  /* 0x18 */
    u8 x1c_[4];
    LightSet mSets[1];              /* 0x20 */
} LightResource;

/* The light of objects that nobody lit (a direction and its color), and the colors that the balls of gcn_dgd.c show. 0 to 255. */
void LightsReset(void);                                                 /* 7F3BA434  at the start of a stage */
void LightSetAmbient(s32 r, s32 g, s32 b);                              /* 7F3BA5A8  what comes from everywhere */
void LightGetAmbient(GXColor* to);                                      /* 7F3BA658 */
void LightSetShade(s32 r, s32 g, s32 b);                                /* 7F3BA6A8  the same for objects with mMode 3 */
void LightGetShade(GXColor* to);                                        /* 7F3BA6BC */
void LightSetMainDirection(s32 x, s32 y, s32 z);                        /* 7F3BA6DC  any length */
void LightGetMainDirection(Vec* to);                                    /* 7F3BA778 */
void LightSetMain(s32 r, s32 g, s32 b);                                 /* 7F3BA798 */
void LightGetMain(GXColor* to);                                         /* 7F3BA800 */
void LightSetBack(s8 r, s8 g, s8 b);                                    /* 7F3BA84C  from the other side */
void LightGetBack(GXColor* to);                                         /* 7F3BA860 */
void LightSetBallBack(s8 r, s8 g, s8 b);                                /* 7F3BA880  these six only for the ball number 3 */
void LightGetBallBack(GXColor* to);                                     /* 7F3BA894 */
void LightSetBall(s8 r, s8 g, s8 b);                                    /* 7F3BA8B4 */
void LightGetBall(GXColor* to);                                         /* 7F3BA8C8 */
void LightGetBallDirection(Vec* to);                                    /* 7F3BA8E8 */
void LightSetBallDirection(f32 x, f32 y, f32 z);                        /* 7F3BA90C */

/* The stage's */
void LightFilesForget(void);                                            /* 7F3BA920 */
void LightFileAdd(LightResource* file, s32 groups);                     /* 7F3BA950  groups: the maps it belongs to */
void LightsSwitch(Vec4* place, s32 on, f32 radius);                     /* 7F3BC564  those near a place */
void LightsPutOut(Vec4* place, f32 radius);                             /* 7F3BC540 */

/* For one frame; up to 32 of each kind: 0, or -1 when there are more */
void LightsNextFrame(void);                                             /* 7F3BAAC4 */
s32 LightAddWhite(Vec4* place, f32 radius, f32 reach);                  /* 7F3BAB0C */
s32 LightAddPoint(Vec4* place, f32 radius, f32 reach, s32 color, s32 flags);                                    /* 7F3BACD0 */
s32 LightAddSpot(Vec4* place, Vec4* direction, f32 length, f32 inner, f32 outer, s32 color, s32 flags);         /* 7F3BADD8 */

/* What is lit how. sources may be NULL. */
void LightsAt(Vec4* place, Lighting* to, LightSources* sources);        /* 7F3BBF3C */
void LightsAtStill(Vec4* place, Lighting* to, LightSources* sources);   /* 7F3BBF64  only the stage's */
void* LightBrightest(Vec4* lightPlace, Vec4* direction, f32* power, Vec4* place, s32 still);    /* 7F3BBF8C  NULL: there is none */
void LightSourcesClear(LightSources* sources, s32 all);                 /* 7F3BC8F4  all: mMode as well */
Lighting* LightingSpare(void);                                          /* 7F3BD19C  one for lights set by hand (ObjectSetLights) */

void ObjectSetLighting(struct Object* object, Lighting* lighting);      /* 7F3BC518  it is not copied */
void ObjectSetLights(struct Object* object, Lighting* lighting, LightSources* sources);     /* 7F3BD1A8  and for its levels */

/* Gives them to the graphics chip. camera: world to camera. material: 1: a vertex's color is kept, else it is one color. pass 2: without
   the brighter picture of the special goggles (both a guess) */
void LightingUse(LightSources* sources, Mtx camera, Lighting* lighting, s32 material, s32 pass);                /* 7F3BC964 */

#endif
