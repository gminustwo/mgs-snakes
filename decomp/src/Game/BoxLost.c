#include "Game/BoxFallen.h"
#include "Game/BoxLost.h"
#include "Game/Items.h"
#include "Game/WornBox.h"

/* The cardboard box that Snake is under falls off him. */

enum {                              /* items */
    kItemBox = 16,
    kItemBox2 = 22,
    kItemBox3 = 23,
    kItemBox4 = 26
};

/* NULL: he hasn't got one in his hand. */
void* NewBoxLost(Matrix* place, s32 maps) {
    s32 model;

    switch (SnakeItemInUse()) {
    case kItemBox:
        model = 0x253B8A;
        break;
    case kItemBox2:
        model = 0x25BB8A;
        break;
    case kItemBox3:
        model = 0x263B8A;
        break;
    case kItemBox4:
        model = 0x26BB8A;
        break;
    default:
        return NULL;
    }
    return NewBoxFallen(model, place, lbl_8058025C, kBoxParts, 0x21FE0, maps);
}
