// dxv_st2_shaders_test.cpp -- the checked-in bytecode of the scene target's composite programs
// (src/client/graphics/Direct3d9/Direct3d9SceneCompositeShaders.h, made by scripts/build/Regen-SceneCompositeShaders.ps1 with the Windows SDK's fxc) against
// its source (Direct3d9SceneComposite.hlsl) and against the plugin's own in-process compiler.  No GPU.  The model is tests/dxvk-visuals/smaa/smaa_shaders_test.cpp.
//   stale        the SHA-256 of the source (CRLF read as LF) equals the one the header recorded: the header was made from this source
//   source       nothing in the source that the plugin's in-process path rewrites (HlslInProcess.cpp: input register annotations, "#pragma def", the name
//                "point"), so both compilers see the same text
//   table        the vertex program, the copy, and for each filter every number of taps the composite can ask for (2 ceil(radius footprint) + 2 with the
//                footprint up to 4: SWG_D3D9_SCENE_SCALE goes to 400 %): box 4 / 6, bilinear 4 .. 10, bicubic 6 .. 18
//   tokens       each program starts with its version token (vs_3_0 0xFFFE0300, ps_3_0 0xFFFF0300) and ends with the end token; the pixel programs read c32 /
//                c33 only (the listing's register table), nothing below c32 (the game's registers)
//   in-process   the same source through HlslInProcess::Compiler (D3DCompiler_47.dll of the system) compiles for every entry point; both bytecodes
//                disassemble; the instruction slots of each program are below 512 (the ps_3_0 / vs_3_0 minimum).  The disassembly without comment lines
//                and the bytes are COMPARED AND REPORTED, not required equal (the SDK's fxc uses its own d3dcompiler_47.dll).
//   dxv_st2_shaders_test --source <src/client/graphics/Direct3d9>      Exit: 0 pass, 77 skip (no D3DCompiler_47.dll in the system directory), 1 fail.
// New test code.  Not part of the product.
#include "Direct3d9SceneCompositeShaders.h"
#include "HlslInProcess.h"
#include "ShaderCache.h"

#include <d3dcommon.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace
{
int g_failures = 0;

#define CHECK(cond, ...)                                     \
    do                                                       \
    {                                                        \
        if (!(cond))                                         \
        {                                                    \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                        \
            std::printf("\n");                               \
            ++g_failures;                                    \
        }                                                    \
    } while (0)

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
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
        if (!(s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n'))
            out.push_back(s[i]);
    return out;
}

std::string withoutComments(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s.compare(i, 2, "//") == 0)
        {
            while (i < s.size() && s[i] != '\n')
                ++i;
            out.push_back('\n');
        }
        else if (s.compare(i, 2, "/*") == 0)
        {
            const size_t end = s.find("*/", i + 2);
            i = end == std::string::npos ? s.size() : end + 1;
            out.push_back(' ');
        }
        else
            out.push_back(s[i]);
    }
    return out;
}

bool isIdentifierChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

typedef HRESULT(WINAPI *DisassembleFn)(const void *source, SIZE_T size, UINT flags, const char *comments, ID3DBlob **disassembly);

bool disassemble(DisassembleFn fn, const void *code, size_t size, std::string &text)
{
    ID3DBlob *blob = nullptr;
    const HRESULT hr = fn(code, size, 0, nullptr, &blob);
    if (FAILED(hr) || !blob)
        return false;
    text.assign(static_cast<const char *>(blob->GetBufferPointer()), blob->GetBufferSize());
    blob->Release();
    while (!text.empty() && text.back() == '\0')
        text.pop_back();
    return true;
}

int instructionSlots(const std::string &text)
{
    const char *key = "approximately ";
    const size_t at = text.find(key);
    if (at == std::string::npos)
        return -1;
    return std::atoi(text.c_str() + at + std::strlen(key));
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

// the constant registers an instruction line of the disassembly reads (c<n>, not the "def c<n>" lines, which are the program's own literals)
void constantRegisters(const std::string &instructions, std::vector<int> &read, std::vector<int> &defined)
{
    std::istringstream in(instructions);
    std::string line;
    while (std::getline(in, line))
    {
        const bool def = line.compare(0, 4, "def ") == 0;
        for (size_t i = 0; i + 1 < line.size(); ++i)
            if (line[i] == 'c' && std::isdigit(static_cast<unsigned char>(line[i + 1])) && (i == 0 || !isIdentifierChar(line[i - 1])))
            {
                const int r = std::atoi(line.c_str() + i + 1);
                (def ? defined : read).push_back(r);
                if (def)
                    break;                                   // "def c<n>, ...": the rest are literals
            }
    }
}

int firstDifferentLine(const std::string &a, const std::string &b, std::string &la, std::string &lb)
{
    std::istringstream ia(a), ib(b);
    int n = 0;
    while (true)
    {
        ++n;
        const bool ga = static_cast<bool>(std::getline(ia, la)), gb = static_cast<bool>(std::getline(ib, lb));
        if (!ga && !gb)
            return 0;
        if (ga != gb || la != lb)
        {
            if (!ga)
                la = "(end)";
            if (!gb)
                lb = "(end)";
            return n;
        }
    }
}
}

int main(int argc, char **argv)
{
    using Direct3d9::compositeShaders::kPrograms;
    std::string dir;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--source") == 0 && i + 1 < argc)
            dir = argv[++i];
    std::printf("dxv_st2_shaders: the bytecode of the composite (Direct3d9SceneCompositeShaders.h) against its source and the in-process compiler\n");
    if (dir.empty())
    {
        std::printf("FAIL: --source <dir of Direct3d9SceneComposite.hlsl> not given\n");
        return 1;
    }
    std::string hlsl;
    if (!readText(dir + "/Direct3d9SceneComposite.hlsl", hlsl))
    {
        std::printf("FAIL: cannot read Direct3d9SceneComposite.hlsl in %s\n", dir.c_str());
        return 1;
    }

    // ---- stale ----------------------------------------------------------------------------------------------------------------------------------------
    const std::string hashed = withoutCr(hlsl);
    const std::string hash = ShaderCache::hex(ShaderCache::sha256(hashed.data(), hashed.size()));
    std::printf("  source %s, header made from %s (%s)\n", hash.c_str(), Direct3d9::compositeShaders::kSourceSha256, Direct3d9::compositeShaders::kCompiler);
    CHECK(hash == Direct3d9::compositeShaders::kSourceSha256,
          "Direct3d9SceneCompositeShaders.h is stale: run scripts\\build\\Regen-SceneCompositeShaders.ps1 and commit the header");

    // ---- source ---------------------------------------------------------------------------------------------------------------------------------------
    {
        const std::string code = withoutComments(withoutCr(hlsl));
        size_t inputRegisters = 0, pragmas = 0, pointNames = 0;
        for (size_t at = code.find("register"); at != std::string::npos; at = code.find("register", at + 1))
        {
            size_t i = at + 8;
            while (i < code.size() && std::isspace(static_cast<unsigned char>(code[i])))
                ++i;
            if (i < code.size() && code[i] == '(')
            {
                ++i;
                while (i < code.size() && std::isspace(static_cast<unsigned char>(code[i])))
                    ++i;
                inputRegisters += (i < code.size() && code[i] == 'v') ? 1 : 0;
            }
        }
        for (size_t at = code.find("#pragma"); at != std::string::npos; at = code.find("#pragma", at + 1))
            ++pragmas;
        for (size_t at = code.find("point"); at != std::string::npos; at = code.find("point", at + 1))
            if ((at == 0 || !isIdentifierChar(code[at - 1])) && (at + 5 >= code.size() || !isIdentifierChar(code[at + 5])))
                ++pointNames;
        std::printf("  source: %zu input register annotations, %zu #pragma lines, %zu uses of the name \"point\" (all must be 0)\n", inputRegisters, pragmas, pointNames);
        CHECK(inputRegisters == 0 && pragmas == 0 && pointNames == 0, "the source has text the in-process path rewrites");
    }

    // ---- table ----------------------------------------------------------------------------------------------------------------------------------------
    {
        auto has = [&](int filter, int taps) {
            for (const auto &p : kPrograms)
                if (p.filter == filter && (filter < 0 || p.taps == taps))
                    return true;
            return false;
        };
        CHECK(has(-1, 0) && std::strcmp(kPrograms[0].profile, "vs_3_0") == 0, "the vertex program first");
        CHECK(has(-2, 1), "the copy program");
        const double radius[3] = { 0.5, 1.0, 2.0 };
        int needed = 0;
        for (int f = 0; f < 3; ++f)
            for (double footprint = 1.0; footprint <= 4.0 + 1e-9; footprint += 1.0 / 64.0)
            {
                const int taps = 2 * static_cast<int>(std::ceil(radius[f] * footprint - 1e-9)) + 2;
                ++needed;
                CHECK(has(f, taps), "filter %d at footprint %.4f needs %d taps: no program", f, footprint, taps);
            }
        std::printf("  table: %zu programs; every (filter, taps) of footprints 1 .. 4 has one (%d checked)\n", sizeof(kPrograms) / sizeof(kPrograms[0]), needed);
    }

    // ---- tokens ---------------------------------------------------------------------------------------------------------------------------------------
    for (const auto &p : kPrograms)
    {
        const size_t words = p.bytes / 4;
        const uint32_t version = std::strcmp(p.profile, "vs_3_0") == 0 ? 0xFFFE0300u : 0xFFFF0300u;
        CHECK(p.bytes % 4 == 0 && words > 2 && p.words[0] == version && p.words[words - 1] == 0x0000FFFFu, "%s: version 0x%08x, end 0x%08x, %zu bytes", p.entry,
              p.words[0], p.words[words - 1], p.bytes);
    }

    // ---- in-process -----------------------------------------------------------------------------------------------------------------------------------
    HlslInProcess::Compiler compiler;
    std::string why;
    if (!compiler.load(HlslInProcess::defaultCandidates(), why) || compiler.kind() != HlslInProcess::kD3dCompiler)
    {
        std::printf("SKIP: the in-process compiler (D3DCompiler_47.dll of the system directory) is not available: %s\n", why.c_str());
        return g_failures ? 1 : 77;
    }
    std::printf("  in-process compiler: %ls\n", compiler.file().c_str());
    const HMODULE module = LoadLibraryExW(compiler.file().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    const DisassembleFn disassembleFn = module ? reinterpret_cast<DisassembleFn>(reinterpret_cast<void *>(GetProcAddress(module, "D3DDisassemble"))) : nullptr;
    CHECK(disassembleFn != nullptr, "D3DDisassemble not found in %ls", compiler.file().c_str());
    if (!disassembleFn)
        return 1;
    int sameBytes = 0, sameInstructions = 0;
    for (const auto &p : kPrograms)
    {
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(hlsl.data(), static_cast<unsigned>(hlsl.size()), nullptr, nullptr, p.entry, p.profile, 0, code, errors);
        CHECK(hr >= 0 && !code.empty(), "%s (%s): the in-process compile failed (0x%08lx): %s", p.entry, p.profile, static_cast<unsigned long>(hr), errors.c_str());
        if (hr < 0 || code.empty())
            continue;
        if (!errors.empty())
            std::printf("  %s: compiler messages: %s\n", p.entry, errors.c_str());
        std::string fromHeader, fromProcess;
        const bool okHeader = disassemble(disassembleFn, p.words, p.bytes, fromHeader), okProcess = disassemble(disassembleFn, code.data(), code.size(), fromProcess);
        CHECK(okHeader && okProcess, "%s: D3DDisassemble failed (header %d, in-process %d)", p.entry, okHeader ? 1 : 0, okProcess ? 1 : 0);
        if (!okHeader || !okProcess)
            continue;
        const int slotsHeader = instructionSlots(fromHeader), slotsProcess = instructionSlots(fromProcess);
        const bool bytesEqual = code.size() == p.bytes && std::memcmp(code.data(), p.words, p.bytes) == 0;
        const std::string ih = instructionsOnly(fromHeader), ip = instructionsOnly(fromProcess);
        std::string lh, lp;
        const int line = firstDifferentLine(ih, ip, lh, lp);
        sameBytes += bytesEqual ? 1 : 0;
        sameInstructions += line == 0 ? 1 : 0;
        std::printf("  %-22s %s: fxc %zu bytes, %d slots; in-process %zu bytes, %d slots; bytes %s, instructions %s\n", p.entry, p.profile, p.bytes, slotsHeader,
                    code.size(), slotsProcess, bytesEqual ? "equal" : "differ", line == 0 ? "equal" : "DIFFER (reported, not failed)");
        if (line)
            std::printf("    first differing instruction line %d: fxc \"%s\", in-process \"%s\"\n", line, lh.c_str(), lp.c_str());
        CHECK(slotsHeader > 0 && slotsHeader < 512 && slotsProcess > 0 && slotsProcess < 512, "%s: %d / %d instruction slots (must be below 512)", p.entry, slotsHeader,
              slotsProcess);
        // the constants: the vertex program reads none; a pixel program reads c32 / c33 only, its literals (def) are below c32 and never collide with them
        std::vector<int> read, defined;
        constantRegisters(ih, read, defined);
        bool readOk = true;
        for (int r : read)
            if (p.filter == -1 || (r != 32 && r != 33 && std::find(defined.begin(), defined.end(), r) == defined.end()))
                readOk = false;
        for (int r : defined)
            if (r >= 32)
                readOk = false;
        CHECK(readOk, "%s: reads a constant register other than c32 / c33 (or its literals reach c32)", p.entry);
    }
    const int programs = static_cast<int>(sizeof(kPrograms) / sizeof(kPrograms[0]));
    std::printf("  %d of %d programs byte-equal, %d of %d with equal instructions (comments removed)\n", sameBytes, programs, sameInstructions, programs);
    if (g_failures)
    {
        std::printf("dxv_st2_shaders: %d check(s) FAILED\n", g_failures);
        return 1;
    }
    std::printf("dxv_st2_shaders: PASS\n");
    return 0;
}
