// w64c_03_protocol_test.cpp -- x86 and x64: the wire format and the client library of the HLSL
// compiler helper, against a FAKE helper (this very executable started with --pipe, so nothing of the original is needed).
//
// Covers: the Writer / Reader (round trips, NULL strings, truncated and oversized input refused), a frame
// over a real named pipe, and the client library against fake helpers with five behaviours: a good one (echo: answers a compile with the request it
// got and asks the include handler for a file, so the order Open ... Close and the macro / word / flag encoding are checked), one that exits at once, one
// that sends a hello of another protocol version, one that reports an error in its hello, and one that dies in the middle of a compile (the client fails the
// request cleanly, and the next request starts a new helper).  Also the ID3DXBuffer look-alike.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "HlslHelperClient.h"
#include "HlslProtocol.h"
#include "TestHarness.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace HlslProtocol;

namespace
{
    // ---------------------------------------------------------------------------------------------------- the fake helper
    int fakeHelper(const std::wstring &pipeName, const char *mode)
    {
        HANDLE pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE)
            return 2;
        if (std::strcmp(mode, "exit") == 0)
            return 3;
        Channel channel(pipe, nullptr, false, INFINITE);
        Writer hello;
        hello.u32(std::strcmp(mode, "version") == 0 ? kVersion + 1 : kVersion);
        uint8_t digest[32];
        for (int i = 0; i < 32; ++i)
            digest[i] = static_cast<uint8_t>(0xA0 + i);
        hello.raw(digest, 32);
        hello.string(std::strcmp(mode, "error") == 0 ? "cannot load s207_r.dll" : "");
        if (!channel.write(kHello, hello))
            return 4;
        if (std::strcmp(mode, "version") == 0 || std::strcmp(mode, "error") == 0)
        {
            Sleep(200);
            return 0;
        }
        for (;;)
        {
            Message type;
            std::vector<uint8_t> payload;
            if (!channel.read(type, payload) || type == kQuit)
                return 0;
            if (type != kCompile)
                return 5;
            if (std::strcmp(mode, "die") == 0)
                return 6;                                                        // dies in the middle of the compile
            Reader r(payload.data(), payload.size());
            const uint32_t x87 = r.u32();
            const uint32_t sse = r.u32();
            const uint32_t flags = r.u32();
            std::vector<uint8_t> source;
            r.bytes(source);
            std::string entry, profile;
            bool entryNull = false;
            r.string(entry, &entryNull);
            r.string(profile);
            const uint32_t count = r.u32();
            std::string summary = "x87=" + std::to_string(x87) + " sse=" + std::to_string(sse) + " flags=" + std::to_string(flags) + " entry=" + (entryNull ? "NULL" : entry) +
                                  " profile=" + profile + " macros=";
            for (uint32_t i = 0; i < count; ++i)
            {
                std::string name, definition;
                bool definitionNull = false;
                r.string(name);
                r.string(definition, &definitionNull);
                summary += name + "=" + (definitionNull ? "<NULL>" : definition) + ";";
            }
            // ask the client for two include files; the second is missing
            std::string included;
            for (uint32_t id = 1; id <= 2; ++id)
            {
                Writer ask;
                ask.u32(id);
                ask.u32(id - 1);
                ask.string(id == 1 ? "../../shader/a.inc" : "missing.inc");
                channel.write(kIncludeOpen, ask);
                Message reply;
                std::vector<uint8_t> answer;
                if (!channel.read(reply, answer) || reply != kIncludeData)
                    return 7;
                Reader a(answer.data(), answer.size());
                a.u32();
                const uint32_t hr = a.u32();
                std::vector<uint8_t> content;
                a.bytes(content);
                included += std::to_string(hr) + ":" + std::string(content.begin(), content.end()) + "|";
                if (hr == 0)
                {
                    Writer close;
                    close.u32(id);
                    channel.write(kIncludeClose, close);
                }
            }
            Writer result;
            result.u32(0);                                                     // S_OK
            std::vector<uint8_t> code(source);
            code.push_back('#');
            code.insert(code.end(), included.begin(), included.end());
            result.bytes(code.data(), code.size());
            result.bytes(summary.data(), summary.size());
            if (!channel.write(kResult, result))
                return 8;
        }
    }

    // ---------------------------------------------------------------------------------------------------- the include handler of the client side
    class FakeInclude : public ShaderAssembler::Include
    {
    public:
        std::vector<std::string> log;
        long __stdcall Open(unsigned type, const char *fileName, const void *, const void **data, unsigned *bytes) override
        {
            log.push_back("open " + std::to_string(type) + " " + fileName);
            if (std::strcmp(fileName, "../../shader/a.inc") != 0)
                return static_cast<long>(0x80030002L);
            static const char text[] = "INCLUDED TEXT";
            *data = text;
            *bytes = sizeof(text) - 1;
            return 0;
        }
        long __stdcall Close(const void *data) override
        {
            log.push_back(std::string("close ") + static_cast<const char *>(data));
            return 0;
        }
    };

    std::wstring selfPath()
    {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH * 2 - 1);
        return path;
    }

    // ---------------------------------------------------------------------------------------------------- the tests
    void testWriterReader()
    {
        Writer w;
        w.u32(0x01020304u);
        w.string("hello");
        w.string(nullptr);
        w.string("");
        const uint8_t blob[3] = { 1, 2, 3 };
        w.bytes(blob, 3);
        w.bytes(nullptr, 0);
        const std::vector<uint8_t> &d = w.data();
        CHECK(d[0] == 4 && d[1] == 3 && d[2] == 2 && d[3] == 1);                   // little endian on both architectures
        Reader r(d.data(), d.size());
        CHECK_EQ(r.u32(), 0x01020304u);
        std::string s;
        bool isNull = true;
        CHECK(r.string(s, &isNull) && s == "hello" && !isNull);
        CHECK(r.string(s, &isNull) && s.empty() && isNull);
        CHECK(r.string(s, &isNull) && s.empty() && !isNull);
        std::vector<uint8_t> b;
        CHECK(r.bytes(b) && b.size() == 3 && b[2] == 3);
        CHECK(r.bytes(b) && b.empty());
        CHECK(r.ok() && r.atEnd());
        // truncated input is refused at every cut
        for (size_t cut = 0; cut < d.size(); ++cut)
        {
            Reader t(d.data(), cut);
            t.u32();
            std::string x;
            t.string(x);
            t.string(x);
            t.string(x);
            std::vector<uint8_t> y;
            t.bytes(y);
            t.bytes(y);
            CHECK(!t.ok());
        }
        // a string longer than the rest
        const uint8_t lie[6] = { 0xff, 0x00, 0x00, 0x00, 'a', 'b' };
        Reader l(lie, sizeof(lie));
        std::string x;
        CHECK(!l.string(x));
        CHECK(!l.ok());
    }

    void testFrameOverPipe()
    {
        const std::wstring name = L"\\\\.\\pipe\\swg_w64c_03_frame_" + std::to_wstring(GetCurrentProcessId());
        HANDLE server = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 4096, 4096, 0, nullptr);
        CHECK(server != INVALID_HANDLE_VALUE);
        HANDLE client = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(client != INVALID_HANDLE_VALUE);
        Channel a(server, nullptr, true, 5000);
        Channel b(client, nullptr, false, INFINITE);
        CHECK(a.connect());
        // a payload much larger than the pipe's buffers needs a reader while the writer works: a thread plays the far end
        struct Far
        {
            Channel *channel;
            bool ok = false;
            std::vector<uint8_t> got;
            Message type = kQuit;
        } peer;
        peer.channel = &b;
        HANDLE thread = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
            Far *f = static_cast<Far *>(p);
            f->ok = f->channel->read(f->type, f->got);
            return 0;
        }, &peer, 0, nullptr);
        std::vector<uint8_t> big(3 * 1024 * 1024 + 17);
        for (size_t i = 0; i < big.size(); ++i)
            big[i] = static_cast<uint8_t>(i * 31 + (i >> 8));
        Writer w;
        w.bytes(big.data(), big.size());
        CHECK(a.write(kCompile, w));
        WaitForSingleObject(thread, 20000);
        CloseHandle(thread);
        CHECK(peer.ok && peer.type == kCompile);
        Reader r(peer.got.data(), peer.got.size());
        std::vector<uint8_t> back;
        CHECK(r.bytes(back) && back == big);
        // an empty frame, then the far end closes: the next read fails, and says so
        Writer empty;
        CHECK(b.write(kQuit, empty));
        Message type;
        std::vector<uint8_t> payload;
        CHECK(a.read(type, payload) && type == kQuit && payload.empty());
        CloseHandle(client);
        CHECK(!a.read(type, payload));
        CHECK(!a.failure().empty());
        CloseHandle(server);
    }

    void testClient()
    {
        const std::wstring self = selfPath();
        HlslHelper::Client client;
        client.configure(self, self);
        CHECK(client.usable());
        FakeInclude include;

        // the good one
        SetEnvironmentVariableA("W64C03_FAKE", "echo");
        const ShaderAssembler::Macro macros[] = { { "NAME", "value" }, { "EMPTY", "" }, { "NODEF", nullptr }, { nullptr, nullptr } };
        const char source[] = "float4 main() : POSITION { return 0; }";
        HlslHelper::CompileResult result;
        CHECK(client.compile(source, static_cast<unsigned>(sizeof(source) - 1), macros, &include, "main", "vs_2_0", 0x12, 0x00090001u, 0x00000300u, result));
        CHECK_EQ(result.hr, 0L);
        const std::string code(result.code.begin(), result.code.end());
        CHECK(code == std::string(source) + "#0:INCLUDED TEXT|" + std::to_string(static_cast<unsigned long>(0x80030002ul)) + ":|");
        CHECK(result.errors == "x87=589825 sse=768 flags=18 entry=main profile=vs_2_0 macros=NAME=value;EMPTY=;NODEF=<NULL>;");
        CHECK(include.log.size() == 3);
        if (include.log.size() == 3)
        {
            CHECK(include.log[0] == "open 0 ../../shader/a.inc");
            CHECK(include.log[1] == "close INCLUDED TEXT");               // the compiler closes a buffer when it is done with it, before the next request
            CHECK(include.log[2] == "open 1 missing.inc");
        }
        uint8_t digest[32];
        CHECK(client.helperCompilerDigest(digest) && digest[0] == 0xA0 && digest[31] == 0xBF);
        CHECK_EQ(client.startCount(), 1u);
        // the same helper serves the next request; a NULL entry point and a NULL macro list
        include.log.clear();
        CHECK(client.compile("x", 1, nullptr, &include, nullptr, "vs_1_1", 0, 0, 0, result));
        CHECK(result.errors == "x87=0 sse=0 flags=0 entry=NULL profile=vs_1_1 macros=");
        CHECK_EQ(client.startCount(), 1u);

        // dies in the middle of a compile: that request fails with E_FAIL and a reason, the next one starts a new helper
        client.shutdown();
        SetEnvironmentVariableA("W64C03_FAKE", "die");
        include.log.clear();
        CHECK(!client.compile(source, 3, macros, &include, "main", "vs_2_0", 0, 0, 0, result));
        CHECK_EQ(result.hr, static_cast<long>(0x80004005L));
        CHECK(!result.failure.empty());
        std::printf("  a helper that dies: \"%s\"\n", result.failure.c_str());
        SetEnvironmentVariableA("W64C03_FAKE", "echo");
        CHECK(client.compile(source, 3, macros, &include, "main", "vs_2_0", 0, 0, 0, result));
        CHECK_EQ(client.startCount(), 3u);

        // exits at once / wrong version / reports an error: nothing is compiled, the reason is reported
        const char *bad[] = { "exit", "version", "error" };
        for (size_t i = 0; i < 3; ++i)
        {
            client.shutdown();
            SetEnvironmentVariableA("W64C03_FAKE", bad[i]);
            CHECK(!client.compile(source, 3, macros, &include, "main", "vs_2_0", 0, 0, 0, result));
            CHECK_EQ(result.hr, static_cast<long>(0x80004005L));
            CHECK(!result.failure.empty());
            std::printf("  helper mode '%s': \"%s\"\n", bad[i], result.failure.c_str());
        }
        // an unusable configuration is reported, not started
        HlslHelper::Client missing;
        missing.configure(L"C:\\does\\not\\exist\\hlslHelper.exe", self);
        CHECK(!missing.usable());
        CHECK(!missing.compile(source, 3, macros, &include, "main", "vs_2_0", 0, 0, 0, result));
        CHECK(result.failure.find("not available") != std::string::npos);
        SetEnvironmentVariableA("W64C03_FAKE", nullptr);
    }

    void testBuffer()
    {
        const char text[] = "token stream";
        HlslHelper::Buffer *buffer = new HlslHelper::Buffer(text, sizeof(text));
        CHECK_EQ(buffer->GetBufferSize(), static_cast<DWORD>(sizeof(text)));
        CHECK(std::memcmp(buffer->GetBufferPointer(), text, sizeof(text)) == 0);
        buffer->AddRef();
        CHECK_EQ(buffer->Release(), 1ul);
        IUnknown *again = nullptr;
        CHECK(buffer->QueryInterface(IID_IUnknown, reinterpret_cast<void **>(&again)) == S_OK && again == buffer);
        again->Release();
        CHECK_EQ(buffer->Release(), 0ul);
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc >= 3 && std::strcmp(argv[1], "--pipe") == 0)
    {
        const std::string mode = std::getenv("W64C03_FAKE") ? std::getenv("W64C03_FAKE") : "echo";
        const std::string pipe = argv[2];
        return fakeHelper(std::wstring(pipe.begin(), pipe.end()), mode.c_str());
    }
    testWriterReader();
    testFrameOverPipe();
    testClient();
    testBuffer();
    std::printf("w64c_03_protocol_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
