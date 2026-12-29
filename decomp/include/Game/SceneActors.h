#ifndef GAME_SCENEACTORS_H
#define GAME_SCENEACTORS_H

#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/Body.h"

/* Actors that cutscenes start (Game/SceneEffects.c has a function for each) and little else uses. NULL: no memory. Messages, for those that
   take them: a number and words, the first word is the number again; 0 shows, 1 hides. */

struct MonitorCamera;

/* What most of them begin with. The makers of GasLeak and SparkSpray set this matrix too, though those have theirs 4 bytes further on. */
typedef struct PlacedActor {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
} PlacedActor;

void* NewStutter(s32 time, s32 period);                     /* 7F1A8BF0  the picture moves on only now and then; 300 a second */
void* NewFilmGrain(s32 stage);                              /* 7F1A92E0  noise over the picture; stage: for fn_7F234510 */
void* NewCameraDrops(s32 withWater, s32 r4, s32 timeMin, s32 timeMax, s32 sizeMin, s32 sizeMax, s32 brightMin, s32 brightMax,
                     u32 color);                            /* 7F1AA410  drops of snow on the camera's glass; withWater: they melt */
void* NewGasLeak(const Matrix* at, f32 size, f32 strength, f32 jet);                        /* 7F1AA7A8  gas comes out, by messages */
/* 7F1AAC5C  a surveillance camera, one of five. The four are corners of what it may be turned to (a guess). */
void* NewMonitorCamera(const Matrix* at, f32 zoom, f32 roll, s32 number, f32 f3, const Vec4* a, const Vec4* b, const Vec4* c, const Vec4* d);
void* NewSceneOtacon(s32 name, Body* body, s32 flags);       /* 7F1AAE78  Otacon's hair (2) and a part that swings (1 or 2) */
void* NewNaomiHair(s32 name, Body* body, s32 flags);        /* 7F1AAFD8  1: "nao_hair" */
/* 7F1ABF50  a cloud of gas that comes out there and drifts. life and fade: frames */
void* NewBombGas(Matrix at, s32 life, s32 fade, s32 darkest, s32 brightest, s32 alpha, f32 size, f32 speed);
void* NewSparkSpray(const Matrix* at, Vec4* color);         /* 7F1AC304  bits that fly off, by messages; doubles color->w */
/* 7F1AD6F8  bits of a model (name) that fall and bounce, count at most, from a box of this size; by messages */
void* NewScatter(const Matrix* at, s32 count, f32 width, f32 height, f32 depth, f32 scaleMin, f32 scaleMax, f32 gravity, s32 name);
struct Scatter;
void ScatterStart(struct Scatter* self, s32 message, s32* words, const Matrix* at);      /* 7F1AD100  the message 0 from an actor that has one itself */

#endif
