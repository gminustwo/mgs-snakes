#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/DrawHook.h"
#include "Engine/Instances.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectPass.h"
#include "Engine/ObjectPlace.h"
#include "Engine/Prim.h"
#include "Engine/Refraction.h"
#include "Engine/Shadow.h"
#include "Engine/Surface.h"
#include "Engine/Texture.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Sdk/OS.h"


s64 OSCheckStopwatch(OSStopwatch* watch);         /* the time so far */
void OSReport(const char* format, ...);

void fn_7F2C9350(Channel* channel, s32 buffer);

enum { kDrawItems = 0x3A00 };

extern s32 gChannelsSwapped;
extern s32 gDrawItemsUsed;
extern s32 lbl_8058A8A4;            /* nothing in the game sets these two */
extern s32 lbl_8058A8A8;
extern void* gDrawItems[kDrawItems];

void ChannelNoPass(Channel* channel, s32 buffer) {
}

void ChannelSetScreen(Channel* channel, s32 x, s32 y, s32 width, s32 height) {
    channel->mWidth = width;
    channel->mHeight = height;
    channel->mX = x;
    channel->mY = y;
}

void fn_7F3AE554(Channel* channel, s32 x, s32 y, s32 width, s32 height) {
}

void ChannelInit(Channel* channel, s32 lists) {
    channel->mFlags = 0;
    channel->mGroups = 1;
    if (lists < 0) {
        channel->mLists = NULL;
    } else {
        channel->mLists = gDrawLists;
    }
}

void DrawListInit(DrawList* list, s32 capacity, s32 xc) {
    list->mCapacity = capacity;
    list->mCount = 0;
    list->mItems = &gDrawItems[gDrawItemsUsed];
    list->xc_ = xc;
    gDrawItemsUsed += capacity;
}

DrawList* DrawListNew(s32 capacity, s32 xc) {
    DrawList* list;
    s32 i;

    for (i = 0; i < kDrawLists - kDrawListsShared; i++) {
        list = &gDrawLists[i] + kDrawListsShared;
        if (list->xc_ == 0) {
            list->mCapacity = capacity;
            list->mCount = 0;
            list->mItems = &gDrawItems[gDrawItemsUsed];
            gDrawItemsUsed += capacity;
            list->xc_ = xc;
            return list;
        }
    }
    return NULL;
}

void ChannelSetMirrored(Channel* channel, s32 on) {
    if (on) {
        channel->mFlags |= kChannelMirrored;
    } else {
        channel->mFlags &= ~kChannelMirrored;
    }
}

static ChannelPass sPasses[21] = {
    DrawHooksBegin, ShadowPassPictures, ChannelPassClear, DrawHooksRun, ObjectsPlace, ObjectPassPlain, ObjectPassSkin, ObjectPassBlended,
    ObjectPassAdded, ShadowPassGround, ShadowPassOld, DrawHooksRun, PrimsSort, ObjectPassSorted, ObjectPass2, ObjectPass4And8,
    DrawHooksRun, DrawHooksRun, DrawHooksEnd, fn_7F2C9350, ChannelNoPass
};
static ChannelPass sOverlayPasses[8] = {
    DrawHooksBegin, ChannelPassClear, DrawHooksRun, DrawHooksRun, DrawHooksRun, DrawHooksRun, DrawHooksEnd, ChannelNoPass
};

void ChannelsInit(s32 unused) {
    gDrawItemsUsed = 0;
    MemClear(gDrawLists, sizeof(gDrawLists));
    DrawListInit(&gDrawLists[kDrawListObjects], 0x300, 0);
    DrawListInit(&gDrawLists[kDrawListShadows], 0x200, 0);
    DrawListInit(&gDrawLists[kDrawListPrims], 0x200, 0);

    ChannelInit(&gChannels[0], 0);
    ChannelSetScreen(&gChannels[0], 0, 0, 512, 448);
    gChannels[0].x3a8_ = 1;
    gChannels[0].mNumber = 0;
    gChannels[0].x3b0_ = 1;
    gChannels[0].mFlags = kChannelOn;
    gChannels[0].mPassCount = 21;
    gChannels[0].mPasses = sPasses;

    ChannelInit(&gChannels[1], 0);
    ChannelSetScreen(&gChannels[1], 128, 148, 170, 112);
    gChannels[1].x3a8_ = 1;
    gChannels[1].mNumber = 1;
    gChannels[1].x3b0_ = 1;
    gChannels[1].mFlags = 0;
    gChannels[1].mPassCount = 21;
    gChannels[1].mPasses = sPasses;

    ChannelInit(&gChannels[2], 0);
    ChannelSetScreen(&gChannels[2], 0, 0, 512, 448);
    gChannels[2].x3a8_ = 1;
    gChannels[2].mNumber = 2;
    gChannels[2].x3b0_ = 1;
    gChannels[2].mFlags = 0;
    gChannels[2].mPassCount = 21;
    gChannels[2].mPasses = sPasses;

    ChannelInit(&gChannels[3], 0);
    ChannelSetScreen(&gChannels[3], 0, 0, 512, 448);
    gChannels[3].x3a8_ = 1;
    gChannels[3].mNumber = 3;
    gChannels[3].x3b0_ = 1;
    gChannels[3].mFlags = 0;
    gChannels[3].mPassCount = 21;
    gChannels[3].mPasses = sPasses;

    ChannelInit(&gChannels[4], 4);
    ChannelSetScreen(&gChannels[4], 0, 0, 512, 448);
    gChannels[4].x3a8_ = 0;
    gChannels[4].mNumber = 4;
    gChannels[4].x3b0_ = 0;
    gChannels[4].mFlags = kChannelOn;
    gChannels[4].mPassCount = 8;
    gChannels[4].mPasses = sOverlayPasses;

    DrawHooksInit();
    InstancesInit();
    DrawCallsInit();
    SurfacesInit();
    RefractionInit();
}

void ChannelsReset(s32 unused) {
    gChannels[0].mFlags = kChannelOn;
    gChannels[1].mFlags = 0;
    gChannels[2].mFlags = 0;
    gChannels[3].mFlags = 0;
    gChannels[4].mFlags = kChannelOn;
    gChannels[0].x3a8_ = 1;
    gChannels[1].x3a8_ = 1;
    gChannels[2].x3a8_ = 1;
    gChannels[3].x3a8_ = 1;
    gChannels[4].x3a8_ = 0;
    lbl_8058A898 = 0;
    gChannelsSwapped = 0;
}

void ChannelsDraw(s32 buffer) {
    OSStopwatch watch;
    Channel* channel;
    s32 i, k;
    s32 time;

    if (lbl_8058A8A4) {
        return;
    }
    for (i = 0; i < kChannels; i++) {
        channel = &gChannels[i];
        GXInvalidateTexAll();
        if (gChannelsSwapped && i < 2) {
            channel = &gChannels[i ^ 1];
        }
        if (channel->mFlags == 0) {
            continue;
        }
        if (channel->mNumber == 0 || channel->mNumber == 1) {
            ChannelTurnCamera(channel, 0);
            DrawReflections(channel);
        }
        gShownGroups = channel->mGroups;
        for (k = 0; k < gTextureArchiveCount; k++) {
            gTextureArchives[k]->x348 = 0;
        }
        for (k = 0; k < channel->mPassCount; k++) {
            OSInitStopwatch(&watch, "Draw Channels CPU");
            OSStartStopwatch(&watch);
            if (channel->mPasses[k] != NULL) {
                channel->mPasses[k](channel, buffer);
            }
            OSStopStopwatch(&watch);
            time = OSCheckStopwatch(&watch);
            if (lbl_8058A8A8) {
                OSReport(" time %6d    chanl %d - %d  \n", time, channel->mNumber, k);
            }
        }
    }
}

s32 DrawListAdd(DrawList* list, void* item) {
    s32 count;

    if (item == NULL) {
        return -1;
    }
    count = list->mCount;
    if (count >= list->mCapacity) {
        return -1;
    }
    list->mItems[count++] = item;
    list->mCount = count;
    return 0;
}

void DrawListRemove(DrawList* list, void* item) {
    s32 count;
    void** at;
    s32 i;

    if (item == NULL) {
        return;
    }
    count = list->mCount;
    at = list->mItems;
    for (i = count; i > 0; i--) {
        if (*at == item) {
            goto found;
        }
        at++;
    }
    return;
found:
    for (i--; i > 0; i--) {
        at[0] = at[1];
        at++;
    }
    list->mCount = count - 1;
}

void** DrawListFind(DrawList* list, void* item) {
    void** at;
    s32 left;

    if (item == NULL) {
        return NULL;
    }
    at = list->mItems;
    for (left = list->mCount; left > 0; left--) {
        if (*at == item) {
            break;
        }
        at++;
    }
    if (left == 0) {
        at = NULL;
    }
    return at;
}

s32 ObjectShow(Object* object) {
    return DrawListAdd(&gChannels[0].mLists[kDrawListObjects], object);
}

void ObjectHide(Object* object) {
    DrawListRemove(&gChannels[0].mLists[kDrawListObjects], object);
}

void** ObjectIsShown(Object* object) {
    return DrawListFind(&gChannels[0].mLists[kDrawListObjects], object);
}

s32 ShadowShow(void* shadow) {
    return DrawListAdd(&gChannels[0].mLists[kDrawListShadows], shadow);
}

void ShadowHide(void* shadow) {
    DrawListRemove(&gChannels[0].mLists[kDrawListShadows], shadow);
}

s32 PrimShow(Prim* prim) {
    return DrawListAdd(&gChannels[0].mLists[kDrawListPrims], prim);
}

void PrimHide(Prim* prim) {
    DrawListRemove(&gChannels[0].mLists[kDrawListPrims], prim);
}

s32 DrawListAddTo(DrawList* list, void* item) {
    return DrawListAdd(list, item);
}

void DrawListRemoveFrom(DrawList* list, void* item) {
    DrawListRemove(list, item);
}

s32 fn_7F3AED60(s32 on) {
    s32 before = lbl_8058A898;

    lbl_8058A898 = on;
    return before;
}

s32 ChannelsSetSwapped(s32 on) {
    s32 before = gChannelsSwapped;

    gChannelsSwapped = on;
    return before;
}
