// Online co-op's link (coop_net.h): the gminustwo ports' room service and a WebRTC connection (netrelay.cpp), on a
// thread of its own.
//
// Finding each other: the host opens a room on the room service (a Cloudflare Worker,
// wss://relay.gminustwo.workers.dev), which gives it a six-character code and keeps the room while the host's socket
// is open, so a partner can leave and come back. The one who joins looks the code up, takes the seat and makes the
// offer; the two pass WebRTC's few messages through the service, then the joining side lets its socket go. Play never
// passes through the service: the connection is encrypted end to end (DTLS) and goes through Cloudflare's TURN relay,
// so neither player learns the other's address; or directly where one works, with Link::direct.
//
// Two channels: "ctrl", reliable and in order, carries say()'s messages and a word each second that shows the partner
// is still there; "play", unordered and never sent again, sendState()'s. A new connection is a new partner: what was
// on its way to the one before is dropped.
//
// The log names no address and shows two characters of a code.
// Tests: R2_COOP_SERVICE=<wss url> another room service; R2_COOP_LAG=<ms>[:<loss %>] what this side sends goes that
// much later, and that share of the "play" messages is lost; R2_COOP_CODE_FILE=<path> the host writes its code there
// and one joining with code "FILE" reads it.
#include "coop_net.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/select.h>
#endif

#include <nlohmann/json.hpp>

#include "netrelay.h"
#include "runtime.h"

namespace rt::coopnet {
namespace {

using json = nlohmann::json;

constexpr const char* kServiceDefault = "wss://relay.gminustwo.workers.dev";
constexpr const char* kGameId = "4747534541340000";  // the room service's name for this port ("GGSEA4"; every release of the game)
constexpr const char* kProto = "1";
constexpr const char* kCodeChars = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";  // the service's (no I, L, O, 0, 1)
constexpr size_t kCodeLength = 6;
constexpr double kSilent = 8;     // seconds without a word: the partner is gone
constexpr double kAttempt = 30;   // to connect, once the seat is taken
constexpr size_t kLongest = 60000;
enum : char { MsgSay = 'M', MsgAlive = 'K', MsgBye = 'B' };  // the first byte on "ctrl"

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

enum class Phase { Off, Opening, Waiting, Looking, Connecting, Linked, Failed };

struct Late {
    double at;
    int channel;
    std::string data;
};

// (never destroyed: the thread may still run while the program ends)
struct State {
    std::mutex lock;  // all below
    std::thread runner;
    Link how;
    Phase phase = Phase::Off;
    std::string trouble;
    std::string service;
    // the room service
    int ws = 0;
    bool wsOpen = false, created = false, relayOk = false, everLinked = false;
    double wsAt = 0, lostAt = 0, retryAt = 0, joinAt = 0;
    std::string code, token;
    std::vector<NrIce> ice;
    // the list of open games
    int lobby = 0;
    bool lobbyOpen = false;
    double lobbyMade = -100, lobbyAsked = 0, roomsWanted = -100;
    std::vector<Room> rooms;
    // the connection
    int pc = 0, seat = 0;
    bool channel[2] = {};
    bool up = false;
    double pcAt = 0, heard = -1e9, kept = 0, statsAt = 0;
    int rtt = -1;
    unsigned partners = 0, in = 0, out = 0;
    std::deque<std::string> messages, states;
    // tests
    int lagMs = 0, lossPercent = 0;
    std::mt19937 dice{0x5eed};
    std::deque<Late> late;
};
State& g = *new State;
std::atomic<bool> g_stop{false};

std::string shortCode() { return g.code.size() >= 2 ? g.code.substr(0, 2) + "...." : "--"; }

std::string base64(const std::string& raw) {
    static const char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < raw.size(); i += 3) {
        const auto byte = [&](size_t k) { return k < raw.size() ? u32(u8(raw[k])) : 0u; };
        const u32 v = byte(i) << 16 | byte(i + 1) << 8 | byte(i + 2);
        out += kChars[v >> 18];
        out += kChars[(v >> 12) & 63];
        out += i + 1 < raw.size() ? kChars[(v >> 6) & 63] : '=';
        out += i + 2 < raw.size() ? kChars[v & 63] : '=';
    }
    return out;
}
std::string unbase64(const std::string& s) {
    std::string out;
    u32 v = 0;
    int bits = 0;
    for (const char c : s) {
        const int k = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (k < 0) continue;
        v = v << 6 | u32(k), bits += 6;
        if (bits >= 8) bits -= 8, out += char(v >> bits & 0xFF);
    }
    return out;
}
// The room's info: "mgs-snakes co-op <version> <the game's release>|<a few words>" (the two games share addresses of code and
// scripts: both players need the same release of the game)
std::string infoHead() { return "mgs-snakes co-op " + std::to_string(kVersion) + " " + regionId() + "|"; }
std::string roomInfo() { return base64(infoHead() + g.how.about); }
bool sameInfo(const std::string& info, std::string* about = nullptr) {
    const std::string raw = unbase64(info), head = infoHead();
    if (raw.compare(0, head.size(), head) != 0) return false;
    if (about)
        for (const char c : raw.substr(head.size(), 40))
            if (u8(c) >= 0x20 && u8(c) < 0x7F) *about += c;
    return true;
}
std::string str(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
int num(const json& j, const char* key, int otherwise) {
    const auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<int>() : otherwise;
}
bool yes(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}
std::string dumpJson(const json& j) { return j.dump(-1, ' ', true, json::error_handler_t::replace); }
void wsSend(const json& j) {
    if (g.ws) nr_ws_send(g.ws, dumpJson(j).c_str());
}

void takeIce(const json& j) {
    g.ice.clear();
    const auto list = j.find("ice");
    if (list == j.end() || !list->is_array()) return;
    for (const json& server : *list) {
        if (!server.is_object()) continue;
        const std::string user = str(server, "username"), pass = str(server, "credential");
        const auto urls = server.find("urls");
        if (urls == server.end() || !urls->is_array()) continue;
        for (const json& u : *urls) {
            if (!u.is_string() || g.ice.size() >= 8) continue;
            const std::string url = u.get<std::string>();
            if ((url.rfind("stun:", 0) != 0 && url.rfind("turn:", 0) != 0) || url.size() >= sizeof(NrIce::url) ||
                user.size() >= sizeof(NrIce::user) || pass.size() >= sizeof(NrIce::pass))
                continue;
            NrIce one{};
            snprintf(one.url, sizeof one.url, "%s", url.c_str());
            snprintf(one.user, sizeof one.user, "%s", user.c_str());
            snprintf(one.pass, sizeof one.pass, "%s", pass.c_str());
            g.ice.push_back(one);
        }
    }
}
std::string serviceWhy(const std::string& why) {
    if (why == "no-room") return "There is no open game with that code: check it with your partner.";
    if (why == "full") return "Two players are already in that game.";
    if (why == "closed") return "Your partner's game is no longer open.";
    if (why == "update") return "This version of Twin Snakes Decomp is too old for the room service: update it.";
    if (why == "busy" || why == "limit" || why == "capacity") return "The room service is busy: try again in a minute.";
    return "The room service cannot open a game now: try again later.";
}

// --- the end of a link, or of an attempt (all under the lock) ---
void closePc() {
    if (g.pc) nr_pc_close(g.pc);
    g.pc = 0;
    g.up = false;
    g.rtt = -1;
    g.channel[0] = g.channel[1] = false;
    g.late.clear();
}
void closeService() {
    if (g.ws) {
        if (g.how.host && g.created && g.wsOpen) wsSend({{"t", "close"}});
        nr_ws_close(g.ws);
    }
    g.ws = 0;
    g.wsOpen = false;
}
void fail(const std::string& why) {
    logf("coop", "stopped: %s", why.c_str());
    g.trouble = why;
    closePc();
    closeService();
    g.created = false;
    g.phase = Phase::Failed;
}
void tryAgain(const std::string& why, double after) {  // joining: the next look at the room
    if (!why.empty() && why != g.trouble) logf("coop", "%s (trying again)", why.c_str());
    g.trouble = why;
    closePc();
    closeService();
    g.phase = Phase::Looking;
    g.joinAt = now() + after;
}
void roomState(bool full) {  // the host's room: taking a partner or not
    if (!g.how.host || !g.created || !g.ws || !g.wsOpen) return;
    wsSend({{"t", "info"}, {"players", full ? 2 : 1}, {"open", !full}, {"info", roomInfo()}});
}
void gone(const char* why) {
    logf("coop", "the partner is gone (%s)", why);
    closePc();
    g.seat = 0;
    if (g.how.host) {
        g.phase = g.created ? Phase::Waiting : Phase::Opening;
        g.trouble.clear();
        roomState(false);
    } else {
        tryAgain("", 2);  // (their game may be back: a lost connection, a restart)
    }
}
void openService(const std::string& path) {
    closeService();
    g.wsAt = now();
    g.ws = nr_ws_open((g.service + path).c_str());
}
void signalOut(bool description, const std::string& text) {  // our offer / answer, or a candidate
    const size_t nl = text.find('\n');
    if (nl == std::string::npos || !g.ws) return;
    const std::string head = text.substr(0, nl), body = text.substr(nl + 1);
    json m = {{"t", "signal"}};
    if (g.how.host) m["to"] = g.seat;
    m["data"] = description ? json{{"type", head}, {"sdp", body}} : json{{"mid", head}, {"cand", body}};
    wsSend(m);
}
bool connect(bool offerer) {
    if (!g.how.direct && !g.relayOk) {
        const std::string why = "The private relay is not available right now: try again later.";
        if (g.how.host) fail(why);
        else tryAgain(why, 30);
        return false;
    }
    closePc();
    g.messages.clear(), g.states.clear();  // (a new partner's begin here)
    g.pcAt = now();
    g.pc = nr_pc_new(g.ice.data(), int(g.ice.size()), !g.how.direct, offerer);
    if (!g.pc) {
        fail("The connection could not be set up (see the log).");
        return false;
    }
    g.phase = Phase::Connecting;
    return true;
}

void fromService(const char* text) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object()) return;
    const std::string t = str(j, "t");
    const bool host = g.how.host;
    if (t == "hello" && host) {
        wsSend({{"t", "create"}, {"scene", 0}, {"max", 2}, {"name", g.how.name.empty() ? "Snake" : g.how.name}, {"public", g.how.listed}, {"info", roomInfo()}});
    } else if (t == "created" && host) {
        g.code = str(j, "code"), g.token = str(j, "token");
        takeIce(j);
        g.relayOk = yes(j, "relay");
        g.created = true;
        if (g.phase == Phase::Opening) g.phase = Phase::Waiting;
        logf("coop", "game %s open on the room service (%.0f ms)%s; relay %s", shortCode().c_str(), 1000 * (now() - g.wsAt),
             g.how.listed ? ", in the list of open games" : "", g.relayOk ? "ready" : "not available");
        if (!g.relayOk && !g.how.direct) {
            fail("The private relay is not available right now: try again later.");
            return;
        }
        if (const char* path = getenv("R2_COOP_CODE_FILE"))
            if (FILE* f = fopen(path, "wb")) fprintf(f, "%s\n", g.code.c_str()), fclose(f);
    } else if (t == "resumed") {
        logf("coop", "back on the room service");
        g.lostAt = 0;
        roomState(g.up);
    } else if (t == "member" && host) {
        if (g.up && now() - g.heard > kSilent / 2) gone("nothing heard from them, and someone joins");
        if (!g.up) {
            closePc();
            g.seat = num(j, "id", 0);
            if (g.phase == Phase::Connecting) g.phase = Phase::Waiting;
        }
    } else if (t == "left" && host) {
        if (!g.up && g.pc && num(j, "id", 0) == g.seat) closePc(), g.seat = 0, g.phase = Phase::Waiting;  // they gave up
    } else if (t == "signal") {
        const auto data = j.find("data");
        if (data == j.end() || !data->is_object()) return;
        if (const std::string cand = str(*data, "cand"); !cand.empty()) {
            if (g.pc) nr_pc_candidate(g.pc, str(*data, "mid").c_str(), cand.c_str());
            return;
        }
        const std::string type = str(*data, "type"), sdp = str(*data, "sdp");
        if (sdp.empty()) return;
        if (host && type == "offer" && !g.up && g.seat && num(j, "from", 0) == g.seat) {
            if (connect(false)) nr_pc_remote(g.pc, "offer", sdp.c_str());
        } else if (!host && type == "answer" && g.pc) {
            nr_pc_remote(g.pc, "answer", sdp.c_str());
        }
    } else if (t == "room" && !host && g.phase == Phase::Looking) {
        if (!sameInfo(str(j, "info"))) fail("Your partner has another version of the port or another release of the game (USA, Europe, Japan): both need the same.");
        else if (j.contains("open") && !yes(j, "open")) tryAgain(serviceWhy("full"), 5);
        else wsSend({{"t", "join"}});
    } else if (t == "joined" && !host) {
        takeIce(j);
        g.relayOk = yes(j, "relay");
        connect(true);
    } else if (t == "error" || t == "closed") {
        const std::string why = str(j, "why");
        if (host) {
            g.created = false;
            if (!g.up) fail(serviceWhy(why));
            else closeService();  // (the game goes on; no one new can join)
        } else if (!g.up) {
            if (!g.everLinked && (why == "no-room" || why == "update")) fail(serviceWhy(why));
            else tryAgain(serviceWhy(why), 5);
        }
    }
}
void serviceLost() {
    g.ws = 0;
    g.wsOpen = false;
    if (g.phase == Phase::Off || g.phase == Phase::Failed) return;
    if (g.how.host) {
        if (!g.created) {
            fail("The room service cannot be reached. Is the internet connection up?");
            return;
        }
        if (!g.lostAt) g.lostAt = now(), logf("coop", "the room service's connection dropped: reconnecting");
        g.retryAt = now() + 3;  // (the room waits a minute for its host)
    } else if (!g.up) {
        tryAgain("The room service cannot be reached. Is the internet connection up?", 5);
    }
}
void takeRooms(const char* text) {  // {t: "rooms", rooms: [{code, name, players, max, info}, ...]}
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("rooms") || !j["rooms"].is_array()) return;
    std::vector<Room> found;
    for (const json& r : j["rooms"]) {
        if (!r.is_object() || found.size() >= 50) continue;
        Room room;
        room.code = str(r, "code");
        room.name = str(r, "name");
        room.players = num(r, "players", 1), room.max = num(r, "max", 2);
        room.same = sameInfo(str(r, "info"), &room.about);
        if (!cleanCode(room.code).empty()) found.push_back(room);
    }
    g.rooms = std::move(found);
}

void put(int channel, const std::string& data) {
    if (!g.up || !g.pc) return;
    if (g.lagMs > 0) g.late.push_back({now() + g.lagMs / 1000.0, channel, data});
    else nr_pc_send(g.pc, channel, data.data(), int(data.size()));
}

void onEvent(const NrEvent& e) {
    if (g.lobby && e.id == g.lobby && e.kind <= NR_WS_CLOSED) {
        if (e.kind == NR_WS_OPEN) g.lobbyOpen = true, g.lobbyAsked = 0;
        else if (e.kind == NR_WS_CLOSED) g.lobby = 0, g.lobbyOpen = false;
        else if (e.text) takeRooms(e.text);
        return;
    }
    if (e.kind <= NR_WS_CLOSED) {
        if (!g.ws || e.id != g.ws) return;
        if (e.kind == NR_WS_OPEN) g.wsOpen = true;
        else if (e.kind == NR_WS_CLOSED) serviceLost();
        else if (e.text) fromService(e.text);
        return;
    }
    if (!g.pc || e.id != g.pc) return;
    switch (e.kind) {
    case NR_PC_DESC:
    case NR_PC_CAND:
        if (e.text) signalOut(e.kind == NR_PC_DESC, e.text);
        break;
    case NR_PC_STATE:
        if (e.value != 4 && e.value != 5) break;
        if (g.up) gone(e.value == 4 ? "the connection failed" : "the connection closed");
        else if (e.value == 4 && g.how.host) closePc(), g.seat = 0, g.phase = Phase::Waiting, logf("coop", "a partner could not connect");
        else if (e.value == 4) tryAgain("Your partner's game could not be reached.", 3);
        break;
    case NR_CH_OPEN: {
        g.channel[e.value & 1] = true;
        if (!g.channel[0] || !g.channel[1] || g.up) break;
        g.up = g.everLinked = true;
        g.phase = Phase::Linked;
        g.heard = g.kept = g.statsAt = now();
        g.in = g.out = 0;
        g.partners++;
        g.trouble.clear();
        char route[16];
        nr_pc_route(g.pc, route, sizeof route, &g.rtt);
        logf("coop", "linked with a partner (connected in %.0f ms, %s)", 1000 * (g.heard - g.pcAt), !strcmp(route, "relay") ? "through the private relay" : "directly");
        if (g.how.host) roomState(true);
        else closeService();  // (the service's part is done: the seat is free again)
        break;
    }
    case NR_CH_CLOSED:
        if (e.value == 0 && g.up) gone("the connection closed");
        break;
    case NR_CH_MSG:
        if (!e.data || e.len < 1) break;
        g.heard = now();
        if (e.value == 1) {
            g.in++;
            g.states.emplace_back(reinterpret_cast<const char*>(e.data), size_t(e.len));
            while (g.states.size() > 256) g.states.pop_front();
        } else if (e.data[0] == MsgBye) {
            gone("they left");
        } else if (e.data[0] == MsgSay) {
            g.messages.emplace_back(reinterpret_cast<const char*>(e.data) + 1, size_t(e.len - 1));
            if (g.messages.size() > 20000) gone("their messages were not taken");
        }
        break;
    }
}

void tick() {
    const double t = now();
    while (!g.late.empty() && g.late.front().at <= t) {
        if (g.pc && g.up) nr_pc_send(g.pc, g.late.front().channel, g.late.front().data.data(), int(g.late.front().data.size()));
        g.late.pop_front();
    }
    if (t - g.roomsWanted < 3) {
        if (!g.lobby && t - g.lobbyMade > 5) {
            g.lobbyMade = t;
            g.lobbyOpen = false;
            g.lobby = nr_ws_open((g.service + "/v1/lobby?game=" + kGameId + "&proto=" + kProto).c_str());
        }
        if (g.lobby && g.lobbyOpen && t - g.lobbyAsked > 4) g.lobbyAsked = t, nr_ws_send(g.lobby, "{\"t\":\"list\"}");
    } else if (g.lobby) {
        nr_ws_close(g.lobby);
        g.lobby = 0;
        g.lobbyOpen = false;
    }
    if (g.phase == Phase::Off || g.phase == Phase::Failed) return;
    if (g.up) {
        if (t - g.heard > kSilent) {
            gone("nothing heard from them");
            return;
        }
        if (t - g.kept >= 1) {
            g.kept = t;
            put(0, std::string(1, MsgAlive));
            char route[16];
            nr_pc_route(g.pc, route, sizeof route, &g.rtt);
            if (t - g.statsAt >= 30) {
                logf("coop", "link: %s, round trip %d ms; states in %u, out %u in %.0f s", !strcmp(route, "relay") ? "private relay" : "direct", g.rtt, g.in, g.out, t - g.statsAt);
                g.statsAt = t, g.in = g.out = 0;
            }
        }
    }
    if (g.how.host) {
        if (g.phase == Phase::Opening && !g.created && t - g.wsAt > 15) {
            fail("The room service did not answer. Is the internet connection up?");
            return;
        }
        if (g.phase == Phase::Connecting && !g.up && t - g.pcAt > kAttempt) {
            closePc(), g.seat = 0, g.phase = Phase::Waiting;
            logf("coop", "a partner could not connect in %.0f s", kAttempt);
        }
        if (g.created && !g.ws && t >= g.retryAt) {  // back on the room, with its token
            if (t - g.lostAt > 55) {
                g.created = false;
                if (g.up) logf("coop", "the room service's connection is lost: no one new can join");
                else fail("The connection to the room service was lost: host again.");
                return;
            }
            g.retryAt = t + 5;
            openService("/v1/host/" + g.code + "?token=" + g.token + "&proto=" + kProto);
        }
        return;
    }
    if (g.phase == Phase::Looking && !g.ws && t >= g.joinAt) {
        if (g.code == "FILE") {  // (tests)
            const char* path = getenv("R2_COOP_CODE_FILE");
            char b[32] = {};
            if (FILE* f = path ? fopen(path, "rb") : nullptr) fgets(b, sizeof b, f), fclose(f);
            const std::string c = cleanCode(std::string(b, strcspn(b, "\r\n")));
            if (c.empty()) {
                g.joinAt = t + 1;
                return;
            }
            g.code = c;
        }
        openService("/v1/join/" + g.code + "?proto=" + kProto);
        if (!g.ws) tryAgain("The room service cannot be reached. Is the internet connection up?", 5);
    } else if (g.phase == Phase::Looking && g.ws && t - g.wsAt > 15) {
        tryAgain("The room service did not answer. Is the internet connection up?", 3);
    } else if (g.phase == Phase::Connecting && !g.up && t - g.pcAt > kAttempt) {
        tryAgain("Your partner's game could not be reached.", 3);
    }
}

void run() {
    while (!g_stop) {
        const intptr_t wake = nr_wake_socket();
        if (wake >= 0) {
            fd_set f;
            FD_ZERO(&f);
#ifdef _WIN32
            FD_SET(SOCKET(wake), &f);
#else
            FD_SET(int(wake), &f);
#endif
            timeval wait{0, 5000};
            select(int(wake) + 1, &f, nullptr, nullptr, &wait);
            nr_wake_drain();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        for (NrEvent e; nr_next(&e);) {
            {
                const std::lock_guard<std::mutex> guard(g.lock);
                onEvent(e);
            }
            free(e.text);
            free(e.data);
        }
        const std::lock_guard<std::mutex> guard(g.lock);
        tick();
    }
}
void start() {  // (under the lock) from the first use to the program's end
    if (g.service.empty()) {
        const char* other = getenv("R2_COOP_SERVICE");
        g.service = other && *other ? other : kServiceDefault;
    }
    if (!g.runner.joinable()) g.runner = std::thread(run);
}

}  // namespace

bool available() { return nr_available(); }

std::string cleanCode(const std::string& typed) {
    std::string out;
    for (char c : typed) {
        if (c == ' ' || c == '-' || c == '\t') continue;
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        if (!c || !strchr(kCodeChars, c)) return "";
        out += c;
    }
    return out.size() == kCodeLength ? out : "";
}

bool open(const Link& link) {
    close();
    if (!nr_available()) return false;
    const std::string joining = link.host ? "" : link.code == "FILE" ? link.code : cleanCode(link.code);
    if (!link.host && joining.empty()) return false;
    const std::lock_guard<std::mutex> guard(g.lock);
    g.how = link;
    g.lagMs = g.lossPercent = 0;
    if (const char* lag = getenv("R2_COOP_LAG")) {
        g.lagMs = atoi(lag);
        if (const char* colon = strchr(lag, ':')) g.lossPercent = atoi(colon + 1);
    }
    g.trouble.clear(), g.token.clear();
    g.code = joining;
    g.created = g.everLinked = false;
    g.lostAt = g.retryAt = g.joinAt = 0;
    g.seat = 0;
    g.messages.clear(), g.states.clear();
    start();
    logf("coop", "%s%s%s", link.host ? "hosting: opening a game on the room service" : "joining a game", link.direct ? ", a direct connection allowed" : "", g.lagMs ? " (test: what goes from here is late)" : "");
    if (link.host) {
        g.phase = Phase::Opening;
        openService(std::string("/v1/host?game=") + kGameId + "&proto=" + kProto);
        if (!g.ws) fail("The room service cannot be reached. Is the internet connection up?");
    } else {
        g.phase = Phase::Looking;
    }
    return true;
}

void close() {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (g.phase == Phase::Off) return;
    if (g.up && g.pc) {
        const char bye = MsgBye;
        nr_pc_send(g.pc, 0, &bye, 1);
    }
    if (g.phase != Phase::Failed) logf("coop", "co-op closed");
    closePc();
    closeService();
    g.phase = Phase::Off;
    g.created = false;
    g.code.clear(), g.trouble.clear();
}

bool active() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.phase != Phase::Off && g.phase != Phase::Failed;
}
bool hosting() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.how.host;
}
bool linked() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.up;
}
unsigned partner() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.partners;
}
std::string code() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.how.host && g.created ? g.code : std::string();
}
bool failed() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.phase == Phase::Failed;
}
int roundTripMs() {
    const std::lock_guard<std::mutex> guard(g.lock);
    return g.up ? g.rtt : -1;
}
std::string status() {
    const std::lock_guard<std::mutex> guard(g.lock);
    switch (g.phase) {
    case Phase::Off: return "Off";
    case Phase::Failed: return g.trouble;
    case Phase::Linked: return "Linked with your partner" + (g.rtt >= 0 ? ", " + std::to_string(g.rtt) + " ms" : std::string());
    case Phase::Opening: return "Opening your game...";
    default: break;
    }
    if (g.how.host) return g.phase == Phase::Connecting ? "Your partner is connecting..." : "Waiting for your partner";
    if (!g.trouble.empty()) return g.trouble + " Trying again...";
    return g.phase == Phase::Connecting ? "Connecting to your partner's game..." : "Looking for your partner's game...";
}
std::vector<Room> rooms() {
    if (!nr_available()) return {};
    const std::lock_guard<std::mutex> guard(g.lock);
    g.roomsWanted = now();
    start();
    return g.rooms;
}
void setAbout(const std::string& about) {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (g.how.about == about) return;
    g.how.about = about;
    roomState(g.up);
}

void sendState(const void* data, int size) {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (!g.up || size <= 0) return;
    g.out++;
    if (g.lossPercent > 0 && int(g.dice() % 100) < g.lossPercent) return;
    put(1, std::string(static_cast<const char*>(data), size_t(size)));
}
bool receiveState(std::string& data) {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (g.states.empty()) return false;
    data = std::move(g.states.front());
    g.states.pop_front();
    return true;
}
void say(const std::string& message) {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (g.up && message.size() < kLongest) put(0, std::string(1, MsgSay) + message);
}
bool hear(std::string& message) {
    const std::lock_guard<std::mutex> guard(g.lock);
    if (g.messages.empty()) return false;
    message = std::move(g.messages.front());
    g.messages.pop_front();
    return true;
}

}  // namespace rt::coopnet
