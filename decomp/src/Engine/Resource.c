#include "Engine/Resource.h"

static Resource* sFreeSlot;                 /* where the last search ended without finding anything */
static Resource sResources[kResources];
static u32 sLoaders[kResourceKinds];        /* functions; the lowest bit: kLoaderAlways */

Resource* ResourceFind(s32 id) {
    Resource* empty;
    Resource* slot;
    s32 i, there, at;
    s32 left;                           /* until the table starts again from its beginning */

    at = id % kResources;
    empty = NULL;
    slot = &sResources[at];
    left = kResources - at;
    for (i = kResources; i > 0; i--) {
        there = slot->mId & kResourceIdMask;
        if (there == 0) {
            empty = slot;
            break;
        }
        if (there == id) {
            return slot;
        }
        slot++;
        if (--left == 0) {
            slot = sResources;
        }
    }
    sFreeSlot = empty;
    return NULL;
}

s32 ResourceId(s32 name, s32 letter) {
    return name | (letter - 'a') << 24;
}

void* ResourceGet(s32 id) {
    Resource* slot = ResourceFind(id);

    if (slot != NULL) {
        return slot->mData;
    }
    return NULL;
}

Resource* ResourcePut(s32 id, void* data) {
    Resource* slot = ResourceFind(id);

    if (slot == NULL) {
        slot = sFreeSlot;
        if (slot == NULL) {
            return NULL;
        }
    } else if (!(slot->mId & kResourceReplaces)) {
        return NULL;
    }
    slot->mId = id;
    slot->mData = data;
    return slot;
}

void ResourceSetLoader(s32 letter, ResourceLoader loader) {
    u32 value = (u32)loader;

    if (letter & kLoaderAlways) {
        value |= 1;
        letter &= ~kLoaderAlways;
    }
    letter -= 'a';
    sLoaders[letter] = value;
}

void ResourceClearLoaders(void) {
    u32* loader = sLoaders;
    s32 i;

    for (i = 0; i < kResourceKinds; i++) {
        *loader = 0;
        loader++;
    }
}

void ResourceClear(void) {
    Resource* slot = sResources;
    s32 i;

    for (i = 0; i < kResources; i++) {
        slot->mId = 0;
        slot++;
    }
}

void ResourceClearAgain(void) {
    Resource* slot = sResources;
    s32 i;

    for (i = 0; i < kResources; i++) {
        slot->mId = 0;
        slot++;
    }
}

/* Mode 0: only the loader, 1 to 6: into the table as well. 2: the slot may be filled again. 3 and 6: a file that stays in memory. */
s32 LoadFile(void* data, s32 id, s32 mode) {
    Resource* slot = NULL;
    s32 kind = (id >> 24) & 0x7F;
    u32 loader;
    s32 result;

    if (mode != 0 && kind != 't' - 'a' && kind != 'x' - 'a') {
        slot = ResourcePut(id, data);
        if (slot == NULL) {
            return -1;
        }
    }
    if (kind > kResourceKinds) {
        return 1;
    }
    loader = sLoaders[kind];
    switch (mode) {
    case 0:
        if (loader != 0) {
            result = ((ResourceLoader)(loader & ~1))(data, id);
            if (result <= 0) {
                return result;
            }
        }
        return 1;
    case 1:
    case 2:
    case 4:
    case 5:
        if (loader != 0) {
            result = ((ResourceLoader)(loader & ~1))(data, id);
            if (result <= 0) {
                if (slot != NULL) {
                    slot->mId = 0;
                }
                return result;
            }
        }
        if (slot != NULL && mode == 2) {
            slot->mId |= kResourceReplaces;
        }
        break;
    case 3:
    case 6:
        if (slot != NULL) {
            slot->mId |= kResourceReplaces;
        }
        if (loader != 0 && (loader & 1)) {
            result = ((ResourceLoader)(loader & ~1))(data, id | kResourceReplaces);
            if (result <= 0) {
                if (slot != NULL) {
                    slot->mId = 0;
                }
                return result;
            }
        }
        break;
    }
    return 1;
}
