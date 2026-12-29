#ifndef ENGINE_GCN_DGD_H
#define ENGINE_GCN_DGD_H

#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Sdk/GX.h"

/* The GameCube's side of the drawing: the frame's end, the textures and settings that all models share, and the pictures of a lit ball
   that shiny surfaces reflect. The game calls the file gcn_dgd.c. */

extern s32 gDrawBuffer;                         /* 0 or 1: changes every frame */
extern volatile s32 gVBlankTotal;               /* counted at every vertical blank */
extern s32 gFrameWait;                          /* a frame lasts this many of the television's, at least 1 */

void DrawInit(void);
void DrawReset(void);
void ScreenSetOffset(s32 x, s32 y, s32 r5);     /* a guess: the camera's shaking. r5 isn't used */
void TexturesReset(void);                       /* TextureArchivesFree */

void ChannelTurnCamera(Channel* channel, s32 r4);       /* keeps its view for DrawReflections */
f32 (*DrawCamera(void))[4];                         /* the one kept */
void DrawReflections(Channel* channel);

/* Textures. The numbers count in the .tpl file, -1: a plain one. Nothing is loaded that is there already. */
void DrawForgetTextures(void);                  /* somebody else loaded his */
void DrawForgetTextures2(void);                 /* the same */
void DrawLoadTextures(TPLFile* file, s32 bumps, s32 picture, s32 third, s32 reflection, s32 r8);   /* r8 isn't used */
void DrawGetTexture(TPLFile* file, s32 index, GXTexObj* texture, GXTlutObj* palette, s32 slot);
void ObjectSharpenTexture(Object* object, u32 name);        /* no smoothing */

/* Settings for a channel's models. Stages: 1, 2 and 4 are ways to work out the color. */
void DrawBegin(s32 cull, s32 width, s32 height, s32 x, s32 y, s32 alphaTest, s32 stages, s32 alpha);
void DrawBeginSkin(s32 cull, s32 width, s32 height, s32 x, s32 y, s32 stages, s32 alphaTest);   /* with matrix numbers (a guess) */
s32 DrawSetBlend(u32 alpha);                    /* from the PlayStation 2's register ALPHA. What it returns: see there */
s32 DrawSetCull(s32 mode, s32 always);          /* returns what it was */

/* The reflections */
void ReflectionsForget(s32 all);
void ReflectionsPrepare(void);
s32 ReflectionsReady(void);
void fn_7F3B9B88(void);                      /* at the start of each stage: forgets the reflections */

/* not in this file */
void fn_8004D778(s32 width, s32 height, s32 x, s32 y);      /* the part of the screen that is drawn to */
s32 fn_7F3A911C(ObjectPart* part, s32 r4);
extern s32 lbl_8059BA80;
extern s8 lbl_805732DC;                     /* 1: the picture is drawn at another precision (a guess) */
extern s32 lbl_7F4934CC;                    /* frames that aren't shown */
extern volatile s32 gVBlanks;               /* 8059B6A0  since the last picture */

#endif
