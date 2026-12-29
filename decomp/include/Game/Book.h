#ifndef GAME_BOOK_H
#define GAME_BOOK_H

#include "Game/Body.h"

extern u8 gBooks;                               /* 80580948  how many lie around */

/* The book that Snake puts down lies there for two minutes. NULL: 16 lie around already. */
void* NewBook(Body* body, const Angles* angles);        /* 7F23A954  body: the book in his hand; angles: the ground's slope and the way he looks */

#endif
