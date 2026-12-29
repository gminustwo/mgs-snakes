#ifndef ENGINE_REFRACTION_H
#define ENGINE_REFRACTION_H

#include "Engine/Channel.h"
#include "Engine/ObjectDraw.h"
#include "Sdk/MTX.h"

/* Objects that show what is behind them, bent by waves (somebody in optical camouflage). Such an object is not drawn by the usual
   passes; a hook of the channels does it. The functions do nothing for an object that isn't one of them. */


void RefractionInit(void);
s32 RefractionAdd(Object* object, GXColor color, s8 xc);        /* its number if it was one already, else 1; -1: no room */
void RefractionRemove(Object* object);
s32 RefractionFind(Object* object);                             /* -1: it isn't one */

void RefractionSetColor(Object* object, GXColor color);
void RefractionSetXC(Object* object, s8 value);
void RefractionSetMatrix(Object* object, Mtx matrix);           /* copied */
void RefractionSwitchMatrix(Object* object);                    /* that one in place of gIdentityMatrix, or back */
void RefractionSwitchShadow(Object* object);                    /* its mShadow is drawn as well, or no longer */
void RefractionSetAdded(Object* object, s8 on);                 /* 1: a picture's light instead of what is behind */
void RefractionSetAlpha(Object* object, s8 alpha);              /* for those */

/* any of the pointers may be NULL */
void RefractionGet(Object* object, GXColor* color, Mtx matrix, s8* xc, s8* ownMatrix, s8* shadow);
void RefractionGetAdded(Object* object, s8* added, s8* alpha);
extern s32 lbl_8059A428;
extern s32 gRefractModelCount;                                  /* models that have display lists for this */
extern u32 gRefractModels[kMostModels];
extern Object* gRefractOwners[kMostModels];

#endif
