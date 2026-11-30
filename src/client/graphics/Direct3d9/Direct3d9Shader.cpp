// the shader slots of s207_r.dll (Direct3d9_VertexShaderData, Direct3d9_PixelShaderProgramData, Direct3d9_ShaderImplementationData
//         Direct3d9_StaticShaderData, setStaticShader).
// Direct3d9Shader.cpp
//
//   Gl_api slot 40  createShaderImplementationGraphicsData  -> Direct3d9_ShaderImplementationData::ctor
//   Gl_api slot 41  createStaticShaderGraphicsData           -> Direct3d9_StaticShaderData::ctor
//   Gl_api slot 43  setStaticShader                          -> StaticShaderData::select, setLightingStyle
//   Gl_api slot 70  createVertexShaderData                   -> Direct3d9_VertexShaderData::ctor
//   Gl_api slot 71  createPixelShaderProgramData             -> Direct3d9_PixelShaderProgramData::ctor
//
//   ShaderImplementationData     pass builder  pass apply  select  dtor  reset
//   StaticShaderData             sampler stage builder  stage apply  pass builder  first texture
//                                pass apply  rebuild  select  dtor  pass vector resize
//   VertexShaderData             source scan  dtor  shader for a texture coordinate set mask  create
//   Include handler (ID3DXInclude) Open  Close   token reader  end-of-line skip
//   include cache install / remove
//   compiler-generated members carried by the C++ classes below (class level, no separate code):
//     deleting destructors  PixelShaderProgramData  ShaderImplementationData  StaticShaderData
//                           VertexShaderData  StaticShaderGraphicsData base (exported by the exe)
//     ShaderImplementationData::Pass default constructor / destructor
//     IncludeEntry (include cache map value) constructor / destructor (removeShaderIncludeCache)
//     empty install stubs   ShaderImplementationData  StaticShaderData
//
// The plugin reads the engine's ShaderImplementation / StaticShader / vertex shader objects by raw offset (the layouts are static_asserted in
// src/client/graphics/shader/ShaderImplementation.h); the offsets used here are exactly the reads in the original.  The STLport containers of the
// original (vector / map) are std containers here; their storage is not observable through the Gl_api.
//
// Deviations (each deliberate): the original dereferences the pass' vertex shader / pixel shader pointers without checks (a pass without a vertex
// shader crashes in the static shader's pass builder, a pass without a pixel shader in the implementation's pass builder); this code keeps the pass data empty instead.
// D3DX (statically linked into the original): the "//asm" vertex programs go through our own assembler (ShaderAssembler.cpp, byte-identical to the
// original's D3DXAssembleShader); only the "//hlsl" vertex programs still need the original s207_r.dll's
// D3DXCompileShader at run time (shaderCompiler(), Direct3d9Support.cpp), reported once per plugin load as UNIMPLEMENTED.
#include "Direct3d9Internal.h"
#include "Direct3d9GraphicsData.h"
#include "CrcString.h"
#include "ShaderAssembler.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <float.h>
#include <list>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The memory the plugin hands to the engine comes from the engine's MemoryManager (operator new/delete); the engine
// deletes the objects through their deleting destructors.  (A base class would add 4 bytes under MSVC's multiple inheritance layout.)
#define SWG_ENGINE_ALLOCATED \
    static void *operator new(size_t size) { return engineAllocate(static_cast<unsigned>(size)); } \
    static void operator delete(void *p) { engineFree(p); }

namespace Direct3d9
{
    namespace
    {
        // ---- raw readers of the engine objects -------------------------------------------------------------------------------------------------
        template <class T> inline T field(const void *object, size_t offset) { return *reinterpret_cast<const T *>(static_cast<const char *>(object) + offset); }

        // enum -> D3D value tables of the plugin
        const unsigned kShadeMode[2] = { 1, 2 };                                         // D3DSHADE_FLAT, GOURAUD
        const unsigned kCompare[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };                         // D3DCMP_NEVER .. ALWAYS
        const unsigned kBlend[11] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };               // D3DBLEND_ZERO .. SRCALPHASAT
        const unsigned kBlendOperation[5] = { 1, 2, 3, 4, 5 };                           // D3DBLENDOP_ADD .. MAX
        const unsigned kStencilOperation[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };               // D3DSTENCILOP_KEEP .. DECR
        const unsigned kTextureAddress[6] = { 1, 2, 3, 4, 5, 1 };                       // D3DTADDRESS_WRAP .. MIRRORONCE, invalid -> wrap
        const unsigned kTextureFilter[7] = { 0, 1, 2, 3, 0, 0, 2 };                      // D3DTEXF_NONE, POINT, LINEAR, ANISOTROPIC, flat/gaussian cubic -> none, invalid -> linear

        template <size_t N> inline unsigned lookup(const unsigned (&table)[N], int index)
        {
            return (index >= 0 && static_cast<size_t>(index) < N) ? table[index] : 0u;     // the original indexes unchecked; the enums are always in range
        }

        // api_supportsTwoSidedStencil
        inline bool twoSidedStencilSupported() { return ((caps.StencilCaps >> 8) & 1u) != 0; }

        // ---- Direct3d9_PixelShaderProgramData -------------------------------------------------------------------------------------------------
        // 8 bytes, {vptr, IDirect3DPixelShader9 *}
        class PixelShaderProgramData : public ::ShaderImplementationPassPixelShaderProgramGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            // param: the engine's ShaderImplementation::Pass::PixelShaderProgram; its compiled pixel shader token stream is the pointer at +0x14
            // (the original guards the creation with a function that is `mov al, 1; ret` -- always true)
            explicit PixelShaderProgramData(const void *engineProgram) : m_pixelShader(nullptr)
            {
                const DWORD *tokens = field<const DWORD *>(engineProgram, 0x14);
                const HRESULT hr = device->CreatePixelShader(tokens, &m_pixelShader);
                if (FAILED(hr)) fatalHr("CreatePixelShader failed %d", hr);
            }
            ~PixelShaderProgramData() override { if (m_pixelShader) m_pixelShader->Release(); }
            IDirect3DPixelShader9 *pixelShader() const { return m_pixelShader; }
        private:
            IDirect3DPixelShader9 *m_pixelShader;      // +4
        };
        static_assert(sizeof(PixelShaderProgramData) == 8, "Direct3d9_PixelShaderProgramData is 8 bytes");

        // ---- Direct3d9_ShaderImplementationData --------------------------------------------------------------------------------------------
        class ShaderImplementationData : public ::ShaderImplementationGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            struct Pass
            {
                uint8_t alphaBlendEnable = 0;                    // +0x00  (ShaderImplementation::Pass::m_alphaBlendEnable)
                uint8_t colorWriteMask = 0;                      // +0x01  D3DCOLORWRITEENABLE_* bits
                std::vector<std::pair<unsigned, unsigned>> renderStates;     // +0x04  {D3DRENDERSTATETYPE, value}
                IDirect3DPixelShader9 *pixelShader = nullptr;    // +0x10
            };

            explicit ShaderImplementationData(const void *engineImplementation)
            {
                const std::vector<const void *> &enginePasses = *field<const std::vector<const void *> *>(engineImplementation, 0xc);
                m_passes.resize(enginePasses.size());
                for (size_t i = 0; i < enginePasses.size(); ++i)
                    buildPass(m_passes[i], enginePasses[i]);
            }

            ~ShaderImplementationData() override
            {
                if (currentShaderImplementation == this)
                    currentShaderImplementation = nullptr;
            }

            void select(int pass)
            {
                if (currentShaderImplementation != this || currentShaderImplementationPass != pass)
                {
                    currentShaderImplementationPass = pass;
                    currentShaderImplementation = this;
                    applyPass(m_passes[static_cast<size_t>(pass)]);
                }
            }

        private:
            static void buildPass(Pass &out, const void *p)
            {
                out.alphaBlendEnable = field<uint8_t>(p, 0x20);
                out.renderStates.clear();
                out.renderStates.reserve(0x11u + (twoSidedStencilSupported() ? 5u : 0u));
                auto add = [&out](unsigned state, unsigned value) { out.renderStates.push_back(std::make_pair(state, value)); };
                auto boolean = [p](size_t offset) { return field<uint8_t>(p, offset) != 0 ? 1u : 0u; };
                auto index = [p](size_t offset) { return field<int>(p, offset); };

                add(0x09, lookup(kShadeMode, index(0x10)));                  // D3DRS_SHADEMODE
                add(0x1a, boolean(0x18));                                    // D3DRS_DITHERENABLE
                add(0x07, boolean(0x19));                                    // D3DRS_ZENABLE
                add(0x0e, boolean(0x1a));                                    // D3DRS_ZWRITEENABLE
                add(0x17, lookup(kCompare, index(0x1c)));                    // D3DRS_ZFUNC
                add(0xab, lookup(kBlendOperation, index(0x24)));             // D3DRS_BLENDOP
                add(0x13, lookup(kBlend, index(0x28)));                      // D3DRS_SRCBLEND
                add(0x14, lookup(kBlend, index(0x2c)));                      // D3DRS_DESTBLEND
                add(0x0f, boolean(0x30));                                    // D3DRS_ALPHATESTENABLE
                add(0x19, lookup(kCompare, index(0x38)));                    // D3DRS_ALPHAFUNC
                // the engine's write mask (+0x3c: bit 3 = A, 2 = R, 1 = G, 0 = B) -> D3DCOLORWRITEENABLE_* bits
                const uint8_t engineMask = field<uint8_t>(p, 0x3c);
                out.colorWriteMask = 0;
                if (engineMask & 8) out.colorWriteMask |= 8;
                if (engineMask & 4) out.colorWriteMask |= 1;
                if (engineMask & 2) out.colorWriteMask |= 2;
                if (engineMask & 1) out.colorWriteMask |= 4;
                add(0x34, boolean(0x4c));                                    // D3DRS_STENCILENABLE
                add(0x38, lookup(kCompare, index(0x54)));                    // D3DRS_STENCILFUNC
                add(0x35, lookup(kStencilOperation, index(0x60)));           // D3DRS_STENCILFAIL
                add(0x36, lookup(kStencilOperation, index(0x5c)));           // D3DRS_STENCILZFAIL
                add(0x37, lookup(kStencilOperation, index(0x58)));           // D3DRS_STENCILPASS
                if (twoSidedStencilSupported())
                {
                    add(0xb9, boolean(0x4d));                                // D3DRS_TWOSIDEDSTENCILMODE
                    add(0xbd, lookup(kCompare, index(0x64)));                // D3DRS_CCW_STENCILFUNC
                    add(0xba, lookup(kStencilOperation, index(0x70)));       // D3DRS_CCW_STENCILFAIL
                    add(0xbb, lookup(kStencilOperation, index(0x6c)));       // D3DRS_CCW_STENCILZFAIL
                    add(0xbc, lookup(kStencilOperation, index(0x68)));       // D3DRS_CCW_STENCILPASS
                }
                add(0x3b, field<unsigned>(p, 0x74));                         // D3DRS_STENCILWRITEMASK
                add(0x3a, field<unsigned>(p, 0x78));                         // D3DRS_STENCILMASK

                // pass.m_pixelShader -> m_program -> m_graphicsData (Direct3d9_PixelShaderProgramData) -> IDirect3DPixelShader9 (+4)
                out.pixelShader = nullptr;
                if (const void *pixelShader = field<const void *>(p, 0xc))
                    if (const void *program = field<const void *>(pixelShader, 0))
                        if (const void *data = field<const void *>(program, 0x18))
                            out.pixelShader = field<IDirect3DPixelShader9 *>(data, 4);
            }

            // the render state cache check of every {state, value} pair is the inlined `if (cache[s] != v) { cache[s] = v; SetRenderState; Fatal }`
            static void applyPass(const Pass &pass)
            {
                passAlphaBlendEnable = pass.alphaBlendEnable;
                passColorWriteMask = pass.colorWriteMask;
                for (size_t i = 0; i < pass.renderStates.size(); ++i)
                    setRenderStateCached(pass.renderStates[i].first, pass.renderStates[i].second);
                if (static_cast<void *>(pass.pixelShader) != currentPixelShader)
                {
                    currentPixelShader = pass.pixelShader;
                    const HRESULT hr = renderDevice->SetPixelShader(pass.pixelShader);
                    if (FAILED(hr)) fatalHr("SetPixelShader failed", hr);
                }
            }

            std::vector<Pass> m_passes;
        };

        // ---- include handler / include cache --------------------------------------------------------------------------------------------------
        // The AbstractFile returned by TreeFile::open is used through its original vtable slots: 0 deleting destructor, 2 (+8) length,
        // 9 (+0x24) read entire file (new[] buffer, the caller frees it with MemoryManager::free(p, true)).
        struct AbstractFileRaw { void **vtable; };
        typedef int   (__thiscall *FileLengthFn)(void *);
        typedef void *(__thiscall *FileReadAllFn)(void *);
        typedef void *(__thiscall *FileDeleteFn)(void *, unsigned);

        struct IncludeEntry { unsigned length; void *data; };
        std::map<std::string, IncludeEntry> *s_includeCache = nullptr;

        std::vector<std::pair<const char *, const char *>> s_macros;                  // the D3DXMACRO array handed to the compiler

        // ID3DXInclude (stdcall COM interface without IUnknown); vtable {Open, Close}.  ShaderAssembler::Include has the same layout, so
        // the handler serves both our assembler and the original's D3DXCompileShader.
        struct IncludeHandler : public ShaderAssembler::Include
        {
            HRESULT STDMETHODCALLTYPE Open(unsigned includeType, const char *fileName, const void *parentData, const void **data, unsigned *bytes) override
            {
                (void)includeType;
                (void)parentData;
                const char *name = fileName;
                if (std::strncmp(name, "../../", 6) == 0)
                    name += 6;
                if (engineOwnsWindow && s_includeCache)
                {
                    char normalized[520];
                    CrcString::normalize(normalized, name);
                    std::map<std::string, IncludeEntry>::iterator found = s_includeCache->find(normalized);
                    if (found == s_includeCache->end())
                    {
                        void *file = svc.treeFileOpen ? svc.treeFileOpen(name, 1, true) : nullptr;
                        if (!file)
                            return static_cast<HRESULT>(0x80030002);
                        void **vtable = static_cast<AbstractFileRaw *>(file)->vtable;
                        IncludeEntry entry;
                        entry.length = static_cast<unsigned>(reinterpret_cast<FileLengthFn>(vtable[2])(file));
                        entry.data = reinterpret_cast<FileReadAllFn>(vtable[9])(file);
                        reinterpret_cast<FileDeleteFn>(vtable[0])(file, 1);
                        found = s_includeCache->insert(std::make_pair(std::string(normalized), entry)).first;
                    }
                    *data = found->second.data;
                    *bytes = found->second.length;
                    return 0;
                }
                void *file = svc.treeFileOpen ? svc.treeFileOpen(name, 1, true) : nullptr;
                if (!file)
                    return static_cast<HRESULT>(0x80030002);
                void **vtable = static_cast<AbstractFileRaw *>(file)->vtable;
                *bytes = static_cast<unsigned>(reinterpret_cast<FileLengthFn>(vtable[2])(file));
                *data = reinterpret_cast<FileReadAllFn>(vtable[9])(file);
                reinterpret_cast<FileDeleteFn>(vtable[0])(file, 1);
                return 0;
            }
            HRESULT STDMETHODCALLTYPE Close(const void *data) override
            {
                if (!(engineOwnsWindow && s_includeCache) && data)                    // cached buffers live until removeShaderIncludeCache
                    svc.memoryFree(const_cast<void *>(data), true);
                return 0;
            }
        };

        // ID3DXBuffer (only the two methods the plugin uses)
        struct IBlob : public IUnknown
        {
            virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
            virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
        };

        // next whitespace delimited token (empty at the end of the text); the cursor stays on the delimiter
        void readToken(const char *&cursor, char *token, size_t capacity)
        {
            size_t n = 0;
            if (!cursor || *cursor == '\0')
            {
                token[0] = '\0';
                return;
            }
            while (*cursor == ' ' || *cursor == '\r' || *cursor == '\n' || *cursor == '\t')
            {
                ++cursor;
                if (*cursor == '\0')
                    break;
            }
            while (*cursor != '\0' && *cursor != ' ' && *cursor != '\n' && *cursor != '\r' && *cursor != '\t')
            {
                if (n + 1 < capacity)
                    token[n++] = *cursor;
                ++cursor;
            }
            token[n] = '\0';
        }

        // to the end of the line; a backslash continues the line (it and a following CR LF are skipped)
        void skipLine(const char *&cursor)
        {
            if (!cursor)
                return;
            char c = *cursor;
            while (c != '\0' && c != '\n' && c != '\r')
            {
                if (c == '\\')
                {
                    ++cursor;
                    if (cursor[0] == '\r')
                        ++cursor;
                    if (*cursor == '\n')
                        ++cursor;
                }
                else
                    ++cursor;
                c = *cursor;
            }
        }

        // with mask 0x157 in the "C" locale: printable
        inline bool tagCharacterOk(unsigned c) { return c >= 0x20 && c <= 0x7e; }

        // ---- Direct3d9_VertexShaderData -----------------------------------------------------------------------------------------------
        class VertexShaderData : public ::ShaderImplementationPassVertexShaderGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            explicit VertexShaderData(const void *engineVertexShader)
                : m_engine(engineVertexShader), m_hlsl(false), m_source(nullptr), m_sourceLength(0), m_tags(nullptr), m_byMask(nullptr), m_default(nullptr)
            {
                const char *cursor = field<const char *>(engineVertexShader, 0x14);
                bool assembly = false;
                for (;;)
                {
                    m_source = cursor;
                    char token[256];
                    readToken(cursor, token, sizeof(token));
                    if (std::strcmp(token, "//hlsl") == 0)
                    {
                        m_hlsl = true;
                        skipLine(cursor);
                        continue;
                    }
                    if (std::strcmp(token, "//asm") == 0)
                    {
                        assembly = true;
                        skipLine(cursor);
                        continue;
                    }
                    if (std::strcmp(token, "#define") == 0)
                    {
                        readToken(cursor, token, sizeof(token));
                        const char *name = nullptr;
                        if (m_hlsl && std::strncmp(token, "textureCoordinateSet", 20) == 0)
                            name = token + 20;
                        if (assembly && std::strncmp(token, "vTextureCoordinateSet", 21) == 0)
                            name = token + 21;
                        if (name)
                        {
                            if (!m_tags)
                                m_tags = new std::vector<unsigned>();
                            const size_t length = std::strlen(name);
                            unsigned tag = 0;
                            for (int i = 0; i < 4; ++i)
                            {
                                const int c = static_cast<size_t>(i) < length ? static_cast<int>(static_cast<signed char>(name[i])) : static_cast<int>(' ');
                                tag = (tag << 8) | static_cast<unsigned>(c);
                            }
                            m_tags->push_back(tag);
                        }
                        skipLine(cursor);
                        continue;
                    }
                    break;
                }
                m_sourceLength = static_cast<unsigned>(std::strlen(m_source));
            }

            ~VertexShaderData() override
            {
                m_engine = nullptr;
                if (m_default)
                {
                    m_default->Release();
                    m_default = nullptr;
                }
                if (m_byMask)
                {
                    for (std::map<unsigned, IDirect3DVertexShader9 *>::iterator it = m_byMask->begin(); it != m_byMask->end(); ++it)
                        if (it->second)
                            it->second->Release();
                    delete m_byMask;
                    m_byMask = nullptr;
                }
                delete m_tags;
                m_tags = nullptr;
            }

            // the texture coordinate set tags (#define textureCoordinateSetXXXX) in source order; NULL when the source has none (+0x1c)
            const std::vector<unsigned> *tags() const { return m_tags; }

            // the vertex shader compiled for this texture coordinate set assignment (3 bits per tag)
            IDirect3DVertexShader9 *shaderFor(unsigned mask)
            {
                if (!m_tags)
                {
                    if (!m_default)
                        m_default = create(0);
                    return m_default;
                }
                if (!m_byMask)
                    m_byMask = new std::map<unsigned, IDirect3DVertexShader9 *>();
                std::map<unsigned, IDirect3DVertexShader9 *>::iterator found = m_byMask->find(mask);
                if (found == m_byMask->end())
                {
                    IDirect3DVertexShader9 *compiled = create(mask);
                    found = m_byMask->insert(std::make_pair(mask, compiled)).first;
                }
                return found->second;
            }

        private:
            const char *fileName() const
            {
                return reinterpret_cast<const CrcString *>(static_cast<const char *>(m_engine) + 4)->getString();      // engine vertex shader +4 = PersistentCrcString
            }

            IDirect3DVertexShader9 *create(unsigned mask)
            {
                s_macros.clear();
                const char *profile = shaderCapability < 0x200 ? "vs_1_1" : "vs_2_0";
                std::list<std::string> strings;            // owns the macro names / definitions until the compiler returned
                auto keep = [&strings](const std::string &s) -> const char * { strings.push_back(s); return strings.back().c_str(); };
                IBlob *code = nullptr;
                IncludeHandler include;

                if (!m_hlsl)
                {
                    if (m_tags)
                    {
                        int maximum = -1;
                        for (size_t i = 0; i < m_tags->size(); ++i)
                        {
                            const unsigned v = (mask >> (3 * i)) & 7u;
                            if (maximum < static_cast<int>(v))
                                maximum = static_cast<int>(v);
                            const std::string name = "vTextureCoordinateSet" + tagText((*m_tags)[i]);
                            const std::string definition = "vTextureCoordinateSet" + std::to_string(v);
                            s_macros.push_back(std::make_pair(keep(name), keep(definition)));
                        }
                        s_macros.push_back(std::make_pair("maxTextureCoordinate", keep(std::to_string(maximum))));
                    }
                    s_macros.push_back(std::make_pair("TARGET", profile));
                    s_macros.push_back(std::make_pair(static_cast<const char *>(nullptr), static_cast<const char *>(nullptr)));
                    // D3DXAssembleShader(source, length, macros, &include, 0, &code, NULL) in the original: our assembler, same token stream and HRESULT
                    std::vector<ShaderAssembler::Macro> macros(s_macros.size());
                    for (size_t i = 0; i < s_macros.size(); ++i)
                    {
                        macros[i].name = s_macros[i].first;
                        macros[i].definition = s_macros[i].second;
                    }
                    std::vector<uint32_t> tokens;
                    const HRESULT hr = ShaderAssembler::assemble(m_source, m_sourceLength, &macros[0], &include, 0, tokens, nullptr);
                    if (FAILED(hr))
                    {
                        svc.fatal("Could not compile shader %s %d", fileName(), static_cast<unsigned>(hr) & 0xffffu);
                        return nullptr;
                    }
                    IDirect3DVertexShader9 *assembled = nullptr;
                    const HRESULT created = device->CreateVertexShader(reinterpret_cast<const DWORD *>(tokens.data()), &assembled);
                    if (FAILED(created))
                        fatalHr("CreateVertexShader failed %d", created);
                    return assembled;
                }
                else
                {
                    // HLSL: no compiler of our own -- the original s207_r.dll's statically linked D3DXCompileShader is the remaining
                    // runtime dependency
                    const ShaderCompiler *compiler = shaderCompiler();
                    if (!compiler)
                    {
                        svc.fatal("UNIMPLEMENTED Direct3d9 VertexShaderData: HLSL vertex program %s needs D3DXCompileShader from the original s207_r.dll, which is not available",
                                  fileName());
                        return nullptr;
                    }
                    reportHlslFallbackOnce();
                    int componentCount[8] = {};
                    std::string declarations;
                    if (m_tags)
                    {
                        for (size_t i = 0; i < m_tags->size(); ++i)
                        {
                            const unsigned v = (mask >> (3 * i)) & 7u;
                            componentCount[v] = ((*m_tags)[i] == 0x444f5433u ? 2 : 0) + 2;          // 'DOT3' coordinate sets carry four components
                            const std::string name = "textureCoordinateSet" + tagText((*m_tags)[i]);
                            const std::string definition = "textureCoordinateSet" + std::to_string(v);
                            s_macros.push_back(std::make_pair(keep(name), keep(definition)));
                        }
                        for (int i = 0; i < 8; ++i)
                        {
                            if (componentCount[i] != 0)
                                declarations += "float" + std::to_string(componentCount[i]) + " textureCoordinateSet" + std::to_string(i) + " : TEXCOORD" +
                                                std::to_string(i) + " : register(v" + std::to_string(i + 7) + ");";
                        }
                        s_macros.push_back(std::make_pair("DECLARE_textureCoordinateSets", keep(declarations)));
                    }
                    s_macros.push_back(std::make_pair(static_cast<const char *>(nullptr), static_cast<const char *>(nullptr)));
                    IBlob *errors = nullptr;
                    const HRESULT hr = compiler->compile(m_source, m_sourceLength, &s_macros[0], &include, "main", profile, 0,
                                                            reinterpret_cast<void **>(&code), reinterpret_cast<void **>(&errors), nullptr);
                    _clearfp();                                       // the original calls _clearfp (fnstsw / fnclex) right after D3DXCompileShader
                    if (FAILED(hr))
                    {
                        svc.fatal("Could not compile shader %s %d (%s)", fileName(), static_cast<unsigned>(hr) & 0xffffu,
                                  errors ? static_cast<const char *>(errors->GetBufferPointer()) : "none");
                        if (errors)
                            errors->Release();
                        return nullptr;
                    }
                    if (errors)
                        errors->Release();
                }

                IDirect3DVertexShader9 *result = nullptr;
                const HRESULT hr = device->CreateVertexShader(static_cast<const DWORD *>(code->GetBufferPointer()), &result);
                if (FAILED(hr))
                    fatalHr("CreateVertexShader failed %d", hr);
                code->Release();
                return result;
            }

            // one report line per plugin load: an HLSL program went through the original dll's D3DXCompileShader
            static void reportHlslFallbackOnce()
            {
                static bool reported = false;
                if (reported || !svc.reportPrintf)
                    return;
                reported = true;
                svc.reportPrintf("UNIMPLEMENTED Direct3d9 VertexShaderData: HLSL vertex programs are compiled by the original s207_r.dll D3DXCompileShader (no HLSL compiler of our own)\n");
            }

            // the four characters of a tag, most significant first; unprintable ones become '?'
            static std::string tagText(unsigned tag)
            {
                std::string text;
                for (int shift = 24; shift >= 0; shift -= 8)
                {
                    const unsigned c = (tag >> shift) & 0xffu;
                    text += tagCharacterOk(c) ? static_cast<char>(c) : '?';
                }
                return text;
            }

            const void *m_engine;                                            // +4  ShaderImplementationPassVertexShader
            bool m_hlsl;                                                     // +8  "//hlsl" header seen (otherwise assembler source)
            const char *m_source;                                            // +0x14  source text after the directive lines
            unsigned m_sourceLength;                                         // +0x18
            std::vector<unsigned> *m_tags;                                   // +0x1c
            std::map<unsigned, IDirect3DVertexShader9 *> *m_byMask;          // +0x20
            IDirect3DVertexShader9 *m_default;                               // +0x24
        };

        // ---- Direct3d9_StaticShaderData -----------------------------------------------------------------------------------------------
        class StaticShaderData : public ::StaticShaderGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            struct Stage                                                     // 0x14 bytes
            {
                uint8_t used = 0;                                            // +0x00 (cleared by the apply code; never set to anything else)
                void *const *textureSlot = nullptr;                          // +0x04  address of a graphics data pointer (Texture+0x24 or a global texture slot)
                std::vector<std::pair<unsigned, unsigned>> samplerStates;    // +0x08  {D3DSAMPLERSTATETYPE, value}
            };
            struct Pass                                                      // 0xa4 bytes
            {
                uint8_t materialPresent = 0;                                 // +0x00
                uint8_t textureFactorPresent = 0;                            // +0x01
                uint8_t alphaTest = 0;                                       // +0x02
                uint8_t stencil = 0;                                         // +0x03
                uint8_t precalculatedVertexLighting = 0;                     // +0x04
                uint8_t textureScroll = 0;                                   // +0x05
                IDirect3DVertexShader9 *vertexShader = nullptr;              // +0x08
                float material[20] = {};                                     // +0x0c .. +0x5b: five vertex shader constants c11..c15; pixel constants 5 / 6 are +0x2c / +0x4c
                float textureFactor[8] = { 0, 0, 0, 1, 0, 0, 0, 1 };         // +0x5c: two RGBA colours
                float scroll[4] = {};                                        // +0x7c
                uint8_t alphaReference = 0;                                  // +0x8c
                unsigned stencilReference = 0;                               // +0x90
                int fogMode = 0;                                             // +0x94
                std::vector<Stage> stages;                                   // +0x98
            };

            explicit StaticShaderData(const void *engineStaticShader)
            {
                // StaticShader+8 = ShaderTemplate, +0x18 = ShaderEffect, +0x14 = ShaderImplementation
                m_implementation = field<const void *>(field<const void *>(field<const void *>(engineStaticShader, 8), 0x18), 0x14);
                rebuildPasses(engineStaticShader);
            }

            ~StaticShaderData() override
            {
                if (currentStaticShader == this)
                    currentStaticShader = nullptr;
            }

            // the shader's values changed: rebuild the pass data and, when it is the current one, apply it again
            void rebuild(const void *engineStaticShader) override
            {
                rebuildPasses(engineStaticShader);
                if (currentStaticShader == this)
                {
                    currentStaticShader = nullptr;
                    select(currentStaticShaderPass);
                }
            }

            // the d3d texture of the first stage that has one
            IDirect3DBaseTexture9 *getFirstTexture() override
            {
                for (size_t p = 0; p < m_passes.size(); ++p)
                {
                    const std::vector<Stage> &stages = m_passes[p].stages;
                    for (size_t s = 0; s < stages.size(); ++s)
                    {
                        if (stages[s].textureSlot)
                        {
                            if (const void *textureData = *stages[s].textureSlot)
                                return field<IDirect3DBaseTexture9 *>(textureData, 8);
                        }
                    }
                }
                return nullptr;
            }

            // make (this, pass) current: implementation render states first, then the static shader's own
            bool select(int pass)
            {
                static bool s_lastResult = false;
                if (currentStaticShader == this && currentStaticShaderPass == pass)
                    return s_lastResult;
                currentStaticShaderPass = pass;
                currentStaticShader = this;
                static_cast<ShaderImplementationData *>(field<::ShaderImplementationGraphicsData *>(m_implementation, 4))->select(pass);
                s_lastResult = applyPass(m_passes[static_cast<size_t>(pass)]);
                return s_lastResult;
            }

        private:
            void rebuildPasses(const void *shader)
            {
                const std::vector<const void *> &enginePasses = *field<const std::vector<const void *> *>(m_implementation, 0xc);
                m_passes.resize(enginePasses.size());
                for (size_t i = 0; i < m_passes.size(); ++i)
                    buildPass(m_passes[i], shader, enginePasses[i]);
            }

            static void buildPass(Pass &out, const void *shader, const void *p)
            {
                // the texture coordinate sets the pass' vertex shader wants, 3 bits each
                VertexShaderData *vertexShader = nullptr;
                if (const void *engineVertexShader = field<const void *>(p, 4))
                    vertexShader = static_cast<VertexShaderData *>(field<::ShaderImplementationPassVertexShaderGraphicsData *>(engineVertexShader, 0x1c));
                unsigned mask = 0;
                if (vertexShader)
                {
                    if (const std::vector<unsigned> *tags = vertexShader->tags())
                    {
                        for (size_t i = 0; i < tags->size(); ++i)
                        {
                            unsigned char set = 0;
                            unsigned char value = 0;
                            if (svc.shaderGetTextureCoordinateSet(shader, nullptr, (*tags)[i], &set))
                                value = set;
                            if (value > 7)
                                value = 0;
                            mask |= static_cast<unsigned>(value) << (3 * i);
                        }
                    }
                    out.vertexShader = vertexShader->shaderFor(mask);
                }
                else
                    out.vertexShader = nullptr;

                if (field<unsigned>(p, 0x7c) == 0)
                    out.materialPresent = 0;
                else
                {
                    alignas(16) unsigned char buffer[0x44];
                    const float *m = reinterpret_cast<const float *>(buffer);
                    svc.materialConstruct(buffer, nullptr);
                    const bool found = svc.shaderGetMaterial(shader, nullptr, field<unsigned>(p, 0x7c), buffer);
                    float *d = out.material;                                 // dest index = (offset - 0x0c) / 4
                    auto put = [d](unsigned offset, float value) { d[(offset - 0x0c) / 4] = value; };
                    if (found)
                    {
                        // Material {ambient a,r,g,b (0..3), diffuse (4..7), emissive (8..11), specular (12..15), power (16)} -> pass layout
                        put(0x1c, m[1]);  put(0x20, m[2]);  put(0x24, m[3]);  put(0x28, m[0]);
                        put(0x0c, m[5]);  put(0x10, m[6]);  put(0x14, m[7]);  put(0x18, m[4]);
                        put(0x3c, m[9]);  put(0x40, m[10]); put(0x44, m[11]); put(0x48, m[8]);
                        put(0x2c, m[13]); put(0x30, m[14]); put(0x34, m[15]); put(0x38, m[12]);
                        put(0x4c, m[16]);
                    }
                    else
                    {
                        put(0x1c, 1.0f); put(0x20, 1.0f); put(0x24, 1.0f); put(0x28, 1.0f);
                        put(0x0c, 1.0f); put(0x10, 1.0f); put(0x14, 1.0f); put(0x18, 1.0f);
                        put(0x3c, 0.0f); put(0x40, 0.0f); put(0x44, 0.0f); put(0x48, 1.0f);
                        put(0x2c, 0.0f); put(0x30, 0.0f); put(0x34, 0.0f); put(0x38, 1.0f);
                        put(0x4c, 0.0f);
                    }
                    put(0x50, 0.0f); put(0x54, 0.0f); put(0x58, 0.0f);
                    out.materialPresent = 1;
                    svc.materialDestruct(buffer, nullptr);
                }

                out.textureFactorPresent = 0;
                const float oneOver255 = 0.003921569f;
                auto color = [oneOver255](float *dest, unsigned long factor)
                {
                    dest[0] = static_cast<float>((factor >> 16) & 0xffu) * oneOver255;
                    dest[1] = static_cast<float>((factor >> 8) & 0xffu) * oneOver255;
                    dest[2] = static_cast<float>(factor & 0xffu) * oneOver255;
                    dest[3] = static_cast<float>(factor >> 24) * oneOver255;
                };
                if (field<unsigned>(p, 0x40) != 0)
                {
                    unsigned long factor = 0;
                    if (svc.shaderGetTextureFactor(shader, nullptr, field<unsigned>(p, 0x40), &factor))
                    {
                        color(&out.textureFactor[0], factor);
                        out.textureFactorPresent = 1;
                    }
                }
                if (field<unsigned>(p, 0x44) != 0)
                {
                    if (field<unsigned>(p, 0x40) == 0)
                        svc.warning("Shader has textureFactor2 but no textureFactor");
                    unsigned long factor = 0;
                    if (svc.shaderGetTextureFactor(shader, nullptr, field<unsigned>(p, 0x44), &factor))
                    {
                        color(&out.textureFactor[4], factor);
                        out.textureFactorPresent = 1;
                    }
                }

                if (field<unsigned>(p, 0x48) == 0)
                    out.textureScroll = 0;
                else
                {
                    float scroll[4] = {};
                    const bool found = svc.shaderGetTextureScroll(shader, nullptr, field<unsigned>(p, 0x48), scroll);
                    out.textureScroll = 1;
                    for (int i = 0; i < 4; ++i)
                        out.scroll[i] = found ? scroll[i] : 0.0f;
                }

                if (field<uint8_t>(p, 0x30) == 0)
                    out.alphaTest = 0;
                else
                {
                    out.alphaTest = 1;
                    const unsigned tag = field<unsigned>(p, 0x34);
                    if (tag == 0x41323535u) out.alphaReference = 0xff;                          // 'A255'
                    else if (tag == 0x41313238u) out.alphaReference = 0x80;                     // 'A128'
                    else if (tag == 0x41303031u) out.alphaReference = 1;                        // 'A001'
                    else if (tag == 0x41303030u) out.alphaReference = 0;                        // 'A000'
                    else if (!svc.shaderGetAlphaTestReferenceValue(shader, nullptr, tag, &out.alphaReference))
                        out.alphaReference = 1;
                }

                if (field<uint8_t>(p, 0x4c) == 0)
                    out.stencil = 0;
                else
                {
                    unsigned long reference = out.stencilReference;
                    if (svc.shaderGetStencilReferenceValue(shader, nullptr, field<unsigned>(p, 0x50), &reference))
                    {
                        out.stencilReference = static_cast<unsigned>(reference);
                        out.stencil = 1;
                    }
                }

                out.precalculatedVertexLighting = svc.shaderContainsPrecalculatedVertexLighting(shader, nullptr) ? 1 : 0;
                out.fogMode = field<int>(p, 0x14);

                // one stage per texture sampler index of the pass' pixel shader
                const void *pixelShader = field<const void *>(p, 0xc);
                if (!pixelShader)
                {
                    out.stages.clear();
                    return;
                }
                const size_t wanted = static_cast<size_t>(field<int>(pixelShader, 8) + 1);
                out.stages.resize(wanted);
                if (const std::vector<const void *> *samplers = field<const std::vector<const void *> *>(pixelShader, 4))
                {
                    for (size_t i = 0; i < samplers->size(); ++i)
                    {
                        const void *sampler = (*samplers)[i];
                        const size_t unit = static_cast<size_t>(field<int>(sampler, 0));
                        if (unit < out.stages.size())
                            buildStage(out.stages[unit], shader, sampler);
                    }
                }
            }

            // one texture sampler of the pixel shader: texture reference and the sampler state list
            static void buildStage(Stage &stage, const void *shader, const void *sampler)
            {
                const unsigned tag = field<unsigned>(sampler, 4);
                if (tag == 0)
                {
                    stage.used = 0;
                    stage.textureSlot = nullptr;
                    return;
                }
                // StaticShaderTemplate::TextureData
                struct TextureData
                {
                    uint8_t placeholder; uint8_t pad[3];
                    int addressU, addressV, addressW, mipFilter, minificationFilter, magnificationFilter;
                    unsigned maxAnisotropy;
                    const void *texture;
                } td;
                static_assert(sizeof(TextureData) == 0x24, "TextureData is 9 dwords");
                std::memset(&td, 0, sizeof(td));
                if (!svc.shaderGetTextureData(shader, nullptr, tag, &td))
                {
                    td.placeholder = 0;
                    td.addressU = 0; td.addressV = 0; td.addressW = 0;
                    td.mipFilter = 2; td.minificationFilter = 2; td.magnificationFilter = 2;
                    td.maxAnisotropy = 1;
                    td.texture = nullptr;
                }
                if (isGlobalTextureTag(tag))
                {
                    stage.used = 0;
                    stage.textureSlot = reinterpret_cast<void *const *>(findGlobalTextureSlot(tag));
                }
                else
                {
                    stage.used = td.placeholder;
                    stage.textureSlot = td.texture ? reinterpret_cast<void *const *>(static_cast<const char *>(td.texture) + 0x24) : nullptr;
                }
                stage.samplerStates.clear();
                stage.samplerStates.reserve(7);

                const int addressU = td.addressU == 5 ? field<int>(sampler, 8) : td.addressU;
                const int addressV = td.addressV == 5 ? field<int>(sampler, 0xc) : td.addressV;
                const int addressW = td.addressW == 5 ? field<int>(sampler, 0x10) : td.addressW;
                const int mipFilter = td.mipFilter == 6 ? field<int>(sampler, 0x14) : td.mipFilter;
                const int minFilter = td.minificationFilter == 6 ? field<int>(sampler, 0x18) : td.minificationFilter;
                const int magFilter = td.magnificationFilter == 6 ? field<int>(sampler, 0x1c) : td.magnificationFilter;
                unsigned anisotropy = static_cast<unsigned>(caps.MaxAnisotropy);
                if (td.maxAnisotropy == 0)
                    anisotropy = 1;
                else if (td.maxAnisotropy <= anisotropy)
                    anisotropy = td.maxAnisotropy;
                stage.samplerStates.push_back(std::make_pair(10u, anisotropy));                            // D3DSAMP_MAXANISOTROPY
                stage.samplerStates.push_back(std::make_pair(1u, lookup(kTextureAddress, addressU)));      // ADDRESSU
                stage.samplerStates.push_back(std::make_pair(2u, lookup(kTextureAddress, addressV)));      // ADDRESSV
                stage.samplerStates.push_back(std::make_pair(3u, lookup(kTextureAddress, addressW)));      // ADDRESSW
                stage.samplerStates.push_back(std::make_pair(7u, lookup(kTextureFilter, mipFilter)));      // MIPFILTER
                stage.samplerStates.push_back(std::make_pair(6u, lookup(kTextureFilter, minFilter)));      // MINFILTER
                stage.samplerStates.push_back(std::make_pair(5u, lookup(kTextureFilter, magFilter)));      // MAGFILTER
            }

            static void applyStage(int unit, Stage &stage)
            {
                stage.used = 0;
                if (!stage.textureSlot)
                {
                    setTextureStage(unit, nullptr, nullptr);
                    return;
                }
                const void *textureData = *stage.textureSlot;
                setTextureStage(unit, textureData, textureData ? field<IDirect3DBaseTexture9 *>(textureData, 8) : nullptr);
                for (size_t i = 0; i < stage.samplerStates.size(); ++i)
                {
                    const unsigned type = stage.samplerStates[i].first;
                    const unsigned value = stage.samplerStates[i].second;
                    if (samplerCache[unit][type] != value)
                        setSamplerState(unit, static_cast<int>(type), value);
                }
            }

            // product of two floats as the x87 computes it at the current precision control (fmul m32 on a float register)
            static double x87Product(float a, float b)
            {
                const double exact = static_cast<double>(a) * static_cast<double>(b);       // 48 significant bits: exact in a double
                unsigned control = 0;
                _controlfp_s(&control, 0, 0);
                if ((control & _MCW_PC) == _PC_24)
                    return static_cast<double>(static_cast<float>(exact));
                return exact;
            }

            static bool applyPass(Pass &pass)
            {
                if (static_cast<void *>(pass.vertexShader) != currentVertexShader)
                {
                    currentVertexShader = pass.vertexShader;
                    const HRESULT hr = renderDevice->SetVertexShader(pass.vertexShader);
                    if (FAILED(hr)) fatalHr("SetVertexShader failed", hr);
                }
                if (pass.materialPresent)
                {
                    setVertexShaderConstantF(0xb, pass.material, 5);                        // +0x0c .. +0x5b
                    setPixelShaderConstantF(5, pass.material + (0x2c - 0xc) / 4, 1);
                    setPixelShaderConstantF(6, pass.material + (0x4c - 0xc) / 4, 1);
                }
                if (pass.textureFactorPresent)
                {
                    setVertexShaderConstantF(0x2c, pass.textureFactor, 2);
                    setPixelShaderConstantF(3, pass.textureFactor, 2);
                }
                if (pass.textureScroll)
                {
                    float constant[4];
                    for (int i = 0; i < 4; ++i)
                    {
                        double integral;
                        const double fraction = std::modf(x87Product(elapsedTimeSum, pass.scroll[i]), &integral);
                        constant[i] = static_cast<float>(fraction);
                    }
                    setVertexShaderConstantF(0x2f, constant, 1);
                }
                if (pass.alphaTest)
                    passAlphaTestReference = pass.alphaReference;
                if (pass.stencil)
                    setRenderStateCached(0x39, pass.stencilReference);                      // D3DRS_STENCILREF
                switch (pass.fogMode)
                {
                case 0: setRenderStateCached(0x22, fogColor); break;                        // D3DRS_FOGCOLOR: the scene's fog colour
                case 1: setRenderStateCached(0x22, 0u); break;                              // black fog
                case 2: setRenderStateCached(0x22, 0xffffffffu); break;                     // white fog
                default: break;
                }
                for (size_t unit = 0; unit < pass.stages.size(); ++unit)
                    applyStage(static_cast<int>(unit), pass.stages[unit]);
                const float ambient = pass.precalculatedVertexLighting ? 1.0f : 0.0f;
                setAmbientBase(ambient, ambient, ambient, 0.0f);
                return true;
            }

            const void *m_implementation;           // +4  engine ShaderImplementation
            std::vector<Pass> m_passes;             // +8
        };
    }

    // ---- exported helpers ---------------------------------------------------------------------------------------------------------------
    ::ShaderImplementationPassPixelShaderProgramGraphicsData *createPixelShaderProgramData(const void *engineProgram)
    {
        return new PixelShaderProgramData(engineProgram);
    }

    ::ShaderImplementationGraphicsData *createShaderImplementationData(const void *engineShaderImplementation)
    {
        return new ShaderImplementationData(engineShaderImplementation);
    }

    ::StaticShaderGraphicsData *createStaticShaderData(const void *engineStaticShader)
    {
        return new StaticShaderData(engineStaticShader);
    }

    ::ShaderImplementationPassVertexShaderGraphicsData *createVertexShaderData(const void *engineVertexShader)
    {
        return new VertexShaderData(engineVertexShader);
    }

    void setStaticShaderImpl(const void *engineStaticShader, int pass)
    {
        StaticShaderData *data = static_cast<StaticShaderData *>(field<::StaticShaderGraphicsData *>(engineStaticShader, 0xc));
        data->select(pass);
        setLightingStyle(field<uint8_t>(engineStaticShader, 0x12) != 0);
    }

    // the include cache and the macro list capacity (installed before the render state layer)
    void installShaderIncludeCache()
    {
        s_macros.reserve(0x20);
        if (!s_includeCache)
            s_includeCache = new std::map<std::string, IncludeEntry>();
    }

    void removeShaderIncludeCache()
    {
        if (s_includeCache)
        {
            for (std::map<std::string, IncludeEntry>::iterator it = s_includeCache->begin(); it != s_includeCache->end(); ++it)
                if (it->second.data)
                    svc.memoryFree(it->second.data, true);
            delete s_includeCache;
            s_includeCache = nullptr;
        }
    }

    bool shaderCompileTracesTokens = false;
}
