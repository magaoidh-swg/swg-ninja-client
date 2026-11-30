// the client side of the HLSL compiler helper (x86 and x64 builds).
// HlslHelperClient.h
//
#pragma once

#include "HlslProtocol.h"
#include "ShaderAssembler.h"

#include <unknwn.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace HlslHelper
{
    struct CompileResult
    {
        long hr = 0;
        std::vector<uint8_t> code;           // the token stream (bytes), empty on failure
        std::string errors;                  // the compiler's diagnostics
        std::string failure;                 // not empty: the helper could not be used at all (hr is then E_FAIL)
    };

    class Client
    {
    public:
        Client();
        ~Client();
        Client(const Client &) = delete;
        Client &operator=(const Client &) = delete;

        // the helper executable and the original dll it loads; nothing is started until the first compile
        void configure(const std::wstring &helperExe, const std::wstring &compilerDll);
        bool configured() const { return !m_helperExe.empty(); }
        // both files exist
        bool usable() const;
        const std::wstring &helperExe() const { return m_helperExe; }
        const std::wstring &compilerDll() const { return m_compilerDll; }

        // Compiles like D3DXCompileShader(source, length, macros, include, entry, profile, flags, &code, &errors, NULL).  `x87` / `sse` are the C runtime's
        // encodings of the caller's floating point control words (the compiler folds constants on the x87): the helper computes with them.  `macros` ends
        // with an entry whose name is NULL (may be NULL).  The include handler is called from this thread, while this call runs.
        bool compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                     const char *profile, unsigned flags, unsigned x87, unsigned sse, CompileResult &out);

        // the SHA-256 of the dll file the running helper loaded (false before the helper ran)
        bool helperCompilerDigest(uint8_t out[32]) const;
        void shutdown();
        unsigned startCount() const { return m_starts; }

    private:
        bool start(std::string &why);
        std::wstring m_helperExe;
        std::wstring m_compilerDll;
        void *m_process = nullptr;           // HANDLE
        void *m_pipe = nullptr;              // HANDLE
        std::unique_ptr<HlslProtocol::Channel> m_channel;
        uint8_t m_digest[32] = {};
        bool m_digestKnown = false;
        unsigned m_starts = 0;
        unsigned m_failedStarts = 0;         // in a row: a helper that can not be started is not started again for ever
        unsigned m_pipeCounter = 0;
    };

    // ---- the plugin's view: the ShaderCompiler::compile signature of Direct3d9Internal.h ---------------------------------------------------------------
    typedef void (*FloatingPointProvider)(unsigned &x87, unsigned &sse);

    // the process wide client
    Client &shared();
    void setFloatingPointProvider(FloatingPointProvider provider);

    // D3DXCompileShader's shape: (source, length, D3DXMACRO *, ID3DXInclude *, function, profile, flags, ID3DXBuffer **shader, ID3DXBuffer **errors, constant table (unused))
    HRESULT WINAPI compileThunk(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile, DWORD flags,
                                void **shader, void **errors, void **constantTable);

    // an ID3DXBuffer look-alike (IUnknown + GetBufferPointer + GetBufferSize), as the plugin's IBlob
    class Buffer : public IUnknown
    {
    public:
        explicit Buffer(const void *data, size_t size);
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override;
        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;
        virtual void *STDMETHODCALLTYPE GetBufferPointer();
        virtual DWORD STDMETHODCALLTYPE GetBufferSize();

    private:
        ~Buffer() {}
        LONG m_references;
        std::vector<uint8_t> m_data;
    };

    // the encodings the protocol carries: the C runtime's x87 word (PC / RC / IC and the exception masks) and SSE word of a hardware x87 control word
    // (x86: __control87_2; x64: X87::crtFromControlWord of the software word)
    void currentControlWords(unsigned &x87, unsigned &sse);
}
