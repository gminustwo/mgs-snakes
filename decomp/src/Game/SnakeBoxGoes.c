#include "Engine/Math.h"
#include "Game/BoxLost.h"
#include "Game/Items.h"
#include "Game/SnakeActor.h"

/* The script's command 0x1D9B53: Snake loses the cardboard box that he wears. */
s32 SnakeBoxGoesCommand(void) {
    s32 item = SnakeItemInUse();

    if (!(gItemFlags[item] & 8)) {
        return 0;
    }
    ItemSet(item, 0);
    NewBoxLost(&SnakeActorPtr->mObject->mMatrix, gSnakeControl->mMapBit);
    fn_7F29E120(lbl_80580B64);
    return 0;
}
