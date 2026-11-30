// PixelSaturateRewriter.cpp -- see PixelSaturateRewriter.h.  Written from the D3D9 shader token format of the Direct3D 9 documentation (version, instruction
// and parameter tokens, the result modifier bits of a destination parameter, the instruction length field of ps_2_0 and above, comments, def).  The token
// walk follows HdrShaderCensus.cpp (this project's).  No code from any other project.
#include "PixelSaturateRewriter.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace Direct3d9
{
    namespace PixelSaturate
    {
        namespace
        {
            const uint32_t kOpMov = 0x01, kOpDef = 0x51, kOpDefi = 0x30, kOpDefb = 0x2f, kOpDcl = 0x1f, kOpPhase = 0xfffd, kOpComment = 0xfffe,
                           kOpEnd = 0xffff;
            const uint32_t kSaturate = 1u << 20;                   // D3DSPDM_SATURATE in a destination parameter
            const unsigned kTemp = 0, kColorOut = 8;

            unsigned registerType(uint32_t parameter) { return ((parameter >> 28) & 7u) | ((parameter >> 8) & 0x18u); }
            unsigned registerNumber(uint32_t parameter) { return parameter & 0x7ffu; }
            bool isFlowControl(uint32_t op) { return (op >= 0x19 && op <= 0x1e) || (op >= 0x26 && op <= 0x2d) || op == 0x60; }
            bool writesNoRegister(uint32_t op) { return op == 0x00 || op == 0x41 /* texkill */ || isFlowControl(op) || op == 0x5e /* setp */; }
            // the ps_1_x texture instructions (no result modifier): texcoord / texcrd, tex / texld, texbem .. texm3x3vspec, texreg2rgb, texdp3tex,
            // texm3x2depth, texdp3, texm3x3, texdepth; and texldd / texldl of the later models
            bool isTextureInstruction(uint32_t op)
            {
                return (op >= 0x40 && op <= 0x4d) || op == 0x52 || op == 0x53 || op == 0x54 || op == 0x55 || op == 0x56 || op == 0x57 || op == 0x5d ||
                       op == 0x5f;
            }

            struct Instruction
            {
                size_t at = 0;                                     // the opcode token's index
                size_t first = 0, last = 0;                        // its parameters [first, last)
                uint32_t op = 0;
            };
        }

        const char *resultName(Result r)
        {
            switch (r)
            {
            case Result::Rewritten: return "rewritten";
            case Result::AlreadySaturated: return "already saturated";
            case Result::NotAPixelShader: return "not a pixel shader";
            default: return "not parsed";
            }
        }

        Output rewrite(const uint32_t *tokens, size_t maxTokens)
        {
            Output out;
            if (!tokens || maxTokens < 2 || (tokens[0] & 0xffff0000u) != 0xffff0000u)
            {
                out.result = Result::NotAPixelShader;
                out.why = "no pixel shader version token";
                return out;
            }
            const unsigned major = (tokens[0] >> 8) & 0xffu;
            const bool sm1 = major < 2;
            const unsigned outType = sm1 ? kTemp : kColorOut;
            std::vector<Instruction> writes;                      // the instructions that write the output register, in order
            size_t i = 1, end = 0;
            while (i < maxTokens)
            {
                const uint32_t token = tokens[i], op = token & 0xffffu;
                if (op == kOpEnd)
                {
                    end = i;
                    break;
                }
                if (token & 0x80000000u)
                {
                    out.why = "a parameter token where an instruction belongs";
                    return out;
                }
                if (op == kOpComment)
                {
                    i += 1 + ((token >> 16) & 0x7fffu);
                    continue;
                }
                if (op == kOpPhase)
                {
                    ++i;
                    continue;
                }
                Instruction in;
                in.at = i;
                in.op = op;
                in.first = i + 1;
                in.last = in.first;
                if (op == kOpDef || op == kOpDefi)
                    in.last = in.first + 5;
                else if (op == kOpDefb)
                    in.last = in.first + 2;
                else if (!sm1)
                    in.last = in.first + ((token >> 24) & 0xfu);
                else
                    while (in.last < maxTokens && (tokens[in.last] & 0x80000000u))
                        ++in.last;
                if (in.last > maxTokens)
                {
                    out.why = "an instruction runs past the stream";
                    return out;
                }
                i = in.last;
                if (op == kOpDef || op == kOpDefi || op == kOpDefb || op == kOpDcl || writesNoRegister(op) || in.last == in.first)
                    continue;
                const uint32_t dest = tokens[in.first];
                if (registerType(dest) == outType && registerNumber(dest) == 0)
                    writes.push_back(in);
            }
            if (!end)
            {
                out.why = "no end token";
                return out;
            }
            if (writes.empty())
            {
                out.why = "the program writes no output";
                return out;
            }

            // which instructions get _sat
            std::vector<size_t> toSaturate;                       // indexes into `writes`
            bool append = false;
            if (!sm1)
            {
                for (size_t k = 0; k < writes.size(); ++k)
                    toSaturate.push_back(k);
            }
            else
            {
                // the last writer of each channel of r0
                int lastWriter[4] = { -1, -1, -1, -1 };
                for (size_t k = 0; k < writes.size(); ++k)
                {
                    const unsigned mask = (tokens[writes[k].first] >> 16) & 0xfu;
                    for (int c = 0; c < 4; ++c)
                        if (mask & (1u << c))
                            lastWriter[c] = static_cast<int>(k);
                }
                for (int c = 0; c < 4; ++c)
                {
                    if (lastWriter[c] < 0)
                        continue;
                    if (isTextureInstruction(writes[static_cast<size_t>(lastWriter[c])].op))
                        append = true;
                    bool listed = false;
                    for (size_t k : toSaturate)
                        listed = listed || k == static_cast<size_t>(lastWriter[c]);
                    if (!listed)
                        toSaturate.push_back(static_cast<size_t>(lastWriter[c]));
                }
            }
            bool allSaturated = !append;
            for (size_t k : toSaturate)
                if (!(tokens[writes[k].first] & kSaturate))
                    allSaturated = false;
            if (allSaturated)
            {
                out.result = Result::AlreadySaturated;
                out.why = "the output is saturated already";
                return out;
            }

            out.tokens.assign(tokens, tokens + end + 1);
            if (append)
            {
                // ps_1_x whose last r0 write is a texture instruction: mov_sat r0, r0 before the end token (no _sat on the other writes is needed then)
                const uint32_t mov[3] = { kOpMov, 0x80000000u | (0xfu << 16) | kSaturate, 0x80000000u | (0xe4u << 16) };
                out.tokens.insert(out.tokens.begin() + static_cast<std::ptrdiff_t>(end), mov, mov + 3);
                out.appended = true;
                out.saturatedWrites = 1;
            }
            else
            {
                for (size_t k : toSaturate)
                {
                    uint32_t &dest = out.tokens[writes[k].first];
                    if (!(dest & kSaturate))
                    {
                        dest |= kSaturate;
                        ++out.saturatedWrites;
                    }
                }
            }
            out.result = Result::Rewritten;
            char text[160];
            std::snprintf(text, sizeof text, "ps_%u_%u: %u write(s) of %s saturated%s", major, tokens[0] & 0xffu, out.saturatedWrites, sm1 ? "r0" : "oC0",
                          out.appended ? " (mov_sat r0, r0 appended)" : "");
            out.why = text;
            return out;
        }

        bool addsLight(const DrawFacts &f)
        {
            return f.alphaBlend && f.destBlend == 2u /* D3DBLEND_ONE */ && (f.blendOp == 1u /* ADD */ || f.blendOp == 5u /* MAX */);
        }

        bool saturateDraw(const DrawFacts &f)
        {
            if (!f.hasProgram || !f.canExceed)
                return false;
            if (f.phase == Phase::Ui)
                return true;
            if (!f.sceneClamp)
                return false;
            return !addsLight(f) && !f.bloomComposite;
        }

        bool isBloomComposite(const char *name)
        {
            if (!name)
                return false;
            const char *base = name;
            for (const char *p = name; *p; ++p)
                if (*p == '/' || *p == '\\')
                    base = p + 1;
            const char want[] = "2d_bloom.psh";
            if (std::strlen(base) != sizeof want - 1)
                return false;
            for (size_t k = 0; k < sizeof want - 1; ++k)
                if (std::tolower(static_cast<unsigned char>(base[k])) != want[k])
                    return false;
            return true;
        }
    }
}
