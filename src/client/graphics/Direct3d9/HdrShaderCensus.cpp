// HdrShaderCensus.cpp -- see HdrShaderCensus.h.  Written from the D3D9 shader token format and the pixel shader instruction reference of the Direct3D 9
// documentation (version, instruction and parameter tokens, register types, swizzles, source and result modifiers, the instructions' arithmetic); the
// range analysis is plain interval arithmetic.  No code from any other project.
#include "HdrShaderCensus.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>

namespace Direct3d9
{
    namespace HdrShaderCensus
    {
        namespace
        {
            enum : uint32_t
            {
                kNop = 0x00, kMov = 0x01, kAdd = 0x02, kSub = 0x03, kMad = 0x04, kMul = 0x05, kRcp = 0x06, kRsq = 0x07, kDp3 = 0x08, kDp4 = 0x09,
                kMin = 0x0a, kMax = 0x0b, kSlt = 0x0c, kSge = 0x0d, kExp = 0x0e, kLog = 0x0f, kLrp = 0x12, kFrc = 0x13, kDcl = 0x1f, kPow = 0x20,
                kAbs = 0x23, kNrm = 0x24, kSincos = 0x25, kDefb = 0x2f, kDefi = 0x30,
                kTexcoord = 0x40, kTexkill = 0x41, kTex = 0x42, kTexbem = 0x43, kTexbeml = 0x44, kTexreg2ar = 0x45, kTexreg2gb = 0x46,
                kTexm3x2pad = 0x47, kTexm3x2tex = 0x48, kTexm3x3pad = 0x49, kTexm3x3tex = 0x4a, kTexm3x3spec = 0x4c, kTexm3x3vspec = 0x4d,
                kCnd = 0x50, kDef = 0x51, kTexreg2rgb = 0x52, kTexdp3tex = 0x53, kCmp = 0x58, kDp2add = 0x5a, kTexldd = 0x5d, kSetp = 0x5e,
                kTexldl = 0x5f,
                kPhase = 0xfffd, kComment = 0xfffe, kEnd = 0xffff,
            };
            enum : unsigned { kTemp = 0, kInput = 1, kConst = 2, kTexture = 3, kColorOut = 8 };

            bool isFlowControl(uint32_t op)
            {
                // call callnz loop ret endloop label (0x19 .. 0x1e), rep endrep if ifc else endif break breakc (0x26 .. 0x2d), breakp (0x60)
                return (op >= 0x19 && op <= 0x1e) || (op >= 0x26 && op <= 0x2d) || op == 0x60;
            }

            // instructions whose first parameter is not a register they write
            bool writesNoRegister(uint32_t op) { return op == kNop || op == kTexkill || isFlowControl(op); }

            unsigned registerType(uint32_t parameter) { return ((parameter >> 28) & 7u) | ((parameter >> 8) & 0x18u); }
            unsigned registerNumber(uint32_t parameter) { return parameter & 0x7ffu; }

            // ---- interval arithmetic -------------------------------------------------------------------------------------------------------------
            const double kInf = std::numeric_limits<double>::infinity();
            struct Range
            {
                double lo = -kInf, hi = kInf;
            };
            Range make(double lo, double hi) { Range r; r.lo = lo; r.hi = hi; return r; }
            const Range kUnknown = make(-kInf, kInf);
            const Range kUnit = make(0.0, 1.0);
            bool finite(const Range &r) { return std::isfinite(r.lo) && std::isfinite(r.hi); }
            Range neg(const Range &a) { return make(-a.hi, -a.lo); }
            Range add(const Range &a, const Range &b) { return make(a.lo + b.lo, a.hi + b.hi); }
            Range scale(const Range &a, double k) { return k >= 0 ? make(a.lo * k, a.hi * k) : make(a.hi * k, a.lo * k); }
            double safeProduct(double x, double y) { return (x == 0.0 || y == 0.0) ? 0.0 : x * y; }   // 0 * inf = 0: a zero operand stays zero
            Range mul(const Range &a, const Range &b)
            {
                const double p[4] = { safeProduct(a.lo, b.lo), safeProduct(a.lo, b.hi), safeProduct(a.hi, b.lo), safeProduct(a.hi, b.hi) };
                return make(*std::min_element(p, p + 4), *std::max_element(p, p + 4));
            }
            Range hull(const Range &a, const Range &b) { return make((std::min)(a.lo, b.lo), (std::max)(a.hi, b.hi)); }
            Range clamp01(const Range &a) { return make((std::min)((std::max)(a.lo, 0.0), 1.0), (std::max)((std::min)(a.hi, 1.0), 0.0)); }
            Range absolute(const Range &a)
            {
                if (a.lo >= 0)
                    return a;
                if (a.hi <= 0)
                    return neg(a);
                return make(0.0, (std::max)(-a.lo, a.hi));
            }

            struct Value
            {
                Range c[4];
            };

            // one pass of the range analysis over the program: `unitConstants` puts the constants the program does not define in 0 .. 1 (else they
            // are unknown -- in ps_1_x within -1 .. 1, the range the format gives its constant registers)
            struct Analysis
            {
                bool sm1 = false, flowControl = false, unitConstants = false;
                int depth = 0;                                 // inside if / loop / rep (or a subroutine after a label): a write may not happen
                std::map<uint32_t, Value> registers;           // key: type << 16 | number
                std::map<uint32_t, Value> defined;             // def literals

                Range initial(unsigned type, unsigned number) const
                {
                    (void)number;
                    switch (type)
                    {
                    case kInput: return kUnit;                       // the colour inputs v0 / v1: the vertex colours, 0 .. 1
                    case kConst: return unitConstants ? kUnit : (sm1 ? make(-1.0, 1.0) : kUnknown);
                    case kTexture: return sm1 ? kUnit : kUnknown;    // ps_1_x: a texture's colour (or a clamped coordinate); ps_2_0: a coordinate
                    default: return kUnknown;
                    }
                }

                Value read(uint32_t parameter) const
                {
                    const unsigned type = registerType(parameter), number = registerNumber(parameter);
                    const uint32_t key = (type << 16) | number;
                    Value raw;
                    if (type == kConst)
                    {
                        const auto d = defined.find(key);
                        if (d != defined.end())
                            raw = d->second;
                        else
                            for (Range &r : raw.c)
                                r = initial(type, number);
                    }
                    else
                    {
                        const auto it = registers.find(key);
                        if (it != registers.end())
                            raw = it->second;
                        else
                            for (Range &r : raw.c)
                                r = initial(type, number);
                    }
                    if (parameter & 0x2000u)
                        for (Range &r : raw.c)
                            r = kUnknown;                            // relative addressing: any register
                    Value out;
                    const unsigned swizzle = (parameter >> 16) & 0xffu;
                    const unsigned modifier = (parameter >> 24) & 0xfu;
                    for (int c = 0; c < 4; ++c)
                    {
                        Range r = raw.c[(swizzle >> (2 * c)) & 3u];
                        switch (modifier)
                        {
                        case 0: break;                                                  // none
                        case 1: r = neg(r); break;                                      // -r
                        case 2: r = add(r, make(-0.5, -0.5)); break;                    // _bias
                        case 3: r = neg(add(r, make(-0.5, -0.5))); break;               // -r_bias
                        case 4: r = add(scale(r, 2.0), make(-1.0, -1.0)); break;        // _bx2
                        case 5: r = neg(add(scale(r, 2.0), make(-1.0, -1.0))); break;   // -r_bx2
                        case 6: r = add(neg(r), make(1.0, 1.0)); break;                 // 1 - r
                        case 7: r = scale(r, 2.0); break;                               // _x2
                        case 8: r = neg(scale(r, 2.0)); break;                          // -r_x2
                        case 11: r = absolute(r); break;                                // _abs
                        case 12: r = neg(absolute(r)); break;                           // -r_abs
                        default: r = kUnknown; break;                                   // _dz / _dw / ! : a division or a predicate
                        }
                        out.c[c] = r;
                    }
                    return out;
                }

                // the result of one instruction for every channel (before the result's shift and saturate); `src` are the source parameters
                Value compute(uint32_t op, const uint32_t *src, size_t sources, bool &known) const
                {
                    Value v;
                    known = true;
                    auto s = [&](size_t k) { return k < sources ? read(src[k]) : Value(); };
                    auto each = [&](Range (*f)(const Range &, const Range &), const Value &a, const Value &b) {
                        Value o;
                        for (int c = 0; c < 4; ++c)
                            o.c[c] = f(a.c[c], b.c[c]);
                        return o;
                    };
                    auto dot = [&](const Value &a, const Value &b, int n) {
                        Range sum = make(0.0, 0.0);
                        for (int c = 0; c < n; ++c)
                            sum = add(sum, mul(a.c[c], b.c[c]));
                        Value o;
                        for (Range &r : o.c)
                            r = sum;
                        return o;
                    };
                    switch (op)
                    {
                    case kMov: return s(0);
                    case kAdd: return each(add, s(0), s(1));
                    case kSub:
                    {
                        Value b = s(1);
                        for (Range &r : b.c)
                            r = neg(r);
                        return each(add, s(0), b);
                    }
                    case kMul: return each(mul, s(0), s(1));
                    case kMad: return each(add, each(mul, s(0), s(1)), s(2));
                    case kLrp:
                    {
                        // t a + (1 - t) b: inside the hull of a and b when t is in 0 .. 1, else the interval arithmetic of the formula
                        const Value t = s(0), a = s(1), b = s(2);
                        for (int c = 0; c < 4; ++c)
                        {
                            if (t.c[c].lo >= 0.0 && t.c[c].hi <= 1.0)
                                v.c[c] = hull(a.c[c], b.c[c]);
                            else
                                v.c[c] = add(mul(t.c[c], a.c[c]), mul(add(neg(t.c[c]), make(1.0, 1.0)), b.c[c]));
                        }
                        return v;
                    }
                    case kDp3: return dot(s(0), s(1), 3);
                    case kDp4: return dot(s(0), s(1), 4);
                    case kDp2add:
                    {
                        Value d = dot(s(0), s(1), 2);
                        const Value c2 = s(2);
                        for (Range &r : d.c)
                            r = add(r, c2.c[0]);
                        return d;
                    }
                    case kMin:
                    {
                        const Value a = s(0), b = s(1);
                        for (int c = 0; c < 4; ++c)
                            v.c[c] = make((std::min)(a.c[c].lo, b.c[c].lo), (std::min)(a.c[c].hi, b.c[c].hi));
                        return v;
                    }
                    case kMax:
                    {
                        const Value a = s(0), b = s(1);
                        for (int c = 0; c < 4; ++c)
                            v.c[c] = make((std::max)(a.c[c].lo, b.c[c].lo), (std::max)(a.c[c].hi, b.c[c].hi));
                        return v;
                    }
                    case kCmp:
                    case kCnd: return each(hull, s(1), s(2));   // one of the two, per channel
                    case kSlt:
                    case kSge:
                        for (Range &r : v.c)
                            r = kUnit;
                        return v;
                    case kFrc:
                        for (Range &r : v.c)
                            r = kUnit;
                        return v;
                    case kAbs:
                    {
                        Value a = s(0);
                        for (Range &r : a.c)
                            r = absolute(r);
                        return a;
                    }
                    case kNrm:
                    case kSincos:
                        for (Range &r : v.c)
                            r = make(-1.0, 1.0);
                        return v;
                    // a texture's colour: 0 .. 1 for the 8 bit and compressed textures of the game (a float texture would be another matter)
                    case kTex:
                    case kTexldd:
                    case kTexldl:
                    case kTexbem:
                    case kTexbeml:
                    case kTexreg2ar:
                    case kTexreg2gb:
                    case kTexreg2rgb:
                    case kTexm3x2tex:
                    case kTexm3x3tex:
                    case kTexm3x3spec:
                    case kTexm3x3vspec:
                    case kTexdp3tex:
                        for (Range &r : v.c)
                            r = kUnit;
                        return v;
                    case kTexcoord:
                        // ps_1_0 .. 1_3 texcoord: the coordinate clamped to 0 .. 1; ps_1_4 texcrd (a source): the coordinate itself
                        for (Range &r : v.c)
                            r = (sm1 && sources == 0) ? kUnit : kUnknown;
                        return v;
                    default:
                        known = false;
                        for (Range &r : v.c)
                            r = kUnknown;
                        return v;
                    }
                }

                void write(uint32_t dest, const Value &result)
                {
                    const uint32_t key = (registerType(dest) << 16) | registerNumber(dest);
                    const unsigned mask = (dest >> 16) & 0xfu;
                    const bool sat = ((dest >> 20) & 1u) != 0;
                    const unsigned shift = (dest >> 24) & 0xfu;
                    double k = 1.0;
                    switch (shift)
                    {
                    case 1: k = 2.0; break;
                    case 2: k = 4.0; break;
                    case 3: k = 8.0; break;
                    case 0xf: k = 0.5; break;
                    case 0xe: k = 0.25; break;
                    case 0xd: k = 0.125; break;
                    default: break;
                    }
                    auto it = registers.find(key);
                    if (it == registers.end())
                    {
                        Value fresh;
                        for (int c = 0; c < 4; ++c)
                            fresh.c[c] = initial(registerType(dest), registerNumber(dest));
                        it = registers.emplace(key, fresh).first;
                    }
                    for (int c = 0; c < 4; ++c)
                    {
                        if (!(mask & (1u << c)))
                            continue;
                        Range r = scale(result.c[c], k);
                        if (sat)
                            r = clamp01(r);
                        // inside flow control a write may not happen: the register holds either value
                        it->second.c[c] = depth > 0 ? hull(it->second.c[c], r) : r;
                    }
                }
            };
        }

        Info analyse(const uint32_t *tokens, size_t maxTokens)
        {
            Info info;
            if (!tokens || maxTokens < 2)
                return info;
            const uint32_t version = tokens[0];
            if ((version & 0xffff0000u) != 0xffff0000u)
                return info;                                       // not a pixel shader (a vertex shader's version is 0xfffe....)
            info.major = (version >> 8) & 0xffu;
            info.minor = version & 0xffu;
            const bool sm1 = info.major < 2;
            // the output register: r0 (temporary, type 0) in ps_1_x, oC0 (colour output, type 8) from ps_2_0 on
            const unsigned outType = sm1 ? kTemp : kColorOut;
            // per channel r g b a: written, last write saturated, every write saturated
            bool written[4] = {}, lastSat[4] = {}, allSat[4] = { true, true, true, true };
            Analysis passes[2];
            passes[0].sm1 = passes[1].sm1 = sm1;
            passes[1].unitConstants = true;
            // flow control (ps_2_x and above only) is known only once it is met; a first scan finds it, so that the analysis merges every write
            if (!sm1)
            {
                size_t j = 1;
                while (j < maxTokens)
                {
                    const uint32_t token = tokens[j], op = token & 0xffffu;
                    if (op == kEnd || (token & 0x80000000u))
                        break;
                    if (op == kComment)
                    {
                        j += 1 + ((token >> 16) & 0x7fffu);
                        continue;
                    }
                    if (isFlowControl(op))
                        info.flowControl = true;
                    j += 1 + ((op == kDef || op == kDefi) ? 5u : (op == kDefb ? 2u : ((token >> 24) & 0xfu)));
                }
            }
            passes[0].flowControl = passes[1].flowControl = info.flowControl;
            bool rangesKnown = true;
            size_t i = 1;
            bool ended = false;
            while (i < maxTokens)
            {
                const uint32_t token = tokens[i];
                const uint32_t op = token & 0xffffu;
                if (op == kEnd)
                {
                    ended = true;
                    ++i;
                    break;
                }
                if (token & 0x80000000u)
                    return info;                                   // a parameter token where an instruction was expected: not a stream we understand
                if (op == kComment)
                {
                    i += 1 + ((token >> 16) & 0x7fffu);
                    continue;
                }
                if (op == kPhase)
                {
                    ++i;
                    continue;
                }
                // the parameters of this instruction: [first, last)
                size_t first = i + 1, last = first;
                if (op == kDef || op == kDefi)
                    last = first + 5;                              // the register and four literals (floats / integers: any bits)
                else if (op == kDefb)
                    last = first + 2;
                else if (!sm1)
                    last = first + ((token >> 24) & 0xfu);         // ps_2_0 and above carry the parameter count
                else
                    while (last < maxTokens && (tokens[last] & 0x80000000u))
                        ++last;                                    // ps_1_x: every parameter token has bit 31 set
                if (last > maxTokens)
                    return info;
                if (op == kDef)
                {
                    Value literal;
                    for (int c = 0; c < 4; ++c)
                    {
                        float f;
                        std::memcpy(&f, &tokens[first + 1 + c], sizeof f);
                        literal.c[c] = make(f, f);
                    }
                    const uint32_t key = (registerType(tokens[first]) << 16) | registerNumber(tokens[first]);
                    for (Analysis &a : passes)
                        a.defined[key] = literal;
                    i = last;
                    continue;
                }
                if (op == kDefi || op == kDefb || op == kDcl)
                {
                    i = last;
                    continue;
                }
                ++info.instructions;
                for (Analysis &a : passes)
                {
                    if (op == 0x28 || op == 0x29 || op == 0x1b || op == 0x26)       // if ifc loop rep
                        ++a.depth;
                    else if ((op == 0x2b || op == 0x1d || op == 0x27) && a.depth > 0)   // endif endloop endrep
                        --a.depth;
                    else if (op == 0x1e)                                          // label: the subroutines follow, called or not
                        a.depth = 1000;
                }
                if (!writesNoRegister(op) && op != kSetp && last > first)
                {
                    const uint32_t dest = tokens[first];
                    for (Analysis &a : passes)
                    {
                        bool known = true;
                        const Value result = a.compute(op, &tokens[first + 1], last - first - 1, known);
                        if (!known)
                            rangesKnown = false;
                        a.write(dest, result);
                    }
                    if (registerType(dest) == outType && registerNumber(dest) == 0)
                    {
                        const unsigned mask = (dest >> 16) & 0xfu;
                        const bool sat = ((dest >> 20) & 1u) != 0;
                        const unsigned shift = (dest >> 24) & 0xfu;
                        ++info.outputWrites;
                        if (sat)
                            ++info.saturatedWrites;
                        for (int c = 0; c < 4; ++c)
                        {
                            if (!(mask & (1u << c)))
                                continue;
                            written[c] = true;
                            lastSat[c] = sat;
                            if (!sat)
                                allSat[c] = false;
                            if (c < 3 && shift != 0)
                                info.shiftOnOutput = true;
                        }
                    }
                }
                i = last;
            }
            if (!ended)
                return info;
            info.tokens = static_cast<unsigned>(i);
            info.rgbWritten = written[0] && written[1] && written[2];
            auto saturated = [&](int c) { return written[c] && (info.flowControl ? allSat[c] : lastSat[c]); };
            info.rgbSaturated = saturated(0) && saturated(1) && saturated(2);
            info.alphaSaturated = saturated(3);
            // the output's largest r, g, b value by the range analysis
            const uint32_t outKey = (outType << 16) | 0u;
            for (int p = 0; p < 2; ++p)
            {
                double hi = -kInf;
                const auto it = passes[p].registers.find(outKey);
                if (it == passes[p].registers.end())
                    hi = kInf;
                else
                    for (int c = 0; c < 3; ++c)
                        hi = (std::max)(hi, it->second.c[c].hi);
                (p == 0 ? info.rgbMaxUnknownConstants : info.rgbMaxUnitConstants) = hi;
            }
            info.rangesKnown = rangesKnown;
            info.valid = true;
            return info;
        }

        const char *bound(const Info &info)
        {
            if (!info.valid)
                return "not parsed";
            if (info.rgbSaturated)
                return "sat";
            if (info.rgbMaxUnknownConstants <= 1.0)
                return "bounded";
            if (info.rgbMaxUnitConstants <= 1.0)
                return "bounded if constants <= 1";
            return "can exceed";
        }

        std::string describe(const Info &info)
        {
            if (!info.valid)
                return "not parsed";
            char text[200];
            std::snprintf(text, sizeof text, "ps_%u_%u, %u instruction(s), output written %u time(s) (%u _sat): rgb %s%s, alpha %s%s; largest rgb %g (%g with "
                          "constants in 0..1): %s", info.major, info.minor, info.instructions, info.outputWrites, info.saturatedWrites,
                          !info.rgbWritten ? "not all written" : (info.rgbSaturated ? "_sat" : "unclamped"), info.shiftOnOutput ? " (shifted)" : "",
                          info.alphaSaturated ? "_sat" : "unclamped", info.flowControl ? ", flow control" : "", info.rgbMaxUnknownConstants,
                          info.rgbMaxUnitConstants, bound(info));
            return text;
        }

        float halfToFloat(uint16_t h)
        {
            const uint32_t sign = static_cast<uint32_t>(h & 0x8000u) << 16;
            const uint32_t exponent = (h >> 10) & 0x1fu;
            uint32_t mantissa = h & 0x3ffu;
            uint32_t bits;
            if (exponent == 0)
            {
                if (mantissa == 0)
                    bits = sign;                                   // +-0
                else
                {
                    // a subnormal half: normalise it
                    int e = -1;
                    do
                    {
                        ++e;
                        mantissa <<= 1;
                    } while (!(mantissa & 0x400u));
                    bits = sign | (static_cast<uint32_t>(127 - 15 - e) << 23) | ((mantissa & 0x3ffu) << 13);
                }
            }
            else if (exponent == 31)
                bits = sign | 0x7f800000u | (mantissa << 13);       // infinity / NaN
            else
                bits = sign | ((exponent + 127 - 15) << 23) | (mantissa << 13);
            float f;
            std::memcpy(&f, &bits, sizeof f);
            return f;
        }
    }
}
