// x86 only: the original s207_r.dll's D3DXCompileShader, called in this process.
// HlslCompilerHost.h
//
#pragma once

#if !defined(_M_IX86)
#error HlslCompilerHost loads a 32-bit dll: x86 only
#endif

#include "ShaderAssembler.h"

#include <cstdint>
#include <string>
#include <vector>

namespace HlslCompilerHost
{
    class Host
    {
    public:
        // false + why: the dll can not be loaded, or is not the expected s207_r.dll (no D3DXCompileShader thunk at RVA 0x4f9db)
        bool load(const std::wstring &dll, std::string &why);
        bool loaded() const { return m_compile != nullptr; }
        const uint8_t *fileDigest() const { return m_digest; }

        // D3DXCompileShader(source, length, macros, include, entry, profile, flags, &code, &errors, NULL) with the thread's floating point control words set to
        // the caller's (C runtime encoding) for the call and restored after it; _clearfp after the call.  macros ends with a NULL name.
        long compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                     const char *profile, unsigned flags, unsigned x87, unsigned sse, std::vector<uint8_t> &code, std::string &errors);

    private:
        typedef long(__stdcall *CompileFn)(const char *, unsigned, const void *, void *, const char *, const char *, unsigned long, void **, void **, void **);
        CompileFn m_compile = nullptr;
        uint8_t m_digest[32] = {};
    };

    // the thread's floating point words in the C runtime's encoding
    void currentWords(unsigned &x87, unsigned &sse);
}
