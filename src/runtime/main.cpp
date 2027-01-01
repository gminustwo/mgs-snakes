// Twin Snakes Decomp: boots the recompiled game.
//
//   mgs_snakes.exe [--disc <GGSEA4.iso>] [--trace] [--import-dolphin[=saves,textures,codes]]
//
// Environment: R2_IO_LOG=1 (every hardware register access), R2_DVD_LOG=1, R2_DSP_LOG=1,
// R2_ARAM_LOG=1, R2_TRACE=1 (record guest function entries; ring dumped on fatal errors).
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <dbghelp.h>
#else
#include <cxxabi.h>
#include <dirent.h>
#ifdef __ANDROID__
// Android: SDL's Java activity loads libmain.so and calls SDL_main (main below, renamed)
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <unwind.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_system.h>
#else
#include <execinfo.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <pthread.h>
#include <cstdint>
static long gettid() {  // (macOS has no gettid: the thread's system-wide id)
    uint64_t id = 0;
    pthread_threadid_np(nullptr, &id);
    return long(id);
}
#endif
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#include <climits>
#include <ctime>
#endif

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_messagebox.h>

#include <algorithm>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <exception>
#include <filesystem>
#include <mutex>
#include <thread>
#include <string>
#include <vector>

#include "coop_net.h"
#include "gfx/gx_bridge.h"
#include "hw/gx_fifo.h"
#include "mods.h"
#include "achievements.h"
#include "cpu_speed.h"
#include "discord.h"
#include "runtime.h"
#include "update.h"
#include "settings.h"
#include "../common/disc_image.h"
#include "hw/ax_dsp.h"
#include "log_writer.h"
#include "sysinfo.h"
#include "hw/musyx_dsp.h"
#include "savestate.h"
#include "save_sync.h"
#include "table.h"
#include "code_patch.h"
#include "file_mods.h"
#include "mod_store.h"
#include "boot.h"

#if !defined(_WIN32)
// This program's file (Linux: /proc/self/exe; macOS: the loader's, inside Twin Snakes Decomp.app;
// Android: libmain.so, the process itself being the system's app_process)
static std::string selfExe() {
#if defined(__ANDROID__)
    Dl_info info{};
    return dladdr(reinterpret_cast<void*>(&selfExe), &info) && info.dli_fname ? info.dli_fname : "";
#elif defined(__APPLE__)
    char buf[PATH_MAX];
    uint32_t size = sizeof buf;
    if (_NSGetExecutablePath(buf, &size) != 0) return {};
    char real[PATH_MAX];
    return realpath(buf, real) ? real : buf;
#else
    char buf[PATH_MAX];
    const ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    return n > 0 ? std::string(buf, size_t(n)) : std::string();
#endif
}
#endif

namespace rt {
void logf(const char* tag, const char* fmt, ...);

// HDR on Vulkan (Linux, the Steam Deck; Windows when Vulkan is used): the port's own Vulkan layer
// (src/vk_hdr_layer, its manifest tsr_hdr_layer.json next to the program) gives Dawn's swap chain
// the HDR color space. The Vulkan loader is pointed at it before Dawn creates its instance, as an
// implicit layer enabled by TSR_HDR_LAYER=1 in this process only (VK_ADD_IMPLICIT_LAYER_PATH: the
// program's folder). Implicit, and found first: it has to sit above gamescope's WSI layer (also
// implicit), which offers the HDR formats - as an explicit layer it sat below and never saw them.
// R2_NO_HDR_LAYER=1 leaves it out.
static void vkHdrLayerSetup() {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    if (getenv("R2_NO_HDR_LAYER") && *getenv("R2_NO_HDR_LAYER") == '1') return;
    namespace fs = std::filesystem;
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const fs::path dir = fs::path(std::wstring(buf, n)).parent_path();
    const char sep = ';';
#else
    const fs::path dir = fs::path(selfExe()).parent_path();
    const char sep = ':';
#endif
    std::error_code ec;
    if (!fs::exists(dir / "tsr_hdr_layer.json", ec)) return;
    const std::u8string u8 = dir.u8string();
    const std::string d(u8.begin(), u8.end());
    const auto append = [&](const char* name, const std::string& value) {
        const char* old = getenv(name);
        const std::string v = old && *old ? std::string(old) + sep + value : value;
#ifdef _WIN32
        _putenv_s(name, v.c_str());
#else
        setenv(name, v.c_str(), 1);
#endif
    };
    append("VK_ADD_IMPLICIT_LAYER_PATH", d);
#ifdef _WIN32
    _putenv_s("TSR_HDR_LAYER", "1");
#else
    setenv("TSR_HDR_LAYER", "1", 1);
#endif
#endif
}

// --- logging ----------------------------------------------------------------------------
static std::mutex s_logMu;
static u64 s_t0Tb = 0;
u64 startTb() { return s_t0Tb; }

void logf(const char* tag, const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::lock_guard lk(s_logMu);
    const double t = double(tbNow() - s_t0Tb) / double(kTbClock);
    fprintf(stderr, "[%9.3f %-6s] %s\n", t, tag, buf);
    fflush(stderr);
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "TwinSnakesRecomp", "[%9.3f %-6s] %s", t, tag, buf);  // (adb logcat)
#endif
}

void fatal(const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n[%9.3f] FATAL: %s\n", double(tbNow() - s_t0Tb) / double(kTbClock), buf);
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_FATAL, "TwinSnakesRecomp", "FATAL: %s", buf);
#endif
    fprintf(stderr, "%s", guestBacktrace().c_str());
    if (g_trace) {
        fprintf(stderr, "recent guest functions (oldest first):\n");
        printTraceRing(stderr, 40);
    }
    fflush(stderr);
    quit(1);
}

// Ends the process at once. ExitProcess runs DLL teardown (Dawn/D3D12, SDL) while other host
// threads may hold locks, which can leave a dead, unclosable window behind.
void quit(int code) {
    fflush(stdout);
    rt::coopnet::close();  // (tells the partner)
    rt::cpuspeed::restore(false);  // (SteamOS: the CPU governor found at start)
    if (code == 0) rt::gfx::msaaCheckCleanExit();  // (issue #14: no freeze at the game's first pictures)
    if (logw::active()) logw::finish(code);  // the last line ("exit <code> after h:mm:ss"), all of it in the file
    fflush(stderr);
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), UINT(code));
#else
    _exit(code);  // (the same reason: no atexit teardown of Dawn / SDL)
#endif
}

#ifndef _WIN32
// Linux: main() keeps its arguments for a restart (the same program image, the same process)
static char** s_argv = nullptr;
#endif

static std::string s_restartProgram;  // an update put a new program in place: restart into it
void setRestartProgram(const std::string& path) { s_restartProgram = path; }

#ifdef __ANDROID__
// Android: static methods of the activity (android/java/io/github/gminustwo/mgssnakes/TwinSnakesRecompActivity.java), called on
// this thread (SDL attaches it to the Java VM).
namespace android {
struct Call {
    JNIEnv* env = nullptr;
    jclass cls = nullptr;
    jmethodID m = nullptr;
    Call(const char* name, const char* sig) {
        env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
        jobject act = static_cast<jobject>(SDL_GetAndroidActivity());
        if (!env || !act) return;
        cls = env->GetObjectClass(act);
        env->DeleteLocalRef(act);
        if (cls) m = env->GetStaticMethodID(cls, name, sig);
        if (!m) {
            env->ExceptionClear();
            logf("main", "Android: the activity has no method %s %s", name, sig);
        }
    }
    ~Call() {
        if (env && env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (env && cls) env->DeleteLocalRef(cls);
    }
    std::string str(jstring s) {
        if (!s) return {};
        const char* c = env->GetStringUTFChars(s, nullptr);
        std::string r = c ? c : "";
        if (c) env->ReleaseStringUTFChars(s, c);
        env->DeleteLocalRef(s);
        return r;
    }
};
// (each on the thread's own stack: the menu calls them in play, on a guest thread's fiber)
std::string callString(const char* name) {
    std::string r;
    onThreadStack([&] {
        Call c(name, "()Ljava/lang/String;");
        if (c.m) r = c.str(static_cast<jstring>(c.env->CallStaticObjectMethod(c.cls, c.m)));
    });
    return r;
}
int callIntWithString(const char* name, const std::string& arg) {
    int r = -1;
    onThreadStack([&] {
        Call c(name, "(Ljava/lang/String;)I");
        if (!c.m) return;
        jstring a = c.env->NewStringUTF(arg.c_str());
        const int v = c.env->CallStaticIntMethod(c.cls, c.m, a);
        c.env->DeleteLocalRef(a);
        r = c.env->ExceptionCheck() ? -1 : v;
    });
    return r;
}
void callVoidWithString(const char* name, const std::string& arg) {
    onThreadStack([&] {
        Call c(name, "(Ljava/lang/String;)V");
        if (!c.m) return;
        jstring a = c.env->NewStringUTF(arg.c_str());
        c.env->CallStaticVoidMethod(c.cls, c.m, a);
        c.env->DeleteLocalRef(a);
    });
}
bool callVoid(const char* name) {
    bool ok = false;
    onThreadStack([&] {
        Call c(name, "()V");
        if (!c.m) return;
        c.env->CallStaticVoidMethod(c.cls, c.m);
        ok = !c.env->ExceptionCheck();
    });
    return ok;
}

std::string pickDocument() { return callString("pickDisc"); }
std::string openDocument(const std::string& uri) {
    const int fd = uri.empty() ? -1 : callIntWithString("openUriFd", uri);
    return fd >= 0 ? "fd:" + std::to_string(fd) : std::string();
}
// The activity's onPause (TwinSnakesRecompActivity.java), on Android's UI thread, before SDL hears of
// it: a suspend state while the game still runs (savestate.cpp; at most 1.5 s)
extern "C" JNIEXPORT jboolean JNICALL Java_io_github_gminustwo_mgssnakes_TwinSnakesRecompActivity_nativeSuspend(JNIEnv*, jclass) {
    return rt::state::suspendAndWait(1500) ? JNI_TRUE : JNI_FALSE;
}
// The menu's Saves rows: the memory card and the save states to one .zip in a place the player picks
// (Drive, Downloads, a USB stick), or back from one. Java does the picking and the zip; an import is
// staged (files/import) and the game restarts: the next start moves it in before the card opens
// (applyImportedSaves), so the game running now cannot write over it.
void exportSaves() {
    rt::cardFlushNow();
    rt::state::finishWrites();
    callVoidWithString("exportSaves", rt::mods::userDir());
}
void importSaves() {
    rt::cardFlushNow();
    rt::state::finishWrites();
    callVoidWithString("importSaves", rt::mods::userDir());
}
// The share sheet with these logs (up to date: what was written so far is in the file first)
void shareLogs(const std::vector<std::string>& paths) {
    rt::logw::sync();
    std::string list;
    for (const auto& p : paths)
        if (!p.empty()) list += (list.empty() ? "" : "\n") + p;
    if (!list.empty()) callVoidWithString("shareLogs", list);
}
// The same logs into a .zip where the player picks (Android's "save as" page)
void saveLogs(const std::vector<std::string>& paths) {
    rt::logw::sync();
    std::string list;
    for (const auto& p : paths)
        if (!p.empty()) list += (list.empty() ? "" : "\n") + p;
    if (!list.empty()) callVoidWithString("saveLogs", list);
}
void rememberDisc(int number, const std::string& uri) {
    callVoidWithString(number == 1 ? "saveDisc2Uri" : "saveDiscUri", uri);
    logf("disc", "disc %d remembered: %s", number + 1, uri.c_str());
}
}  // namespace android
#endif

void quitToDesktop() {
    state::finishWrites();  // a save state still being written
    cardFlushNow();         // (written once a retrace: the last one's writes may be pending)
    rt::savesync::finish();  // and up to the save server, if one is set up (a few seconds at most)
    quit(0);
}

// After a save import: the game read its save at boot, so a new instance (same program, same
// arguments, same working folder) takes over and this one quits.
void restartGame(bool toLauncher) {
    // the new instance: straight into the game (a reset, a save import) or to the launcher
#ifdef _WIN32
    _putenv(toLauncher ? "R2_LAUNCHER=1" : "R2_LAUNCHER=0");
#else
    setenv("R2_LAUNCHER", toLauncher ? "1" : "0", 1);
#endif
#if defined(__ANDROID__)
    // Android: a small activity in a process of its own ends this one and starts the game
    // again (RestartActivity.java); this thread waits for the end.
    logf("main", "restarting");
    fflush(stderr);
    if (!android::callVoid("restartApp")) {
        logf("main", "restart failed");
        return;
    }
    std::this_thread::sleep_for(std::chrono::seconds(10));
    quit(0);
#elif !defined(_WIN32)
    // Linux: the process replaces itself (same PID: Steam, gamescope and an AppImage's mount
    // stay with it). Its other threads and windows go with the old image.
    logf("main", "restarting");
    fflush(stderr);
    // The new image would inherit every descriptor not marked close-on-exec: the window
    // system's socket (the old window would stay until the new process ends), the GPU's and
    // input devices. Those close; pipes stay (an AppImage's runtime keeps its mount alive
    // through one), and so do files (the log).
    if (DIR* d = opendir("/proc/self/fd")) {
        std::vector<int> close;
        while (dirent* e = readdir(d)) {
            const int fd = atoi(e->d_name);
            if (fd <= 2 || fd == dirfd(d)) continue;
            char target[256];
            const ssize_t n = readlinkat(dirfd(d), e->d_name, target, sizeof target - 1);
            if (n <= 0) continue;
            target[n] = 0;
            if (!strncmp(target, "socket:", 7) || !strncmp(target, "/dev/", 5)) close.push_back(fd);
        }
        closedir(d);
        for (int fd : close) ::close(fd);
    }
    rt::cpuspeed::restore(true);  // (the new image gives the CPU governor back when it quits)
    if (s_argv && !s_restartProgram.empty()) {  // (an updated AppImage: the new file, not this mount)
        std::vector<char*> args;
        args.push_back(const_cast<char*>(s_restartProgram.c_str()));
        for (char** a = s_argv + 1; *a; a++) args.push_back(*a);
        args.push_back(nullptr);
        execv(s_restartProgram.c_str(), args.data());
    }
    if (s_argv) execv(selfExe().c_str(), s_argv);
    logf("main", "restart failed (errno %d)", errno);
    return;
#else
    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return;
    if (!s_restartProgram.empty())  // (an update: the new mgs_snakes.exe; this one is now mgs_snakes.exe.old)
        MultiByteToWideChar(CP_UTF8, 0, s_restartProgram.c_str(), -1, exe, MAX_PATH);
    std::wstring cmd = GetCommandLineW();
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        logf("main", "restart failed (error %lu)", GetLastError());
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    logf("main", "restarting");
    quit(0);
#endif
}

// The menu's reset, like the console's reset button: the game starts over from the boot screen
// in a new instance (as after a save import); the memory card's last writes and a save state
// still being written reach their files first.
void resetGame(bool toLauncher) {
    state::finishWrites();
    cardFlushNow();
    restartGame(toLauncher);
}

#ifndef _WIN32
#ifdef __ANDROID__
// Android: the host call stack through the unwinder, names from the libraries' dynamic symbol
// tables (dladdr), demangled; offsets into each library for addr2line / ndk-stack.
void printHostStack(FILE* f, int skip) {
    struct Walk {
        void** cur;
        void** end;
    };
    void* frames[48];
    Walk w{frames, frames + 48};
    _Unwind_Backtrace(
        [](_Unwind_Context* ctx, void* arg) -> _Unwind_Reason_Code {
            auto* s = static_cast<Walk*>(arg);
            const uintptr_t pc = _Unwind_GetIP(ctx);
            if (pc) {
                if (s->cur == s->end) return _URC_END_OF_STACK;
                *s->cur++ = reinterpret_cast<void*>(pc);
            }
            return _URC_NO_REASON;
        },
        &w);
    const int n = int(w.cur - frames);
    fprintf(f, "host call stack (thread %ld):\n", long(gettid()));
    for (int i = skip + 1; i < n; i++) {
        Dl_info di{};
        const uintptr_t pc = uintptr_t(frames[i]);
        if (!dladdr(frames[i], &di) || !di.dli_fname) {
            fprintf(f, "  %p\n", frames[i]);
            continue;
        }
        std::string name = di.dli_sname ? di.dli_sname : "?";
        int status = 0;
        if (char* dm = di.dli_sname ? abi::__cxa_demangle(di.dli_sname, nullptr, nullptr, &status) : nullptr) {
            if (status == 0) name = dm;
            free(dm);
        }
        const char* lib = strrchr(di.dli_fname, '/');
        fprintf(f, "  %s+0x%lx (%s+0x%lx)\n", name.c_str(), (unsigned long)(pc - uintptr_t(di.dli_saddr)),
                lib ? lib + 1 : di.dli_fname, (unsigned long)(pc - uintptr_t(di.dli_fbase)));
        __android_log_print(ANDROID_LOG_ERROR, "TwinSnakesRecomp", "  %s+0x%lx (%s+0x%lx)", name.c_str(),
                            (unsigned long)(pc - uintptr_t(di.dli_saddr)), lib ? lib + 1 : di.dli_fname,
                            (unsigned long)(pc - uintptr_t(di.dli_fbase)));
    }
}
#else
// Linux: the host call stack through the C library's backtrace (names from the exe's dynamic
// symbol table: linked with -rdynamic), demangled. macOS: the same, from the image's symbols.
void printHostStack(FILE* f, int skip) {
    void* frames[48];
    const int n = backtrace(frames, 48);
    char** names = backtrace_symbols(frames, n);
    fprintf(f, "host call stack (thread %ld):\n", long(gettid()));
    for (int i = skip + 1; i < n; i++) {
        std::string line = names ? names[i] : "?";
#ifdef __APPLE__
        // "3   Twin Snakes Decomp   0x0000000100c0f5e4 _ZN2rt3fooEv + 52": the name between the address and " + "
        const size_t addr = line.find(" 0x"), open = addr == std::string::npos ? addr : line.find(' ', addr + 1),
                     plus = line.rfind(" + ");
#else
        // "exe(_ZN2rt3fooEv+0x12) [0x...]": demangle the name between '(' and '+'
        const size_t open = line.find('('), plus = line.find('+', open);
#endif
        if (open != std::string::npos && plus != std::string::npos && plus > open + 1) {
            int status = 0;
            char* dm = abi::__cxa_demangle(line.substr(open + 1, plus - open - 1).c_str(), nullptr, nullptr, &status);
            if (dm && status == 0) line = line.substr(0, open + 1) + dm + line.substr(plus);
            free(dm);
        }
        fprintf(f, "  %s\n", line.c_str());
    }
    free(names);
}
#endif

// A crash outside guest memory (memory.cpp's SIGSEGV handler passes those on), SIGILL, SIGFPE.
void hostCrash(int sig, void* info, void* uc) {
    (void)uc;
    static volatile sig_atomic_t reporting = 0;  // (a crash in here: end, not again)
    if (reporting) _exit(3);
    reporting = 1;
    const siginfo_t* si = static_cast<const siginfo_t*>(info);
    fprintf(stderr, "\nFATAL: host signal %d (%s) at address %p\n", sig, strsignal(sig), si ? si->si_addr : nullptr);
    printHostStack(stderr, 0);
    if (g_trace) printTraceRing(stderr, 40);
    quit(3);
}
#else
// An address as module + offset ("mgs_snakes.exe+0x1a2b3c"): what a crash log can be read with when
// the PDB is not next to the program (the release downloads leave it out; each release's is kept)
static std::string moduleOffset(const void* a) {
    HMODULE mod = nullptr;
    char text[MAX_PATH + 32];
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(a), &mod) &&
        mod) {
        char path[MAX_PATH] = "?";
        GetModuleFileNameA(mod, path, MAX_PATH);
        const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
        snprintf(text, sizeof text, "%s+0x%llx", name,
                 (unsigned long long)(reinterpret_cast<uintptr_t>(a) - reinterpret_cast<uintptr_t>(mod)));
    } else {
        snprintf(text, sizeof text, "%p", a);
    }
    return text;
}

// Return addresses, symbolized from the PDB if it is there, else as module + offset (fatal errors only).
static void printFrames(FILE* f, void* const* frames, int n) {
    const HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);  // fails harmlessly if the profiler already did it
    for (int i = 0; i < n; i++) {
        alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256];
        auto* si = reinterpret_cast<SYMBOL_INFO*>(buf);
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = 255;
        DWORD64 disp = 0;
        const DWORD64 a = DWORD64(frames[i]);
        if (SymFromAddr(proc, a, &disp, si)) {
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof line;
            DWORD ldisp = 0;
            if (SymGetLineFromAddr64(proc, a, &ldisp, &line))
                fprintf(f, "  %s+0x%llx (%s:%lu) [%s]\n", si->Name, (unsigned long long)disp, line.FileName, line.LineNumber,
                        moduleOffset(frames[i]).c_str());
            else
                fprintf(f, "  %s+0x%llx [%s]\n", si->Name, (unsigned long long)disp, moduleOffset(frames[i]).c_str());
        } else {
            fprintf(f, "  %s\n", moduleOffset(frames[i]).c_str());
        }
    }
}

// The host call stack.
void printHostStack(FILE* f, int skip) {
    void* frames[48];
    const int n = CaptureStackBackTrace(DWORD(skip + 1), 48, frames, nullptr);
    fprintf(f, "host call stack (thread %lu):\n", GetCurrentThreadId());
    printFrames(f, frames, n);
}

// The place of an exception and its callers, from the registers it left. A frame that does not look like one ends the walk.
static int crashStack(const CONTEXT& at, void** frames, int most) {
    CONTEXT c = at;
    int n = 0;
    __try {
        while (n < most && c.Rip) {
            frames[n++] = reinterpret_cast<void*>(c.Rip);
            DWORD64 image = 0;
            if (PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &image, nullptr)) {
                void* data = nullptr;
                DWORD64 establisher = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, c.Rip, fn, &c, &data, &establisher, nullptr);
            } else {  // a leaf: the return address is on top of the stack
                c.Rip = *reinterpret_cast<const DWORD64*>(c.Rsp);
                c.Rsp += 8;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}

static LONG WINAPI onHostCrash(EXCEPTION_POINTERS* ep) {
    static volatile LONG reporting = 0;  // (another thread's crash while this one is written: only the first)
    if (InterlockedExchange(&reporting, 1)) Sleep(INFINITE);
    const EXCEPTION_RECORD& r = *ep->ExceptionRecord;
    fprintf(stderr, "\nFATAL: host exception %08lX at %p (%s)\n", r.ExceptionCode, r.ExceptionAddress,
            moduleOffset(r.ExceptionAddress).c_str());
    if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2)
        fprintf(stderr, "%s address %016llX\n",
                r.ExceptionInformation[0] == 1 ? "writing" : r.ExceptionInformation[0] == 8 ? "running" : "reading",
                (unsigned long long)r.ExceptionInformation[1]);
    PWSTR name = nullptr;
    const bool named = SUCCEEDED(GetThreadDescription(GetCurrentThread(), &name)) && name && *name;
    fprintf(stderr, "thread %lu%s%ls\n", GetCurrentThreadId(), named ? ": " : "", named ? name : L"");
#ifdef _M_X64
    const CONTEXT& c = *ep->ContextRecord;
    fprintf(stderr,
            "  rax=%016llX rbx=%016llX rcx=%016llX rdx=%016llX\n  rsi=%016llX rdi=%016llX rbp=%016llX rsp=%016llX\n"
            "  r8 =%016llX r9 =%016llX r10=%016llX r11=%016llX\n  r12=%016llX r13=%016llX r14=%016llX r15=%016llX\n",
            c.Rax, c.Rbx, c.Rcx, c.Rdx, c.Rsi, c.Rdi, c.Rbp, c.Rsp, c.R8, c.R9, c.R10, c.R11, c.R12, c.R13, c.R14, c.R15);
    void* frames[48];
    const int n = crashStack(c, frames, 48);
    fprintf(stderr, "host call stack:\n");
    printFrames(stderr, frames, n);
#endif
    if (g_trace) printTraceRing(stderr, 40);
    quit(3);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

// abort() (Aurora's and the C++ library's last resort, std::terminate) ends the process through
// __fastfail, past the unhandled-exception filter: say where it came from first.
static void onAbort(int) {
    fprintf(stderr, "\n[%9.3f] FATAL: abort() called\n", double(tbNow() - s_t0Tb) / double(kTbClock));
    printHostStack(stderr, 1);
    fprintf(stderr, "%s", guestBacktrace().c_str());
    if (g_trace) {
        fprintf(stderr, "recent guest functions (oldest first):\n");
        printTraceRing(stderr, 40);
    }
    quit(4);
}


}  // namespace rt

// Every play session writes a log of its own: user\logs\mgs_snakes_<date>_<time>.log next to
// the program (an install without a user folder: the user data folder's logs), the newest 10
// kept, so a later start never overwrites the one with the problem. It is written whether the
// game was started from Steam, a desktop shortcut, a terminal or RecompLauncher: whatever stderr
// there was gets the same lines (log_writer.cpp, which also stamps, cleans and caps them).
// Automated test runs (R2_BACKGROUND / R2_HEADLESS / R2_INPUT) log only to their captured
// stderr, unless R2_LOG_DIR names a folder: they run from the build folder the player may also
// play from, and must not rotate the player's logs away.
static std::string s_sessionLog;
static std::string s_prevLog;  // the session before's log (empty: none)
static std::string s_launchAction;  // Android: the home screen shortcut that started this run ("", resume, state)
namespace rt {
std::string launchAction() { return s_launchAction; }
}  // namespace rt
#ifdef __ANDROID__
// Saves imported in the menu (Saves > IMPORT, TwinSnakesRecompActivity.importSaves): staged in
// files/import/{saves,states}, moved in here before the card opens. What they replace goes to
// files/backup/<date>/ first: an import never loses the saves that were there.
static void applyImportedSaves() {
    namespace fs = std::filesystem;
    const std::string u = rt::mods::userDir();
    if (u.empty()) return;
    std::error_code ec;
    const fs::path import = fs::path(u) / "import";
    if (!fs::is_directory(import, ec) || !fs::exists(import / "ready", ec)) {
        if (fs::exists(import, ec)) fs::remove_all(import, ec);  // (an import that did not finish)
        return;
    }
    const time_t t = time(nullptr);
    tm lt{};
    localtime_r(&t, &lt);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &lt);
    const fs::path backup = fs::path(u) / "backup" / stamp;
    int moved = 0, kept = 0;
    // The suspend state goes too, also when the import has none of its own: it is the game from before
    // the import (leaving for the file picker and the restart each made one), and "Where you left off"
    // would go on with that game over the restored card.
    {
        const std::string suspend = "_slot" + std::to_string(rt::state::kSuspendSlot) + ".r2s";
        std::vector<fs::path> old;
        for (const auto& e : fs::directory_iterator(fs::path(u) / "states", ec))
            if (e.path().filename().string().ends_with(suspend)) old.push_back(e.path());
        for (const fs::path& p : old) {
            fs::create_directories(backup / "states", ec);
            fs::rename(p, backup / "states" / p.filename(), ec);
            if (!ec) kept++;
        }
    }
    for (const char* sub : {"saves", "states"}) {
        const fs::path from = import / sub;
        if (!fs::is_directory(from, ec)) continue;
        fs::create_directories(fs::path(u) / sub, ec);
        for (const auto& e : fs::directory_iterator(from, ec)) {
            if (!e.is_regular_file(ec)) continue;
            const fs::path to = fs::path(u) / sub / e.path().filename();
            if (fs::exists(to, ec)) {
                fs::create_directories(backup / sub, ec);
                fs::rename(to, backup / sub / e.path().filename(), ec);
                if (!ec) kept++;
            }
            fs::rename(e.path(), to, ec);
            if (!ec) moved++;
        }
    }
    fs::remove_all(import, ec);
    rt::logf("saves", "imported %d file(s)%s%s", moved, kept ? "; the ones they replaced are in " : "",
         kept ? backup.string().c_str() : "");
}
#endif
namespace rt {
std::string sessionLogPath() { return s_sessionLog; }
std::string previousLogPath() { return s_prevLog; }
// The session before ended in a crash: its log has a FATAL line (a process the system ended has
// none, and no exit line either). Read once, from the log's last 256 KB.
bool previousSessionCrashed() {
    static int crashed = -1;
    if (crashed < 0) {
        crashed = 0;
        if (FILE* f = s_prevLog.empty() ? nullptr : fopen(s_prevLog.c_str(), "rb")) {
            fseek(f, 0, SEEK_END);
            const long size = ftell(f);
            fseek(f, size > (256 << 10) ? size - (256 << 10) : 0, SEEK_SET);
            std::string tail(size_t(std::min(size, 256l << 10)), '\0');
            tail.resize(fread(tail.data(), 1, tail.size(), f));
            fclose(f);
            crashed = tail.find("FATAL") != std::string::npos;
        }
    }
    return crashed != 0;
}
}  // namespace rt

static bool automatedRun() { return getenv("R2_BACKGROUND") || getenv("R2_HEADLESS") || getenv("R2_INPUT"); }

#ifndef _WIN32
static void setupLogOutput(int, char**) {
    if (getenv("R2_LOG_STDERR")) return;
    std::string dir;
    if (const char* d = getenv("R2_LOG_DIR"); d && *d) {
        dir = d;
        mkdir(dir.c_str(), 0755);
    } else if (automatedRun()) {
        return;
    } else if (const std::string u = rt::mods::userDir(); !u.empty()) {
        dir = u + "logs";
        mkdir(dir.c_str(), 0755);
        struct stat st{};
        if (stat(dir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) dir.clear();
    }
    if (dir.empty()) {
        s_sessionLog = "mgs_snakes.log";
    } else {
        std::vector<std::string> old;
        if (DIR* d = opendir(dir.c_str())) {
            while (dirent* e = readdir(d))
                if (!strncmp(e->d_name, "mgs_snakes_", 11) && strstr(e->d_name, ".log")) old.push_back(e->d_name);
            closedir(d);
        }
        std::sort(old.begin(), old.end());
        if (!old.empty()) s_prevLog = dir + "/" + old.back();
        for (size_t i = 0; i + 9 < old.size(); i++) unlink((dir + "/" + old[i]).c_str());
        const time_t t = time(nullptr);
        tm lt{};
        localtime_r(&t, &lt);
        char name[64];
        snprintf(name, sizeof name, "/mgs_snakes_%04d-%02d-%02d_%02d-%02d-%02d.log", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                 lt.tm_hour, lt.tm_min, lt.tm_sec);
        s_sessionLog = dir + name;
    }
    rt::logw::start(s_sessionLog);
}

static void logSessionHeader(int argc, char** argv) {
    using rt::logf;
    const std::string exePath = selfExe();
    const char* exe = exePath.c_str();
    std::string built = "?";
    struct stat st{};
    if (stat(exe, &st) == 0) {
        tm lt{};
        localtime_r(&st.st_mtime, &lt);
        char b[64];
        strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &lt);
        built = b;
    }
    const time_t t = time(nullptr);
    tm lt{};
    localtime_r(&t, &lt);
    char now[64];
    strftime(now, sizeof now, "%Y-%m-%d %H:%M:%S", &lt);
    std::string args;
    for (int i = 1; i < argc; i++) args += std::string(" ") + argv[i];
    char cwd[PATH_MAX] = "";
    if (!getcwd(cwd, sizeof cwd)) cwd[0] = 0;
    logf("session", "Twin Snakes Decomp %s started %s; exe %s (file written %s)%s", rt::update::version(), now, exe, built.c_str(), args.c_str());
    logf("session", "working directory %s%s%s%s%s", cwd, s_sessionLog.empty() ? "" : "; log ", s_sessionLog.c_str(),
         getenv("APPIMAGE") ? "; AppImage " : "", getenv("APPIMAGE") ? getenv("APPIMAGE") : "");
    if (rt::previousSessionCrashed()) logf("session", "the session before ended in a crash: %s", s_prevLog.c_str());
}
#else
static void setupLogOutput(int argc, char** argv) {
    bool console = false;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--console")) console = true;
    if (console && (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole())) {
        // (the console takes the plain lines, the session log the stamped ones)
        freopen("CONOUT$", "w", stderr);
        SetStdHandle(STD_ERROR_HANDLE, HANDLE(_get_osfhandle(_fileno(stderr))));
    }
    if (getenv("R2_LOG_STDERR")) return;
    std::string dir;
    if (const char* d = getenv("R2_LOG_DIR"); d && *d) {
        dir = d;
        CreateDirectoryA(dir.c_str(), nullptr);
    } else if (automatedRun()) {
        return;
    } else if (const std::string u = rt::mods::userDir(); !u.empty()) {  // (the portable folder or %APPDATA%\Twin Snakes Recomp)
        dir = u + "logs";
        CreateDirectoryA(dir.c_str(), nullptr);
        if (GetFileAttributesA(dir.c_str()) == INVALID_FILE_ATTRIBUTES) dir.clear();
    }
    if (dir.empty()) {
        s_sessionLog = "mgs_snakes.log";
    } else {
        // keep the newest 9 old ones, 10 with this one (names sort by time)
        std::vector<std::string> old;
        WIN32_FIND_DATAA fd;
        if (HANDLE f = FindFirstFileA((dir + "\\mgs_snakes_*.log").c_str(), &fd); f != INVALID_HANDLE_VALUE) {
            do old.push_back(fd.cFileName);
            while (FindNextFileA(f, &fd));
            FindClose(f);
        }
        std::sort(old.begin(), old.end());
        for (size_t i = 0; i + 9 < old.size(); i++) DeleteFileA((dir + "\\" + old[i]).c_str());
        SYSTEMTIME st;
        GetLocalTime(&st);
        char name[64];
        snprintf(name, sizeof name, "\\mgs_snakes_%04u-%02u-%02u_%02u-%02u-%02u.log", st.wYear, st.wMonth, st.wDay, st.wHour,
                 st.wMinute, st.wSecond);
        s_sessionLog = dir + name;
    }
    rt::logw::start(s_sessionLog);
}

// The session log's first lines: which build this is and how it was started (the settings
// follow from settings::load).
static void logSessionHeader(int argc, char** argv) {
    using rt::logf;
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(nullptr, exe, sizeof exe);
    std::string built = "?";
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(exe, GetFileExInfoStandard, &fa)) {
        FILETIME local;
        SYSTEMTIME st;
        FileTimeToLocalFileTime(&fa.ftLastWriteTime, &local);
        FileTimeToSystemTime(&local, &st);
        char b[64];
        snprintf(b, sizeof b, "%04u-%02u-%02u %02u:%02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        built = b;
    }
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::string args;
    for (int i = 1; i < argc; i++) args += std::string(" ") + argv[i];
    char cwd[MAX_PATH] = "";
    GetCurrentDirectoryA(sizeof cwd, cwd);
    logf("session", "Twin Snakes Decomp %s started %04u-%02u-%02u %02u:%02u:%02u; exe %s (file written %s)%s", rt::update::version(), now.wYear,
         now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, exe, built.c_str(), args.c_str());
    logf("session", "working directory %s%s%s", cwd, s_sessionLog.empty() ? "" : "; log ", s_sessionLog.c_str());
}
#endif

// The disc image when none was given (--disc): the usual names in the working folder and
// orig/, then every .iso / .gcm / .rvz / .wia / .gcz in the folders a player keeps it in - this
// program's, the AppImage's, the user data folder (%APPDATA%\Twin Snakes Recomp, ~/.local/share/Twin Snakes Recomp),
// and on Linux EmuDeck's (~/Emulation/roms/gc) - a release built into this program (region.cpp;
// gameId: that one) whose disc number is `number` (0 = disc 1).
std::string rt::findDisc(int number, const std::string& gameId) {
    namespace fs = std::filesystem;
    if (number == 0)
        for (const char* p : {"orig/GGSEA4.iso", "orig/GGSEA4.rvz", "GGSEA4.rvz", "GGSEA4.iso"})
            if (FILE* f = fopen(p, "rb")) {
                fclose(f);
                return p;
            }
    std::vector<fs::path> dirs = {fs::current_path()};
    if (const char* base = SDL_GetBasePath()) dirs.push_back(fs::path(std::u8string(base, base + strlen(base))));
    if (const char* ai = getenv("APPIMAGE")) dirs.push_back(fs::path(ai).parent_path());
#ifdef __APPLE__
    // macOS: the folder holding Twin Snakes Decomp.app (the base path is its Contents/Resources/)
    if (const char* base = SDL_GetBasePath()) dirs.push_back(fs::path(base).parent_path().parent_path().parent_path().parent_path());
#endif
    // the user folder (the portable one; Android/data/<package>/files, reachable over USB)
    if (const std::string u = rt::mods::userDir(); !u.empty()) dirs.push_back(fs::path(std::u8string(u.begin(), u.end())));
#if !defined(_WIN32) && !defined(__ANDROID__)
    if (const char* home = getenv("HOME")) {
        dirs.push_back(fs::path(home) / "Emulation/roms/gc");
        dirs.push_back(fs::path(home) / "Emulation/roms/gamecube");
        dirs.push_back(fs::path(home) / "Games");
    }
#endif
    for (const fs::path& d : dirs) {
        std::error_code ec;
        for (fs::directory_iterator it(d, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            std::string ext = it->path().extension().string();
            for (auto& c : ext) c = char(tolower(static_cast<unsigned char>(c)));
            if (ext != ".iso" && ext != ".gcm" && ext != ".rvz" && ext != ".wia" && ext != ".gcz") continue;
            const std::u8string u8 = it->path().u8string();
            const std::string path(u8.begin(), u8.end());
            std::string err;
            auto img = disc::open(path, err);
            char id[8] = {};
            if (img && img->read(0, id, 8) && rt::findRegion(std::string(id, 6)) && id[6] == number && id[7] == 0 &&
                (gameId.empty() || gameId == std::string(id, 6)))
                return path;
        }
    }
    return {};
}

#ifdef __ANDROID__
// Android: the disc image picked in the system's document picker (any folder, a USB stick, a
// cloud drive) - the one picked before (its permission kept), else the picker. The image is
// read through the descriptor the picker's document gave ("fd:<n>", kept open).
static std::string androidDisc() {
    using rt::logf;
    std::string uri = rt::android::callString("savedDiscUri");
    bool asked = false;
    for (;;) {
        if (!uri.empty()) {
            const int fd = rt::android::callIntWithString("openUriFd", uri);
            if (fd >= 0) {
                const std::string path = "fd:" + std::to_string(fd);
                std::string err;
                auto img = disc::open(path, err);
                char id[8] = {};
                if (img && img->read(0, id, 8) && rt::findRegion(std::string(id, 6)) && id[7] == 0) {
                    rt::android::callVoidWithString("saveDiscUri", uri);
                    logf("disc", "the picked disc %s", uri.c_str());
                    return path;
                }
                close(fd);
                logf("disc", "%s is not Twin Snakes (%s; revision 0)%s%s", uri.c_str(), rt::regionList().c_str(), err.empty() ? "" : ": ",
                     err.c_str());
                if (asked)
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Twin Snakes Decomp",
                                             ("That file is not Metal Gear Solid: The Twin Snakes (" + rt::regionList() +
                                              ", revision 0). Choose your disc image (.iso, .gcm, .rvz, .wia or .gcz).")
                                                 .c_str(),
                                             nullptr);
            } else {
                logf("disc", "cannot open %s (moved or deleted?)", uri.c_str());
            }
        }
        if (!asked)
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Twin Snakes Decomp",
                                     ("Twin Snakes Decomp needs your own disc image of Metal Gear Solid: The Twin Snakes (" +
                                      rt::regionList() +
                                      ") as .iso, .gcm, .rvz, .wia or .gcz.\n\nChoose it on the next screen; Twin Snakes Decomp remembers it.")
                                         .c_str(),
                                     nullptr);
        asked = true;
        uri = rt::android::callString("pickDisc");
        if (uri.empty()) return {};  // canceled
    }
}
#endif

// RecompLauncher's setup step (recomplauncher.json "prepare", --prepare --disc1=<path> [--disc2=<path>]):
// checks the discs the player picked, remembers them (settings disc_path / disc2_path, for a start
// without the launcher too) and writes settings.ini, with this device's first-start defaults (a Steam
// Deck's) if it is new, before the launcher edits it. No window, no session log. stdout: "progress
// <0..1> <text>" and, for a disc that cannot be used, "wrong-input <disc1|disc2> <reason>". Exit 0
// ready, 1 a disc cannot be used or the settings cannot be written, 2 no disc given.
static int prepareForLauncher(std::string d1, std::string d2) {
    using namespace rt;
    const auto progress = [](double f, const char* text) {
        printf("progress %.2f %s\n", f, text);
        fflush(stdout);
    };
    const auto wrong = [](const char* id, const std::string& why) {
        printf("wrong-input %s %s\n", id, why.c_str());
        fflush(stdout);
        logf("setup", "%s: %s", id, why.c_str());
    };
    if (d1.empty() && d2.empty()) {
        fprintf(stderr, "--prepare needs your disc images: --disc1=<disc 1 image> [--disc2=<disc 2 image>]\n");
        return 2;
    }
    progress(0.1, "Checking your discs");
    const std::string pickedAsFirst = d1;
    sortGivenDiscs(d1, d2);
    if (d1.empty()) {  // (disc 2 alone: disc 1 next to it)
        d1 = discFindPartner(d2, 0);
        if (d1.empty()) {
            wrong("disc1", pickedAsFirst.empty() ? "Choose your disc 1 image." : "This is disc 2. Choose disc 1 here (disc 2 goes under Disc 2).");
            return 1;
        }
        logf("setup", "disc 1 found next to disc 2: %s", d1.c_str());
    }
    std::string what;
    if (const std::string problem = discProblem(d1, &what); !problem.empty()) {
        wrong("disc1", problem);
        return 1;
    }
    logf("setup", "disc 1: %s, %s", d1.c_str(), what.c_str());
    std::string id1;  // (disc 2 has to be of the same release)
    imageDiscNumber(d1, &id1);
    if (!d2.empty()) {
        if (const std::string problem = secondProblem(d2, id1); !problem.empty()) {
            wrong("disc2", problem);
            return 1;
        }
        logf("setup", "disc 2: %s", d2.c_str());
    } else if (const std::string next = discFindPartner(d1, 1); !next.empty()) {
        logf("setup", "disc 2 not chosen; found next to disc 1: %s", next.c_str());
    } else {
        logf("setup", "disc 2 not chosen: the game asks for it near the middle of the story (choose it in RecompLauncher)");
    }
    progress(0.6, "Saving your settings");
    settings::load();  // (none yet: this device's first-start defaults)
    settings::Settings& s = settings::get();
    s.discPath = d1;
    if (!d2.empty()) {
        s.disc2Path = d2;
    } else if (!s.disc2Path.empty() && !secondProblem(s.disc2Path, id1).empty()) {
        logf("setup", "the disc 2 chosen before (%s) does not go with this disc 1: forgotten", s.disc2Path.c_str());
        s.disc2Path.clear();  // (the one next to disc 1, or in the usual folders, is found at start)
    }
    if (!settings::save()) {
        printf("Cannot write the settings file in %s\n", mods::userDir().c_str());
        fflush(stdout);
        return 1;
    }
    progress(0.95, "Ready");
    return 0;
}

static bool hasArg(int argc, char** argv, const char* name) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], name)) return true;
    return false;
}

int main(int argc, char** argv) {
    using namespace rt;
    selectRegion(nullptr);  // (the first release built in until the disc decides: region.cpp)
#ifndef _WIN32
    s_argv = argv;
#endif
#ifdef __ANDROID__
    // relative paths (saves/, R2_* dumps) land in the app's shared storage folder
    if (const std::string u = mods::userDir(); !u.empty()) chdir(u.c_str());
    // the back button / gesture opens the menu (as F1) instead of closing the app
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    // The command line: --disc <path> (or --disc1, --disc=, --disc1=: disc 1 for this start),
    // --disc2 <path> (disc 2), --play (straight into the game: RecompLauncher's Play,
    // gx_bridge launcherWanted), --prepare (RecompLauncher's setup step, above), --data <folder>
    // (everything of the player's there: mods::userDir; RecompLauncher passes RECOMPLAUNCHER_DATA),
    // --trace.
    const bool prepare = hasArg(argc, argv, "--prepare");
    std::string disc;
    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        if (!strcmp(a, "--data") && i + 1 < argc) mods::setDataDir(argv[++i]);
        else if (!strncmp(a, "--data=", 7)) mods::setDataDir(a + 7);
        else if ((!strcmp(a, "--disc") || !strcmp(a, "--disc1")) && i + 1 < argc) disc = argv[++i];
        else if (!strncmp(a, "--disc=", 7)) disc = a + 7;
        else if (!strncmp(a, "--disc1=", 8)) disc = a + 8;
        else if (!strcmp(a, "--disc2") && i + 1 < argc) discSecondGiven() = argv[++i];
        else if (!strncmp(a, "--disc2=", 8)) discSecondGiven() = a + 8;
        else if (!strcmp(a, "--trace")) g_trace = true;
    }
    if (!prepare) setupLogOutput(argc, argv);  // (the setup step: its lines go to RecompLauncher only)
    if (envFlag("R2_TRACE")) g_trace = true;
#ifndef _WIN32
    signal(SIGABRT, onAbort);
    std::set_terminate([] { onAbort(SIGABRT); });
    signal(SIGINT, [](int) { quit(0); });
    signal(SIGTERM, [](int) { quit(0); });
    signal(SIGPIPE, SIG_IGN);  // (a closed log pipe must not end the game)
    {
        struct sigaction sa{};
        sa.sa_sigaction = [](int sig, siginfo_t* si, void* uc) { hostCrash(sig, si, uc); };
        sa.sa_flags = SA_SIGINFO;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGILL, &sa, nullptr);
        sigaction(SIGFPE, &sa, nullptr);
        sigaction(SIGSEGV, &sa, nullptr);  // (memory.cpp takes SIGSEGV over for guest memory)
    }
#else
    // A crash must end the process, not wait behind an error-reporting dialog.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    // A game: no EcoQoS. Windows 11 otherwise throttles the process (efficiency cores, coarse
    // timers) whenever its window is in the background or covered, e.g. on a second screen.
    {
        PROCESS_POWER_THROTTLING_STATE pt{};
        pt.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        pt.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
        pt.StateMask = 0;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof pt);
    }
    SetUnhandledExceptionFilter(onHostCrash);
    signal(SIGABRT, onAbort);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    std::set_terminate([] { onAbort(SIGABRT); });
    SetConsoleCtrlHandler([](DWORD) -> BOOL { quit(0); return TRUE; }, TRUE);  // Ctrl+C / console closed
#endif
    debugInit();
    if (const char* w = getenv("R2_WATCHDOG")) {
        const int secs = atoi(w) > 0 ? atoi(w) : 2;
        g_trace = true;
        std::thread([secs] {
            for (;;) {
                std::this_thread::sleep_for(std::chrono::seconds(secs));
                logf("watch", "%s", traceRing(12).c_str());
                dumpThreads();
            }
        }).detach();
    }
    traceFlagsApply();
    eventsInit();
    if (prepare) quit(prepareForLauncher(disc, discSecondGiven()));
    logSessionHeader(argc, argv);
    rt::sysinfo::logStart();
    settings::load();  // after eventsInit: logging needs the time base
#ifdef __ANDROID__
    applyImportedSaves();  // (before the memory card opens: hwInit)
    s_launchAction = rt::android::callString("launchAction");
    if (!s_launchAction.empty()) logf("session", "started from the home screen shortcut \"%s\"", s_launchAction.c_str());
    rt::android::callVoidWithString("setShortcuts", settings::get().homeShortcuts ? "1" : "0");
#endif
    // --import-dolphin[=saves,textures,codes]: bring this game's things over from Dolphin, exit
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "--import-dolphin", 16) && (argv[i][16] == 0 || argv[i][16] == '='))
            quit(mods::importCommandLine(argv[i][16] ? argv[i] + 17 : ""));
    }
    mods::codesInit();  // cheat codes (codes.ini), applied every retrace
    filemods::init();   // file mods (user/mods): the disc's files they replace
    modstore::init();   // and the mods there with a mod.ini
    rt::update::init();  // a newer release on GitHub? (setting check_updates; a worker thread)
    rt::discord::init();  // Discord Rich Presence (setting discord_presence; a worker thread)
    rt::cpuspeed::init();  // SteamOS: full CPU speed while the game runs (setting full_cpu_speed)
    rt::savesync::init();  // save sync with a recomp-saves server (only with save_server.json; a worker thread)
    viSetRate(settings::appliedFps(settings::get().fps));
    profilerStart();
    diagStart();  // stall reports and perf lines in the log (profiler.cpp)
    s_t0Tb = tbNow();
    if (!memInit()) fatal("could not reserve the guest address space");
#ifdef R2_DECOMP
    if (g_decompDataSize > kDecompDataSize) fatal("the decompilation's constants do not fit");
    memcpy(g_base + kDecompData, g_decompData, g_decompDataSize);
#endif
    // The disc: --disc, else the one chosen in the launcher before (setting disc_path), else the
    // usual places (findDisc: next to the program, the user folder, ...). None, or one that is not
    // Twin Snakes (USA, revision 0): the launcher (gfx::init) asks for it before anything boots.
    const bool gfxOn = !envFlag("R2_NO_GFX");
    std::string discNote;  // why the launcher asks
    sortGivenDiscs(disc, discSecondGiven());
    if (!disc.empty()) {
        if (const std::string problem = discProblem(disc); !problem.empty()) {
            logf("disc", "--disc %s: %s", disc.c_str(), problem.c_str());
            if (!gfxOn) fatal("--disc %s: %s", disc.c_str(), problem.c_str());
            discNote = "The disc image given with --disc (" + disc + ") cannot be used: " + problem;
            disc.clear();
        }
    } else if (const std::string saved = settings::get().discPath; !saved.empty()) {
        if (const std::string problem = discProblem(saved); problem.empty()) {
            disc = saved;
        } else {
            logf("disc", "the disc chosen before, %s: %s", saved.c_str(), problem.c_str());
            discNote = "The disc image chosen before (" + saved + ") cannot be used now: " + problem;
        }
    }
    if (disc.empty() && !discSecondGiven().empty() && discSecondProblem(discSecondGiven()).empty())  // (only disc 2 given: disc 1 next to it)
        disc = discFindPartner(discSecondGiven(), 0);
    if (disc.empty()) disc = findDisc();
    if (disc.empty())  // (only disc 2 chosen before: disc 1 next to it)
        if (const std::string d2 = settings::get().disc2Path; !d2.empty() && discSecondProblem(d2).empty())
            disc = discFindPartner(d2, 0);
#ifdef __ANDROID__
    if (disc.empty()) disc = androidDisc();
    if (disc.empty()) fatal("no disc image picked");
#endif
    if (disc.empty() && !gfxOn) fatal("no disc image: pass --disc <your Twin Snakes .iso or .rvz>");
    ra::init(disc);  // RetroAchievements: logs in meanwhile, hashes the disc once it is known (if enabled)
    // the window first: its launcher asks for the disc if there is none (and the game boots after it)
    if (gfxOn) {
        vkHdrLayerSetup();
        if (!gfx::init(argc, argv, disc, discNote) && disc.empty()) fatal("no window, and no disc image to start");
        ra::setDisc(disc);  // (the launcher's choice)
    } else {
        input::init(false);  // scripted input still works without a renderer
    }
    if (!discOpen(disc)) fatal("cannot open the disc image %s", disc.c_str());
    discSetPath(0, disc);
    // the release the disc is (region.cpp): its recompiled code, names and hooks
    {
        char id[7] = {};
        discRead(0, id, 6);
        const RegionCode* r = findRegion(id);
        if (!r) fatal("this disc (game ID %s) is not a release of The Twin Snakes this build was made with (%s)", id, regionList().c_str());
        selectRegion(r);
        debugRegionChosen();
        logf("disc", "release: %s (%s)", regionName(id), id);
#ifdef R2_DECOMP
        if (!memcmp(id, "GGSEA4", 6)) logf("session", "game code: %u functions from the decompilation, the rest recompiled", g_decompFunctions);
        else logf("session", "game code: recompiled (the decompilation is of the USA release)");
#endif
        if (settings::palTiming()) {
            viSetRate(settings::appliedFps(settings::get().fps));
            logf("vi", "the European release counts 50 frames a second: it runs at 50 Hz, as on a PAL console");
        }
    }
    tableInit();
    // R2_CRASH_TEST=host|abort (tests): a crash right here, to see what the log says about one
    if (const char* c = getenv("R2_CRASH_TEST")) {
        if (!strcmp(c, "abort")) abort();
        if (!strcmp(c, "host")) *static_cast<volatile int*>(nullptr) = 1;
    }
    discFindSecond();
    // Both discs found: one disc that holds all of the game, which never changes discs then. Only disc 1:
    // the game asks for disc 2 near the middle of the story and the drive gets it by itself, once it is
    // chosen (hle DVDChangeDiskAsync). R2_TWO_DISCS=1, R2_BOOT_DISC2=1 (tests): the discs one at a time.
    if (envFlag("R2_BOOT_DISC2")) {
        if (!discInsert(1)) fatal("R2_BOOT_DISC2: no disc 2 image");
        logf("disc", "starting from disc 2 (R2_BOOT_DISC2)");
    } else if (!envFlag("R2_TWO_DISCS")) {
        discInsertBoth();
    }
    loadFst();
    Ctx* boot = nullptr;
    threadsInit(boot);
    Ctx& c = *boot;
    const u32 entry = bootDisc();
    if (envFlag("R2_RESTART_TEST")) {  // the save importer's restart, once (the new instance runs on)
#ifdef _WIN32
        _putenv("R2_RESTART_TEST=");
#else
        unsetenv("R2_RESTART_TEST");
#endif
        restartGame();
    }
    audio::init();
    savesync::beforeBoot();  // a card the save server sent is in place before hwInit mounts it
    hwInit();
    c.msr = 0x2032;  // FP, IR, DR, RI; interrupts off until the OS enables them
    // the codes once before the game starts, as a Gecko loader applies them on the console (some
    // change code that runs before the first retrace), and the code they changed checked at once
    modstore::codesReady();
    mods::codesBoot();
    codepatch::checkNow();
    logf("boot", "%u recompiled functions; jumping to %s", g_funcCount, describeAddr(entry).c_str());
    threadsRun(entry);  // the boot fiber runs the game; this thread only takes save states now
}
