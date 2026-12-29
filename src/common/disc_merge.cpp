// The two discs as one (see disc_merge.h).
#include "disc_merge.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#ifdef _WIN32
#include <filesystem>
#endif

namespace disc {
namespace {

constexpr uint32_t kSector = 2048;
constexpr uint32_t kMostStages = 250;  // the game's list has room for these (Game/StageLoad.c kStages)

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
void put32(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 24), p[1] = uint8_t(v >> 16), p[2] = uint8_t(v >> 8), p[3] = uint8_t(v); }
uint64_t up(uint64_t v, uint64_t to) { return (v + to - 1) / to * to; }
std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

class Plain final : public Image {
public:
    Plain(FILE* f, uint64_t size) : f_(f), size_(size) {}
    ~Plain() override { fclose(f_); }
    bool read(uint64_t off, void* dst, uint32_t len) override {
        if (off + len > size_) return false;
#ifdef _WIN32
        if (_fseeki64(f_, int64_t(off), SEEK_SET) != 0) return false;
#else
        if (fseeko(f_, off_t(off), SEEK_SET) != 0) return false;
#endif
        return fread(dst, 1, len, f_) == len;
    }
    uint64_t size() const override { return size_; }
    const char* kind() const override { return "file"; }

private:
    FILE* f_;
    uint64_t size_;
};

// One entry of a disc's file table, as a tree
struct Node {
    std::string name;
    bool dir = false;
    int src = 0;  // whose file
    uint32_t off = 0, size = 0;
    std::vector<Node> kids;
};

bool readTree(Image& img, int src, Node& root, std::string& error) {
    uint8_t hdr[0x440];
    if (!img.read(0, hdr, sizeof hdr) || be32(hdr + 0x1C) != 0xC2339F3D) return error = "not a GameCube disc", false;
    const uint32_t fstOff = be32(hdr + 0x424), fstSize = be32(hdr + 0x428);
    if (fstSize < 12 || fstSize > 0x200000) return error = "no file table", false;
    std::vector<uint8_t> fst(fstSize);
    if (!img.read(fstOff, fst.data(), fstSize)) return error = "cannot read the file table", false;
    const uint32_t n = be32(&fst[8]);
    if (n < 1 || uint64_t(n) * 12 > fstSize) return error = "the file table is damaged", false;
    const char* names = reinterpret_cast<const char*>(fst.data()) + n * 12;
    const size_t namesSize = fstSize - n * 12;
    root = {};
    root.dir = true;
    // (depth first: a folder is filled in before it goes into the one around it)
    std::vector<std::pair<Node, uint32_t>> open;  // (folder, the index where it ends)
    open.push_back({std::move(root), n});
    const auto close = [&] {
        Node done = std::move(open.back().first);
        open.pop_back();
        open.back().first.kids.push_back(std::move(done));
    };
    for (uint32_t i = 1; i < n; i++) {
        while (open.size() > 1 && i >= open.back().second) close();
        const uint8_t* e = &fst[i * 12];
        const uint32_t at = be32(e) & 0xFFFFFF;
        if (at >= namesSize) return error = "the file table is damaged", false;
        Node node;
        node.name.assign(names + at, strnlen(names + at, namesSize - at));
        node.dir = e[0] != 0;
        node.src = src;
        node.off = be32(e + 4);
        node.size = be32(e + 8);
        if (node.dir) open.push_back({std::move(node), be32(e + 8)});
        else open.back().first.kids.push_back(std::move(node));
    }
    while (open.size() > 1) close();
    root = std::move(open.back().first);
    return true;
}

Node* child(Node& dir, const std::string& name) {
    for (Node& k : dir.kids)
        if (lower(k.name) == lower(name)) return &k;
    return nullptr;
}

// A stage.dat's list: name[8] and sector, from byte 16; the count at +8, the list's sectors at +6
struct Stage {
    std::string name;
    int src = 0;
    uint64_t off = 0;     // in src's image
    uint32_t sectors = 0;
};
bool readStages(Image& img, int src, uint64_t fileOff, uint64_t fileSize, std::vector<Stage>& out, uint8_t head[16], std::string& error) {
    if (!img.read(fileOff, head, 16)) return error = "cannot read stage.dat", false;
    const uint32_t n = uint32_t(head[8]) << 8 | head[9];
    if (n < 1 || n > kMostStages || 16 + uint64_t(n) * 12 > fileSize) return error = "stage.dat's list of stages is damaged", false;
    std::vector<uint8_t> list(n * 12);
    if (!img.read(fileOff + 16, list.data(), uint32_t(list.size()))) return error = "cannot read stage.dat", false;
    const uint32_t end = uint32_t((fileSize + kSector - 1) / kSector);
    std::vector<uint32_t> starts{end};
    for (uint32_t i = 0; i < n; i++) starts.push_back(be32(&list[i * 12 + 8]));
    std::sort(starts.begin(), starts.end());
    for (uint32_t i = 0; i < n; i++) {
        const char* name = reinterpret_cast<const char*>(&list[i * 12]);
        const uint32_t at = be32(&list[i * 12 + 8]);
        if (at < 1 || at >= end) return error = "stage.dat's list of stages is damaged", false;
        const uint32_t next = *std::upper_bound(starts.begin(), starts.end(), at);
        out.push_back({std::string(name, strnlen(name, 8)), src, fileOff + uint64_t(at) * kSector, next - at});
    }
    return true;
}

class Joined final : public OneDisc {
public:
    enum { kFirst, kSecond, kModStages, kModDemos, kMade, kSources };

    bool make(std::unique_ptr<Image> first, std::unique_ptr<Image> second, std::unique_ptr<Image> modStages,
              std::unique_ptr<Image> modDemos, std::string& error) {
        src_[kFirst] = std::move(first), src_[kSecond] = std::move(second);
        src_[kModStages] = std::move(modStages), src_[kModDemos] = std::move(modDemos);
        Node root, other;
        if (!readTree(*src_[kFirst], kFirst, root, error)) return error = "disc 1: " + error, false;
        if (!readTree(*src_[kSecond], kSecond, other, error)) return error = "disc 2: " + error, false;

        const Node *stage1 = child(root, "stage.dat"), *stage2 = child(other, "stage.dat");
        const Node *demo1 = child(root, "demo.dat"), *demo2 = child(other, "demo.dat");
        if (!stage1 || !stage2 || !demo1 || !demo2) return error = "no stage.dat or demo.dat on them", false;
        const Node s1 = *stage1, s2 = *stage2, d1 = *demo1, d2 = *demo2;

        // disc 1's header and what stands before its first file (main.dol); the file table is made below
        uint8_t hdr[0x440];
        if (!src_[kFirst]->read(0, hdr, sizeof hdr)) return error = "cannot read disc 1's header", false;
        uint64_t firstFile = UINT64_MAX;
        lowest(root, firstFile);
        std::string dol;
        if (!readDol(*src_[kFirst], dol, error)) return false;
        const uint32_t dolOff = be32(hdr + 0x420);
        const uint64_t before = std::max<uint64_t>(0x2440, std::min<uint64_t>(firstFile, 0x400000));
        const uint32_t hdrAt = blob(sizeof hdr);
        at_ = 0;
        add(kMade, hdrAt, sizeof hdr);
        add(kFirst, sizeof hdr, before - sizeof hdr);
        at_ = up(before, 32);
        if (uint64_t(dolOff) + dol.size() > before) {  // (a rebuilt image with main.dol after the files)
            const uint32_t b = blob(uint32_t(dol.size()));
            memcpy(&made_[b], dol.data(), dol.size());
            put32(hdr + 0x420, uint32_t(at_));
            add(kMade, b, dol.size());
        }

        merge(root, other);
        if (!stages(root, s1, s2, error)) return false;
        demos(root, d1, d2);
        place(root);
        table(root, hdr);
        memcpy(&made_[hdrAt], hdr, sizeof hdr);
        if (at_ > 0xF0000000ull) return error = "too much data for one disc", false;
        std::sort(parts_.begin(), parts_.end(), [](const Part& a, const Part& b) { return a.at < b.at; });
        char b[200];
        snprintf(b, sizeof b, "%zu stages (%zu from disc 2 only%s), %u files, %llu MiB", stageCount_, second_.size(),
                 src_[kModStages] ? ", " : "", files_, (unsigned long long)(at_ >> 20));
        summary_ = b;
        if (src_[kModStages]) {
            const size_t p = summary_.find("only, ") + 6;
            summary_.insert(p, std::to_string(modStageCount_) + " from a mod");
        }
        if (src_[kModDemos]) summary_ += std::string("; a mod's demo.dat in place of disc ") + (modDemosSecond_ ? "2's" : "1's");
        return true;
    }

    bool read(uint64_t off, void* dst, uint32_t len) override {
        uint8_t* d = static_cast<uint8_t*>(dst);
        const uint64_t end = off + len;
        if (end > at_) return false;
        bool ok = true;
        while (off < end) {
            auto it = std::upper_bound(parts_.begin(), parts_.end(), off, [](uint64_t a, const Part& p) { return a < p.at; });
            const uint64_t next = it == parts_.end() ? end : std::min(end, it->at);
            uint32_t n = uint32_t(next - off);
            const Part* p = it == parts_.begin() ? nullptr : &*(it - 1);
            if (p && off < p->at + p->size) {
                n = uint32_t(std::min<uint64_t>(n, p->at + p->size - off));
                const uint64_t from = p->off + (off - p->at);
                if (p->src == kMade) memcpy(d, &made_[size_t(from)], n);
                else ok &= src_[p->src]->read(from, d, n);
            } else {
                memset(d, 0, n);  // (between two files)
            }
            off += n;
            d += n;
        }
        return ok;
    }
    uint64_t size() const override { return at_; }
    const char* kind() const override { return "both discs"; }
    uint32_t demoShift() const override { return demoShift_; }
    const std::vector<std::string>& secondStages() const override { return second_; }
    const std::string& summary() const override { return summary_; }

private:
    struct Part {
        uint64_t at, size;
        int src;
        uint64_t off;
    };
    std::unique_ptr<Image> src_[kSources];
    std::vector<uint8_t> made_;  // what is on neither disc: the header, the file table, the list of stages
    std::vector<Part> parts_;
    uint64_t at_ = 0;
    uint32_t demoShift_ = 0, files_ = 0;
    size_t stageCount_ = 0, modStageCount_ = 0;
    bool modDemosSecond_ = false;
    std::vector<std::string> second_;
    std::string summary_;

    uint32_t blob(uint32_t size) {
        const size_t b = up(made_.size(), 32);
        made_.resize(b + size);
        return uint32_t(b);
    }
    void add(int src, uint64_t off, uint64_t size) {
        if (size) parts_.push_back({at_, size, src, off});
        at_ += size;
    }
    static void lowest(const Node& n, uint64_t& off) {
        for (const Node& k : n.kids) {
            if (k.dir) lowest(k, off);
            else if (k.size) off = std::min<uint64_t>(off, k.off);
        }
    }
    static void merge(Node& a, const Node& b) {
        for (const Node& k : b.kids) {
            Node* same = child(a, k.name);
            if (!same) a.kids.push_back(k);
            else if (same->dir && k.dir) merge(*same, k);
        }
    }

    // stage.dat: the list, then every stage's data from where it is
    bool stages(Node& root, const Node& s1, const Node& s2, std::string& error) {
        std::vector<Stage> all, more;
        uint8_t head[16], h2[16];
        if (!readStages(*src_[kFirst], kFirst, s1.off, s1.size, all, head, error)) return error = "disc 1: " + error, false;
        if (!readStages(*src_[kSecond], kSecond, s2.off, s2.size, more, h2, error)) return error = "disc 2: " + error, false;
        const auto find = [&](const std::string& name) {
            return std::find_if(all.begin(), all.end(), [&](const Stage& s) { return s.name == name; });
        };
        for (const Stage& s : more)
            if (find(s.name) == all.end()) {
                all.push_back(s);
                second_.push_back(s.name);
            }
        if (src_[kModStages]) {
            more.clear();
            std::string e;
            if (!readStages(*src_[kModStages], kModStages, 0, src_[kModStages]->size(), more, h2, e)) return error = "a mod's file: " + e, false;
            for (const Stage& s : more) {
                if (const auto it = find(s.name); it != all.end()) *it = s;
                else all.push_back(s);
            }
            modStageCount_ = more.size();
        }
        if (all.size() > kMostStages) return error = "too many stages", false;
        stageCount_ = all.size();
        const uint32_t listSectors = uint32_t((16 + all.size() * 12 + kSector - 1) / kSector);
        const uint32_t list = blob(listSectors * kSector);
        memcpy(&made_[list], head, 16);
        made_[list + 6] = uint8_t(listSectors >> 8), made_[list + 7] = uint8_t(listSectors);
        made_[list + 8] = uint8_t(all.size() >> 8), made_[list + 9] = uint8_t(all.size());
        at_ = up(at_, 0x8000);
        const uint64_t start = at_;
        add(kMade, list, uint64_t(listSectors) * kSector);
        for (size_t i = 0; i < all.size(); i++) {
            const Stage& s = all[i];
            uint8_t* e = &made_[list + 16 + i * 12];
            memcpy(e, s.name.data(), std::min<size_t>(8, s.name.size()));
            put32(e + 8, uint32_t((at_ - start) / kSector));
            uint64_t have = uint64_t(s.sectors) * kSector;  // (a file may end inside its last sector)
            const uint64_t fileEnd = s.src == kModStages ? src_[kModStages]->size() : s.src == kFirst ? uint64_t(s1.off) + s1.size : uint64_t(s2.off) + s2.size;
            const uint64_t next = at_ + have;
            have = std::min(have, fileEnd - s.off);
            add(s.src, s.off, have);
            at_ = next;
        }
        file(root, "stage.dat", start);
        return true;
    }

    // demo.dat: disc 1's, then disc 2's from the next sector
    void demos(Node& root, const Node& d1, const Node& d2) {
        struct { int src; uint64_t off, size; } of[2] = {{kFirst, d1.off, d1.size}, {kSecond, d2.off, d2.size}};
        if (Image* mod = src_[kModDemos].get()) {
            int which = mod->size() == d1.size ? 0 : mod->size() == d2.size ? 1 : -1;
            if (which < 0) {  // (another length: the one it has more in common with)
                int same[2] = {};
                std::vector<uint8_t> a(kSector), b(kSector);
                for (int i = 0; i < 64; i++) {
                    const uint64_t s = mod->size() / kSector * uint64_t(i) / 64 * kSector;
                    if (!mod->read(s, a.data(), kSector)) continue;
                    for (int k = 0; k < 2; k++)
                        if (s + kSector <= of[k].size && src_[of[k].src]->read(of[k].off + s, b.data(), kSector) && a == b) same[k]++;
                }
                which = same[1] > same[0];
            }
            of[which] = {kModDemos, 0, mod->size()};
            modDemosSecond_ = which == 1;
        }
        at_ = up(at_, 0x8000);
        const uint64_t start = at_;
        add(of[0].src, of[0].off, of[0].size);
        at_ = up(at_, kSector);
        demoShift_ = uint32_t((at_ - start) / kSector);
        add(of[1].src, of[1].off, of[1].size);
        file(root, "demo.dat", start);
    }

    void file(Node& root, const char* name, uint64_t start) {
        Node* n = child(root, name);
        n->src = kMade;
        n->off = uint32_t(start);
        n->size = uint32_t(at_ - start);
    }

    // every other file, in the discs' order
    void place(Node& dir) {
        for (Node& k : dir.kids) {
            if (k.dir) {
                place(k);
            } else {
                files_++;
                if (k.src == kMade) continue;
                at_ = up(at_, 32);
                const uint64_t to = at_;
                add(k.src, k.off, k.size);
                k.off = uint32_t(to);
            }
        }
    }

    // the file table: 12 bytes an entry (kind and name; where / the folder around; length / the index after it)
    void table(const Node& root, uint8_t* hdr) {
        std::vector<uint8_t> entries;
        std::string names;
        std::map<std::string, uint32_t> known;  // (a name used twice is stored once)
        const auto put = [&](uint8_t kind, const std::string& name, uint32_t b, uint32_t c, bool isRoot) {
            uint32_t at = 0;
            if (!isRoot) {
                const auto [it, isNew] = known.try_emplace(name, uint32_t(names.size()));
                if (isNew) names.append(name.c_str(), name.size() + 1);
                at = it->second;
            }
            const size_t e = entries.size();
            entries.resize(e + 12);
            put32(&entries[e], uint32_t(kind) << 24 | at);
            put32(&entries[e + 4], b);
            put32(&entries[e + 8], c);
            return e;
        };
        const auto walk = [&](const auto& self, const Node& dir, uint32_t index) -> void {
            for (const Node& k : dir.kids) {
                if (k.dir) {
                    const size_t e = put(1, k.name, index, 0, false);
                    self(self, k, uint32_t(e / 12));
                    put32(&entries[e + 8], uint32_t(entries.size() / 12));
                } else {
                    put(0, k.name, k.off, k.size, false);
                }
            }
        };
        put(1, "", 0, 0, true);
        walk(walk, root, 0);
        put32(&entries[8], uint32_t(entries.size() / 12));
        const uint32_t size = uint32_t(entries.size() + names.size());
        const uint32_t b = blob(size);
        memcpy(&made_[b], entries.data(), entries.size());
        memcpy(&made_[b + entries.size()], names.data(), names.size());
        at_ = up(at_, 32);
        put32(hdr + 0x424, uint32_t(at_));
        put32(hdr + 0x428, size);
        put32(hdr + 0x42C, size);  // (the room it gets in memory: no other table comes later)
        add(kMade, b, size);
        at_ = up(at_, 0x8000);
    }
};

}  // namespace

std::unique_ptr<Image> openPlain(const std::string& path, std::string& error) {
#ifdef _WIN32
    FILE* f = _wfopen(std::filesystem::path(std::u8string(path.begin(), path.end())).c_str(), L"rb");
#else
    FILE* f = fopen(path.c_str(), "rb");
#endif
    if (!f) {
        error = "cannot open " + path;
        return nullptr;
    }
#ifdef _WIN32
    _fseeki64(f, 0, SEEK_END);
    const int64_t size = _ftelli64(f);
#else
    fseeko(f, 0, SEEK_END);
    const int64_t size = ftello(f);
#endif
    if (size <= 0) {
        fclose(f);
        error = path + " is empty";
        return nullptr;
    }
    return std::make_unique<Plain>(f, uint64_t(size));
}

std::unique_ptr<OneDisc> joinDiscs(std::unique_ptr<Image> first, std::unique_ptr<Image> second, std::unique_ptr<Image> modStages,
                                   std::unique_ptr<Image> modDemos, std::string& error) {
    auto j = std::make_unique<Joined>();
    if (!j->make(std::move(first), std::move(second), std::move(modStages), std::move(modDemos), error)) return nullptr;
    return j;
}

}  // namespace disc
