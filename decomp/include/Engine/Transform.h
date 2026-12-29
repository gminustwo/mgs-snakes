#ifndef ENGINE_TRANSFORM_H
#define ENGINE_TRANSFORM_H

#include "Engine/Channel.h"

/* One matrix for everybody ("current"): made from a place and angles, then points and directions are put through it. */

extern Matrix gTransform;

void TransformGet(Matrix* to);
void TransformGet2(Matrix* to);                     /* the same again */
void TransformGetTurned(Matrix* to);                /* rows and columns swapped */
void TransformSet(Matrix* from);
void TransformSetAgain(Matrix* from);         /* the same again */
void TransformMake(Vec4* position, const Angles* angles);         /* turned about z, x, y */
void TransformMove(Vec4* by);                 /* in its own directions */
void TransformTurn(const Angles* angles);           /* about z, x, y, before what it does already */
void TransformTurnYXZ(const Angles* angles);        /* about x, y, z */
void TransformScale(Vec4* by);
void TransformScaleNow(Vec4* by);
void TransformToObject(Object* object);             /* the object goes there */

void TransformVectors(Vec4* from, Vec4* to, s32 count);           /* with their w */
void TransformPoint(Vec4* to, Vec4* from);
void TransformPoints(Vec4* from, Vec4* to, s32 count);
void TransformDirection(Vec4* to, Vec4* from);
void TransformDirections(Vec4* from, Vec4* to, s32 count);

/* What a mirror with this normal does to a matrix, and to a direction. */
void MirrorMatrix(Vec4* normal, Matrix* from, Matrix* to);
void MirrorDirection(Vec4* direction, Vec4* normal, Vec4* to);

/* One bit for each channel that doesn't see it (or isn't on). */
s32 ChannelsMissPoint(Vec4* point, s32 channels);                 /* channels: which to ask, 0: the first */
s32 ChannelsMissBox(Matrix* matrix, Vec4* max, Vec4* min, s32 channels);     /* -1: nobody sees it */
s32 ChannelsMissBoxAll(Matrix* matrix, Vec4* max, Vec4* min);
s32 ChannelMissesObject(Object* object, s32 channel);
s32 ChannelMissesPart(Object* object, s32 part, s32 channel);

void PointToChannel(Vec4* to, Vec4* point, s32 channel);                /* sets the point's w to 1 */
void PointToScreen(Vec4* to, Vec4* point);                              /* 512 x 448 */


#endif
