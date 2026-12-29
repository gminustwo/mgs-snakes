#include "types.h"

/* Objects whose destructors run at the program's end. The game has none: nothing adds to the list. */
typedef struct DestructorEntry {
    struct DestructorEntry* mNext;
    void (*mDestructor)(void* object, s16 how);
    void* mObject;
} DestructorEntry;

DestructorEntry* gDestructors;              /* the last one added */

void RunGlobalDestructors(void) {
    DestructorEntry* entry;
    while ((entry = gDestructors) != NULL) {
        gDestructors = entry->mNext;
        entry->mDestructor(entry->mObject, -1);
    }
}
