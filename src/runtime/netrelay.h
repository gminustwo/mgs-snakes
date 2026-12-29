// Online co-op's WebRTC side (netrelay.cpp, libdatachannel; shared with the gminustwo ports): the room service's
// WebSocket and a WebRTC peer connection, for coop_net.cpp. Every handle is a small number (0: none); what happens on
// them - a socket opened or closed, a message, a connection's own description and candidates to pass on, a channel
// open - comes back as events, taken from one queue by coop_net.cpp's thread (never a callback into it: the
// library's threads touch only the queue, so they never wait on the game's locks).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    NR_WS_OPEN = 1,  // the room service's socket is up
    NR_WS_TEXT,      // a message from the service (text: JSON)
    NR_WS_CLOSED,    // the socket is gone (text: why, when known)
    NR_PC_DESC,      // a connection's own offer or answer, to pass on (text: "offer\n<sdp>" / "answer\n<sdp>")
    NR_PC_CAND,      // one of its candidates, to pass on (text: "<mid>\n<candidate>")
    NR_PC_STATE,     // its state: value 1 connecting, 2 connected, 3 disconnected, 4 failed, 5 closed
    NR_CH_OPEN,      // a channel is open: value 0 "ctrl" (reliable, in order), 1 "play" (unordered, no resends)
    NR_CH_CLOSED,    // a channel closed (value: which)
    NR_CH_MSG,       // a message on a channel (value: which; data, len)
};
typedef struct {
    int kind, id, value;
    char *text;      // (malloc'd; the caller frees text and data)
    uint8_t *data;
    int len;
} NrEvent;

bool nr_available(void);                        // built with the library
int nr_ws_open(const char *url);                // a WebSocket (wss: the system's trusted roots verify it)
bool nr_ws_send(int ws, const char *text);
void nr_ws_close(int ws);
// A peer connection. ice: "stun:host:port" / "turn:host:port" URLs with a username and credential for TURN;
// relay_only: only relayed candidates (no address of this PC leaves it but to the relay); offerer: this side makes
// the channels and the offer (the joining player), else it answers.
typedef struct { char url[160], user[256], pass[256]; } NrIce;
int nr_pc_new(const NrIce *ice, int nice, bool relay_only, bool offerer);
void nr_pc_remote(int pc, const char *type, const char *sdp);
void nr_pc_candidate(int pc, const char *mid, const char *cand);
bool nr_pc_send(int pc, int chan, const void *d, int n);
void nr_pc_close(int pc);
// the connection's route, for the log: "relay" / "direct" (and the round trip, -1 when unknown); "" before one exists
void nr_pc_route(int pc, char *out, size_t n, int *rtt_ms);
bool nr_next(NrEvent *ev);                      // one event (false: none)
intptr_t nr_wake_socket(void);                  // readable while events wait (for coop_net.cpp's select)
void nr_wake_drain(void);
void nr_shutdown(void);                         // the program's end: links closed, no more events

#ifdef __cplusplus
}
#endif
