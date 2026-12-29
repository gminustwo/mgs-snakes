// Online rooms' WebRTC side: see netrelay.h (shared with the gminustwo ports). libdatachannel (its C++ API: the room service's
// WebSocket needs the system's trusted roots handed to it, which its C API can't) calls back on its own threads; every
// callback here only queues an event and wakes coop_net.cpp's thread through a loopback socket.
// The log gets the library's warnings and errors with anything like an address taken out (a player's address is
// personal: never logged).
#include "netrelay.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime.h"

#ifndef NET_WEBRTC  // ---------------------------------------------------------------- built without the library
extern "C" {
bool nr_available(void) { return false; }
int nr_ws_open(const char *) { return 0; }
bool nr_ws_send(int, const char *) { return false; }
void nr_ws_close(int) {}
int nr_pc_new(const NrIce *, int, bool, bool) { return 0; }
void nr_pc_remote(int, const char *, const char *) {}
void nr_pc_candidate(int, const char *, const char *) {}
bool nr_pc_send(int, int, const void *, int) { return false; }
void nr_pc_close(int) {}
void nr_pc_route(int, char *out, size_t n, int *rtt) { if (n) out[0] = 0; if (rtt) *rtt = -1; }
bool nr_next(NrEvent *) { return false; }
intptr_t nr_wake_socket(void) { return -1; }
void nr_wake_drain(void) {}
void nr_shutdown(void) {}
}
#else  // ---------------------------------------------------------------------------- libdatachannel
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wincrypt.h>
typedef SOCKET wsock_t;
#define WBAD INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int wsock_t;
#define WBAD (-1)
#endif

#include <rtc/rtc.hpp>

#include <atomic>
#include <chrono>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

namespace {

// (never destroyed: at the program's end the library's threads still close links, log and call back after the
// statics' destructors ran; nr_shutdown closes the links first)
std::atomic<bool> g_exiting{false};
std::mutex &g_q = *new std::mutex;  // the queue
std::deque<NrEvent> &g_events = *new std::deque<NrEvent>;
wsock_t g_wake_rx = WBAD, g_wake_tx = WBAD;
sockaddr_in g_wake_addr;

void wake_init() {
    if (g_wake_rx != WBAD) return;
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    g_wake_rx = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    g_wake_tx = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&g_wake_addr, 0, sizeof g_wake_addr);
    g_wake_addr.sin_family = AF_INET;
    g_wake_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(g_wake_rx, (sockaddr *)&g_wake_addr, sizeof g_wake_addr);
    socklen_t l = sizeof g_wake_addr;
    getsockname(g_wake_rx, (sockaddr *)&g_wake_addr, &l);
#ifdef _WIN32
    u_long one = 1;
    ioctlsocket(g_wake_rx, FIONBIO, &one);
    ioctlsocket(g_wake_tx, FIONBIO, &one);
#else
    fcntl(g_wake_rx, F_SETFL, fcntl(g_wake_rx, F_GETFL, 0) | O_NONBLOCK);
    fcntl(g_wake_tx, F_SETFL, fcntl(g_wake_tx, F_GETFL, 0) | O_NONBLOCK);
#endif
}

void push(int kind, int id, int value, const std::string *text = nullptr, const void *data = nullptr, int len = 0) {
    if (g_exiting.load(std::memory_order_relaxed)) return;
    NrEvent e = {kind, id, value, nullptr, nullptr, 0};
    if (text) e.text = strdup(text->c_str());
    if (data && len > 0) {
        e.data = (uint8_t *)malloc((size_t)len);
        if (e.data) memcpy(e.data, data, (size_t)len), e.len = len;
    }
    bool was_empty;
    {
        std::lock_guard<std::mutex> lk(g_q);
        was_empty = g_events.empty();
        if (g_events.size() < 20000) g_events.push_back(e);
        else { free(e.text), free(e.data); return; }  // (coop_net.cpp's thread stuck: drop rather than grow)
    }
    if (was_empty) {
        char b = 1;
        sendto(g_wake_tx, &b, 1, 0, (sockaddr *)&g_wake_addr, sizeof g_wake_addr);
    }
}

// the library's warnings and errors, with addresses taken out: a run of digits and dots with three dots (IPv4), or of
// hex digits, dots and colons with two colons and four hex digits (IPv6), with or without a port
void scrub(char *s) {
    for (char *p = s; *p;) {
        char *q = p;
        int dots = 0, colons = 0, hex = 0, nondigit = 0;
        while (*q && (isxdigit((unsigned char)*q) || *q == '.' || *q == ':')) {
            dots += *q == '.', colons += *q == ':', hex += isxdigit((unsigned char)*q) != 0;
            nondigit += isxdigit((unsigned char)*q) && !isdigit((unsigned char)*q);
            q++;
        }
        bool v4 = dots >= 3 && !nondigit, v6 = colons >= 2 && hex >= 4;
        if (q > p && (v4 || v6)) {
            static const char rep[] = "<address>";
            size_t rest = strlen(q);
            if ((size_t)(q - p) >= sizeof rep - 1) {
                memcpy(p, rep, sizeof rep - 1);
                memmove(p + sizeof rep - 1, q, rest + 1);
            } else memset(p, '*', (size_t)(q - p));  // (shorter than the replacement: masked in place)
            p += (size_t)(q - p) >= sizeof rep - 1 ? sizeof rep - 1 : (size_t)(q - p);
        } else p = q > p ? q : p + 1;
    }
}
void on_log(rtc::LogLevel level, std::string message) {
    if (g_exiting.load(std::memory_order_relaxed)) return;
    static std::mutex &m = *new std::mutex;
    static int n;
    static std::map<std::string, int> &seen = *new std::map<std::string, int>;  // (each message twice at most: Direct
                                             // first's relay refuses permissions for local addresses again and again -
                                             // harmless, the direct path is used)
    std::lock_guard<std::mutex> lk(m);
    if (n >= 200) return;  // (capped: a broken link can repeat itself)
    std::string s = message.substr(0, 300);
    std::vector<char> b(s.begin(), s.end());
    b.push_back(0);
    scrub(b.data());
    int k = ++seen[std::string(b.data())];
    if (k > 2 || seen.size() > 500) return;
    n++;
    rt::logf("coop", "webrtc %s: %s%s", level <= rtc::LogLevel::Error ? "error" : "warning", b.data(),
           k == 2 ? " (again: not logged after this)" : n == 200 ? " (no more of these)" : "");
}

// The system's trusted roots for wss:// - PEM text, or a bundle file's path; empty: none found (the service then
// can't be reached, rather than reached unverified)
std::string g_roots;
std::once_flag g_roots_once;
void roots_load() {
#ifdef _WIN32
    HCERTSTORE st = CertOpenSystemStoreW(0, L"ROOT");
    if (!st) return;
    for (PCCERT_CONTEXT c = nullptr; (c = CertEnumCertificatesInStore(st, c));) {
        DWORD n = 0;
        if (!CryptBinaryToStringA(c->pbCertEncoded, c->cbCertEncoded, CRYPT_STRING_BASE64HEADER, nullptr, &n)) continue;
        std::string pem(n, '\0');
        if (CryptBinaryToStringA(c->pbCertEncoded, c->cbCertEncoded, CRYPT_STRING_BASE64HEADER, &pem[0], &n))
            g_roots.append(pem.c_str());
    }
    CertCloseStore(st, 0);
#elif defined(__ANDROID__)
    DIR *d = opendir("/system/etc/security/cacerts");  // (one PEM file per root)
    for (struct dirent *e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        std::string path = std::string("/system/etc/security/cacerts/") + e->d_name;
        FILE *f = fopen(path.c_str(), "rb");
        if (!f) continue;
        char buf[16384];
        size_t k = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        buf[k] = 0;
        const char *b = strstr(buf, "-----BEGIN CERTIFICATE-----"), *x = b ? strstr(b, "-----END CERTIFICATE-----") : nullptr;
        if (b && x) g_roots.append(b, (size_t)(x - b) + 25).append("\n");
    }
    if (d) closedir(d);
#else
    static const char *const files[] = {
        "/etc/ssl/certs/ca-certificates.crt",  // Debian, Ubuntu, Arch, SteamOS
        "/etc/pki/tls/certs/ca-bundle.crt",    // Fedora, RHEL
        "/etc/ssl/ca-bundle.pem",              // openSUSE
        "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",
        "/etc/ssl/cert.pem",                   // macOS, Alpine, BSDs
    };
    for (const char *f : files) {
        FILE *t = fopen(f, "rb");
        if (t) { fclose(t); g_roots = f; break; }
    }
#endif
}

struct Pc {
    std::shared_ptr<rtc::PeerConnection> pc;
    std::shared_ptr<rtc::DataChannel> ch[2];
};
std::mutex &g_h = *new std::mutex;  // the handles
std::map<int, std::shared_ptr<rtc::WebSocket>> &g_ws = *new std::map<int, std::shared_ptr<rtc::WebSocket>>;
std::map<int, Pc> &g_pc = *new std::map<int, Pc>;
int g_next = 1;

void init_once() {
    static std::once_flag f;
    std::call_once(f, [] {
        wake_init();
        rtc::InitLogger(rtc::LogLevel::Warning, on_log);
    });
}

void channel_hook(int id, int which, const std::shared_ptr<rtc::DataChannel> &dc) {
    dc->onOpen([id, which] { push(NR_CH_OPEN, id, which); });
    dc->onClosed([id, which] { push(NR_CH_CLOSED, id, which); });
    dc->onMessage([id, which](rtc::message_variant m) {
        if (auto *b = std::get_if<rtc::binary>(&m)) push(NR_CH_MSG, id, which, nullptr, b->data(), (int)b->size());
    });
}

}  // namespace

extern "C" {
bool nr_available(void) { return true; }

int nr_ws_open(const char *url) {
    init_once();
    std::call_once(g_roots_once, roots_load);
    if (g_roots.empty()) {
        static int told;
        if (!told++) rt::logf("coop", "no trusted root certificates found on this system: the room service can't be reached");
        return 0;
    }
    rtc::WebSocket::Configuration cfg;
    cfg.caCertificatePemFile = g_roots;
    cfg.connectionTimeout = std::chrono::milliseconds(10000);
    cfg.pingInterval = std::chrono::milliseconds(20000);
    std::shared_ptr<rtc::WebSocket> ws;
    try {
        ws = std::make_shared<rtc::WebSocket>(cfg);
    } catch (const std::exception &e) {
        rt::logf("coop", "can't make the room service's socket: %s", e.what());
        return 0;
    }
    int id;
    {
        std::lock_guard<std::mutex> lk(g_h);
        id = g_next++;
        g_ws[id] = ws;
    }
    ws->onOpen([id] { push(NR_WS_OPEN, id, 0); });
    ws->onClosed([id] { push(NR_WS_CLOSED, id, 0); });
    ws->onError([id](std::string err) {
        std::vector<char> b(err.begin(), err.end());
        b.push_back(0);
        scrub(b.data());
        std::string s(b.data());
        push(NR_WS_CLOSED, id, 1, &s);
    });
    ws->onMessage([id](rtc::message_variant m) {
        if (auto *s = std::get_if<std::string>(&m)) push(NR_WS_TEXT, id, 0, s);
    });
    try {
        ws->open(url);
    } catch (const std::exception &e) {
        rt::logf("coop", "can't open the room service's socket: %s", e.what());
        std::lock_guard<std::mutex> lk(g_h);
        g_ws.erase(id);
        return 0;
    }
    return id;
}

bool nr_ws_send(int id, const char *text) {
    std::shared_ptr<rtc::WebSocket> ws;
    {
        std::lock_guard<std::mutex> lk(g_h);
        auto it = g_ws.find(id);
        if (it == g_ws.end()) return false;
        ws = it->second;
    }
    try {
        return ws->isOpen() && ws->send(std::string(text));
    } catch (...) {
        return false;
    }
}

void nr_ws_close(int id) {
    std::shared_ptr<rtc::WebSocket> ws;
    {
        std::lock_guard<std::mutex> lk(g_h);
        auto it = g_ws.find(id);
        if (it == g_ws.end()) return;
        ws = it->second;
        g_ws.erase(it);
    }
    try {
        ws->resetCallbacks();
        ws->close();
    } catch (...) {
    }
}

// "turn:host:port?transport=udp" / "stun:host:port": UDP only (libjuice relays over UDP)
static bool ice_server(const NrIce &s, std::vector<rtc::IceServer> &out) {
    const char *u = s.url;
    bool turn = !strncmp(u, "turn:", 5), stun = !strncmp(u, "stun:", 5);
    if (!turn && !stun) return false;  // (turns: TLS - not with libjuice)
    const char *transport = strstr(u, "transport=");
    if (transport && strncmp(transport + 10, "udp", 3)) return false;
    std::string hp(u + 5, strcspn(u + 5, "?"));
    size_t colon = hp.rfind(':');
    std::string host = colon == std::string::npos ? hp : hp.substr(0, colon);
    uint16_t port = colon == std::string::npos ? 3478 : (uint16_t)atoi(hp.c_str() + colon + 1);
    if (host.empty() || !port) return false;
    try {
        if (turn) out.emplace_back(host, port, std::string(s.user), std::string(s.pass), rtc::IceServer::RelayType::TurnUdp);
        else out.emplace_back(host, port);
    } catch (...) {
        return false;
    }
    return true;
}

int nr_pc_new(const NrIce *ice, int nice, bool relay_only, bool offerer) {
    init_once();
    rtc::Configuration cfg;
    for (int i = 0; i < nice; i++) ice_server(ice[i], cfg.iceServers);
    cfg.iceTransportPolicy = relay_only ? rtc::TransportPolicy::Relay : rtc::TransportPolicy::All;
    std::shared_ptr<rtc::PeerConnection> pc;
    try {
        pc = std::make_shared<rtc::PeerConnection>(cfg);
    } catch (const std::exception &e) {
        rt::logf("coop", "can't make a connection: %s", e.what());
        return 0;
    }
    int id;
    {
        std::lock_guard<std::mutex> lk(g_h);
        id = g_next++;
        g_pc[id].pc = pc;
    }
    pc->onLocalDescription([id](rtc::Description d) {
        std::string s = d.typeString() + "\n" + std::string(d);
        push(NR_PC_DESC, id, 0, &s);
    });
    pc->onLocalCandidate([id](rtc::Candidate c) {
        std::string s = c.mid() + "\n" + std::string(c);
        push(NR_PC_CAND, id, 0, &s);
    });
    pc->onStateChange([id](rtc::PeerConnection::State st) { push(NR_PC_STATE, id, (int)st); });
    pc->onDataChannel([id](std::shared_ptr<rtc::DataChannel> dc) {
        int which = dc->label() == "play" ? 1 : dc->label() == "ctrl" ? 0 : -1;
        if (which < 0) { dc->close(); return; }
        {
            std::lock_guard<std::mutex> lk(g_h);
            auto it = g_pc.find(id);
            if (it == g_pc.end()) return;
            it->second.ch[which] = dc;
        }
        channel_hook(id, which, dc);
        if (dc->isOpen()) push(NR_CH_OPEN, id, which);
    });
    if (offerer) {
        try {
            rtc::DataChannelInit ctrl, play;
            play.reliability.unordered = true;
            play.reliability.maxRetransmits = 0u;
            auto c0 = pc->createDataChannel("ctrl", ctrl);
            auto c1 = pc->createDataChannel("play", play);
            {
                std::lock_guard<std::mutex> lk(g_h);
                g_pc[id].ch[0] = c0, g_pc[id].ch[1] = c1;
            }
            channel_hook(id, 0, c0);
            channel_hook(id, 1, c1);
        } catch (const std::exception &e) {
            rt::logf("coop", "can't make the channels: %s", e.what());
            nr_pc_close(id);
            return 0;
        }
    }
    return id;
}

static std::shared_ptr<rtc::PeerConnection> pc_get(int id, std::shared_ptr<rtc::DataChannel> *ch = nullptr, int which = 0) {
    std::lock_guard<std::mutex> lk(g_h);
    auto it = g_pc.find(id);
    if (it == g_pc.end()) return nullptr;
    if (ch) *ch = it->second.ch[which & 1];
    return it->second.pc;
}

void nr_pc_remote(int id, const char *type, const char *sdp) {
    auto pc = pc_get(id);
    if (!pc) return;
    try {
        pc->setRemoteDescription(rtc::Description(std::string(sdp), std::string(type)));
    } catch (const std::exception &e) {
        rt::logf("coop", "the other side's connection description was refused: %s", e.what());
    }
}

void nr_pc_candidate(int id, const char *mid, const char *cand) {
    auto pc = pc_get(id);
    if (!pc) return;
    try {
        pc->addRemoteCandidate(rtc::Candidate(std::string(cand), std::string(mid)));
    } catch (...) {  // (one candidate the library can't use: the others still can)
    }
}

bool nr_pc_send(int id, int which, const void *d, int n) {
    std::shared_ptr<rtc::DataChannel> ch;
    if (!pc_get(id, &ch, which) || !ch) return false;
    try {
        if (!ch->isOpen()) return false;
        ch->send((const std::byte *)d, (size_t)n);  // (its false: queued, not sent at once; a refusal throws)
        return true;
    } catch (...) {
        return false;
    }
}

void nr_pc_close(int id) {
    Pc p;
    {
        std::lock_guard<std::mutex> lk(g_h);
        auto it = g_pc.find(id);
        if (it == g_pc.end()) return;
        p = it->second;
        g_pc.erase(it);
    }
    try {
        for (auto &c : p.ch)
            if (c) c->resetCallbacks(), c->close();
        p.pc->resetCallbacks();
        p.pc->close();
    } catch (...) {
    }
}

void nr_pc_route(int id, char *out, size_t n, int *rtt_ms) {
    if (n) out[0] = 0;
    if (rtt_ms) *rtt_ms = -1;
    auto pc = pc_get(id);
    if (!pc) return;
    try {
        rtc::Candidate l, r;
        if (pc->getSelectedCandidatePair(&l, &r)) {
            bool relayed = l.type() == rtc::Candidate::Type::Relayed || r.type() == rtc::Candidate::Type::Relayed;
            snprintf(out, n, "%s", relayed ? "relay" : "direct");
        }
        if (rtt_ms) {
            auto t = pc->rtt();
            if (t) *rtt_ms = (int)t->count();
        }
    } catch (...) {
    }
}

bool nr_next(NrEvent *ev) {
    std::lock_guard<std::mutex> lk(g_q);
    if (g_events.empty()) return false;
    *ev = g_events.front();
    g_events.pop_front();
    return true;
}

intptr_t nr_wake_socket(void) {
    init_once();
    return (intptr_t)g_wake_rx;
}

void nr_wake_drain(void) {
    char b[256];
    while (g_wake_rx != WBAD && recv(g_wake_rx, b, sizeof b, 0) > 0) {
    }
}
// The program's end (main.cpp quit): the callbacks stop, and the open links and the room's socket are closed while everything
// they use still exists (the other players see this one leave)
void nr_shutdown(void) {
    if (g_exiting.exchange(true)) return;
    std::vector<std::shared_ptr<rtc::PeerConnection>> pcs;
    std::vector<std::shared_ptr<rtc::WebSocket>> wss;
    {
        std::lock_guard<std::mutex> lk(g_h);
        for (auto &kv : g_pc) if (kv.second.pc) pcs.push_back(kv.second.pc);
        for (auto &kv : g_ws) if (kv.second) wss.push_back(kv.second);
    }
    for (auto &pc : pcs) try { pc->close(); } catch (...) {}
    for (auto &ws : wss) try { ws->close(); } catch (...) {}
}

}  // extern "C"
#endif
