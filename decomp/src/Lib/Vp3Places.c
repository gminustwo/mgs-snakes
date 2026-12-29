#include "Lib/Vp3.h"

void Vp3SetBlockSize(Vp3* self) {
    Vp3SetFunctions(self);
    self->mBlockWidth = 8;
    self->mBlockHeight = 8;
}

void Vp3MakePlaces(Vp3* self) {
    s32 row, column;
    u32 columns = self->mColumns;
    u32 rows = self->mRows;
    u32 first, last, block;
    s32 y, x;
    u32 second;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < columns; column++) {
            block = row * columns + column;
            self->mPlaces[block].x = column * 8;
            self->mPlaces[block].y = row * 8;
        }
    }
    first = self->mGrayBlocks;
    columns >>= 1;
    rows >>= 1;
    for (row = 0; row < rows; row++) {
        for (column = 0; column < columns; column++) {
            block = column + (first + row * columns);
            self->mPlaces[block].x = column * 8;
            self->mPlaces[block].y = row * 8;
        }
    }
    first = self->mGrayBlocks + self->mColorBlocks;
    for (y = 0; y < rows; y++) {
        for (x = 0; x < columns; x++) {
            last = x + (first + y * columns);
            self->mPlaces[last].x = x * 8;
            self->mPlaces[last].y = y * 8;
        }
    }
}
