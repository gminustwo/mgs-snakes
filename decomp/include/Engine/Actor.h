#ifndef ENGINE_ACTOR_H
#define ENGINE_ACTOR_H

#include "types.h"

/* Everything that lives in a stage is an actor: a block of memory that begins with this header, on one of twelve lists. Each
 * frame the lists run in order and every actor's update is called once. Actors can own others (children). */

struct Actor;
typedef void (*ActorFunc)(void* actor);
typedef s32 (*ActorMessageFunc)(void* actor, s32 message, s32 value);

enum {
    kActorNoLowMemory = 0x1000,     /* not made when less than 1 MB of heap 2 is free */
    kActorFlags_8 = 8,
    kActorIsChild = 0x10,
    kActorHasOwner = 0x20,          /* the next in the chain is its owner, not an older child */
    kActorHasChildren = 0x40,
    kActorEndedByOwner = 0x100,
    kActorEndedByLevel = 0x200,     /* ActorsEnd */
    kActorPaused = 0xF0000,         /* any of these: its update is not called */
    kActorWaits = 0x10000,          /* for a message to the name mWait */
    kActorEndsOn = 0x10000000       /* a message to the name mWait that says so */
};

typedef struct Actor {
    struct Actor* mNext;            /* 0x00 */
    ActorFunc mUpdate;              /* 0x04 */
    s32 mFlags;                     /* 0x08 */
    s32 mWait;                      /* 0x0C */
    struct Actor* mPrev;            /* 0x10 */
    ActorFunc mEnd;                 /* 0x14 */
    ActorFunc mFree;                /* 0x18 */
    u16 mOrder;                     /* 0x1C  lists are sorted by it */
    u16 mGroups;                    /* 0x1E  which ActorsEnd calls end it */
    struct Actor* mChild;           /* 0x20  the newest one */
    struct Actor* mOwner;           /* 0x24  or the next newer child */
    struct Actor* mSibling;         /* 0x28  the next older child */
    ActorMessageFunc mMessage;      /* 0x2C */
} Actor;
CHECK_SIZEOF(Actor, 0x30);

/* What the first and the last entry of a list have of an actor. They never run. */
typedef struct ActorListEnd {
    struct Actor* mNext;            /* 0x00 */
    ActorFunc mUpdate;              /* 0x04 */
    s32 mFlags;                     /* 0x08 */
    s32 mWait;                      /* 0x0C */
    struct Actor* mPrev;            /* 0x10 */
    ActorFunc mEnd;                 /* 0x14 */
    ActorFunc mFree;                /* 0x18 */
    u16 mOrder;                     /* 0x1C */
    u16 mGroups;                    /* 0x1E */
} ActorListEnd;
CHECK_SIZEOF(ActorListEnd, 0x20);

typedef struct ActorList {
    ActorListEnd mHead;             /* 0x00 */
    ActorListEnd mTail;             /* 0x20 */
    s32 mPauseMask;                 /* 0x40  the list stands still while gPause has one of these bits */
} ActorList;
CHECK_SIZEOF(ActorList, 0x44);

enum { kActorLists = 12 };
extern ActorList gActorLists[kActorLists];
extern s32 gPause;

void ActorListsInit(void);
void ActorsRun(void);
void ActorAppend(s32 list, Actor* actor);
void ActorInsert(s32 list, Actor* actor, s32 order);
void* ActorNew(s32 list, s32 flags, s32 size, s32 order);
void ActorSetFuncs(void* actor, ActorFunc update, ActorFunc end);
s32 ActorDefaultMessage(void* actor, s32 message, s32 value);
void ActorLink(void* owner, void* child);
void ActorSendToChildren(void* owner, s32 message, s32 value);
s32 ActorSendToOwner(void* actor, s32 message, s32 value);
void ActorUnlink(Actor* actor);
void ActorDestroy(void* actor);
void ActorLeave(Actor* actor);
void ActorEndNow(void* actor);
void ActorEnd(void* actor);
Actor* ActorFind(Actor* actor);
void ActorEndIfAlive(void* actor);
void ActorEndNowIfAlive(void* actor);
void ActorsEnd(s32 groups);
void ActorsForEach(ActorFunc fn);

void ActorSetFree(void* actor, ActorFunc fn);
void ActorSetGroups(void* actor, s32 groups);
void ActorSetFlags(void* actor, s32 flags);
void ActorAdd(s32 list, void* actor, ActorFunc free);       /* 7F3C892C  one that has its memory already */
void PauseSet(s32 reasons);                                 /* 7F3C8968 */
void PauseClear(s32 reasons);                               /* 7F3C897C */
void ActorSetMessage(void* actor, ActorMessageFunc fn);     /* 7F3C8990 */
void ActorAddFlags(void* actor, s32 flags);
void ActorClearFlags(void* actor, s32 flags);
void ActorWait(void* actor, s32 name);                      /* 7F3C89B8  stands still until there is a message to that name */
void ActorEndOn(void* actor, s32 name);                     /* 7F3C89DC  ends with a message to that name whose first word is 0xFFFFFF */
s32 ActorIsEndedByOthers(void* actor);                      /* 7F3C89F0  its owner or its level went */
s32 ActorIsEndedByLevel(void* actor);                       /* 7F3C89FC */
s32 ActorSend(void* actor, s32 message, s32 value);         /* 7F3C8A08 */
void ActorSetUpdate(void* actor, ActorFunc update);         /* 7F3C8A30 */

extern s32 gCurrentMap;             /* the map that new actors and drawings go to */

INLINE void MapSetCurrent(s32 map) {
    gCurrentMap = map;
}

#endif
