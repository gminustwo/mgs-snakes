#ifndef ENGINE_GCN_SPHEREMAP_H
#define ENGINE_GCN_SPHEREMAP_H

#include "Engine/Channel.h"
#include "Sdk/GX.h"

/* What shiny surfaces reflect: a picture of a ball with the six sides of the stage's surroundings on it, drawn again every frame, and the
   list of the pictures that gcn_dgd.c makes this way. The game calls the file gcn_spheremap.c. */

enum { kReflectionSides = 6, kReflectionsMost = 8 };

void SphereMapPrepare(void);                                    /* 7F3BD260  its picture and the ball's display list */
GXTexObj* SphereMapTexture(void);                               /* 7F3BDE44  64 x 64 */
void SphereMapDraw(Channel* channel);                           /* 7F3BDE50  over the screen, from there to the picture */
void SphereMapLoadSides(s32 archive, u32* names);               /* 7F3BDEB0  0: nothing happens */
u32* SphereMapSideNames(void);                                  /* 7F3BDFB8 */
s32 SphereMapIsReady(void);                                     /* 7F3BE05C */

void ReflectionSetArchive(s32 archive);                         /* 7F3BDFC4  and drops the pictures there are */
s32 ReflectionArchive(void);                                    /* 7F3BE04C  the one with their pictures, or 0 */
s32 ReflectionCount(void);                                      /* 7F3BE06C */
s32* ReflectionBrightness(void);                                /* 7F3BE07C  for each one, a number for GXSetTevKColorSel */
s32* ReflectionKinds(void);                                     /* 7F3BE088 */
u32* ReflectionNames(void);                                     /* 7F3BE094  its picture's name; all 0 */
void ReflectionListClear(void);                                 /* 7F3BE0F0 */
void ReflectionListInit(void);                                  /* 7F3BE224  the four there always are */

#endif
