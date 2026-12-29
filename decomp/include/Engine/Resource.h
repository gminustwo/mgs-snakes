#ifndef ENGINE_RESOURCE_H
#define ENGINE_RESOURCE_H

#include "types.h"

/* The files in memory, found by their number: the hash of the name in the low 24 bits, above it the letter of the kind, 'a' = 0. */

enum { kResources = 512, kResourceKinds = 26 };     /* apart from the bits: next to 0x80000000 clang makes them unsigned */

enum {
    kResourceIdMask = 0x1FFFFFFF,
    kResourceReplaces = 0x80000000,         /* its slot may be filled again */
    kLoaderAlways = 0x100                   /* ResourceSetLoader: also called when the resident files are gone through again */
};

/* What a kind of file needs before it can be used. 0 or less: it didn't work. */
typedef s32 (*ResourceLoader)(void* data, s32 id);

typedef struct Resource {
    s32 mId;                                /* 0x0  0: free */
    void* mData;                            /* 0x4 */
} Resource;
CHECK_SIZEOF(Resource, 0x8);

Resource* ResourceFind(s32 id);                             /* 7F3C83F4 */
s32 ResourceId(s32 name, s32 letter);                       /* 7F3C8470 */
void* ResourceGet(s32 id);                                  /* 7F3C8480  NULL: not there */
Resource* ResourcePut(s32 id, void* data);                  /* 7F3C84B4  NULL: no room, or it is there already */
void ResourceSetLoader(s32 letter, ResourceLoader loader);  /* 7F3C8524 */
void ResourceClearLoaders(void);                            /* 7F3C854C */
void ResourceClear(void);                                   /* 7F3C8574 */
void ResourceClearAgain(void);                              /* 7F3C859C  the same */
s32 LoadFile(void* data, s32 id, s32 mode);                 /* 7F3C85C4 */

#endif
