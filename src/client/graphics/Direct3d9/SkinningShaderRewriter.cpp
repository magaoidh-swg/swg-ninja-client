// SkinningShaderRewriter.cpp -- see SkinningShaderRewriter.h.  Improvement (no original counterpart).
//
// Token format (Direct3D 9 shader model 2): version token 0xFFFE0200; instruction token = opcode (bits 0-15), length of the instruction's following tokens
// (bits 24-27); comment = 0xFFFE with its DWORD count in bits 16-30; end token 0x0000FFFF.  A register parameter has bit 31 set, the register type in bits 28-30
// and 11-12, the number in bits 0-10 and, for a relatively addressed source, bit 13 followed by one relative address token.  dcl carries a usage token (usage in
// bits 0-4, usage index in bits 16-19) before its destination; def / defi / defb carry literal tokens after theirs.
#include "SkinningShaderRewriter.h"

#include "ShaderAssembler.h"

#include <cstdio>

namespace SkinningShaderRewriter
{
    namespace
    {
        const uint32_t kVersion20 = 0xFFFE0200u;
        const uint32_t kEnd = 0x0000FFFFu;
        const uint32_t kComment = 0xFFFEu;
        const uint32_t kOpDcl = 0x1Fu;
        const uint32_t kOpDefb = 0x2Fu;
        const uint32_t kOpDefi = 0x30u;
        const uint32_t kOpDef = 0x51u;

        const int kTypeTemp = 0;
        const int kTypeInput = 1;
        const int kTypeConst = 2;

        const unsigned kUsagePosition = 0;
        const unsigned kUsageNormal = 3;
        const unsigned kUsageTexcoord = 5;

        const int kTemps = 12;              // vs_2_0 r0..r11
        const int kInputs = 16;             // vs_2_0 v0..v15
        const int kConstants = 256;         // vs_2_0 guarantees 256 float constants

        inline int registerType(uint32_t parameter) { return static_cast<int>(((parameter >> 28) & 7u) | ((parameter >> 8) & 0x18u)); }
        inline int registerNumber(uint32_t parameter) { return static_cast<int>(parameter & 0x7FFu); }
        inline bool relative(uint32_t parameter) { return (parameter & 0x2000u) != 0; }

        struct Instruction
        {
            size_t start;                   // index of the instruction (or comment) token
            size_t size;                    // tokens including the instruction token
            uint32_t opcode;                // kComment for a comment
        };

        // splits the stream after the version token into instructions; false on a malformed stream
        bool split(const uint32_t *tokens, size_t count, std::vector<Instruction> &out, std::string &failure)
        {
            out.clear();
            size_t i = 1;
            while (i < count)
            {
                const uint32_t t = tokens[i];
                if (t == kEnd)
                    return true;
                Instruction instruction;
                instruction.start = i;
                instruction.opcode = t & 0xFFFFu;
                if (instruction.opcode == kComment)
                    instruction.size = 1 + ((t >> 16) & 0x7FFFu);
                else
                    instruction.size = 1 + ((t >> 24) & 0xFu);
                if (i + instruction.size > count)
                {
                    failure = "truncated instruction";
                    return false;
                }
                out.push_back(instruction);
                i += instruction.size;
            }
            failure = "no end token";
            return false;
        }

        bool isHeader(uint32_t opcode) { return opcode == kComment || opcode == kOpDcl || opcode == kOpDef || opcode == kOpDefi || opcode == kOpDefb; }

        // the register parameters of an instruction that are not literals / usage tokens: [first, last) and the relative address tokens to skip
        template <class F> void forEachParameter(const uint32_t *tokens, const Instruction &in, F f)
        {
            size_t first = in.start + 1;
            size_t last = in.start + in.size;
            if (in.opcode == kOpDcl)
            {
                first += 1;                 // the usage token
                last = first + 1;
            }
            else if (in.opcode == kOpDef || in.opcode == kOpDefi || in.opcode == kOpDefb)
                last = first + 1;           // the literals follow the destination
            for (size_t k = first; k < last; ++k)
            {
                f(k);
                if (relative(tokens[k]) && in.opcode != kOpDcl)
                    ++k;                    // the relative address token
            }
        }
    }

    unsigned encodeLayoutKey(int weightSet, int indexSet, int dot3Set, bool hard, bool eight)
    {
        const unsigned w = weightSet >= 0 ? static_cast<unsigned>(weightSet) & 15u : 15u;
        const unsigned x = indexSet >= 0 ? static_cast<unsigned>(indexSet) & 15u : 15u;
        const unsigned d = dot3Set >= 0 ? static_cast<unsigned>(dot3Set) & 15u : 15u;
        return w | (x << 4) | (d << 8) | (hard ? 0x1000u : 0u) | (eight ? 0x2000u : 0u);
    }

    Layout decodeLayoutKey(unsigned key, int paletteBase, int paletteBones)
    {
        Layout layout;
        layout.weightSet = (key & 15u) == 15u ? -1 : static_cast<int>(key & 15u);
        layout.indexSet = ((key >> 4) & 15u) == 15u ? -1 : static_cast<int>((key >> 4) & 15u);
        layout.dot3Set = ((key >> 8) & 15u) == 15u ? -1 : static_cast<int>((key >> 8) & 15u);
        layout.hard = (key & 0x1000u) != 0;
        layout.eight = (key & 0x2000u) != 0;
        layout.paletteBase = paletteBase;
        layout.paletteBones = paletteBones;
        return layout;
    }

    Scan scan(const uint32_t *tokens, size_t count)
    {
        Scan result;
        if (!tokens || count < 2)
        {
            result.failure = "empty token stream";
            return result;
        }
        result.version = tokens[0];
        std::vector<Instruction> instructions;
        if (!split(tokens, count, instructions, result.failure))
            return result;
        for (size_t n = 0; n < instructions.size(); ++n)
        {
            const Instruction &in = instructions[n];
            if (in.opcode == kComment)
                continue;
            ++result.instructions;
            if (in.opcode == kOpDcl)
            {
                const uint32_t usageToken = tokens[in.start + 1];
                const uint32_t destination = tokens[in.start + 2];
                if (registerType(destination) == kTypeInput)
                {
                    const int number = registerNumber(destination);
                    if (number < kInputs)
                        result.inputsDeclared |= 1u << number;
                    const unsigned usage = usageToken & 0x1Fu;
                    const unsigned usageIndex = (usageToken >> 16) & 0xFu;
                    if (usage == kUsagePosition && usageIndex == 0)
                        result.positionRegister = number;
                    else if (usage == kUsageNormal && usageIndex == 0)
                        result.normalRegister = number;
                    else if (usage == kUsageTexcoord)
                        result.texcoordRegister[usageIndex] = number;
                }
                continue;
            }
            forEachParameter(tokens, in, [&](size_t k) {
                const uint32_t p = tokens[k];
                const int type = registerType(p);
                const int number = registerNumber(p);
                if (type == kTypeTemp && number < kTemps)
                    result.tempsUsed |= 1u << number;
                else if (type == kTypeConst)
                {
                    if (number > result.maximumConstant)
                        result.maximumConstant = number;
                    if (relative(p))
                        result.relativeConstant = true;
                }
            });
        }
        result.ok = true;
        return result;
    }

    std::string prologueSource(const Layout &layout, int positionRegister, int normalRegister, int dot3Register, int weightRegister, int indexRegister,
                               int weight2Register, int index2Register, int positionTemp, int normalTemp, int dot3Temp, const int matrixTemps[3])
    {
        std::string text = "vs_2_0\n";
        char line[160];
        std::snprintf(line, sizeof(line), "dcl_position v%d\n", positionRegister);
        text += line;
        if (normalRegister >= 0)
        {
            std::snprintf(line, sizeof(line), "dcl_normal v%d\n", normalRegister);
            text += line;
        }
        if (dot3Register >= 0)
        {
            std::snprintf(line, sizeof(line), "dcl_texcoord%d v%d\n", layout.dot3Set, dot3Register);
            text += line;
        }
        std::snprintf(line, sizeof(line), "dcl_texcoord%d v%d\ndcl_texcoord%d v%d\n", layout.weightSet, weightRegister, layout.indexSet, indexRegister);
        text += line;
        const bool eight = weight2Register >= 0 && index2Register >= 0;
        if (eight)
        {
            std::snprintf(line, sizeof(line), "dcl_texcoord%d v%d\ndcl_texcoord%d v%d\n", layout.indexSet + 1, weight2Register, layout.indexSet + 2, index2Register);
            text += line;
        }
        static const char *const components = "xyzw";
        const int influences = layout.hard ? 1 : (eight ? 8 : 4);
        for (int k = 0; k < influences; ++k)
        {
            const int weights = k < 4 ? weightRegister : weight2Register;
            const int offsets = k < 4 ? indexRegister : index2Register;
            std::snprintf(line, sizeof(line), "mova a0.x, v%d.%c\n", offsets, components[k & 3]);
            text += line;
            for (int row = 0; row < 3; ++row)
            {
                if (layout.hard)
                    std::snprintf(line, sizeof(line), "mov r%d, c[a0.x + %d]\n", matrixTemps[row], layout.paletteBase + row);
                else if (k == 0)
                    std::snprintf(line, sizeof(line), "mul r%d, v%d.%c, c[a0.x + %d]\n", matrixTemps[row], weights, components[k & 3], layout.paletteBase + row);
                else
                    std::snprintf(line, sizeof(line), "mad r%d, v%d.%c, c[a0.x + %d], r%d\n", matrixTemps[row], weights, components[k & 3], layout.paletteBase + row,
                                  matrixTemps[row]);
                text += line;
            }
        }
        for (int row = 0; row < 3; ++row)
        {
            std::snprintf(line, sizeof(line), "dp4 r%d.%c, r%d, v%d\n", positionTemp, components[row], matrixTemps[row], positionRegister);
            text += line;
        }
        std::snprintf(line, sizeof(line), "mov r%d.w, v%d.w\n", positionTemp, positionRegister);
        text += line;
        if (normalRegister >= 0)
        {
            for (int row = 0; row < 3; ++row)
            {
                std::snprintf(line, sizeof(line), "dp3 r%d.%c, r%d, v%d\n", normalTemp, components[row], matrixTemps[row], normalRegister);
                text += line;
            }
            std::snprintf(line, sizeof(line), "mov r%d.w, v%d.w\n", normalTemp, normalRegister);
            text += line;
        }
        if (dot3Register >= 0)
        {
            for (int row = 0; row < 3; ++row)
            {
                std::snprintf(line, sizeof(line), "dp3 r%d.%c, r%d, v%d\n", dot3Temp, components[row], matrixTemps[row], dot3Register);
                text += line;
            }
            std::snprintf(line, sizeof(line), "mov r%d.w, v%d.w\n", dot3Temp, dot3Register);
            text += line;
        }
        // the assembler wants oPos written; this last instruction is dropped again by rewrite()
        std::snprintf(line, sizeof(line), "mov oPos, r%d\n", positionTemp);
        text += line;
        return text;
    }

    bool rewrite(const uint32_t *tokens, size_t count, const Layout &layout, std::vector<uint32_t> &out, std::string &reason)
    {
        out.clear();
        const Scan scanned = scan(tokens, count);
        if (!scanned.ok)
        {
            reason = scanned.failure;
            return false;
        }
        if (scanned.version != kVersion20)
        {
            char text[64];
            std::snprintf(text, sizeof(text), "version %08x is not vs_2_0", static_cast<unsigned>(scanned.version));
            reason = text;
            return false;
        }
        if (layout.weightSet < 0 || layout.weightSet > 15 || layout.indexSet < 0 || layout.indexSet > 15 || layout.weightSet == layout.indexSet ||
            layout.dot3Set > 15 || layout.paletteBones < 1 || layout.paletteBase < 0 || layout.paletteBase + 3 * layout.paletteBones > kConstants ||
            (layout.eight && (layout.indexSet + 2 > 15 || layout.weightSet == layout.indexSet + 1 || layout.weightSet == layout.indexSet + 2)))
        {
            reason = "bad layout";
            return false;
        }
        if (scanned.positionRegister < 0)
        {
            reason = "no dcl_position0";
            return false;
        }
        if (scanned.texcoordRegister[layout.weightSet] >= 0 || scanned.texcoordRegister[layout.indexSet] >= 0 ||
            (layout.eight && (scanned.texcoordRegister[layout.indexSet + 1] >= 0 || scanned.texcoordRegister[layout.indexSet + 2] >= 0)))
        {
            reason = "the program already reads the texture coordinate set of the blend data";
            return false;
        }
        if (scanned.relativeConstant)
        {
            reason = "relatively addressed constants";
            return false;
        }
        if (scanned.maximumConstant >= layout.paletteBase)
        {
            char text[96];
            std::snprintf(text, sizeof(text), "constant c%d lies in the palette range from c%d", scanned.maximumConstant, layout.paletteBase);
            reason = text;
            return false;
        }
        const int dot3Register = layout.dot3Set >= 0 ? scanned.texcoordRegister[layout.dot3Set] : -1;

        // temporaries: the skinned inputs need registers the program never touches; the matrix rows only live in the prologue, before the program's own first write
        int freeTemps[kTemps];
        int freeCount = 0;
        for (int r = kTemps - 1; r >= 0; --r)
            if ((scanned.tempsUsed & (1u << r)) == 0)
                freeTemps[freeCount++] = r;
        const int needed = 1 + (scanned.normalRegister >= 0 ? 1 : 0) + (dot3Register >= 0 ? 1 : 0);
        if (freeCount < needed)
        {
            reason = "no free temporary registers";
            return false;
        }
        int next = 0;
        const int positionTemp = freeTemps[next++];
        const int normalTemp = scanned.normalRegister >= 0 ? freeTemps[next++] : -1;
        const int dot3Temp = dot3Register >= 0 ? freeTemps[next++] : -1;
        int matrixTemps[3];
        int chosen = 0;
        for (int k = next; k < freeCount && chosen < 3; ++k)
            matrixTemps[chosen++] = freeTemps[k];
        for (int r = 0; r < kTemps && chosen < 3; ++r)
            if (r != positionTemp && r != normalTemp && r != dot3Temp && (scanned.tempsUsed & (1u << r)) != 0)
                matrixTemps[chosen++] = r;
        if (chosen < 3)
        {
            reason = "no temporary registers for the blended matrix";
            return false;
        }

        // two input registers for the blend data (four with eight influences)
        const int inputsNeeded = layout.eight ? 4 : 2;
        int inputs[4];
        int inputCount = 0;
        for (int v = kInputs - 1; v >= 0 && inputCount < inputsNeeded; --v)
            if ((scanned.inputsDeclared & (1u << v)) == 0)
                inputs[inputCount++] = v;
        if (inputCount < inputsNeeded)
        {
            reason = "no free input registers";
            return false;
        }
        const int weightRegister = inputs[1];
        const int indexRegister = inputs[0];
        const int weight2Register = layout.eight ? inputs[3] : -1;
        const int index2Register = layout.eight ? inputs[2] : -1;

        // the prologue, assembled
        const std::string source = prologueSource(layout, scanned.positionRegister, scanned.normalRegister, dot3Register, weightRegister, indexRegister, weight2Register,
                                                  index2Register, positionTemp, normalTemp, dot3Temp, matrixTemps);
        const ShaderAssembler::Macro noMacros[1] = { { nullptr, nullptr } };
        std::vector<uint32_t> prologue;
        std::string errors;
        if (ShaderAssembler::assemble(source.c_str(), static_cast<unsigned>(source.size()), noMacros, nullptr, 0, prologue, &errors) != ShaderAssembler::kOk ||
            prologue.empty())
        {
            reason = "the prologue does not assemble: " + errors;
            return false;
        }
        std::vector<Instruction> prologueInstructions;
        std::string failure;
        if (!split(prologue.data(), prologue.size(), prologueInstructions, failure))
        {
            reason = "the prologue's tokens: " + failure;
            return false;
        }
        std::vector<Instruction> instructions;
        if (!split(tokens, count, instructions, failure))
        {
            reason = failure;
            return false;
        }

        // version, the program's header (comments, dcl, def), the two new dcl, the prologue, the program's body with the skinned inputs redirected, end
        out.push_back(tokens[0]);
        size_t body = 0;
        while (body < instructions.size() && isHeader(instructions[body].opcode))
        {
            out.insert(out.end(), tokens + instructions[body].start, tokens + instructions[body].start + instructions[body].size);
            ++body;
        }
        for (size_t n = body; n < instructions.size(); ++n)
            if (instructions[n].opcode == kOpDcl)
            {
                reason = "dcl after the first instruction";
                out.clear();
                return false;
            }
        size_t lastArithmetic = prologueInstructions.size();
        for (size_t n = 0; n < prologueInstructions.size(); ++n)
            if (!isHeader(prologueInstructions[n].opcode))
                lastArithmetic = n;
        for (size_t n = 0; n < prologueInstructions.size(); ++n)
        {
            const Instruction &in = prologueInstructions[n];
            if (in.opcode != kOpDcl)
                continue;
            const uint32_t usageToken = prologue[in.start + 1];
            const unsigned usage = usageToken & 0x1Fu;
            const int usageIndex = static_cast<int>((usageToken >> 16) & 0xFu);
            if (usage == kUsageTexcoord && (usageIndex == layout.weightSet || usageIndex == layout.indexSet ||
                                            (layout.eight && (usageIndex == layout.indexSet + 1 || usageIndex == layout.indexSet + 2))))
                out.insert(out.end(), prologue.begin() + static_cast<std::ptrdiff_t>(in.start), prologue.begin() + static_cast<std::ptrdiff_t>(in.start + in.size));
        }
        for (size_t n = 0; n < prologueInstructions.size(); ++n)
        {
            const Instruction &in = prologueInstructions[n];
            if (isHeader(in.opcode) || n == lastArithmetic)
                continue;
            out.insert(out.end(), prologue.begin() + static_cast<std::ptrdiff_t>(in.start), prologue.begin() + static_cast<std::ptrdiff_t>(in.start + in.size));
        }
        for (size_t n = body; n < instructions.size(); ++n)
        {
            const Instruction &in = instructions[n];
            const size_t first = out.size();
            out.insert(out.end(), tokens + in.start, tokens + in.start + in.size);
            if (in.opcode == kComment)
                continue;
            Instruction copy = in;
            copy.start = first;
            forEachParameter(out.data(), copy, [&](size_t k) {
                const uint32_t p = out[k];
                if (registerType(p) != kTypeInput)
                    return;
                const int number = registerNumber(p);
                int temp = -1;
                if (number == scanned.positionRegister)
                    temp = positionTemp;
                else if (number == scanned.normalRegister && normalTemp >= 0)
                    temp = normalTemp;
                else if (number == dot3Register && dot3Temp >= 0)
                    temp = dot3Temp;
                if (temp >= 0)
                    out[k] = (p & ~(0x70000000u | 0x1800u | 0x7FFu)) | static_cast<uint32_t>(temp);   // register type 0 (temporary), number
            });
        }
        out.push_back(kEnd);
        return true;
    }
}
