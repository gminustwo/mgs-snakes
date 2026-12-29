// The decompilation's test engine with the converted functions in it: one runs on a fiber of its own, and everything it
// calls is the game's code in the interpreter (or a stand-in, for which the engine stops as it always does).
#include ENGINE
#include "gen.h"
#include <unordered_map>

namespace {
constexpr u32 BACK = 0x7F03FF80;    // where the game's functions return to when our code called them (a stop address)
void* g_main;
void* g_fiber;
rt::GuestFn g_fn;
std::unordered_map<u32, rt::GuestFn> g_at;
u32 g_ourPc;            // where the engine stopped
u64 g_limit;
bool g_waits;           // our code waits for a call to come back
rt::Ctx& ctx() { return reinterpret_cast<rt::Ctx&>(g_ctx); }
void leave() { SwitchToFiber(g_main); }
void check() { if (g_status) for (;;) leave(); }        // (a run that failed is never gone on with)
void WINAPI body(void*) {
    const u32 back = g_ctx.lr;
    g_fn(ctx());
    g_status = STOPPED; g_ourPc = back & ~3u; g_waits = false;
    for (;;) leave();
}
}  // namespace

namespace rt {
u8* g_base;
u32 tLd(u32 a, int n) { const u32 v = n == 1 ? rd8(a) : n == 2 ? rd16(a) : rd32(a); check(); return v; }
void tSt(u32 a, u32 v, int n) { if (n == 1) wr8(a, v); else if (n == 2) wr16(a, v); else wr32(a, v); check(); }
double fres(double v) { return ::fres(v); }
double frsqrte(double v) { return ::frsqrte(v); }
u32 fctiw(Ctx&, double v, bool t) { return ::fctiw(g_ctx, v, t); }
u32 mfspr(Ctx&, u32 s) { return ::mfspr(g_ctx, s); }
void mtspr(Ctx&, u32 s, u32 v) { ::mtspr(g_ctx, s, v); }
u32 mftb(Ctx&, u32 w) { return ::mftb(g_ctx, w); }
void illegal(Ctx&, u32 pc, u32) { fail(pc, BAD_CODE); check(); }
void poll(Ctx&, u32 pc) { if ((g_steps += 8) > g_limit) { fail(pc, TOO_LONG); check(); } }
void callGame(Ctx& c, u32 a) {
    c.lr = BACK;
    a &= ~3u;
    entered(g_ctx, a);
    if (stopAt(a)) {
        g_status = STOPPED; g_ourPc = a; g_waits = true;
        leave();        // the stand-in runs; engRun goes on from where the call returns
        return;
    }
    u32 pc = a;
    for (;;) {
        run(g_ctx, pc, g_limit);
        if (g_status != STOPPED) check();
        if (pc == BACK) { g_status = 0; return; }
        g_ourPc = pc; g_waits = true;       // a stop further down: go on in the game's code afterwards
        leave();
        pc = g_ourPc;
        if (pc == BACK) return;
    }
}
}  // namespace rt

API void engNative(u32 ours, u32 game) {
    if (!ours) { g_at.clear(); return; }
    for (const rt::Native* n = rt::g_native; n->at; n++) if (n->at == game) g_at[ours] = n->fn;
}
API void engNativeStart() { g_waits = false; }     // a new run: what the last one left waiting is over
API u32 engHas(u32 game) { for (const rt::Native* n = rt::g_native; n->at; n++) if (n->at == game) return 1; return 0; }
API const u8* engData(u32* n) { *n = rt::g_decompDataSize; return rt::g_decompData; }
API int engRunNative(u32* pc, u32* bad, u64 limit) {
    if (!g_main) g_main = ConvertThreadToFiber(nullptr);
    rt::g_base = g_base;
    g_limit = limit;
    auto it = g_at.find(*pc);
    if (it != g_at.end()) {
        if (g_fiber) DeleteFiber(g_fiber);
        g_fiber = CreateFiber(8 << 20, body, nullptr);
        g_fn = it->second; g_waits = false;
    } else if (!g_waits) {
        return engRun(pc, bad, limit);
    }
    g_status = 0; g_bad = 0; g_ourPc = *pc;
    SwitchToFiber(g_fiber);
    *pc = g_ourPc; *bad = g_bad;
    if (g_status != STOPPED) g_waits = false;
    return g_status;
}
