#ifndef ENGINE_OBJECTDRAW_H
#define ENGINE_OBJECTDRAW_H

#include "Engine/Channel.h"
#include "Engine/Display.h"
#include "Engine/Texture.h"
#include "Sdk/MTX.h"

/* The drawing of objects (Engine/ObjectDraw.c, 7F3A7D98-7F3AD780). A model's parts become display lists once, kept by one object (their
   owner) for all that show the same model; another set serves for what the transparent passes draw. Vertices that several bones move are
   the chip's work: its matrix memory is filled from mSkin while a list runs.
   Everywhere: kind is kLists..., buffer 0 or 1 (gDrawBuffer), notIn kObjectNotIn << channel. A channel of 2 is taken for 0. */

extern Matrix kIdentity;                                        /* 7F49323C  not const, though nobody changes it */
extern Matrix gDefaultLight;                                    /* 7F493380  the first half of a Lighting (Engine/Light.c) */
extern Matrix gDefaultColors;                /* 7F4933C0  its colors, as Lighting.mColorRows; the last row comes from everywhere */

extern TPLFile* gDrawTpl;                                       /* 8058A864  the archive that is drawn with */

s32 fn_7F22DE1C(Model* model, u32 part);                        /* how many points all its meshes have */
s32 ModelTextureSet(Model* model);                              /* 7F3B69EC */
void ObjectDropLists(Object* object, s32 later);                /* 7F3AB6A0  frees the display lists made of it */
void fn_7F3AB8E4(Object* object, s32 later);                    /* ObjectFreeLists: and what else it keeps for drawing */
void fn_7F3ABF14(void);                                         /* PrimOwnersDrop: the lists of what prims show */

/* passes of a channel */
void ObjectPassPlain(Channel* channel, s32 buffer);             /* 7F3AA158  what no pass left to another */
void ObjectPassSkin(Channel* channel, s32 buffer);              /* 7F3AA1D0  x14c_ 1: parts with vertex colors of their own */
void ObjectPass2(Channel* channel, s32 buffer);                 /* 7F3AA25C  x14c_ 2 */
void ObjectPass4And8(Channel* channel, s32 buffer);             /* 7F3AA2D4  x14c_ 4, then 8 */
void ObjectPassSorted(Channel* channel, s32 buffer);            /* 7F3A8CD4  transparent parts and prims, the farthest first */
void RenderView(Channel* channel, s32 buffer, s32 mask, s32 cull);      /* mask: only objects with these bits in x14c_, 0: with none */

/* before anything is drawn, and for each stage */
void ObjectDrawInit(void);                                      /* 7F3AB314 */
void PassStateInit(void);                                       /* 7F3AB2F8 */

/* display lists. They draw nothing by themselves: a pass sets lights, arrays and matrices first */
Object* ObjectMakeLists(Object* object, Object* view, s32 kind, s32 again, s32 keep, s32 textured, s32 bumps);  /* 7F3A8E8C  returns object */
void ObjectDrawLists(Object* owner, Object* object, Object* view, Mtx matrix, s32 kind, s32 r8, s32 lit, s32 r10, s32 notIn, s32 channel,
                     s32 rounds);                               /* 7F3A96A4  rounds 1: only the parts of this round (PassState) */
void ObjectDraw(Object* object, s32 kind, s32 buffer, s32 always);              /* 7F3A9D3C  in the view the scratchpad has */
void ObjectDrawWhole(Object* object, ObjectPart* part, s32 r5, s32 kind, s32 buffer, Channel* channel, s32 r9, Mtx matrix);
                                                                /* 7F3ACC78  all of its blended lists at once. part, r5, r9: not used */
void MatrixSlotsForget(void);                                   /* 7F3AAFD0  the chip has ten places for matrices */
void* DisplayListAlloc(s32 size);                               /* 7F3AB840 */
void DisplayListFree(void* list, s32 later);                    /* 7F3AB884 */

/* matrices for vertices with several bones */
void ObjectMakeSkin(Object* object, s32 channel);               /* 7F3ABF74  memory for them, if there is none */
s32 ObjectSkin(Object* object, Mtx view, s32 buffer, s32 channel);              /* 7F3AC188  0: they were made already */
void ObjectFlushSkin(Object* object, s32 count, s32 buffer, s32 channel);       /* 7F3AC438 */
void ObjectSetSkin(Object* object, s32 buffer, s32 channel);                    /* 7F3AC4B0  the chip reads them from there */

/* settings */
s32 BumpSetScale(s8 scale);                                     /* 7F3AC52C  returns what it was */
void ObjectSetColor(s32 plain, Object* object);                 /* 7F3AC5AC  the last stage: mColor, plain 1: nothing else */
void ShadowSettings(s32 matrices, f32 width, f32 height, f32 x, f32 y);         /* 7F3ABCFC */

/* others */
void ObjectScrollTexture(Object* object, s16 du, s16 dv);       /* 7F3AD61C  4096 is the whole picture */
s32 ChannelSeesPoint(s32 channel, const Vec* point, f32 margin);                /* 7F3AD6D0  margin: how far inside, 0: not */
void ChannelSetPlanes(Channel* channel);                        /* 7F3A9FEC  the sides of what it sees, for the same */
void ObjectMakeBox(Object* object);                             /* 7F3AD780  mMin, mMax from its parts' */
enum { kMostModels = 0x80, kStageModels = 48 };

/* models that have display lists of the kind kListsShadow, by name, and the objects that made them */
extern s32 gStageModelCount;
extern u32 gStageModels[kStageModels];
extern Object* gStageModelOwners[kStageModels];

extern TPLFile* lbl_8058A85C;       /* the archives 0x1C6F3 and 0x573DE0 */
extern TPLFile* lbl_8058A860;
/* While a pass looks for the texture sets of its objects: first those that want one, then those whose set is there. */
typedef struct WantedObject {
    Object* mObject;
    s32 mTextureSet;
} WantedObject;

typedef struct FoundObject {
    Object* mObject;
    TextureArchive* mArchive;
} FoundObject;

extern u8 lbl_80585E18[];           /* the passes take turns with it: SortedParts, FoundObject, FoundInstances, RefractionFound */

#endif
