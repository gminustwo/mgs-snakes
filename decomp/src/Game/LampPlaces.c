#include "Game/LampPlaces.h"
#include "Game/Status.h"

void LampPlaceAdd(const Vec4* place) {
    if (GameStatus(0x10000000)) {
        if (lbl_8057F448 == NULL) {
            return;
        }
    } else if (lbl_8057F448 == NULL) {
        return;
    }
    if (lbl_8057F448->mCount < kLampPlaces) {
        Vec4* to = &lbl_8057F448->mPlaces[lbl_8057F448->mCount];

        *to = *place;
        lbl_8057F448->mCount++;
    }
}
