#ifndef GAME_HITEFFECTS_H
#define GAME_HITEFFECTS_H

#include "Engine/Math.h"

/* What is seen and heard where a shot hits, by the kind of target or ground. A stage's effects put their functions in the table. */

typedef void (*HitEffectFunc)(const Matrix* at, const Vec4* direction, s32 kind);
struct ControlWall;                     /* Game/Walls.h: what was hit, the other one is NULL */
typedef void (*HitEffect2Func)(Matrix* at, struct ControlWall* wall, struct ControlWall* floor);

void HitEffectAdd(HitEffectFunc func, s32 kind);                        /* 7F0180E0 */
void HitEffect(s32 kind, const Matrix* at, const Vec4* direction);      /* 7F018110 */
void HitEffect2Add(HitEffect2Func func, s32 kind);                      /* 7F01838C */
void HitEffect2(s32 kind, Matrix* at, struct ControlWall* wall, struct ControlWall* floor);            /* 7F0183BC */

extern s32 gHitResult;                  /* 805566B0  MaterialSound.mResult of the last hit's sound, 0: it had none. From 9 on bullets take it for the
                                         * strength of their noise */

/* A material's sound. */
typedef struct MaterialSound {
    u16 mSound;                         /* 0x0  0xFFFF: none; 0: LiquidEffects.c takes the material's number instead */
    u8 mResult;                         /* 0x2 */
    u8 x3_;
} MaterialSound;

void fn_7F114248(MaterialSound* out, s32 material, s32 r5, s32 r6, s32 r7);

extern s32 lbl_805803C0;                /* 1 while Liquid's lamps break: other splinters (a guess) */
void fn_7F1E088C(const Matrix* at);     /* splinters (a guess); Game/MantisThing.c gives it a second argument, which it ignores */

#endif
