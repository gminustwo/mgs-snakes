#ifndef ENGINE_CHANNEL_H
#define ENGINE_CHANNEL_H

#include "Engine/Object.h"

/* A channel ("chanl" in the game's messages) is one picture of the world: a camera, a part of the screen, the lists of what may be
   drawn and the passes that draw it. All channels look at the same three lists. */

/* Pointers to what is to be drawn. */
typedef struct DrawList {
    s32 mCapacity;                  /* 0x0 */
    s32 mCount;                     /* 0x4 */
    void** mItems;                  /* 0x8 */
    s32 xc_;                        /* 0xC */
} DrawList;
CHECK_SIZEOF(DrawList, 0x10);

enum { kDrawListObjects = 0, kDrawListPrims = 1, kDrawListShadows = 2, kDrawListsShared = 3, kDrawLists = 11 };

struct Channel;
typedef void (*ChannelPass)(struct Channel* channel, s32 buffer);

/* Matrices for row vectors; the "4096" ones give screen coordinates in sixteenths of a pixel, as the PlayStation 2 had them. */
typedef struct Channel {
    Matrix mWorldToScreen;          /* 0x000  mView, then mProjection */
    Matrix mView;                   /* 0x040  world to camera */
    Matrix mCamera;                 /* 0x080  its inverse: where the camera is */
    Matrix mProjection;             /* 0x0C0 */
    Matrix mWorldTo4096;            /* 0x100  mView, then mProjection4096 */
    Matrix mProjection4096;         /* 0x140 */
    Matrix mNearProjection;         /* 0x180  the same two with another depth */
    Matrix mNearProjection4096;     /* 0x1C0 */
    Matrix mWorldToNear;            /* 0x200 */
    Matrix mWorldToNear4096;        /* 0x240 */
    Matrix mViewTurned;             /* 0x280  rows and columns swapped, for the graphics chip */
    Matrix mNearProjectionTurned;   /* 0x2C0 */
    Matrix mWorldToNearTurned;      /* 0x300 */
    Matrix mWorldToNear4096Turned;  /* 0x340 */
    f32 mZoom;                      /* 0x380 */
    s32 mFlags;                     /* 0x384  0: not drawn */
    s32 mGroups;                    /* 0x388  the maps whose objects it shows */
    DrawList* mLists;               /* 0x38C  gDrawLists or NULL */
    s32 mPassCount;                 /* 0x390 */
    ChannelPass* mPasses;           /* 0x394 */
    s32 mWidth, mHeight;            /* 0x398  its part of the screen */
    s32 mX, mY;                     /* 0x3A0 */
    s32 x3a8_;                      /* 0x3A8  1 at the start; the overlay has 0 */
    s32 mNumber;                    /* 0x3AC */
    s32 x3b0_;                      /* 0x3B0 */
} Channel;
CHECK_OFFSETOF(Channel, mZoom, 0x380);
CHECK_SIZEOF(Channel, 0x3B4);

enum {
    kChannelOn = 1,
    kChannelMirrored = 2            /* its picture is mirrored: the other sides of the triangles are drawn */
};

enum { kChannelMain = 0, kChannelSecond = 1, kChannelOverlay = 4, kChannels = 5 };
extern Channel gChannels[kChannels];
extern DrawList gDrawLists[kDrawLists];
extern s32 gShownGroups;            /* mGroups of the channel that is being drawn */

void ChannelSetScreen(Channel* channel, s32 x, s32 y, s32 width, s32 height);
void fn_7F3AE554(Channel* channel, s32 x, s32 y, s32 width, s32 height);        /* does nothing */
void ChannelInit(Channel* channel, s32 lists);
void ChannelSetMirrored(Channel* channel, s32 on);
void ChannelsInit(s32 unused);
void ChannelsReset(s32 unused);
void ChannelsDraw(s32 buffer);
s32 fn_7F3AED60(s32 on);            /* sets lbl_8058A898, returns what it was */
s32 ChannelsSetSwapped(s32 on);     /* the second channel is drawn before the first; returns what it was */

/* 0, or -1: the list is full or there is no item */
void DrawListInit(DrawList* list, s32 capacity, s32 xc);
DrawList* DrawListNew(s32 capacity, s32 xc);
s32 DrawListAdd(DrawList* list, void* item);
void DrawListRemove(DrawList* list, void* item);
void** DrawListFind(DrawList* list, void* item);    /* NULL: it is not in the list */
s32 DrawListAddTo(DrawList* list, void* item);      /* the same as DrawListAdd and DrawListRemove, for the lists of others */
void DrawListRemoveFrom(DrawList* list, void* item);

/* What is on the shared lists is drawn every frame. */
s32 ObjectShow(Object* object);
void ObjectHide(Object* object);
void** ObjectIsShown(Object* object);
s32 ShadowShow(void* shadow);
void ShadowHide(void* shadow);
s32 PrimShow(Prim* prim);
void PrimHide(Prim* prim);

#endif
