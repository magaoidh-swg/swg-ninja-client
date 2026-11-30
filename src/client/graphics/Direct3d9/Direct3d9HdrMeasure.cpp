// Direct3d9HdrMeasure.cpp -- see Direct3d9HdrMeasure.h.  Test-only measurement; written from the Direct3D 9 documentation
// (GetRenderTargetData into a system memory surface of the same format, LockRect) and HdrShaderCensus.h.  No code from any other project.
#include "Direct3d9HdrMeasure.h"

#include "Direct3d9Internal.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9TestSwitches.h"
#include "HdrShaderCensus.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace Direct3d9
{
    namespace HdrMeasure
    {
        bool g_active = false;
        bool g_census = false;

        namespace
        {
            // the blend kinds of a draw, from the device's blend states at the draw
            enum Blend { kOpaque, kAdditive, kAlpha, kOtherBlend, kBlendKinds };
            const char *const kBlendNames[kBlendKinds] = { "opaque", "additive", "alpha", "other" };
            enum { kScene = 0, kProxy = 1, kTargets = 2 };

            struct Counts
            {
                unsigned draws[kTargets][kBlendKinds] = {};
                unsigned destAlpha[kTargets] = {};             // draws whose blend reads or writes with the destination's alpha
                unsigned colourOff[kTargets] = {};             // draws with COLORWRITEENABLE 0 (depth / stencil only)
                unsigned total() const
                {
                    unsigned n = 0;
                    for (const auto &t : draws)
                        for (unsigned d : t)
                            n += d;
                    return n;
                }
            };

            struct Entry
            {
                std::string name;
                HdrShaderCensus::Info info;
                std::vector<uint32_t> tokens;                  // the program as the game made it (written beside the census for a disassembly)
                Counts counts;
                bool live = true;                              // false: the program was released (its pointer may come again for another one)
            };

            struct Target
            {
                std::vector<uint64_t> prev;                    // the texels before the next write (census frames)
                std::vector<uint32_t> writer;                  // per pixel: 1 + the frame's write that last changed it, 0: none in this frame
                IDirect3DSurface9 *surface = nullptr;          // the surface `prev` belongs to (not referenced)
                unsigned width = 0, height = 0;
                bool prevValid = false;
                long long writerFrame = -1;                    // the frame `writer` belongs to
                long long lastWriteFrame = -1;                 // the last frame a draw or Clear went into this target
                long long lastColourFrame = -1;                // the last frame a draw or a colour Clear went into it: the frame its texels are from
            };

            struct Write
            {
                unsigned index;                                // 1-based, in the frame, over both targets
                int kind;                                      // 0 draw, 1 Clear
                int target;                                    // kScene / kProxy
                int shader;                                    // index into s_entries; -1 fixed function, -2 a program not made by the game (the plugin's)
                unsigned type, count;                          // draw: primitive type and count; Clear: flags
                unsigned blend, srcBlend, destBlend, blendOp, alphaTest, alphaFunc, alphaRef, colourWrite, fog;
                unsigned changed = 0, above = 0, raised = 0, lowered = 0;
                float largest = 0.0f;                          // the largest channel of the pixels it changed, after it
            };

            std::string s_dir;
            bool s_allFrames = false;
            std::set<long long> s_frames;
            long long s_frame = 0;
            std::mutex s_mutex;                                // pixelShaderMade may come from a loader thread
            std::vector<Entry> s_entries;
            std::unordered_map<const void *, size_t> s_byShader;
            Counts s_fixedFunction, s_otherPrograms;
            Target s_targets[kTargets];
            std::vector<Write> s_writes;                       // the writes of the last census frame (kept until the next one begins: the CUI's shot
                                                               // comes after the Present of the frame it shows)
            long long s_writesFrame = -1;                      // the frame of s_writes
            int s_pending = -1;                                // the target of the write between beforeWrite and afterWrite, -1 none
            IDirect3DSurface9 *s_systemCopy = nullptr;         // A16B16G16R16F, system memory, the size of the last read
            unsigned s_systemW = 0, s_systemH = 0;
            std::vector<uint64_t> s_current;
            unsigned s_shots = 0, s_censusFrames = 0, s_readBacks = 0, s_readFailures = 0;
            long long s_lastCensusFrame = -1;
            float s_half[65536];
            bool s_halfReady = false;

            // a test switch (Direct3d9TestSwitches.h: none is read with [ClientImprovements] enabled=0)
            bool envText(const char *name, std::string &text)
            {
                return TestSwitches::read(name, text);
            }

            void prepareHalfTable()
            {
                if (s_halfReady)
                    return;
                for (unsigned i = 0; i < 65536; ++i)
                    s_half[i] = HdrShaderCensus::halfToFloat(static_cast<uint16_t>(i));
                s_halfReady = true;
            }

            // the largest of r, g, b of an A16B16G16R16F texel (r in the low 16 bits)
            inline float largestChannel(uint64_t texel)
            {
                const float r = s_half[texel & 0xffffu], g = s_half[(texel >> 16) & 0xffffu], b = s_half[(texel >> 32) & 0xffffu];
                return (std::max)(r, (std::max)(g, b));
            }

            IDirect3DSurface9 *surfaceOf(int target) { return target == kScene ? Scene::colorSurface() : Scene::proxySurface(); }

            // the target of the bound render target 0 when it is a float scene image, else -1
            int boundFloatTarget()
            {
                const int bound = Scene::boundTarget();               // 1 the scene colour, 2 the proxy
                if (bound != 1 && bound != 2)
                    return -1;
                const int target = bound == 1 ? kScene : kProxy;
                IDirect3DSurface9 *surface = surfaceOf(target);
                if (!surface)
                    return -1;
                D3DSURFACE_DESC desc;
                if (FAILED(surface->GetDesc(&desc)) || desc.Format != D3DFMT_A16B16G16R16F || desc.MultiSampleType != D3DMULTISAMPLE_NONE)
                    return -1;
                return target;
            }

            // the texels of a float render target through a system memory copy; false (counted) when a call fails
            bool readBack(IDirect3DSurface9 *surface, std::vector<uint64_t> &texels, unsigned &width, unsigned &height)
            {
                D3DSURFACE_DESC desc;
                if (!surface || FAILED(surface->GetDesc(&desc)) || desc.Format != D3DFMT_A16B16G16R16F)
                {
                    ++s_readFailures;
                    return false;
                }
                if (!s_systemCopy || s_systemW != desc.Width || s_systemH != desc.Height)
                {
                    if (s_systemCopy)
                    {
                        s_systemCopy->Release();
                        s_systemCopy = nullptr;
                    }
                    if (FAILED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, D3DFMT_A16B16G16R16F, D3DPOOL_SYSTEMMEM, &s_systemCopy, nullptr)) ||
                        !s_systemCopy)
                    {
                        s_systemCopy = nullptr;
                        ++s_readFailures;
                        return false;
                    }
                    s_systemW = desc.Width;
                    s_systemH = desc.Height;
                }
                if (FAILED(device->GetRenderTargetData(surface, s_systemCopy)))
                {
                    ++s_readFailures;
                    return false;
                }
                D3DLOCKED_RECT locked;
                if (FAILED(s_systemCopy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
                {
                    ++s_readFailures;
                    return false;
                }
                if (!locked.pBits || locked.Pitch < static_cast<INT>(desc.Width * 8u))
                {
                    // a lock that cannot hold a row of 8-byte texels (the tracing mock stores 4 bytes for every format): nothing is read past its end
                    s_systemCopy->UnlockRect();
                    ++s_readFailures;
                    return false;
                }
                width = desc.Width;
                height = desc.Height;
                texels.resize(static_cast<size_t>(width) * height);
                for (unsigned y = 0; y < height; ++y)
                    std::memcpy(&texels[static_cast<size_t>(y) * width], static_cast<const char *>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
                                static_cast<size_t>(width) * 8u);
                s_systemCopy->UnlockRect();
                ++s_readBacks;
                return true;
            }

            unsigned blendKind()
            {
                if (!renderStateCache[D3DRS_ALPHABLENDENABLE])
                    return kOpaque;
                const unsigned src = renderStateCache[D3DRS_SRCBLEND], dest = renderStateCache[D3DRS_DESTBLEND], op = renderStateCache[D3DRS_BLENDOP];
                if (dest == D3DBLEND_ONE && (op == D3DBLENDOP_ADD || op == D3DBLENDOP_MAX))
                    return kAdditive;
                if (src == D3DBLEND_SRCALPHA && dest == D3DBLEND_INVSRCALPHA && op == D3DBLENDOP_ADD)
                    return kAlpha;
                return kOtherBlend;
            }

            bool readsDestAlpha()
            {
                if (!renderStateCache[D3DRS_ALPHABLENDENABLE])
                    return false;
                const unsigned src = renderStateCache[D3DRS_SRCBLEND], dest = renderStateCache[D3DRS_DESTBLEND];
                auto destAlpha = [](unsigned b) { return b == D3DBLEND_DESTALPHA || b == D3DBLEND_INVDESTALPHA || b == D3DBLEND_SRCALPHASAT; };
                return destAlpha(src) || destAlpha(dest);
            }

            // the census entry of the bound pixel program: -1 fixed function, -2 a program the game did not make (the plugin's passes)
            int currentShader()
            {
                if (!currentPixelShader)
                    return -1;
                std::lock_guard<std::mutex> lock(s_mutex);
                const auto it = s_byShader.find(currentPixelShader);
                return it == s_byShader.end() ? -2 : static_cast<int>(it->second);
            }

            bool writeFile(const std::string &path, const void *data, size_t bytes)
            {
                FILE *f = std::fopen(path.c_str(), "wb");
                if (!f)
                    return false;
                const bool ok = std::fwrite(data, 1, bytes, f) == bytes;
                return std::fclose(f) == 0 && ok;
            }

            std::string csvText(const std::string &text)
            {
                std::string out = "\"";
                for (char c : text)
                    out += c == '"' ? std::string("\"\"") : std::string(1, c);
                return out + "\"";
            }

            std::string shaderName(int shader)
            {
                if (shader == -1)
                    return "(fixed function)";
                if (shader < 0)
                    return "(plugin program)";
                std::lock_guard<std::mutex> lock(s_mutex);
                return static_cast<size_t>(shader) < s_entries.size() ? s_entries[static_cast<size_t>(shader)].name : std::string("?");
            }

            void writeCensusFile()
            {
                const std::string path = s_dir + "\\shaders.csv";
                FILE *f = std::fopen(path.c_str(), "wb");
                if (!f)
                {
                    improvementReport(nullptr, "hdr measurement: %s could not be written", path.c_str());
                    return;
                }
                std::fprintf(f, "id,name,version,parsed,instructions,output_writes,sat_writes,rgb_written,rgb_sat,alpha_sat,shift,flow,rgb_max,rgb_max_unit_constants,"
                                "ranges_known,bound,live");
                for (int t = 0; t < kTargets; ++t)
                {
                    const char *tn = t == kScene ? "scene" : "proxy";
                    for (int b = 0; b < kBlendKinds; ++b)
                        std::fprintf(f, ",%s_%s", tn, kBlendNames[b]);
                    std::fprintf(f, ",%s_destalpha,%s_colouroff", tn, tn);
                }
                std::fprintf(f, "\r\n");
                auto counts = [&](const Counts &c) {
                    for (int t = 0; t < kTargets; ++t)
                    {
                        for (int b = 0; b < kBlendKinds; ++b)
                            std::fprintf(f, ",%u", c.draws[t][b]);
                        std::fprintf(f, ",%u,%u", c.destAlpha[t], c.colourOff[t]);
                    }
                    std::fprintf(f, "\r\n");
                };
                std::fprintf(f, "-1,%s,ff,1,0,0,0,0,0,0,0,0,,,0,ff,1", csvText("(fixed function)").c_str());
                counts(s_fixedFunction);
                std::fprintf(f, "-2,%s,plugin,1,0,0,0,0,0,0,0,0,,,0,plugin,1", csvText("(plugin program)").c_str());
                counts(s_otherPrograms);
                std::lock_guard<std::mutex> lock(s_mutex);
                for (size_t i = 0; i < s_entries.size(); ++i)
                {
                    const Entry &e = s_entries[i];
                    std::fprintf(f, "%u,%s,ps_%u_%u,%d,%u,%u,%u,%d,%d,%d,%d,%d,%g,%g,%d,%s,%d", static_cast<unsigned>(i), csvText(e.name).c_str(), e.info.major,
                                 e.info.minor, e.info.valid ? 1 : 0, e.info.instructions, e.info.outputWrites, e.info.saturatedWrites, e.info.rgbWritten ? 1 : 0,
                                 e.info.rgbSaturated ? 1 : 0, e.info.alphaSaturated ? 1 : 0, e.info.shiftOnOutput ? 1 : 0, e.info.flowControl ? 1 : 0,
                                 e.info.rgbMaxUnknownConstants, e.info.rgbMaxUnitConstants, e.info.rangesKnown ? 1 : 0, csvText(HdrShaderCensus::bound(e.info)).c_str(),
                                 e.live ? 1 : 0);
                    counts(e.counts);
                }
                std::fclose(f);
                // the programs' tokens: <dir>\programs\<id>.bin (the census can be checked against a disassembly)
                std::error_code made;
                std::filesystem::create_directories(s_dir + "\\programs", made);
                for (size_t i = 0; i < s_entries.size(); ++i)
                    if (!s_entries[i].tokens.empty())
                        writeFile(s_dir + "\\programs\\" + std::to_string(i) + ".bin", s_entries[i].tokens.data(), s_entries[i].tokens.size() * 4u);
            }

            void writeShot(const std::string &base)
            {
                char text[2048];
                int n = 0;
                // scene_frame: the frame the scene's texels are from (a shot between a Present and the next frame's draws shows the frame before);
                // the census of that frame is written when that frame was read back draw by draw and nothing changed the scene since
                const long long sceneFrame = s_targets[kScene].lastColourFrame;
                const bool census = s_writesFrame >= 0 && s_writesFrame == sceneFrame;
                n += std::snprintf(text + n, sizeof text - n, "frame=%lld\r\nscene_frame=%lld\r\ncensus=%d\r\n", s_frame, sceneFrame, census ? 1 : 0);
                for (int t = 0; t < kTargets; ++t)
                {
                    const char *tn = t == kScene ? "scene" : "proxy";
                    Target &target = s_targets[t];
                    IDirect3DSurface9 *surface = surfaceOf(t);
                    D3DSURFACE_DESC desc = {};
                    const bool isFloat = surface && SUCCEEDED(surface->GetDesc(&desc)) && desc.Format == D3DFMT_A16B16G16R16F;
                    n += std::snprintf(text + n, sizeof text - n, "%s_format=%d\r\n%s_drawn_in_scene_frame=%d\r\n", tn, surface ? static_cast<int>(desc.Format) : 0,
                                       tn, target.lastColourFrame == sceneFrame ? 1 : 0);
                    // the proxy only when it took the bloom scene of the scene's frame (else it holds an older frame, or nothing)
                    if (!isFloat || (t == kProxy && target.lastColourFrame != sceneFrame))
                        continue;
                    unsigned w = 0, h = 0;
                    if (!readBack(surface, s_current, w, h))
                        continue;
                    const std::string file = base + "." + tn + ".f16";
                    if (writeFile(file, s_current.data(), s_current.size() * 8u))
                        n += std::snprintf(text + n, sizeof text - n, "%s_width=%u\r\n%s_height=%u\r\n%s_file=%s\r\n", tn, w, tn, h, tn,
                                           std::filesystem::path(file).filename().string().c_str());
                    if (census && target.writerFrame == sceneFrame && target.lastColourFrame == sceneFrame && target.writer.size() == static_cast<size_t>(w) * h)
                    {
                        writeFile(base + "." + tn + ".writer", target.writer.data(), target.writer.size() * 4u);
                        n += std::snprintf(text + n, sizeof text - n, "%s_writer=%s\r\n", tn,
                                           std::filesystem::path(base + "." + tn + ".writer").filename().string().c_str());
                    }
                }
                if (census)
                {
                    const std::string file = base + ".draws.csv";
                    if (FILE *f = std::fopen(file.c_str(), "wb"))
                    {
                        std::fprintf(f, "index,kind,target,shader,name,version,rgb_sat,bound,type,count,blend,srcblend,destblend,blendop,alphatest,alphafunc,alpharef,"
                                        "colourwrite,fog,changed,above,raised,lowered,largest\r\n");
                        for (const Write &w : s_writes)
                        {
                            std::string version = "-";
                            std::string boundText = w.shader == -1 ? "ff" : "-";
                            int sat = 0;
                            {
                                std::lock_guard<std::mutex> lock(s_mutex);
                                if (w.shader >= 0 && static_cast<size_t>(w.shader) < s_entries.size())
                                {
                                    const HdrShaderCensus::Info &info = s_entries[static_cast<size_t>(w.shader)].info;
                                    char v[16];
                                    std::snprintf(v, sizeof v, "ps_%u_%u", info.major, info.minor);
                                    version = v;
                                    sat = info.rgbSaturated ? 1 : 0;
                                    boundText = HdrShaderCensus::bound(info);
                                }
                            }
                            std::fprintf(f, "%u,%s,%s,%d,%s,%s,%d,%s,%u,%u,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%.5f\r\n", w.index, w.kind == 0 ? "draw" : "clear",
                                         w.target == kScene ? "scene" : "proxy", w.shader, csvText(w.kind == 0 ? shaderName(w.shader) : "(Clear)").c_str(),
                                         version.c_str(), sat, csvText(boundText).c_str(), w.type, w.count, kBlendNames[w.blend], w.srcBlend, w.destBlend, w.blendOp, w.alphaTest, w.alphaFunc,
                                         w.alphaRef, w.colourWrite, w.fog, w.changed, w.above, w.raised, w.lowered, static_cast<double>(w.largest));
                        }
                        std::fclose(f);
                        n += std::snprintf(text + n, sizeof text - n, "draws_file=%s\r\nwrites=%u\r\n",
                                           std::filesystem::path(file).filename().string().c_str(), static_cast<unsigned>(s_writes.size()));
                    }
                }
                writeFile(base + ".hdr.txt", text, static_cast<size_t>(n));
            }
        }

        void configure()
        {
            g_active = false;
            g_census = false;
            s_dir.clear();
            s_frames.clear();
            s_allFrames = false;
            s_frame = 0;
            s_pending = -1;
            s_shots = s_censusFrames = s_readBacks = s_readFailures = 0;
            s_lastCensusFrame = -1;
            s_writes.clear();
            s_writesFrame = -1;
            for (Target &t : s_targets)
                t = Target();
            {
                std::lock_guard<std::mutex> lock(s_mutex);
                s_entries.clear();
                s_byShader.clear();
            }
            s_fixedFunction = Counts();
            s_otherPrograms = Counts();
            std::string dir;
            if (!envText("SWG_HDR_DUMP", dir) || dir.empty())
                return;
            if (!Scene::active() || Scene::settings().color != Scene::ColorFormat::Float16)
            {
                improvementReport(nullptr, "hdr measurement (test switch SWG_HDR_DUMP): no float scene (neither SWG_D3D9_SCENE_FLOAT nor SWG_DV_SCENE_FLOAT is set): "
                                           "nothing measured");
                return;
            }
            std::error_code made;
            std::filesystem::create_directories(dir, made);
            s_dir = dir;
            TestSwitches::noteAlso("SWG_HDR_DUMP", dir);       // (Recon_DvGetTestSwitches)
            std::string frames;
            if (envText("SWG_HDR_DRAW_FRAMES", frames))
            {
                TestSwitches::noteAlso("SWG_HDR_DRAW_FRAMES", frames);
                if (frames == "all")
                    s_allFrames = true;
                else
                    for (const char *p = frames.c_str(); *p;)
                    {
                        char *end = nullptr;
                        const long long v = std::strtoll(p, &end, 10);
                        if (end == p)
                            ++p;
                        else
                        {
                            s_frames.insert(v);
                            p = end;
                        }
                    }
            }
            prepareHalfTable();
            g_active = true;
            g_census = s_allFrames || s_frames.count(0) != 0;
            improvementReport(nullptr, "hdr measurement (test switches): float scene%s, dumps at every screenshot into %s; draws read back one by one in %s",
                              Scene::settings().floatProxy ? " and proxy" : "", s_dir.c_str(),
                              s_allFrames ? "every frame" : (s_frames.empty() ? "no frame" : (std::to_string(s_frames.size()) + " frame(s)").c_str()));
        }

        void pixelShaderMade(const DWORD *tokens, IDirect3DPixelShader9 *shader, const char *name)
        {
            if (!shader)
                return;
            Entry entry;
            entry.name = name ? name : "";
            entry.info = HdrShaderCensus::analyse(reinterpret_cast<const uint32_t *>(tokens), 1u << 16);
            if (entry.info.valid)
                entry.tokens.assign(reinterpret_cast<const uint32_t *>(tokens), reinterpret_cast<const uint32_t *>(tokens) + entry.info.tokens);
            std::lock_guard<std::mutex> lock(s_mutex);
            const auto it = s_byShader.find(shader);
            if (it != s_byShader.end())
                s_entries[it->second].live = false;            // a released program's pointer, now another program's
            s_byShader[shader] = s_entries.size();
            s_entries.push_back(entry);
        }

        void beforeWrite()
        {
            s_pending = boundFloatTarget();
            if (s_pending < 0 || !g_census)
                return;
            Target &target = s_targets[s_pending];
            IDirect3DSurface9 *surface = surfaceOf(s_pending);
            if (target.writerFrame != s_frame || target.surface != surface)
            {
                target.prevValid = false;
                target.writerFrame = s_frame;
            }
            if (!target.prevValid || target.surface != surface)
            {
                unsigned w = 0, h = 0;
                if (!readBack(surface, target.prev, w, h))
                {
                    s_pending = -1;
                    return;
                }
                target.surface = surface;
                target.width = w;
                target.height = h;
                target.prevValid = true;
                if (target.writer.size() != target.prev.size())
                    target.writer.assign(target.prev.size(), 0u);
            }
            if (s_lastCensusFrame != s_frame)
            {
                s_lastCensusFrame = s_frame;
                ++s_censusFrames;
                s_writes.clear();                              // a new census frame: the last one's records go
                s_writesFrame = s_frame;
                std::fill(s_targets[kScene].writer.begin(), s_targets[kScene].writer.end(), 0u);
                std::fill(s_targets[kProxy].writer.begin(), s_targets[kProxy].writer.end(), 0u);
            }
        }

        void afterWrite(int kind, unsigned type, unsigned count)
        {
            const int t = s_pending;
            s_pending = -1;
            if (t < 0)
                return;
            Target &target = s_targets[t];
            target.lastWriteFrame = s_frame;
            if (kind == 0 || (count & D3DCLEAR_TARGET))
                target.lastColourFrame = s_frame;
            const int shader = kind == 0 ? currentShader() : -3;
            const unsigned blend = blendKind();
            if (kind == 0)
            {
                Counts *c = shader == -1 ? &s_fixedFunction : &s_otherPrograms;
                std::unique_lock<std::mutex> lock(s_mutex, std::defer_lock);
                if (shader >= 0)
                {
                    lock.lock();
                    c = &s_entries[static_cast<size_t>(shader)].counts;
                }
                ++c->draws[t][blend];
                if (readsDestAlpha())
                    ++c->destAlpha[t];
                if ((renderStateCache[D3DRS_COLORWRITEENABLE] & 0xfu) == 0)
                    ++c->colourOff[t];
            }
            if (!g_census || !target.prevValid)
                return;
            unsigned w = 0, h = 0;
            if (!readBack(target.surface, s_current, w, h) || s_current.size() != target.prev.size())
            {
                target.prevValid = false;
                return;
            }
            Write record = {};
            record.index = static_cast<unsigned>(s_writes.size()) + 1u;
            record.kind = kind;
            record.target = t;
            record.shader = shader;
            record.type = type;
            record.count = count;
            record.blend = blend;
            record.srcBlend = renderStateCache[D3DRS_SRCBLEND];
            record.destBlend = renderStateCache[D3DRS_DESTBLEND];
            record.blendOp = renderStateCache[D3DRS_BLENDOP];
            record.alphaTest = renderStateCache[D3DRS_ALPHATESTENABLE];
            record.alphaFunc = renderStateCache[D3DRS_ALPHAFUNC];
            record.alphaRef = renderStateCache[D3DRS_ALPHAREF];
            record.colourWrite = renderStateCache[D3DRS_COLORWRITEENABLE];
            record.fog = renderStateCache[D3DRS_FOGENABLE];
            const size_t pixels = s_current.size();
            const uint64_t *before = target.prev.data();
            const uint64_t *after = s_current.data();
            uint32_t *writer = target.writer.data();
            for (size_t i = 0; i < pixels; ++i)
            {
                if (before[i] == after[i])
                    continue;
                ++record.changed;
                writer[i] = record.index;
                const float m = largestChannel(after[i]);
                const float m0 = largestChannel(before[i]);
                if (m > 1.0f)
                {
                    ++record.above;
                    if (m0 <= 1.0f)
                        ++record.raised;
                }
                else if (m0 > 1.0f)
                    ++record.lowered;
                if (m > record.largest)
                    record.largest = m;
            }
            target.prev.swap(s_current);
            s_writes.push_back(record);
        }

        void presented()
        {
            ++s_frame;
            g_census = s_allFrames || s_frames.count(s_frame) != 0;
            for (Target &t : s_targets)
                t.prevValid = false;
        }

        void atScreenShot(const char *fileName)
        {
            if (s_dir.empty())
                return;
            const std::string name = std::filesystem::path(fileName ? fileName : "shot").filename().string();
            writeShot(s_dir + "\\" + (name.empty() ? std::string("shot") : name));
            ++s_shots;
        }

        void remove()
        {
            if (!g_active)
                return;
            writeCensusFile();
            unsigned programs = 0, saturated = 0, parsed = 0;
            unsigned drawsBy[3] = {};                          // fixed function, saturated programs, unclamped programs (scene and proxy)
            {
                std::lock_guard<std::mutex> lock(s_mutex);
                programs = static_cast<unsigned>(s_entries.size());
                for (const Entry &e : s_entries)
                {
                    parsed += e.info.valid ? 1u : 0u;
                    saturated += e.info.rgbSaturated ? 1u : 0u;
                    drawsBy[e.info.rgbSaturated ? 1 : 2] += e.counts.total();
                }
            }
            drawsBy[0] = s_fixedFunction.total();
            improvementReport(nullptr, "hdr measurement: %u pixel program(s) made (%u parsed, %u with rgb _sat); draws into the float targets: %u fixed function, %u "
                              "by _sat programs, %u by unclamped programs, %u by the plugin's; %u shot(s) dumped, %u frame(s) read back draw by draw (%u read "
                              "backs, %u failed)", programs, parsed, saturated, drawsBy[0], drawsBy[1], drawsBy[2], s_otherPrograms.total(), s_shots, s_censusFrames,
                              s_readBacks, s_readFailures);
            if (s_systemCopy)
            {
                s_systemCopy->Release();
                s_systemCopy = nullptr;
            }
            s_systemW = s_systemH = 0;
            for (Target &t : s_targets)
                t = Target();
            s_writes.clear();
            g_active = false;
            g_census = false;
        }
    }
}
