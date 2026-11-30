// hlslHelper.exe, the 32-bit process that runs the original D3DXCompileShader.
// hlslHelperMain.cpp
//
//
//   hlslHelper.exe --pipe <name> --dll <s207_r.dll>
//       the service the client starts (HlslHelperClient): answers kCompile requests on the pipe until kQuit or until the pipe closes.
//   hlslHelper.exe --prewarm --client <install dir> [--cache <dir>] [--dll <s207_r.dll>] [--profile vs_2_0] [--precision 24|53] [--quiet]
//       compiles every "//hlsl" vertex program of the install for the texture coordinate set assignments of HlslProgram::defaultMasks and stores the
//       token streams in the shader cache (ShaderCache.h) under the keys the plugin computes, so that the x64 client finds them and never needs the helper.
//       --precision is the x87 precision the client computes with when it compiles (24: Direct3D without D3DCREATE_FPU_PRESERVE, which the plugin uses).
//   hlslHelper.exe --digest <file>      prints the SHA-256 of a file (the compiler identity of the cache keys is that of s207_r.dll)
#include "HlslCompilerHost.h"
#include "HlslCorpus.h"
#include "HlslProgram.h"
#include "HlslProtocol.h"
#include "ShaderCache.h"

#include <shellapi.h>

#include <float.h>

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    const long kEFail = static_cast<long>(0x80004005L);

    std::string narrow(const std::wstring &w)
    {
        if (w.empty())
            return std::string();
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(static_cast<size_t>(n > 0 ? n : 0), '\0');
        if (n > 0)
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
        return s;
    }

    // ---- the include handler of the service: the files are the client's, asked for over the pipe -----------------------------------------------------------
    class ForwardingInclude : public ShaderAssembler::Include
    {
    public:
        explicit ForwardingInclude(HlslProtocol::Channel &channel) : m_channel(channel) {}
        bool broken() const { return m_broken; }
        long __stdcall Open(unsigned type, const char *fileName, const void *, const void **data, unsigned *bytes) override
        {
            const uint32_t id = ++m_nextId;
            HlslProtocol::Writer ask;
            ask.u32(id);
            ask.u32(type);
            ask.string(fileName);
            HlslProtocol::Message reply;
            std::vector<uint8_t> payload;
            if (!m_channel.write(HlslProtocol::kIncludeOpen, ask) || !m_channel.read(reply, payload) || reply != HlslProtocol::kIncludeData)
            {
                m_broken = true;
                return kEFail;
            }
            HlslProtocol::Reader r(payload.data(), payload.size());
            const uint32_t answered = r.u32();
            const long hr = static_cast<long>(r.u32());
            std::vector<uint8_t> content;
            r.bytes(content);
            if (!r.ok() || answered != id)
            {
                m_broken = true;
                return kEFail;
            }
            if (hr != 0)
                return hr;
            std::vector<uint8_t> &buffer = m_buffers[id];
            buffer = content;
            buffer.push_back(0);                                   // a NUL after the text, as the client's handler gives
            *data = buffer.data();
            *bytes = static_cast<unsigned>(content.size());
            m_ids[buffer.data()] = id;
            return 0;
        }
        long __stdcall Close(const void *data) override
        {
            std::map<const void *, uint32_t>::iterator found = m_ids.find(data);
            if (found == m_ids.end())
                return 0;
            HlslProtocol::Writer note;
            note.u32(found->second);
            if (!m_channel.write(HlslProtocol::kIncludeClose, note))
                m_broken = true;
            m_buffers.erase(found->second);
            m_ids.erase(found);
            return 0;
        }

    private:
        HlslProtocol::Channel &m_channel;
        uint32_t m_nextId = 0;
        bool m_broken = false;
        std::map<uint32_t, std::vector<uint8_t>> m_buffers;
        std::map<const void *, uint32_t> m_ids;
    };

    int service(const std::wstring &pipeName, const std::wstring &dll)
    {
        HANDLE pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE)
            return 2;
        HlslProtocol::Channel channel(pipe, nullptr, false, INFINITE);
        HlslCompilerHost::Host host;
        std::string why;
        const bool loaded = host.load(dll, why);
        HlslProtocol::Writer hello;
        hello.u32(HlslProtocol::kVersion);
        uint8_t digest[32] = {};
        if (loaded)
            std::memcpy(digest, host.fileDigest(), 32);
        hello.raw(digest, 32);
        hello.string(loaded ? "" : why.c_str());
        if (!channel.write(HlslProtocol::kHello, hello) || !loaded)
            return loaded ? 3 : 4;
        for (;;)
        {
            HlslProtocol::Message type;
            std::vector<uint8_t> payload;
            if (!channel.read(type, payload) || type == HlslProtocol::kQuit)
                return 0;
            if (type != HlslProtocol::kCompile)
                return 5;
            HlslProtocol::Reader r(payload.data(), payload.size());
            const unsigned x87 = r.u32();
            const unsigned sse = r.u32();
            const unsigned flags = r.u32();
            std::vector<uint8_t> source;
            r.bytes(source);
            std::string entry, profile;
            bool entryNull = false, profileNull = false;
            r.string(entry, &entryNull);
            r.string(profile, &profileNull);
            const uint32_t count = r.u32();
            std::vector<std::string> names, definitions;
            std::vector<bool> definitionNull;
            for (uint32_t i = 0; i < count && r.ok(); ++i)
            {
                std::string name, definition;
                bool definitionIsNull = false;
                r.string(name);
                r.string(definition, &definitionIsNull);
                names.push_back(name);
                definitions.push_back(definition);
                definitionNull.push_back(definitionIsNull);
            }
            if (!r.ok())
                return 6;
            std::vector<ShaderAssembler::Macro> macros;
            for (size_t i = 0; i < names.size(); ++i)
                macros.push_back(ShaderAssembler::Macro{ names[i].c_str(), definitionNull[i] ? nullptr : definitions[i].c_str() });
            macros.push_back(ShaderAssembler::Macro{ nullptr, nullptr });
            source.push_back(0);
            ForwardingInclude include(channel);
            std::vector<uint8_t> code;
            std::string errors;
            const long hr = host.compile(reinterpret_cast<const char *>(source.data()), static_cast<unsigned>(source.size() - 1), macros.data(), &include,
                                         entryNull ? nullptr : entry.c_str(), profileNull ? nullptr : profile.c_str(), flags, x87, sse, code, errors);
            if (include.broken())
                return 7;
            HlslProtocol::Writer result;
            result.u32(static_cast<uint32_t>(hr));
            result.bytes(code.data(), code.size());
            result.bytes(errors.data(), errors.size());
            if (!channel.write(HlslProtocol::kResult, result))
                return 8;
        }
    }

    // ---- the prewarm command -----------------------------------------------------------------------------------------------------------------------------
    int prewarm(const std::string &client, const std::wstring &cacheDirectory, const std::wstring &dllArgument, const std::string &profile, int precision, bool quiet)
    {
        std::wstring dll = dllArgument;
        if (dll.empty())
        {
            const int n = MultiByteToWideChar(CP_UTF8, 0, client.c_str(), -1, nullptr, 0);
            std::wstring w(static_cast<size_t>(n > 0 ? n : 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, client.c_str(), -1, &w[0], n);
            w.resize(wcslen(w.c_str()));
            dll = w + L"\\s207_r.dll";
        }
        HlslCompilerHost::Host host;
        std::string why;
        if (!host.load(dll, why))
        {
            std::fprintf(stderr, "prewarm: %s: %s\n", narrow(dll).c_str(), why.c_str());
            return 2;
        }
        HlslCorpus::Install install;
        if (!install.load(client))
        {
            std::fprintf(stderr, "prewarm: no client install in %s\n", client.c_str());
            return 2;
        }
        std::wstring directory = cacheDirectory.empty() ? ShaderCache::defaultDirectory() : cacheDirectory;
        if (directory.empty())
        {
            std::fprintf(stderr, "prewarm: no cache directory (--cache <dir>, SWG_SHADER_CACHE_DIR or LOCALAPPDATA)\n");
            return 2;
        }
        ShaderCache::Store store;
        if (!store.open(directory))
        {
            std::fprintf(stderr, "prewarm: the cache directory %s can not be created\n", narrow(directory).c_str());
            return 2;
        }
        // the client computes with Direct3D's setup (24 bit, round to nearest, all exceptions masked) unless told otherwise
        unsigned ignored = 0;
        _controlfp_s(&ignored, precision == 53 ? _PC_53 : _PC_24, _MCW_PC);
        _controlfp_s(&ignored, _RC_NEAR, _MCW_RC);
        unsigned x87 = 0, sse = 0;
        HlslCompilerHost::currentWords(x87, sse);
        // the key parts are computed by the plugin's own functions (ShaderCache.h), so the prewarm writes exactly the entries the plugin looks up
        const uint64_t state = ShaderCache::floatingPointStateKey(x87, sse);
        ShaderCache::Digest file;
        ShaderCache::fileDigest(dll, file);
        const ShaderCache::Digest identity = ShaderCache::compilerIdentityKey(file);

        const std::vector<std::string> names = install.vertexPrograms(client);
        unsigned programs = 0, hlsl = 0, compiled = 0, already = 0, failed = 0;
        for (size_t i = 0; i < names.size(); ++i)
        {
            std::vector<uint8_t> bytes;
            if (!install.read(names[i], bytes) || bytes.empty())
                continue;
            ++programs;
            const HlslProgram::Program program = HlslProgram::scan(std::string(bytes.begin(), bytes.end()));
            if (!program.hlsl)
                continue;
            ++hlsl;
            const std::vector<unsigned> masks = HlslProgram::defaultMasks(program);
            for (size_t m = 0; m < masks.size(); ++m)
            {
                const HlslProgram::HlslMacros macros(program, masks[m]);
                const ShaderCache::Digest key = ShaderCache::vertexProgramKey(&identity, ShaderCache::kCompiledVertexProgram, state, program.source.c_str(),
                                                                              static_cast<unsigned>(program.source.size()), macros.pairs(), profile.c_str(), "main");
                std::shared_ptr<const ShaderCache::Entry> existing;
                if (store.find(key, existing) != ShaderCache::Store::kNone)
                {
                    ++already;
                    continue;
                }
                HlslCorpus::VfsInclude include(install);
                std::vector<uint8_t> code;
                std::string errors;
                const long hr = host.compile(program.source.c_str(), static_cast<unsigned>(program.source.size()), macros.macros().data(), &include, "main", profile.c_str(), 0, x87,
                                             sse, code, errors);
                ShaderCache::Entry entry;
                entry.kind = ShaderCache::kCompiledVertexProgram;
                entry.includes = include.records;
                entry.tokens.resize(code.size() / 4);
                if (!code.empty())
                    std::memcpy(entry.tokens.data(), code.data(), entry.tokens.size() * 4);
                if (hr < 0 || !ShaderCache::plausibleShaderTokens(entry.tokens.data(), entry.tokens.size(), true))
                {
                    ++failed;                       // the client can not use these either (Fatal "Could not compile shader")
                    if (!quiet)
                        std::printf("  does not compile: %s (mask %03x) hr=%08lx\n", names[i].c_str(), masks[m], static_cast<unsigned long>(hr));
                    continue;
                }
                store.put(key, entry);
                ++compiled;
            }
        }
        store.flush(60000);
        const ShaderCache::StoreStatistics statistics = store.statistics();
        std::printf("prewarm: %u vertex programs, %u \"//hlsl\"; %u compiled and stored, %u already in the cache, %u do not compile (%s, x87 %d bit)\n", programs, hlsl,
                    compiled, already, failed, profile.c_str(), precision);
        std::printf("prewarm: cache %s: %u entry files written, %u store failures\n", narrow(directory).c_str(), statistics.stored, statistics.storeFailures);
        return statistics.storeFailures == 0 ? 0 : 1;
    }
}

int wmain(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::wstring pipeName, dll, cache;
    std::string client, profile = "vs_2_0";
    int precision = 24;
    bool prewarmMode = false, quiet = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::wstring a = argv[i];
        const bool more = i + 1 < argc;
        if (a == L"--pipe" && more) pipeName = argv[++i];
        else if (a == L"--dll" && more) dll = argv[++i];
        else if (a == L"--cache" && more) cache = argv[++i];
        else if (a == L"--client" && more) client = narrow(argv[++i]);
        else if (a == L"--profile" && more) profile = narrow(argv[++i]);
        else if (a == L"--precision" && more) precision = _wtoi(argv[++i]);
        else if (a == L"--prewarm") prewarmMode = true;
        else if (a == L"--quiet") quiet = true;
        else if (a == L"--digest" && more)
        {
            ShaderCache::Digest d;
            if (!ShaderCache::fileDigest(argv[++i], d))
                return 2;
            std::printf("%s\n", ShaderCache::hex(d).c_str());
            return 0;
        }
        else
        {
            std::fprintf(stderr, "hlslHelper: unknown argument %s\n", narrow(a).c_str());
            return 64;
        }
    }
    if (prewarmMode)
        return prewarm(client, cache, dll, profile, precision, quiet);
    if (!pipeName.empty() && !dll.empty())
        return service(pipeName, dll);
    std::fprintf(stderr, "usage: hlslHelper --pipe <name> --dll <s207_r.dll> | --prewarm --client <dir> [--cache <dir>] [--dll <file>] [--profile vs_2_0] [--precision 24|53] | --digest <file>\n");
    return 64;
}
