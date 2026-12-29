// mgsrecomp: translates the game's main.dol, and the modules layout.txt names (shared/mgso.rel,
// the game's own code), into C++ (one function per guest entry point).
//
//   mgsrecomp <disc image | main.dol> <config dir> <out dir> [--files N] [--region <ID>] [--hooks <hooks.txt>]
//
// One program can hold several releases of the game (USA GGSEA4, Europe GGSPA4, Japan GGSJA4): each
// is recompiled from its own disc with its own config dir (config/<ID>: its symbols.txt in its own
// addresses, tools/region_match.py; its layout.txt), into namespace rt::<ID>. --hooks: the hook list
// when the config dir has none (the USA one: hooks go by name).
//
// Writes <out>/funcs.h, <out>/code_NNN.cpp, <out>/table.cpp and <out>/functions.txt.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "analysis.h"
#include "emit.h"

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: mgsrecomp <main.dol> <config dir> <out dir> [--files N] [--region <ID>] [--hooks <file>]\n");
        return 2;
    }
    int files = 48;
    std::string region = "GGSEA4", hooksPath;
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--files") && i + 1 < argc) files = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--region") && i + 1 < argc) region = argv[++i];
        else if (!strcmp(argv[i], "--hooks") && i + 1 < argc) hooksPath = argv[++i];
    }

    const auto t0 = std::chrono::steady_clock::now();
    Image img;
    if (!img.load(argv[1])) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    Config cfg;
    cfg.region = region;
    if (!cfg.load(argv[2], hooksPath)) return 1;
    for (auto& n : cfg.notes) printf("  note: %s\n", n.c_str());
    for (uint32_t at : cfg.embedded) {
        if (!img.addEmbedded(at)) {
            fprintf(stderr, "no embedded image at %08X\n", at);
            return 1;
        }
    }
    for (auto& r : cfg.rels) {
        std::string err;
        if (!img.addRel(r.path, r.addr, r.bss, err)) {
            fprintf(stderr, "module %s: %s\n", r.path.c_str(), err.c_str());
            return 1;
        }
    }
    for (auto& s : img.sections)
        printf("  %-4s %08X-%08X %s\n", s.name.c_str(), s.addr, s.end(), s.text ? "text" : "data");
    Analysis an(img, cfg);
    an.run();
    for (auto& [e, f] : an.funcs)
        if (!f.lrTargets.empty()) {
            fprintf(stderr, "%08X puts one of its own addresses in LR and branches away: not supported by the register analysis\n", e);
            return 1;
        }
    // The register analysis sees jump tables and false entries the first pass cannot
    {
        NodeText text;
        for (int round = 0; round < 12; round++) {
            flow::Program p(img, an, cfg, text);
            std::set<uint32_t> inside;
            std::map<uint32_t, uint32_t> bases;
            p.check(inside, bases);
            if (!an.refine(bases, inside)) break;
        }
    }

    std::filesystem::create_directories(argv[3]);
    Emitter em(img, an, cfg);
    if (!em.write(argv[3], files)) return 1;
    // tools/decomp.py looks things up in the program too, and can't read disc images (in the build folder: never committed)
    if (region == "GGSEA4") {
        const std::string path = std::string(argv[3]) + "/linked.dol";
        const std::vector<uint8_t> dol = img.linkedDol();
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(dol.data()), std::streamsize(dol.size()));
        if (!out.flush()) {
            fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }
    }

    size_t insns = 0, tables = 0;
    for (auto& [e, f] : an.funcs) {
        insns += f.insns.size();
        tables += f.tables.size();
    }
    {
        std::ofstream lst(std::string(argv[3]) + "/functions.txt");
        for (auto& [e, f] : an.funcs) {
            char buf[128];
            snprintf(buf, sizeof buf, "%08X %6zu", e, f.insns.size());
            lst << buf;
            if (auto it = cfg.names.find(e); it != cfg.names.end()) lst << " " << it->second;
            lst << "\n";
        }
        for (auto& n : an.notes) lst << "# " << n << "\n";
        for (auto& n : em.program().notes) lst << "# " << n << "\n";
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("mgsrecomp: %zu functions, %zu instructions (with overlap), %zu jump tables, %zu notes, %.1fs\n",
           an.funcs.size(), insns, tables, an.notes.size(), secs);
    for (auto& [s, end] : an.codeLimit) printf("  code %08X-%08X\n", s, end);
    return 0;
}
