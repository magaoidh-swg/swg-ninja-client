// dxv_ss2_shaders_test.cpp -- the checked-in bytecode of the soft shadows' 20 programs
// (src/client/graphics/Direct3d9/Direct3d9SoftShadowsShaders.h, made by scripts/build/Regen-SoftShadowShaders.ps1 with the Windows SDK's fxc) against its
// source (Direct3d9SoftShadows.hlsl) and against the system's D3DCompiler_47.  No GPU.  Not part of the product.
//   stale        the SHA-256 of the source (CRLF read as LF) equals the one the header recorded
//   table        20 programs: the vertex program, the mask, the composite inside / outside, the blur x / y for radius 1 .. 8, in blurProgram()'s order
//   tokens       each program starts with its version token (vs_3_0 0xFFFE0300, ps_3_0 0xFFFF0300) and ends with the end token
//   constants    no program reads a constant register the game sets (the passes never disturb the game's constants): every c# a program
//                reads is one it defines itself (def)
//   in-process   the same source through HlslInProcess::Compiler (D3DCompiler_47.dll of the system directory) with each variant's defines compiles; both
//                bytecodes disassemble; the instruction slots of each program are below 512; the disassembly without comments and the bytes are COMPARED
//                AND REPORTED, not required equal (the SDK's fxc carries its own d3dcompiler_47.dll, another build than the system's)
//   dxv_ss2_shaders_test --source <src/client/graphics/Direct3d9>      Exit: 0 pass, 77 skip (no D3DCompiler_47.dll: the first three checks still run), 1 fail.
#include "Direct3d9SoftShadowsShaders.h"
#include "HlslInProcess.h"
#include "ShaderCache.h"

#include <d3dcommon.h>

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    void check(bool ok, const char *format, ...)
    {
        if (ok)
            return;
        char text[512];
        va_list ap;
        va_start(ap, format);
        std::vsnprintf(text, sizeof text, format, ap);
        va_end(ap);
        std::printf("FAIL: %s\n", text);
        ++g_failures;
    }

    bool readText(const std::string &path, std::string &text)
    {
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return false;
        text.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        return true;
    }

    std::string withoutCr(const std::string &s)
    {
        std::string out;
        for (size_t i = 0; i < s.size(); ++i)
            if (!(s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n'))
                out.push_back(s[i]);
        return out;
    }

    typedef HRESULT(WINAPI *DisassembleFn)(const void *source, SIZE_T size, UINT flags, const char *comments, ID3DBlob **disassembly);
    bool disassemble(DisassembleFn fn, const void *code, size_t size, std::string &text)
    {
        ID3DBlob *blob = nullptr;
        if (FAILED(fn(code, size, 0, nullptr, &blob)) || !blob)
            return false;
        text.assign(static_cast<const char *>(blob->GetBufferPointer()), blob->GetBufferSize());
        blob->Release();
        while (!text.empty() && text.back() == '\0')
            text.pop_back();
        return true;
    }
    int instructionSlots(const std::string &text)
    {
        const size_t at = text.find("approximately ");
        return at == std::string::npos ? -1 : std::atoi(text.c_str() + at + 14);
    }
    std::string instructionsOnly(const std::string &text)
    {
        std::istringstream in(text);
        std::string line, out;
        while (std::getline(in, line))
        {
            size_t b = 0, e = line.size();
            while (b < e && std::isspace(static_cast<unsigned char>(line[b])))
                ++b;
            while (e > b && std::isspace(static_cast<unsigned char>(line[e - 1])))
                --e;
            if (e == b || line.compare(b, 2, "//") == 0)
                continue;
            out.append(line, b, e - b);
            out.push_back('\n');
        }
        return out;
    }

    // the constant registers a program reads (c# operands outside "def" lines) and those it defines, from its disassembly
    void constantRegisters(const std::string &instructions, std::set<int> &read, std::set<int> &defined)
    {
        std::istringstream in(instructions);
        std::string line;
        while (std::getline(in, line))
        {
            const bool def = line.compare(0, 4, "def ") == 0;
            for (size_t i = 0; i + 1 < line.size(); ++i)
            {
                if (line[i] != 'c' || !std::isdigit(static_cast<unsigned char>(line[i + 1])) || (i > 0 && (std::isalnum(static_cast<unsigned char>(line[i - 1])) || line[i - 1] == '_')))
                    continue;
                const int reg = std::atoi(line.c_str() + i + 1);
                (def ? defined : read).insert(reg);
                if (def)
                    break;   // the first operand of def is the register it defines
            }
        }
    }

    // "A=1 B=2" -> macros (kept alive by `storage`)
    std::vector<ShaderAssembler::Macro> macrosOf(const char *defines, std::vector<std::string> &storage)
    {
        storage.clear();
        std::istringstream in(defines);
        std::string word;
        while (in >> word)
            storage.push_back(word);
        std::vector<ShaderAssembler::Macro> macros;
        for (std::string &w : storage)
        {
            const size_t eq = w.find('=');
            if (eq != std::string::npos)
                w[eq] = '\0';
        }
        for (const std::string &w : storage)
            macros.push_back({ w.c_str(), w.c_str() + std::strlen(w.c_str()) + 1 });
        macros.push_back({ nullptr, nullptr });
        return macros;
    }
}

int main(int argc, char **argv)
{
    using namespace Direct3d9::SoftShadowShaders;
    std::string dir;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--source") == 0 && i + 1 < argc)
            dir = argv[++i];
    std::printf("dxv_ss2_shaders: the bytecode of the soft shadows (Direct3d9SoftShadowsShaders.h) against its source and the system's compiler\n");
    std::string hlsl;
    if (dir.empty() || !readText(dir + "/Direct3d9SoftShadows.hlsl", hlsl))
    {
        std::printf("FAIL: --source <dir of Direct3d9SoftShadows.hlsl> not given or not readable\n");
        return 1;
    }

    // ---- stale
    const std::string text = withoutCr(hlsl);
    const std::string hash = ShaderCache::hex(ShaderCache::sha256(text.data(), text.size()));
    std::printf("  source %s, header made from %s (%s)\n", hash.c_str(), kSourceSha256, kCompiler);
    check(hash == kSourceSha256, "Direct3d9SoftShadowsShaders.h is stale: run scripts\\build\\Regen-SoftShadowShaders.ps1 and commit the header");

    // ---- table
    const int programs = static_cast<int>(sizeof(kPrograms) / sizeof(kPrograms[0]));
    check(programs == 20 && kProgramCount == 20, "20 programs (%d)", programs);
    check(std::strcmp(kPrograms[P_vertex].entry, "softVs") == 0 && std::strcmp(kPrograms[P_mask].entry, "softMaskPs") == 0 &&
              std::strcmp(kPrograms[P_compositeInside].entry, "softCompositeInsidePs") == 0 &&
              std::strcmp(kPrograms[P_compositeOutside].entry, "softCompositeOutsidePs") == 0,
          "the first four programs are the vertex program, the mask and the two composites");
    for (int axis = 0; axis < 2; ++axis)
        for (int radius = 1; radius <= 8; ++radius)
        {
            char want[48];
            std::snprintf(want, sizeof want, "SOFT_AXIS=%d SOFT_RADIUS=%d", axis, radius);
            const Program &p = kPrograms[blurProgram(axis, radius)];
            check(std::strcmp(p.entry, "softBlurPs") == 0 && std::strcmp(p.defines, want) == 0, "blurProgram(%d, %d) is %s %s (want softBlurPs %s)", axis, radius,
                  p.entry, p.defines, want);
        }

    // ---- tokens
    for (const Program &p : kPrograms)
    {
        const size_t words = p.bytes / 4;
        const uint32_t version = std::strcmp(p.profile, "vs_3_0") == 0 ? 0xFFFE0300u : 0xFFFF0300u;
        check(p.bytes % 4 == 0 && words > 2 && p.words[0] == version && p.words[words - 1] == 0x0000FFFFu, "%s: version 0x%08x, end 0x%08x, %zu bytes", p.name,
              p.words[0], p.words[words - 1], p.bytes);
    }

    // ---- in-process (and the constants, from the disassembly)
    HlslInProcess::Compiler compiler;
    std::string why;
    if (!compiler.load(HlslInProcess::defaultCandidates(), why) || compiler.kind() != HlslInProcess::kD3dCompiler)
    {
        std::printf("SKIP: the system's D3DCompiler_47.dll is not available: %s\n", why.c_str());
        return g_failures ? 1 : 77;
    }
    const HMODULE module = LoadLibraryExW(compiler.file().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    const DisassembleFn disassembleFn = module ? reinterpret_cast<DisassembleFn>(reinterpret_cast<void *>(GetProcAddress(module, "D3DDisassemble"))) : nullptr;
    check(disassembleFn != nullptr, "D3DDisassemble found in %ls", compiler.file().c_str());
    if (!disassembleFn)
        return 1;
    std::printf("  in-process compiler: %ls\n", compiler.file().c_str());
    int sameBytes = 0, sameInstructions = 0;
    for (const Program &p : kPrograms)
    {
        std::vector<std::string> storage;
        const std::vector<ShaderAssembler::Macro> macros = macrosOf(p.defines, storage);
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(hlsl.data(), static_cast<unsigned>(hlsl.size()), macros.data(), nullptr, p.entry, p.profile, 0, code, errors);
        check(hr >= 0 && !code.empty(), "%s: the in-process compile failed (0x%08lx): %s", p.name, static_cast<unsigned long>(hr), errors.c_str());
        std::string fromHeader, fromProcess;
        check(disassemble(disassembleFn, p.words, p.bytes, fromHeader), "%s: the checked-in bytecode disassembles", p.name);
        if (hr < 0 || code.empty() || fromHeader.empty())
            continue;
        check(disassemble(disassembleFn, code.data(), code.size(), fromProcess), "%s: the in-process bytecode disassembles", p.name);
        const std::string ih = instructionsOnly(fromHeader), ip = instructionsOnly(fromProcess);
        std::set<int> read, defined;
        constantRegisters(ih, read, defined);
        std::string foreign;
        for (int r : read)
            if (!defined.count(r))
                foreign += " c" + std::to_string(r);
        check(foreign.empty(), "%s reads constant registers it does not define:%s (the game's constants)", p.name, foreign.c_str());
        const int slotsHeader = instructionSlots(fromHeader), slotsProcess = instructionSlots(fromProcess);
        const bool bytesEqual = code.size() == p.bytes && std::memcmp(code.data(), p.words, p.bytes) == 0;
        sameBytes += bytesEqual ? 1 : 0;
        sameInstructions += ih == ip ? 1 : 0;
        std::printf("  %-18s %s %-28s fxc %5zu bytes %3d slots; in-process %5zu bytes %3d slots; bytes %s, instructions %s\n", p.name, p.profile, p.defines,
                    p.bytes, slotsHeader, code.size(), slotsProcess, bytesEqual ? "equal" : "differ", ih == ip ? "equal" : "DIFFER (reported)");
        check(slotsHeader > 0 && slotsHeader < 512 && slotsProcess > 0 && slotsProcess < 512, "%s: %d / %d instruction slots (below 512)", p.name, slotsHeader,
              slotsProcess);
    }
    std::printf("  %d of %d programs byte-equal, %d of %d with equal instructions\n", sameBytes, programs, sameInstructions, programs);
    std::printf("dxv_ss2_shaders: %s\n", g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
