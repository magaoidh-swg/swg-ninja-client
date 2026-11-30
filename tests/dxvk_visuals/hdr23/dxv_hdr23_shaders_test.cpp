// dxv_hdr23_shaders_test.cpp -- the checked-in bytecode of the HDR output's convert programs (src/client/graphics/Direct3d9/
// Direct3d9HdrShaders.h, made by scripts/build/Regen-HdrShaders.ps1 with the Windows SDK's fxc) against its source (Direct3d9Hdr.hlsl) and the plugin's
// in-process compiler.  No GPU.  The model is tests/dxvk_visuals/st2/dxv_st2_shaders_test.cpp.
//   stale        the SHA-256 of the source (CRLF read as LF) equals the one the header recorded
//   table        the vertex program and the two convert programs, in that order, with their kinds
//   tokens       version tokens (vs_3_0 / ps_3_0) and end tokens
//   in-process   the same source through HlslInProcess::Compiler (the system's D3DCompiler_47.dll) compiles for every entry point; both disassemble; the
//                pixel programs read c34 / c35 only (nothing of the game's c0 .. c31), their own literals (def) stay below c32; the vertex program reads no
//                constant; fewer than 512 instruction slots.  Bytes and instructions compared and reported, not required equal.
//   dxv_hdr23_shaders_test --source <src/client/graphics/Direct3d9>      Exit: 0 pass, 77 skip (no D3DCompiler_47.dll), 1 fail.
// New test code.  Not part of the product.
#include "Direct3d9HdrShaders.h"
#include "HlslInProcess.h"
#include "ShaderCache.h"

#include <d3dcommon.h>

#include <algorithm>
#include <cctype>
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
        return at == std::string::npos ? -1 : std::atoi(text.c_str() + at + std::strlen(key));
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
                    (def ? defined : read).push_back(std::atoi(line.c_str() + i + 1));
                    if (def)
                        break;
                }
        }
    }
}

int main(int argc, char **argv)
{
    using Direct3d9::hdrShaders::kPrograms;
    std::string dir;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--source") == 0 && i + 1 < argc)
            dir = argv[++i];
    std::printf("dxv_hdr23_shaders: the convert programs' bytecode (Direct3d9HdrShaders.h) against its source and the in-process compiler\n");
    std::string hlsl;
    if (dir.empty() || !readText(dir + "/Direct3d9Hdr.hlsl", hlsl))
    {
        std::printf("FAIL: --source <dir of Direct3d9Hdr.hlsl> not given or not readable\n");
        return 1;
    }
    const std::string hashed = withoutCr(hlsl);
    const std::string hash = ShaderCache::hex(ShaderCache::sha256(hashed.data(), hashed.size()));
    std::printf("  source %s, header made from %s (%s)\n", hash.c_str(), Direct3d9::hdrShaders::kSourceSha256, Direct3d9::hdrShaders::kCompiler);
    CHECK(hash == Direct3d9::hdrShaders::kSourceSha256, "Direct3d9HdrShaders.h is stale: run scripts\\build\\Regen-HdrShaders.ps1 and commit the header");

    const size_t count = sizeof(kPrograms) / sizeof(kPrograms[0]);
    CHECK(count == 3 && kPrograms[0].kind == 0 && kPrograms[1].kind == 1 && kPrograms[2].kind == 2, "the table: the vertex program, the convert, the highlights");
    for (const auto &p : kPrograms)
    {
        const size_t words = p.bytes / 4;
        const uint32_t version = std::strcmp(p.profile, "vs_3_0") == 0 ? 0xFFFE0300u : 0xFFFF0300u;
        CHECK(p.bytes % 4 == 0 && words > 2 && p.words[0] == version && p.words[words - 1] == 0x0000FFFFu, "%s: version 0x%08x, end 0x%08x", p.entry,
              p.words[0], p.words[words - 1]);
    }

    HlslInProcess::Compiler compiler;
    std::string why;
    if (!compiler.load(HlslInProcess::defaultCandidates(), why) || compiler.kind() != HlslInProcess::kD3dCompiler)
    {
        std::printf("SKIP: the in-process compiler (D3DCompiler_47.dll of the system directory) is not available: %s\n", why.c_str());
        return g_failures ? 1 : 77;
    }
    const HMODULE module = LoadLibraryExW(compiler.file().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    const DisassembleFn disassembleFn = module ? reinterpret_cast<DisassembleFn>(reinterpret_cast<void *>(GetProcAddress(module, "D3DDisassemble"))) : nullptr;
    CHECK(disassembleFn != nullptr, "D3DDisassemble not found");
    if (!disassembleFn)
        return 1;
    for (const auto &p : kPrograms)
    {
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(hlsl.data(), static_cast<unsigned>(hlsl.size()), nullptr, nullptr, p.entry, p.profile, 0, code, errors);
        CHECK(hr >= 0 && !code.empty(), "%s: the in-process compile failed (0x%08lx): %s", p.entry, static_cast<unsigned long>(hr), errors.c_str());
        if (hr < 0 || code.empty())
            continue;
        std::string fromHeader, fromProcess;
        const bool ok = disassemble(disassembleFn, p.words, p.bytes, fromHeader) && disassemble(disassembleFn, code.data(), code.size(), fromProcess);
        CHECK(ok, "%s: D3DDisassemble failed", p.entry);
        if (!ok)
            continue;
        const int slotsHeader = instructionSlots(fromHeader), slotsProcess = instructionSlots(fromProcess);
        const bool bytesEqual = code.size() == p.bytes && std::memcmp(code.data(), p.words, p.bytes) == 0;
        const std::string ih = instructionsOnly(fromHeader), ip = instructionsOnly(fromProcess);
        std::printf("  %-24s %s: fxc %zu bytes, %d slots; in-process %zu bytes, %d slots; bytes %s, instructions %s\n", p.entry, p.profile, p.bytes, slotsHeader,
                    code.size(), slotsProcess, bytesEqual ? "equal" : "differ", ih == ip ? "equal" : "DIFFER (reported, not failed)");
        CHECK(slotsHeader > 0 && slotsHeader < 512 && slotsProcess > 0 && slotsProcess < 512, "%s: %d / %d instruction slots", p.entry, slotsHeader, slotsProcess);
        std::vector<int> read, defined;
        constantRegisters(ih, read, defined);
        bool readOk = true;
        for (int r : read)
            if (p.kind == 0 || (r != 34 && r != 35 && std::find(defined.begin(), defined.end(), r) == defined.end()))
                readOk = false;
        for (int r : defined)
            if (r >= 32)
                readOk = false;
        CHECK(readOk, "%s: reads a constant register other than c34 / c35 (or its literals reach c32)", p.entry);
    }
    if (g_failures)
    {
        std::printf("dxv_hdr23_shaders: %d check(s) FAILED\n", g_failures);
        return 1;
    }
    std::printf("dxv_hdr23_shaders: PASS\n");
    return 0;
}
