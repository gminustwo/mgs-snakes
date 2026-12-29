#include "Engine/View.h"
#include "Game/ViewRange.h"

/* How far the camera sees, and the fog's range: two of a scene's effects (Game/SceneEffects.c) that make no actor. */

extern f32 lbl_8057468C, lbl_80574688;      /* only set here */
extern f32 lbl_80574694, lbl_80574690;      /* the last nearest and farthest */
extern f32 lbl_8057469C, lbl_80574698;      /* the fog's range while lbl_805746A0 is set */
extern s32 lbl_805746A0;

void* fn_7F19D144(f32 a, f32 b) {
    lbl_8057468C = a;
    lbl_80574688 = b;
    return NULL;
}

void* fn_7F19D160(f32 a, f32 b, f32 nearest, f32 farthest) {
    fn_7F19D144(a, b);
    if (lbl_805746A0 != 0) {
        gFogStart = lbl_8057469C;
        gFogEnd = lbl_80574698;
    } else {
        lbl_80574694 = nearest;
        lbl_80574690 = farthest;
        ViewSetDepth(nearest, farthest);
    }
    return NULL;
}
