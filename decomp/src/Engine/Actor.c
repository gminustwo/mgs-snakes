#include "Engine/Actor.h"
#include "Engine/CRSystem.h"
#include "Engine/Memory.h"

extern s16 kActorPauseMasks[kActorLists];
extern s32 lbl_80556CD4;


void ActorListsInit(void) {
    ActorList* list = gActorLists;
    s32 i;

    for (i = 0; i < kActorLists; i++) {
        Actor* head = (Actor*)&list->mHead;
        Actor* tail = (Actor*)&list->mTail;

        head->mPrev = NULL;
        head->mNext = tail;
        tail->mPrev = head;
        tail->mNext = NULL;
        head->mEnd = NULL;
        head->mUpdate = NULL;
        tail->mEnd = NULL;
        tail->mUpdate = NULL;
        head->mFlags = 0;
        tail->mFlags = 0;
        head->mOrder = 0;
        tail->mOrder = 0xFFFF;
        list->mPauseMask = kActorPauseMasks[i];
        list++;
    }
    gPause = 0;
}

/* One frame: every update that isn't paused. All of it again when the frame has to be redone (fn_8004DCDC), then only for what
 * must not miss it. */
void ActorsRun(void) {
    s32 again = 0;
    ActorList* list;
    s32 i;
    Actor* actor;
    Actor* next;

    do {
        list = gActorLists;
        for (i = kActorLists; i > 0; i--) {
            if (!(list->mPauseMask & gPause)) {
                actor = list->mHead.mNext;
                do {
                    next = actor->mNext;
                    if (!(actor->mFlags & kActorPaused)) {
                        if (actor->mUpdate != NULL) {
                            if (!again || lbl_80556CD4 || !actor->mOrder && (i == kActorLists || i == 1)) {
                                actor->mUpdate(actor);
                            }
                            again = fn_8004DCDC();
                        }
                    }
                    actor = next;
                } while (actor != NULL);
            }
            list++;
        }
    } while (again);
}

void ActorAppend(s32 list, Actor* actor) {
    Actor* after;
    Actor* before = (Actor*)&gActorLists[list];

    after = before->mNext;
    after->mPrev = actor;
    actor->mNext = after;
    actor->mPrev = before;
    before->mNext = actor;
    actor->mOrder = 0;
    actor->mEnd = NULL;
    actor->mUpdate = NULL;
}

void ActorInsert(s32 list, Actor* actor, s32 order) {
    Actor* after;
    Actor* before = (Actor*)&gActorLists[list];

    actor->mOrder = order;
    after = before->mNext;
    while (after != NULL) {
        if (after->mOrder >= order) {
            after->mPrev = actor;
            actor->mNext = after;
            actor->mPrev = before;
            before->mNext = actor;
            actor->mEnd = NULL;
            actor->mUpdate = NULL;
            return;
        }
        before = after;
        after = after->mNext;
    }
}

void ActorFree(void* actor) {
    GV_FreeMemory(actor);
}

void* ActorNew(s32 list, s32 flags, s32 size, s32 order) {
    Actor* actor;

    if ((flags & kActorNoLowMemory) && HeapFreeSize(2) < 0x100000) {
        return NULL;
    }
    actor = GV_AllocMemory(size);
    if (actor != NULL) {
        MemClear(actor, size);
        ActorSetFree(actor, ActorFree);
        ActorSetFlags(actor, flags);
        if (flags == 0x8000) {
            ActorSetGroups(actor, 3);
        } else {
            ActorSetGroups(actor, 7);
        }
        ActorInsert(list, actor, order);
    }
    return actor;
}

void ActorSetFuncs(void* actor, ActorFunc update, ActorFunc end) {
    ((Actor*)actor)->mUpdate = update;
    ((Actor*)actor)->mEnd = end;
}

/* What an actor does with messages when it has no function for them: it goes when its owner goes. */
s32 ActorDefaultMessage(void* actor, s32 message, s32 value) {
    if (message == 0xFF01) {
        ((Actor*)actor)->mFlags |= kActorEndedByOwner;
        ActorEnd(actor);
        return 1;
    }
    return 0;
}

void ActorLink(void* owner, void* child) {
    Actor* to = owner;
    Actor* actor = child;

    if (actor == NULL) {
        return;
    }
    actor->mFlags |= kActorIsChild;
    if (actor->mMessage == NULL) {
        actor->mMessage = ActorDefaultMessage;
    }
    if (to->mChild == NULL) {
        to->mFlags |= kActorHasChildren;
        to->mChild = actor;
        actor->mFlags |= kActorHasOwner;
        actor->mOwner = to;
    } else {
        to->mChild->mFlags &= ~kActorHasOwner;
        to->mChild->mOwner = actor;
        actor->mFlags |= kActorHasOwner;
        actor->mOwner = to;
        actor->mSibling = to->mChild;
        to->mChild = actor;
    }
}

void ActorSendToChildren(void* owner, s32 message, s32 value) {
    Actor* child = ((Actor*)owner)->mChild;

    while (child != NULL) {
        if (child->mMessage != NULL) {
            child->mMessage(child, message, value);
        }
        child = child->mSibling;
    }
}

s32 ActorSendToOwner(void* actor, s32 message, s32 value) {
    Actor* to = actor;

    while (!(to->mFlags & kActorHasOwner)) {
        to = to->mOwner;
    }
    to = to->mOwner;
    return to->mMessage(to, message, value);
}

void ActorUnlink(Actor* actor) {
    s32 flags = actor->mFlags;

    if (!(flags & 0x80) || !(flags & kActorIsChild)) {
        return;
    }
    actor->mFlags = flags & ~kActorIsChild;
    if (actor->mFlags & kActorHasOwner) {
        Actor* owner = actor->mOwner;

        if ((owner->mChild = actor->mSibling) != NULL) {
            actor->mSibling->mOwner = owner;
            actor->mSibling->mFlags |= kActorHasOwner;
        }
    } else {
        if ((actor->mOwner->mSibling = actor->mSibling) != NULL) {
            actor->mSibling->mOwner = actor->mOwner;
        }
    }
}

void ActorDestroy(void* p) {
    Actor* actor = p;
    Actor* next = actor->mNext;
    Actor* prev = actor->mPrev;

    next->mPrev = prev;
    prev->mNext = next;
    actor->mPrev = NULL;
    actor->mNext = NULL;
    if (actor->mEnd != NULL) {
        actor->mEnd(actor);
    }
    if (actor->mFree != NULL) {
        actor->mFree(actor);
    }
}

/* Tells its children and leaves its owner. */
void ActorLeave(Actor* actor) {
    s32 flags = actor->mFlags;

    if (flags & kActorHasChildren) {
        ActorSendToChildren(actor, 0xFF01, 0);
    }
    if (flags & kActorIsChild) {
        ActorUnlink(actor);
    }
}

void ActorEndNow(void* actor) {
    ActorLeave(actor);
    ActorDestroy(actor);
}

/* Its next update destroys it. */
void ActorEnd(void* p) {
    Actor* actor = p;

    if (actor->mPrev == NULL || actor->mNext == NULL) {
        return;
    }
    ActorLeave(actor);
    actor->mUpdate = ActorDestroy;
    ActorClearFlags(actor, kActorPaused);
}

Actor* ActorFind(Actor* wanted) {
    ActorList* list = gActorLists;
    s32 i;
    Actor* actor;
    Actor* next;

    for (i = kActorLists; i > 0; i--) {
        actor = (Actor*)list;
        do {
            next = actor->mNext;
            if (actor == wanted) {
                return actor;
            }
            actor = next;
        } while (actor != NULL);
        list++;
    }
    return NULL;
}

void ActorEndIfAlive(void* p) {
    Actor* actor;

    if (p != NULL) {
        actor = ActorFind(p);
        if (actor != NULL) {
            ActorEnd(actor);
        }
    }
}

void ActorEndNowIfAlive(void* p) {
    Actor* actor;

    if (p != NULL) {
        actor = ActorFind(p);
        if (actor != NULL) {
            ActorEndNow(actor);
        }
    }
}

void ActorsEnd(s32 groups) {
    ActorList* list = gActorLists;
    s32 i;
    Actor* actor;
    Actor* next;

    for (i = kActorLists; i > 0; i--) {
        actor = (Actor*)list;
        do {
            next = actor->mNext;
            if (actor->mGroups & groups) {
                actor->mFlags |= kActorEndedByLevel;
                ActorEnd(actor);
            }
            actor = next;
        } while (actor != NULL);
        list++;
    }
}

void ActorsForEach(ActorFunc fn) {
    ActorList* list = gActorLists;
    s32 i;
    Actor* actor;
    Actor* next;

    for (i = kActorLists; i > 0; i--) {
        actor = list->mHead.mNext;
        do {
            next = actor->mNext;
            fn(actor);
            actor = next;
        } while (actor != NULL);
        list++;
    }
}
