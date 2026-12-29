#include "types.h"

/* The script's command 0xE40542. Its place between two other files says that it isn't in the file of the function it calls. */

s32 SnakeShadowCommand(void);       /* 7F28CC08 */

s32 SnakeShadowStart(void) {
    SnakeShadowCommand();
    return 0;
}
