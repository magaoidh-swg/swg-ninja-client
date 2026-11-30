// see HlslHelperClient.h
// HlslHelperClient.cpp
//
#include "HlslHelperClient.h"

#include <float.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>

#include "../../shared/foundation/X87Precision.h"

namespace HlslHelper
{
    namespace
    {
        const long kEFail = static_cast<long>(0x80004005L);
        const unsigned kTransferTimeoutMs = 120000;
        const unsigned kConnectTimeoutMs = 30000;
        const unsigned kMaximumFailedStarts = 8;

        FloatingPointProvider s_provider = nullptr;

        std::wstring pipeName(unsigned counter)
        {
            wchar_t name[128];
            _snwprintf(name, 127, L"\\\\.\\pipe\\swg_hlsl_helper_%lu_%lu_%u", GetCurrentProcessId(), GetTickCount(), counter);
            name[127] = 0;
            return name;
        }
    }

    void currentControlWords(unsigned &x87, unsigned &sse)
    {
        x87 = X87::crtFromControlWord(X87::controlWord());
        sse = _control87(0, 0);
    }

    Client::Client() {}

    Client::~Client() { shutdown(); }

    void Client::configure(const std::wstring &helperExe, const std::wstring &compilerDll)
    {
        if (helperExe != m_helperExe || compilerDll != m_compilerDll)
            shutdown();
        m_helperExe = helperExe;
        m_compilerDll = compilerDll;
    }

    bool Client::usable() const
    {
        return !m_helperExe.empty() && GetFileAttributesW(m_helperExe.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(m_compilerDll.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    bool Client::helperCompilerDigest(uint8_t out[32]) const
    {
        if (!m_digestKnown)
            return false;
        std::memcpy(out, m_digest, 32);
        return true;
    }

    void Client::shutdown()
    {
        if (m_channel)
        {
            HlslProtocol::Writer quit;
            m_channel->write(HlslProtocol::kQuit, quit);
            m_channel.reset();
        }
        if (m_pipe)
        {
            CloseHandle(m_pipe);
            m_pipe = nullptr;
        }
        if (m_process)
        {
            if (WaitForSingleObject(m_process, 3000) != WAIT_OBJECT_0)
                TerminateProcess(m_process, 1);
            CloseHandle(m_process);
            m_process = nullptr;
        }
        m_digestKnown = false;
    }

    bool Client::start(std::string &why)
    {
        if (m_failedStarts >= kMaximumFailedStarts)
        {
            why = "the HLSL helper could not be started " + std::to_string(m_failedStarts) + " times in a row";
            return false;
        }
        ++m_starts;
        ++m_failedStarts;
        const std::wstring name = pipeName(++m_pipeCounter);
        HANDLE pipe = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                       PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1u << 20, 1u << 20, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE)
        {
            why = "CreateNamedPipe failed " + std::to_string(GetLastError());
            return false;
        }
        std::wstring command = L"\"" + m_helperExe + L"\" --pipe " + name + L" --dll \"" + m_compilerDll + L"\"";
        std::vector<wchar_t> buffer(command.begin(), command.end());
        buffer.push_back(0);
        std::wstring directory = m_helperExe;
        const size_t slash = directory.find_last_of(L"\\/");
        directory = slash == std::wstring::npos ? L"." : directory.substr(0, slash);
        STARTUPINFOW startup = {};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION info = {};
        if (!CreateProcessW(m_helperExe.c_str(), buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, directory.c_str(), &startup, &info))
        {
            why = "CreateProcess of the HLSL helper failed " + std::to_string(GetLastError());
            CloseHandle(pipe);
            return false;
        }
        CloseHandle(info.hThread);
        m_process = info.hProcess;
        m_pipe = pipe;
        m_channel.reset(new HlslProtocol::Channel(pipe, info.hProcess, true, kTransferTimeoutMs));
        HlslProtocol::Channel connecting(pipe, info.hProcess, true, kConnectTimeoutMs);
        if (!connecting.connect())
        {
            why = connecting.failure();
            shutdown();
            return false;
        }
        HlslProtocol::Message type;
        std::vector<uint8_t> payload;
        if (!m_channel->read(type, payload) || type != HlslProtocol::kHello)
        {
            why = "no hello from the HLSL helper: " + m_channel->failure();
            shutdown();
            return false;
        }
        HlslProtocol::Reader r(payload.data(), payload.size());
        const uint32_t version = r.u32();
        uint8_t digest[32] = {};
        r.raw(digest, 32);
        std::string error;
        r.string(error);
        if (!r.ok() || version != HlslProtocol::kVersion)
        {
            why = "the HLSL helper speaks protocol " + std::to_string(version);
            shutdown();
            return false;
        }
        if (!error.empty())
        {
            why = "the HLSL helper can not compile: " + error;
            shutdown();
            return false;
        }
        std::memcpy(m_digest, digest, 32);
        m_digestKnown = true;
        m_failedStarts = 0;
        return true;
    }

    bool Client::compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                         const char *profile, unsigned flags, unsigned x87, unsigned sse, CompileResult &out)
    {
        out = CompileResult();
        out.hr = kEFail;
        if (!usable())
        {
            out.failure = "the HLSL helper (hlslHelper.exe) or the original s207_r.dll is not available";
            return false;
        }
        if (!m_channel)
        {
            std::string why;
            if (!start(why))
            {
                out.failure = why;
                return false;
            }
        }
        HlslProtocol::Writer request;
        request.u32(x87);
        request.u32(sse);
        request.u32(flags);
        request.bytes(source, length);
        request.string(entryPoint);
        request.string(profile);
        unsigned count = 0;
        while (macros && macros[count].name)
            ++count;
        request.u32(count);
        for (unsigned i = 0; i < count; ++i)
        {
            request.string(macros[i].name);
            request.string(macros[i].definition);
        }
        std::map<uint32_t, const void *> opened;               // include id -> the buffer the handler gave
        bool ok = m_channel->write(HlslProtocol::kCompile, request);
        bool done = false;
        while (ok && !done)
        {
            HlslProtocol::Message type;
            std::vector<uint8_t> payload;
            if (!m_channel->read(type, payload))
            {
                ok = false;
                break;
            }
            HlslProtocol::Reader r(payload.data(), payload.size());
            switch (type)
            {
            case HlslProtocol::kIncludeOpen:
            {
                const uint32_t id = r.u32();
                const uint32_t includeType = r.u32();
                std::string name;
                r.string(name);
                if (!r.ok())
                {
                    ok = false;
                    break;
                }
                const void *data = nullptr;
                unsigned bytes = 0;
                long hr = include ? include->Open(includeType, name.c_str(), nullptr, &data, &bytes) : static_cast<long>(0x80030002L);
                HlslProtocol::Writer reply;
                reply.u32(id);
                reply.u32(static_cast<uint32_t>(hr));
                if (hr == 0)
                {
                    opened[id] = data;
                    reply.bytes(data, bytes);
                }
                else
                    reply.bytes(nullptr, 0);
                ok = m_channel->write(HlslProtocol::kIncludeData, reply);
                break;
            }
            case HlslProtocol::kIncludeClose:
            {
                const uint32_t id = r.u32();
                std::map<uint32_t, const void *>::iterator found = opened.find(id);
                if (found != opened.end())
                {
                    if (include)
                        include->Close(found->second);
                    opened.erase(found);
                }
                break;
            }
            case HlslProtocol::kResult:
            {
                out.hr = static_cast<long>(r.u32());
                r.bytes(out.code);
                std::vector<uint8_t> text;
                r.bytes(text);
                out.errors.assign(text.begin(), text.end());
                ok = r.ok();
                done = true;
                break;
            }
            default:
                ok = false;
                break;
            }
        }
        for (std::map<uint32_t, const void *>::iterator it = opened.begin(); it != opened.end(); ++it)
            if (include)
                include->Close(it->second);
        if (!ok)
        {
            out.hr = kEFail;
            out.failure = "the HLSL helper failed: " + (m_channel ? m_channel->failure() : std::string("(no channel)"));
            shutdown();                       // the next compile starts a new helper
            return false;
        }
        return true;
    }

    Client &shared()
    {
        static Client *client = new Client();          // never destroyed: the process ends the helper through the closed pipe
        return *client;
    }

    void setFloatingPointProvider(FloatingPointProvider provider) { s_provider = provider; }

    Buffer::Buffer(const void *data, size_t size) : m_references(1)
    {
        const uint8_t *p = static_cast<const uint8_t *>(data);
        m_data.assign(p, p + size);
    }

    HRESULT STDMETHODCALLTYPE Buffer::QueryInterface(REFIID iid, void **object)
    {
        if (iid == IID_IUnknown)
        {
            *object = static_cast<IUnknown *>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE Buffer::AddRef() { return static_cast<ULONG>(InterlockedIncrement(&m_references)); }

    ULONG STDMETHODCALLTYPE Buffer::Release()
    {
        const LONG n = InterlockedDecrement(&m_references);
        if (n == 0)
            delete this;
        return static_cast<ULONG>(n);
    }

    void *STDMETHODCALLTYPE Buffer::GetBufferPointer() { return m_data.data(); }

    DWORD STDMETHODCALLTYPE Buffer::GetBufferSize() { return static_cast<DWORD>(m_data.size()); }

    HRESULT WINAPI compileThunk(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile, DWORD flags,
                                void **shader, void **errors, void **constantTable)
    {
        if (shader)
            *shader = nullptr;
        if (errors)
            *errors = nullptr;
        if (constantTable)
            *constantTable = nullptr;
        unsigned x87 = 0, sse = 0;
        if (s_provider)
            s_provider(x87, sse);
        else
            currentControlWords(x87, sse);
        CompileResult result;
        const bool ok = shared().compile(source, length, static_cast<const ShaderAssembler::Macro *>(defines), static_cast<ShaderAssembler::Include *>(include), function, profile,
                                         flags, x87, sse, result);
        if (!ok)
        {
            if (errors)
                *errors = new Buffer(result.failure.c_str(), result.failure.size() + 1);
            return static_cast<HRESULT>(result.hr);
        }
        if (errors && !result.errors.empty())
            *errors = new Buffer(result.errors.c_str(), result.errors.size() + 1);
        if (SUCCEEDED(result.hr) && shader)
            *shader = new Buffer(result.code.data(), result.code.size());
        return static_cast<HRESULT>(result.hr);
    }
}
