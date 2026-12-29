#ifndef GAME_ITEMPANELS_H
#define GAME_ITEMPANELS_H

#include "types.h"

/* The pictures of weapons and items with their names and counts, for the windows where the player chooses (Game/ItemWindow.c) and for
   those that show what Snake holds (7F1BE9D8 and others). Drawing works while the actor of NewItemPanels is there. */

enum { kPanelRationFrozen = 1 };                    /* of ItemPanelFlags; set by Game/RationFreeze.c */
s32 fn_7F19A93C(void);                              /* the flags */
void fn_7F19A94C(s32 flags);                        /* adds, */
void fn_7F19A960(s32 flags);                        /* clears them */

enum {                                              /* the lowest two bits of the next two's flags */
    kPanelPlain = 0,                                /* in the game */
    kPanelChosen = 1,                               /* the others are for a list: colored if Snake has it in his hand or had it before */
    kPanelDark = 2,
    kPanelCrossed = 4                               /* a sign over the picture */
};
/* alphas: up to 0x80 */
void fn_7F19AEA8(s32 x, s32 y, s32 item, s32 alpha, s32 textAlpha, s32 flags);
void fn_7F19B33C(s32 x, s32 y, s32 weapon, s32 alpha, s32 textAlpha, s32 flags);
void fn_7F19B7D0(s32 x, s32 y, s32 group, s32 alpha, u32 color);        /* a narrow empty one; group is not used */
void fn_7F19B814(u8* text);                         /* what stands in the next one */
void fn_7F19B8AC(s32 x, s32 y, s32 isWeapon);       /* the description */
void* NewItemPanels(void);                          /* 7F19C070  NULL: they are there already */

#endif
