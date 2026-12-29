// Guest threads and exceptions on host fibers.
//
// The game's own OS (Dolphin SDK) schedules threads by saving and loading OSContext
// structures: OSSaveContext returns 0, and later OSLoadContext of that context makes it
// "return" 1 again; exceptions save the interrupted state into OSCurrentContext and a
// handler later OSLoadContext's it. Recompiled code keeps its state on the host stack, so:
//   * every guest context belongs to a host fiber (a fresh context gets a new fiber),
//   * OSSaveContext records the caller's jump buffer (RT_SAVECTX_CALL in generated code),
//   * an exception is delivered at a safepoint inside a host frame that records its own
//     jump buffer; loading that context jumps back there and the code continues,
//   * loading a context owned by another fiber switches to that fiber.
// Only one fiber runs at a time, so the guest sees a single CPU, as on the console.
//
// The fibers are our own rather than Windows': stacks at fixed addresses (memory.cpp) and
// switches through rt_setjmp/rt_longjmp, so a save state can copy them and put them back
// (also in a later session). The program's main thread is the root: it starts the boot
// fiber and otherwise only takes and restores snapshots, on its own stack.
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

#include <unordered_map>
#include <vector>
#ifdef R2_FIBER_THREADS
#include <condition_variable>
#include <mutex>

#include "host_thread.h"
#endif

#include "runtime.h"
#include "savestate.h"
#include "table.h"

// A fresh fiber starts here: rbx = the fiber, r12 = its entry function (initJb below);
// AArch64: x19 and x20; PowerPC: r14 and r15.
#if defined(__powerpc__) && !defined(__powerpc64__)
// (r1 points 64 bytes below the stack's top: the back chain ends there, the callee saves LR at 4(r1))
asm(R"(
    .text
    .align 2
    .globl r2FiberTrampoline
    .type r2FiberTrampoline, @function
r2FiberTrampoline:
    li 0, 0
    stw 0, 0(1)
    mr 3, 14
    mtctr 15
    bctrl
    trap
    .size r2FiberTrampoline, . - r2FiberTrampoline
)");
extern "C" void r2FiberTrampoline();
#elif defined(__aarch64__)
extern "C" __attribute__((naked)) void r2FiberTrampoline() {
    asm volatile(
        "mov x0, x19\n\t"
        "mov x29, #0\n\t"  // (the end of the frame chain for unwinders)
        "blr x20\n\t"
        "brk #0\n\t");
}
#elif defined(_WIN32)
extern "C" __attribute__((naked)) void r2FiberTrampoline() {
    asm volatile(
        "movq %rbx, %rcx\n\t"
        "subq $32, %rsp\n\t"
        "callq *%r12\n\t"
        "ud2\n\t");
}
#else
// (System V: the argument in rdi, no shadow space; rsp is 16-byte aligned here)
extern "C" __attribute__((naked)) void r2FiberTrampoline() {
    asm volatile(
        "movq %rbx, %rdi\n\t"
        "callq *%r12\n\t"
        "ud2\n\t");
}
#endif

#ifdef __ANDROID__
#include <pthread.h>

// fn(arg) with the stack pointer at sp; back on the caller's stack after (x29, callee-saved, keeps it)
extern "C" __attribute__((naked)) void r2CallOnStack(void (*fn)(void*), void* arg, void* sp) {
    asm volatile(
        "stp x29, x30, [sp, #-16]!\n\t"
        "mov x29, sp\n\t"
        "mov sp, x2\n\t"
        "mov x16, x0\n\t"
        "mov x0, x1\n\t"
        "blr x16\n\t"
        "mov sp, x29\n\t"
        "ldp x29, x30, [sp], #16\n\t"
        "ret\n\t");
}
#endif

namespace rt {

#ifdef __ANDROID__
// runtime.h. The calls run in the lower half of the thread's own stack: the root (the program's main
// thread, threads above) keeps to the top, and it and the fibers never run at the same time.
void onThreadStack(void (*fn)(void*), void* arg) {
    static thread_local u8* lo = nullptr;
    static thread_local u8* hi = nullptr;
    if (!hi) {
        pthread_attr_t a;
        if (pthread_getattr_np(pthread_self(), &a) == 0) {
            void* base = nullptr;
            size_t size = 0;
            if (pthread_attr_getstack(&a, &base, &size) == 0 && base && size >= (1u << 20)) {
                lo = static_cast<u8*>(base);
                hi = lo + size;
            }
            pthread_attr_destroy(&a);
        }
    }
    u8* const sp = static_cast<u8*>(__builtin_frame_address(0));
    if (!hi || (sp >= lo && sp < hi)) {
        fn(arg);
        return;
    }
    r2CallOnStack(fn, arg, reinterpret_cast<void*>((u64(lo) + u64(hi - lo) / 2) & ~u64(15)));
}
#endif
}  // namespace rt
#ifdef __ANDROID__
// Aurora's hook for its calls that reach Java (patches/aurora/0070: the on-screen keyboard's start and
// stop, from the menu's frame)
extern "C" void aurora_platform_call(void (*fn)(void*), void* arg) { rt::onThreadStack(fn, arg); }
#endif
namespace rt {

extern volatile u32 g_irqLine;

namespace {

// OSContext layout
constexpr u32 kGpr = 0x000, kCr = 0x080, kLr = 0x084, kCtr = 0x088, kXer = 0x08C, kFpscr = 0x194, kSrr0 = 0x198,
              kSrr1 = 0x19C, kState = 0x1A2, kGqr = 0x1A4;
constexpr u16 kStateExc = 2;
constexpr u32 kMsrEE = 0x8000;

struct IrqFrame {
    JmpBuf jb;
    u32 ctxAddr;
    u32 pc;
    Ctx snapshot;
};

struct HostFiber {
    JmpBuf jb;           // where it continues when switched to
    u8* lo = nullptr;    // its stack [lo, hi), committed
    u8* hi = nullptr;
    bool used = false;
    u32 bootEntry = 0;   // the boot fiber: the DOL's entry point (no OSContext)
    Ctx ctx{};
    u32 resumeCtx = 0;   // set by whoever switches to this fiber
    int id = 0;
#ifdef R2_FIBER_THREADS
    JmpBuf* savePlace = nullptr;  // where a context saved now comes back to (threadSwitchEntry)
    bool switchBody = false;      // the next entry of SelectThread is the call threadSwitchEntry makes
#endif
};

enum class Kind : u32 { Fresh, Running, Saved, Exc };
struct Rec {
    HostFiber* fiber = nullptr;
    Kind kind = Kind::Fresh;
    JmpBuf* jb = nullptr;       // Saved: caller's jump buffer (on that fiber's stack)
    IrqFrame* frame = nullptr;  // Exc: delivering frame
};

// Static storage: recompiled frames hold &fiber->ctx, frames and stacks are at fixed addresses.
constexpr int kMaxFrames = 64;
HostFiber s_fibers[kMaxFibers];
IrqFrame s_framePool[kMaxFrames];
bool s_frameUsed[kMaxFrames];

struct Root {
    JmpBuf jb;
    void *base = nullptr, *limit = nullptr, *dealloc = nullptr;  // the main thread's stack (TEB)
} s_root;
void (*s_rootFn)() = nullptr;  // what the root does when a fiber hands it control

std::unordered_map<u32, Rec> s_recs;
bool s_log = false;
IrqFrame* s_resumeFrame = nullptr;
HostFiber* s_cur = nullptr;
int s_nextId = 0;
u32 s_addrInitContextOrig = 0, s_addrSaveContext = 0;

u32 symAddr(const char* name) {
    for (const SymName* s = g_symNames; s->name; s++)
        if (!strcmp(s->name, name)) return s->addr;
    fatal("symbol %s missing from config/GGSEA4/symbols.txt", name);
}

IrqFrame* frameAlloc() {
    for (int i = 0; i < kMaxFrames; i++)
        if (!s_frameUsed[i]) {
            s_frameUsed[i] = true;
            return &s_framePool[i];
        }
    fatal("more than %d exceptions in flight", kMaxFrames);
}
void frameFree(IrqFrame* f) { s_frameUsed[f - s_framePool] = false; }

// --- stacks and switching -------------------------------------------------------------------
// The TEB's stack bounds follow the fiber running (stack probes, exception dispatch).
void setTebStack(void* base, void* limit, void* dealloc) {
#ifdef _WIN32
    NT_TIB* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
    tib->StackBase = base;
    tib->StackLimit = limit;
    *reinterpret_cast<void**>(reinterpret_cast<u8*>(tib) + 0x1478) = dealloc;  // TEB64 DeallocationStack
#else
    (void)base, (void)limit, (void)dealloc;  // (Linux keeps no stack bounds per thread)
#endif
}

#ifdef R2_FIBER_THREADS
// Fibers as host threads (R2_FIBER_THREADS: Snakes 360 in Xenia). Each fiber, and the root, is a host
// thread of its own, and only one runs at a time: a switch wakes the thread switched to and waits
// for its own turn. Xenia unwinds its own stack from a record of each thread's open calls, in the
// order of their stack pointers: several stacks on one thread do not fit in it. The jumps within one
// fiber's stack (exceptions, resuming a saved context) go to a call that is still open (rt_calljmp,
// sjlj.cpp), the only kind it can unwind to. Save states are not made in this mode.
struct Turn {
    std::mutex m;
    std::condition_variable cv;
    bool go = false;
    void give() {
        {
            std::lock_guard lk(m);
            go = true;
        }
        cv.notify_one();
    }
    void take() {
        std::unique_lock lk(m);
        cv.wait(lk, [this] { return go; });
        go = false;
    }
};
struct FiberThread {
    Turn turn;
    HostThread thread;
    JmpBuf* exitJb = nullptr;  // on the thread's own stack: where it ends
    bool started = false, retire = false;
};
Turn s_rootTurn;
FiberThread s_fiberThreads[kMaxFibers];

FiberThread& threadOf(const HostFiber* f) { return s_fiberThreads[f - s_fibers]; }
HostFiber* fiberOfJb(const JmpBuf* jb) {
    for (HostFiber& f : s_fibers)
        if (&f.jb == jb) return &f;
    fatal("switch from an unknown jump buffer");
}

void fiberEntry(HostFiber* f);
void fiberThreadMain(HostFiber* f) {
    JmpBuf exitJb;
    threadOf(f).exitJb = &exitJb;
    rt_calljmp(&exitJb, [](void* p) {
        HostFiber* const f = static_cast<HostFiber*>(p);
        FiberThread& t = threadOf(f);
        t.turn.take();
        if (!t.retire) fiberEntry(f);  // (never returns: the game's threads end by switching away)
    }, f);
}

// Waits for the caller's turn; a fiber whose guest thread ended ends its host thread then (retireThread).
void takeTurn(JmpBuf* fromJb) {
    if (fromJb == &s_root.jb) return s_rootTurn.take();
    FiberThread& t = threadOf(fiberOfJb(fromJb));
    t.turn.take();
    if (t.retire) rt_longjmp(t.exitJb, 1);
}
void giveTurn(HostFiber* to) {
    FiberThread& t = threadOf(to);
    if (!t.started) {
        t.started = true;
        t.thread = HostThread(fiberThreadMain, to);
    }
    t.turn.give();
}

// Continues `to` where it was; returns when someone switches back to the caller.
void switchStack(JmpBuf* fromJb, HostFiber* to) {
    giveTurn(to);
    takeTurn(fromJb);
}
void switchToRoot(JmpBuf* fromJb) {
    s_rootTurn.give();
    takeTurn(fromJb);
}

// A fiber back in the pool: its thread (waiting for a turn that would never come) ends first.
void retireThread(HostFiber* f) {
    FiberThread& t = threadOf(f);
    if (!t.started) return;
    t.retire = true;
    t.turn.give();
    t.thread.join();
    t.retire = false;
    t.started = false;
    t.exitJb = nullptr;
}

void allocStack(HostFiber*) {}  // (each fiber's thread has a stack of its own)
void initJb(HostFiber* f) { memset(&f->jb, 0, sizeof f->jb); }
#else
// Continues `to` where it was; returns when someone switches back to the caller (whose place
// goes to *fromJb).
void switchStack(JmpBuf* fromJb, HostFiber* to) {
    if (rt_setjmp(fromJb) == 0) {
        setTebStack(to->hi, to->lo, to->lo);
        rt_longjmp(&to->jb, 1);
    }
}
void switchToRoot(JmpBuf* fromJb) {
    if (rt_setjmp(fromJb) == 0) {
        setTebStack(s_root.base, s_root.limit, s_root.dealloc);
        rt_longjmp(&s_root.jb, 1);
    }
}

void allocStack(HostFiber* f) {
    if (f->lo) return;
    const int i = int(f - s_fibers);
    u8* lo = fiberStackRegion() + u64(i) * kFiberStackSize;
#ifdef _WIN32
    if (!VirtualAlloc(lo, kFiberStackSize, MEM_COMMIT, PAGE_READWRITE)) fatal("cannot commit the stack of fiber %d", i);
#else
    if (mprotect(lo, kFiberStackSize, PROT_READ | PROT_WRITE) != 0) fatal("cannot commit the stack of fiber %d", i);
#endif
    f->lo = lo;
    f->hi = lo + kFiberStackSize;
}

void fiberEntry(HostFiber* f);
void initJb(HostFiber* f) {
    memset(&f->jb, 0, sizeof f->jb);
    f->jb.arg() = u64(f);
    f->jb.sp() = (u64(f->hi) - 64) & ~15ull;
    f->jb.entry() = u64(&fiberEntry);
    f->jb.pc() = u64(&r2FiberTrampoline);
}
#endif

void loadAll(Ctx& c, u32 ctx) {
    for (int i = 0; i < 32; i++) c.r[i] = rd32(ctx + kGpr + 4 * i);
    c.mtcrf(0xFF, rd32(ctx + kCr));
    c.lr = rd32(ctx + kLr);
    c.ctr = rd32(ctx + kCtr);
    c.setxer(rd32(ctx + kXer));
    for (int i = 1; i < 8; i++) c.gqr[i] = rd32(ctx + kGqr + 4 * i);
    c.msr = rd32(ctx + kSrr1);
}

[[noreturn]] void resumeLocal(u32 ctx);

void fiberEntry(HostFiber* f) {
    Ctx& c = f->ctx;
    if (f->bootEntry) {
        dispatch(c, f->bootEntry);
        logf("boot", "the game returned from its entry point");
        quit(0);
    }
    const u32 ctx = f->resumeCtx;
    loadAll(c, ctx);
    c.fpscr = rd32(ctx + kFpscr);
    c.fiber = f;
    s_recs[ctx] = Rec{f, Kind::Running, nullptr, nullptr};
    const u32 pc = rd32(ctx + kSrr0);
    logf("thread", "fiber %d starts context %08X at %s (sp=%08X)", f->id, ctx, describeAddr(pc).c_str(), c.r[1]);
    const u32 back = c.lr;      // (a function from the decompilation does not put LR back)
    dispatch(c, pc);
    // The entry returned: continue at LR (OSExitThread), as blr would.
    dispatch(c, back);
    fatal("thread context %08X ran past its exit (lr=%08X)", ctx, back);
}

// Fibers nothing can resume any more go back to the pool. A fiber is resumed only through a
// record of a context saved on it (OSSaveContext) or of an exception frame delivered on it; a
// guest thread that ended switched away without saving its context (OSExitThread: its record
// stays Running), and a context the OS initialized again for a new thread (OSInitContext:
// Fresh, no fiber) leaves its old fiber with no record at all. The Twin Snakes starts its
// loader thread again (context 801EC6F0 at 8000D800) for every load: without this, the 16th
// start stopped the game ("more than 16 guest threads", ~60 s into the opening).
int reclaimFibers() {
    int n = 0;
    for (u32 i = 1; i < kMaxFibers; i++) {
        HostFiber* f = &s_fibers[i];
        if (!f->used || f == s_cur) continue;
        bool live = false;
        for (const auto& [ctx, r] : s_recs)
            if (r.fiber == f && (r.kind == Kind::Saved || r.kind == Kind::Exc)) {
                live = true;
                break;
            }
        if (live) continue;
        for (auto it = s_recs.begin(); it != s_recs.end();)  // its ended thread's Running record
            it = it->second.fiber == f ? s_recs.erase(it) : std::next(it);
#ifdef R2_FIBER_THREADS
        retireThread(f);
#endif
        f->used = false;
        n++;
    }
    return n;
}

HostFiber* newFiber() {
    // R2_FIBER_LIMIT=<n>: use only n fibers (tests reach the reclaiming sooner)
    static const u32 limit = [] {
        const char* e = getenv("R2_FIBER_LIMIT");
        const u32 n = e ? u32(atoi(e)) : kMaxFibers;
        return n >= 4 && n <= kMaxFibers ? n : kMaxFibers;
    }();
    for (int pass = 0; pass < 2; pass++) {
        for (u32 i = 1; i < limit; i++) {
            HostFiber* f = &s_fibers[i];
            if (f->used) continue;
            allocStack(f);
            f->used = true;
            f->bootEntry = 0;
            f->ctx = Ctx{};
            f->ctx.fiber = f;
            f->resumeCtx = 0;
            f->id = ++s_nextId;
            initJb(f);
            return f;
        }
        const int n = reclaimFibers();
        static int logged = 0;
        if (n && logged++ < 4) logf("thread", "%d fibers of ended guest threads back in the pool", n);
        if (!n) break;
    }
    fatal("more than %u guest threads", limit - 1);
}

// Switch to fiber f and ask it to resume context ctx. Returns only by jumping elsewhere.
[[noreturn]] void switchTo(HostFiber* f, u32 ctx) {
    HostFiber* me = s_cur;
    f->resumeCtx = ctx;
    s_cur = f;
    switchStack(&me->jb, f);
    // Someone switched back to us: resume the context they asked for.
    s_cur = me;
    resumeLocal(me->resumeCtx);
}

[[noreturn]] void resumeLocal(u32 ctx) {
    auto it = s_recs.find(ctx);
    if (it == s_recs.end() || it->second.fiber != s_cur)
        fatal("resume of context %08X on fiber %d, which does not own it", ctx, s_cur->id);
    Rec& r = it->second;
    switch (r.kind) {
    case Kind::Exc:
        s_resumeFrame = r.frame;
        rt_longjmp(&r.frame->jb, 1);
    case Kind::Saved:
        if (!r.jb) fatal("context %08X was saved without a resume point", ctx);
        s_cur->ctx.resumeCtxAddr = ctx;
        rt_longjmp(r.jb, 1);
    default:
        fatal("context %08X cannot be resumed (state %d)", ctx, int(r.kind));
    }
}

}  // namespace

#ifdef R2_FIBER_THREADS
// Who has the turn, for a hang report (Snakes 360's watchdog)
std::string threadsTurnState() {
    std::string out;
    char b[96];
    snprintf(b, sizeof b, "current fiber %d; root %s", s_cur ? s_cur->id : -1, s_rootTurn.go ? "has a turn waiting" : "waits");
    out += b;
    for (u32 i = 0; i < kMaxFibers; i++) {
        const FiberThread& t = s_fiberThreads[i];
        if (!s_fibers[i].used && !t.started) continue;
        snprintf(b, sizeof b, "; fiber %d%s%s%s", s_fibers[i].id, t.started ? "" : " (no thread)", t.turn.go ? " has a turn waiting" : "",
                 &s_fibers[i] == s_cur ? " (current)" : "");
        out += b;
    }
    return out;
}
#endif

Ctx& curCtx() { return s_cur->ctx; }

#ifdef R2_FIBER_THREADS
// The OS's SelectThread saves the current thread's context (OSSaveContext, its only caller) and loads
// the next one's; when the thread is loaded again OSSaveContext returns a second time and SelectThread
// returns 0 to its caller. Here the whole function runs inside an rt_calljmp: loading the thread again
// ends that call, and the rest of SelectThread - its way out - runs in the interpreter.
bool threadSwitchEntry(Ctx& c, u32 addr) {
    HostFiber* const f = s_cur;
    if (f->switchBody) {  // the call below: the function itself
        f->switchBody = false;
        return false;
    }
    JmpBuf jb;
    struct Call {
        Ctx& c;
        u32 addr;
    } call{c, addr};
    f->savePlace = &jb;
    f->switchBody = true;
    const int resumed = rt_calljmp(&jb, [](void* p) {
        const Call& k = *static_cast<Call*>(p);
        dispatch(k.c, k.addr);
    }, &call);
    if (resumed) {
        ctxResumed(c);
        interpretFunction(c, c.lr);
    }
    return true;
}
#endif

// The running guest thread's calls (fatal errors): LR, then the return addresses its stack's
// back chain holds (each frame's caller saved its LR at back chain + 4).
std::string guestBacktrace() {
    if (!s_cur) return {};
    const Ctx& c = s_cur->ctx;
    std::string out = "guest calls (fiber " + std::to_string(s_cur->id) + ", newest first): " + describeAddr(c.lr);
    u32 sp = c.r[1];
    for (int i = 0; i < 24 && sp; i++) {
        const u32 next = peekGuest32(sp);
        if (!next || next <= sp || next - sp > 0x100000) break;
        out += " < " + describeAddr(peekGuest32(next + 4));
        sp = next;
    }
    return out + "\n";
}

void threadsInit(Ctx*& boot) {
#ifdef _WIN32
    NT_TIB* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
    s_root.base = tib->StackBase;
    s_root.limit = tib->StackLimit;
    s_root.dealloc = *reinterpret_cast<void**>(reinterpret_cast<u8*>(tib) + 0x1478);
#endif
    HostFiber* f = &s_fibers[0];
    allocStack(f);
    f->used = true;
    f->ctx.fiber = f;
    s_cur = f;
    boot = &f->ctx;
    s_log = envFlag("R2_IRQ_LOG");
    s_addrInitContextOrig = symAddr("OSInitContext");
    s_addrSaveContext = symAddr("OSSaveContext");
#ifdef R2_FIBER_THREADS
    const u32 select = symAddr("SelectThread");
    bool found = false;
    for (u32 i = 0; i < g_funcCount; i++)
        if (select && g_funcTable[i].addr == select) {
            g_fnFlags[i] |= kFnSwitches;
            found = true;
        }
    if (!found) fatal("the OS's SelectThread is not known in this release");
#endif
}

// The main thread from here on: the boot fiber runs the game; whenever a fiber hands control
// back (threadsYieldToRoot) the root runs what it asked for and continues the current fiber,
// which after a state load is the one the state was saved on.
void threadsRun(u32 entry) {
    HostFiber* f = &s_fibers[0];
    f->bootEntry = entry;
    initJb(f);
    for (;;) {
        switchStack(&s_root.jb, s_cur);
        if (void (*fn)() = s_rootFn) {
            s_rootFn = nullptr;
            fn();
        }
    }
}

void threadsYieldToRoot(void (*fn)()) {
    s_rootFn = fn;
    switchToRoot(&s_cur->jb);
}

// --- HLE: the OS context primitives -----------------------------------------------------
void hle_OSSaveContext(Ctx& c) {
    const u32 ctx = c.r[3];
    GuestFn orig = lookupOrig(s_addrSaveContext);
    orig(c);  // writes the guest context exactly as the original does; r3 = 0
#ifdef R2_FIBER_THREADS
    c.pendingJmp = s_cur->savePlace;
#endif
    s_recs[ctx] = Rec{s_cur, Kind::Saved, static_cast<JmpBuf*>(c.pendingJmp), nullptr};
    if (s_log) logf("ctx", "save %08X on fiber %d (jb %p, lr %08X)", ctx, s_cur->id, c.pendingJmp, c.lr);
    c.pendingJmp = nullptr;
}

void ctxResumed(Ctx& c) {
    // OSLoadContext of a context saved by OSSaveContext: registers come back from it
    // (r3 = 1, stored by OSSaveContext), FP state stays (lazy FPU switching).
    const u32 ctx = c.resumeCtxAddr;
    c.r[0] = rd32(ctx + kGpr);
    c.r[1] = rd32(ctx + kGpr + 4);
    c.r[2] = rd32(ctx + kGpr + 8);
    for (int i = 13; i < 32; i++) c.r[i] = rd32(ctx + kGpr + 4 * i);
    c.r[3] = rd32(ctx + kGpr + 12);
    c.r[4] = rd32(ctx + kGpr + 16);
    c.mtcrf(0xFF, rd32(ctx + kCr));
    c.lr = rd32(ctx + kLr);
    c.ctr = rd32(ctx + kCtr);
    c.setxer(rd32(ctx + kXer));
    for (int i = 1; i < 8; i++) c.gqr[i] = rd32(ctx + kGqr + 4 * i);
    c.msr = rd32(ctx + kSrr1);
    s_recs[ctx].kind = Kind::Running;
    if ((c.msr & kMsrEE) && g_irqLine) g_irqPending = 1;
}

void hle_OSLoadContext(Ctx& c) {
    const u32 ctx = c.r[3];
    const u16 st = u16(rd16(ctx + kState));
    if (st & kStateExc) wr16(ctx + kState, st & ~kStateExc);
    auto it = s_recs.find(ctx);
    if (s_log)
        logf("ctx", "load %08X from fiber %d: %s", ctx, s_cur->id,
             it == s_recs.end() ? "unknown" : it->second.kind == Kind::Fresh ? "fresh" : it->second.kind == Kind::Saved ? "saved" : it->second.kind == Kind::Exc ? "exception" : "running");
    if (it == s_recs.end() || it->second.kind == Kind::Fresh) {
        HostFiber* f = newFiber();
        switchTo(f, ctx);
    }
    if (it->second.fiber == s_cur) resumeLocal(ctx);
    switchTo(it->second.fiber, ctx);
}

void hle_OSInitContext(Ctx& c) {
    const u32 ctx = c.r[3];
    lookupOrig(s_addrInitContextOrig)(c);
    s_recs[ctx] = Rec{nullptr, Kind::Fresh, nullptr, nullptr};
}

// --- exceptions -----------------------------------------------------------------------
void deliverException(Ctx& c, u32 exc, u32 pc) { deliverExceptionTo(c, exc, pc, 0, 0); }

// handler != 0: the exception goes to that guest function as handler(context, arg) instead of
// the OS exception table's handler(exc, context) - the SDK VM library's DSI vector stub saves
// the registers into OSCurrentContext the same way and calls its fault handler with (context,
// DAR) (vm.cpp). Either handler ends in OSLoadContext, which resumes the access here. sp: the
// handler's stack, where the interrupted code's may not be known (a page fault in recompiled code).
void deliverExceptionTo(Ctx& c, u32 exc, u32 pc, u32 handlerFn, u32 arg, u32 sp) {
    u32 ctx = rd32(0x800000D4);  // OSCurrentContext
    if (!ctx) {
        // Rebel Strike took an external interrupt with OSCurrentContext = 0 (Red Three). Hardware's
        // exception prologue then saves the registers at the physical current context, 0 - over
        // the disc ID and boot info - and goes on; here they go to a scratch context at the end of
        // the port's arena, which the handler's OSLoadContext resumes like any other.
        ctx = kPortArena + kPortArenaSize - 0x1000;
        static int warned = 0;
        if (warned++ < 4) {
            std::string chain = guestBacktrace();
            if (!chain.empty() && chain.back() == '\n') chain.pop_back();
            logf("irq", "exception %u at %08X with no current context: saved to a scratch context; %s", exc, pc,
                 chain.c_str());
        }
    }
    for (int i = 0; i < 32; i++) wr32(ctx + kGpr + 4 * i, c.r[i]);
    wr32(ctx + kCr, c.getcr());
    wr32(ctx + kLr, c.lr);
    wr32(ctx + kCtr, c.ctr);
    wr32(ctx + kXer, c.getxer());
    wr32(ctx + kSrr0, pc);
    wr32(ctx + kSrr1, c.msr);
    for (int i = 1; i < 8; i++) wr32(ctx + kGqr + 4 * i, c.gqr[i]);
    wr16(ctx + kState, rd16(ctx + kState) | kStateExc);

    if (s_log) logf("irq", "exception %u at %08X, context %08X, handler %08X, INTSR&MASK pending=%d", exc, pc, ctx, rd32(0x80003000 + exc * 4), int(piPending()));
    IrqFrame* fr = frameAlloc();
    fr->ctxAddr = ctx;
    fr->pc = pc;
    fr->snapshot = c;
    s_recs[ctx] = Rec{s_cur, Kind::Exc, nullptr, fr};
#ifdef R2_FIBER_THREADS
    auto run = [&] {
#else
    if (rt_setjmp(&fr->jb) == 0) {
#endif
        const u32 handler = handlerFn ? handlerFn : rd32(0x80003000 + exc * 4);
        if (!handler) fatal("exception %u at %08X with no handler installed", exc, pc);
        c.srr0 = pc;
        c.srr1 = c.msr;
        c.msr &= ~kMsrEE;
        c.r[3] = handlerFn ? ctx : exc;
        c.r[4] = handlerFn ? arg : ctx;
        c.lr = 0;
        if (sp) c.r[1] = sp;
        dispatch(c, handler);
        logf("irq", "exception %u handler %08X returned instead of loading a context", exc, handler);
#ifdef R2_FIBER_THREADS
    };
    rt_calljmp(&fr->jb, [](void* p) { (*static_cast<decltype(run)*>(p))(); }, &run);
#else
    }
#endif
    // Back from the exception (OSLoadContext of ctx, or the handler returned).
    HostFiber* me = s_cur;
    if (s_resumeFrame) {
        fr = s_resumeFrame;
        s_resumeFrame = nullptr;
    }
    if (s_log) logf("irq", "return from exception to %08X on fiber %d", fr->pc, me->id);
    Ctx& cc = me->ctx;
    void* pend = cc.pendingJmp;
    cc = fr->snapshot;
    cc.pendingJmp = pend;
    auto it = s_recs.find(fr->ctxAddr);
    if (it != s_recs.end() && it->second.frame == fr) it->second = Rec{me, Kind::Running, nullptr, nullptr};
    frameFree(fr);
}

u64 g_safepoints = 0, g_exceptions = 0;  // R2_GX_LOG statistics

void safepoint(Ctx& c, u32 pc) {
    g_safepoints++;
    pipeSync();
    // a save state request: the snapshot is taken here, with only recompiled frames (and the
    // runtime's own exception / page fault frames) below
    // (not while a page fault is being handled: on Linux that runs inside a signal handler)
    if (state::g_pending && !g_vmFaults) [[unlikely]] state::service(c);
    g_irqPending = 0;
    runDueEvents();
    if (!(c.msr & kMsrEE)) return;
    if (piPending()) {
        deliverException(c, 4, pc);
    } else if (decPending()) {
        decAck();
        deliverException(c, 8, pc);
    }
    // more to take once the handler is done (it runs with interrupts off)
    if (g_irqLine && (c.msr & kMsrEE)) g_irqPending = 1;
}

// --- save states ----------------------------------------------------------------------------
// Runs on the root (no fiber is running): each fiber's place (jump buffer) and the part of its
// stack in use, the guest contexts' records and the exception frames in flight.
void threadsSaveState(state::Writer& w) {
    w.section("THRD");
    w.pod(s_nextId);
    w.pod(s32(s_cur - s_fibers));
    for (const HostFiber& f : s_fibers) {
        w.pod(f.used);
        if (!f.used) continue;
        w.pod(f.jb);
        w.pod(f.bootEntry);
        w.pod(f.ctx);
        w.pod(f.resumeCtx);
        w.pod(f.id);
        const u8* sp = reinterpret_cast<const u8*>(f.jb.sp());
        if (sp < f.lo || sp > f.hi) fatal("fiber %d is not on its stack (sp %p)", f.id, sp);
        w.pod(u64(f.hi - sp));
        w.bytes(sp, size_t(f.hi - sp));
    }
    w.pod(s_frameUsed);
    for (int i = 0; i < kMaxFrames; i++)
        if (s_frameUsed[i]) w.pod(s_framePool[i]);
    w.pod(u64(s_recs.size()));
    for (const auto& [ctx, r] : s_recs) {
        w.pod(ctx);
        w.pod(s32(r.fiber ? r.fiber - s_fibers : -1));
        w.pod(r.kind);
        w.pod(u64(r.jb));
        w.pod(s32(r.frame ? r.frame - s_framePool : -1));
    }
}

void threadsLoadState(state::Reader& r) {
    r.section("THRD");
    r.pod(s_nextId);
    const s32 cur = r.get<s32>();
    for (HostFiber& f : s_fibers) {
        r.pod(f.used);
        if (!f.used) continue;
        allocStack(&f);
        r.pod(f.jb);
        r.pod(f.bootEntry);
        r.pod(f.ctx);
        r.pod(f.resumeCtx);
        r.pod(f.id);
        const u64 n = r.get<u64>();
        if (n > kFiberStackSize) fatal("save state: fiber stack of %llu bytes", (unsigned long long)n);
        r.bytes(f.hi - n, size_t(n));
    }
    r.pod(s_frameUsed);
    for (int i = 0; i < kMaxFrames; i++)
        if (s_frameUsed[i]) r.pod(s_framePool[i]);
    s_recs.clear();
    const u64 n = r.get<u64>();
    for (u64 i = 0; i < n && r.ok; i++) {
        const u32 ctx = r.get<u32>();
        const s32 fiber = r.get<s32>();
        Rec rec;
        rec.fiber = fiber >= 0 && fiber < s32(kMaxFibers) ? &s_fibers[fiber] : nullptr;
        r.pod(rec.kind);
        rec.jb = reinterpret_cast<JmpBuf*>(r.get<u64>());
        const s32 frame = r.get<s32>();
        rec.frame = frame >= 0 && frame < kMaxFrames ? &s_framePool[frame] : nullptr;
        s_recs[ctx] = rec;
    }
    // an earlier session's state (Android): its host addresses moved (state::Reloc)
    if (!state::g_relocs.empty()) {
        const auto ctxPointers = [](Ctx& c) {
            c.fiber = reinterpret_cast<void*>(state::relocate(u64(c.fiber)));
            c.pendingJmp = reinterpret_cast<void*>(state::relocate(u64(c.pendingJmp)));
        };
        for (HostFiber& f : s_fibers) {
            if (!f.used) continue;
            state::relocateWords(&f.jb, sizeof f.jb);
            ctxPointers(f.ctx);
            const u8* sp = reinterpret_cast<const u8*>(f.jb.sp());
            if (sp < f.lo || sp > f.hi) fatal("save state: fiber %d is not on its stack after the move (sp %p)", f.id, sp);
            state::relocateWords(const_cast<u8*>(sp), size_t(f.hi - sp));
        }
        for (int i = 0; i < kMaxFrames; i++) {
            if (!s_frameUsed[i]) continue;
            state::relocateWords(&s_framePool[i].jb, sizeof s_framePool[i].jb);
            ctxPointers(s_framePool[i].snapshot);
        }
        for (auto& [ctx, rec] : s_recs) rec.jb = reinterpret_cast<JmpBuf*>(state::relocate(u64(rec.jb)));
    }
    s_resumeFrame = nullptr;
    if (cur < 0 || cur >= s32(kMaxFibers) || !s_fibers[cur].used) fatal("save state: no current fiber");
    s_cur = &s_fibers[cur];
}

}  // namespace rt
