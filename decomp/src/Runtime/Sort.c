#include "Runtime/String.h"

static inline void Swap(char* a, char* b, unsigned long size) {
    s32 kept;
    unsigned long left;
    char* p;
    char* q;
    q = b - 1;
    p = a - 1;
    left = size + 1;
    while (--left) {
        kept = *++p;
        *p = *++q;
        *q = kept;
    }
}

#define ITEM(n) ((char*)items + size * ((n) - 1))

/* A heap: the largest item moves to the end, again and again. */
static inline void HeapSort(void* items, unsigned long count, unsigned long size, s32 (*compare)(const void* a, const void* b)) {
    char* other;
    char* placeItem;
    char* childItem;
    char* lastItem;
    char* topItem;
    unsigned long place, last, top;
    if (count < 2) return;
    last = count;
    top = count / 2 + 1;
    topItem = ITEM(top);
    lastItem = ITEM(last);
    for (;;) {
        if (top > 1) {
            topItem -= size;
            top--;
        } else {
            Swap(topItem, lastItem, size);
            if (--last == 1) return;
            lastItem -= size;
        }
        place = top;
        placeItem = ITEM(top);
        while (place * 2 <= last) {
            place *= 2;
            childItem = placeItem;
            placeItem = ITEM(place);
            if (place < last) {
                other = placeItem + size;
                if (compare(placeItem, other) < 0) {
                    placeItem = other;
                    place++;
                }
            }
            if (compare(childItem, placeItem) < 0) {
                Swap(childItem, placeItem, size);
            } else {
                break;
            }
        }
    }
}

void qsort(void* items, unsigned long count, unsigned long size, s32 (*compare)(const void* a, const void* b)) { HeapSort(items, count, size, compare); }
