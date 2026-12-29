#ifndef ENGINE_VECTORWORK_H
#define ENGINE_VECTORWORK_H

#include "Engine/Math.h"

/* What the PlayStation 2's code kept in the registers of its vector unit (a guess: some thirty functions of hair, cloth and the like
   work with them, and nobody expects anything there afterwards). */
extern f32 gVuQuotient;                     /* 80561C80 */
extern Matrix gVuMatrix3;                   /* 80561C84 */
extern Matrix gVuMatrix2;                   /* 80561CC4 */
extern Matrix gVuMatrix;                    /* 80561D04 */
extern Vec4 gVuVec3;                        /* 80561D44 */
extern Vec4 gVuVec2;                        /* 80561D54 */
extern Vec4 gVuVec;                         /* 80561D64 */

#define kHuge 1e24f                         /* stands for 1 / 0 */

INLINE f32 DivideByRoot(f32 square, f32 x) {
    f32 root = SqrtAbs(square);

    return root != 0.0f ? x / root : kHuge;
}

#endif
