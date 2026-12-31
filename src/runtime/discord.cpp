// Discord Rich Presence: what the player is doing, on their Discord profile ("Playing Twin Snakes
// Recomp: Tank Hangar, Sneaking"), through the Discord app's local connection (its IPC: \\.\pipe\discord-ipc-N
// on Windows, the discord-ipc-N socket in the runtime or temporary folder elsewhere, Flatpak's and
// Snap's included). No library: the protocol is a frame of an opcode, a length and JSON (0 handshake,
// 1 a command, 2 close, 3 ping, 4 pong). Nothing goes anywhere but the Discord app on this computer,
// and only while the setting discord_presence (GAME tab) is on. Same protocol code as msr2ds and
// Red Two.
//   - the launcher: "In the launcher";
//   - the game: the title screen and its menus; in play the area Snake is in (the stage's area, as
//     the game names it on its pause screen) and whether he sneaks or is on the codec; in a cutscene
//     the area last played - with the time since the game started.
// A connection lost or not there (Discord closed, not installed) is looked for again every 20 s.
// The log says when it connects, what it shows and why it stopped; never the Discord account.
// Quitting ends the process (quit: TerminateProcess / _exit): the connection closes with it and
// Discord clears the presence itself.
#include "discord.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#elif !defined(__ANDROID__)
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#include "runtime.h"
#include "settings.h"
#include "update.h"

// Twin Snakes Decomp's application on Discord (discord.com/developers/applications): its name is
// what the profile says is being played, its Rich Presence art asset "icon" the picture (CMake
// R2_DISCORD_APP_ID; empty: no Rich Presence). R2_DISCORD_PROJECT_URL: the project's page, and
// R2_DISCORD_INVITE: a server's invite (a button each; empty: none).
#ifndef R2_DISCORD_APP_ID
#define R2_DISCORD_APP_ID ""
#endif
#ifndef R2_DISCORD_PROJECT_URL
#define R2_DISCORD_PROJECT_URL ""
#endif
#ifndef R2_DISCORD_INVITE
#define R2_DISCORD_INVITE ""
#endif

namespace rt::discord {

// The stages' areas, in the game's own words (its save screen's list in MEM1: "Cargo Dock",
// "Heliport", "Tank Hangar", "Holding Cells", "Armory", "Canyon", "Nuke Building 1F" / "B1" /
// "B2", "Laboratory", "Commander Room", "Cave", "Underground Passage", "Medical Room", "Tower A",
// ...). Which stage is which: the dock and the heliport from the stages themselves (area02a_helipad),
// the rest from the user's sessions of 2026-11-27, where RetroAchievements' rich presence named the
// area each time the stage changed (the port's own log line for a stage not listed says what it named). Stages not seen yet are not guessed: RetroAchievements' name
// stands in while it is signed in (gameUpdate), else "Shadow Moses Island".
const char* areaName(const std::string& stage) {
    static constexpr struct {
        const char* stage;
        const char* area;
    } kAreas[] = {
        {"area01a", "Cargo Dock"},       {"area02a", "Heliport"},         {"area06a", "Armory"},
        {"area07a", "Tank Hangar"},      {"area08b", "Canyon"},           {"area09a", "Nuke Building 1F"},
        {"area10a", "Nuke Building B1"}, {"area13a", "Commander Room"},   {"area14a", "Cave"},
        {"area15a", "Underground Passage"}, {"area16a", "Medical Room"},  {"area05a", "Holding Cells"},
        {"area17a", "Communication Tower A"}, {"area17b", "Communication Tower A Roof"},
        {"area17c", "Communication Tower A Roof"}, {"area17d", "Communication Tower A Wall"},
        {"area17e", "Communication Tower Connecting Bridge"}, {"area18a", "Communication Tower B"},
        {"area19a", "Communication Tower B Roof"},
    };
    for (const auto& a : kAreas)
        if (stage == a.stage) return a.area;
    return "";
}

namespace {

std::atomic<bool> s_launcher{false};
std::atomic<std::int64_t> s_gameStart{0};  // when the game started (unix seconds), for "elapsed"
// what the game is doing (gameUpdate; the worker reads it)
std::mutex s_mutex;
Phase s_phase = Phase::Booting;
bool s_codec = false;
std::string s_area;  // the area in play, or the last one played (cutscenes); "" none yet

enum class Status : int { Unavailable, TestRun, Off, Looking, Connecting, Shown, Refused };
std::atomic<int> s_status{int(Status::Unavailable)};

#if !defined(__ANDROID__)

std::string json(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += char(c);
        } else if (c < 0x20) {
            char b[8];
            snprintf(b, sizeof b, "\\u%04x", c);
            out += b;
        } else {
            out += char(c);
        }
    }
    return out + "\"";
}

// ---- the connection to the Discord app (only the worker thread uses it) ----
enum Op : uint32_t { Handshake = 0, Frame = 1, Close = 2, Ping = 3, Pong = 4 };

struct Connection {
#ifdef _WIN32
    HANDLE pipe = INVALID_HANDLE_VALUE;
    bool open() const { return pipe != INVALID_HANDLE_VALUE; }
#else
    int fd = -1;
    bool open() const { return fd >= 0; }
#endif
    std::string in;  // bytes read, not yet a whole frame

    void shut() {
#ifdef _WIN32
        if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
        pipe = INVALID_HANDLE_VALUE;
#else
        if (fd >= 0) close(fd);
        fd = -1;
#endif
        in.clear();
    }

    bool connect() {
#ifdef _WIN32
        for (int i = 0; i < 10; ++i) {
            wchar_t name[64];
            swprintf(name, 64, L"\\\\.\\pipe\\discord-ipc-%d", i);
            pipe = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pipe != INVALID_HANDLE_VALUE) return true;
        }
        return false;
#else
        // the runtime folder, else the temporary ones; the app there, or as Flatpak (Discord,
        // Vesktop) or Snap runs it
        std::vector<std::string> bases;
        for (const char* var : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"})
            if (const char* v = getenv(var); v && *v) bases.emplace_back(v);
        bases.emplace_back("/tmp");
        static constexpr const char* kSubfolders[] = {"", "app/com.discordapp.Discord/", "app/dev.vencord.Vesktop/",
                                                      "snap.discord/", ".flatpak/com.discordapp.Discord/xdg-run/",
                                                      "app/com.discordapp.DiscordCanary/", "snap.discord-canary/"};
        for (const auto& base : bases)
            for (const char* sub : kSubfolders)
                for (int i = 0; i < 10; ++i) {
                    std::string path = base;
                    if (path.back() != '/') path += '/';
                    path += std::string(sub) + "discord-ipc-" + std::to_string(i);
                    sockaddr_un address{};
                    address.sun_family = AF_UNIX;
                    if (path.size() >= sizeof address.sun_path) continue;
                    memcpy(address.sun_path, path.c_str(), path.size() + 1);
                    const int s = socket(AF_UNIX, SOCK_STREAM, 0);
                    if (s < 0) return false;
                    fcntl(s, F_SETFD, FD_CLOEXEC);  // (a restart execv's: the new image connects anew)
#ifdef __APPLE__
                    const int one = 1;
                    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
                    if (::connect(s, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0) {
                        fd = s;
                        return true;
                    }
                    close(s);
                }
        return false;
#endif
    }

    bool send(uint32_t op, const std::string& body) {
        std::string frame(8, '\0');
        const uint32_t length = uint32_t(body.size());
        memcpy(&frame[0], &op, 4);  // (little-endian: every platform here)
        memcpy(&frame[4], &length, 4);
        frame += body;
        size_t done = 0;
        while (done < frame.size()) {
#ifdef _WIN32
            DWORD n = 0;
            if (!WriteFile(pipe, frame.data() + done, DWORD(frame.size() - done), &n, nullptr) || !n) {
                shut();
                return false;
            }
#else
#ifdef MSG_NOSIGNAL
            const ssize_t n = ::send(fd, frame.data() + done, frame.size() - done, MSG_NOSIGNAL);
#else
            const ssize_t n = ::send(fd, frame.data() + done, frame.size() - done, 0);
#endif
            if (n <= 0) {
                shut();
                return false;
            }
#endif
            done += size_t(n);
        }
        return true;
    }

    // What has come in, without waiting (up to waitMs for the first byte); false once it is gone.
    // (Windows: only this thread uses the pipe and no read of its own is ever pending, so
    // PeekNamedPipe answers at once.)
    bool read(int waitMs) {
        char buf[4096];
        for (int waited = 0;;) {
#ifdef _WIN32
            DWORD available = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
                shut();
                return false;
            }
            if (available) {
                DWORD n = 0;
                if (!ReadFile(pipe, buf, std::min<DWORD>(available, sizeof buf), &n, nullptr) || !n) {
                    shut();
                    return false;
                }
                in.append(buf, n);
                continue;
            }
#else
            pollfd p{fd, POLLIN, 0};
            const int ready = poll(&p, 1, 0);
            if (ready > 0) {
                const ssize_t n = recv(fd, buf, sizeof buf, 0);
                if (n <= 0) {
                    shut();
                    return false;
                }
                in.append(buf, size_t(n));
                continue;
            }
            if (ready < 0) {
                shut();
                return false;
            }
#endif
            if (waited >= waitMs) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            waited += 20;
        }
    }

    // The next whole frame read, if one is there
    bool next(uint32_t& op, std::string& body) {
        if (in.size() < 8) return false;
        uint32_t length;
        memcpy(&op, in.data(), 4);
        memcpy(&length, in.data() + 4, 4);
        if (length > (1u << 20)) {  // not Discord's
            shut();
            return false;
        }
        if (in.size() < 8 + length) return false;
        body = in.substr(8, length);
        in.erase(0, 8 + length);
        return true;
    }
};

// "key":"value" in a frame's JSON (the first one), for the log; "" when not there
std::string field(const std::string& body, const char* key) {
    const std::string k = std::string("\"") + key + "\"";
    const auto at = body.find(k);
    if (at == std::string::npos) return {};
    const auto v = body.find_first_not_of(" :", at + k.size());
    if (v == std::string::npos) return {};
    if (body[v] == '"') {
        const auto end = body.find('"', v + 1);
        return end == std::string::npos ? std::string{} : body.substr(v + 1, end - v - 1);
    }
    const auto end = body.find_first_of(",}", v);
    return body.substr(v, end == std::string::npos ? std::string::npos : end - v);
}

// ---- what is shown ----
// The activity's JSON, and its words for the log
std::string activity(std::string& said) {
    std::string details, state;
    const bool launcher = s_launcher.load();
    Phase phase;
    bool codec;
    std::string area;
    {
        std::lock_guard lock(s_mutex);
        phase = s_phase;
        codec = s_codec;
        area = s_area;
    }
    if (area.empty()) area = "Shadow Moses Island";
    if (launcher) {
        details = "In the launcher";
    } else if (phase == Phase::Play) {
        details = area;
        state = codec ? "On the codec" : "Sneaking";
    } else if (phase == Phase::Cutscene) {
        details = area;
        state = "Watching a cutscene";
    } else if (phase == Phase::Title) {
        details = "In the main menu";
    } else {
        details = "Starting up";
    }
    said = details + (state.empty() ? "" : ", " + state);
    std::string a = "{\"details\":" + json(details);
    if (!state.empty()) a += ",\"state\":" + json(state);
    if (const std::int64_t t = s_gameStart.load(); !launcher && t) a += ",\"timestamps\":{\"start\":" + std::to_string(t) + "}";
    a += ",\"assets\":{\"large_image\":\"icon\",\"large_text\":" + json(std::string("Twin Snakes Decomp ") + update::version()) + "}";
    std::string buttons;
    if (*R2_DISCORD_PROJECT_URL) buttons += "{\"label\":\"Get Twin Snakes Decomp\",\"url\":" + json(R2_DISCORD_PROJECT_URL) + "}";
    if (*R2_DISCORD_INVITE) buttons += std::string(buttons.empty() ? "" : ",") + "{\"label\":\"Join the Discord\",\"url\":" + json(R2_DISCORD_INVITE) + "}";
    if (!buttons.empty()) a += ",\"buttons\":[" + buttons + "]";
    a += "}";
    return a;
}

std::string command(const std::string& act) {  // SET_ACTIVITY; no activity clears it
    static unsigned nonce = 0;
#ifdef _WIN32
    const unsigned long pid = GetCurrentProcessId();
#else
    const unsigned long pid = (unsigned long)getpid();
#endif
    std::string args = "{\"pid\":" + std::to_string(pid);
    if (!act.empty()) args += ",\"activity\":" + act;
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":" + args + "},\"nonce\":\"" + std::to_string(++nonce) + "\"}";
}

// R2_DISCORD=log (tests): what would be shown, logged when it changes; no Discord app is talked to
void dryRun() {
    std::string shown;
    for (;; std::this_thread::sleep_for(std::chrono::seconds(1))) {
        std::string said;
        if (activity(said) != shown) {
            shown = activity(said);
            logf("discord", "test (not sent): \"%s\"", said.c_str());
        }
    }
}

void work() {
    using Clock = std::chrono::steady_clock;
    Connection c;
    Clock::time_point nextTry{}, lastSent{};
    std::string shown;  // the activity sent last ("" none)
    bool toldMissing = false, toldOff = false, toldTaken = false;
    int failures = 0;  // handshakes refused in a row (a wrong application ID: looked for less often)
    for (;; std::this_thread::sleep_for(std::chrono::seconds(1))) {
        const auto now = Clock::now();
        if (!settings::get().discordPresence) {
            if (c.open()) {
                c.send(Frame, command(""));
                c.shut();
                logf("discord", "Rich Presence turned off: cleared");
            } else if (!toldOff) {
                logf("discord", "Rich Presence is off (GAME > Discord Rich Presence)");
            }
            toldOff = true;
            shown.clear();
            nextTry = {};
            s_status = int(Status::Off);
            continue;
        }
        toldOff = false;
        if (!c.open()) {
            if (now < nextTry) continue;
            nextTry = now + std::chrono::seconds(failures >= 3 ? 120 : 20);
            if (!c.connect()) {
                if (!toldMissing) logf("discord", "no Discord app running on this computer (looked for every 20 s)");
                toldMissing = true;
                if (s_status != int(Status::Refused)) s_status = int(Status::Looking);
                continue;
            }
            // the handshake, then READY (or a close that says why not)
            s_status = int(Status::Connecting);
            bool ready = false;
            std::string why;
            if (c.send(Handshake, std::string("{\"v\":1,\"client_id\":") + json(R2_DISCORD_APP_ID) + "}")) {
                for (int waited = 0; waited < 5000 && c.open() && !ready && why.empty(); waited += 100) {
                    c.read(100);
                    uint32_t op;
                    std::string body;
                    while (c.next(op, body)) {
                        if (op == Frame && field(body, "evt") == "READY") ready = true;
                        else if (op == Close || field(body, "evt") == "ERROR")
                            why = field(body, "message") + " (" + field(body, "code") + ")";
                    }
                }
            }
            if (!ready) {
                c.shut();
                failures++;
                s_status = int(Status::Refused);
                logf("discord", "the Discord app did not take the connection%s%s", why.empty() ? "" : ": ", why.c_str());
                continue;
            }
            failures = 0;
            toldMissing = false;
            toldTaken = false;
            shown.clear();
            logf("discord", "connected to the Discord app: Rich Presence on");
        }
        // what came in: pings answered, a close or an error said once
        if (!c.read(0)) {
            logf("discord", "the Discord app closed the connection (looked for again in 20 s)");
            nextTry = now + std::chrono::seconds(20);
            s_status = int(Status::Looking);
            continue;
        }
        uint32_t op;
        std::string body;
        while (c.next(op, body)) {
            if (op == Ping) {
                c.send(Pong, body);
            } else if (op == Close) {
                logf("discord", "the Discord app closed the connection: %s", field(body, "message").c_str());
                c.shut();
            } else if (field(body, "evt") == "ERROR") {
                static int told = 0;
                if (told++ < 5)
                    logf("discord", "the Discord app refused the presence: %s (%s)", field(body, "message").c_str(),
                         field(body, "code").c_str());
            } else if (field(body, "cmd") == "SET_ACTIVITY" && !toldTaken && !shown.empty()) {
                toldTaken = true;  // (once a connection)
                logf("discord", "the Discord app shows it");
            }
        }
        if (!c.open()) {
            nextTry = now + std::chrono::seconds(20);
            s_status = int(Status::Looking);
            continue;
        }
        s_status = int(Status::Shown);
        std::string said;
        const std::string act = activity(said);
        // Discord takes 5 updates in 20 s: one every 4 s at most, the latest
        if (act != shown && now - lastSent >= std::chrono::seconds(4)) {
            if (c.send(Frame, command(act))) {
                shown = act;
                lastSent = now;
                logf("discord", "showing \"%s\"", said.c_str());
            }
        }
    }
}

#endif  // !__ANDROID__

}  // namespace

void init() {
#if !defined(__ANDROID__)
    const char* test = getenv("R2_DISCORD");
    if (test && !strcmp(test, "log")) {
        std::thread(dryRun).detach();
        return;
    }
    if (test && !strcmp(test, "handshake")) {  // (tests: does the Discord app take the application ID? nothing is shown)
        std::thread([] {
            Connection c;
            if (!c.connect()) return logf("discord", "handshake test: no Discord app running");
            c.send(Handshake, std::string("{\"v\":1,\"client_id\":") + json(R2_DISCORD_APP_ID) + "}");
            for (int waited = 0; waited < 5000 && c.open(); waited += 100) {
                c.read(100);
                uint32_t op;
                std::string body;
                while (c.next(op, body)) {
                    if (op == Frame && field(body, "evt") == "READY") {
                        logf("discord", "handshake test: the Discord app took application %s (READY)", R2_DISCORD_APP_ID);
                        return c.shut();
                    }
                    if (op == Close || field(body, "evt") == "ERROR") {
                        logf("discord", "handshake test: refused: %s (%s)", field(body, "message").c_str(), field(body, "code").c_str());
                        return c.shut();
                    }
                }
            }
            logf("discord", "handshake test: no answer");
            c.shut();
        }).detach();
        return;
    }
    const bool automated = envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS") || getenv("R2_INPUT");
    if (!*R2_DISCORD_APP_ID) return;  // (a build without one)
    if (automated && !envFlag("R2_DISCORD")) {
        s_status = int(Status::TestRun);
        return;
    }
    s_status = int(Status::Off);
    std::thread(work).detach();
#endif
}

void setLauncher(bool open) { s_launcher = open; }

void gameUpdate(Phase phase, const std::string& stage, bool codec, const std::string& raArea) {
    if (!s_gameStart.load(std::memory_order_relaxed)) s_gameStart = std::int64_t(time(nullptr));
    std::lock_guard lock(s_mutex);
    s_phase = phase;
    s_codec = codec;
    if (phase == Phase::Play) {
        const char* known = areaName(stage);
        std::string area = *known ? known : raArea;
        static std::string told;  // (the log names a stage whose area is not in the list, once)
        if (!*known && told != stage) {
            told = stage;
            logf("discord", "stage %s: no area name of its own%s%s", stage.c_str(), raArea.empty() ? "" : "; RetroAchievements says ",
                 raArea.c_str());
        }
        s_area = std::move(area);
    } else if (phase == Phase::Title || phase == Phase::Booting) {
        s_area.clear();
    }
}

std::string statusText() {
    switch (Status(s_status.load())) {
    case Status::Unavailable: return "Not available in this build.";
    case Status::TestRun: return "Off in automated test runs.";
    case Status::Off: return "Off: nothing goes to Discord.";
    case Status::Looking: return "The Discord app is not running on this PC (Twin Snakes Decomp looks again every 20 s).";
    case Status::Connecting: return "Connecting to the Discord app...";
    case Status::Shown: return "Shown on your Discord profile.";
    case Status::Refused: return "The Discord app did not take the connection (the log says why).";
    }
    return "";
}

}  // namespace rt::discord
