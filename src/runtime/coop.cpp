// Online co-op for two (coop.h).
//
// Each player runs their own game; the two are never in step, they only tell each other what matters (coop_net.h):
//
// - Snake. Each frame a player's game sends where its Snake is and how he stands (the drawn body's root and the turn of
//   each of its 21 bones, as the game had just posed it) and what hangs on his body (the weapon in his hands). The other
//   game has an actor of the port's own for him: a body made by the game's own functions, posed by its ObjectPose from
//   those turns, lit where it stands, with a mark on the radar. It has nothing the enemies could hit or see.
// - Guards. Both games make the same guards from the same script. Of each one, one of the two games is the one that
//   thinks: the nearer player's, since a guard only knows the Snake of his own game. The other game shows him as the
//   first one tells it (his frame without his thinking), sends every hit he takes there, and gives him back when its own
//   player is the nearer one. His alarm travels with him, so the alert is one for both.
// - Everything else that can be hit (bosses, cameras, crates): both games have their own, a hit in one counts in both.
// - The story. A stage's script acts when Snake enters or leaves a box of the map (the event traps): what a trap of one
//   player's game runs, the other's runs too. Weapons and items found go to both. A change of the stage takes both along:
//   the one who leaves sends the state of the play (the status record and the script's variables), and what is the
//   player's own (life, ammunition, what he holds) stays his. One who joins starts where the host's last checkpoint is.
// - Falling. At the end of his life a player is down for ten seconds, unseen and beside the partner, and gets up again
//   there; when both are down, both die.
//
// Tests: R2_COOP_TEST=host|join (at the start, by itself; the code through R2_COOP_CODE_FILE), R2_COOP_LOG=1 (what
// goes on, more of it), R2_TRAP_LOG=1 (each trap that runs, also without co-op).
#include "coop.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "characters.h"
#include "code_patch.h"
#include "coop_net.h"
#include "discord.h"
#include "runtime.h"
#include "settings.h"

namespace rt {
std::string stageName(const char* sym);      // hle_game.cpp
const char* stageKind(const std::string& n);
}  // namespace rt

namespace rt::coop {
namespace {

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool verbose() {
    static const bool on = getenv("R2_COOP_LOG") != nullptr;
    return on;
}
u32 sym(const char* name) {
    const u32 a = gameSym(name);
    if (!a) fatal("co-op: %s is not known in this release of the game", name);
    return a;
}
#define SYM(name) ([]() -> u32 { static const u32 a = sym(name); return a; }())
#define FN(name) ([]() -> GuestFn { static const GuestFn f = lookupFn(sym(name)); return f; }())
float rdF(u32 a) { return bflt(rd32(a)); }
void wrF(u32 a, float v) { wr32(a, fbits(v)); }
bool heap(u32 p) { return p >= 0x80000000u && p < 0x80000000u + kMem1Mapped; }

// What a call into the game may change of the registers, put back (the port's hooks run in the middle of its code)
struct KeepRegisters {
    Ctx& c;
    u32 r[13], lr, ctr;
    double f[14], ps[14];
    u8 cr[8];
    explicit KeepRegisters(Ctx& ctx) : c(ctx), lr(ctx.lr), ctr(ctx.ctr) {
        memcpy(r, c.r, sizeof r), memcpy(f, c.f, sizeof f), memcpy(ps, c.ps1, sizeof ps), memcpy(cr, c.cr, sizeof cr);
    }
    ~KeepRegisters() {
        memcpy(c.r, r, sizeof r), memcpy(c.f, f, sizeof f), memcpy(c.ps1, ps, sizeof ps), memcpy(c.cr, cr, sizeof cr);
        c.lr = lr, c.ctr = ctr;
    }
};
// Room on the game's stack for what a call is given
struct StackRoom {
    Ctx& c;
    u32 sp, at;
    StackRoom(Ctx& ctx, u32 bytes) : c(ctx), sp(ctx.r[1]) {
        at = (sp - bytes - 0x20) & ~31u;
        for (u32 i = 0; i < bytes; i += 4) wr32(at + i, 0);
        wr32(at - 0x20, sp);
        c.r[1] = at - 0x20;
    }
    ~StackRoom() { c.r[1] = sp; }
};

// ---- messages ----
struct Out {
    std::string s;
    template <class T> Out& operator<<(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        s.append(reinterpret_cast<const char*>(&v), sizeof v);
        return *this;
    }
    Out& text(const std::string& t) { return *this << u8(std::min<size_t>(t.size(), 255)), s.append(t, 0, 255), *this; }
};
struct In {
    const std::string& s;
    size_t at = 0;
    bool bad = false;
    template <class T> T get() {
        T v{};
        if (at + sizeof v > s.size()) return bad = true, v;
        memcpy(&v, s.data() + at, sizeof v), at += sizeof v;
        return v;
    }
    std::string text() {
        const size_t n = get<u8>();
        if (at + n > s.size()) return bad = true, std::string();
        at += n;
        return s.substr(at - n, n);
    }
};

// ---- a body's pose ----
constexpr int kBones = 21;
struct Quat {
    float v[4] = {0, 0, 0, 1};
};
struct Pose {
    float root[3] = {};
    Quat turn;           // the root's
    Quat bone[kBones];
};
struct PackedPose {  // (188 bytes)
    float root[3];
    s16 turn[4], bone[kBones][4];
};
void packQuat(const Quat& q, s16* to) {
    for (int i = 0; i < 4; i++) to[i] = s16(std::lround(std::clamp(q.v[i], -1.f, 1.f) * 32767.f));
}
Quat unpackQuat(const s16* from) {
    Quat q;
    float n = 0;
    for (int i = 0; i < 4; i++) q.v[i] = float(from[i]) / 32767.f, n += q.v[i] * q.v[i];
    if (n < 0.01f) return Quat{};
    n = 1.f / std::sqrt(n);
    for (float& x : q.v) x *= n;
    return q;
}
PackedPose pack(const Pose& p) {
    PackedPose o;
    memcpy(o.root, p.root, sizeof o.root);
    packQuat(p.turn, o.turn);
    for (int b = 0; b < kBones; b++) packQuat(p.bone[b], o.bone[b]);
    return o;
}
bool unpack(const PackedPose& p, Pose& o) {
    for (int i = 0; i < 3; i++) {
        if (!std::isfinite(p.root[i]) || std::fabs(p.root[i]) > 1e7f) return false;
        o.root[i] = p.root[i];
    }
    o.turn = unpackQuat(p.turn);
    for (int b = 0; b < kBones; b++) o.bone[b] = unpackQuat(p.bone[b]);
    return true;
}
Quat mix(const Quat& a, const Quat& b, float t) {
    float dot = 0;
    for (int i = 0; i < 4; i++) dot += a.v[i] * b.v[i];
    const float sign = dot < 0 ? -1.f : 1.f;
    Quat q;
    float n = 0;
    for (int i = 0; i < 4; i++) q.v[i] = a.v[i] * (1 - t) + b.v[i] * sign * t, n += q.v[i] * q.v[i];
    if (n < 1e-6f) return b;
    n = 1.f / std::sqrt(n);
    for (float& x : q.v) x *= n;
    return q;
}
Pose mix(const Pose& a, const Pose& b, float t) {
    Pose o;
    float apart = 0;
    for (int i = 0; i < 3; i++) apart += (b.root[i] - a.root[i]) * (b.root[i] - a.root[i]);
    if (apart > 3000.f * 3000.f) t = 1;  // (put somewhere else, not walked there)
    for (int i = 0; i < 3; i++) o.root[i] = a.root[i] + (b.root[i] - a.root[i]) * t;
    o.turn = mix(a.turn, b.turn, t);
    for (int i = 0; i < kBones; i++) o.bone[i] = mix(a.bone[i], b.bone[i], t);
    return o;
}
// An object's matrix (rows: its axes, then its place) as a place and a turn, and back
Quat turnOf(u32 m) {
    float r[3][3];
    for (u32 i = 0; i < 3; i++)
        for (u32 j = 0; j < 3; j++) r[i][j] = rdF(m + i * 16 + j * 4);
    Quat q;
    const float tr = r[0][0] + r[1][1] + r[2][2];
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.f) * 2.f;
        q.v[3] = s / 4, q.v[0] = (r[1][2] - r[2][1]) / s, q.v[1] = (r[2][0] - r[0][2]) / s, q.v[2] = (r[0][1] - r[1][0]) / s;
    } else {
        const int i = r[0][0] > r[1][1] ? (r[0][0] > r[2][2] ? 0 : 2) : (r[1][1] > r[2][2] ? 1 : 2), j = (i + 1) % 3, k = (i + 2) % 3;
        const float s = std::sqrt(std::max(1e-6f, 1.f + r[i][i] - r[j][j] - r[k][k])) * 2.f;
        q.v[i] = s / 4, q.v[j] = (r[i][j] + r[j][i]) / s, q.v[k] = (r[i][k] + r[k][i]) / s, q.v[3] = (r[j][k] - r[k][j]) / s;
    }
    return q;
}
void matrixTo(u32 m, const Quat& q, const float* at) {
    const float x = q.v[0], y = q.v[1], z = q.v[2], w = q.v[3];
    const float r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
                           {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
                           {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}};
    for (u32 i = 0; i < 3; i++) {
        for (u32 j = 0; j < 3; j++) wrF(m + i * 16 + j * 4, r[i][j]);
        wrF(m + i * 16 + 12, 0.f);
        wrF(m + 48 + i * 4, at[i]);
    }
    wrF(m + 60, 1.f);
}
constexpr u32 kObjMatrix = 4, kObjParent = 0x44, kObjModel = 0x48, kObjNext = 0x4C, kObjFlags = 0x50, kObjPartCount = 0x5C, kObjLights = 0x9C,
              kObjParts = 0x1BC, kPartSize = 0x144, kPartFlags = 0xC0;
constexpr u32 kMotionPose = 0x34;
void readPose(u32 motion, u32 object, Pose& p) {
    for (u32 i = 0; i < 3; i++) p.root[i] = rdF(object + kObjMatrix + 48 + i * 4);
    p.turn = turnOf(object + kObjMatrix);
    const u32 turns = rd32(motion + kMotionPose);
    for (u32 b = 0; b < kBones; b++)
        for (u32 i = 0; i < 4; i++) p.bone[b].v[i] = rdF(turns + b * 16 + i * 4);
}
void writePose(u32 motion, u32 object, const Pose& p) {
    matrixTo(object + kObjMatrix, p.turn, p.root);
    const u32 turns = rd32(motion + kMotionPose);
    for (u32 b = 0; b < kBones; b++)
        for (u32 i = 0; i < 4; i++) wrF(turns + b * 16 + i * 4, p.bone[b].v[i]);
}

// What the other game sent of one body, played a little late so that it moves evenly
struct Track {
    std::deque<std::pair<double, Pose>> poses;  // by the sender's clock
    void add(double t, const Pose& p) {
        if (!poses.empty() && t <= poses.back().first) return;
        poses.push_back({t, p});
        while (poses.size() > 32) poses.pop_front();
    }
    bool at(double t, Pose& out) {
        if (poses.empty()) return false;
        while (poses.size() > 2 && poses[1].first <= t) poses.pop_front();
        if (poses.size() == 1 || t <= poses[0].first) return out = poses[0].second, true;
        const double span = poses[1].first - poses[0].first;
        out = mix(poses[0].second, poses[1].second, float(std::clamp((t - poses[0].first) / span, 0.0, 1.0)));
        return true;
    }
};

// ---- the session ----
constexpr int kProtocol = 1;
constexpr double kDelay = 0.06;     // seconds the partner's bodies are shown late
constexpr double kFresh = 1.0;      // a guard without word from the partner's game for so long is this game's again
constexpr double kDownTime = 10.0;  // seconds a player stays down

struct Hung {  // what hangs on the partner's body (the weapon in his hands)
    u32 model = 0;
    u8 part = 0, shown = 0;
};
struct Partner {
    std::string name;
    int character = 0;
    u32 stage = 0, map = 0, epoch = 0;
    double heard = 0, offset = 1e18;  // his clock to this one: the quickest message so far
    bool playing = false, down = false, busy = false, alert = false;
    int life = 0, lifeMost = 0;
    Track track;
    Pose shown;
    bool seen = false;
    std::vector<Hung> hung;
};
struct GuardKind {  // the two classes of soldiers (Game/WatcherActor.c, Game/Storm.c): the same parts at other places
    u32 size, acts, work;
    bool storm;
};
constexpr GuardKind kGuard{0x2880, 0x4F0, 0x2480, false}, kStorm{0x32C0, 0x2D0, 0x2E70, true};
struct Guard {
    const GuardKind* kind = nullptr;
    u32 self = 0, key = 0, acts = 0, work = 0;
    bool lies = false;      // (dead: the body that lies there is another actor)
    bool partners = false;  // the partner's game thinks for him
    bool puppet = false;    // and so he was moved in his last frame
    u16 epoch = 0;
    int nearer = 0;         // frames that the partner has been the nearer one
    double heard = 0;
    Track track;
    Pose pose;
    bool posed = false;
    int told = 0;           // (tests: how he was at the last look)
    struct State {
        float place[3], height;  // (height: of his place above his feet)
        u32 map;
        s16 yaw[2];         // his angle and the one he turns to
        s16 life, faint, tired, wake, sleep, alarm, search, lies, out, outStage;
        u32 flags[2], gunFlags, laser, lamp, workFlags;
    } state{};
};
enum How : u8 { kLeaves, kJoins, kRetries };  // why the stage changes
struct Area {
    bool valid = false;
    u8 how = kLeaves;
    u32 epoch = 0, script = 0;
    std::string record, vars;
};

bool s_joined = false;      // this game is in the host's play (the host: always)
u32 s_epoch = 0;            // counts the changes of the stage that both went through
bool s_applied = false;     // the change of the stage now going on is the partner's
Area s_area;                // to go to
unsigned s_partnerNumber = 0;
bool s_wasLinked = false;
Partner s_partner;
Pose s_mine;
bool s_minePosed = false;
std::vector<Hung> s_myHung;
std::map<u32, Guard> s_guards;       // by the guard's address
std::map<u32, u32> s_guardOfObject;  // his drawn body's address -> his
u32 s_actor = 0;             // the port's own actor in this stage: the partner's body
int s_actorCharacter = -1;
u32 s_actorMap = 0;
std::vector<u32> s_hungModels;
bool s_replay = false;       // what is done now is the partner's: not told again
bool s_replayTrap = false;   // a trap's script that the partner's Snake set off
std::map<u32, int> s_inside; // the boxes this Snake is in, by the event traps that he set off
double s_downUntil = 0;      // 0: not down
bool s_downHidden = false;
bool s_dies = false;         // both are down: this one dies as the game has it
std::vector<int> s_had;      // weapons and items at the last look
u32 s_sent = 0;
int s_alarmFrames = 0;       // the partner's alert just began: this game's guards are told
int s_phase = 0;
std::mutex s_overlayLock;
Overlay s_overlay;

constexpr u32 kActorSize = 0x480;
// The actor's memory, after the game's own part
constexpr u32 kAcBody = 0x30, kAcLight = 0x60, kAcMark = 0xE0, kAcPlace = 0x110, kAcMotion = 0x120, kAcLayer = 0x1C0, kAcData = 0x230, kAcPose = 0x260,
              kAcHung = 0x3B0;  // up to four bodies of 0x2C
constexpr u32 kMostHung = 4, kBodySize = 0x2C;

std::string area() {
    const std::string a = stageName("StageSlotA");
    return a.empty() ? stageName("StageSlotB") : a;
}
bool ofThePlay(const std::string& stage) { return !stage.empty() && stage != "init" && stage != "demo50a" && stage.compare(0, 2, "n_") != 0; }
bool stageRuns() { return rd32(SYM("MainTask") + 0x20) == 1 && s32(rd32(SYM("MainTask") + 0x24)) <= 0 && rd32(SYM("StageLoadFlags")) == 0; }
u32 snake() {
    const u32 s = rd32(SYM("SnakeSelfPtr"));
    return heap(s) && heap(rd32(SYM("SnakeControlPtr"))) ? s : 0;
}
bool inPlay() { return stageRuns() && snake() && !strcmp(stageKind(area()), "in play"); }
u32 hashOf(const std::string& s) {
    u32 h = 2166136261u;
    for (const char c : s) h = (h ^ u8(c)) * 16777619u;
    return h;
}
bool linked() { return coopnet::linked(); }
double partnerTime() { return now() - s_partner.offset - kDelay; }

void sayHello() {
    const int as = chars::available(settings::get().playAs) ? settings::get().playAs : 0;
    Out o;
    o << 'H' << u8(kProtocol) << u8(coopnet::hosting()) << s32(as < chars::kCount ? as : 0);
    o.text(settings::get().coopName);
    o.text(chars::get(as).key);  // (since 2.0.1: a mod's character has no number of the other's)
    coopnet::say(o.s);
}

// ---- the state of the play ----
// The player's own in the status record (USA offsets): kept through the partner's change of the stage
constexpr u32 kAmmo = 0x2D4, kWeapons = 36, kItems = 48, kItemsAt = 0x364;
struct Span { u32 from, size; };
constexpr Span kOwn[] = {{0x11E, 0x20}, {0x144, 0x14}, {0x15E, 2}, {0x160, 4}, {0x168, 8}};  // (the first: life and air; then counts)
std::string bytesAt(u32 at, u32 size) {
    std::string s(size, '\0');
    for (u32 i = 0; i < size; i++) s[i] = char(rd8(at + i));
    return s;
}
void bytesTo(u32 at, const std::string& s) {
    for (u32 i = 0; i < s.size(); i++) wr8(at + i, u8(s[i]));
}
u32 recordSize() { return SYM("StageSlotB") - SYM("StageSlotA"); }
constexpr u32 kVarsSize = 0x1C00;
u32 inRecord(u32 usa) { return statusField(usa) - statusField(0); }

std::string packed(const std::string& s) {
    uLongf n = compressBound(uLong(s.size()));
    std::string o(n, '\0');
    if (compress2(reinterpret_cast<Bytef*>(o.data()), &n, reinterpret_cast<const Bytef*>(s.data()), uLong(s.size()), 6) != Z_OK) return "";
    o.resize(n);
    return o;
}
bool unpacked(const std::string& s, u32 size, std::string& out) {
    out.assign(size, '\0');
    uLongf n = size;
    return uncompress(reinterpret_cast<Bytef*>(out.data()), &n, reinterpret_cast<const Bytef*>(s.data()), uLong(s.size())) == Z_OK && n == size;
}
// The stage this game has just gone to (or, for one who joins, the last checkpoint), with the state of the play
void tellArea(u8 how) {
    const bool joining = how == kJoins;
    const u32 table = SYM("StageSlotTable");
    const u32 record = rd32(table + (joining ? 4 : 0)), vars = rd32(table + (joining ? 12 : 8));
    if (!record || !vars) return;
    Out o;
    const std::string body = packed(bytesAt(record, recordSize()) + bytesAt(vars, kVarsSize));
    o << 'A' << how << s_epoch << rd32(SYM("ScriptFileName")) << u32(recordSize());
    o.s += body;
    coopnet::say(o.s);
    logf("coop", "%s: the stage \"%s\" and the state of the play sent (%zu bytes, change %u)", how == kJoins ? "the partner joins" : how == kRetries ? "from the checkpoint again" : "change of the stage",
         area().c_str(), body.size(), s_epoch);
}
void hearArea(In& in) {
    Area a;
    a.how = in.get<u8>();
    a.epoch = in.get<u32>(), a.script = in.get<u32>();
    const u32 size = in.get<u32>();
    std::string both;
    if (in.bad || size != recordSize() || !unpacked(in.s.substr(in.at), size + kVarsSize, both)) {
        logf("coop", "the partner's state of the play cannot be read");
        return;
    }
    a.record = both.substr(0, size), a.vars = both.substr(size);
    const std::string stage(a.record.c_str() + 0x30);
    if (!ofThePlay(stage) || stage.size() > 16 || stage.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos) {
        logf("coop", "the partner's state of the play names no stage");
        return;
    }
    if (a.how != kJoins && s_joined && a.epoch <= s_epoch) {
        // both left at the same time: the same way, or the host's way
        if (coopnet::hosting() || stage == area()) {
            logf("coop", "the partner went to \"%s\" at the same time", stage.c_str());
            return;
        }
    }
    a.valid = true;
    s_area = std::move(a);
}
void goToArea(Ctx& c) {
    Area a = std::move(s_area);
    s_area = Area{};
    const u32 table = SYM("StageSlotTable"), record = rd32(table);
    if (!record) return;
    std::string mine = bytesAt(record, recordSize());
    if (a.how == kRetries) {  // (this player's own life and ammunition: as they were at the checkpoint; the counts go on)
        std::string saved = bytesAt(rd32(table + 4), recordSize());
        for (size_t i = 1; i < std::size(kOwn); i++) saved.replace(inRecord(kOwn[i].from), kOwn[i].size, mine, inRecord(kOwn[i].from), kOwn[i].size);
        mine = std::move(saved);
    }
    const std::string stage(a.record.c_str() + 0x30), from = area();
    const bool firstTime = !s_joined;
    if (!firstTime && ofThePlay(from)) {
        for (const Span& s : kOwn) a.record.replace(inRecord(s.from), s.size, mine, inRecord(s.from), s.size);
        // what one has found the other has too; what the story takes away goes from both
        auto half = [](const std::string& s, u32 at) { return s16(u16(u8(s[at])) << 8 | u8(s[at + 1])); };
        for (u32 i = 0; i < kWeapons + kItems; i++) {
            const u32 at = inRecord(i < kWeapons ? kAmmo + i * 2 : kItemsAt + (i - kWeapons) * 2);
            if (half(a.record, at) >= 0 && half(mine, at) >= 0) a.record.replace(at, 2, mine, at, 2);
        }
    }
    const bool returns = !ofThePlay(from) || std::string(mine.c_str() + 0x20) != std::string(a.record.c_str() + 0x20);
    bytesTo(record, a.record), bytesTo(rd32(table + 4), a.record);
    bytesTo(rd32(table + 8), a.vars), bytesTo(rd32(table + 12), a.vars);
    callGame(c, FN("PlayHasStopped"), {});
    if (c.r[3]) callGame(c, FN("PlayStopForLoad"), {});
    callGame(c, FN("PauseClear"), {0x1F});
    callGame(c, FN("SoundCommandNow"), {0x1FFFF02});
    wr32(SYM("ScriptFileName"), a.script);
    wr32(SYM("StageReturns"), returns ? 1 : 0);
    wr32(SYM("StageLoadFlags"), 0x11);
    s_epoch = a.epoch, s_joined = true, s_applied = true;
    logf("coop", "to the partner's stage \"%s\" from \"%s\"%s (change %u)", stage.c_str(), from.c_str(), returns ? ", with the files that stay" : "", s_epoch);
}

// Puts someone at a place: with his feet, the part of the stage and the ground that he stands on
constexpr u32 kCoHeight = 0x34, kCoMap = 0xA0;
void putAt(Ctx& c, u32 control, const float* at, u32 map) {
    if (map && rd32(control + kCoMap) != map) callGame(c, FN("ControlSetMaps"), {control, map});
    StackRoom room(c, 0x20);
    for (u32 i = 0; i < 3; i++) wrF(room.at + i * 4, at[i]);
    wr32(room.at + 12, rd32(control + 12));
    callGame(c, FN("ControlSetPosition"), {control, room.at});
}

// ---- the partner's body ----
void endActor(Ctx& c) {
    if (!s_actor) return;
    callGame(c, FN("ActorEnd"), {s_actor});
}
void makeActor(Ctx& c) {
    const u32 control = rd32(SYM("SnakeControlPtr"));
    const u32 mapWas = rd32(SYM("CurrentMap"));
    s_actorCharacter = s_partner.character;
    int who = std::clamp(s_partner.character, 0, chars::count() - 1);
    u32 name = chars::loadPartner(c, who);
    if (!name && who) name = chars::loadPartner(c, who = 0);
    if (!name) return;
    wr32(SYM("CurrentMap"), rd32(control + 0xA0));
    callGame(c, FN("ActorNew"), {6, 0x2000, kActorSize, 0});
    const u32 self = c.r[3];
    if (!heap(self)) {
        wr32(SYM("CurrentMap"), mapWas);
        return;
    }
    for (u32 i = 0x30; i < kActorSize; i += 4) wr32(self + i, 0);
    callGame(c, FN("ActorSetFuncs"), {self, sym("CoopActorUpdate"), sym("CoopActorEnd")});
    s_actor = self;
    callGame(c, FN("BodyNew"), {self + kAcBody, name, 0x1000122});
    const u32 object = rd32(self + kAcBody);
    if (!heap(object)) {
        logf("coop", "the partner's body could not be made");
        endActor(c);
        wr32(SYM("CurrentMap"), mapWas);
        return;
    }
    callGame(c, FN("ObjectSetLighting"), {object, self + kAcLight});
    // a motion that is nothing but a pose
    wr32(self + kAcMotion + 4, self + kAcLayer), wr32(self + kAcMotion + 8, 1), wr32(self + kAcMotion + 0xC, kBones);
    wr32(self + kAcMotion + kMotionPose, self + kAcPose);
    wr32(self + kAcLayer + 8, self + kAcData), wr32(self + kAcData + 0x18, kBones);
    writePose(self + kAcMotion, object, s_partner.shown);
    for (u32 i = 0; i < 3; i++) wrF(self + kAcPlace + i * 4, s_partner.shown.root[i]);
    callGame(c, FN("RadarAdd"), {self + kAcMark, self + kAcPlace, 1, rd32(control + 0xA0)});
    chars::hangPartnerParts(c, who, self, self + kAcBody);
    s_actorMap = 0;
    s_hungModels.assign(kMostHung, 0);
    wr32(SYM("CurrentMap"), mapWas);
    logf("coop", "%s is here (%s)", s_partner.name.c_str(), chars::get(who).label);
}
void hang(Ctx& c, u32 self, u32 object) {
    for (u32 i = 0; i < kMostHung; i++) {
        const Hung h = i < s_partner.hung.size() ? s_partner.hung[i] : Hung{};
        const u32 body = self + kAcHung + i * kBodySize;
        if (h.model != s_hungModels[i]) {
            if (rd32(body)) callGame(c, FN("BodyEnd"), {body});
            wr32(body, 0);
            s_hungModels[i] = h.model;
            if (h.model) {
                callGame(c, FN("ResourceGet"), {0x0A000000 | h.model});
                if (c.r[3]) callGame(c, FN("BodyNew"), {body, h.model, 0x132});
                if (rd32(body)) callGame(c, FN("ObjectUseTextures"), {rd32(body), s_actorMap});
                if (verbose()) logf("coop", "in the partner's hands: %06X on part %d%s", h.model, h.part, rd32(body) ? "" : " (not loaded here)");
            }
        }
        const u32 o = rd32(body);
        if (!heap(o)) continue;
        wr32(o + kObjParent, h.part < rd16(object + kObjPartCount) ? object + kObjParts + h.part * kPartSize : 0);
        wr32(o + 0x64, self + kAcLight);
        for (u32 p = 0, n = rd16(o + kObjPartCount); p < n; p++) wr32(o + kObjParts + p * kPartSize + 0xD4, self + kAcLight);
        const u32 flags = rd32(o + kObjFlags);
        wr32(o + kObjFlags, h.shown && !s_partner.down ? flags & ~0x3000u : flags | 0x3000u);
    }
}
void partnerFrame(Ctx& c, u32 self) {
    const u32 object = rd32(self + kAcBody);
    if (!heap(object)) return;
    s_partner.seen = s_partner.track.at(partnerTime(), s_partner.shown);
    const bool show = s_partner.seen && !s_partner.down && together();
    const u32 flags = rd32(object + kObjFlags);
    wr32(object + kObjFlags, show ? flags & ~0x3000u : flags | 0x3000u);
    if (!s_partner.seen) return;
    const u32 mapWas = rd32(SYM("CurrentMap"));
    if (s_partner.map) wr32(SYM("CurrentMap"), s_partner.map);
    if (s_partner.map && s_partner.map != s_actorMap) {
        s_actorMap = s_partner.map;
        callGame(c, FN("ObjectUseTextures"), {object, s_actorMap});
        wr32(self + kAcMark + 0xC, s_actorMap);
        for (u32 i = 0; i < kMostHung; i++)
            if (const u32 o = rd32(self + kAcHung + i * kBodySize)) callGame(c, FN("ObjectUseTextures"), {o, s_actorMap});
    }
    writePose(self + kAcMotion, object, s_partner.shown);
    for (u32 i = 0; i < 3; i++) wrF(self + kAcPlace + i * 4, s_partner.shown.root[i]);
    wrF(self + kAcPlace + 12, 1.f);
    static const GuestFn pose = lookupOrig(sym("ObjectPose"));
    callGame(c, pose, {self + kAcMotion, object});
    callGame(c, FN("LightsAt"), {self + kAcPlace, self + kAcLight, object + kObjLights});
    hang(c, self, object);
    wr16(self + kAcMark + 4, u16(show ? rd16(self + kAcMark + 4) | 1 : rd16(self + kAcMark + 4) & ~1));
    wr32(SYM("CurrentMap"), mapWas);
}

// ---- the guards ----
constexpr u32 kGdControl = 0x30, kGdBody = 0x1C0;
constexpr u32 kGaBody = 0xF34, kGaFiles = 0xF38, kGaLife = 0xF04, kGaFaint = 0xF06, kGaTired = 0xF08, kGaWake = 0xF0A, kGaSleep = 0xF12, kGaLies = 0xF50,
              kGaFlags = 0xF80, kGaFlagsBefore = 0xF88, kGaFlags1 = 0xF90, kGaTouch = 0xF9C, kGaOut = 0xFEA, kGaScars = 0xFF4, kGaMarks = 0xFF8;
constexpr u32 kGwThinks = 0x304, kGwFlags = 0x32C, kGwAlarm = 0x25C, kGwGun = 0x374, kGwLaser = 0x36C, kGwStart = 0x2C4;
constexpr float kFarAway = 900000.f;  // (one who is dead waits at a million until his squad wants him again)
// The boxes he can be hit in: the whole of him, then the parts
bool guardTarget(u32 off) {  // (from his acts)
    auto in = [&](u32 from, u32 n) { return off >= from && off < from + n * 0xC0 && (off - from) % 0xC0 == 0; };
    return in(0x10, 1) || in(0x100, 3) || in(0x3A0, 3) || in(0x640, 8) || in(0xD40, 1);
}
Guard* guardAt(u32 inside) {
    auto it = s_guards.upper_bound(inside);
    if (it == s_guards.begin()) return nullptr;
    --it;
    return inside < it->first + it->second.kind->size ? &it->second : nullptr;
}
Guard* guardOfKey(u32 key) {
    for (auto& [self, g] : s_guards)
        if (g.key == key) return &g;
    return nullptr;
}
Guard& guardFor(u32 self, const GuardKind& kind) {
    if (auto it = s_guards.find(self); it != s_guards.end()) return it->second;
    Guard g;
    g.kind = &kind, g.self = self, g.acts = self + kind.acts, g.work = self + kind.work;
    // the same guard in both games: his name in the script and where he began
    Out o;
    o << rd32(self + kGdControl + 0x4C) << s32(std::lround(rdF(g.work + kGwStart) / 100)) << s32(std::lround(rdF(g.work + kGwStart + 8) / 100));
    g.key = hashOf(o.s);
    while (guardOfKey(g.key)) g.key++;
    g.partners = linked() && !coopnet::hosting();
    s_guardOfObject[rd32(self + kGdBody)] = self;
    if (verbose()) logf("coop", "guard %08X: at %08X, name %06X%s", g.key, self, rd32(self + kGdControl + 0x4C), kind.storm ? ", one of a team" : "");
    return s_guards.emplace(self, std::move(g)).first->second;
}
void readGuard(const Guard& g, Guard::State& s) {
    const u32 a = g.acts, w = g.work, c = g.self + kGdControl;
    for (u32 i = 0; i < 3; i++) s.place[i] = rdF(c + i * 4);
    s.height = rdF(c + kCoHeight), s.map = rd32(c + kCoMap);
    s.yaw[0] = s16(rd16(c + 0x22)), s.yaw[1] = s16(rd16(c + 0x2A));
    s.life = s16(rd16(a + kGaLife)), s.faint = s16(rd16(a + kGaFaint)), s.tired = s16(rd16(a + kGaTired)), s.wake = s16(rd16(a + kGaWake));
    s.sleep = s16(rd16(a + kGaSleep)), s.lies = s16(rd16(a + kGaLies)), s.out = s16(rd16(a + kGaOut)), s.outStage = s16(rd16(a + kGaOut + 2));
    s.alarm = s16(rd16(w + kGwAlarm)), s.search = s16(rd16(w + kGwAlarm + 2));
    s.flags[0] = rd32(a + kGaFlags), s.flags[1] = rd32(a + kGaFlags + 4);
    s.gunFlags = rd32(w + kGwGun), s.laser = rd32(w + kGwLaser), s.lamp = rd32(w + kGwLaser + 4), s.workFlags = rd32(w + kGwFlags);
}
// Is he himself? Not hurt, held, asleep or dead, and in the stage
bool guardIsWell(const Guard& g) {
    return s16(rd16(g.acts + kGaLife)) > 0 && s16(rd16(g.acts + kGaFaint)) > 0 && s16(rd16(g.acts + kGaWake)) > 0 && rd32(g.work + kGwThinks) != 4 &&
           rd32(g.acts + kGaTouch) == 0 && !(rd32(g.work + kGwFlags) & 1) && rdF(g.self + kGdControl) < kFarAway;
}
bool isPuppet(const Guard& g) { return g.partners && together() && now() - g.heard < kFresh; }

// He has died in the partner's game: there and here another actor lies in his place from now on (as fn_7F15EF6C has it)
void leaveBody(Ctx& c, Guard& g) {
    const u32 a = g.acts, files = rd32(a + kGaFiles), body = rd32(a + kGaBody);
    if (!heap(files) || !heap(body)) return;
    const u32 flags1 = rd32(a + kGaFlags1);
    callGame(c, FN("NewGuardDown"), {files, g.self + kGdControl, g.self + kGdControl + 0x20, body, 0x74, u32(s32(s16(rd16(a + kGaLies)))), rd32(a + kGaScars),
                                     heap(flags1) ? rd32(flags1) : 0, a, rd32(a + kGaMarks) ? 1u : 0u});
    if (c.r[3]) {
        callGame(c, FN("ScarsNew"), {rd32(body), rd32(files)});
        wr32(a + kGaScars, c.r[3]);
    }
}
void puppetFrame(Ctx& c, Guard& g) {
    const u32 a = g.acts, work = g.work, control = g.self + kGdControl;
    Pose p;
    g.track.at(partnerTime(), p);
    g.pose = p;
    const Guard::State& s = g.state;
    const bool away = s.place[0] >= kFarAway;
    if (away && !g.lies && s.life <= 0 && rdF(control) < kFarAway) leaveBody(c, g);
    g.lies = away;
    auto place = [&] {
        for (u32 i = 0; i < 3; i++) wrF(control + i * 4, s.place[i]), wr32(control + 0x10 + i * 4, 0);
        wrF(control + kCoHeight, s.height);
        if (!away) putAt(c, control, s.place, s.map);
        wr16(control + 0x22, u16(s.yaw[0])), wr16(control + 0x2A, u16(s.yaw[1]));
    };
    place();
    g.puppet = true;
    callGame(c, FN("GuardMoves"), {work});  // (his pose: beforePose)
    place();
    callGame(c, FN("GuardMessages"), {work});
    static const GuestFn guardLooks = lookupFn(sym("GuardLooks")), stormLooks = lookupFn(sym("StormLooks"));
    callGame(c, g.kind->storm ? stormLooks : guardLooks, {g.self});
    callGame(c, FN("GuardClears"), {work});
    wr32(a + kGaFlagsBefore, rd32(a + kGaFlags)), wr32(a + kGaFlagsBefore + 4, rd32(a + kGaFlags + 4));
    wr32(a + kGaFlags, s.flags[0]), wr32(a + kGaFlags + 4, s.flags[1]);
    wr16(a + kGaLife, u16(s.life)), wr16(a + kGaFaint, u16(s.faint)), wr16(a + kGaTired, u16(s.tired)), wr16(a + kGaWake, u16(s.wake));
    wr16(a + kGaSleep, u16(s.sleep)), wr16(a + kGaLies, u16(s.lies)), wr16(a + kGaOut, u16(s.out));
    wr16(work + kGwAlarm, u16(s.alarm)), wr16(work + kGwAlarm + 2, u16(s.search));
    wr32(work + kGwGun, s.gunFlags), wr32(work + kGwLaser, s.laser), wr32(work + kGwLaser + 4, s.lamp);
    wr32(work + kGwFlags, (rd32(work + kGwFlags) & ~1u) | (s.workFlags & 1));
    callGame(c, FN("GuardFlagsDone"), {work});
    callGame(c, FN("GuardBoxes"), {work});
    if (g.kind->storm) callGame(c, FN("StormShield"), {work});
    // (hits of this game went to the partner's: TargetHurt)
    for (u32 off = 0x10; off < 0xE20; off += 0x10)
        if (guardTarget(off)) wr32(a + off + 0x90, 0), wr32(a + off + 0x94, 0), wr32(a + off + 0x9C, 0);
}
// Whose game thinks for him from here on
void giveGuards() {
    const u32 me = rd32(SYM("SnakeControlPtr"));
    const bool busy = s_downUntil > 0 || rd32(SYM("PauseFlags")) != 0;  // (down, or this game stands still: codec, pause)
    static double told = 0;
    const bool tell = verbose() && now() - told > 5;
    if (tell) told = now();
    for (auto& [self, g] : s_guards) {
        if (tell && rdF(self + kGdControl) < kFarAway)
            logf("coop", "guard %08X %s: at %.1f %.1f, this Snake %.1f %.1f, the partner %.1f %.1f, thinks %d, flags %X, touch %X, well %d", g.key, g.partners ? "the partner's" : "own",
                 rdF(self + kGdControl) / 1000, rdF(self + kGdControl + 8) / 1000, rdF(me) / 1000, rdF(me + 8) / 1000, s_partner.shown.root[0] / 1000, s_partner.shown.root[2] / 1000,
                 rd32(g.work + kGwThinks), rd32(g.work + kGwFlags), rd32(g.acts + kGaTouch), guardIsWell(g));
        if (g.partners && now() - g.heard >= kFresh && g.heard > 0) {
            // the partner's game has no such guard (any more)
            g.partners = false, g.heard = 0, g.nearer = 0;
            if (verbose()) logf("coop", "guard %08X: no word of him, this game's again", g.key);
            continue;
        }
        if (g.partners) continue;
        float mine = 0, his = 0;
        for (u32 i = 0; i < 3; i++) {
            const float at = rdF(self + kGdControl + i * 4), dm = at - rdF(me + i * 4), dh = at - s_partner.shown.root[i];
            mine += dm * dm, his += dh * dh;
        }
        mine = std::sqrt(mine), his = std::sqrt(his);
        const bool nearer = !s_partner.down && !s_partner.busy && s_partner.seen && (busy || his * 1.4f + 1500.f < mine);
        g.nearer = nearer ? g.nearer + 1 : 0;
        if (g.nearer < (busy ? 1 : 20) || !guardIsWell(g)) continue;
        g.nearer = 0, g.partners = true, g.epoch++, g.heard = now();
        g.state = {}, readGuard(g, g.state);
        g.track.poses.clear();
        if (g.posed) g.track.add(partnerTime(), g.pose);
        Out o;
        o << 'G' << s_epoch << g.key << g.epoch;
        coopnet::say(o.s);
        if (verbose()) logf("coop", "guard %08X: to the partner's game (%.1f m from him, %.1f m from here), life %d, faint %d, tired %d, wake %d, flags %08X%08X", g.key, his / 1000, mine / 1000, g.state.life, g.state.faint, g.state.tired, g.state.wake, g.state.flags[0], g.state.flags[1]);
    }
}

// ---- hits ----
constexpr u32 kTgFlags = 4, kTgSide = 0xC, kTgPosition = 0x50, kTgOffset = 0x60, kTgSize = 0x70, kTgAt = 0x80, kTgKind = 0x90, kTgHit = 0x9C /* (the low half) */, kTgParts = 0xA0,
              kTgDamage = 0xA4, kTgFunc = 0xB4, kTgData = 0xB8, kTgNext = 0, kTgHasParts = 0x40000 /* (of its flags) */;
u32 targetKind(u32 t) {  // the same thing in both games: what it does when hit, and its size
    Out o;
    o << rd32(t + kTgFunc);
    for (u32 i = 0; i < 3; i++) o << s32(std::lround(rdF(t + kTgSize + i * 4)));
    return hashOf(o.s);
}
template <class F> void eachTarget(Ctx& c, F f) {
    callGame(c, FN("TargetsFirst"), {});
    int guard = 0;
    for (u32 t = c.r[3]; heap(t) && guard++ < 1000; t = rd32(t + kTgNext)) {
        if (!f(t)) return;
        int lists = 0;
        for (u32 p = rd32(t + kTgFlags) & kTgHasParts ? rd32(t + kTgParts) : 0; heap(p) && lists++ < 16; p = rd32(p + 0x10)) {
            const u32 n = std::min<u32>(rd32(p + 4), 64), first = rd32(p + 8);
            for (u32 i = 0; heap(first) && i < n; i++)
                if (!f(first + i * 0xC0)) return;
        }
    }
}
struct Attack {
    u32 flags, side, hit;
    u32 kind[2];
    float position[4], at[4];
    u32 damage[8];
};
void tellHurt(Ctx& c, u32 attack, u32 target) {
    const u32 damage = rd32(attack + kTgDamage);
    if (!damage) return;
    Attack a;
    a.flags = rd32(attack + kTgFlags), a.side = rd32(attack + kTgSide), a.hit = rd32(target + kTgHit);
    a.kind[0] = rd32(attack + kTgKind), a.kind[1] = rd32(attack + kTgKind + 4);
    for (u32 i = 0; i < 4; i++) a.position[i] = rdF(attack + kTgPosition + i * 4), a.at[i] = rdF(target + kTgAt + i * 4);
    for (u32 i = 0; i < 8; i++) a.damage[i] = rd32(damage + i * 4);
    Out o;
    if (Guard* g = guardAt(target)) {
        o << 'D' << s_epoch << g->key << u16(target - g->acts);
    } else {
        const u32 kind = targetKind(target);
        int nth = 0;
        bool found = false;
        eachTarget(c, [&](u32 t) {
            if (t == target) return found = true, false;
            if (targetKind(t) == kind) nth++;
            return true;
        });
        if (!found) return;
        o << 'B' << s_epoch << kind << u16(nth);
    }
    o << a;
    coopnet::say(o.s);
}
void hurt(Ctx& c, u32 target, const Attack& a) {
    StackRoom room(c, 0x120);
    const u32 at = room.at, damage = at + 0xC0;
    wr32(at + kTgFlags, a.flags), wr32(at + kTgSide, a.side);
    wr32(at + kTgKind, a.kind[0]), wr32(at + kTgKind + 4, a.kind[1]);
    for (u32 i = 0; i < 4; i++) {
        wrF(at + kTgPosition + i * 4, a.position[i]), wrF(at + kTgAt + i * 4, a.at[i]);
        wrF(target + kTgAt + i * 4, a.at[i]);
        wrF(at + 0x10 + i * 20, 1.f);
    }
    for (u32 i = 0; i < 8; i++) wr32(damage + i * 4, a.damage[i]);
    wr32(at + kTgDamage, damage);
    wr32(target + kTgHit, rd32(target + kTgHit) | a.hit);
    wr32(target + kTgKind, rd32(target + kTgKind) | a.kind[0]), wr32(target + kTgKind + 4, rd32(target + kTgKind + 4) | a.kind[1]);
    s_replay = true;
    if (const u32 func = rd32(target + kTgFunc)) {
        if (const GuestFn fn = lookupFn(func)) callGame(c, fn, {at, target, rd32(target + kTgData)});
    } else if (rd32(target + kTgDamage)) {
        static const GuestFn orig = lookupOrig(sym("TargetHurt"));
        callGame(c, orig, {at, target});
    }
    s_replay = false;
}
void hearHurt(Ctx& c, In& in, bool guard) {
    if (in.get<u32>() != s_epoch || !together()) return;
    const u32 key = in.get<u32>();
    const u16 which = in.get<u16>();
    const Attack a = in.get<Attack>();
    if (in.bad) return;
    if (guard) {
        Guard* g = guardOfKey(key);
        if (!g || isPuppet(*g) || !guardTarget(which)) return;
        if (verbose()) logf("coop", "guard %08X: hit by the partner (box +%X, kind %08X%08X)", key, which, a.kind[0], a.kind[1]);
        hurt(c, g->acts + which, a);
        return;
    }
    u32 found = 0;
    int nth = which;
    eachTarget(c, [&](u32 t) {
        if (targetKind(t) != key || nth-- > 0) return true;
        found = t;
        return false;
    });
    if (verbose()) logf("coop", "a hit by the partner on %08X #%d: %s", key, which, found ? "taken" : "nothing like it here");
    if (found && rd32(found + kTgDamage)) hurt(c, found, a);
}

// ---- the script's traps ----
constexpr u32 kEnter = 0x88DD18, kInside = 0x1B31BE;
// What a trap set off by the partner's Snake leaves out here: what is about the Snake who is in the box - his camera, his
// controller, what he may do there - by the names of the script's commands (all traps of all areas looked through)
constexpr u32 kOnlyHis[] = {
    0x9531F9,  // a camera on or off
    0x0B5C64, 0x2B4D1C, 0x8D0A1E, 0x6795F5, 0x8B971F, 0xDD0B80, 0xE3BEE9, 0x2E572E,  // his limits and states, weapons and items barred
    0x436583, 0x871C5D, 0x253D49,  // the controller: read, off, its vibration
    0xEB9F12,  // a look through a gap
    0xDC96A3, 0x109390, 0xACAF6E,  // what follows when he has done as told, swimming, the blood he leaves
    0x25D14B, 0x5521E6,  // the screen's tint, water on the lens
    0x48D43E,  // the end
};
u32 trapKey(u32 trap) {
    Out o;
    for (const u32 field : {0u, 4u, 8u, 0xCu, 0x10u}) o << rd32(trap + field);
    const u32 code = rd32(trap + 0x18);
    if (!heap(code)) o << code;
    return hashOf(o.s);
}
void hearTrap(Ctx& c, In& in) {
    if (in.get<u32>() != s_epoch || !together()) return;
    const u32 key = in.get<u32>();
    int nth = in.get<u16>();
    const u32 box = in.get<u32>(), event = in.get<u32>(), still = in.get<u32>();
    float at[3];
    for (float& f : at) f = in.get<float>();
    if (in.bad) return;
    if (event != kEnter && s_inside.count(box)) return;  // (this Snake is still in it)
    const u32 traps = SYM("EventTraps"), count = std::min(rd32(SYM("EventTrapCount")), 512u);
    for (u32 i = 0; i < count; i++) {
        const u32 trap = traps + i * 0x40;
        if (trapKey(trap) != key || nth-- > 0) continue;
        StackRoom room(c, 0xE0);
        const u32 watch = room.at, place = room.at + 0xB0;
        for (u32 k = 0; k < 3; k++) wrF(place + k * 4, at[k]);
        wr32(watch, place), wr32(watch + 4, place + 0x10), wr32(watch + 8, rd32(rd32(SYM("SnakeControlPtr")) + 0x4C)), wr32(watch + 0x10, box);
        if (verbose()) logf("coop", "the partner's trap %08X runs (box %06X, event %06X)", key, box, event);
        static const GuestFn orig = lookupOrig(sym("TrapRun"));
        s_replay = s_replayTrap = true;
        callGame(c, orig, {trap, watch, event, still});
        s_replay = s_replayTrap = false;
        return;
    }
    logf("coop", "the partner's trap %08X (box %06X) is not in this game", key, box);
}

// ---- what is heard and seen of the other ----
bool s_inPuppet = false;     // a guard that the partner's game moves is having his frame here
bool telling() { return s_wasLinked && !s_replay && !s_inPuppet && together(); }
// Is it one of this game's own who makes it: Snake, or a guard that it thinks for?
bool ofThisGame(const float* at) {
    auto near = [&](u32 control) {
        float d = 0;
        for (u32 i = 0; i < 3; i++) d += (rdF(control + i * 4) - at[i]) * (rdF(control + i * 4) - at[i]);
        return d < 1600.f * 1600.f;
    };
    if (near(rd32(SYM("SnakeControlPtr")))) return true;
    for (const auto& [self, g] : s_guards)
        if (!g.partners && near(self + kGdControl)) return true;
    return false;
}
struct Bullet {
    float gun[16];
    u32 flags, size, force, range, speed, weapon;
};
void hearSound(Ctx& c, In& in, char what) {
    if (in.get<u32>() != s_epoch || !together()) return;
    const u32 first = in.get<u32>(), second = in.get<u32>();
    float at[3];
    for (float& f : at) f = in.get<float>();
    if (in.bad || !std::isfinite(at[0] + at[1] + at[2])) return;
    StackRoom room(c, 0x20);
    for (u32 i = 0; i < 3; i++) wrF(room.at + i * 4, at[i]);
    wrF(room.at + 12, 1.f);
    s_replay = true;
    if (what == 'V') {
        callGame(c, FN("SoundVolumeAt"), {room.at, 0});
        callGame(c, FN("GuardSays"), {first, c.r[3], room.at});
    } else {
        callGame(c, what == 'N' ? FN("NoiseMake") : FN("SoundPlayAt"), {first, room.at, second});
    }
    s_replay = false;
}
void hearBullet(Ctx& c, In& in) {
    if (in.get<u32>() != s_epoch || !together()) return;
    const Bullet b = in.get<Bullet>();
    float sum = 0;
    for (const float f : b.gun) sum += f;
    if (in.bad || !std::isfinite(sum) || !s32(b.speed) || b.weapon >= 64) return;
    StackRoom room(c, 0x40);
    for (u32 i = 0; i < 16; i++) wrF(room.at + i * 4, b.gun[i]);
    s_replay = true;
    callGame(c, FN("NewBullet"), {room.at, b.flags, 0, b.size, 0, b.range, b.speed, b.weapon, 0});  // (on nobody's side: it hits only walls)
    s_replay = false;
}
void tellSound(char what, u32 first, u32 second, u32 place) {
    float at[3];
    for (u32 i = 0; i < 3; i++) at[i] = rdF(place + i * 4);
    if (!ofThisGame(at)) return;
    Out o;
    o << what << s_epoch << first << second << at[0] << at[1] << at[2];
    coopnet::say(o.s);
}

// ---- weapons and items ----
u32 thingAt(u32 i) { return statusField(i < kWeapons ? kAmmo + i * 2 : kItemsAt + (i - kWeapons) * 2); }
constexpr u32 kKeyCard = kWeapons + 21;  // (its count is its level)
void lookAtThings() {
    std::vector<int> have(kWeapons + kItems);
    for (u32 i = 0; i < have.size(); i++) have[i] = s16(rd16(thingAt(i)));
    if (s_had.size() == have.size() && together())
        for (u32 i = 0; i < have.size(); i++) {
            if (!(s_had[i] < 0 && have[i] >= 0) && !(i == kKeyCard && have[i] > s_had[i])) continue;
            Out o;
            o << 'I' << s_epoch << u16(i) << s16(have[i]);
            coopnet::say(o.s);
            logf("coop", "found: %s %u, for the partner too", i < kWeapons ? "weapon" : "item", i < kWeapons ? i : i - kWeapons);
        }
    s_had = std::move(have);
}
void hearThing(In& in) {
    if (in.get<u32>() != s_epoch) return;
    const u32 i = in.get<u16>();
    const int count = in.get<s16>();
    if (in.bad || i >= kWeapons + kItems || !statusField(0)) return;
    const int have = s16(rd16(thingAt(i)));
    if (have < 0 || (i == kKeyCard && have < count)) {
        wr16(thingAt(i), u16(count));
        logf("coop", "the partner found: %s %u", i < kWeapons ? "weapon" : "item", i < kWeapons ? i : i - kWeapons);
        gfx::toast(s_partner.name + " found something for both of you", 3.0);
    }
    if (s_had.size() > i) s_had[i] = s16(rd16(thingAt(i)));
}

// ---- falling ----
constexpr u32 kSnLife = 0x782, kSnUnhurt = 0xF4C, kSnControl = 0x40, kSnBody = 0x1D0;
void showSnake(u32 self, bool show) {
    int chain = 0;
    for (u32 o = rd32(self + kSnBody); heap(o) && chain++ < 16; o = rd32(o + kObjNext)) {
        const u32 flags = rd32(o + kObjFlags);
        wr32(o + kObjFlags, show ? flags & ~0x3000u : flags | 0x3000u);
    }
}
void say1(char what) {
    Out o;
    o << what << s_epoch;
    coopnet::say(o.s);
}
void getUp(u32 self, bool half) {
    s_downUntil = 0;
    if (!self) return;
    const int most = s16(rd16(statusField(0x120)));
    if (half) wr16(self + kSnLife, u16(std::max(1, most / 2)));
    wr16(self + kSnUnhurt, 180);
    showSnake(self, true);
    s_downHidden = false;
}
// At the start of Snake's frame: is his life over?
void snakeFrame(Ctx& c, u32 self) {
    if (s_dies) return;
    const int life = s16(rd16(self + kSnLife)) + s32(rd32(SYM("SnakeLifeNow"))) + s32(rd32(SYM("SnakeLifeLater")));
    if (s_downUntil <= 0) {
        if (life > 0 || !together()) return;
        if (s_partner.down) {  // both
            s_dies = true;
            say1('Z');
            logf("coop", "both are down");
            return;
        }
        s_downUntil = now() + kDownTime;
        say1('F');
        logf("coop", "down for %.0f seconds", kDownTime);
    }
    wr16(self + kSnLife, 1), wr32(SYM("SnakeLifeNow"), 0), wr32(SYM("SnakeLifeLater"), 0);
    wr16(self + kSnUnhurt, 30);
    if (!linked() || !together() || now() >= s_downUntil) {
        logf("coop", "up again");
        getUp(self, true);
        say1('U');
        return;
    }
    // beside the partner, unseen: the camera shows him
    KeepRegisters keep(c);
    putAt(c, self + kSnControl, s_partner.shown.root, s_partner.map);
    for (u32 i = 0; i < 3; i++) wrF(self + 0x500 + i * 4, s_partner.shown.root[i]);
}

// ---- what is sent every frame ----
void sendState() {
    const u32 self = snake(), control = self ? rd32(SYM("SnakeControlPtr")) : 0;
    const bool playing = inPlay() && s_minePosed && s_joined;
    Out o;
    o << 'S' << u32(std::fmod(now(), 4e6) * 1000) << s_epoch << hashOf(area());
    u8 flags = 0;
    if (playing) flags |= 1;
    if (s_downUntil > 0) flags |= 2;
    if (playing && rd32(SYM("PauseFlags")) != 0) flags |= 4;
    if (playing && rd16(statusField(0x13E)) == 1) flags |= 8;
    o << flags;
    if (playing) {
        o << s16(rd16(self + kSnLife)) << s16(rd16(statusField(0x120))) << rd32(control + 0xA0) << pack(s_mine);
        o << u8(s_myHung.size());
        for (const Hung& h : s_myHung) o << h.model << h.part << h.shown;
        // the guards of this game, a few with each message
        std::vector<Guard*> mine;
        if (together())
            for (auto& [a, g] : s_guards)
                if (!g.partners && g.posed) mine.push_back(&g);
        const size_t n = std::min<size_t>(mine.size(), 3);
        o << u8(n);
        for (size_t i = 0; i < n; i++) {
            Guard& g = *mine[(s_sent + i) % mine.size()];
            Guard::State s;
            readGuard(g, s);
            o << g.key << g.epoch << s << pack(g.pose);
        }
        s_sent += u32(n);
    }
    coopnet::sendState(o.s.data(), int(o.s.size()));
}
void hearState(const std::string& data) {
    In in{data};
    if (in.get<char>() != 'S') return;
    const double t = in.get<u32>() / 1000.0;
    s_partner.offset = std::min(s_partner.offset + 0.00002, now() - t);
    s_partner.heard = now();
    s_partner.epoch = in.get<u32>(), s_partner.stage = in.get<u32>();
    const u8 flags = in.get<u8>();
    if (in.bad) return;
    s_partner.playing = flags & 1, s_partner.busy = flags & 4;
    s_partner.down = flags & 2;
    if ((flags & 8) && !s_partner.alert) s_alarmFrames = 10;
    s_partner.alert = flags & 8;
    if (!s_partner.playing) return;
    s_partner.life = in.get<s16>(), s_partner.lifeMost = in.get<s16>(), s_partner.map = in.get<u32>();
    Pose p;
    if (!unpack(in.get<PackedPose>(), p) || in.bad) return;
    s_partner.track.add(t, p);
    std::vector<Hung> hung(std::min<int>(in.get<u8>(), kMostHung));
    for (Hung& h : hung) h.model = in.get<u32>() & 0xFFFFFF, h.part = in.get<u8>(), h.shown = in.get<u8>();
    if (in.bad) return;
    s_partner.hung = std::move(hung);
    const int guards = in.get<u8>();
    for (int i = 0; i < guards && !in.bad; i++) {
        const u32 key = in.get<u32>();
        const u16 epoch = in.get<u16>();
        const Guard::State s = in.get<Guard::State>();
        const PackedPose packedPose = in.get<PackedPose>();
        if (in.bad || s_partner.epoch != s_epoch) return;
        Guard* g = guardOfKey(key);
        if (!g || !unpack(packedPose, p) || !std::isfinite(s.place[0] + s.place[1] + s.place[2] + s.height)) continue;
        if (!g->partners) {
            // both games think for him: the later word counts, else the host's
            if (s16(epoch - g->epoch) < 0 || (epoch == g->epoch && coopnet::hosting())) continue;
            g->partners = true, g->track.poses.clear();
        }
        g->epoch = epoch, g->heard = now(), g->state = s;
        g->track.add(t, p);
    }
}

void hearMessage(Ctx& c, const std::string& m) {
    In in{m};
    switch (in.get<char>()) {
    case 'H': {
        in.get<u8>(), in.get<u8>();
        const int who = in.get<s32>();
        const std::string name = in.text();
        if (in.bad) return;
        s_partner.character = std::clamp(who, 0, chars::kCount - 1);
        if (const std::string key = in.at < m.size() ? in.text() : std::string(); key.rfind("mod:", 0) == 0) {
            const int mods = chars::find(key);
            if (mods >= 0 && chars::available(mods)) s_partner.character = mods;
            else logf("coop", "the partner plays as a character of a mod that is not here: Snake instead");
        }
        s_partner.name.clear();
        for (const char ch : name)
            if (u8(ch) >= 0x20 && u8(ch) < 0x7F && s_partner.name.size() < 16) s_partner.name += ch;
        if (s_partner.name.empty()) s_partner.name = "Partner";
        logf("coop", "the partner plays as %s", chars::get(s_partner.character).label);
        break;
    }
    case 'W':  // the partner wants to come along
        if (coopnet::hosting() && ofThePlay(area())) tellArea(kJoins);
        break;
    case 'A': hearArea(in); break;
    case 'T': hearTrap(c, in); break;
    case 'D': hearHurt(c, in, true); break;
    case 'B': hearHurt(c, in, false); break;
    case 'I': hearThing(in); break;
    case 'V': case 'N': case 'P': hearSound(c, in, m[0]); break;
    case 'R': hearBullet(c, in); break;
    case 'G': {
        if (in.get<u32>() != s_epoch) return;
        const u32 key = in.get<u32>();
        const u16 epoch = in.get<u16>();
        if (Guard* g = in.bad ? nullptr : guardOfKey(key)) {
            g->partners = false, g->puppet = false, g->epoch = epoch, g->nearer = 0;
            if (verbose()) logf("coop", "guard %08X: this game's now, life %d (word: %d), at %.1f %.1f", key, s16(rd16(g->acts + kGaLife)), g->state.life, rdF(g->self + kGdControl) / 1000, rdF(g->self + kGdControl + 8) / 1000);
        }
        break;
    }
    case 'X': {
        if (in.get<u32>() != s_epoch) return;
        Guard* g = guardOfKey(in.get<u32>());
        if (!g || !isPuppet(*g)) return;
        if (verbose()) logf("coop", "guard %08X: gone in the partner's game", g->key);
        g->partners = false;  // (his end is not told back)
        callGame(c, FN("ActorEnd"), {g->self});
        break;
    }
    case 'F':
        s_partner.down = true;
        gfx::toast(s_partner.name + " is down", 3.0);
        break;
    case 'U': s_partner.down = false; break;
    case 'Z':
        s_dies = true;
        if (const u32 self = snake(); self && s_downUntil > 0) {
            s_downUntil = 0;
            showSnake(self, true), s_downHidden = false;
            wr16(self + kSnUnhurt, 0), wr16(self + kSnLife, 0);
        }
        break;
    default: break;
    }
}

void forgetStage() {
    s_guards.clear(), s_guardOfObject.clear();
    s_minePosed = false;
    s_partner.track.poses.clear(), s_partner.seen = false;
    s_downUntil = 0, s_downHidden = false, s_dies = false;
    s_had.clear(), s_inside.clear();
    s_phase = 0, s_alarmFrames = 0;
}
void endSession(Ctx& c) {
    if (const u32 self = snake(); self && s_downUntil > 0) getUp(self, true);
    if (s_actor && stageRuns()) endActor(c);
    s_joined = false, s_applied = false, s_area = Area{};
    for (auto& [a, g] : s_guards) g.partners = false;
    s_partner = Partner{};
}
void testStart() {
    static bool done = false;
    if (done) return;
    done = true;
    const char* t = getenv("R2_COOP_TEST");
    if (!t) return;
    if (!strcmp(t, "host")) host();
    else join("FILE");
}

// R2_COOP_DO=<seconds>:<what>,... in play: "fall" (this Snake's life is over), "go <stage>" (as the script changes the stage),
// "leave", "join" (the code from the file again)
void testDo(Ctx& c) {
    static std::vector<std::pair<double, std::string>> todo = [] {
        std::vector<std::pair<double, std::string>> v;
        const char* t = getenv("R2_COOP_DO");
        while (t && *t) {
            const char* end = strchr(t, ',');
            const std::string one(t, end ? size_t(end - t) : strlen(t));
            if (const size_t colon = one.find(':'); colon != std::string::npos) v.push_back({atof(one.c_str()), one.substr(colon + 1)});
            t = end ? end + 1 : nullptr;
        }
        return v;
    }();
    static const double start = now();
    if (todo.empty() || now() - start < todo.front().first || !inPlay()) return;
    const std::string what = todo.front().second;
    todo.erase(todo.begin());
    logf("coop", "test: %s", what.c_str());
    if (what == "leave") {
        leave();
    } else if (what == "join") {
        join("FILE");
    } else if (what == "fall") {
        wr16(snake() + 0x782, 0);
    } else if (what.compare(0, 3, "go ") == 0) {
        StackRoom room(c, 0x20);
        for (size_t i = 3; i < what.size() && i < 11; i++) wr8(room.at + u32(i) - 3, u8(what[i]));
        const u32 record = rd32(SYM("StageSlotTable"));
        callGame(c, FN("StageNameSet"), {rd32(record + 0x1C), room.at});
        wr32(SYM("StageLoadFlags"), 0x11);
    }
}

void updateOverlay() {
    Overlay o;
    if (linked()) {
        if (s_downUntil > 0) o.down = float(std::max(0.0, s_downUntil - now()));
        if (together() && s_partner.seen && !s_partner.down && snake() && !rd32(SYM("PauseFlags"))) {
            // over his head, through the world's view
            const u32 view = SYM("WorldView");
            float m[16], v[4];
            for (u32 i = 0; i < 16; i++) m[i] = rdF(view + i * 4);
            const float at[4] = {s_partner.shown.root[0], s_partner.shown.root[1] + 1150.f, s_partner.shown.root[2], 1.f};
            for (int i = 0; i < 4; i++) v[i] = at[0] * m[i] + at[1] * m[4 + i] + at[2] * m[8 + i] + at[3] * m[12 + i];
            static double told = 0;
            if (verbose() && now() - told > 5) told = now(), logf("coop", "the partner at %.0f %.0f %.0f: %.1f %.1f %.1f %.1f in the view", at[0], at[1], at[2], v[0], v[1], v[2], v[3]);
            if (const float w = -v[3]; w > 1.f) {  // (in front of the camera: below 0)
                o.x = 0.5f + 0.5f * v[0] / w, o.y = 0.5f - 0.5f * v[1] / w;
                if (o.x > 0.f && o.x < 1.f && o.y > 0.f && o.y < 1.f) o.name = s_partner.name;
            }
            float d = 0;
            const u32 me = rd32(SYM("SnakeControlPtr"));
            for (u32 i = 0; i < 3; i++) d += (rdF(me + i * 4) - s_partner.shown.root[i]) * (rdF(me + i * 4) - s_partner.shown.root[i]);
            o.distance = std::sqrt(d) / 1000.f;
        }
        if (together() && s_partner.down) o.line = s_partner.name + " is down";
        else if (together() && s_partner.busy) o.line = s_partner.name + " is on the codec or has paused";
    } else if (coopnet::active() && coopnet::hosting() && !coopnet::code().empty()) {
        o.line = "Waiting for a partner";
    }
    const std::lock_guard<std::mutex> guard(s_overlayLock);
    s_overlay = std::move(o);
}

}  // namespace

bool host() {
    const auto& st = settings::get();
    coopnet::Link link;
    link.host = true, link.listed = st.coopListed, link.direct = st.coopDirect, link.name = st.coopName;
    return coopnet::open(link);
}
bool join(const std::string& code) {
    const auto& st = settings::get();
    coopnet::Link link;
    link.code = code, link.direct = st.coopDirect, link.name = st.coopName;
    return coopnet::open(link);
}
void leave() { coopnet::close(); }
bool session() { return coopnet::active(); }
bool together() {
    return linked() && s_joined && s_partner.playing && s_partner.epoch == s_epoch && now() - s_partner.heard < 2.0 && s_partner.stage == hashOf(area()) && inPlay();
}
bool fallen() { return s_downUntil > 0; }
Overlay overlay() {
    const std::lock_guard<std::mutex> guard(s_overlayLock);
    return s_overlay;
}
void stateLoaded() {
    s_actor = 0;
    forgetStage();
}

void frame(Ctx& c) {
    if (!codepatch::moduleLive() || !statusField(0)) return;  // (the game is not there yet)
    testStart();
    static const bool tests = getenv("R2_COOP_DO") != nullptr;
    if (!coopnet::active() && !s_wasLinked && !tests) return;
    KeepRegisters keep(c);
    if (tests) testDo(c);
    if (coopnet::hosting()) {  // the list of open games says where this one is
        static std::string s_about = "?";
        const std::string at = area();
        if (s_about != at) s_about = at, coopnet::setAbout(discord::areaName(at));
    }
    const bool up = linked();
    if (up && (!s_wasLinked || coopnet::partner() != s_partnerNumber)) {
        s_partnerNumber = coopnet::partner();
        s_partner = Partner{};
        s_partner.name = "Partner";
        s_joined = coopnet::hosting();
        for (auto& [a, g] : s_guards) g.partners = !coopnet::hosting(), g.epoch = 0, g.heard = 0;
        sayHello();
        if (!coopnet::hosting()) coopnet::say("W");
        gfx::toast("Your partner is here", 3.0);
    } else if (!up && s_wasLinked) {
        gfx::toast("Your partner has left", 4.0);
        endSession(c);
    }
    s_wasLinked = up;
    if (!up) {
        updateOverlay();
        return;
    }
    std::string m;
    for (int i = 0; i < 64 && coopnet::hear(m); i++) hearMessage(c, m);
    while (coopnet::receiveState(m)) hearState(m);
    static int s_told = -1;
    if (s_told != settings::get().playAs) {
        if (s_told >= 0) sayHello();
        s_told = settings::get().playAs;
    }
    if (s_area.valid && stageRuns()) goToArea(c);
    // one who joins and went to the title: along with the host again after a while
    static double atTitle = 0;
    if (s_joined || coopnet::hosting() || !stageRuns() || ofThePlay(area())) atTitle = now();
    else if (now() - atTitle > 5) atTitle = now(), coopnet::say("W");
    if (inPlay() && s_joined) {
        if (together()) {
            if (!s_actor && !s_partner.track.poses.empty()) {
                s_partner.track.at(partnerTime(), s_partner.shown);
                makeActor(c);
            }
            giveGuards();
            // the partner's alert has just begun: this game's guards know it too
            const u32 least = SYM("GuardSquad") + 0x38;
            if (s_alarmFrames > 0 && rd16(statusField(0x13E)) != 1) s_alarmFrames--, wr32(least, std::max(rd32(least), 0x400u));
            else s_alarmFrames = 0;
        }
        lookAtThings();
        if (const u32 self = snake(); self && s_downUntil > 0) showSnake(self, false), s_downHidden = true;
    }
    sendState();
    updateOverlay();
}

void beforePose(u32 motion, u32 object) {
    if (s_guardOfObject.empty()) return;
    const auto it = s_guardOfObject.find(object);
    if (it == s_guardOfObject.end()) return;
    const auto g = s_guards.find(it->second);
    if (g == s_guards.end() || !g->second.puppet) return;
    writePose(motion, object, g->second.pose);
}
void afterPose(u32 motion, u32 object) {
    if (!s_wasLinked) return;
    const u32 body = rd32(SYM("SnakeActorPtr"));
    if (heap(body) && rd32(body) == object) {
        readPose(motion, object, s_mine);
        s_minePosed = true;
        // what hangs on him
        s_myHung.clear();
        int chain = 0;
        const u32 parts = object + kObjParts, end = parts + rd16(object + kObjPartCount) * kPartSize;
        for (u32 o = rd32(object + kObjNext); heap(o) && chain++ < 16 && s_myHung.size() < kMostHung; o = rd32(o + kObjNext)) {
            const u32 parent = rd32(o + kObjParent), model = rd32(o + kObjModel);
            if (parent < parts || parent >= end || !heap(model)) continue;
            s_myHung.push_back({rd32(model + 0x10) & 0xFFFFFF, u8((parent - parts) / kPartSize), u8(!(rd32(o + kObjFlags) & 0x3080))});
        }
        static u32 s_last = 0;
        u32 sum = 0;
        for (const Hung& h : s_myHung) sum = sum * 31 + h.model + h.part * 7 + h.shown;
        if (verbose() && sum != s_last) {
            s_last = sum;
            for (const Hung& h : s_myHung) logf("coop", "on this Snake: %06X on part %d%s", h.model, h.part, h.shown ? "" : ", not shown");
        }
        return;
    }
    if (const auto it = s_guardOfObject.find(object); it != s_guardOfObject.end())
        if (const auto g = s_guards.find(it->second); g != s_guards.end() && !g->second.puppet) readPose(motion, object, g->second.pose), g->second.posed = true;
}

}  // namespace rt::coop

namespace rt {
using namespace coop;

// The port's own actor (CoopActorUpdate, CoopActorEnd: two empty functions of the game's): the partner's body
void hle_CoopActorUpdate(Ctx& c) {
    if (s_actor && c.r[3] == s_actor) {
        KeepRegisters keep(c);
        partnerFrame(c, s_actor);
    }
}
void hle_CoopActorEnd(Ctx& c) {
    if (!s_actor || c.r[3] != s_actor) return;
    KeepRegisters keep(c);
    const u32 self = s_actor;
    s_actor = 0;
    if (rd32(self + kAcMark + 0x20)) callGame(c, FN("RadarRemove"), {self + kAcMark});
    for (u32 i = 0; i < kMostHung; i++)
        if (rd32(self + kAcHung + i * kBodySize)) callGame(c, FN("BodyEnd"), {self + kAcHung + i * kBodySize});
    wr32(self + kAcBody + 4, 0);
    if (rd32(self + kAcBody)) callGame(c, FN("BodyEnd"), {self + kAcBody});
}

static void tellGuard(Guard& g) {
    const int life = s16(rd16(g.acts + kGaLife)), out = s16(rd16(g.acts + kGaOut));
    const bool away = rdF(g.self + kGdControl) >= kFarAway;
    const int how = away ? 4 : life <= 0 ? 3 : out ? 2 : 1;
    if (how == g.told) return;
    if (g.told) logf("coop", "guard %08X (%s): %s (life %d, hit kind %08X%08X, does %08X, at %.1f %.1f %.1f, ground %.1f)", g.key, isPuppet(g) ? "the partner's" : "own", how == 4 ? "away" : how == 3 ? "dead" : how == 2 ? "asleep or unconscious" : "on his feet",
                    life, rd32(g.acts + 0xF28), rd32(g.acts + 0xF2C), rd32(g.acts), rdF(g.self + kGdControl) / 1000, rdF(g.self + kGdControl + 4) / 1000, rdF(g.self + kGdControl + 8) / 1000, rdF(g.self + kGdControl + 0x90) / 1000);
    g.told = how;
}
static void guardUpdate(Ctx& c, GuestFn orig, const GuardKind& kind) {
    if (!linked() || !s_joined) {
        orig(c);
        return;
    }
    Guard& g = guardFor(c.r[3], kind);
    if (verbose()) tellGuard(g);
    if (!isPuppet(g)) {
        g.puppet = false;
        orig(c);
        return;
    }
    KeepRegisters keep(c);
    s_inPuppet = true;
    puppetFrame(c, g);
    s_inPuppet = false;
}
static void guardEnd(Ctx& c, GuestFn orig) {
    if (const auto it = s_guards.find(c.r[3]); it != s_guards.end()) {
        if (linked() && !it->second.partners && stageRuns()) {
            Out o;
            o << 'X' << s_epoch << it->second.key;
            coopnet::say(o.s);
        }
        for (auto o = s_guardOfObject.begin(); o != s_guardOfObject.end();) o = o->second == it->first ? s_guardOfObject.erase(o) : std::next(o);
        s_guards.erase(it);
    }
    orig(c);
}
void hle_GuardUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("GuardUpdate"));
    if (!orig) fatal("hle_GuardUpdate: GuardUpdate is not hooked at its symbols.txt address");
    guardUpdate(c, orig, kGuard);
}
void hle_StormUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StormUpdate"));
    if (!orig) fatal("hle_StormUpdate: StormUpdate is not hooked at its symbols.txt address");
    guardUpdate(c, orig, kStorm);
}
void hle_GuardEnd(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("GuardEnd"));
    if (!orig) fatal("hle_GuardEnd: GuardEnd is not hooked at its symbols.txt address");
    guardEnd(c, orig);
}
void hle_StormEnd(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StormEnd"));
    if (!orig) fatal("hle_StormEnd: StormEnd is not hooked at its symbols.txt address");
    guardEnd(c, orig);
}

void hle_SnakeUpdate(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("SnakeUpdate"));
    if (!orig) fatal("hle_SnakeUpdate: SnakeUpdate is not hooked at its symbols.txt address");
    if (s_wasLinked && s_joined) snakeFrame(c, c.r[3]);
    orig(c);
}

void hle_TargetHurt(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("TargetHurt"));
    if (!orig) fatal("hle_TargetHurt: TargetHurt is not hooked at its symbols.txt address");
    const u32 attack = c.r[3], target = c.r[4];
    if (s_wasLinked && !s_replay && together()) {
        const u32 self = snake();
        Guard* g = guardAt(target);
        // (a guard of this game: hit here and only here; Snake: his own)
        const bool tell = g ? isPuppet(*g) : !(target >= self && target < self + 0x1010) && (rd32(attack + kTgSide) & rd32(target + kTgSide) & 2);
        if (tell) {
            KeepRegisters keep(c);
            tellHurt(c, attack, target);
        }
    }
    orig(c);
}

void hle_NoiseMake(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("NoiseMake"));
    if (!orig) fatal("hle_NoiseMake: NoiseMake is not hooked at its symbols.txt address");
    if (s_inPuppet) return void(c.r[3] = 0);  // (his own game tells)
    if (telling() && c.r[3]) tellSound('N', c.r[3], c.r[5], c.r[4]);
    orig(c);
}
void hle_SoundPlayAt(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("SoundPlayAt"));
    if (!orig) fatal("hle_SoundPlayAt: SoundPlayAt is not hooked at its symbols.txt address");
    if (s_inPuppet) return void(c.r[3] = 0);  // (his own game tells)
    if (telling() && c.r[4]) tellSound('P', c.r[3], c.r[5], c.r[4]);
    orig(c);
}
void hle_GuardSays(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("GuardSays"));
    if (!orig) fatal("hle_GuardSays: GuardSays is not hooked at its symbols.txt address");
    if (s_inPuppet) return void(c.r[3] = 0);  // (his own game tells)
    if (telling() && c.r[5]) tellSound('V', c.r[3], c.r[4], c.r[5]);
    orig(c);
}
void hle_NewBullet(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("NewBullet"));
    if (!orig) fatal("hle_NewBullet: NewBullet is not hooked at its symbols.txt address");
    if (s_inPuppet) return void(c.r[3] = 0);  // (his own game tells)
    if (telling()) {
        Bullet b;
        for (u32 i = 0; i < 16; i++) b.gun[i] = rdF(c.r[3] + i * 4);
        b.flags = c.r[4], b.size = c.r[6], b.force = c.r[7], b.range = c.r[8], b.speed = c.r[9], b.weapon = c.r[10];
        Out o;
        o << 'R' << s_epoch << b;
        coopnet::say(o.s);
    }
    orig(c);
}

void hle_TrapRun(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("TrapRun"));
    if (!orig) fatal("hle_TrapRun: TrapRun is not hooked at its symbols.txt address");
    const u32 trap = c.r[3], watch = c.r[4], event = c.r[5], still = c.r[6];
    static const bool log = getenv("R2_TRAP_LOG") != nullptr;
    const u32 control = rd32(SYM("SnakeControlPtr"));
    const bool his = heap(control) && rd32(watch + 8) == rd32(control + 0x4C);
    if (log && event != kInside) {
        std::string code;
        const u32 at = rd32(trap + 0x18);
        char b[8];
        for (u32 i = 0; heap(at) && i < 32; i++) snprintf(b, sizeof b, "%02X", rd8(at + i)), code += b;
        logf("trap", "%s%08X box %06X event %06X (when %06X, options %X, conditions %X) code %08X %s", his ? "Snake " : "", trapKey(trap), rd32(watch + 0x10), event,
             rd32(trap + 8), rd16(trap + 0x10), rd16(trap + 0x12), at, code.c_str());
    }
    if (his && s_wasLinked && !s_replay && together()) {
        const u32 key = trapKey(trap), traps = SYM("EventTraps");
        u16 nth = 0;
        for (u32 t = traps; t < trap; t += 0x40)
            if (trapKey(t) == key) nth++;
        Out o;
        o << 'T' << s_epoch << key << nth << rd32(watch + 0x10) << event << still;
        const u32 at = rd32(watch);
        for (u32 i = 0; i < 3; i++) o << rdF(at + i * 4);
        // (what goes on as long as he is in the box: his own game's)
        if (event != kInside) coopnet::say(o.s);
    }
    if (his && !s_replay) {
        if (event == kEnter) s_inside[rd32(watch + 0x10)] = 1;
        else if (event != kInside) s_inside.erase(rd32(watch + 0x10));
    }
    orig(c);
}

// The script's commands by their names (ActorTableFind), and messages: a trap that the partner's Snake set off
void hle_ActorTableFind(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("ActorTableFind"));
    if (!orig) fatal("hle_ActorTableFind: ActorTableFind is not hooked at its symbols.txt address");
    if (s_replayTrap && std::find(std::begin(kOnlyHis), std::end(kOnlyHis), c.r[3]) != std::end(kOnlyHis)) {
        c.r[3] = 0;  // (there is no such command)
        return;
    }
    orig(c);
}
void hle_MessageSend(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("MessageSend"));
    if (!orig) fatal("hle_MessageSend: MessageSend is not hooked at its symbols.txt address");
    if (s_replayTrap && rd32(c.r[3]) == rd32(rd32(SYM("SnakeControlPtr")) + 0x4C)) {
        c.r[3] = 0;  // (an order to Snake: to the partner's)
        return;
    }
    orig(c);
}

void hle_StageChange(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StageChange"));
    if (!orig) fatal("hle_StageChange: StageChange is not hooked at its symbols.txt address");
    const bool returns = rd32(SYM("StageReturns")) == 1, retries = rd32(SYM("StageLoadFlags")) & 0x200;
    orig(c);
    if (!c.r[3]) return;
    forgetStage();
    if (!linked() || returns) return;  // (first the files that stay, then the stage itself: another change)
    if (s_applied) {
        s_applied = false;
        return;
    }
    if (!s_joined) return;
    if (!ofThePlay(area())) {
        if (!coopnet::hosting()) s_joined = false;
        return;
    }
    KeepRegisters keep(c);
    s_epoch++;
    tellArea(retries ? kRetries : kLeaves);
}

}  // namespace rt
