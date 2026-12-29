#include "types.h"

/* A list that no function was found to fill, so what looks something up in it never finds it. It may have been for somebody who acts
 * together with Snake (a guess): what he is told would be kept here. */

typedef struct Partner {
    u8 x00_[0x190];
    s32 mName;                      /* 0x190 */
} Partner;
CHECK_OFFSETOF(Partner, mName, 0x190);

typedef struct PartnerOrder {
    s32 mKind;                      /* 0x00 */
    s32 mValues[6];                 /* 0x04 */
    s32 mName;                      /* 0x1C */
} PartnerOrder;
CHECK_SIZEOF(PartnerOrder, 0x20);

static PartnerOrder sOrder;         /* 805806F8 */
static Partner** sPartners;         /* 80580718 */
static s32 sPartnerCount;           /* 8058071C */

static void PartnerSetOrder(s32 name, s32 kind, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);
static Partner* PartnerFind(s32 name);

static void PartnerSetOrder(s32 name, s32 kind, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    PartnerOrder* order = &sOrder;

    order->mName = name;
    order->mKind = kind;
    order->mValues[0] = a;
    order->mValues[1] = b;
    order->mValues[2] = c;
    order->mValues[3] = d;
    order->mValues[4] = e;
    order->mValues[5] = f;
}

void fn_7F28D180(s32 name, s32 value) {
    if (PartnerFind(name) != NULL) {
        PartnerSetOrder(name, 3, value, 0, 0, 0, 0, 0);
    }
}

static Partner* PartnerFind(s32 name) {
    s32 i;

    for (i = 0; i < sPartnerCount; i++) {
        if (name == sPartners[i]->mName) {
            return sPartners[i];
        }
    }
    return NULL;
}
