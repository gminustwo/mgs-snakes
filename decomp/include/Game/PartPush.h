#ifndef GAME_PARTPUSH_H
#define GAME_PARTPUSH_H

#include "Engine/Object.h"

/* Keeps points (of hair, cloth and the like: a guess) out of a figure: each of its parts counts as the ellipsoid that fills the part's box.
   "inverses" are the parts' matrices turned around, one for each. "size" makes the ellipsoids larger or smaller. All return 1 if the
   point was moved. */

/* Straight out from the ellipsoid's middle. */
s32 PartPush(Vec4* at, ModelPart* part, const Matrix* matrix, const Matrix* inverse, f32 size);                         /* 7F0FC938 */
s32 PartsPushSlow(Vec4* to, Vec4* from, Object* object, f32 size);                                                      /* 7F0FCC3C  makes the inverses */
s32 PartsPush(Vec4* to, Vec4* from, Object* object, f32 size, Matrix* inverses);                                        /* 7F0FCD2C */
s32 PartsPushOfModel(Vec4* to, Vec4* from, Model* model, Object* object, f32 size, Matrix* inverses);                   /* 7F0FCDEC  the sizes of another model */
s32 PartNumberPush(Vec4* to, Vec4* from, Object* object, s32 part, Matrix* inverse, f32 size);                          /* 7F0FCEA8 */
s32 PartNumberPushOfModel(Vec4* to, Vec4* from, Model* model, Object* object, s32 part, Matrix* inverse, f32 size);     /* 7F0FCF10 */

/* Along the way to "before", as far as the ellipsoid's surface (a guess). */
s32 fn_7F0FB360(Vec4* at, Vec4* before, ModelPart* part, Matrix* matrix, Matrix* inverse, f32 size);
s32 PartsPushBack(Vec4* to, Vec4* from, Vec4* before, Object* object, Matrix* inverses, f32 size);                      /* 7F0FB64C */
s32 PartsPushBackOfModel(Vec4* to, Vec4* from, Vec4* before, Model* model, Object* object, Matrix* inverses, f32 size); /* 7F0FB714 */
s32 PartNumberPushBack(Vec4* to, Vec4* from, Vec4* before, Object* object, s32 part, Matrix* inverse, f32 size);        /* 7F0FB7D8 */
s32 PartNumberPushBackOfModel(Vec4* to, Vec4* from, Vec4* before, Model* model, Object* object, s32 part, Matrix* inverse,
                              f32 size);                                                                                /* 7F0FB850 */

#endif
