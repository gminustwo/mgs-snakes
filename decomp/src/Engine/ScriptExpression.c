#include "Engine/ScriptCode.h"

/* Expressions: values and operators in the order of a pocket calculator (3 4 +). */

enum { kOpEnd = 0, kOpAssign = 22 };

static s32 ScriptOperate(s32 op, s32 a, s32 b) {
    switch (op) {
    case 1: return -b;
    case 2: return !b;
    case 3: return ~b;
    case 4: return a + b;
    case 5: return a - b;
    case 6: return a * b;
    case 7: return a / b;
    case 8: return a % b;
    case 9: return a << b;
    case 10: return (u32)a >> b;
    case 11: return a == b;
    case 12: return a != b;
    case 13: return a < b;
    case 14: return a <= b;
    case 15: return a > b;
    case 16: return a >= b;
    case 17: return a | b;
    case 18: return a & b;
    case 19: return a ^ b;
    case 20: return a || b;
    case 21: return a && b;
    case 23: return b;
    }
    return 0;
}

typedef struct Operand {
    s32 mValue;                     /* 0x0 */
    char* mAt;                      /* 0x4  its code, for an assignment */
} Operand;

s32 ScriptEvaluate(char* at, s32* out) {
    Operand operands[8];
    s32 kind, value;
    ScriptWork* work = &gScript;
    char* p = at;
    Operand* top = operands;

    for (;;) {
        kind = *(u8*)p;
        if ((kind & 0xE0) == kScriptOperator) {
            s32 op = kind & ~0xE0;

            top--;
            if (op == kOpEnd) {
                if (out != NULL) {
                    *out = top->mValue;
                }
                return top->mValue;
            }
            if (op == kOpAssign) {
                if ((ScriptReadByte(top[-1].mAt) & 0xF0) == kScriptLocal) {
                    ScriptSetLocal(ScriptReadByte(top[-1].mAt) & 0xF, top->mValue);
                } else {
                    ScriptWriteVar(top[-1].mAt, top->mValue);
                }
                top[-1].mValue = top->mValue;
            } else {
                top[-1].mValue = ScriptOperate(op, top[-1].mValue, top->mValue);
                top[-1].mAt = NULL;
            }
            p++;
        } else {
            top->mAt = p;
            p = ScriptRead(p, &kind, &value);
            if (kind == kScriptBlock) {
                ScriptRunBlock((char*)value, NULL, 0);
                top->mValue = work->mResult;
            } else {
                top->mValue = value;
            }
            top++;
        }
    }
}

u8 ScriptReadByte(char* at) {
    return *at;
}
