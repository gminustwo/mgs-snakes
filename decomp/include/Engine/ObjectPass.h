#ifndef ENGINE_OBJECTPASS_H
#define ENGINE_OBJECTPASS_H

#include "Engine/Channel.h"

/* Two of a channel's passes, and what objects of the same model share while they are drawn. */

extern s32 gModelCount;                     /* models that have display lists now */
extern u32 gModels[];                       /* their numbers (mResource) */
extern Object* gModelOwners[];              /* the object each one was made from */
extern s32 gSkinModelCount;                 /* the same for another kind of lists */
extern u32 gSkinModels[];

void ObjectPassBlended(Channel* channel, s32 buffer);
void ObjectPassAdded(Channel* channel, s32 buffer);
s32 ObjectHasLists(Object* object);
s32 ObjectModelIndex(Object* object, s32 count, u32* resources);
void ObjectForget(Object* object);          /* it goes: nothing may be drawn with its lists */
void fn_7F3ADA9C(Object* object);

/* What the drawing of objects remembers from one to the next. */
typedef struct PassState {
    s32 x0_;
    s32 mRound;                     /* 0x04  every pass goes over its objects twice */
    s32 mAdded;                     /* 0x08 */
    s32 xc_;                        /* 0x0C  1 while display lists are made: the color stage goes with them (a guess) */
    s32 mState;                     /* 0x10  -1: nothing is known */
    s32 x14_;                       /* 0x14  2 stages: 0 the first, 1 the second */
} PassState;

extern PassState lbl_80561AB4;

#endif
