// HlslInProcess.h -- a 64-bit HLSL compiler called in the client's own process, in place of the helper process.
//
// The original compiles its "//hlsl" vertex programs with the D3DXCompileShader statically linked into s207_r.dll, which is 32-bit code; the x64 client
// reaches it through hlslHelper.exe (HlslHelperClient.h).  This is the other way: a 64-bit compiler dll of the system, loaded into the process.  Two kinds
// are understood, told apart by their exports:
//   D3DX9          d3dx9_NN.dll (DirectX end-user runtime, NN = 24 .. 43):  D3DXCompileShader, the original's own interface
//   D3DCompiler    D3DCompiler_NN.dll (D3DCompiler_47.dll is part of Windows):  D3DCompile
// Neither is the original's compiler: the bytecode of a program differs from the helper's, so the plugin keys its shader cache on the file of the dll that
// compiled.  ID3DXBuffer / ID3DBlob, ID3DXInclude / ID3DInclude and D3DXMACRO / D3D_SHADER_MACRO have the same layouts, so the plugin's call site, its
// include handler and its buffers are used unchanged.
#pragma once

#include "ShaderAssembler.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace HlslInProcess
{
    // What a D3DCompiler dll is given is not the game's text (HlslInProcess.cpp, "the game's programs for D3DCompile").  A change of that rewriting gets a new
    // number here: it is part of the shader cache's compiler identity, so entries made by an older rewriting are not used.
    const unsigned kSourceAdaptationRevision = 1;

    enum Kind
    {
        kNone,
        kD3dx9,              // D3DXCompileShader
        kD3dCompiler         // D3DCompile
    };

    class Compiler
    {
    public:
        // `dll`: a full path, or a bare file name, which is looked for in the system directory only.  false + why: not found, not a 64-bit dll, or neither
        // D3DXCompileShader nor D3DCompile among its exports.  The dll stays loaded until the process ends (as the plugin keeps its provider).
        bool load(const std::wstring &dll, std::string &why);
        bool loaded() const { return m_kind != kNone; }
        Kind kind() const { return m_kind; }
        // the file the module was loaded from (the shader cache's compiler identity is the SHA-256 of this file)
        const std::wstring &file() const { return m_file; }

        // D3DXCompileShader(source, length, macros, include, entry, profile, flags, &code, &errors, NULL); `flags` are D3DXSHADER_* (they have the values of
        // the D3DCOMPILE_* flags).  The buffers are the dll's own (IUnknown + GetBufferPointer + GetBufferSize).  The floating point control state of the
        // thread is the same after the call as before it.
        HRESULT compileRaw(const char *source, UINT length, const void *macros, void *include, const char *entryPoint, const char *profile, DWORD flags,
                           void **shader, void **errors) const;

        // the same, into containers (the tools and the tests)
        long compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                     const char *profile, unsigned flags, std::vector<uint8_t> &code, std::string &errors) const;

    private:
        Kind m_kind = kNone;
        void *m_entry = nullptr;
        std::wstring m_file;
    };

    // ---- the plugin's view --------------------------------------------------------------------------------------------------------------------------------
    // the process wide compiler compileThunk calls
    Compiler &shared();

    // The first dll of `candidates` (separated by ';') that loads becomes shared().  NULL or empty: defaultCandidates().  false + why when none loads.
    bool configure(const wchar_t *candidates, std::string &why);
    // "D3DCompiler_47.dll": present on every Windows the x64 client runs on
    const wchar_t *defaultCandidates();

    // D3DXCompileShader's shape, as HlslHelper::compileThunk: (source, length, D3DXMACRO *, ID3DXInclude *, function, profile, flags, ID3DXBuffer **shader,
    // ID3DXBuffer **errors, constant table (unused, set to NULL))
    HRESULT WINAPI compileThunk(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile, DWORD flags,
                                void **shader, void **errors, void **constantTable);
}
