// see HlslCompilerHost.h
// HlslCompilerHost.cpp
//
#include "HlslCompilerHost.h"

#include "ShaderCache.h"

#include <float.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>

namespace HlslCompilerHost
{
    namespace
    {
        const size_t kCompileShaderRva = 0x4f9db;
        const unsigned char kThunkPrologue[5] = { 0x8b, 0xff, 0x55, 0x8b, 0xec };      // mov edi, edi / push ebp / mov ebp, esp
        const unsigned kControlMask = _MCW_PC | _MCW_RC | _MCW_EM | _MCW_IC;

        struct Blob : IUnknown
        {
            virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
            virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
        };
    }

    void currentWords(unsigned &x87, unsigned &sse) { __control87_2(0, 0, &x87, &sse); }

    bool Host::load(const std::wstring &dll, std::string &why)
    {
        // the dll's C runtime start-up resets the x87 control word: keep the thread's
        unsigned control = 0;
        _controlfp_s(&control, 0, 0);
        HMODULE module = LoadLibraryW(dll.c_str());
        const DWORD error = GetLastError();
        unsigned ignored = 0;
        _controlfp_s(&ignored, control, _MCW_PC | _MCW_RC | _MCW_EM);
        if (!module)
        {
            why = "LoadLibrary failed " + std::to_string(error);
            return false;
        }
        const unsigned char *base = reinterpret_cast<const unsigned char *>(module);
        if (memcmp(base + kCompileShaderRva, kThunkPrologue, sizeof(kThunkPrologue)) != 0)
        {
            why = "not the expected s207_r.dll (no D3DXCompileShader thunk at RVA 0x4f9db)";
            FreeLibrary(module);
            return false;
        }
        ShaderCache::Digest digest;
        if (!ShaderCache::fileDigest(dll, digest))
        {
            why = "the dll file can not be read";
            FreeLibrary(module);
            return false;
        }
        memcpy(m_digest, digest.bytes, 32);
        m_compile = reinterpret_cast<CompileFn>(const_cast<unsigned char *>(base) + kCompileShaderRva);
        return true;
    }

    long Host::compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                       const char *profile, unsigned flags, unsigned x87, unsigned sse, std::vector<uint8_t> &code, std::string &errors)
    {
        code.clear();
        errors.clear();
        unsigned savedX87 = 0, savedSse = 0, ignored = 0, ignoredSse = 0;
        __control87_2(0, 0, &savedX87, &savedSse);
        __control87_2(x87, kControlMask, &ignored, &ignoredSse);
        (void)sse;                    // __control87_2 applies one value to both units; the caller's SSE rounding is the x87 rounding in the game (checked by the tests)
        Blob *shader = nullptr;
        Blob *messages = nullptr;
        const long hr = m_compile(source, length, macros, include, entryPoint, profile, flags, reinterpret_cast<void **>(&shader), reinterpret_cast<void **>(&messages), nullptr);
        _clearfp();                   // right after D3DXCompileShader the original clears the x87 exception flags
        __control87_2(savedX87, kControlMask, &ignored, &ignoredSse);
        if (messages)
        {
            const char *text = static_cast<const char *>(messages->GetBufferPointer());
            errors.assign(text ? text : "");
            messages->Release();
        }
        if (shader)
        {
            if (hr >= 0)
            {
                const uint8_t *p = static_cast<const uint8_t *>(shader->GetBufferPointer());
                code.assign(p, p + shader->GetBufferSize());
            }
            shader->Release();
        }
        return hr;
    }
}
