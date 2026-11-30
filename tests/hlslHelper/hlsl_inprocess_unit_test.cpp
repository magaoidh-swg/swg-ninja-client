// hlsl_inprocess_unit_test.cpp -- HlslInProcess (the 64-bit HLSL compiler dll in the client's process, [ClientImprovements] hlslInProcess) without a client
// install and without a device.
//
// The compiler is the system's D3DCompiler_47.dll (part of Windows); the program below is written for this
// test and has the three things of the game's programs that this compiler rejects as they stand (HlslInProcess.cpp: a member's input register, the name
// `point`, "#pragma def").  Checked:
//   * a dll that does not exist, and a dll without a compiler (kernel32.dll), are refused with a reason; a bare name is not looked for in the working directory
//   * the program compiles (S_OK, a vs_2_0 token stream that ends with the end token), through compile() and through compileThunk (the plugin's call)
//   * the include handler is asked for the file the program names, gets its own buffer back at Close, and is closed as often as opened
//   * the caller's macros reach the compiler (the program does not compile without them)
//   * a broken program fails with the compiler's message, which names the include file's own line
//   * the floating point control word of the thread is the same after a compile
//   * configure(): the first dll of a list that loads is used; a list of unusable dlls fails with every reason
#include "HlslInProcess.h"

#include <unknwn.h>

#include <float.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int s_failures = 0;

    void check(bool condition, const char *what)
    {
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    const char kInclude[] =
        "struct PointLight { float3 position_w; float4 diffuseColor; };\n"
        "struct LightData { float4 ambient; PointLight point[2]; };\n"
        "float4x4 objectWorldCameraProjectionMatrix : register(c0);\n"
        "LightData lightData : register(c16);\n"
        "#pragma def(vs, c95, 0.0, 0.5f, 1.0f, 1.4426950408889634f)\n"
        "float4 lightColor() { return lightData.ambient + lightData.point[1].diffuseColor * 0.5; }\n";

    const char kBrokenInclude[] =
        "float4 lightColor() { return undefinedName; }\n";

    const char kProgram[] =
        "#include \"vertex_program/include/test.inc\"\n"
        "struct Input\n"
        "{\n"
        "\tfloat4  position  : POSITION0  : register(v0);\n"
        "\tfloat4  diffuse   : COLOR0     : register (v5);\n"
        "\tDECLARE_textureCoordinateSets\n"
        "};\n"
        "struct Output { float4 position : POSITION0; float4 diffuse : COLOR0; float2 tcs : TEXCOORD0; };\n"
        "Output main(Input vertex)\n"
        "{\n"
        "\tOutput output;\n"
        "\toutput.position = mul(vertex.position, objectWorldCameraProjectionMatrix);\n"
        "\toutput.diffuse = vertex.diffuse * lightColor();\n"
        "\toutput.tcs = vertex.textureCoordinateSetMAIN;\n"
        "\treturn output;\n"
        "}\n";

    class TestInclude : public ShaderAssembler::Include
    {
    public:
        explicit TestInclude(const char *text) : m_text(text) {}
        int opens = 0, closes = 0, wrongClose = 0;
        std::string asked;
        long __stdcall Open(unsigned, const char *fileName, const void *, const void **data, unsigned *bytes) override
        {
            ++opens;
            asked = fileName;
            *data = m_text;
            *bytes = static_cast<unsigned>(std::strlen(m_text));
            return 0;
        }
        long __stdcall Close(const void *data) override
        {
            ++closes;
            if (data != m_text)
                ++wrongClose;
            return 0;
        }

    private:
        const char *m_text;
    };

    struct Blob : IUnknown
    {
        virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
        virtual SIZE_T STDMETHODCALLTYPE GetBufferSize() = 0;
    };

    bool plausibleVs20(const uint8_t *bytes, size_t size)
    {
        if (size < 8 || size % 4 != 0)
            return false;
        uint32_t first = 0, last = 0;
        std::memcpy(&first, bytes, 4);
        std::memcpy(&last, bytes + size - 4, 4);
        return first == 0xfffe0200u && last == 0x0000ffffu;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const ShaderAssembler::Macro macros[] = {
        { "textureCoordinateSetMAIN", "textureCoordinateSet0" },
        { "DECLARE_textureCoordinateSets", "float2 textureCoordinateSet0 : TEXCOORD0 : register(v7);" },
        { nullptr, nullptr },
    };
    const ShaderAssembler::Macro noMacros[] = { { nullptr, nullptr } };

    // ---- loading ---------------------------------------------------------------------------------------------------------------------------------------
    {
        HlslInProcess::Compiler compiler;
        std::string why;
        check(!compiler.load(L"swg_no_such_compiler_dll.dll", why) && !why.empty() && !compiler.loaded(), "a dll that does not exist is refused with a reason");
        why.clear();
        check(!compiler.load(L"kernel32.dll", why) && why.find("D3DCompile") != std::string::npos, "a dll without a compiler is refused");
        why.clear();
        check(!compiler.load(L"", why) && !why.empty(), "an empty name is refused");
    }
    HlslInProcess::Compiler compiler;
    std::string why;
    if (!compiler.load(L"D3DCompiler_47.dll", why))
    {
        std::printf("SKIP: D3DCompiler_47.dll does not load (%s)\n", why.c_str());
        return 77;
    }
    check(compiler.kind() == HlslInProcess::kD3dCompiler, "D3DCompiler_47.dll is a D3DCompile dll");
    check(compiler.file().find(L'\\') != std::wstring::npos, "the loaded file is known by its full path");

    // ---- a program with the three legacy constructs ----------------------------------------------------------------------------------------------------
    unsigned before = 0, after = 0;
    _controlfp_s(&before, 0, 0);
    {
        TestInclude include(kInclude);
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(kProgram, static_cast<unsigned>(sizeof(kProgram) - 1), macros, &include, "main", "vs_2_0", 0, code, errors);
        if (hr < 0)
            std::printf("the compiler says: %s\n", errors.c_str());
        check(hr >= 0, "the program with a member's input register, `point` and #pragma def compiles");
        check(plausibleVs20(code.data(), code.size()), "the result is a vs_2_0 token stream");
        check(include.opens == 1 && include.closes == 1 && include.wrongClose == 0, "the include file is opened once and closed once with the handler's own buffer");
        check(include.asked == "vertex_program/include/test.inc", "the handler is asked for the name the program gives");
    }
    _controlfp_s(&after, 0, 0);
    check(before == after, "the floating point control word is unchanged by a compile");
    {
        TestInclude include(kInclude);
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(kProgram, static_cast<unsigned>(sizeof(kProgram) - 1), noMacros, &include, "main", "vs_2_0", 0, code, errors);
        check(hr < 0 && code.empty() && !errors.empty(), "without the caller's macros the program does not compile");
    }
    {
        TestInclude include(kBrokenInclude);
        std::vector<uint8_t> code;
        std::string errors;
        const long hr = compiler.compile(kProgram, static_cast<unsigned>(sizeof(kProgram) - 1), macros, &include, "main", "vs_2_0", 0, code, errors);
        check(hr < 0 && code.empty(), "a broken include file fails the compile");
        check(errors.find("undefinedName") != std::string::npos && errors.find("test.inc(1,") != std::string::npos, "the message names the include file and its line");
        check(include.opens == include.closes, "a failed compile closes what it opened");
    }

    // ---- the plugin's call --------------------------------------------------------------------------------------------------------------------------------
    {
        std::string reason;
        check(!HlslInProcess::configure(L"swg_no_such_a.dll;kernel32.dll", reason) && reason.find("swg_no_such_a.dll") != std::string::npos &&
                  reason.find("kernel32.dll") != std::string::npos,
              "configure with unusable dlls fails and names each");
        reason.clear();
        check(HlslInProcess::configure(L"swg_no_such_a.dll;D3DCompiler_47.dll", reason) && HlslInProcess::shared().kind() == HlslInProcess::kD3dCompiler,
              "configure takes the first dll of the list that loads");
        check(HlslInProcess::configure(nullptr, reason) && HlslInProcess::shared().loaded(), "configure without a list loads the default");
        TestInclude include(kInclude);
        Blob *shader = nullptr, *errors = nullptr;
        void *table = &include;
        const HRESULT hr = HlslInProcess::compileThunk(kProgram, static_cast<UINT>(sizeof(kProgram) - 1), macros, &include, "main", "vs_2_0", 0,
                                                       reinterpret_cast<void **>(&shader), reinterpret_cast<void **>(&errors), &table);
        check(SUCCEEDED(hr) && shader != nullptr && table == nullptr, "compileThunk compiles and clears the constant table pointer");
        if (shader)
        {
            check(plausibleVs20(static_cast<const uint8_t *>(shader->GetBufferPointer()), shader->GetBufferSize()), "compileThunk's buffer holds a vs_2_0 token stream");
            shader->Release();
        }
        if (errors)
            errors->Release();
    }

    std::printf("%s (%d failures)\n", s_failures == 0 ? "PASS" : "FAIL", s_failures);
    return s_failures == 0 ? 0 : 1;
}
