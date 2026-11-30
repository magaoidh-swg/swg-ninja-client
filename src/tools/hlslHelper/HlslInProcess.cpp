// HlslInProcess.cpp -- see HlslInProcess.h.  The entry points are the documented ones of the DirectX SDK (D3DXCompileShader, d3dx9shader.h;
// D3DCompile, d3dcompiler.h).
#include "HlslInProcess.h"

#include <unknwn.h>

#include <float.h>
#include <string.h>

namespace HlslInProcess
{
    namespace
    {
        typedef HRESULT(WINAPI *D3dxCompileShaderFn)(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile,
                                                     DWORD flags, void **shader, void **errors, void **constantTable);
        typedef HRESULT(WINAPI *D3dCompileFn)(const void *source, SIZE_T length, const char *sourceName, const void *defines, void *include, const char *entryPoint,
                                              const char *target, UINT flags1, UINT flags2, void **code, void **errors);

        struct Blob : IUnknown
        {
            virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
            virtual SIZE_T STDMETHODCALLTYPE GetBufferSize() = 0;      // ID3DBlob returns SIZE_T, ID3DXBuffer DWORD: the same register on x64
        };

        // the thread's floating point control state (x64: MXCSR and the C runtime's view of the x87 word), put back when the scope ends
        class KeepFloatingPointControl
        {
        public:
            KeepFloatingPointControl() { _controlfp_s(&m_saved, 0, 0); }
            ~KeepFloatingPointControl()
            {
                unsigned ignored = 0;
                _controlfp_s(&ignored, m_saved, _MCW_RC | _MCW_EM | _MCW_DN);
            }

        private:
            unsigned m_saved = 0;
        };

        bool hasDirectory(const std::wstring &name) { return name.find_first_of(L"\\/:") != std::wstring::npos; }

        // ---- the game's programs for D3DCompile ------------------------------------------------------------------------------------------------------------
        // The programs were written for the D3DX9 compiler of 2004.  The compiler of D3DCompiler_NN.dll (the Direct3D 10 one) rejects two things in them:
        //   * `point` as a name ("PointLight point[NumberOfPointLights];", vertex_shader_constants.inc): a keyword since geometry shaders.  A macro renames it.
        //   * an input register on a member of the vertex structure ("float4 position : POSITION0 : register(v0);", error X3202).  The annotation is
        //     removed from the program, from its include files and from the macro definitions.  Direct3D 9 connects a vertex stream to a program through
        //     the declared usage (dcl_position v0 ...), not through the register number, so the number the compiler picks instead has no effect.
        //   * "#pragma def(vs, c95, 0.0, 0.5f, 1.0f, 1.4426950408889634f)" (vertex_shader_constants.inc): the D3DX9 compiler takes these four values from
        //     register c95 and defines c95 in no program (the values reach the device with the program's other constants).  This compiler stops at it
        //     in the programs that need few literals (error X4016, "overlapping register semantics not yet implemented").  The line is removed; the
        //     compiler then defines every literal a program needs in the program itself (def cN), which has the same values.
        const char *const kPointName = "point";
        const char *const kPointRenamed = "swg_point";

        bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

        // the length of ": register ( vN )" at text[at], 0 when there is none
        size_t inputRegisterAnnotation(const char *text, size_t length, size_t at)
        {
            size_t i = at;
            if (i >= length || text[i] != ':')
                return 0;
            ++i;
            while (i < length && isSpace(text[i])) ++i;
            if (length - i < 8 || memcmp(text + i, "register", 8) != 0)
                return 0;
            i += 8;
            while (i < length && isSpace(text[i])) ++i;
            if (i >= length || text[i] != '(')
                return 0;
            ++i;
            while (i < length && isSpace(text[i])) ++i;
            if (i >= length || text[i] != 'v')
                return 0;
            ++i;
            const size_t digits = i;
            while (i < length && text[i] >= '0' && text[i] <= '9') ++i;
            if (i == digits)
                return 0;
            while (i < length && isSpace(text[i])) ++i;
            if (i >= length || text[i] != ')')
                return 0;
            return i + 1 - at;
        }

        // the length of "#pragma def ( ... )" at text[at] (the '#' first on its line is not checked: the game's files have it nowhere else), 0 when none
        size_t pragmaDef(const char *text, size_t length, size_t at)
        {
            size_t i = at;
            if (length - i < 7 || memcmp(text + i, "#pragma", 7) != 0)
                return 0;
            i += 7;
            while (i < length && (text[i] == ' ' || text[i] == '\t')) ++i;
            if (length - i < 3 || memcmp(text + i, "def", 3) != 0)
                return 0;
            i += 3;
            while (i < length && (text[i] == ' ' || text[i] == '\t')) ++i;
            if (i >= length || text[i] != '(')
                return 0;
            while (i < length && text[i] != '\r' && text[i] != '\n') ++i;
            return i - at;
        }

        // What is removed becomes spaces of the same length, so the line and column numbers of the compiler's messages stay those of the files.
        std::string adaptedForD3dCompile(const char *text, size_t length)
        {
            std::string out(text, length);
            for (size_t i = 0; i < length; ++i)
            {
                size_t n = inputRegisterAnnotation(text, length, i);
                if (n == 0 && text[i] == '#')
                    n = pragmaDef(text, length, i);
                if (n != 0)
                {
                    out.replace(i, n, n, ' ');
                    i += n - 1;
                }
            }
            return out;
        }

        // the caller's include handler, with the texts rewritten
        class RewritingInclude : public ShaderAssembler::Include
        {
        public:
            explicit RewritingInclude(ShaderAssembler::Include *inner) : m_inner(inner) {}
            ~RewritingInclude()
            {
                for (size_t i = 0; i < m_open.size(); ++i)
                    delete m_open[i];
            }
            long __stdcall Open(unsigned type, const char *fileName, const void *parentData, const void **data, unsigned *bytes) override
            {
                const void *innerData = nullptr;
                unsigned innerBytes = 0;
                const long hr = m_inner->Open(type, fileName, original(parentData), &innerData, &innerBytes);
                if (hr < 0)
                    return hr;
                File *file = new File;
                file->original = innerData;
                file->text = adaptedForD3dCompile(static_cast<const char *>(innerData), innerBytes);
                m_open.push_back(file);
                *data = file->text.c_str();
                *bytes = static_cast<unsigned>(file->text.size());
                return hr;
            }
            long __stdcall Close(const void *data) override
            {
                for (size_t i = 0; i < m_open.size(); ++i)
                    if (m_open[i]->text.c_str() == data)
                    {
                        const void *const inner = m_open[i]->original;
                        delete m_open[i];
                        m_open.erase(m_open.begin() + static_cast<ptrdiff_t>(i));
                        return m_inner->Close(inner);
                    }
                return m_inner->Close(data);
            }

        private:
            struct File
            {
                const void *original;
                std::string text;
            };
            // the caller's buffer of a file this handler handed out (the parent of a nested include)
            const void *original(const void *data) const
            {
                for (size_t i = 0; i < m_open.size(); ++i)
                    if (m_open[i]->text.c_str() == data)
                        return m_open[i]->original;
                return data;
            }
            ShaderAssembler::Include *m_inner;
            std::vector<File *> m_open;
        };
    }

    bool Compiler::load(const std::wstring &dll, std::string &why)
    {
        m_kind = kNone;
        m_entry = nullptr;
        m_file.clear();
        if (dll.empty())
        {
            why = "no file name";
            return false;
        }
        HMODULE module = nullptr;
        DWORD error = 0;
        {
            const KeepFloatingPointControl keep;                   // a dll's C runtime start-up may set the control words of the loading thread
            // a bare name is a system file: never the working directory or the search path (a planted dll would run in the client)
            module = hasDirectory(dll) ? LoadLibraryExW(dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) : LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            error = GetLastError();
        }
        if (!module)
        {
            why = "LoadLibrary failed " + std::to_string(error);
            return false;
        }
        if (void *entry = reinterpret_cast<void *>(GetProcAddress(module, "D3DXCompileShader")))
        {
            m_kind = kD3dx9;
            m_entry = entry;
        }
        else if (void *entry2 = reinterpret_cast<void *>(GetProcAddress(module, "D3DCompile")))
        {
            m_kind = kD3dCompiler;
            m_entry = entry2;
        }
        else
        {
            why = "neither D3DXCompileShader nor D3DCompile among the exports";
            FreeLibrary(module);
            return false;
        }
        wchar_t path[MAX_PATH * 2] = {};
        const DWORD n = GetModuleFileNameW(module, path, MAX_PATH * 2 - 1);
        m_file.assign(path, n < MAX_PATH * 2 - 1 ? n : 0);
        if (m_file.empty())
            m_file = dll;
        return true;
    }

    HRESULT Compiler::compileRaw(const char *source, UINT length, const void *macros, void *include, const char *entryPoint, const char *profile, DWORD flags,
                                 void **shader, void **errors) const
    {
        if (shader)
            *shader = nullptr;
        if (errors)
            *errors = nullptr;
        const KeepFloatingPointControl keep;
        switch (m_kind)
        {
        case kD3dx9:
            return reinterpret_cast<D3dxCompileShaderFn>(m_entry)(source, length, macros, include, entryPoint, profile, flags, shader, errors, nullptr);
        case kD3dCompiler:
        {
            // the program as this compiler accepts it (see adaptedForD3dCompile above)
            const std::string text = adaptedForD3dCompile(source, length);
            std::vector<std::string> definitions;
            std::vector<ShaderAssembler::Macro> all;
            const ShaderAssembler::Macro *const given = static_cast<const ShaderAssembler::Macro *>(macros);
            size_t count = 0;
            while (given && given[count].name)
                ++count;
            definitions.reserve(count);
            for (size_t i = 0; i < count; ++i)
            {
                if (given[i].definition)
                {
                    definitions.push_back(adaptedForD3dCompile(given[i].definition, strlen(given[i].definition)));
                    all.push_back(ShaderAssembler::Macro{ given[i].name, definitions.back().c_str() });
                }
                else
                    all.push_back(given[i]);
            }
            all.push_back(ShaderAssembler::Macro{ kPointName, kPointRenamed });
            all.push_back(ShaderAssembler::Macro{ nullptr, nullptr });
            RewritingInclude rewriting(static_cast<ShaderAssembler::Include *>(include));
            return reinterpret_cast<D3dCompileFn>(m_entry)(text.data(), text.size(), nullptr, all.data(), include ? &rewriting : nullptr, entryPoint, profile, flags, 0, shader,
                                                           errors);
        }
        default:
            return E_FAIL;
        }
    }

    long Compiler::compile(const char *source, unsigned length, const ShaderAssembler::Macro *macros, ShaderAssembler::Include *include, const char *entryPoint,
                           const char *profile, unsigned flags, std::vector<uint8_t> &code, std::string &errors) const
    {
        code.clear();
        errors.clear();
        Blob *shader = nullptr;
        Blob *messages = nullptr;
        const HRESULT hr = compileRaw(source, length, macros, include, entryPoint, profile, flags, reinterpret_cast<void **>(&shader), reinterpret_cast<void **>(&messages));
        if (messages)
        {
            const char *text = static_cast<const char *>(messages->GetBufferPointer());
            errors.assign(text ? text : "");
            messages->Release();
        }
        if (shader)
        {
            if (SUCCEEDED(hr))
            {
                const uint8_t *p = static_cast<const uint8_t *>(shader->GetBufferPointer());
                // ID3DXBuffer::GetBufferSize returns a DWORD: only the low half of the register is defined
                const size_t size = m_kind == kD3dx9 ? static_cast<size_t>(static_cast<uint32_t>(shader->GetBufferSize())) : static_cast<size_t>(shader->GetBufferSize());
                code.assign(p, p + size);
            }
            shader->Release();
        }
        return hr;
    }

    Compiler &shared()
    {
        static Compiler compiler;
        return compiler;
    }

    const wchar_t *defaultCandidates() { return L"D3DCompiler_47.dll"; }

    bool configure(const wchar_t *candidates, std::string &why)
    {
        const std::wstring list = candidates && *candidates ? candidates : defaultCandidates();
        std::string reasons;
        size_t begin = 0;
        while (begin <= list.size())
        {
            size_t end = list.find(L';', begin);
            if (end == std::wstring::npos)
                end = list.size();
            const std::wstring name = list.substr(begin, end - begin);
            begin = end + 1;
            if (name.empty())
                continue;
            std::string reason;
            if (shared().load(name, reason))
                return true;
            if (!reasons.empty())
                reasons += "; ";
            for (size_t i = 0; i < name.size(); ++i)
                reasons += name[i] < 0x80 ? static_cast<char>(name[i]) : '?';
            reasons += ": " + reason;
        }
        why = reasons.empty() ? "no file name" : reasons;
        return false;
    }

    HRESULT WINAPI compileThunk(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile, DWORD flags,
                                void **shader, void **errors, void **constantTable)
    {
        if (constantTable)
            *constantTable = nullptr;
        return shared().compileRaw(source, length, defines, include, function, profile, flags, shader, errors);
    }
}
