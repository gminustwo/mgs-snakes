// C++ emitter: one C++ function per guest entry point.
//
// The guest's registers are locals of the C++ function: rN, fN (and pN, a paired single's second
// lane; wN, the bits an lfs loaded), the condition register's bits as lt0 gt0 eq0 so0 .. so7, ctr
// and ca. They go to the Ctx and back only around calls and returns, and only the ones flow.cpp
// found to be needed there. What a node's text reads and writes is taken from the text itself
// (flow::Program::scanUses), so the two cannot disagree: a register is written as "rN = ", once
// per statement or chained ("f1 = p1 = ..."), everything else is a read. Names ending in _ are
// temporaries.
#include "emit.h"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>

#include "ppc.h"

using namespace ppc;
using flow::Addr;
using flow::FuncInfo;
using flow::NK;
using flow::Node;
using flow::RegSet;

namespace {

std::string fmt(const char* f, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, f);
    vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

std::string R(u32 n) { return fmt("r%u", n); }
std::string F(u32 n) { return fmt("f%u", n); }
std::string P(u32 n) { return fmt("p%u", n); }
std::string W(u32 n) { return fmt("w%u", n); }
std::string hex(u32 v) { return fmt("0x%08Xu", v); }
const char* const kCrNames[4] = {"lt", "gt", "eq", "so"};
std::string CB(u32 bit) { return fmt("%s%u", kCrNames[bit & 3], bit >> 2); }

// Branch condition for BO/BI (CTR decrement emitted separately).
std::string condText(u32 bo, u32 bi) {
    std::string ctr, crs;
    if (!(bo & 4)) ctr = (bo & 2) ? "ctr == 0" : "ctr != 0";
    if (!(bo & 0x10)) crs = (bo & 8) ? CB(bi) : "!" + CB(bi);
    if (ctr.empty() && crs.empty()) return "true";
    if (ctr.empty()) return crs;
    if (crs.empty()) return ctr;
    return "(" + ctr + ") && " + crs;
}

std::string trapCond(u32 to, const std::string& a, const std::string& b) {
    std::vector<std::string> t;
    if (to & 16) t.push_back(fmt("s32(%s) < s32(%s)", a.c_str(), b.c_str()));
    if (to & 8) t.push_back(fmt("s32(%s) > s32(%s)", a.c_str(), b.c_str()));
    if (to & 4) t.push_back(fmt("%s == %s", a.c_str(), b.c_str()));
    if (to & 2) t.push_back(fmt("u32(%s) < u32(%s)", a.c_str(), b.c_str()));
    if (to & 1) t.push_back(fmt("u32(%s) > u32(%s)", a.c_str(), b.c_str()));
    if (t.empty()) return "false";
    std::string s;
    for (size_t i = 0; i < t.size(); i++) s += (i ? " || " : "") + t[i];
    return s;
}

// a compare's result in CR field f
std::string cmpText(u32 f, const char* type, const std::string& a, const std::string& b) {
    return fmt("{ const %s a_ = %s, b_ = %s; lt%u = a_ < b_; gt%u = a_ > b_; eq%u = a_ == b_; so%u = c.so != 0; }", type, a.c_str(),
               b.c_str(), f, f, f, f);
}
std::string fcmpText(u32 f, const std::string& a, const std::string& b) {
    return fmt("{ const double a_ = %s, b_ = %s; lt%u = a_ < b_; gt%u = a_ > b_; eq%u = a_ == b_; so%u = __builtin_isunordered(a_, b_); }",
               a.c_str(), b.c_str(), f, f, f, f);
}
std::string recText(const std::string& r) { return " " + cmpText(0, "s32", "s32(" + r + ")", "0"); }
const char* const kCr1 = " lt1 = c.fpscr >> 31; gt1 = (c.fpscr >> 30) & 1; eq1 = (c.fpscr >> 29) & 1; so1 = (c.fpscr >> 28) & 1;";

// The text of one instruction
struct Text {
    const FuncInfo& fi;
    const Node& n;
    const u32 w, D, A, B, C;
    std::string out;

    Text(const FuncInfo& f, const Node& nd)
        : fi(f), n(nd), w(nd.w), D(rD(nd.w)), A(rA(nd.w)), B(rB(nd.w)), C(rC(nd.w)) {}

    // --- memory ---
    char cls() const {
        switch (n.cls) {
        case Addr::Direct: return 'D';
        case Addr::Vm: return 'V';
        default: return n.pc >= 0x80000000u ? 'C' : 'A';
        }
    }
    bool io() const { return n.cls == Addr::Io || n.cls == Addr::Pipe; }
    std::string ld(int bits, const std::string& ea) const {
        if (io()) return fmt("ioRead(%s, %d)", hex(n.caddr).c_str(), bits / 8);
        return fmt("ld%c%d(m, %s)", cls(), bits, ea.c_str());
    }
    std::string st(int bits, const std::string& ea, const std::string& v) const {
        if (n.cls == Addr::Pipe) return fmt("gp%d(%s);", bits, v.c_str());
        if (n.cls == Addr::Io) {
            if (bits == 64)
                return fmt("{ const u64 q_ = %s; ioWrite(%s, u32(q_ >> 32), 4); ioWrite(%s, u32(q_), 4); }", v.c_str(), hex(n.caddr).c_str(),
                           hex(n.caddr + 4).c_str());
            return fmt("ioWrite(%s, %s, %d);", hex(n.caddr).c_str(), v.c_str(), bits / 8);
        }
        return fmt("st%c%d(m, %s, %s);", cls(), bits, ea.c_str(), v.c_str());
    }
    static s32 disp(u32 w) {
        if (op(w) >= 56) {
            s32 d = s32(w & 0xFFF);
            return d & 0x800 ? d - 0x1000 : d;
        }
        return simm(w);
    }
    // the address: of a displacement form, of an indexed one
    std::string eaD() const {
        if (n.caddr) return fmt("0x%08Xull", n.caddr);
        if (A == 0) return fmt("0x%08Xull", u32(disp(w)));
        return fmt("EA(%s, %d)", R(A).c_str(), disp(w));
    }
    std::string eaX() const {
        if (n.caddr) return fmt("0x%08Xull", n.caddr);
        if (A == 0) return "u64(" + R(B) + ")";
        return fmt("EX(%s, %s)", R(A).c_str(), R(B).c_str());
    }
    // an update form: the access at ea_, then the base register
    void update(bool indexed, const std::string& body) {
        out = fmt("{ const u32 ea_ = %s + %s; %s %s = ea_; }", R(A).c_str(), indexed ? R(B).c_str() : hex(u32(disp(w))).c_str(), body.c_str(),
                  R(A).c_str());
    }
    void load(int bits, bool sext, bool idx, bool upd) {
        const std::string ea = upd ? "ea_" : idx ? eaX() : eaD();
        std::string v = ld(bits, ea);
        if (sext) v = "u32(s32(s16(" + v + ")))";
        const std::string s = R(D) + " = " + v + ";";
        if (upd) update(idx, s);
        else out = s;
    }
    void store(int bits, bool idx, bool upd) {
        const std::string s = st(bits, upd ? "ea_" : idx ? eaX() : eaD(), R(D));
        if (upd) update(idx, s);
        else out = s;
    }
    // lfs: its bits kept as loaded (wN), for an stfs of the same register; lfd
    void loadF(int bits, bool idx, bool upd) {
        const std::string ea = upd ? "ea_" : idx ? eaX() : eaD();
        std::string s;
        if (bits == 32)
            s = fmt("{ const u32 t_ = %s; %s = t_; %s = %s = s2dq(t_); }", ld(32, ea).c_str(), W(D).c_str(), F(D).c_str(), P(D).c_str());
        else if (io())
            s = fmt("%s = bdbl((u64(ioRead(%s, 4)) << 32) | ioRead(%s, 4));", F(D).c_str(), hex(n.caddr).c_str(), hex(n.caddr + 4).c_str());
        else s = fmt("%s = bdbl(%s);", F(D).c_str(), ld(64, ea).c_str());
        if (upd) update(idx, s);
        else out = s;
    }
    void storeF(int bits, bool idx, bool upd) {
        const std::string ea = upd ? "ea_" : idx ? eaX() : eaD();
        std::string v;
        if (bits == 64) v = fmt("dbits(%s)", F(D).c_str());
        else if (n.rawD) v = W(D);
        else if (n.sD) v = fmt("fbits(float(%s))", F(D).c_str());
        else v = fmt("d2s(%s)", F(D).c_str());
        const std::string s = st(bits, ea, v);
        if (upd) update(idx, s);
        else out = s;
    }
    void psq(bool store, bool idx, bool upd, bool one, u32 gqr) {
        const std::string ea = upd ? "ea_" : idx ? eaX() : eaD();
        const char k = io() ? 'C' : cls();
        const std::string q = gqr ? fmt(", c.gqr[%u]", gqr) : "", z = gqr ? "q" : "";
        std::string s;
        if (store)
            s = fmt("psqS%s%c(m, %s, %s%s, float(%s), %s);", z.c_str(), k, ea.c_str(), one ? "true" : "false", q.c_str(), F(D).c_str(),
                    one ? "0.0f" : ("float(" + P(D) + ")").c_str());
        else
            s = fmt("{ double x_, y_; psqL%s%c(m, %s, %s%s, x_, y_); %s = x_; %s = y_; }", z.c_str(), k, ea.c_str(), one ? "true" : "false",
                    q.c_str(), F(D).c_str(), P(D).c_str());
        if (upd) update(idx, s);
        else out = s;
    }

    // --- integer ---
    void set(u32 d, const std::string& e, bool rec) {
        out = R(d) + " = " + e + ";";
        if (rec) out += recText(R(d));
    }
    // a + b (+ cin) with the carry out
    void carry(u32 d, const std::string& a, const std::string& b, const std::string& cin, bool rec) {
        if (cin.empty())
            out = fmt("{ const u32 x_ = %s, y_ = %s; %s = x_ + y_; ca = u32(x_ + y_) < x_; }", a.c_str(), b.c_str(), R(d).c_str());
        else
            out = fmt("{ const u64 t_ = u64(u32(%s)) + u32(%s) + %s; %s = u32(t_); ca = (t_ >> 32) != 0; }", a.c_str(), b.c_str(), cin.c_str(),
                      R(d).c_str());
        if (rec) out += recText(R(d));
    }

    bool op31() {
        const std::string ra = R(A), rb = R(B), rs = R(D);
        const bool Rc = rc(w);
        if (oe(w) && (xo9(w) == 266 || xo9(w) == 40 || xo9(w) == 104 || xo9(w) == 235 || xo9(w) == 491 || xo9(w) == 459))
            return overflow();
        switch (xo9(w)) {
        case 266: set(D, ra + " + " + rb, Rc); return true;
        case 10: carry(D, ra, rb, "", Rc); return true;
        case 138: carry(D, ra, rb, "u32(ca)", Rc); return true;
        case 234: carry(D, ra, "0xFFFFFFFFu", "u32(ca)", Rc); return true;
        case 202: carry(D, ra, "0", "u32(ca)", Rc); return true;
        case 40: set(D, rb + " - " + ra, Rc); return true;
        case 8: carry(D, "~" + ra, rb, "1", Rc); return true;
        case 136: carry(D, "~" + ra, rb, "u32(ca)", Rc); return true;
        case 232: carry(D, "~" + ra, "0xFFFFFFFFu", "u32(ca)", Rc); return true;
        case 200: carry(D, "~" + ra, "0", "u32(ca)", Rc); return true;
        case 104: set(D, "0u - " + ra, Rc); return true;
        case 235: set(D, fmt("u32(s32(%s) * s32(%s))", ra.c_str(), rb.c_str()), Rc); return true;
        case 75: set(D, fmt("u32((s64(s32(%s)) * s32(%s)) >> 32)", ra.c_str(), rb.c_str()), Rc); return true;
        case 11: set(D, fmt("u32((u64(%s) * %s) >> 32)", ra.c_str(), rb.c_str()), Rc); return true;
        case 491: set(D, fmt("divw(s32(%s), s32(%s))", ra.c_str(), rb.c_str()), Rc); return true;
        case 459: set(D, fmt("divwu(%s, %s)", ra.c_str(), rb.c_str()), Rc); return true;
        }
        switch (xo10(w)) {
        case 0: out = cmpText(crfD(w), "s32", "s32(" + ra + ")", "s32(" + rb + ")"); return true;
        case 32: out = cmpText(crfD(w), "u32", ra, rb); return true;
        case 4:
            if (D == 31) out = fmt("trap(c, %s);", hex(n.pc).c_str());
            else out = fmt("if (%s) trap(c, %s);", trapCond(D, ra, rb).c_str(), hex(n.pc).c_str());
            return true;
        case 19: {  // mfcr: the caller's volatile fields are nobody's business, its saved ones are in the Ctx
            std::string e;
            for (u32 i = 0; i < 8; i++) {
                const bool entry = n.crEntry >> i & 1;
                const bool saved = i >= 2 && i <= 4;
                if (!saved && (entry || !(fi.written.c >> (4 * i) & 15))) continue;
                if (!e.empty()) e += " | ";
                if (entry) e += fmt("(u32(c.cr[%u] & 15) << %u)", i, 28 - 4 * i);
                else e += fmt("(u32(crPack(lt%u, gt%u, eq%u, so%u)) << %u)", i, i, i, i, 28 - 4 * i);
            }
            out = R(D) + " = " + (e.empty() ? "0" : e) + ";";
            return true;
        }
        case 144: {
            const u32 mask = (w >> 12) & 0xFF;
            out = fmt("{ const u32 t_ = %s;", rs.c_str());
            for (u32 i = 0; i < 8; i++)
                if (mask & (0x80u >> i))
                    for (u32 k = 0; k < 4; k++) out += fmt(" %s = (t_ >> %u) & 1;", CB(4 * i + k).c_str(), 31 - 4 * i - k);
            out += " }";
            return true;
        }
        case 512: {
            const u32 f = crfD(w);
            out = fmt("lt%u = c.so != 0; gt%u = c.ov != 0; eq%u = ca; so%u = false; c.so = c.ov = 0; ca = false;", f, f, f, f);
            return true;
        }
        case 20: out = fmt("c.resvAddr = u32(%s); %s = %s;", eaX().c_str(), R(D).c_str(), ld(32, eaX()).c_str()); return true;
        case 150: out = st(32, eaX(), rs) + " lt0 = false; gt0 = false; eq0 = true; so0 = c.so != 0;"; return true;
        case 23: load(32, false, true, false); return true;
        case 55: load(32, false, true, true); return true;
        case 87: load(8, false, true, false); return true;
        case 119: load(8, false, true, true); return true;
        case 279: load(16, false, true, false); return true;
        case 311: load(16, false, true, true); return true;
        case 343: load(16, true, true, false); return true;
        case 375: load(16, true, true, true); return true;
        case 534: out = fmt("%s = __builtin_bswap32(%s);", R(D).c_str(), ld(32, eaX()).c_str()); return true;
        case 790: out = fmt("%s = __builtin_bswap16(u16(%s));", R(D).c_str(), ld(16, eaX()).c_str()); return true;
        case 151: store(32, true, false); return true;
        case 183: store(32, true, true); return true;
        case 215: store(8, true, false); return true;
        case 247: store(8, true, true); return true;
        case 407: store(16, true, false); return true;
        case 439: store(16, true, true); return true;
        case 662: out = st(32, eaX(), "__builtin_bswap32(" + rs + ")"); return true;
        case 918: out = st(16, eaX(), "__builtin_bswap16(u16(" + rs + "))"); return true;
        case 535: loadF(32, true, false); return true;
        case 567: loadF(32, true, true); return true;
        case 599: loadF(64, true, false); return true;
        case 631: loadF(64, true, true); return true;
        case 663: storeF(32, true, false); return true;
        case 695: storeF(32, true, true); return true;
        case 727: storeF(64, true, false); return true;
        case 759: storeF(64, true, true); return true;
        case 983: out = st(32, eaX(), fmt("u32(dbits(%s))", F(D).c_str())); return true;
        case 28: set(A, rs + " & " + rb, Rc); return true;
        case 60: set(A, rs + " & ~" + rb, Rc); return true;
        case 444: set(A, D == B ? rs : rs + " | " + rb, Rc); return true;
        case 412: set(A, rs + " | ~" + rb, Rc); return true;
        case 316: set(A, rs + " ^ " + rb, Rc); return true;
        case 476: set(A, "~(" + rs + " & " + rb + ")", Rc); return true;
        case 124: set(A, "~(" + rs + " | " + rb + ")", Rc); return true;
        case 284: set(A, "~(" + rs + " ^ " + rb + ")", Rc); return true;
        case 24: set(A, "slw(" + rs + ", " + rb + ")", Rc); return true;
        case 536: set(A, "srw(" + rs + ", " + rb + ")", Rc); return true;
        case 792:
            out = fmt("{ const u32 s_ = %s, n_ = %s & 63; ca = srawCa(s_, n_); %s = srawV(s_, n_); }", rs.c_str(), rb.c_str(), ra.c_str());
            if (Rc) out += recText(ra);
            return true;
        case 824:
            out = fmt("{ const u32 s_ = %s; ca = (s_ >> 31) && (s_ & 0x%Xu); %s = u32(s32(s_) >> %u); }", rs.c_str(), B ? (1u << B) - 1 : 0,
                      ra.c_str(), B);
            if (Rc) out += recText(ra);
            return true;
        case 26: set(A, "cntlzw(" + rs + ")", Rc); return true;
        case 954: set(A, "u32(s32(s8(" + rs + ")))", Rc); return true;
        case 922: set(A, "u32(s32(s16(" + rs + ")))", Rc); return true;
        case 83: out = R(D) + " = c.msr;"; return true;
        case 146: out = fmt("c.r[1] = r1; mtmsr(c, %s, %s);", rs.c_str(), hex(n.pc).c_str()); return true;  // (may take an interrupt)
        case 210: out = fmt("mtsr(c, %u, %s);", A & 15, rs.c_str()); return true;
        case 242: out = fmt("mtsr(c, %s >> 28, %s);", rb.c_str(), rs.c_str()); return true;
        case 595: out = fmt("%s = mfsr(c, %u);", R(D).c_str(), A & 15); return true;
        case 659: out = fmt("%s = mfsr(c, %s >> 28);", R(D).c_str(), rb.c_str()); return true;
        case 339: {
            const u32 s = spr(w);
            if (s == 8) out = R(D) + " = c.lr;";
            else if (s == 9) out = R(D) + " = ctr;";
            else if (s == 1) out = R(D) + " = (c.so << 31) | (c.ov << 30) | (u32(ca) << 29) | c.xerBytes;";
            else if (s >= 912 && s <= 919) out = fmt("%s = c.gqr[%u];", R(D).c_str(), s - 912);
            else out = fmt("%s = mfspr(c, %u);", R(D).c_str(), s);
            return true;
        }
        case 467: {
            const u32 s = spr(w);
            if (s == 8) out = "c.lr = " + rs + ";";
            else if (s == 9) out = "ctr = " + rs + ";";
            else if (s == 1)
                out = fmt("{ const u32 t_ = %s; c.so = t_ >> 31; c.ov = (t_ >> 30) & 1; ca = (t_ >> 29) & 1; c.xerBytes = t_ & 0x7F; }", rs.c_str());
            else if (s == 912) out = fmt("setGqr0(c, %s);", rs.c_str());
            else if (s > 912 && s <= 919) out = fmt("c.gqr[%u] = %s;", s - 912, rs.c_str());
            else out = fmt("mtspr(c, %u, %s);", s, rs.c_str());
            return true;
        }
        case 371: out = fmt("%s = mftb(c, %u);", R(D).c_str(), spr(w)); return true;
        case 54: case 86: case 278: case 246: case 566: case 598: case 854: case 470: case 310: case 438:
            return true;  // dcbst dcbf dcbt dcbtst tlbsync sync eieio dcbi
        case 982: out = fmt("icbi(c, u32(%s));", eaX().c_str()); return true;  // (code_patch.cpp: mods that install code)
        case 306: out = fmt("tlbie(c, %s);", rb.c_str()); return true;
        case 1014: out = fmt("zero32%c(m, u32(%s));", n.cls == Addr::Direct ? 'D' : 'A', eaX().c_str()); return true;
        }
        return false;
    }
    // the forms that record overflow (the game has none): the sum or product, and OV and SO
    bool overflow() {
        const std::string a = R(A), b = R(B), d = R(D);
        switch (xo9(w)) {
        case 266: out = fmt("{ const u32 a_ = %s, b_ = %s, t_ = a_ + b_; c.ov = ((a_ ^ t_) & (b_ ^ t_)) >> 31; c.so |= c.ov; %s = t_; }", a.c_str(), b.c_str(), d.c_str()); break;
        case 40: out = fmt("{ const u32 a_ = ~%s, b_ = %s, t_ = a_ + b_ + 1; c.ov = ((a_ ^ t_) & (b_ ^ t_)) >> 31; c.so |= c.ov; %s = t_; }", a.c_str(), b.c_str(), d.c_str()); break;
        case 104: out = fmt("{ const u32 a_ = %s; c.ov = a_ == 0x80000000u; c.so |= c.ov; %s = 0u - a_; }", a.c_str(), d.c_str()); break;
        case 235: out = fmt("{ const s64 t_ = s64(s32(%s)) * s32(%s); c.ov = t_ != s32(t_); c.so |= c.ov; %s = u32(t_); }", a.c_str(), b.c_str(), d.c_str()); break;
        case 491: out = fmt("{ const u32 a_ = %s, b_ = %s; c.ov = b_ == 0 || (a_ == 0x80000000u && b_ == 0xFFFFFFFFu); c.so |= c.ov; %s = divw(s32(a_), s32(b_)); }", a.c_str(), b.c_str(), d.c_str()); break;
        case 459: out = fmt("{ const u32 a_ = %s, b_ = %s; c.ov = b_ == 0; c.so |= c.ov; %s = divwu(a_, b_); }", a.c_str(), b.c_str(), d.c_str()); break;
        default: return false;
        }
        if (rc(w)) out += recText(d);
        return true;
    }

    // --- floating point ---
    // an operand as the single it is known to hold
    std::string fl(u32 r) const { return "float(" + F(r) + ")"; }
    bool done(std::string s) {
        out = std::move(s);
        if (rc(w)) out += kCr1;
        return true;
    }
    bool fp59() {
        // Operands that hold singles: in single precision throughout. Sums, products and quotients
        // of singles round the same either way; the fused ones round once, as on the console.
        std::string e;
        const bool ab = n.sA && n.sB, ac = n.sA && n.sC, abc = ab && n.sC;
        auto bin = [&](const char* o, bool s, u32 x, u32 y) {
            return s ? fl(x) + o + fl(y) : "float(" + F(x) + o + F(y) + ")";
        };
        auto fma = [&](const char* neg, const char* sub) {
            return abc ? fmt("%s__builtin_fmaf(%s, %s, %s%s)", neg, fl(A).c_str(), fl(C).c_str(), sub, fl(B).c_str())
                       : fmt("%sfloat(fma_(%s, %s, %s%s))", neg, F(A).c_str(), F(C).c_str(), sub, F(B).c_str());
        };
        switch (xo5(w)) {
        case 18: e = bin(" / ", ab, A, B); break;
        case 20: e = bin(" - ", ab, A, B); break;
        case 21: e = bin(" + ", ab, A, B); break;
        case 22: e = fmt("float(__builtin_sqrt(%s))", F(B).c_str()); break;
        case 24: e = n.sB ? "1.0f / " + fl(B) : "float(1.0 / " + F(B) + ")"; break;
        case 25: e = bin(" * ", ac, A, C); break;
        case 28: e = fma("", "-"); break;
        case 29: e = fma("", ""); break;
        case 30: e = fma("-", "-"); break;
        case 31: e = fma("-", ""); break;
        default: return false;
        }
        return done(fmt("{ const float t_ = %s; %s = %s = double(t_); }", e.c_str(), F(D).c_str(), P(D).c_str()));
    }
    bool fp63() {
        const std::string d = F(D), a = F(A), b = F(B), cc = F(C);
        auto is = [&](const std::string& e) { return done(d + " = " + e + ";"); };
        switch (xo5(w)) {
        case 18: return is(a + " / " + b);
        case 20: return is(a + " - " + b);
        case 21: return is(a + " + " + b);
        case 22: return is("__builtin_sqrt(" + b + ")");
        case 23: return is(fmt("fsel(%s, %s, %s)", a.c_str(), cc.c_str(), b.c_str()));
        case 25: return is(a + " * " + cc);
        case 26: return is("1.0 / __builtin_sqrt(" + b + ")");
        case 28: return is(fmt("fma_(%s, %s, -%s)", a.c_str(), cc.c_str(), b.c_str()));
        case 29: return is(fmt("fma_(%s, %s, %s)", a.c_str(), cc.c_str(), b.c_str()));
        case 30: return is(fmt("-fma_(%s, %s, -%s)", a.c_str(), cc.c_str(), b.c_str()));
        case 31: return is(fmt("-fma_(%s, %s, %s)", a.c_str(), cc.c_str(), b.c_str()));
        }
        switch (xo10(w)) {
        // (the compare's copy in FPSCR is left out: nothing in the game reads FPCC)
        case 0: case 32: out = fcmpText(crfD(w), a, b); return true;
        case 12: return done(fmt("{ const float t_ = float(%s); %s = %s = double(t_); }", b.c_str(), d.c_str(), P(D).c_str()));
        case 14: return is(fmt("ctiwBits(fctiw(c, %s, false))", b.c_str()));
        case 15: return is(fmt("ctiwz(%s)", b.c_str()));
        case 38: return done(fmt("c.fpscr |= 0x%08Xu;", 0x80000000u >> D));
        case 70: return done(fmt("c.fpscr &= ~0x%08Xu;", 0x80000000u >> D));
        case 134: {
            const u32 sh = 28 - 4 * crfD(w);
            return done(fmt("c.fpscr = (c.fpscr & ~0x%08Xu) | 0x%08Xu;", 0xFu << sh, ((w >> 12) & 0xF) << sh));
        }
        case 711: {
            const u32 fm = (w >> 17) & 0xFF;
            u32 m = 0;
            for (int i = 0; i < 8; i++)
                if (fm & (0x80u >> i)) m |= 0xF0000000u >> (4 * i);
            return done(fmt("c.fpscr = (c.fpscr & ~0x%08Xu) | (u32(dbits(%s)) & 0x%08Xu);", m, b.c_str(), m));
        }
        case 583: return is("bdbl(0xFFF8000000000000ull | c.fpscr)");
        case 64: {
            const u32 f = crfD(w), sh = 28 - 4 * crfS(w);
            out = fmt("lt%u = (c.fpscr >> %u) & 1; gt%u = (c.fpscr >> %u) & 1; eq%u = (c.fpscr >> %u) & 1; so%u = (c.fpscr >> %u) & 1;", f, sh + 3,
                      f, sh + 2, f, sh + 1, f, sh);
            return true;
        }
        case 40: return is("fneg_(" + b + ")");
        case 72: return done(fmt("%s = %s; %s = %s;", W(D).c_str(), W(B).c_str(), d.c_str(), b.c_str()));  // (with an lfs's bits)
        case 136: return is("fnabs_(" + b + ")");
        case 264: return is("fabs_(" + b + ")");
        }
        return false;
    }
    // Paired singles: two lanes computed into temporaries (operands may alias the destination). The
    // second lanes always hold singles. The first may hold a double (a result of fmadd or lfd: the
    // game does that); the arithmetic then takes it whole and rounds the result.
    struct Op {
        std::string e;  // the register
        bool s;         // holds a single
        std::string f() const { return "float(" + e + ")"; }
    };
    bool ps() {
        const Op a0{F(A), n.sA}, b0{F(B), n.sB}, c0{F(C), n.sC}, a1{P(A), true}, b1{P(B), true}, c1{P(C), true};
        auto lanes = [&](const std::string& e0, const std::string& e1, bool wide = false) {
            return done(fmt("{ const %s t_ = %s; const float v_ = %s; %s = double(t_); %s = double(v_); }", wide ? "double" : "float", e0.c_str(),
                            e1.c_str(), F(D).c_str(), P(D).c_str()));
        };
        auto bin = [](const char* o, const Op& x, const Op& y) {
            return x.s && y.s ? x.f() + o + y.f() : "float(" + x.e + o + y.e + ")";
        };
        auto fma = [](const char* neg, const char* sub, const Op& x, const Op& y, const Op& z) {
            return x.s && y.s && z.s ? fmt("%s__builtin_fmaf(%s, %s, %s%s)", neg, x.f().c_str(), y.f().c_str(), sub, z.f().c_str())
                                     : fmt("%sfloat(fma_(%s, %s, %s%s))", neg, x.e.c_str(), y.e.c_str(), sub, z.e.c_str());
        };
        // a value moved: as it is
        auto mv = [](const Op& x) { return x.s ? x.f() : x.e; };
        switch (xo10(w)) {
        case 0: case 32: out = fcmpText(crfD(w), F(A), F(B)); return true;
        case 64: case 96: out = fcmpText(crfD(w), P(A), P(B)); return true;
        case 40: return lanes("-" + mv(b0), "-" + b1.f(), !b0.s);
        case 72: return lanes(mv(b0), b1.f(), !b0.s);
        case 136: return lanes("-__builtin_fabs(" + mv(b0) + ")", "-__builtin_fabsf(" + b1.f() + ")", !b0.s);
        case 264: return lanes("__builtin_fabs(" + mv(b0) + ")", "__builtin_fabsf(" + b1.f() + ")", !b0.s);
        case 528: return lanes(mv(a0), b0.f(), !a0.s);
        case 560: return lanes(mv(a0), b1.f(), !a0.s);
        case 592: return lanes(a1.f(), b0.f());
        case 624: return lanes(a1.f(), b1.f());
        case 1014: out = fmt("dcbzl(c, u32(%s));", eaX().c_str()); return true;
        }
        switch (xo5(w)) {
        case 10: return lanes(bin(" + ", a0, b1), c1.f());
        case 11: return lanes(mv(c0), bin(" + ", a0, b1), !c0.s);
        case 12: return lanes(bin(" * ", a0, c0), bin(" * ", a1, c0));
        case 13: return lanes(bin(" * ", a0, c1), bin(" * ", a1, c1));
        case 14: return lanes(fma("", "", a0, c0, b0), fma("", "", a1, c0, b1));
        case 15: return lanes(fma("", "", a0, c1, b0), fma("", "", a1, c1, b1));
        case 18: return lanes(bin(" / ", a0, b0), bin(" / ", a1, b1));
        case 20: return lanes(bin(" - ", a0, b0), bin(" - ", a1, b1));
        case 21: return lanes(bin(" + ", a0, b0), bin(" + ", a1, b1));
        case 23: {
            const bool s = c0.s && b0.s;
            return lanes(a0.e + " >= 0.0 ? " + (s ? c0.f() : c0.e) + " : " + (s ? b0.f() : b0.e), a1.f() + " >= 0.0f ? " + c1.f() + " : " + b1.f(), !s);
        }
        case 24: return lanes(b0.s ? "1.0f / " + b0.f() : "float(1.0 / " + b0.e + ")", "1.0f / " + b1.f());
        case 25: return lanes(bin(" * ", a0, c0), bin(" * ", a1, c1));
        case 26: return lanes("float(1.0 / __builtin_sqrt(" + b0.e + "))", "float(1.0 / __builtin_sqrt(" + b1.e + "))");
        case 28: return lanes(fma("", "-", a0, c0, b0), fma("", "-", a1, c1, b1));
        case 29: return lanes(fma("", "", a0, c0, b0), fma("", "", a1, c1, b1));
        case 30: return lanes(fma("-", "-", a0, c0, b0), fma("-", "-", a1, c1, b1));
        case 31: return lanes(fma("-", "", a0, c0, b0), fma("-", "", a1, c1, b1));
        }
        const u32 x6 = (w >> 1) & 0x3F;
        if (x6 == 6 || x6 == 7 || x6 == 38 || x6 == 39) {
            psq(x6 & 1, true, x6 >= 38, (w >> 10) & 1, (w >> 7) & 7);
            return true;
        }
        return false;
    }

    bool insn() {
        switch (op(w)) {
        case 3: out = fmt("if (%s) trap(c, %s);", trapCond(D, R(A), hex(u32(simm(w)))).c_str(), hex(n.pc).c_str()); return true;
        case 4: return ps();
        case 7: set(D, fmt("u32(s32(%s) * %d)", R(A).c_str(), simm(w)), false); return true;
        case 8: carry(D, "~" + R(A), hex(u32(simm(w))), "1", false); return true;
        case 10: out = cmpText(crfD(w), "u32", R(A), hex(uimm(w))); return true;
        case 11: out = cmpText(crfD(w), "s32", "s32(" + R(A) + ")", fmt("%d", simm(w))); return true;
        case 12: case 13: carry(D, R(A), hex(u32(simm(w))), "", op(w) == 13); return true;
        case 14: set(D, A ? R(A) + " + " + hex(u32(simm(w))) : hex(u32(simm(w))), false); return true;
        case 15: set(D, A ? R(A) + " + " + hex(uimm(w) << 16) : hex(uimm(w) << 16), false); return true;
        case 16: out = fmt("c.lr = %s;", hex(n.pc + 4).c_str()); return true;  // bcl $+4: reads the PC
        case 17: out = "pipeSync();"; return true;  // sc (PPCSync): what is in the gather pipe goes on
        case 19:
            switch (xo10(w)) {
            case 0:
                for (u32 k = 0; k < 4; k++) out += fmt("%s = %s; ", CB(4 * crfD(w) + k).c_str(), CB(4 * crfS(w) + k).c_str());
                return true;
            case 150: return true;  // isync
            case 33: out = fmt("%s = !(%s || %s);", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            case 129: out = fmt("%s = %s && !%s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            case 193:
                if (A == B) out = CB(D) + " = false;";
                else out = fmt("%s = %s != %s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str());
                return true;
            case 225: out = fmt("%s = !(%s && %s);", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            case 257: out = fmt("%s = %s && %s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            case 289:
                if (A == B) out = CB(D) + " = true;";
                else out = fmt("%s = %s == %s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str());
                return true;
            case 417: out = fmt("%s = %s || !%s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            case 449: out = fmt("%s = %s || %s;", CB(D).c_str(), CB(A).c_str(), CB(B).c_str()); return true;
            }
            return false;
        case 20: {
            const u32 m = rotMask(C, (w >> 1) & 31);
            set(A, fmt("(rotl(%s, %u) & %s) | (%s & %s)", R(D).c_str(), B, hex(m).c_str(), R(A).c_str(), hex(~m).c_str()), rc(w));
            return true;
        }
        case 21: {
            const u32 m = rotMask(C, (w >> 1) & 31);
            set(A, B == 0 ? fmt("%s & %s", R(D).c_str(), hex(m).c_str()) : fmt("rotl(%s, %u) & %s", R(D).c_str(), B, hex(m).c_str()), rc(w));
            return true;
        }
        case 23: set(A, fmt("rotl(%s, %s) & %s", R(D).c_str(), R(B).c_str(), hex(rotMask(C, (w >> 1) & 31)).c_str()), rc(w)); return true;
        case 24:
            if (A == D && uimm(w) == 0) return true;  // nop
            set(A, uimm(w) ? R(D) + " | " + hex(uimm(w)) : R(D), false);
            return true;
        case 25: set(A, R(D) + " | " + hex(uimm(w) << 16), false); return true;
        case 26: set(A, R(D) + " ^ " + hex(uimm(w)), false); return true;
        case 27: set(A, R(D) + " ^ " + hex(uimm(w) << 16), false); return true;
        case 28: set(A, R(D) + " & " + hex(uimm(w)), true); return true;
        case 29: set(A, R(D) + " & " + hex(uimm(w) << 16), true); return true;
        case 31: return op31();
        case 32: load(32, false, false, false); return true;
        case 33: load(32, false, false, true); return true;
        case 34: load(8, false, false, false); return true;
        case 35: load(8, false, false, true); return true;
        case 40: load(16, false, false, false); return true;
        case 41: load(16, false, false, true); return true;
        case 42: load(16, true, false, false); return true;
        case 43: load(16, true, false, true); return true;
        case 36: store(32, false, false); return true;
        case 37: store(32, false, true); return true;
        case 38: store(8, false, false); return true;
        case 39: store(8, false, true); return true;
        case 44: store(16, false, false); return true;
        case 45: store(16, false, true); return true;
        case 46: case 47:
            if (io()) return false;
            out = fmt("{ const u64 ea_ = %s;", eaD().c_str());
            for (u32 r = D; r < 32; r++) {
                const std::string ea = fmt("ea_ + %u", (r - D) * 4);
                out += " " + (op(w) == 46 ? R(r) + " = " + ld(32, ea) + ";" : st(32, ea, R(r)));
            }
            out += " }";
            return true;
        case 48: loadF(32, false, false); return true;
        case 49: loadF(32, false, true); return true;
        case 50: loadF(64, false, false); return true;
        case 51: loadF(64, false, true); return true;
        case 52: storeF(32, false, false); return true;
        case 53: storeF(32, false, true); return true;
        case 54: storeF(64, false, false); return true;
        case 55: storeF(64, false, true); return true;
        case 56: case 57: case 60: case 61:
            psq(op(w) >= 60, false, op(w) & 1, (w >> 15) & 1, (w >> 12) & 7);
            return true;
        case 59: return fp59();
        case 63: return fp63();
        }
        return false;
    }
};

template <class Fn>
void eachBit(u32 m, Fn fn) {
    for (u32 i = 0; i < 32; i++)
        if (m >> i & 1) fn(i);
}

// registers to the Ctx / from it
std::string flushText(const RegSet& s) {
    std::string o;
    eachBit(s.g, [&](u32 i) { o += fmt("c.r[%u] = r%u; ", i, i); });
    eachBit(s.f, [&](u32 i) { o += fmt("c.f[%u] = f%u; ", i, i); });
    eachBit(s.p, [&](u32 i) { o += fmt("c.ps1[%u] = p%u; ", i, i); });
    for (u32 i = 0; i < 8; i++) {
        const u32 b = (s.c >> (4 * i)) & 15;
        if (b == 15) o += fmt("c.cr[%u] = crPack(lt%u, gt%u, eq%u, so%u); ", i, i, i, i, i);
        else if (b) eachBit(b, [&](u32 k) { o += fmt("c.setcrbit(%u, %s); ", 4 * i + k, CB(4 * i + k).c_str()); });
    }
    if (s.x & flow::kXCtr) o += "c.ctr = ctr; ";
    if (s.x & flow::kXCa) o += "c.ca = ca; ";
    return o;
}
std::string crLoad(u32 bit) { return fmt("(c.cr[%u] >> %u) & 1", bit >> 2, 3 - (bit & 3)); }
std::string reloadText(const RegSet& s) {
    std::string o;
    eachBit(s.g, [&](u32 i) { o += fmt(" r%u = c.r[%u];", i, i); });
    eachBit(s.f, [&](u32 i) { o += fmt(" f%u = c.f[%u];", i, i); });
    eachBit(s.p, [&](u32 i) { o += fmt(" p%u = c.ps1[%u];", i, i); });
    eachBit(s.c, [&](u32 i) { o += " " + CB(i) + " = " + crLoad(i) + ";"; });
    if (s.x & flow::kXCtr) o += " ctr = c.ctr;";
    if (s.x & flow::kXCa) o += " ca = c.ca != 0;";
    return o;
}

}  // namespace

// ------------------------------------------------------------------------------------------
void NodeText::text(const FuncInfo& fi, Node& n) const {
    n.pre.clear();
    n.cond.clear();
    n.expr.clear();
    const u32 w = n.w;
    if (n.k == NK::Op) {
        Text t(fi, n);
        if (!t.insn()) t.out = fmt("illegal(c, %s, %s);", hex(n.pc).c_str(), hex(w).c_str());
        n.pre = std::move(t.out);
        return;
    }
    if (op(w) == 16 || (op(w) == 19 && (xo10(w) == 16 || xo10(w) == 528))) {
        const bool ctrBranch = op(w) == 19 && xo10(w) == 528;
        const u32 bo = ctrBranch ? BO(w) | 4 : BO(w);
        if (!(bo & 4)) n.pre = "ctr = ctr - 1;";
        const std::string c = condText(bo, BI(w));
        if (c != "true") n.cond = c;
        if (ctrBranch) n.expr = "ctr";
        else if (op(w) == 19 && n.k == NK::Dispatch) n.expr = "c.lr";
    }
}

std::string Emitter::fn(u32 a) const { return fmt("f_%08X", a); }

void Emitter::function(const Function& f, std::string& o, const std::string& name, size_t index) const {
    const FuncInfo& fi = prog_.info(f.entry);
    std::vector<flow::Live> live;
    std::vector<RegSet> dirty;
    prog_.liveness(fi, live);
    prog_.dirtiness(fi, live, dirty);
    const size_t N = fi.nodes.size();
    auto falls = [](const Node& n) { return n.k == NK::Op || n.k == NK::Call || n.k == NK::Dispatch || n.conditional; };
    std::vector<uint8_t> label(N, 0);
    for (size_t i = 0; i < N; i++) {
        const Node& n = fi.nodes[i];
        if (n.k == NK::Jump) label[size_t(n.to)] = 1;
        for (auto& c : n.cases)
            if (c.second >= 0) label[size_t(c.second)] = 1;
        if (falls(n) && n.next != int(i) + 1) label[size_t(n.next)] = 1;
    }
    if (fi.entry != 0) label[size_t(fi.entry)] = 1;

    std::string body;
    bool usesJb = false;
    u32 inl = 0;
    // interrupts are taken on the guest's stack: r1 has to be right
    auto irq = [&](u32 pc, const char* call) {
        return fmt("%s%s(c, %s);", fi.touched.g & 2 ? "c.r[1] = r1; " : "", call, hex(pc).c_str());
    };
    for (size_t i = 0; i < N; i++) {
        const Node& n = fi.nodes[i];
        if (label[i]) body += fmt("N_%zu:;\n", i);
        if (n.inlined != inl) {
            inl = n.inlined;
            body += inl ? fmt("    // --- %08X expanded\n", inl) : std::string("    // ---\n");
        }
        body += fmt("    // %08X: %08X\n", n.pc, n.w);
        if (!n.pre.empty()) body += "    " + n.pre + "\n";
        const RegSet now = dirty[i] | n.def;
        std::string act;
        switch (n.k) {
        case NK::Op: break;
        case NK::Jump:
            if (n.idle) act = irq(fi.nodes[size_t(n.to)].pc, "idleWait") + " ";
            else if (n.poll) act = "if (g_irqPending) [[unlikely]] { " + irq(fi.nodes[size_t(n.to)].pc, "safepoint") + " } ";
            if (act.empty() && !n.conditional && n.to == int(i) + 1) break;
            act += fmt("goto N_%d;", n.to);
            break;
        case NK::Call: {
            const bool known = an_.funcs.count(n.target) != 0;
            act = fmt("c.lr = %s; ", hex(n.pc + 4).c_str()) + flushText(prog_.flushSet(fi, n, now));
            if (n.cold) {
                act = "{ SavedRegs s_; coldSave(c, s_); " + act + fn(n.target) + "(c); coldBack(c, s_); }";
            } else if (n.saveCtx && known) {
                act += fmt("RT_SAVECTX_CALL(c, %s, jb);", fn(n.target).c_str());
                usesJb = true;
            } else {
                act += known ? fn(n.target) + "(c);" : fmt("dispatch(c, %s);", hex(n.target).c_str());
            }
            act += reloadText(prog_.reloadSet(fi, n, live));
            break;
        }
        case NK::Dispatch:
            act = fmt("{ const u32 t_ = %s; c.lr = %s; ", n.expr.c_str(), hex(n.pc + 4).c_str()) + flushText(prog_.flushSet(fi, n, now)) +
                  "callPtr(c, t_);" + reloadText(prog_.reloadSet(fi, n, live)) + " }";
            break;
        case NK::Ret: act = flushText(prog_.flushSet(fi, n, now)) + "return;"; break;
        case NK::Tail:
            act = flushText(prog_.flushSet(fi, n, now)) +
                  (an_.funcs.count(n.target) ? fn(n.target) + "(c);" : fmt("dispatch(c, %s);", hex(n.target).c_str())) + " return;";
            break;
        case NK::DispTail: act = flushText(prog_.flushSet(fi, n, now)) + "callPtr(c, ctr); return;"; break;
        case NK::Switch:
            act = "switch (ctr) {";
            for (auto& [t, to] : n.cases)
                if (to >= 0) act += fmt(" case %s: goto N_%d;", hex(t).c_str(), to);
            // (the code checked the index against the table's size)
            act += " default: " + flushText(prog_.flushSet(fi, n, now)) + fmt("strayJump(c, ctr, %s); return; }", hex(n.pc).c_str());
            break;
        case NK::End:
            act = flushText(prog_.flushSet(fi, n, now));
            if (flowOf(n.w) == Flow::Rfi) act += fmt("rfi(c, %s);", hex(n.pc).c_str());
            else act += fmt("illegal(c, %s, %s);", hex(n.pc).c_str(), hex(n.w).c_str());
            break;
        }
        if (!act.empty()) {
            if (n.guard) body += fmt("    if (g_fnFlags[%u]) [[unlikely]] { ", index_.at(n.guard)) + act + " }\n";
            else if (n.conditional) body += "    if (" + n.cond + ") { " + act + " }\n";
            else body += "    " + act + "\n";
        }
        if (falls(n) && n.next != int(i) + 1) body += fmt("    goto N_%d;\n", n.next);
    }

    // the locals: what is read before it is written comes from the Ctx
    std::string decl;
    auto declare = [&](const char* type, u32 used, u32 loaded, const char* local, const char* ctx) {
        std::string d;
        eachBit(used, [&](u32 i) {
            d += fmt("%s%s%u = ", d.empty() ? "" : ", ", local, i) + (loaded >> i & 1 ? fmt("c.%s[%u]", ctx, i) : std::string("0"));
        });
        if (!d.empty()) decl += fmt("    %s ", type) + d + ";\n";
    };
    const RegSet& t = fi.touched;
    const RegSet& e = fi.entryLive;
    declare("u32", t.g, e.g, "r", "r");
    declare("double", t.f, e.f, "f", "f");
    declare("double", t.p, e.p, "p", "ps1");
    if (t.c) {
        std::string d;
        eachBit(t.c, [&](u32 i) { d += (d.empty() ? "" : ", ") + CB(i) + " = " + (e.c >> i & 1 ? crLoad(i) : std::string("false")); });
        decl += "    bool " + d + ";\n";
    }
    if (t.x & flow::kXCtr) decl += fmt("    u32 ctr = %s;\n", e.x & flow::kXCtr ? "c.ctr" : "0");
    if (t.x & flow::kXCa) decl += fmt("    bool ca = %s;\n", e.x & flow::kXCa ? "c.ca != 0" : "false");
    {
        u32 raw = 0;  // the wN in use
        for (const Node& n : fi.nodes)
            for (size_t p = n.pre.find('w'); p != std::string::npos; p = n.pre.find('w', p + 1)) {
                if (p && (isalnum((unsigned char)(n.pre[p - 1])) || n.pre[p - 1] == '_' || n.pre[p - 1] == '.')) continue;
                if (p + 1 >= n.pre.size() || !isdigit((unsigned char)(n.pre[p + 1]))) continue;
                const u32 k = u32(atoi(n.pre.c_str() + p + 1));
                if (k < 32) raw |= 1u << k;
            }
        std::string d;
        eachBit(raw, [&](u32 i) { d += fmt("%sw%u = 0", d.empty() ? "" : ", ", i); });
        if (!d.empty()) decl += "    u32 " + d + ";\n";
    }
    // (left out where a function of the decompilation takes its place: tools/decomp.py)
    o += fmt("#ifndef R2_DECOMP_%08X\n", f.entry);
    o += "void " + name + "(Ctx& __restrict c) {\n";
    // the function's flag (g_fnFlags, its index in the table): traced (R2_TRACE, R2_LOGFN, the
    // watchdog) or its code changed by a mod or on the disc (code_patch.cpp) - then the runtime
    // may run it in the interpreter instead, from the code in guest memory
    o += fmt("    if (g_fnFlags[%zu]) [[unlikely]] {\n        if (fnEntry(c, %s, %zu)) return;\n    }\n", index,
             hex(f.entry).c_str(), index);
    o += "    u8* const m = g_base;\n";
    if (usesJb) o += "    JmpBuf jb;\n";
    o += decl;
    if (fi.entry != 0) o += fmt("    goto N_%d;\n", fi.entry);
    o += body;
    o += "}\n#endif\n\n";
}

bool Emitter::write(const std::string& outDir, int files) {
    std::vector<const Function*> list;
    for (auto& [e, f] : an_.funcs) index_[e] = u32(list.size()), list.push_back(&f);

    // header: the hooks (hle_<name>, src/runtime) are shared by every release; the release's own
    // code and its functions' flags live in namespace rt::<release> (one program holds several)
    const std::string& region = cfg_.region;
    {
        std::string h = "// Generated by mgsrecomp. Do not edit.\n#pragma once\n#include \"gen.h\"\n";
        // the functions the decompilation has instead, of this release only (other releases' folders are on the include path too)
        const std::string d = "\"../" + region + "/decomp.h\"";
        h += "#if defined(R2_DECOMP) && __has_include(" + d + ")\n#include " + d + "\n#endif\n\nnamespace rt {\n";
        for (auto& [a, n] : cfg_.hooks) h += "void hle_" + n + "(Ctx& c);\n";
        h += "namespace " + region + " {\nextern u8 g_fnFlags[];\n";
        for (auto* f : list) {
            h += "void " + fn(f->entry) + "(Ctx& c);";
            if (auto it = cfg_.names.find(f->entry); it != cfg_.names.end()) h += "  // " + it->second;
            h += "\n";
            if (cfg_.hooks.count(f->entry)) h += "void " + fn(f->entry) + "_orig(Ctx& c);\n";
        }
        h += "}  // namespace " + region + "\n}  // namespace rt\n";
        if (!writeFile(outDir + "/funcs.h", h)) return false;
    }
    // What the functions hand to each other, for tools/decomp.py: address, index in the table (g_fnFlags), kind (h hooked,
    // s returns twice, k a hook names a place inside, n no interrupts in its loop), the registers read from the caller (GPRs, FPRs)
    {
        std::string t;
        for (size_t index = 0; index < list.size(); index++) {
            const Function* f = list[index];
            const FuncInfo& fi = prog_.info(f->entry);
            std::string kind = "-";
            if (cfg_.hooks.count(f->entry)) kind += 'h';
            if (cfg_.saveCtx.count(f->entry)) kind += 's';
            for (auto& [places, k] : {std::pair{&cfg_.idleLoops, 'k'}, std::pair{&cfg_.noPollLoops, 'n'}, std::pair{&cfg_.extraEntries, 'k'}})
                for (u32 a : *places)
                    if (std::binary_search(f->insns.begin(), f->insns.end(), a)) kind += k;
            const RegSet in = fi.in - fi.inWeak;
            t += fmt("%08X %zu %s %08X %08X\n", f->entry, index, kind.c_str(), in.g, in.f);
            // and what it reads after a call: > callee, GPRs, FPRs
            std::vector<flow::Live> live;
            prog_.liveness(fi, live);
            for (const Node& n : fi.nodes) {
                if (n.k != NK::Call && n.k != NK::Dispatch) continue;
                // (read by its own instructions; r3 also by handing it on, as f(g()) does)
                RegSet r = prog_.reloadSet(fi, n, live);
                if (n.next >= 0) {
                    const RegSet own = live[size_t(n.next)].s;
                    r.f &= own.f;
                    r.g &= own.g | 8;
                }
                if (r.g || r.f) t += fmt("> %08X %08X %08X\n", n.k == NK::Call ? n.target : 0u, r.g, r.f);
            }
        }
        if (!writeFile(outDir + "/interface.txt", t)) return false;
    }
    // bodies, split by instruction count
    size_t total = 0;
    for (auto* f : list) total += f->insns.size();
    const size_t per = total / size_t(files) + 1;
    int file = 0;
    size_t acc = 0;
    std::string o;
    auto flush = [&]() -> bool {
        if (o.empty()) return true;
        std::string full = "// Generated by mgsrecomp. Do not edit.\n#include \"funcs.h\"\n\nnamespace rt::" + region + " {\n\n" + o +
                           "}  // namespace rt::" + region + "\n";
        o.clear();
        return writeFile(outDir + fmt("/code_%03d.cpp", file++), full);
    };
    for (size_t index = 0; index < list.size(); index++) {
        const Function* f = list[index];
        if (auto it = cfg_.hooks.find(f->entry); it != cfg_.hooks.end()) {
            o += "void " + fn(f->entry) + "(Ctx& c) { hle_" + it->second + "(c); }\n";
            function(*f, o, fn(f->entry) + "_orig", index);
        } else {
            function(*f, o, fn(f->entry), index);
        }
        acc += f->insns.size();
        if (acc >= per) {
            if (!flush()) return false;
            acc = 0;
        }
    }
    if (!flush()) return false;
    for (; file < files; file++)  // keep the file set stable for the build system
        if (!writeFile(outDir + fmt("/code_%03d.cpp", file), "// empty\n")) return false;

    // function table + names
    {
        std::string t = "// Generated by mgsrecomp. Do not edit.\n#include \"funcs.h\"\n#include \"table.h\"\n\nnamespace rt {\nnamespace " +
                        region + " {\n";
        t += "static const FuncEntry g_funcTable[] = {\n";
        for (auto* f : list) t += fmt("    {%s, %s},\n", hex(f->entry).c_str(), fn(f->entry).c_str());
        t += "};\n";
        t += fmt("u8 g_fnFlags[%zu] = {};\n", list.size());
        // each function's code as this build translated it: the words from its first to its last
        // instruction (FNV-1a 64 of their bytes, big-endian), in table order. The runtime compares
        // the code the game loads, and what mods write into it, with this.
        t += "static const FuncRange g_funcRange[] = {\n";
        for (auto* f : list) {
            u32 lo = f->entry, hi = f->entry + 4;
            for (u32 pc : f->insns) lo = std::min(lo, pc), hi = std::max(hi, pc + 4);
            unsigned long long h = 0xCBF29CE484222325ull;
            for (u32 a = lo; a < hi; a += 4) {
                const u32 w = img_.word(a);
                for (int k = 3; k >= 0; k--) h = (h ^ ((w >> (8 * k)) & 0xFF)) * 0x100000001B3ull;
            }
            t += fmt("    {%s, %s, 0x%016llXull},\n", hex(lo).c_str(), hex(hi).c_str(), h);
        }
        t += "};\n";
        t += "static const SymName g_symNames[] = {\n";
        for (auto& [a, n] : cfg_.names) t += fmt("    {%s, \"%s\"},\n", hex(a).c_str(), n.c_str());
        t += "    {0, nullptr},\n};\n";
        t += "static const FuncEntry g_origTable[] = {\n";
        for (auto& [a, n] : cfg_.hooks)
            if (an_.funcs.count(a)) t += fmt("    {%s, %s_orig},\n", hex(a).c_str(), fn(a).c_str());
        t += "    {0, nullptr},\n};\n";
        // modules linked ahead of time (layout.txt rel): the runtime checks the game links them
        // at these addresses (hle_OSLink)
        t += "static const RelModule g_relModules[] = {\n";
        for (size_t i = 0; i < cfg_.rels.size(); i++) {
            const auto& r = cfg_.rels[i];
            const unsigned long long h = i < img_.relHashes.size() ? img_.relHashes[i] : 0;
            t += fmt("    {%s, %s, \"%s\", 0x%016llXull},\n", hex(r.addr).c_str(), hex(r.bss).c_str(), r.path.c_str(), h);
        }
        t += "    {0, 0, nullptr, 0},\n};\n";
        t += "}  // namespace " + region + "\n\n";
        // the release's tables (table.h); main.dol's hash: the runtime compares the disc's with it
        t += "extern const RegionCode g_region_" + region + ";\n";
        t += "const RegionCode g_region_" + region + " = {\"" + region + "\", " + region + "::g_funcTable, u32(sizeof(" + region +
             "::g_funcTable) / sizeof(" + region + "::g_funcTable[0])), " + region + "::g_fnFlags, " + region + "::g_funcRange, " +
             region + "::g_symNames, " + region + "::g_origTable, " + region + "::g_relModules, " +
             fmt("0x%016llXull};\n", (unsigned long long)img_.dolHash);
        t += "}  // namespace rt\n";
        if (!writeFile(outDir + "/table.cpp", t)) return false;
    }
    return true;
}

bool Emitter::writeFile(const std::string& path, const std::string& text) {
    // Only rewrite when the content changes (keeps incremental builds fast).
    {
        std::ifstream in(path, std::ios::binary);
        if (in) {
            std::string old((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (old == text) return true;
        }
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        fprintf(stderr, "cannot write %s\n", path.c_str());
        return false;
    }
    out << text;
    return bool(out);
}
