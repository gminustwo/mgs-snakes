#include "Lib/Vp3.h"

/* Where the blocks of a super block are. They come in an order in which each is next to the one before it (Hilbert's curve). */

static s32 kQuarters[4] = {0, 2, 3, 1};     /* 7F495098 */
static s32 kBlocks[4][4] = {        /* 7F4950A8 */
    {0, 1, 3, 2}, {0, 2, 3, 1}, {0, 2, 3, 1}, {3, 2, 0, 1}
};

s32 Vp3MapBlock(s32 (*map)[4][4], u32 super, u32 quarter, u32 block) {
    return map[super][kQuarters[quarter]][kBlocks[quarter][block]];
}

s32 Vp3MapMacro(s32 (*map)[4][4], u32 super, u32 quarter) {
    return map[super][kQuarters[quarter]][0];
}

static void MapPlane(s32 (*map)[4][4], u32 super, u32 block, u32 columns, u32 rows);

void Vp3MakeMap(s32 (*map)[4][4], u32 graySupers, u32 colorSupers, u32 columns, u32 rows) {
    u32 i, k;

    for (i = 0; i < graySupers + colorSupers * 2; i++) {
        for (k = 0; k < 4; k++) {
            map[i][k][0] = -1;
            map[i][k][1] = -1;
            map[i][k][2] = -1;
            map[i][k][3] = -1;
        }
    }
    MapPlane(map, 0, 0, columns, rows);
    MapPlane(map, graySupers, columns * rows, columns / 2, rows / 2);
    MapPlane(map, graySupers + colorSupers, columns * rows * 5 / 4, columns / 2, rows / 2);
}

static void MapPlane(s32 (*map)[4][4], u32 super, u32 block, u32 columns, u32 rows) {
    u32 superColumn, part, y;
    u32 superRows = rows / 4 + (rows % 4 ? 1 : 0);
    u32 quarter, superRow, column, x;
    u32 superColumns = columns / 4 + (columns % 4 ? 1 : 0);
    u32 row;

    for (superRow = 0; superRow < superRows; superRow++) {
        for (superColumn = 0; superColumn < superColumns; superColumn++) {
            row = superRow * 4;
            for (y = 0; y < 4 && row < rows; y++, row++) {
                column = superColumn * 4;
                for (x = 0; x < 4 && column < columns; x++, column++) {
                    if (y < 2) {
                        quarter = x < 2 ? 0 : 1;
                    } else {
                        quarter = x < 2 ? 2 : 3;
                    }
                    if (y % 2) {
                        part = x % 2 ? 3 : 2;
                    } else {
                        part = x % 2 ? 1 : 0;
                    }
                    map[super][quarter][part] = block++;
                }
                block += columns - x;
            }
            super++;
            block -= y * columns - x;
        }
        block += 3 * columns;
    }
}

u32 Vp3PixelOf(u32* pixels, u32 block) {
    return pixels[block];
}
