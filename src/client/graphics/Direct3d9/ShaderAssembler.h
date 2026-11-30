// a Direct3D 9 shader assembler that replaces the D3DXAssembleShader the original plugin linked statically
//         (s207_r.dll).  Its output was compared byte for byte with the original's over every game
//         assembler program and a mutated corpus.
// ShaderAssembler.h
//
// The interface follows D3DXAssembleShader (source text + macro array + include handler + flags -> token stream), so the plugin can use it in
// place of the original's D3DX with the same arguments:
//   * Macro has the layout of D3DXMACRO; the array ends with an entry whose name is NULL.
//   * Include has the layout of ID3DXInclude (two stdcall virtual functions, no IUnknown); Open receives the quoted / bracketed file name.
//   * flags: only 0 is implemented (the client passes 0).  Debug info and the other D3DXSHADER_* bits are reported as E_NOTIMPL.
// The output is the token stream D3DX produces: version token, instructions, end token 0x0000FFFF (no comment / creator tokens with flags 0).
// Targets: vs_1_0 (as vs_1_1), vs_1_1, vs_2_0, vs_2_x, vs_2_sw.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ShaderAssembler
{
    struct Macro
    {
        const char *name;
        const char *definition;
    };

    // ID3DXInclude layout: vtable {Open, Close}, __stdcall.  type: 0 = "quoted" (D3DXINC_LOCAL), 1 = <bracketed> (D3DXINC_SYSTEM).
    class Include
    {
    public:
        virtual long __stdcall Open(unsigned type, const char *fileName, const void *parentData, const void **data, unsigned *bytes) = 0;
        virtual long __stdcall Close(const void *data) = 0;

    protected:
        ~Include() {}
    };

    // HRESULTs the assembler returns.  kInvalidData and kFail are the values the original returns for the same programs (compared); kInvalidCall and
    // kNotImplemented are this assembler's own (a NULL source; pixel shaders, vs_3_0 and flags != 0, which the client never asks for).
    const long kOk = 0;
    const long kInvalidData = static_cast<long>(0x88760b59L);        // D3DXERR_INVALIDDATA: rejected while assembling (syntax, registers, rules)
    const long kFail = static_cast<long>(0x80004005L);               // E_FAIL: rejected by the end-of-program checks (oPos, slot count, subroutines)
    const long kInvalidCall = static_cast<long>(0x8876086cL);        // D3DERR_INVALIDCALL: NULL source
    const long kNotImplemented = static_cast<long>(0x80004001L);     // E_NOTIMPL: a target / flag this assembler does not implement

    // Assembles source[0 .. length) (length 0: up to the terminating NUL is NOT assumed; the text is exactly `length` bytes).
    // On success tokens holds the shader token stream; on failure it is empty.  errors (optional) receives the diagnostics, one per line,
    // "<file>(<line>): error Xnnnn: <text>" -- the wording is this assembler's, not D3DX's (the client never reads it).
    long assemble(const char *source, unsigned length, const Macro *defines, Include *include, unsigned flags, std::vector<uint32_t> &tokens,
                  std::string *errors);
}
