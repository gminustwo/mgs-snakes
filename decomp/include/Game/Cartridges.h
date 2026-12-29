#ifndef GAME_CARTRIDGES_H
#define GAME_CARTRIDGES_H

#include "Game/Body.h"
#include "Game/Effects.h"

/* The empty case and the smoke that leave a gun when it is fired: a function for each gun. hand: the matrix of the hand that holds it. holder
 * and by, his place, are not used and may be NULL. fn_7F26E954, fn_7F26ED88 and fn_7F26EDA8 are in Game/Effects.h. */
void fn_7F26DE64(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E0E4(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E104(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E308(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E328(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E52C(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E54C(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E730(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26E750(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26EB38(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26EB58(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26EF98(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F128(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F148(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F280(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F2A0(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F494(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F4B4(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F6A8(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F6C8(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F8BC(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26F8DC(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26FAB4(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26FCA0(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26FCC0(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26FED8(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F26FEF8(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F2700EC(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F27010C(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270300(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270320(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270514(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270534(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270748(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270768(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F27097C(Matrix* hand);
void fn_7F270A70(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270A90(Matrix* hand);
void fn_7F270B84(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270BA4(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270D90(Matrix* hand, Body* holder, const Vec4* by);
void fn_7F270DB0(Matrix* hand, const Vec4* offset);
void fn_7F270F48(Matrix* hand, const Vec4* offset);

#endif
