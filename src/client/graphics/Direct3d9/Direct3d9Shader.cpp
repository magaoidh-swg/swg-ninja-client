// the shader slots of s207_r.dll (Direct3d9_VertexShaderData, Direct3d9_PixelShaderProgramData, Direct3d9_ShaderImplementationData,
//         Direct3d9_StaticShaderData, setStaticShader), compared with the original dll over the shader corpus.
// Direct3d9Shader.cpp
//
//   Gl_api slot 40  createShaderImplementationGraphicsData -> Direct3d9_ShaderImplementationData::ctor
//   Gl_api slot 41  createStaticShaderGraphicsData -> Direct3d9_StaticShaderData::ctor
//   Gl_api slot 43  setStaticShader -> StaticShaderData::select, setLightingStyle
//   Gl_api slot 70  createVertexShaderData -> Direct3d9_VertexShaderData::ctor
//   Gl_api slot 71  createPixelShaderProgramData -> Direct3d9_PixelShaderProgramData::ctor
//
//   ShaderImplementationData     pass builder, pass apply, select, destructor, reset
//   StaticShaderData             sampler stage builder, stage apply, pass builder, first texture, pass apply, rebuild, select,
//                                destructor, pass vector resize
//   VertexShaderData             source scan, destructor, shader for a texture coordinate set mask, create
//   include handler (ID3DXInclude: Open, Close), token reader, end-of-line skip, include cache install / remove
//   The C++ classes below carry the compiler-generated members of the original (the deleting destructors, the constructor and
//   destructor of ShaderImplementationData::Pass and of IncludeEntry, the empty install functions) without separate code.
//
// The plugin reads the engine's ShaderImplementation / StaticShader / vertex shader objects by raw offset (the layouts are static_asserted in
// src/client/graphics/shader/ShaderImplementation.h); the offsets used here are exactly the reads in the original.  The STLport containers of the
// original (vector / map) are std containers here; their storage is not observable through the Gl_api.
//
// Deviations (each deliberate): the original dereferences the pass' vertex shader / pixel shader pointers without checks (a pass without a vertex
// shader crashes inside the pass builder of the static shader, a pass without a pixel shader inside that of the implementation); the reconstruction keeps the pass data empty instead.
// D3DX (statically linked into the original): the "//asm" vertex programs go through our own assembler (ShaderAssembler.cpp, byte-identical to the
// original's D3DXAssembleShader); only the "//hlsl" vertex programs still need the original s207_r.dll's
// D3DXCompileShader at run time (shaderCompiler(), Direct3d9Support.cpp), reported once per plugin load as UNIMPLEMENTED.
//
// Improvement (GPU skinning): VertexShaderData::skinnedShaderFor builds the skinned variant of a vertex program (SkinningShaderRewriter),
// StaticShaderData::Pass remembers its VertexShaderData and texture coordinate set mask, and applyPass sets the skinned variant while a skinned draw
// is active (Direct3d9Skinning.cpp).  Without a skinned draw -- always, unless the engine's [ClientImprovements] gpuSkinning uses Recon_GetSkinningApi -- every
// call reaches Direct3D exactly as before.
//
// Improvement (shader cache; [ClientImprovements] shaderCache, Direct3d9ShaderBuild.cpp, ShaderCache.h): VertexShaderData::create
// takes the token stream of a vertex program from the cache when an earlier build had the same source, macros, profile, floating point state
// include files and compiler / assembler (the HLSL compile of the original dll, ~6 ms a program, and the assembler are skipped), and puts every build it makes
// there; the GPU skinning variants are kept in the cache's memory layer.  CreateVertexShader gets the same tokens either way.  With the key off the calls are
// v1.0's; the build steps are only timed (SWG_SHADER_STATS=1, the measurement).
//
// Improvement (anisotropic filtering): the stage builder hands the final sampler states of a stage to
// Anisotropic::adjustStage (Direct3d9Anisotropic.cpp) when [ClientImprovements] anisotropicFiltering is on and the device allows it; a stage of a depth
// tested pass with a mipmapped 2D texture and linear minification then samples with D3DTEXF_ANISOTROPIC (AnisotropicFiltering.h).  With the key off the
// builder computes and applies exactly the original's values.
#include "Direct3d9Internal.h"
#include "Direct3d9GraphicsData.h"
#include "CrcString.h"
#include "ShaderAssembler.h"
#include "ShaderBuildStatistics.h"
#include "ShaderCache.h"
#include "SkinningShaderRewriter.h"
#include "Direct3d9StateCache.h"          // the device call counters
#include "Direct3d9Timing.h"              // the breakdown timers (measurement only)
#include "Direct3d9HdrMeasure.h"          // the HDR measurement's census of the pixel programs (test switches only)

#include <cmath>
#include <cstdio>
#include <cstring>
#include <float.h>
#include <list>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../../shared/foundation/X87Precision.h"   // the software x87 control word of x64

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
        // (the offsets are EngineObjectLayout.h's -- the engine's classes -- and Direct3d9Engine.h's DataLayout -- the plugin's own --
        // which are the original's literals on x86, written next to every read below, and the x64 layout's on x64)
        template <class T> inline T field(const void *object, size_t offset) { return *reinterpret_cast<const T *>(static_cast<const char *>(object) + offset); }
        namespace PassLayout = EngineObjectLayout::ShaderImplementationPass;
        namespace SamplerLayout = EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler;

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

        inline bool twoSidedStencilSupported() { return ((caps.StencilCaps >> 8) & 1u) != 0; }

        // the engine program's file name (its PersistentCrcString, read through the CrcString interface), for the HDR measurement's census
        const char *programFileName(const void *engineProgram)
        {
            const CrcString *name = reinterpret_cast<const CrcString *>(static_cast<const char *>(engineProgram) +
                                                                         EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::fileName);
            return name->getString();
        }

        // ---- Direct3d9_PixelShaderProgramData -------------------------------------------------------------------------------------------------
        // 8 bytes, {vptr, IDirect3DPixelShader9 *}
        class PixelShaderProgramData : public ::ShaderImplementationPassPixelShaderProgramGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            // param: the engine's ShaderImplementation::Pass::PixelShaderProgram; its compiled pixel shader token stream is the pointer at +0x14
            // the original guards the creation with a function that always returns true
            explicit PixelShaderProgramData(const void *engineProgram) : m_pixelShader(nullptr)
            {
                // the pixel shader the implementation pass builder reads by offset (Direct3d9Engine.h DataLayout), on every architecture
                SWG_PORTABLE_LAYOUT(offsetof(PixelShaderProgramData, m_pixelShader) == DataLayout::pixelShaderProgramShader, "Direct3d9_PixelShaderProgramData layout");
                const DWORD *tokens = field<const DWORD *>(engineProgram, EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::exe);   // +0x14
                if (ShaderBuild::timing())                                           // the same call, measured
                {
                    const ShaderBuild::Timer timer;
                    const HRESULT measured = device->CreatePixelShader(tokens, &m_pixelShader);
                    ShaderBuild::notePixelShader(timer.ms());
                    if (FAILED(measured)) fatalHr("CreatePixelShader failed %d", measured);
                    if (HdrMeasure::active()) HdrMeasure::pixelShaderMade(tokens, m_pixelShader, programFileName(engineProgram));
                    if (Hdr::g_highlights) Hdr::pixelShaderMade(tokens, m_pixelShader, programFileName(engineProgram));
                    return;
                }
                const HRESULT hr = device->CreatePixelShader(tokens, &m_pixelShader);
                if (FAILED(hr)) fatalHr("CreatePixelShader failed %d", hr);
                // improvement (test switches only): the program's census -- its version and whether its output is saturated
                if (HdrMeasure::active()) HdrMeasure::pixelShaderMade(tokens, m_pixelShader, programFileName(engineProgram));
                // improvement (hdrHighlights, Direct3d9Hdr.h): the program is remembered for its saturated variant (one bool test otherwise)
                if (Hdr::g_highlights) Hdr::pixelShaderMade(tokens, m_pixelShader, programFileName(engineProgram));
            }
            ~PixelShaderProgramData() override
            {
                if (m_pixelShader && Hdr::g_highlights) Hdr::pixelShaderReleased(m_pixelShader);      // improvement (hdrHighlights): its variant goes with it
                if (m_pixelShader) m_pixelShader->Release();
            }
            IDirect3DPixelShader9 *pixelShader() const { return m_pixelShader; }
        private:
            IDirect3DPixelShader9 *m_pixelShader;      // +4
        };
        SWG_ORIGINAL_LAYOUT(sizeof(PixelShaderProgramData) == 8, "Direct3d9_PixelShaderProgramData is 8 bytes");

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
                const std::vector<const void *> &enginePasses = *field<const std::vector<const void *> *>(engineImplementation, EngineObjectLayout::ShaderImplementation::passes);   // +0xc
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
            static void buildPass(Pass &out, const void *enginePass)
            {
                out.alphaBlendEnable = field<uint8_t>(enginePass, PassLayout::alphaBlendEnable);   // +0x20
                out.renderStates.clear();
                out.renderStates.reserve(17u + (twoSidedStencilSupported() ? 5u : 0u));
                auto add = [&out](unsigned state, unsigned value) { out.renderStates.push_back(std::make_pair(state, value)); };
                auto boolean = [enginePass](size_t offset) { return field<uint8_t>(enginePass, offset) != 0 ? 1u : 0u; };
                auto index = [enginePass](size_t offset) { return field<int>(enginePass, offset); };

                add(D3DRS_SHADEMODE, lookup(kShadeMode, index(PassLayout::shadeMode)));                                       // +0x10
                add(D3DRS_DITHERENABLE, boolean(PassLayout::ditherEnable));                                                   // +0x18
                add(D3DRS_ZENABLE, boolean(PassLayout::zEnable));                                                             // +0x19
                add(D3DRS_ZWRITEENABLE, boolean(PassLayout::zWrite));                                                         // +0x1a
                add(D3DRS_ZFUNC, lookup(kCompare, index(PassLayout::zCompare)));                                              // +0x1c
                add(D3DRS_BLENDOP, lookup(kBlendOperation, index(PassLayout::alphaBlendOperation)));                          // +0x24
                add(D3DRS_SRCBLEND, lookup(kBlend, index(PassLayout::alphaBlendSource)));                                     // +0x28
                add(D3DRS_DESTBLEND, lookup(kBlend, index(PassLayout::alphaBlendDestination)));                               // +0x2c
                add(D3DRS_ALPHATESTENABLE, boolean(PassLayout::alphaTestEnable));                                             // +0x30
                add(D3DRS_ALPHAFUNC, lookup(kCompare, index(PassLayout::alphaTestFunction)));                                 // +0x38
                // the engine's write mask (+0x3c: bit 3 = A, 2 = R, 1 = G, 0 = B) -> D3DCOLORWRITEENABLE_* bits
                const uint8_t engineMask = field<uint8_t>(enginePass, PassLayout::writeEnable);
                out.colorWriteMask = 0;
                if (engineMask & 8) out.colorWriteMask |= 8;
                if (engineMask & 4) out.colorWriteMask |= 1;
                if (engineMask & 2) out.colorWriteMask |= 2;
                if (engineMask & 1) out.colorWriteMask |= 4;
                add(D3DRS_STENCILENABLE, boolean(PassLayout::stencilEnable));                                                 // +0x4c
                add(D3DRS_STENCILFUNC, lookup(kCompare, index(PassLayout::stencilCompareFunction)));                          // +0x54
                add(D3DRS_STENCILFAIL, lookup(kStencilOperation, index(PassLayout::stencilFailOperation)));                   // +0x60
                add(D3DRS_STENCILZFAIL, lookup(kStencilOperation, index(PassLayout::stencilZFailOperation)));                 // +0x5c
                add(D3DRS_STENCILPASS, lookup(kStencilOperation, index(PassLayout::stencilPassOperation)));                   // +0x58
                if (twoSidedStencilSupported())
                {
                    add(D3DRS_TWOSIDEDSTENCILMODE, boolean(PassLayout::stencilTwoSidedMode));                                 // +0x4d
                    add(D3DRS_CCW_STENCILFUNC, lookup(kCompare, index(PassLayout::stencilCounterClockwiseCompareFunction)));  // +0x64
                    add(D3DRS_CCW_STENCILFAIL, lookup(kStencilOperation, index(PassLayout::stencilCounterClockwiseFailOperation)));  // +0x70
                    add(D3DRS_CCW_STENCILZFAIL, lookup(kStencilOperation, index(PassLayout::stencilCounterClockwiseZFailOperation)));  // +0x6c
                    add(D3DRS_CCW_STENCILPASS, lookup(kStencilOperation, index(PassLayout::stencilCounterClockwisePassOperation)));  // +0x68
                }
                add(D3DRS_STENCILWRITEMASK, field<unsigned>(enginePass, PassLayout::stencilWriteMask));                                // +0x74
                add(D3DRS_STENCILMASK, field<unsigned>(enginePass, PassLayout::stencilMask));                                          // +0x78

                // pass.m_pixelShader (+0xc) -> m_program (+0) -> m_graphicsData (+0x18, Direct3d9_PixelShaderProgramData) -> IDirect3DPixelShader9 (+4)
                out.pixelShader = nullptr;
                if (const void *pixelShader = field<const void *>(enginePass, PassLayout::pixelShader))
                    if (const void *program = field<const void *>(pixelShader, EngineObjectLayout::ShaderImplementationPassPixelShader::program))
                        if (const void *data = field<const void *>(program, EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::graphicsData))
                            out.pixelShader = field<IDirect3DPixelShader9 *>(data, DataLayout::pixelShaderProgramShader);
            }

            // the render state cache check of every {state, value} pair is the inlined `if (cache[s] != v) { cache[s] = v; SetRenderState; Fatal }`
            static void applyPass(const Pass &pass)
            {
                const Timing::Scope timing(RenderTimingApi::P_implementationPass);   // measurement only
                passAlphaBlendEnable = pass.alphaBlendEnable;
                passColorWriteMask = pass.colorWriteMask;
                for (size_t i = 0; i < pass.renderStates.size(); ++i)
                    setRenderStateCached(pass.renderStates[i].first, pass.renderStates[i].second);
                // improvement (hdrHighlights, Direct3d9Hdr.h): the device may hold the saturated variant of this program -- the draw decides which
                void *held = currentPixelShader;
                if (Hdr::g_variants) held = Hdr::originalOf(held);
                if (static_cast<void *>(pass.pixelShader) != held)
                {
                    currentPixelShader = pass.pixelShader;
                    StateCache::count(RenderStatisticsApi::C_pixelShader);                  // a count only
                    const Timing::Scope deviceTiming(RenderTimingApi::P_deviceSetPixelShader);   // measurement only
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

        // ---- improvement (no original counterpart): the shader cache's view of the include files --------------------------------------------------
        // A cache entry records every file its build asked the include handler for; before the entry is used, the handler is asked for them again and their
        // contents must be the same (a patched .inc makes the entry stale: the program is built again).  While the include cache holds the files (the engine
        // owns the window) its buffers live until removeShaderIncludeCache, so the SHA-256 of a buffer is computed once, and an entry checked in
        // this include cache generation (ShaderBuild::includeGeneration) is not checked again.
        const uint32_t kAbsentInclude = 0xffffffffu;           // the record of a file the handler did not find
        std::map<const void *, std::pair<unsigned, ShaderCache::Digest>> *s_includeDigests = nullptr;

        bool includeBuffersStable() { return engineOwnsWindow && s_includeCache; }

        ShaderCache::Digest includeDigest(const void *data, unsigned bytes)
        {
            if (!includeBuffersStable())
                return ShaderCache::sha256(data, bytes);
            if (!s_includeDigests)
                s_includeDigests = new std::map<const void *, std::pair<unsigned, ShaderCache::Digest>>();
            std::map<const void *, std::pair<unsigned, ShaderCache::Digest>>::iterator found = s_includeDigests->find(data);
            if (found != s_includeDigests->end() && found->second.first == bytes)
                return found->second.second;
            const ShaderCache::Digest digest = ShaderCache::sha256(data, bytes);
            (*s_includeDigests)[data] = std::make_pair(bytes, digest);
            return digest;
        }

        // the plugin's handler (the same files, the same include cache), and what the build asked it for
        struct RecordingIncludeHandler : public IncludeHandler
        {
            std::vector<ShaderCache::IncludeRecord> records;
            HRESULT STDMETHODCALLTYPE Open(unsigned includeType, const char *fileName, const void *parentData, const void **data, unsigned *bytes) override
            {
                const HRESULT hr = IncludeHandler::Open(includeType, fileName, parentData, data, bytes);
                ShaderCache::IncludeRecord record;
                record.name = fileName ? fileName : "";
                record.type = includeType;
                if (hr == 0)
                {
                    record.length = *bytes;
                    record.digest = includeDigest(*data, *bytes);
                }
                else
                    record.length = kAbsentInclude;
                records.push_back(record);
                return hr;
            }
        };

        bool includesMatch(const ShaderCache::Entry &entry, IncludeHandler &include)
        {
            for (size_t i = 0; i < entry.includes.size(); ++i)
            {
                const ShaderCache::IncludeRecord &record = entry.includes[i];
                const void *data = nullptr;
                unsigned bytes = 0;
                const HRESULT hr = include.Open(record.type, record.name.c_str(), nullptr, &data, &bytes);
                if (record.length == kAbsentInclude)
                {
                    if (hr == 0)
                    {
                        include.Close(data);
                        return false;                                  // a file that was not there is there now
                    }
                    continue;
                }
                if (hr != 0)
                    return false;
                const bool same = bytes == record.length && includeDigest(data, bytes) == record.digest;
                include.Close(data);
                if (!same)
                    return false;
            }
            return true;
        }

        // The GPU skinning variants stay in the memory layer only: reading one from disk (~0.3 ms) costs more than rewriting it
        // (~0.17 ms); the vertex programs go to disk (an "//asm" program takes ~1 ms to assemble, an "//hlsl" one ~6 ms to compile, an entry ~0.15 ms to read).
        bool memoryOnly(uint32_t kind) { return kind == ShaderCache::kSkinnedVertexProgram; }

        // the token stream of `key` when the cache has an entry of the kind whose include files are the current ones (false: build it)
        bool cachedTokens(ShaderCache::Store &cache, const ShaderCache::Digest &key, uint32_t kind, IncludeHandler &include, std::vector<uint32_t> &tokens, bool &fromDisk,
                          std::string *note)
        {
            std::shared_ptr<const ShaderCache::Entry> entry;
            uint64_t verified = 0;
            const ShaderCache::Store::Found found = memoryOnly(kind) ? cache.findMemory(key, entry, &verified) : cache.find(key, entry, &verified);
            if (found == ShaderCache::Store::kNone || !entry)
                return false;
            const uint64_t generation = includeBuffersStable() ? ShaderBuild::includeGeneration() : 0;
            const bool checked = generation != 0 && verified == generation;
            if (entry->kind != kind || (entry->tokens.empty() && kind != ShaderCache::kSkinnedVertexProgram) || (!checked && !includesMatch(*entry, include)))
            {
                cache.forget(key);
                ++ShaderBuild::statistics().staleEntries;
                return false;
            }
            if (generation != 0 && !checked)
                cache.markVerified(key, generation);
            tokens = entry->tokens;
            if (note)
                *note = entry->note;
            fromDisk = found == ShaderCache::Store::kDisk;
            return true;
        }

        // a build's result into the cache (memory now, disk by the cache's writer)
        void storeEntry(ShaderCache::Store &cache, const ShaderCache::Digest &key, uint32_t kind, const std::vector<ShaderCache::IncludeRecord> &includes,
                        const uint32_t *tokens, size_t count, const std::string &note)
        {
            ShaderCache::Entry entry;
            entry.kind = kind;
            entry.includes = includes;
            if (tokens && count)
                entry.tokens.assign(tokens, tokens + count);
            entry.note = note;
            if (!entry.tokens.empty() && !ShaderCache::plausibleShaderTokens(entry.tokens.data(), entry.tokens.size(), true))
                return;                                                // not what a vertex shader creation takes: not kept
            if (memoryOnly(kind))
                cache.putMemory(key, entry);
            else
                cache.put(key, entry);
            if (includeBuffersStable())
                cache.markVerified(key, ShaderBuild::includeGeneration());   // its include files are the ones the build just read
        }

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

        // skips to the end of the line; a backslash continues the line (it and a following CR LF are skipped)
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

        // the original tests the character with the CRT's ctype mask 0x157 in the "C" locale: printable
        inline bool tagCharacterOk(unsigned c) { return c >= 0x20 && c <= 0x7e; }

        // ---- Direct3d9_VertexShaderData -----------------------------------------------------------------------------------------------
        class VertexShaderData : public ::ShaderImplementationPassVertexShaderGraphicsData
        {
        public:
            SWG_ENGINE_ALLOCATED
            explicit VertexShaderData(const void *engineVertexShader)
                : m_engine(engineVertexShader), m_hlsl(false), m_source(nullptr), m_sourceLength(0), m_tags(nullptr), m_byMask(nullptr), m_default(nullptr),
                  m_skinned(nullptr)
            {
                const char *cursor = field<const char *>(engineVertexShader, EngineObjectLayout::ShaderImplementationPassVertexShader::text);   // +0x14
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
                // the skinned variants (none unless GPU skinning was used)
                if (m_skinned)
                {
                    for (std::map<uint64_t, IDirect3DVertexShader9 *>::iterator it = m_skinned->begin(); it != m_skinned->end(); ++it)
                        if (it->second)
                            it->second->Release();
                    delete m_skinned;
                    m_skinned = nullptr;
                }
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

            // Improvement (no original counterpart): the variant of shaderFor(mask) that skins its position / normal / dot3 inputs with the bone palette
            // (SkinningShaderRewriter); NULL when the program can not be rewritten (cached, reported once).  Built from the compiled tokens of the plain shader.
            IDirect3DVertexShader9 *skinnedShaderFor(unsigned mask, unsigned layoutKey)
            {
                if (!m_skinned)
                    m_skinned = new std::map<uint64_t, IDirect3DVertexShader9 *>();
                const uint64_t key = (static_cast<uint64_t>(mask) << 32) | layoutKey;
                std::map<uint64_t, IDirect3DVertexShader9 *>::iterator found = m_skinned->find(key);
                if (found != m_skinned->end())
                    return found->second;
                IDirect3DVertexShader9 *result = nullptr;
                std::string reason;
                if (IDirect3DVertexShader9 *plain = shaderFor(mask))
                {
                    const bool measured = ShaderBuild::timing();                    // measurement
                    const ShaderBuild::Timer rewriteTimer(measured);
                    double rewriteMs = 0.0;
                    double createMs = 0.0;
                    bool fromCache = false;
                    UINT bytes = 0;
                    if (SUCCEEDED(plain->GetFunction(nullptr, &bytes)) && bytes >= 8 && (bytes % 4) == 0)
                    {
                        std::vector<uint32_t> tokens(bytes / 4);
                        if (SUCCEEDED(plain->GetFunction(tokens.data(), &bytes)))
                        {
                            std::vector<uint32_t> skinned;
                            bool rewritten = false;
                            // a variant (or the rewriter's refusal) this process made before comes from the cache's memory layer (a scene change makes
                            // the engine's vertex shaders again): keyed on this plugin's file (the rewriter), the plain program's tokens, the layout, the palette
                            ShaderCache::Store *const cache = ShaderBuild::store();
                            const ShaderCache::Digest *const identity = cache ? ShaderBuild::pluginIdentity() : nullptr;
                            ShaderCache::Digest cacheKey;
                            bool cached = false;
                            if (identity)
                            {
                                cacheKey = ShaderBuild::skinnedKey(identity, tokens.data(), tokens.size(), layoutKey, skinningPaletteBase, skinningPaletteBones);
                                bool fromDisk = false;
                                IncludeHandler noIncludes;
                                cached = cachedTokens(*cache, cacheKey, ShaderCache::kSkinnedVertexProgram, noIncludes, skinned, fromDisk, &reason);
                                rewritten = cached && !skinned.empty();
                            }
                            if (!cached)
                            {
                                const SkinningShaderRewriter::Layout layout = SkinningShaderRewriter::decodeLayoutKey(layoutKey, skinningPaletteBase, skinningPaletteBones);
                                rewritten = SkinningShaderRewriter::rewrite(tokens.data(), tokens.size(), layout, skinned, reason);
                                if (identity)
                                    storeEntry(*cache, cacheKey, ShaderCache::kSkinnedVertexProgram, std::vector<ShaderCache::IncludeRecord>(),
                                               rewritten ? skinned.data() : nullptr, rewritten ? skinned.size() : 0, rewritten ? std::string() : reason);
                            }
                            fromCache = cached;
                            rewriteMs = rewriteTimer.ms();
                            if (rewritten)
                            {
                                const ShaderBuild::Timer createTimer(measured);
                                const HRESULT hr = device->CreateVertexShader(reinterpret_cast<const DWORD *>(skinned.data()), &result);
                                createMs = createTimer.ms();
                                if (FAILED(hr))
                                {
                                    result = nullptr;
                                    char text[64];
                                    std::snprintf(text, sizeof(text), "CreateVertexShader failed %08x", static_cast<unsigned>(hr));
                                    reason = text;
                                }
                            }
                        }
                        else
                            reason = "GetFunction failed";
                    }
                    else
                        reason = "GetFunction failed";
                    if (measured)
                        ShaderBuild::noteSkinnedVariant(fileName(), layoutKey, !fromCache, fromCache ? 0.0 : rewriteMs, fromCache ? rewriteMs : 0.0, 0.0, createMs);
                }
                else
                    reason = "no plain shader";
                noteSkinnedVariant(result != nullptr);
                if (!result && svc.reportPrintf)
                    svc.reportPrintf("GPU skinning refused for vertex program %s (layout %03x): %s; its primitives stay on the CPU\n", fileName(), layoutKey,
                                     reason.c_str());
                m_skinned->insert(std::make_pair(key, result));
                return result;
            }

            const char *programName() const { return fileName(); }                    // GPU skinning diagnostics

        private:
            const char *fileName() const
            {
                return reinterpret_cast<const CrcString *>(static_cast<const char *>(m_engine) + EngineObjectLayout::ShaderImplementationPassVertexShader::fileName)->getString();      // engine vertex shader +4 = PersistentCrcString
            }

            IDirect3DVertexShader9 *create(unsigned mask)
            {
                s_macros.clear();
                const char *profile = shaderCapability < 0x200 ? "vs_1_1" : "vs_2_0";
                std::list<std::string> strings;            // owns the macro names / definitions until the compiler returned
                auto keep = [&strings](const std::string &s) -> const char * { strings.push_back(s); return strings.back().c_str(); };
                IBlob *code = nullptr;
                IncludeHandler include;
                const bool measured = ShaderBuild::timing();        // SWG_SHADER_STATS=1 or the cache in use: the steps are timed
                double compileMs = 0.0, lookupMs = 0.0, storeMs = 0.0;
                bool hlslDuplicate = false;
                ShaderCache::Store *cache = nullptr;                 // the shader cache (NULL: the v1.0 path)
                ShaderBuild::Source hlslSource = ShaderBuild::kCompiled;
                std::vector<uint32_t> cachedFunction;               // an HLSL program's token stream from the cache (then code stays NULL)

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
                    // with [ClientImprovements] shaderCache the token stream of an earlier build of the same program (the same source, macros, profile,
                    // include files, assembler) comes from the cache; without it (cache NULL) the calls are v1.0's, measured with SWG_SHADER_STATS=1
                    cache = ShaderBuild::store();
                    const ShaderBuild::Timer identityTimer(cache != nullptr);           // the plugin file's SHA-256: once per process, counted as lookup time
                    const ShaderCache::Digest *const identity = cache ? ShaderBuild::pluginIdentity() : nullptr;
                    lookupMs = identityTimer.ms();
                    bool duplicate = false;
                    std::vector<uint32_t> tokens;
                    ShaderBuild::Source source = ShaderBuild::kAssembled;
                    ShaderCache::Digest key;
                    if (identity)
                    {
                        const ShaderBuild::Timer lookupTimer;
                        key = ShaderBuild::programKey(identity, ShaderCache::kAssembledVertexProgram, m_source, m_sourceLength, s_macros, profile, nullptr);
                        bool fromDisk = false;
                        if (cachedTokens(*cache, key, ShaderCache::kAssembledVertexProgram, include, tokens, fromDisk, nullptr))
                            source = fromDisk ? ShaderBuild::kFromDisk : ShaderBuild::kFromMemory;
                        lookupMs += lookupTimer.ms();
                    }
                    else if (ShaderBuild::verbose())
                        duplicate = ShaderBuild::noteBuilt(ShaderBuild::programKey(nullptr, ShaderCache::kAssembledVertexProgram, m_source, m_sourceLength, s_macros,
                                                                                   profile, nullptr));
                    double buildMs = 0.0;
                    if (source == ShaderBuild::kAssembled)
                    {
                        RecordingIncludeHandler recording;                   // the include files the build reads, for the cache entry
                        ShaderAssembler::Include *const handler = identity ? static_cast<ShaderAssembler::Include *>(&recording) : &include;
                        const ShaderBuild::Timer buildTimer(measured);
                        const HRESULT hr = ShaderAssembler::assemble(m_source, m_sourceLength, &macros[0], handler, 0, tokens, nullptr);
                        buildMs = buildTimer.ms();
                        if (FAILED(hr))
                        {
                            svc.fatal("Could not compile shader %s %d", fileName(), static_cast<unsigned>(hr) & 0xffffu);
                            return nullptr;
                        }
                        if (identity)
                        {
                            const ShaderBuild::Timer storeTimer;
                            storeEntry(*cache, key, ShaderCache::kAssembledVertexProgram, recording.records, tokens.data(), tokens.size(), std::string());
                            storeMs = storeTimer.ms();
                        }
                    }
                    IDirect3DVertexShader9 *assembled = nullptr;
                    const ShaderBuild::Timer createTimer(measured);
                    const HRESULT created = device->CreateVertexShader(reinterpret_cast<const DWORD *>(tokens.data()), &assembled);
                    if (measured)
                        ShaderBuild::noteVertexProgram(fileName(), mask, source, buildMs, lookupMs, storeMs, createTimer.ms(), duplicate);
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
                    // the cache (keyed on the compiler's file, the floating point control state, the source, the macros, the profile)
                    cache = ShaderBuild::store();
                    const ShaderBuild::Timer identityTimer(cache != nullptr);           // the compiler file's SHA-256: once per process, counted as lookup time
                    // the compiler is the helper process; the cache keys on the file of the original dll it loads (the x86 identity of the same file).
                    // With [ClientImprovements] hlslInProcess it is a 64-bit dll in this process, and the cache keys on that dll's file.
                    const ShaderCache::Digest *const identity = !cache ? nullptr
                                                                : shaderCompilerInProcess() ? ShaderBuild::compilerIdentityInProcess(shaderCompilerFile())
                                                                : ShaderBuild::compilerIdentityForFile(shaderCompilerFile());
                    lookupMs = identityTimer.ms();
                    ShaderCache::Digest key;
                    if (identity)
                    {
                        const ShaderBuild::Timer lookupTimer;
                        key = ShaderBuild::programKey(identity, ShaderCache::kCompiledVertexProgram, m_source, m_sourceLength, s_macros, profile, "main");
                        bool fromDisk = false;
                        if (cachedTokens(*cache, key, ShaderCache::kCompiledVertexProgram, include, cachedFunction, fromDisk, nullptr))
                        {
                            hlslSource = fromDisk ? ShaderBuild::kFromDisk : ShaderBuild::kFromMemory;
                            _clearfp();                               // what the compile leaves behind on the v1.0 path: no pending x87 exception
                        }
                        lookupMs += lookupTimer.ms();
                    }
                    else if (ShaderBuild::verbose())                                           // measurement (SWG_SHADER_STATS=1)
                        hlslDuplicate = ShaderBuild::noteBuilt(ShaderBuild::programKey(nullptr, ShaderCache::kCompiledVertexProgram, m_source, m_sourceLength, s_macros,
                                                                                       profile, "main"));
                    if (hlslSource == ShaderBuild::kCompiled)
                    {
                        RecordingIncludeHandler recording;                   // the include files the compiler reads, for the cache entry
                        ShaderAssembler::Include *const handler = identity ? static_cast<ShaderAssembler::Include *>(&recording) : &include;
                        IBlob *errors = nullptr;
                        const ShaderBuild::Timer compileTimer(measured);
                        const HRESULT hr = compiler->compile(m_source, m_sourceLength, &s_macros[0], handler, "main", profile, 0,
                                                                reinterpret_cast<void **>(&code), reinterpret_cast<void **>(&errors), nullptr);
                        _clearfp();                                   // the original clears the x87 status (_clearfp: fnstsw / fnclex) right after D3DXCompileShader
                        compileMs = compileTimer.ms();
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
                        if (identity)
                        {
                            const ShaderBuild::Timer storeTimer;
                            storeEntry(*cache, key, ShaderCache::kCompiledVertexProgram, recording.records, static_cast<const uint32_t *>(code->GetBufferPointer()),
                                       code->GetBufferSize() / 4, std::string());
                            storeMs = storeTimer.ms();
                        }
                    }
                }

                IDirect3DVertexShader9 *result = nullptr;
                const ShaderBuild::Timer createTimer(measured);
                const DWORD *const function = code ? static_cast<const DWORD *>(code->GetBufferPointer()) : reinterpret_cast<const DWORD *>(cachedFunction.data());
                const HRESULT hr = device->CreateVertexShader(function, &result);
                if (measured)
                    ShaderBuild::noteVertexProgram(fileName(), mask, hlslSource, compileMs, lookupMs, storeMs, createTimer.ms(), hlslDuplicate);
                if (FAILED(hr))
                    fatalHr("CreateVertexShader failed %d", hr);
                if (code)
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
                if (shaderCompilerInProcess())                    // [ClientImprovements] hlslInProcess: its own log line says which compiler (Direct3d9Support.cpp)
                    return;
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
            std::map<uint64_t, IDirect3DVertexShader9 *> *m_skinned;         // (mask << 32 | layout key) -> skinned variant (NULL: refused); no original field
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
                // GPU skinning (no original fields): where vertexShader came from, for its skinned variants
                VertexShaderData *vertexShaderData = nullptr;
                unsigned vertexShaderMask = 0;
            };

            explicit StaticShaderData(const void *engineStaticShader)
            {
                // StaticShader+8 = ShaderTemplate, +0x18 = ShaderEffect, +0x14 = ShaderImplementation
                m_implementation = field<const void *>(field<const void *>(field<const void *>(engineStaticShader, EngineObjectLayout::Shader::shaderTemplate),
                                                                           EngineObjectLayout::StaticShaderTemplate::effect),
                                                       EngineObjectLayout::ShaderEffect::implementation);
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
                                return field<IDirect3DBaseTexture9 *>(textureData, DataLayout::textureD3dTexture);   // Direct3d9_TextureData+8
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
                static_cast<ShaderImplementationData *>(field<::ShaderImplementationGraphicsData *>(m_implementation, EngineObjectLayout::ShaderImplementation::graphicsData))->select(pass);   // +4
                s_lastResult = applyPass(m_passes[static_cast<size_t>(pass)]);
                return s_lastResult;
            }

            // Improvement (no original counterpart): every pass has a vertex program whose skinned variant for the layout could be built
            bool supportsSkinning(unsigned layoutKey)
            {
                for (size_t i = 0; i < m_skinnable.size(); ++i)
                    if (m_skinnable[i].first == layoutKey)
                        return m_skinnable[i].second;
                bool supported = !m_passes.empty();
                for (size_t p = 0; p < m_passes.size() && supported; ++p)
                    supported = m_passes[p].vertexShaderData && m_passes[p].vertexShaderData->skinnedShaderFor(m_passes[p].vertexShaderMask, layoutKey) != nullptr;
                m_skinnable.push_back(std::make_pair(layoutKey, supported));
                return supported;
            }

            // the vertex shader a pass draws with -- its skinned variant while a skinned draw is active (applyPass, and Direct3d9Skinning.cpp when a
            // skinned draw begins or ends with this pass selected)
            static IDirect3DVertexShader9 *effectiveVertexShader(const Pass &pass)
            {
                if (skinningActive && pass.vertexShaderData)
                {
                    if (IDirect3DVertexShader9 *skinned = pass.vertexShaderData->skinnedShaderFor(pass.vertexShaderMask, skinningLayoutKey))
                        return skinned;
                    noteSkinningMiss(pass.vertexShaderData->programName());
                }
                else if (skinningActive)
                    noteSkinningMiss(nullptr);
                return pass.vertexShader;
            }
            IDirect3DVertexShader9 *effectiveVertexShaderOfPass(int pass) const
            {
                return (pass >= 0 && static_cast<size_t>(pass) < m_passes.size()) ? effectiveVertexShader(m_passes[static_cast<size_t>(pass)]) : nullptr;
            }
            bool passHasSkinnedVertexShader(int pass, unsigned layoutKey) const
            {
                if (pass < 0 || static_cast<size_t>(pass) >= m_passes.size())
                    return false;
                const Pass &p = m_passes[static_cast<size_t>(pass)];
                return p.vertexShaderData && p.vertexShaderData->skinnedShaderFor(p.vertexShaderMask, layoutKey) != nullptr;
            }

        private:
            void rebuildPasses(const void *shader)
            {
                m_skinnable.clear();
                const std::vector<const void *> &enginePasses = *field<const std::vector<const void *> *>(m_implementation, EngineObjectLayout::ShaderImplementation::passes);   // +0xc
                m_passes.resize(enginePasses.size());
                for (size_t i = 0; i < m_passes.size(); ++i)
                    buildPass(m_passes[i], shader, enginePasses[i]);
            }

            static void buildPass(Pass &out, const void *shader, const void *enginePass)
            {
                // the texture coordinate sets the pass' vertex shader wants, 3 bits each
                VertexShaderData *vertexShader = nullptr;
                if (const void *engineVertexShader = field<const void *>(enginePass, PassLayout::vertexShader))   // +4
                    vertexShader = static_cast<VertexShaderData *>(field<::ShaderImplementationPassVertexShaderGraphicsData *>(engineVertexShader,
                                                                                                                              EngineObjectLayout::ShaderImplementationPassVertexShader::graphicsData));   // +0x1c
                unsigned mask = 0;
                if (vertexShader)
                {
                    if (const std::vector<unsigned> *tags = vertexShader->tags())
                    {
                        for (size_t i = 0; i < tags->size(); ++i)
                        {
                            unsigned char set = 0;
                            unsigned char value = 0;
                            if (svc.shaderGetTextureCoordinateSet(SWG_THIS_ARG(shader), (*tags)[i], &set))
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
                out.vertexShaderData = vertexShader;
                out.vertexShaderMask = mask;

                if (field<unsigned>(enginePass, PassLayout::materialTag) == 0)
                    out.materialPresent = 0;
                else
                {
                    alignas(16) unsigned char buffer[0x44];
                    const float *m = reinterpret_cast<const float *>(buffer);
                    svc.materialConstruct(SWG_THIS_ARG(buffer));
                    const bool found = svc.shaderGetMaterial(SWG_THIS_ARG(shader), field<unsigned>(enginePass, PassLayout::materialTag), buffer);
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
                    svc.materialDestruct(SWG_THIS_ARG(buffer));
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
                if (field<unsigned>(enginePass, PassLayout::textureFactorTag) != 0)
                {
                    unsigned long factor = 0;
                    if (svc.shaderGetTextureFactor(SWG_THIS_ARG(shader), field<unsigned>(enginePass, PassLayout::textureFactorTag), &factor))
                    {
                        color(&out.textureFactor[0], factor);
                        out.textureFactorPresent = 1;
                    }
                }
                if (field<unsigned>(enginePass, PassLayout::textureFactorTag2) != 0)
                {
                    if (field<unsigned>(enginePass, PassLayout::textureFactorTag) == 0)
                        svc.warning("Shader has textureFactor2 but no textureFactor");
                    unsigned long factor = 0;
                    if (svc.shaderGetTextureFactor(SWG_THIS_ARG(shader), field<unsigned>(enginePass, PassLayout::textureFactorTag2), &factor))
                    {
                        color(&out.textureFactor[4], factor);
                        out.textureFactorPresent = 1;
                    }
                }

                if (field<unsigned>(enginePass, PassLayout::textureScrollTag) == 0)
                    out.textureScroll = 0;
                else
                {
                    float scroll[4] = {};
                    const bool found = svc.shaderGetTextureScroll(SWG_THIS_ARG(shader), field<unsigned>(enginePass, PassLayout::textureScrollTag), scroll);
                    out.textureScroll = 1;
                    for (int i = 0; i < 4; ++i)
                        out.scroll[i] = found ? scroll[i] : 0.0f;
                }

                if (field<uint8_t>(enginePass, PassLayout::alphaTestEnable) == 0)
                    out.alphaTest = 0;
                else
                {
                    out.alphaTest = 1;
                    const unsigned tag = field<unsigned>(enginePass, PassLayout::alphaTestReferenceValueTag);
                    if (tag == 0x41323535u) out.alphaReference = 255;                           // 'A255'
                    else if (tag == 0x41313238u) out.alphaReference = 128;                      // 'A128'
                    else if (tag == 0x41303031u) out.alphaReference = 1;                        // 'A001'
                    else if (tag == 0x41303030u) out.alphaReference = 0;                        // 'A000'
                    else if (!svc.shaderGetAlphaTestReferenceValue(SWG_THIS_ARG(shader), tag, &out.alphaReference))
                        out.alphaReference = 1;
                }

                if (field<uint8_t>(enginePass, PassLayout::stencilEnable) == 0)
                    out.stencil = 0;
                else
                {
                    unsigned long reference = out.stencilReference;
                    if (svc.shaderGetStencilReferenceValue(SWG_THIS_ARG(shader), field<unsigned>(enginePass, PassLayout::stencilReferenceValueTag), &reference))
                    {
                        out.stencilReference = static_cast<unsigned>(reference);
                        out.stencil = 1;
                    }
                }

                out.precalculatedVertexLighting = svc.shaderContainsPrecalculatedVertexLighting(SWG_THIS_ARG(shader)) ? 1 : 0;
                out.fogMode = field<int>(enginePass, PassLayout::fogMode);

                // one stage per texture sampler index of the pass' pixel shader
                const void *pixelShader = field<const void *>(enginePass, PassLayout::pixelShader);
                if (!pixelShader)
                {
                    out.stages.clear();
                    return;
                }
                const size_t wanted = static_cast<size_t>(field<int>(pixelShader, EngineObjectLayout::ShaderImplementationPassPixelShader::maxTextureSampler) + 1);
                out.stages.resize(wanted);
                if (const std::vector<const void *> *samplers = field<const std::vector<const void *> *>(pixelShader, EngineObjectLayout::ShaderImplementationPassPixelShader::textureSamplers))
                {
                    const bool depthTest = field<uint8_t>(enginePass, PassLayout::zEnable) != 0;     // ShaderImplementation::Pass::m_zEnable (read only by the improved path)
                    for (size_t i = 0; i < samplers->size(); ++i)
                    {
                        const void *sampler = (*samplers)[i];
                        const size_t unit = static_cast<size_t>(field<int>(sampler, SamplerLayout::textureIndex));
                        if (unit < out.stages.size())
                            buildStage(out.stages[unit], shader, sampler, depthTest);
                    }
                }
            }

            // one texture sampler of the pixel shader: texture reference and the sampler state list
            // (improvement: `depthTest` is the pass' depth test; the original has no such parameter and nothing below reads it while
            // Anisotropic::level is 0)
            static void buildStage(Stage &stage, const void *shader, const void *sampler, bool depthTest)
            {
                const unsigned tag = field<unsigned>(sampler, SamplerLayout::textureTag);
                if (tag == 0)
                {
                    stage.used = 0;
                    stage.textureSlot = nullptr;
                    return;
                }
                // StaticShaderTemplate::TextureData
                struct TextureData
                {
                    uint8_t placeholder;
                    uint8_t pad[3];
                    int addressU, addressV, addressW, mipFilter, minificationFilter, magnificationFilter;
                    unsigned maxAnisotropy;
                    const void *texture;
                } textureData;
                SWG_ORIGINAL_LAYOUT(sizeof(TextureData) == 0x24, "TextureData is 9 dwords");
                // the engine's StaticShaderTemplate::TextureData asserts the same values (StaticShaderTemplate.h)
                SWG_PORTABLE_LAYOUT(sizeof(TextureData) == EngineObjectLayout::StaticShaderTemplateTextureData::size &&
                                    offsetof(TextureData, addressU) == EngineObjectLayout::StaticShaderTemplateTextureData::addressU &&
                                    offsetof(TextureData, maxAnisotropy) == EngineObjectLayout::StaticShaderTemplateTextureData::maxAnisotropy &&
                                    offsetof(TextureData, texture) == EngineObjectLayout::StaticShaderTemplateTextureData::texture,
                                    "StaticShaderTemplate::TextureData as the plugin reads it");
                std::memset(&textureData, 0, sizeof(textureData));
                if (!svc.shaderGetTextureData(SWG_THIS_ARG(shader), tag, &textureData))
                {
                    textureData.placeholder = 0;
                    textureData.addressU = 0;
                    textureData.addressV = 0;
                    textureData.addressW = 0;
                    textureData.mipFilter = 2;
                    textureData.minificationFilter = 2;
                    textureData.magnificationFilter = 2;
                    textureData.maxAnisotropy = 1;
                    textureData.texture = nullptr;
                }
                if (isGlobalTextureTag(tag))
                {
                    stage.used = 0;
                    stage.textureSlot = reinterpret_cast<void *const *>(findGlobalTextureSlot(tag));
                }
                else
                {
                    stage.used = textureData.placeholder;
                    stage.textureSlot = textureData.texture ? reinterpret_cast<void *const *>(static_cast<const char *>(textureData.texture) + EngineObjectLayout::Texture::graphicsData) : nullptr;
                }
                stage.samplerStates.clear();
                stage.samplerStates.reserve(7);

                const int addressU = textureData.addressU == 5 ? field<int>(sampler, SamplerLayout::textureAddressU) : textureData.addressU;
                const int addressV = textureData.addressV == 5 ? field<int>(sampler, SamplerLayout::textureAddressV) : textureData.addressV;
                const int addressW = textureData.addressW == 5 ? field<int>(sampler, SamplerLayout::textureAddressW) : textureData.addressW;
                const int mipFilter = textureData.mipFilter == 6 ? field<int>(sampler, SamplerLayout::textureMipFilter) : textureData.mipFilter;
                const int minFilter = textureData.minificationFilter == 6 ? field<int>(sampler, SamplerLayout::textureMinificationFilter) : textureData.minificationFilter;
                const int magFilter = textureData.magnificationFilter == 6 ? field<int>(sampler, SamplerLayout::textureMagnificationFilter) : textureData.magnificationFilter;
                unsigned anisotropy = static_cast<unsigned>(caps.MaxAnisotropy);
                if (textureData.maxAnisotropy == 0)
                    anisotropy = 1;
                else if (textureData.maxAnisotropy <= anisotropy)
                    anisotropy = textureData.maxAnisotropy;
                stage.samplerStates.push_back(std::make_pair(10u, anisotropy));                            // D3DSAMP_MAXANISOTROPY
                stage.samplerStates.push_back(std::make_pair(1u, lookup(kTextureAddress, addressU)));      // ADDRESSU
                stage.samplerStates.push_back(std::make_pair(2u, lookup(kTextureAddress, addressV)));      // ADDRESSV
                stage.samplerStates.push_back(std::make_pair(3u, lookup(kTextureAddress, addressW)));      // ADDRESSW
                stage.samplerStates.push_back(std::make_pair(7u, lookup(kTextureFilter, mipFilter)));      // MIPFILTER
                stage.samplerStates.push_back(std::make_pair(6u, lookup(kTextureFilter, minFilter)));      // MINFILTER
                stage.samplerStates.push_back(std::make_pair(5u, lookup(kTextureFilter, magFilter)));      // MAGFILTER

                // Improvement ([ClientImprovements] anisotropicFiltering): the stages of 3D world surfaces get anisotropic
                // minification (AnisotropicFiltering.h).  The one place where texture data becomes sampler states, so every later comparison (applyStage's
                // sampler cache) sees the final values.  Level 0 (the key off): this block does not run.
                if (Anisotropic::level != 0)
                {
                    AnisotropicFiltering::Stage facts;
                    facts.tag = tag;
                    facts.globalTexture = isGlobalTextureTag(tag);
                    facts.hasTexture = textureData.texture != nullptr;
                    if (textureData.texture)
                    {
                        facts.cubeMap = field<uint8_t>(textureData.texture, EngineObjectLayout::Texture::cube) != 0;              // Texture+0x15
                        facts.renderTarget = field<uint8_t>(textureData.texture, EngineObjectLayout::Texture::renderTarget) != 0;         // Texture+0x14
                        facts.mipmapLevels = field<int>(textureData.texture, EngineObjectLayout::Texture::mipmapLevelCount);                  // Texture+0x20
                    }
                    facts.depthTest = depthTest;
                    facts.mipFilter = lookup(kTextureFilter, mipFilter);
                    facts.minFilter = lookup(kTextureFilter, minFilter);
                    facts.dataMaxAnisotropy = textureData.maxAnisotropy;
                    Anisotropic::adjustStage(stage.samplerStates, facts);
                }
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
                setTextureStage(unit, textureData, textureData ? field<IDirect3DBaseTexture9 *>(textureData, DataLayout::textureD3dTexture) : nullptr);
                for (size_t i = 0; i < stage.samplerStates.size(); ++i)
                {
                    const unsigned type = stage.samplerStates[i].first;
                    const unsigned value = stage.samplerStates[i].second;
                    if (samplerCache[unit][type] != value)
                        setSamplerState(unit, static_cast<int>(type), value);
                }
            }

            // product of two floats as the x87 computes it at the current precision control (a float multiplied by a float loaded on the x87 stack)
            static double x87Product(float a, float b)
            {
                const double exact = static_cast<double>(a) * static_cast<double>(b);       // 48 significant bits: exact in a double
                // the x64 CRT reports no x87 precision; the thread's software x87 control word (X87Precision.h).  It is the EXE's word -- on x86
                // the plugin reads the thread's one hardware word, which the exe's FloatingPointUnit sets; on x64 every module has its own software word, so
                // the plugin asks the exe for its word (hostX87ControlWord, Direct3d9Support.cpp)
                if ((hostX87ControlWord() & 0x0300) == 0x0000)
                    return static_cast<double>(static_cast<float>(exact));
                return exact;
            }

            static bool applyPass(Pass &pass)
            {
                const Timing::Scope timing(RenderTimingApi::P_staticShaderPass);   // measurement only
                IDirect3DVertexShader9 *const vertexShader = effectiveVertexShader(pass);   // pass.vertexShader unless a skinned draw is active
                if (static_cast<void *>(vertexShader) != currentVertexShader)
                {
                    currentVertexShader = vertexShader;
                    StateCache::count(RenderStatisticsApi::C_vertexShader);                 // a count only
                    const Timing::Scope deviceTiming(RenderTimingApi::P_deviceSetVertexShader);   // measurement only
                    const HRESULT hr = renderDevice->SetVertexShader(vertexShader);
                    if (FAILED(hr)) fatalHr("SetVertexShader failed", hr);
                }
                if (pass.materialPresent)
                {
                    setVertexShaderConstantF(11, pass.material, 5);                         // +0x0c .. +0x5b
                    setPixelShaderConstantF(5, pass.material + (0x2c - 0xc) / 4, 1);
                    setPixelShaderConstantF(6, pass.material + (0x4c - 0xc) / 4, 1);
                }
                if (pass.textureFactorPresent)
                {
                    setVertexShaderConstantF(44, pass.textureFactor, 2);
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
                    setVertexShaderConstantF(47, constant, 1);
                }
                if (pass.alphaTest)
                    passAlphaTestReference = pass.alphaReference;
                if (pass.stencil)
                    setRenderStateCached(D3DRS_STENCILREF, pass.stencilReference);
                switch (pass.fogMode)
                {
                case 0: setRenderStateCached(D3DRS_FOGCOLOR, fogColor); break;              // the scene's fog colour
                case 1: setRenderStateCached(D3DRS_FOGCOLOR, 0u); break;                    // black fog
                case 2: setRenderStateCached(D3DRS_FOGCOLOR, 0xffffffffu); break;           // white fog
                default: break;
                }
                {
                    const Timing::Scope stagesTiming(RenderTimingApi::P_stages);   // measurement only
                    for (size_t unit = 0; unit < pass.stages.size(); ++unit)
                        applyStage(static_cast<int>(unit), pass.stages[unit]);
                }
                const float ambient = pass.precalculatedVertexLighting ? 1.0f : 0.0f;
                setAmbientBase(ambient, ambient, ambient, 0.0f);
                return true;
            }

            const void *m_implementation;           // +4  engine ShaderImplementation
            std::vector<Pass> m_passes;             // +8
            std::vector<std::pair<unsigned, bool>> m_skinnable;   // supportsSkinning answers per layout key (cleared by rebuildPasses); no original field
        };
    }

    // ---- improvement (no original counterpart): the GPU skinning hooks of Direct3d9Skinning.cpp -----------------------------------------------------
    bool staticShaderSupportsSkinning(const void *engineStaticShader, unsigned layoutKey)
    {
        StaticShaderData *const data = static_cast<StaticShaderData *>(field<::StaticShaderGraphicsData *>(engineStaticShader, EngineObjectLayout::StaticShader::graphicsData));
        return data && data->supportsSkinning(layoutKey);
    }

    bool currentPassHasSkinnedVertexShader()
    {
        return !currentStaticShader || static_cast<const StaticShaderData *>(currentStaticShader)->passHasSkinnedVertexShader(currentStaticShaderPass, skinningLayoutKey);
    }

    // a skinned draw began or ended: the selected pass (if any) gets the vertex shader it now draws with
    void refreshVertexShaderForSkinning()
    {
        if (!currentStaticShader)
            return;
        IDirect3DVertexShader9 *const vertexShader = static_cast<const StaticShaderData *>(currentStaticShader)->effectiveVertexShaderOfPass(currentStaticShaderPass);
        if (static_cast<void *>(vertexShader) != currentVertexShader)
        {
            currentVertexShader = vertexShader;
            StateCache::count(RenderStatisticsApi::C_vertexShader);                         // a count only
            const Timing::Scope deviceTiming(RenderTimingApi::P_deviceSetVertexShader);   // measurement only
            const HRESULT hr = renderDevice->SetVertexShader(vertexShader);
            if (FAILED(hr)) fatalHr("SetVertexShader failed", hr);
        }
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
        const Timing::Scope timing(RenderTimingApi::P_setStaticShader);   // measurement only
        StaticShaderData *data = static_cast<StaticShaderData *>(field<::StaticShaderGraphicsData *>(engineStaticShader, EngineObjectLayout::StaticShader::graphicsData));
        data->select(pass);
        setLightingStyle(field<uint8_t>(engineStaticShader, EngineObjectLayout::StaticShader::obeysLightScale) != 0);
    }

    // the include cache and the macro list capacity (installed before the render state layer)
    void installShaderIncludeCache()
    {
        s_macros.reserve(32);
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
        // the shader cache's digests belong to the buffers just freed (none on the v1.0 path)
        if (s_includeDigests)
        {
            delete s_includeDigests;
            s_includeDigests = nullptr;
        }
        ShaderBuild::includeCacheChanged();
    }

    bool shaderCompileTracesTokens = false;
}
