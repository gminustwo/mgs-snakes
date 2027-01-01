// Play as another character (setting play_as): Snake's body is one of the game's other characters',
// moving with Snake's own moves.
//
// The game has its way of doing this for the tuxedo: stage.dat's group r_tux holds the tuxedo under
// the very file ids of Snake's models in r_sna, the group every area loads for Snake, and Snake's
// actor just asks the resource cache for those ids (snake_def, 0x0AF7A622: his body). Every person in
// the game has a model of the same 21-bone skeleton for play (the cutscene models have 53), and his
// motions (r_sna's motion archives, separate from the models) move them as they move him.
//
// So here, as the game's loader takes Snake's files from r_sna (or r_tux): with his textures (sna_def's
// texture archive, the first of his files) the character's texture archive is loaded too, and in place
// of his body the character's model is given to the loader, under his body's id. Both are read from the
// player's disc (the group the character is in: a character's own group, or an area's) and copied into
// the heap extension (runtime.h: RAM past the console's 24 MiB that the game never sees), where the
// loader works on them as it does on the files of r_sna's page. The game drops every texture archive at
// each stage load (7F3B61A0) and loads r_sna again, so the character comes back with Snake's files at
// every load, and a change of the setting applies from the next one.
//
// LoadFile (data r3, id r4, mode r5) is the game's per-file step (the resource cache, then the loader of
// the file's kind: 'k' models 7F3BE6B4, 't' texture archives 7F3B6300). r_sna's files come through it
// with mode 2 when the stage loader reads the group from the disc (7F0FE2DC; in the page's order,
// textures first): the loaders turn the file's offsets into pointers then (7F3BEBE8, 80049C9C: once per
// copy of a file, never twice). At every stage change the game drops all texture archives (7F01F234)
// and clears the cache, then gives each resident file to LoadFile again with mode 3 (7F3CA640: the
// resident heap from its lowest block, so Snake's body before his textures), which registers them
// without touching their pointers. r_sna is read from the disc only when it is not resident yet (a
// loaded save, after a cutscene stage); a change of the setting takes effect at the next mode-3 pass,
// the next stage change, by filling the slots afresh there.
//
// Hair and coat tails are models of their own, hung on the body by the game's hair actor (HairNew), which swings
// them strand by strand against a coarse model of the body: Sniper Wolf was bald without hers. Snake's actor, once
// it has its body, makes his belt gear (SnakeGear); with the character's body on, the character's hair is made there
// instead, as a child of the actor (chars::Part: the arguments of the game's own calls for each character). The two
// tails of his bandana are actors of the stage's script (StripScript): they end as soon as they are made, the way the
// game ends one it cannot set up.
// Belt gear (pouches, grenades) goes the same way, through the game's own function for each character's. The
// files of both are read with the body, after it in its slot, and go through LoadFile with it. The bandana put on as
// an item (BandanaItem) is not drawn on another character, its effect stays.
//
// The characters of Metal Gear Solid 2 and 3 go the same way: characters.cpp makes the same two files of theirs (hair, coat
// and glasses in the body itself, moved with the head and the back), which only have to be put into the slots.
//
// Tests: R2_PLAY_AS_TEST=<character's key>|<group>:<model id>[@<seconds>|@p] (hex id) plays as a character, or as any
// model of any group (from then on).
#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <zlib.h>

#include "../common/disc_image.h"
#include "boot.h"
#include "characters.h"
#include "mod_store.h"
#include "runtime.h"
#include "settings.h"

namespace rt {

namespace {
constexpr u32 kSnakeBody = 0x0AF7A622;  // snake_def.kmx
constexpr u32 kSnakeTri = 0x13413AA8;   // sna_def.tri: Snake's textures
// The heap extension (0x81800000-0x81FFFFFF): the character's texture archive, its model, and what is in
// them (in guest memory, so a save state keeps it with the game's own lists that point there)
constexpr u32 kSlotTri = 0x81800000, kSlotTriMax = 0x00380000;
constexpr u32 kSlotModel = 0x81B80000, kSlotModelMax = 0x00100000;
// u32 magic, then: the character's model id in the slots (0: Snake as he is), its texture archive's id, whether
// the model slot's offsets are pointers yet (the first mode-2 LoadFile done), and the copy of Snake's own body
// whose offsets are pointers (0: none; the stage loader's copy when he was not swapped at its mode-2 pass)
constexpr u32 kSlotState = 0x81C80000;
constexpr u32 kStModel = 4, kStTri = 8, kStModelReady = 12, kStSnakeReady = 16;
// the parts' files in the model slot, after the body: how many, then (id, address) pairs
constexpr u32 kStParts = 32, kStPart0 = 36, kMaxPartFiles = 8;
// a second texture archive, the gear's, in the texture slot after the character's: its id (0: none), its address
constexpr u32 kStTri2 = 20, kStTri2At = 24;
constexpr u32 kStateMagic = 0x43485253;  // 'CHRS'

u32 be32(const u8* p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; }

// The drive's disc (with file mods) as a disc::Image
class DriveImage final : public disc::Image {
public:
    bool read(uint64_t off, void* dst, uint32_t len) override { return discRead(off, dst, len); }
    uint64_t size() const override { return ~0ull; }
    const char* kind() const override { return "drive"; }
};

struct Source {
    std::string group;  // (a mod's character: what it is made of, chars::madeOf)
    u32 model = 0;
    const chars::Part* parts = nullptr;  // (three, or none)
    const u32* gear = nullptr;           // (two models, or none)
    int who = -1;                        // chars::kList's, -1: none of them (a test)
};
Source sourceOf(int who) {
    if (who >= chars::kCount) return chars::available(who) ? Source{chars::madeOf(who), chars::modelId(who), nullptr, nullptr, who} : Source{};
    const chars::Character& ch = chars::kList[who];
    return Source{ch.group ? ch.group : "", chars::modelId(who), ch.parts, ch.gearModels, who};
}

struct Files {
    u32 triId = 0, tri2Id = 0;
    std::vector<u8> tri, tri2, model;
    std::vector<std::pair<u32, std::vector<u8>>> parts;  // (id, file): hair and the like, their collision models
    std::string where;  // for the log
    size_t drawBytes = 0;
};

// One stage.dat group's file of `id`, and the texture archive its model header names, from `img`.
// stage.dat: u16 group count at +8, from +16 12 bytes a group (name[8], its 2 KiB sector). A group:
// u32 entries, then (id, value) pairs: 0x7F0000tt starts a page of kind tt (value: its size unpacked),
// 0x7Exxxxxx its zlib stream (low 24 bits its packed size, value its offset from the group's second
// sector), files (id, offset in the unpacked page), 0x7F000000 ends the page.
bool readFromImage(disc::Image& img, const Source& src, Files& out, std::string& err) {
    u64 datOff = 0;
    u32 datSize = 0;
    if (!disc::findFile(img, "stage.dat", datOff, datSize, err)) return false;
    std::vector<u8> dir(0x1000);
    if (!img.read(datOff, dir.data(), u32(dir.size()))) return (err = "cannot read stage.dat"), false;
    const u32 groups = (u32(dir[8]) << 8) | dir[9];
    if (16 + groups * 12 > dir.size()) return (err = "stage.dat's group list is damaged"), false;
    u64 groupOff = 0;
    for (u32 i = 0; i < groups; i++) {
        const u8* g = &dir[16 + i * 12];
        if (!strncmp(reinterpret_cast<const char*>(g), src.group.c_str(), 8) && src.group.size() <= 8) groupOff = u64(be32(g + 8)) * 0x800;
    }
    if (!groupOff) return (err = "no group " + src.group + " on this disc"), false;
    std::vector<u8> head(0x1000);
    if (groupOff + head.size() > datSize || !img.read(datOff + groupOff, head.data(), u32(head.size())))
        return (err = "cannot read the group " + src.group), false;
    const u32 entries = std::min<u32>(be32(&head[0]), (0x1000 - 4) / 8);
    struct Page {
        u32 kind = 0, size = 0, packedOff = 0, packedSize = 0;
        std::vector<std::pair<u32, u32>> files;  // (id, offset)
    };
    std::vector<Page> pages;
    Page cur;
    bool in = false;
    for (u32 i = 0; i < entries; i++) {
        const u32 id = be32(&head[4 + i * 8]), v = be32(&head[8 + i * 8]);
        if (id == 0x7F000000) {
            if (in) pages.push_back(cur);
            in = false;
        } else if ((id >> 24) == 0x7F) {
            cur = Page{id & 0xFF, v};
            in = true;
        } else if ((id >> 24) == 0x7E) {
            cur.packedSize = id & 0xFFFFFF, cur.packedOff = v;
        } else if (in && (id >> 24) < 26) {
            cur.files.push_back({id, v});
        }
    }
    // The page with the model; the texture archive its header names (+0x0C: the archive's name hash)
    auto unpack = [&](const Page& p, std::vector<u8>& data) {
        std::vector<u8> packed(p.packedSize);
        if (!img.read(datOff + groupOff + 0x800 + p.packedOff, packed.data(), p.packedSize)) return false;
        data.assign(p.size, 0);
        uLongf n = p.size;
        return uncompress(data.data(), &n, packed.data(), p.packedSize) == Z_OK && n == p.size;
    };
    auto fileOf = [](const Page& p, const std::vector<u8>& data, u32 id, std::vector<u8>& f) {
        for (size_t i = 0; i < p.files.size(); i++)
            if (p.files[i].first == id) {
                const u32 from = p.files[i].second, to = i + 1 < p.files.size() ? p.files[i + 1].second : p.size;
                if (from > to || to > data.size()) return false;
                f.assign(data.begin() + from, data.begin() + to);
                return true;
            }
        return false;
    };
    for (const Page& p : pages) {
        if (std::none_of(p.files.begin(), p.files.end(), [&](auto& f) { return f.first == src.model; })) continue;
        std::vector<u8> data;
        if (!unpack(p, data)) return (err = "cannot unpack the group " + src.group), false;
        if (!fileOf(p, data, src.model, out.model) || out.model.size() < 0x20) return (err = "the model is damaged"), false;
        out.triId = 0x13000000 | (be32(&out.model[0x0C]) & 0xFFFFFF);
        if (!fileOf(p, data, out.triId, out.tri)) {
            char b[96];
            snprintf(b, sizeof b, "its textures (%08X) are not in the group %s", out.triId, src.group.c_str());
            return (err = b), false;
        }
        auto part = [&](u32 hash) {
            const u32 pid = 0x0A000000 | hash;
            if (!hash || std::any_of(out.parts.begin(), out.parts.end(), [&](auto& f) { return f.first == pid; })) return;
            std::vector<u8> f;
            if (!fileOf(p, data, pid, f) || f.size() < 0x20) {
                logf("game", "play as: no part %08X in the group %s", pid, src.group.c_str());
                return;
            }
            // (its textures: the character's, or one archive more for the gear)
            const u32 tid = 0x13000000 | (be32(&f[0x0C]) & 0xFFFFFF);
            if (tid != out.triId && tid != out.tri2Id) {
                if (out.tri2Id || !fileOf(p, data, tid, out.tri2)) {
                    logf("game", "play as: no textures %08X for the part %08X in the group %s", tid, pid, src.group.c_str());
                    return;
                }
                out.tri2Id = tid;
            }
            out.parts.push_back({pid, std::move(f)});
        };
        for (int i = 0; src.parts && i < 3; i++) part(src.parts[i].model), part(src.parts[i].collision);
        for (int i = 0; src.gear && i < 2; i++) part(src.gear[i]);
        return true;
    }
    char b[96];
    snprintf(b, sizeof b, "no model %08X in the group %s", src.model, src.group.c_str());
    return (err = b), false;
}

// From the disc in the drive, else from the other disc's image (a group of the other disc's areas)
bool readCharacter(const Source& src, Files& out, std::string& err) {
    DriveImage drive;
    std::string e1;
    if (readFromImage(drive, src, out, e1)) {
        out.where = discBoth() ? "both discs" : "disc " + std::to_string(discNumber() + 1);
        return true;
    }
    if (discBoth()) return (err = e1), false;
    const int other = 1 - discNumber();
    const std::string path = discPath(other);
    if (!path.empty()) {
        std::string e2;
        if (auto img = disc::open(path, e2); img && readFromImage(*img, src, out, e2)) {
            out.where = "disc " + std::to_string(other + 1);
            return true;
        } else if (e2.find("no group") == std::string::npos) {
            err = e2;
            return false;
        }
    }
    err = e1;
    return false;
}

// The character wanted now: the setting, or R2_PLAY_AS_TEST=<key>|<group>:<model id>[@<seconds>|@p] (from
// that many seconds into the session, or from the first mode-3 pass: a change while the game runs); name for
// the log
bool s_sawMode3 = false;
Source wanted(std::string& name) {
    static double s_from = 0;
    static bool s_test = false;
    static const Source test = [] {
        Source s;
        if (const char* v = getenv("R2_PLAY_AS_TEST")) {
            const std::string t = v;
            s_test = true;
            if (const size_t colon = t.find(':'); colon != std::string::npos)
                s.group = t.substr(0, colon), s.model = u32(strtoul(t.c_str() + colon + 1, nullptr, 16));
            if (const int i = chars::find(t.substr(0, t.find('@'))); i >= 0) s = sourceOf(i);
            if (const size_t at = t.find('@'); at != std::string::npos) s_from = t[at + 1] == 'p' ? -1 : atof(t.c_str() + at + 1);
        }
        return s;
    }();
    if (s_test && (s_from < 0 ? s_sawMode3 : double(tbNow() - startTb()) / double(kTbClock) >= s_from)) {
        name = test.who >= 0 ? chars::get(test.who).label : test.model ? "test model" : chars::kList[0].label;
        return test;
    }
    const int i = std::clamp(settings::get().playAs, 0, chars::count() - 1);
    name = chars::get(i).label;
    return sourceOf(i);
}

// Read once per character (a page of an area group is several MiB unpacked)
const Files* filesFor(const Source& src, const std::string& name) {
    static std::map<std::pair<std::string, u32>, std::unique_ptr<Files>> s_cache;
    static std::map<std::pair<std::string, u32>, std::string> s_failed;
    const bool guest = src.who >= 0 && chars::get(src.who).from != cast::Game::kNone;
    static u32 s_generation = 0;
    if (s_generation != chars::generation()) s_generation = chars::generation(), s_failed.clear();  // (another copy chosen)
    const auto key = std::make_pair(src.group, src.model);
    if (auto it = s_cache.find(key); it != s_cache.end()) return it->second.get();
    if (s_failed.count(key)) return nullptr;
    auto f = std::make_unique<Files>();
    std::string err;
    if (guest) {
        cast::GameFiles g;
        if (chars::guestFiles(src.who, g, f->where, err)) f->triId = g.triId, f->tri = std::move(g.tri), f->model = std::move(g.model), f->drawBytes = g.drawBytes;
    }
    if (guest ? f->model.empty() : !readCharacter(src, *f, err)) {
        logf("game", "play as %s: not possible (%s); Snake as he is", name.c_str(), err.c_str());
        s_failed[key] = err;
        return nullptr;
    }
    size_t models = f->model.size();
    for (const auto& [id, part] : f->parts) models += part.size() + 64;
    if (f->tri.size() + 64 + f->tri2.size() > kSlotTriMax || models > kSlotModelMax || f->parts.size() > kMaxPartFiles) {
        logf("game", "play as %s: its files are too big (%zu KB, %zu KB); Snake as he is", name.c_str(), f->tri.size() >> 10,
             models >> 10);
        s_failed[key] = "too big";
        return nullptr;
    }
    if (guest)
        logf("game", "play as %s: model %08X (%zu KB, %zu KB to draw it) and textures (%zu KB) made from %s", name.c_str(), src.model, f->model.size() >> 10, f->drawBytes >> 10,
             f->tri.size() >> 10, f->where.c_str());
    else
        logf("game", "play as %s: model %08X (%zu KB), %zu files of hair, gear and the like, and textures %08X (%zu KB) from stage.dat's group %s, %s",
         name.c_str(), src.model, f->model.size() >> 10, f->parts.size(), f->triId, f->tri.size() >> 10, src.group.c_str(),
         f->where.c_str());
    if (src.who >= chars::kCount) std::erase_if(s_cache, [&](const auto& e) { return e.first.second == src.model; });  // (as it was before)
    return s_cache.emplace(key, std::move(f)).first->second.get();
}

void put(u32 guest, const std::vector<u8>& bytes) {
    memcpy(hp(guest), bytes.data(), bytes.size());
    watchHost(guest & 0x3FFFFFFF, u32(bytes.size()), "play as");
}

// LoadFile on a file of the port's, before or after the game's own call: its arguments (r3-r5), or its
// result, kept as they were
void loadAlso(Ctx& c, GuestFn orig, u32 data, u32 id, u32 mode) {
    const u32 r3 = c.r[3], r4 = c.r[4], r5 = c.r[5];
    c.r[3] = data, c.r[4] = id, c.r[5] = mode;
    orig(c);
    c.r[3] = r3, c.r[4] = r4, c.r[5] = r5;
}

u32 st(u32 field) { return rd32(kSlotState + field); }
void setSt(u32 field, u32 v) { wr32(kSlotState + field, v); }

std::string s_filledWith;  // (Source::group of what fill() put into the slots last)

// The character wanted now into the slots (fresh copies: their offsets not pointers yet); false: Snake as he is
bool fill() {
    std::string name;
    const Source src = wanted(name);
    const Files* f = src.model ? filesFor(src, name) : nullptr;
    setSt(kStModel, f ? src.model : 0), setSt(kStTri, f ? f->triId : 0), setSt(kStModelReady, 0), setSt(kStParts, 0);
    static std::string s_told = chars::kList[0].label;
    if (!f) name = chars::kList[0].label;
    if (s_told != name) logf("game", "play as %s from here on", (s_told = name).c_str());
    s_filledWith = f ? src.group : std::string();
    if (!f) return false;
    put(kSlotTri, f->tri);
    const u32 tri2 = (kSlotTri + u32(f->tri.size()) + 63) & ~63u;
    if (f->tri2Id) put(tri2, f->tri2);
    setSt(kStTri2, f->tri2Id), setSt(kStTri2At, tri2);
    put(kSlotModel, f->model);
    // A name of its own (its header's +0x10, the name's 24-bit hash; the game's own never have a higher bit): the
    // game keeps what it prepares to draw a model by that name, and a guard with the very same model in the area
    // (the character's own group) was drawn with this copy's - his body burst into spikes (issue #94)
    wr32(kSlotModel + 0x10, rd32(kSlotModel + 0x10) | 0x01000000);
    u32 at = kSlotModel + u32(f->model.size()), n = 0;
    for (const auto& [id, part] : f->parts) {
        at = (at + 63) & ~63u;
        put(at, part);
        setSt(kStPart0 + n * 8, id), setSt(kStPart0 + n * 8 + 4, at);
        at += u32(part.size()), n++;
    }
    setSt(kStParts, n);
    return true;
}
bool wantsAnother() {
    std::string name;
    const Source src = wanted(name);
    return src.model != st(kStModel) || (src.who >= chars::kCount && !s_filledWith.empty() && src.group != s_filledWith);  // (a mod's file changed)
}
// the character's textures (and the gear's) through the game's loader
void loadTextures(Ctx& c, GuestFn orig, u32 mode) {
    loadAlso(c, orig, kSlotTri, st(kStTri), mode);
    if (st(kStTri2)) loadAlso(c, orig, st(kStTri2At), st(kStTri2), mode);
}
// the parts' files through the game's loader, in the pass their body goes through
void loadParts(Ctx& c, GuestFn orig, u32 mode) {
    for (u32 i = 0, n = std::min(st(kStParts), kMaxPartFiles); i < n; i++)
        loadAlso(c, orig, st(kStPart0 + i * 8 + 4), st(kStPart0 + i * 8), mode);
}
bool s_triDone = false;  // the character's textures registered already in this mode-3 pass (a change: before Snake's)
u32 s_bodyLater = 0;     // Snake's own body, its first pass held back to after his textures in this mode-3 pass
}  // namespace

bool chars::readOwn(disc::Image& img, int who, cast::Body& out, std::string& err) {
    Source src = sourceOf(who);
    if (!who) src.group = "r_sna", src.model = kSnakeBody;
    Files f;
    if (!readFromImage(img, src, f, err) || !cast::readGameFiles(f.model, f.tri, out, err)) return false;
    // the hair: on these bones of the body, by its kind (the game's own table: Game/Hair.c)
    static const std::vector<int> kRoots[] = {{0, 13, 14, 17, 18}, {19, 20}, {15, 16}, {2}, {0, 13, 14, 17, 18}, {7, 8}, {3, 4}, {12}, {12}, {12},
                                              {11, 12}, {12}, {2}, {2}, {12}, {12}, {11, 12}, {12}, {11, 12}, {0, 13, 17}};
    for (int i = 0; src.parts && i < 3 && src.parts[i].model; i++)
        for (const auto& [id, file] : f.parts) {
            std::string e;
            if (id != (0x0A000000 | src.parts[i].model)) continue;
            const u32 tid = 0x13000000 | (be32(&file[0x0C]) & 0xFFFFFF);
            if (!cast::addGameFiles(file, tid == f.triId ? f.tri : f.tri2, kRoots[src.parts[i].kind], out, e))
                logf("menu", "no picture of %s's part %08X: %s", kList[who].label, id, e.c_str());
        }
    return true;
}

void hle_LoadFile(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("LoadFile"));
    if (!orig) fatal("hle_LoadFile: LoadFile is not hooked at its symbols.txt address");
    const u32 id = c.r[4], mode = c.r[5];
    if ((id != kSnakeTri && id != kSnakeBody) || (mode != 2 && mode != 3)) {
        orig(c);
        return;
    }
    if (mode == 3) s_sawMode3 = true;
    if (settings::get().playAs >= chars::kCount) modstore::refresh();  // (its model may have been saved again since)
    // (guest memory without the slots' state: a save state from before; Snake as he is, his body ready)
    if (st(0) != kStateMagic) setSt(0, kStateMagic), setSt(kStModel, 0), setSt(kStModelReady, 0), setSt(kStSnakeReady, ~0u);
    if (id == kSnakeTri) {
        // mode 2: a group with Snake's textures read from the disc (r_sna, r_tux; the cutscene groups too):
        // the slots are filled afresh, the character's textures loaded right after his (relocated, registered)
        if (mode == 2 && fill()) {
            orig(c);
            loadTextures(c, orig, 2);
            return;
        }
        orig(c);
        if (mode == 3 && st(kStModel) && !s_triDone) loadTextures(c, orig, 3);
        if (mode == 3 && s_bodyLater) {  // the body held back: both its passes, now that its textures are there
            loadAlso(c, orig, s_bodyLater, kSnakeBody, 2);
            loadAlso(c, orig, s_bodyLater, kSnakeBody, 3);
            if (s_bodyLater == kSlotModel) {
                loadParts(c, orig, 2);
                loadParts(c, orig, 3);
                setSt(kStModelReady, 1);
            } else {
                setSt(kStSnakeReady, s_bodyLater);
            }
        }
        s_triDone = false, s_bodyLater = 0;
        return;
    }
    // Snake's body
    if (mode == 2) {
        if (st(kStModel)) {
            c.r[3] = kSlotModel;  // the character's model, under his body's id
            orig(c);
            loadParts(c, orig, 2);
            setSt(kStModelReady, 1), setSt(kStSnakeReady, 0);
        } else {
            setSt(kStSnakeReady, c.r[3]);
            orig(c);
        }
        return;
    }
    // mode 3, at a stage change: a change of the setting since the slots were filled takes effect here (the
    // character's textures relocated and registered at once: this pass gives Snake's after his body)
    if (wantsAnother() && fill()) {
        loadTextures(c, orig, 2);
        s_triDone = true;
    }
    const u32 body = st(kStModel) ? kSlotModel : c.r[3];
    const bool ready = st(kStModel) ? st(kStModelReady) != 0 : st(kStSnakeReady) == ~0u || st(kStSnakeReady) == c.r[3];
    if (!ready) {
        // a body never given its mode-2 pass (a fresh copy of the character's; Snake's own when he was swapped
        // then): that pass binds the model to its textures (7F3BE860, by the archive id in its header), which
        // this pass registers after the body. Both passes are given to it after Snake's textures (7F3CA640
        // does not look at LoadFile's result).
        s_bodyLater = body;
        return;
    }
    c.r[3] = body;
    orig(c);
    if (body == kSlotModel) loadParts(c, orig, 3);
}

// A game function called from here: its arguments from the ninth on are on the stack (args: from the first)
void callGame(Ctx& c, GuestFn fn, std::initializer_list<u32> args) {
    const u32 sp = c.r[1], lr = c.lr;
    const u32 frame = (sp - 0x40) & ~15u;
    wr32(frame, sp);
    c.r[1] = frame;
    u32 n = 0;
    for (const u32 a : args) {
        if (n < 8) c.r[3 + n] = a;
        else wr32(frame + 8 + (n - 8) * 4, a);
        n++;
    }
    fn(c);
    c.r[1] = sp, c.lr = lr;
}

namespace {
// Is the body (Snake's: *SnakeActorPtr, his actor's +0x1D0; its first word the drawn object) the character's model?
bool bodySwapped(u32 body) {
    if (st(0) != kStateMagic || !st(kStModel) || !isMem1(body)) return false;
    const u32 obj = rd32(body);
    if (!isMem1(obj)) return false;
    for (u32 o = 0; o < 0x80; o += 4)
        if (rd32(obj + o) == kSlotModel) return true;
    return false;
}
// three zeros for the hair actor's offset and angles, after the state
constexpr u32 kZeros = kSlotState + 0x100;
bool haveModel(u32 hash) {  // loaded with the body
    for (u32 k = 0, n = std::min(st(kStParts), kMaxPartFiles); k < n; k++)
        if (st(kStPart0 + k * 8) == (0x0A000000 | hash)) return true;
    return false;
}
// A character's hair, coat tails and belt gear made as children of an actor, on its body
bool hangParts(Ctx& c, const chars::Character* who, u32 actor, u32 body, bool (*have)(u32), int& made, int& wanted) {
    static const GuestFn hairNew = lookupFn(gameSym("HairNew")), link = lookupFn(gameSym("ActorLink"));
    if (!hairNew || !link) fatal("hangParts: HairNew or ActorLink is not at its symbols.txt address");
    for (u32 i = 0; i < 3; i++) wr32(kZeros + i * 4, 0);
    for (int i = 0; who && i < 3 && who->parts[i].model; i++) {
        const chars::Part& p = who->parts[i];
        wanted++;
        if (!have(p.model) || !have(p.collision)) continue;
        c.f[1] = p.f;
        callGame(c, hairNew, {p.name, p.model, u32(p.kind), body, kZeros, kZeros, 0, 0, p.collision});
        const u32 part = c.r[3];
        if (!part) continue;
        callGame(c, link, {actor, part});
        made++;
    }
    bool gear = false;
    if (who && who->gear && have(who->gearModels[0]) && (!who->gearModels[1] || have(who->gearModels[1])))
        if (const GuestFn fn = lookupFn(gameSym(who->gear))) {
            if (who->gearLinks) callGame(c, fn, {actor, body});
            else callGame(c, fn, {body});
            const u32 worn = c.r[3];
            gear = worn != 0;
            if (worn && !who->gearLinks) callGame(c, link, {actor, worn});
        }
    return gear;
}

// --- the partner's body (online co-op, coop.cpp) ---
// The same files in memory of their own, under a name of their own: the partner may look like Snake here, or like
// nobody in this area. What the area has already under the same ids (Snake's textures, another of the same character)
// is used as it is.
constexpr u32 kPartnerAt = 0x81C90000, kPartnerEnd = 0x82000000;
constexpr u32 kPartnerModel = 0xC0091E;  // (the hash that stands for the name)
Ctx* s_partnerCtx = nullptr;             // (the game thread's, during the calls below)
bool inCache(u32 hash) {
    static const GuestFn get = lookupFn(gameSym("ResourceGet"));
    Ctx& c = *s_partnerCtx;
    callGame(c, get, {0x0A000000 | hash});
    return c.r[3] != 0;
}
}  // namespace

u32 chars::loadPartner(Ctx& c, int who) {
    static const GuestFn load = lookupOrig(gameSym("LoadFile")), archive = lookupFn(gameSym("TextureArchiveFind"));
    if (!load || !archive || !gameSym("ResourceGet")) fatal("loadPartner: LoadFile, TextureArchiveFind or ResourceGet is not at its symbols.txt address");
    s_partnerCtx = &c;
    // the same stage again, from the checkpoint: the game kept its files, the partner's among them (another character: from the next area on)
    if (inCache(kPartnerModel)) return kPartnerModel;
    Source src = sourceOf(std::clamp(who, 0, count() - 1));
    if (!src.model) src.group = "r_sna", src.model = kSnakeBody;
    const Files* f = filesFor(src, std::string(get(std::clamp(who, 0, count() - 1)).label) + " (the partner)");
    if (!f) return 0;
    u32 at = kPartnerAt;
    auto place = [&](const std::vector<u8>& bytes) -> u32 {
        const u32 to = at;
        if (to + bytes.size() > kPartnerEnd) return 0;
        put(to, bytes);
        at = (to + u32(bytes.size()) + 63) & ~63u;
        return to;
    };
    auto textures = [&](u32 id, const std::vector<u8>& bytes) {
        if (!id) return true;
        callGame(c, archive, {id & 0xFFFFFF});
        if (c.r[3]) return true;
        const u32 to = place(bytes);
        if (to) loadAlso(c, load, to, id, 2);
        return to != 0;
    };
    bool fits = textures(f->triId, f->tri) && textures(f->tri2Id, f->tri2);
    for (const auto& [id, part] : f->parts) {
        if (!fits || inCache(id & 0xFFFFFF)) continue;
        if (const u32 to = place(part)) loadAlso(c, load, to, id, 2);
        else fits = false;
    }
    const u32 model = fits ? place(f->model) : 0;
    if (!model) {
        logf("coop", "the partner's body is too big (%zu KB of textures, %zu KB)", (f->tri.size() + f->tri2.size()) >> 10, f->model.size() >> 10);
        return 0;
    }
    wr32(model + 0x10, rd32(model + 0x10) | 0x02000000);  // (as Snake's above: a name of its own to draw it by)
    loadAlso(c, load, model, 0x0A000000 | kPartnerModel, 2);
    return kPartnerModel;
}
void chars::hangPartnerParts(Ctx& c, int who, u32 actor, u32 body) {
    s_partnerCtx = &c;
    int made = 0, wanted = 0;
    const Character ch = get(std::clamp(who, 0, count() - 1));
    hangParts(c, &ch, actor, body, inCache, made, wanted);
}

// SnakeGear (Snake's actor r3, costume r4): six pouches and a holster on his body (the actor's +0x1D0), as he comes
// into a stage
void hle_SnakeGear(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("SnakeGear"));
    if (!orig) fatal("hle_SnakeGear: SnakeGear is not hooked at its symbols.txt address");
    const u32 actor = c.r[3], body = actor + 0x1D0;
    if (!bodySwapped(body)) {
        orig(c);
        return;
    }
    wr32(actor + 0xF88, 0);  // (his gear: the actor ends it with itself)
    const chars::Character* who = nullptr;
    for (int i = 0; i < chars::kCount; i++)
        if (st(kStModel) && chars::modelId(i) == st(kStModel)) who = &chars::kList[i];
    chars::Character mods{};
    for (int i = chars::kCount; i < chars::count(); i++)
        if (chars::modelId(i) == st(kStModel)) mods = chars::get(i), who = &mods;
    int made = 0, wanted = 0;
    const bool gear = hangParts(c, who, actor, body, haveModel, made, wanted);
    static u32 s_told = 0;
    if (s_told != st(kStModel)) {
        s_told = st(kStModel);
        logf("game", "play as %s: %d of %d parts of hair and the like on the body%s", who ? who->label : "test model", made, wanted,
             gear ? ", belt gear" : "");
    }
    c.r[3] = 0;
}

// StripScript (name r3) -> actor: a strip of cloth the stage's script hangs on a body (the actor's +0xF8), its drawn
// object at +0x30. Snake's bandana is two of them
void hle_StripScript(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("StripScript")), end = lookupFn(gameSym("ActorEnd"));
    if (!orig || !end) fatal("hle_StripScript: StripScript or ActorEnd is not at its symbols.txt address");
    orig(c);
    const u32 actor = c.r[3];
    if (!isMem1(actor) || !bodySwapped(rd32(actor + 0xF8))) return;
    const u32 obj = rd32(actor + 0x30), model = isMem1(obj) ? rd32(obj + 0x48) : 0;
    const u32 name = isMem1(model) ? rd32(model + 0x10) : 0;
    static int lines = 0;
    if (name != 0x265239 && name != 0x26523A) {
        if (lines++ < 10) logf("game", "play as: the script's strip %06X stays on the body", name);
        return;
    }
    callGame(c, end, {actor});
    c.r[3] = 0;
    if (lines++ < 4) logf("game", "play as: Snake's bandana (%06X) taken off", name);
}

// BandanaItem (actor r3): the bandana put on as an item: two tails, and its effect (two bits of the status record)
void hle_BandanaItem(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("BandanaItem"));
    if (!orig) fatal("hle_BandanaItem: BandanaItem is not hooked at its symbols.txt address");
    static const u32 actorPtr = gameSym("SnakeActorPtr");
    const u32 field = statusField(0x15BE);
    if (!field || !bodySwapped(rd32(actorPtr))) {
        orig(c);
        return;
    }
    wr16(field, u16(rd16(field) | 0x120));
    c.r[3] = 0;
}

}  // namespace rt
