// the plugin side of ShaderCache.h and the shader build measurement.
// Direct3d9ShaderBuild.cpp
//
#include "Direct3d9Internal.h"
#include "ShaderBuildStatistics.h"
#include "ShaderCache.h"
#include "HlslInProcess.h"                               // [ClientImprovements] hlslInProcess: the kind and the rewriting revision of the in-process compiler

#include <float.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <set>
#include "../../../shared/foundation/X87Precision.h"   // the software x87 control word of x64

namespace Direct3d9
{
    namespace ShaderBuild
    {
        namespace
        {
            bool s_cacheRequested = false;          // [ClientImprovements] enabled && shaderCache
            bool s_cacheActive = false;             // ... and the store could be opened
            bool s_verbose = false;                 // SWG_SHADER_STATS=1
            bool s_reportedState = false;
            ShaderBuildStatistics s_statistics = {};
            double s_frameMs = 0.0;
            unsigned s_frameBuilds = 0;
            uint64_t s_includeGeneration = 1;
            std::set<ShaderCache::Digest> *s_builtKeys = nullptr;     // keys built by this process (duplicate count)
            unsigned s_storedAtInstall = 0, s_rejectedAtInstall = 0;   // the store's counters (process wide) when this install began

            // process wide: the store and the identities stay when the plugin is removed and installed again (a device change)
            ShaderCache::Store *s_store = nullptr;
            bool s_storeTried = false;
            bool s_pluginIdentityTried = false;
            bool s_pluginIdentityKnown = false;
            ShaderCache::Digest s_pluginFile;
            HMODULE s_compilerModule = nullptr;
            bool s_compilerIdentityKnown = false;
            ShaderCache::Digest s_compilerFile;

            bool environmentFlag(const char *name)
            {
                char value[8] = {};
                const DWORD n = GetEnvironmentVariableA(name, value, sizeof(value));
                return n == 1 && value[0] == '1';
            }

            std::string narrow(const std::wstring &w)
            {
                if (w.empty())
                    return std::string();
                const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
                std::string s(static_cast<size_t>(n > 0 ? n : 0), '\0');
                if (n > 0)
                    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
                return s;
            }

            // the floating point state a build may depend on (the HLSL compiler folds constants on the x87): precision and rounding of the x87, rounding and
            // denormal handling of SSE
            uint64_t floatingPointState()
            {
                unsigned x87 = 0, sse = 0;
                // x64 has no __control87_2.  The x87 half in the CRT's encoding from the thread's software word (X87::crtFromControlWord: what
                // __control87_2 reports for the same word on x86, checked by tests/x87Precision), the SSE half from the CRT (on x64 _control87 is MXCSR's)
                // the EXE's word of the thread (hostX87ControlWord), the word the x86 plugin reads from the hardware
                x87 = X87::crtFromControlWord(hostX87ControlWord());
                sse = _control87(0, 0);
                return ShaderCache::floatingPointStateKey(x87, sse);       // shared with the helper's prewarm
            }

            ShaderCache::Store *openStore()
            {
                if (s_storeTried)
                    return s_store;
                s_storeTried = true;
                const std::wstring directory = ShaderCache::defaultDirectory();
                if (directory.empty())
                {
                    report("shaderCache: no %%LOCALAPPDATA%% -- the vertex programs are built as v1.0");
                    return nullptr;
                }
                // (never deleted: the store lives as long as the process; the plugin's remove waits for its writer)
                ShaderCache::Store *store = new ShaderCache::Store();
                if (!store->open(directory))
                {
                    report("shaderCache: the directory %s can not be created -- the cache keeps the programs of this run in memory only", narrow(directory).c_str());
                    store->open(std::wstring());
                }
                store->setAsynchronousWrites(true);              // the entry files are written by a thread of the store: the frame never waits for the disk
                s_store = store;
                return s_store;
            }
        }

        void report(const char *format, ...)
        {
            va_list ap;
            va_start(ap, format);
            improvementReportV(nullptr, format, ap);              // the plugin's one improvement log line (Direct3d9Support.cpp)
            va_end(ap);
        }

        // installDevice (Direct3d9Device.cpp), after the original's readConfig and Ex::readConfig
        void readConfig()
        {
            s_verbose = environmentFlag("SWG_SHADER_STATS");
            // the keys the exe's ClientImprovements::isOn reads, with the same defaults; shaderCache is not read when enabled=0
            s_cacheRequested = improvementOn("shaderCache");     // the plugin's one reader (Direct3d9Support.cpp)
        }

        void install()
        {
            std::memset(&s_statistics, 0, sizeof(s_statistics));
            s_frameMs = 0.0;
            s_frameBuilds = 0;
            ++s_includeGeneration;
            s_cacheActive = false;
            if (s_cacheRequested)
                s_cacheActive = openStore() != nullptr;
            s_statistics.cacheActive = s_cacheActive ? 1u : 0u;
            s_statistics.timing = (s_cacheActive || s_verbose) ? 1u : 0u;
            s_storedAtInstall = s_rejectedAtInstall = 0;
            if (s_cacheActive)
            {
                const ShaderCache::StoreStatistics before = s_store->statistics();
                s_storedAtInstall = before.stored;
                s_rejectedAtInstall = before.rejected;
            }
            if (s_verbose && !s_builtKeys)
                s_builtKeys = new std::set<ShaderCache::Digest>();
            if (s_cacheActive && !s_reportedState)
            {
                s_reportedState = true;
                unsigned files = 0;
                uint64_t bytes = 0;
                s_store->indexedAtOpen(files, bytes);
                if (s_store->hasDisk())
                    report("shaderCache: on, %s (%u entries, %.1f MB)", narrow(s_store->directory()).c_str(), files, static_cast<double>(bytes) / 1048576.0);
                else
                    report("shaderCache: on, memory only");
            }
        }

        void remove()
        {
            if (!s_statistics.timing)
                return;
            frameBoundary();
            if (s_cacheActive && s_store && !s_store->flush(5000))          // the entries of this run on disk before the plugin may be unloaded
                report("shaderCache: %u entry files still being written at the plugin's removal", s_store->pendingWrites());
            updateStoreCounters();
            const ShaderBuildStatistics &s = s_statistics;
            report("shaderCache: %s: vertex programs %u (assembled %u, compiled %u, from memory %u, from disk %u, stale %u, duplicate builds %u), skinned variants %u "
                   "(rewritten %u), pixel shaders %u; ms: assemble %.1f, compile %.1f, create %.1f, rewrite %.1f, create skinned %.1f, create pixel %.1f, cache lookup "
                   "%.1f, cache store %.1f, total %.1f; worst frame %.1f ms (%u builds), %u frames with builds; entries written %u, rejected %u",
                   s_cacheActive ? "on" : "off (measured: SWG_SHADER_STATS=1)", s.vertexPrograms, s.assembled, s.compiled, s.fromMemory, s.fromDisk, s.staleEntries,
                   s.duplicateBuilds, s.skinnedVariants, s.skinnedRewrites, s.pixelShaders, s.assembleMs, s.compileMs, s.createVertexMs, s.rewriteMs, s.createSkinnedMs,
                   s.createPixelMs, s.cacheLookupMs, s.cacheStoreMs, s.totalMs, s.worstFrameMs, s.worstFrameBuilds, s.framesWithBuilds, s.diskEntriesStored,
                   s.diskEntriesRejected);
            ++s_includeGeneration;
        }

        void updateStoreCounters()
        {
            if (!s_cacheActive || !s_store)
                return;
            const ShaderCache::StoreStatistics now = s_store->statistics();
            s_statistics.diskEntriesStored = now.stored - s_storedAtInstall;
            s_statistics.diskEntriesRejected = now.rejected - s_rejectedAtInstall;
        }

        bool cacheActive() { return s_cacheActive; }
        bool timing() { return s_statistics.timing != 0; }
        bool verbose() { return s_verbose; }
        ShaderBuildStatistics &statistics() { return s_statistics; }
        uint64_t includeGeneration() { return s_includeGeneration; }
        void includeCacheChanged() { ++s_includeGeneration; }

        Timer::Timer(bool run) : m_run(run)
        {
            m_start.QuadPart = 0;
            if (run)
                QueryPerformanceCounter(&m_start);
        }
        double Timer::ms() const
        {
            if (!m_run)
                return 0.0;
            LARGE_INTEGER now, frequency;
            QueryPerformanceCounter(&now);
            QueryPerformanceFrequency(&frequency);
            return static_cast<double>(now.QuadPart - m_start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
        }

        void addBuildTime(double ms)
        {
            s_statistics.totalMs += ms;
            s_frameMs += ms;
            ++s_frameBuilds;
        }

        // every present (Direct3d9.cpp api_present / api_presentToWindow): the build time of the frame that ends
        void frameBoundary()
        {
            if (!s_frameBuilds)
                return;
            ++s_statistics.framesWithBuilds;
            if (s_frameMs > s_statistics.worstFrameMs)
            {
                s_statistics.worstFrameMs = s_frameMs;
                s_statistics.worstFrameBuilds = s_frameBuilds;
            }
            if (s_verbose)
                report("shader builds in a frame: %u, %.2f ms", s_frameBuilds, s_frameMs);
            s_frameMs = 0.0;
            s_frameBuilds = 0;
        }

        // one vertex program: how it was made (assembled / compiled / taken from the cache) and what each step cost
        void noteVertexProgram(const char *name, unsigned mask, Source source, double buildMs, double lookupMs, double storeMs, double createMs, bool duplicate)
        {
            ShaderBuildStatistics &s = s_statistics;
            ++s.vertexPrograms;
            switch (source)
            {
            case kAssembled: ++s.assembled; s.assembleMs += buildMs; break;
            case kCompiled: ++s.compiled; s.compileMs += buildMs; break;
            case kFromMemory: ++s.fromMemory; break;
            case kFromDisk: ++s.fromDisk; break;
            }
            s.cacheLookupMs += lookupMs;
            s.cacheStoreMs += storeMs;
            s.createVertexMs += createMs;
            addBuildTime(buildMs + lookupMs + storeMs + createMs);
            if (s_verbose)
            {
                static const char *const names[4] = { "assembled", "compiled", "from memory", "from disk" };
                report("shader build: vs %s mask %x %s%s: %.3f ms (build %.3f, lookup %.3f, store %.3f, create %.3f)", name ? name : "?", mask, names[source],
                       duplicate ? " (built before)" : "", buildMs + lookupMs + storeMs + createMs, buildMs, lookupMs, storeMs, createMs);
            }
        }

        void noteSkinnedVariant(const char *name, unsigned layoutKey, bool rewritten, double rewriteMs, double lookupMs, double storeMs, double createMs)
        {
            ShaderBuildStatistics &s = s_statistics;
            ++s.skinnedVariants;
            if (rewritten)
                ++s.skinnedRewrites;
            s.rewriteMs += rewriteMs;
            s.cacheLookupMs += lookupMs;
            s.cacheStoreMs += storeMs;
            s.createSkinnedMs += createMs;
            addBuildTime(rewriteMs + lookupMs + storeMs + createMs);
            if (s_verbose)
                report("shader build: skinned %s layout %03x %s: %.3f ms (rewrite %.3f, lookup %.3f, store %.3f, create %.3f)", name ? name : "?", layoutKey,
                       rewritten ? "rewritten" : "from the cache", rewriteMs + lookupMs + storeMs + createMs, rewriteMs, lookupMs, storeMs, createMs);
        }

        void notePixelShader(double createMs)
        {
            ++s_statistics.pixelShaders;
            s_statistics.createPixelMs += createMs;
            addBuildTime(createMs);
            if (s_verbose)
                report("shader build: ps create: %.3f ms", createMs);
        }

        bool noteBuilt(const ShaderCache::Digest &key)
        {
            if (!s_builtKeys)
                return false;
            const bool duplicate = !s_builtKeys->insert(key).second;
            if (duplicate)
                ++s_statistics.duplicateBuilds;
            return duplicate;
        }

        ShaderCache::Store *store() { return s_cacheActive ? s_store : nullptr; }

        // the "//asm" assembler and the skinning rewriter are code of this plugin: its file
        const ShaderCache::Digest *pluginIdentity()
        {
            if (!s_pluginIdentityTried)
            {
                s_pluginIdentityTried = true;
                static const int s_anchor = 0;                                   // an address inside this plugin
                HMODULE self = nullptr;
                wchar_t path[MAX_PATH * 2] = {};
                if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&s_anchor),
                                       &self) &&
                    GetModuleFileNameW(self, path, MAX_PATH * 2 - 1))
                {
                    ShaderCache::Digest file;
                    if (ShaderCache::fileDigest(path, file))
                    {
                        s_pluginFile = ShaderCache::KeyBuilder("plugin").digest(file).number(kAssemblerVersion).number(kRewriterVersion).finish();
                        s_pluginIdentityKnown = true;
                    }
                }
                if (!s_pluginIdentityKnown)
                    report("shaderCache: the plugin's own file can not be read -- the \"//asm\" programs are not cached");
            }
            return s_pluginIdentityKnown ? &s_pluginFile : nullptr;
        }

        // the "//hlsl" compiler: the D3DXCompileShader of the original s207_r.dll the plugin loaded (shaderCompiler(), Direct3d9Support.cpp)
        const ShaderCache::Digest *compilerIdentity(HMODULE provider)
        {
            if (!provider)
                return nullptr;
            if (provider != s_compilerModule)
            {
                s_compilerModule = provider;
                s_compilerIdentityKnown = false;
                wchar_t path[MAX_PATH * 2] = {};
                ShaderCache::Digest file;
                if (GetModuleFileNameW(provider, path, MAX_PATH * 2 - 1) && ShaderCache::fileDigest(path, file))
                {
                    s_compilerFile = ShaderCache::compilerIdentityKey(file);
                    s_compilerIdentityKnown = true;
                }
                else
                    report("shaderCache: the compiler's file (s207_r.dll) can not be read -- the \"//hlsl\" programs are not cached");
            }
            return s_compilerIdentityKnown ? &s_compilerFile : nullptr;
        }

        // The same identity from the FILE of the original s207_r.dll when the compiler is the helper process (no module is loaded
        // here): KeyBuilder("compiler") over the file's SHA-256, exactly what compilerIdentity() computes on x86, so the keys are the x86 keys
        const ShaderCache::Digest *compilerIdentityForFile(const wchar_t *path)
        {
            static std::wstring knownPath;
            static bool known = false;
            if (!path)
                return nullptr;
            if (knownPath != path)
            {
                knownPath = path;
                known = false;
                ShaderCache::Digest file;
                if (ShaderCache::fileDigest(path, file))
                {
                    s_compilerFile = ShaderCache::compilerIdentityKey(file);
                    known = true;
                }
                else
                    report("shaderCache: the compiler's file (s207_r.dll) can not be read -- the \"//hlsl\" programs are not cached");
            }
            return known ? &s_compilerFile : nullptr;
        }

        // [ClientImprovements] hlslInProcess: the identity of the 64-bit compiler dll (ShaderCache::inProcessCompilerIdentityKey).  A process has one HLSL
        // compiler (shaderCompiler() decides once), so this shares s_compilerFile with the function above.
        const ShaderCache::Digest *compilerIdentityInProcess(const wchar_t *path)
        {
            static std::wstring knownPath;
            static bool known = false;
            if (!path)
                return nullptr;
            if (knownPath != path)
            {
                knownPath = path;
                known = false;
                ShaderCache::Digest file;
                if (ShaderCache::fileDigest(path, file))
                {
                    s_compilerFile = ShaderCache::inProcessCompilerIdentityKey(file, static_cast<unsigned>(HlslInProcess::shared().kind()), HlslInProcess::kSourceAdaptationRevision);
                    known = true;
                }
                else
                    report("shaderCache: the in-process compiler's file can not be read -- the \"//hlsl\" programs are not cached");
            }
            return known ? &s_compilerFile : nullptr;
        }

        ShaderCache::Digest programKey(const ShaderCache::Digest *identity, unsigned kind, const char *source, unsigned length,
                                       const std::vector<std::pair<const char *, const char *>> &macros, const char *profile, const char *entryPoint)
        {
            return ShaderCache::vertexProgramKey(identity, kind, floatingPointState(), source, length, macros, profile, entryPoint);
        }

        ShaderCache::Digest skinnedKey(const ShaderCache::Digest *identity, const uint32_t *tokens, size_t count, unsigned layoutKey, int paletteBase, int paletteBones)
        {
            return ShaderCache::skinnedVariantKey(identity, floatingPointState(), tokens, count, layoutKey, paletteBase, paletteBones);
        }
    }
}

// Diagnostic export, not in the original: what the shader builds of this install cost (ShaderBuildStatistics.h)
extern "C" __declspec(dllexport) void __cdecl Recon_GetShaderBuildStatistics(ShaderBuildStatistics *out)
{
    if (!out || out->size < sizeof(ShaderBuildStatistics))
        return;
    Direct3d9::ShaderBuild::updateStoreCounters();
    *out = Direct3d9::ShaderBuild::statistics();
    out->size = sizeof(ShaderBuildStatistics);
}
