// SetupClientGraphics::install up to TextureList, plus the engine seams clientGraphics needs
// ClientGraphicsSetup.cpp -- see ClientGraphicsSetup.h.
//
//
// GraphicsHost (Os window part): the Os window procedure (src/shared/foundation/OsWindow.cpp) calls the handlers that Graphics registers in the
// Os hook slots: window activated, hardware mouse cursor query, other adapter rectangles, window restored / moved
// display mode changed.
#include "ClientGraphicsSetup.h"

#include "AbstractFile.h"
#include "AutomatedDesktop.h"
#include "ConfigFile.h"
#include "DllExport.h"
#include "Material.h"
#include "ShaderHost.h"
#include "ShaderEffectList.h"
#include "ShaderImplementation.h"
#include "ShaderImplementationList.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "StaticShaderTemplate.h"
#include "SwitchShader.h"
#include "SwitchTextureShader.h"
#include "ConfigSharedFoundation.h"
#include "Fatal.h"
#include "Os.h"
#include "LocalMachineOptionManager.h"
#include "Log.h"
#include "MemoryManager.h"
#include "TreeFile.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShaderPrimitiveSet.h"
#include "CustomizableShaderTemplate.h"
#include "CellProperty.h"

#include "Iff.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
    // Texture::fetch / Texture::release as plain functions, the CellProperty texture hooks
    void cellTextureFetch(const Texture *texture) { texture->fetch(); }
    void cellTextureRelease(const Texture *texture) { texture->release(); }
    HWND            s_window = nullptr;
    const TreeFile *s_vfs = nullptr;
    int             s_screenShotNumber = 0;

    // The Os window part (src/shared/foundation/OsWindow.cpp) owns the window, the activation state and the 13 hook slots; Graphics registers its handlers in
    // them exactly as the retail Graphics::install / remove do.
    HWND__ *hostGetWindow() { return s_window; }
    bool hostEngineOwnsWindow() { return Os::isWindowCreatedByOs(); }     // true when Os created the window (installWindow)
    bool hostIsApplicationActive() { return Os::isApplicationActive(); }
    void hostSetWindowActivatedHandler(GraphicsHost::Handler h) { Os::setActivateHookFunction(h); }
    void hostSetHardwareMouseCursorQuery(GraphicsHost::Query q) { Os::setIsHardwareMouseCursorEnabledHookFunction(q); }
    void hostSetOtherAdapterRectsHandler(void *h) { Os::setGetOtherAdapterRectsHookFunction(reinterpret_cast<Os::RectListHook>(h)); }
    void hostSetWindowPositionHandler(GraphicsHost::Handler h) { Os::setWindowRestoredHookFunction(h); }
    // An automated (headless) run does not react to WM_DISPLAYCHANGE.  The Direct3d9 plugin turns the message into a flag and its next BeginScene
    // Present asks the desktop (GetAdapterDisplayMode, desktopCompatible); while the desktop changes mode (a monitor going to sleep, a lock, another program's
    // full screen mode ending: any of them broadcasts the message to the hidden test window too) the adapter answers D3DERR_DEVICELOST, which is a Fatal (exit code 8,
    // "GetAdapterDisplayMode failed 2152") in the middle of a replay and, when the answer is "too small", a switch to full screen.  The hidden window of a test has no
    // use for either; interactive runs keep the original behaviour.
    void hostSetDisplayModeChangedHandler(GraphicsHost::Handler h)
    {
        if (h && AutomatedDesktop::isHeadless())
        {
            Log::write("GraphicsHost: automated run, the display mode change message (WM_DISPLAYCHANGE) is ignored");
            Os::setDisplayModeChangedHookFunction(nullptr);
            return;
        }
        Os::setDisplayModeChangedHookFunction(h);
    }

    // LocalMachineOptionManager::registerOption (swg_shared_utility_services)
    void hostRegisterFloatOption(float *variable, const char *section, const char *name) { LocalMachineOptionManager::registerOption(*variable, section, name); }
    void hostRegisterIntOption(int *variable, const char *section, const char *name) { LocalMachineOptionManager::registerOption(*variable, section, name); }

    bool fileSourceOpen(const char *fileName, std::vector<uint8_t> &data) { return s_vfs != nullptr && s_vfs->open(fileName, data); }
    bool fileSourceIsLoggingFiles() { return false; }           // TreeFile::isLoggingFiles: always false in the shipped client

    // ---- DllExport StaticShader getters --------------------------------------------------------------------------------------------
    // The plugin imports them with unsigned long tags (?getMaterial@StaticShader@@QBE_NKAAVMaterial@@@Z ...); the reconstruction's
    // StaticShader uses Tag (unsigned int), the same 32-bit value, so DllExportAbi.cpp exports the original names and forwards here.
    const StaticShader &shaderOf(const void *shader) { return *static_cast<const StaticShader *>(shader); }
    bool hookContainsPrecalculatedVertexLighting(const void *shader) { return shaderOf(shader).containsPrecalculatedVertexLighting(); }
    bool hookGetAlphaTestReferenceValue(const void *shader, unsigned long tag, unsigned char *out) { return shaderOf(shader).getAlphaTestReferenceValue(static_cast<Tag>(tag), *out); }
    bool hookGetMaterial(const void *shader, unsigned long tag, void *material) { return shaderOf(shader).getMaterial(static_cast<Tag>(tag), *static_cast<Material *>(material)); }
    bool hookGetStencilReferenceValue(const void *shader, unsigned long tag, unsigned long *out)
    {
        uint32_t value = static_cast<uint32_t>(*out);
        const bool result = shaderOf(shader).getStencilReferenceValue(static_cast<Tag>(tag), value);
        *out = value;
        return result;
    }
    bool hookGetTextureCoordinateSet(const void *shader, unsigned long tag, unsigned char *out) { return shaderOf(shader).getTextureCoordinateSet(static_cast<Tag>(tag), *out); }
    bool hookGetTextureData(const void *shader, unsigned long tag, void *textureData)
    {
        return shaderOf(shader).getTextureData(static_cast<Tag>(tag), *static_cast<StaticShaderTemplate::TextureData *>(textureData));
    }
    bool hookGetTextureFactor(const void *shader, unsigned long tag, unsigned long *out)
    {
        uint32_t value = static_cast<uint32_t>(*out);
        const bool result = shaderOf(shader).getTextureFactor(static_cast<Tag>(tag), value);
        *out = value;
        return result;
    }
    bool hookGetTextureScroll(const void *shader, unsigned long tag, void *textureScroll)
    {
        return shaderOf(shader).getTextureScroll(static_cast<Tag>(tag), *static_cast<StaticShaderTemplate::TextureScroll *>(textureScroll));
    }

    // ---- TreeFile::open as the graphics plugin uses it ----------------------------------------------------------------------------
    // The plugin (vertex shader #include files, Direct3d9Shader.cpp) calls the AbstractFile TreeFile::open returns through its original vtable layout: slot 0
    // deleting destructor, slot 2 length, slot 9 read the whole file into a buffer the caller frees through MemoryManager::free(p, true) (free(), see
    // DllExportAbi.cpp).  The reconstruction's TreeFile hands out byte vectors, so the file is an AbstractFile (the program's one class, src/shared/sharedFile/
    // abstractFile, whose MSVC vtable has the original slot order 0 dtor .. 9 readEntireFileAndClose) over those bytes.  this used to be a hand-made
    // vtable array emulating that layout.  readEntireFileAndClose is overridden only for the allocator: the plugin frees the buffer with MemoryManager::free,
    // which is free() in DllExportAbi.cpp, so it comes from malloc (one extra NUL byte past the end for the text includes).
    class PluginTreeFile : public AbstractFile
    {
    public:
        PluginTreeFile() : AbstractFile(PriorityData), m_pos(0) {}
        std::vector<uint8_t> &bytes() { return m_bytes; }
        bool isOpen() const override { return true; }
        int  length() const override { return static_cast<int>(m_bytes.size()); }                                          // slot 2
        int  tell() const override { return static_cast<int>(m_pos); }
        bool seek(SeekType seekType, int offset) override
        {
            const long long base = seekType == SeekBegin ? 0 : seekType == SeekCurrent ? static_cast<long long>(m_pos) : static_cast<long long>(m_bytes.size());
            const long long target = base + offset;
            if (target < 0 || target > static_cast<long long>(m_bytes.size()))
                return false;
            m_pos = static_cast<size_t>(target);
            return true;
        }
        int  read(void *destinationBuffer, int numberOfBytes) override
        {
            const size_t left = m_bytes.size() - m_pos;
            const size_t n = numberOfBytes <= 0 ? 0 : (static_cast<size_t>(numberOfBytes) < left ? static_cast<size_t>(numberOfBytes) : left);
            if (n)
                std::memcpy(destinationBuffer, &m_bytes[m_pos], n);
            m_pos += n;
            return static_cast<int>(n);
        }
        int  write(int, const void *) override { return 0; }
        void close() override {}
        unsigned char *readEntireFileAndClose() override                                                                   // slot 9
        {
            unsigned char *buffer = static_cast<unsigned char *>(std::malloc(m_bytes.size() + 1));
            if (!buffer)
                return nullptr;
            if (!m_bytes.empty())
                std::memcpy(buffer, &m_bytes[0], m_bytes.size());
            buffer[m_bytes.size()] = 0;
            close();
            return buffer;
        }
    private:
        std::vector<uint8_t> m_bytes;
        size_t m_pos;
    };
    void *hookTreeFileOpen(const char *name, int, bool)
    {
        PluginTreeFile *file = new PluginTreeFile;                                                                          // slot 0: its scalar deleting dtor
        if (s_vfs == nullptr || !s_vfs->open(name, file->bytes()))
        {
            delete file;
            return nullptr;
        }
        return static_cast<AbstractFile *>(file);
    }

    DllExportServices::EngineHooks makeEngineHooks()
    {
        DllExportServices::EngineHooks h = {};
        // constructStaticIndexBuffer / textureFetch / textureRelease: SwgClient exports the real classes (EngineExports.cpp)
        // getTransformObjectToWorld (Object): not wired yet -> UNIMPLEMENTED
        h.treeFileOpen = &hookTreeFileOpen;
        h.staticShaderContainsPrecalculatedVertexLighting = &hookContainsPrecalculatedVertexLighting;
        h.staticShaderGetAlphaTestReferenceValue = &hookGetAlphaTestReferenceValue;
        h.staticShaderGetMaterial = &hookGetMaterial;
        h.staticShaderGetStencilReferenceValue = &hookGetStencilReferenceValue;
        h.staticShaderGetTextureCoordinateSet = &hookGetTextureCoordinateSet;
        h.staticShaderGetTextureData = &hookGetTextureData;
        h.staticShaderGetTextureFactor = &hookGetTextureFactor;
        h.staticShaderGetTextureScroll = &hookGetTextureScroll;
        return h;
    }
    const DllExportServices::EngineHooks s_engineHooks = makeEngineHooks();

    // ---- ShaderHost (client-graphics-shaders) bound to the real clientGraphics classes -----------------------------------------------
    bool shaderLoadFile(const char *path, std::vector<uint8_t> &out) { return s_vfs != nullptr && s_vfs->open(path, out); }
    const Texture *shaderFetchTextureFromIff(Iff &iff) { return TextureList::fetch(iff); }
    const Texture *shaderFetchTextureByName(const char *name) { return TextureList::fetch(name); }
    void shaderTextureFetch(const Texture *texture) { texture->fetch(); }
    void shaderTextureRelease(const Texture *texture) { texture->release(); }
}

void ClientGraphicsSetup::installHost(HWND window, const TreeFile &vfs)
{
    s_window = window;
    s_vfs = &vfs;

    GraphicsHost host = {};
    host.getWindow = &hostGetWindow;
    host.engineOwnsWindow = &hostEngineOwnsWindow;
    host.isApplicationActive = &hostIsApplicationActive;
    host.setWindowActivatedHandler = &hostSetWindowActivatedHandler;
    host.setHardwareMouseCursorQuery = &hostSetHardwareMouseCursorQuery;
    host.setOtherAdapterRectsHandler = &hostSetOtherAdapterRectsHandler;
    host.setWindowPositionHandler = &hostSetWindowPositionHandler;
    host.setDisplayModeChangedHandler = &hostSetDisplayModeChangedHandler;
    host.registerFloatOption = &hostRegisterFloatOption;
    host.registerIntOption = &hostRegisterIntOption;
    host.noteModuleLoaded = nullptr;   // debug helper: not provided (the wrapper returns false, as the original with no callbacks)
    GraphicsHostServices::set(host);

    GraphicsFileSource source = {};
    source.openFile = &fileSourceOpen;
    source.isLoggingFiles = &fileSourceIsLoggingFiles;
    GraphicsFileSources::set(source);

    Graphics::setPluginFileNameFormat("recon_s2%02d_r.dll");   // never the original ".\\s2%02d_r.dll"
    DllExportServices::setEngineHooks(&s_engineHooks);
}

bool ClientGraphicsSetup::takeScreenShot()
{
    ++s_screenShotNumber;
    char name[32];
    _snprintf(name, sizeof(name) - 1, "screenShot%04d", s_screenShotNumber);
    name[sizeof(name) - 1] = 0;
    return Graphics::screenShot(name);
}

bool ClientGraphicsSetup::install(const ConfigFile &config)
{
    ConfigClientGraphics::Defaults defaults = {};
    defaults.rasterMajor = 5;
    defaults.windowed = false;
    defaults.screenWidth = 1024;
    defaults.screenHeight = 768;
    defaults.colorBufferBitDepth = -1;
    defaults.alphaBufferBitDepth = -1;
    defaults.zBufferBitDepth = -1;
    defaults.stencilBufferBitDepth = -1;
    ConfigClientGraphics::install(config, defaults);

    // data.useGraphics is 1 in the client; are empty functions in this build
    GraphicsOptionTags::install(config);
    if (!Graphics::install())
        return false;

    if (Graphics::getShaderCapability() < 0x101 || Graphics::getVideoMemoryInMegabytes() < 0x28 || MemoryManager::getLimit() < 0x104)
    {
        GraphicsOptionTags::set(0x444f5433, false);           // 'DOT3'
        if (ConfigSharedFoundation::getVerboseHardwareLogging())
            Log::write("Disabling DOT3");                     // Report::setFlags(2); Report::printf
    }

    // The shader system reaches Graphics / TextureList / ConfigClientGraphics directly in the original; bind its seam table to them.
    ShaderHost::setTreeFile(s_vfs);
    ShaderHost::Services &shaders = ShaderHost::services();
    shaders.loadFile = &shaderLoadFile;
    shaders.getShaderCapability = &Graphics::getShaderCapability;
    shaders.createShaderImplementationGraphicsData = &Graphics::createShaderImplementationGraphicsData;
    shaders.createStaticShaderGraphicsData = &Graphics::createStaticShaderGraphicsData;
    shaders.createVertexShaderData = &Graphics::createVertexShaderData;
    shaders.createPixelShaderProgramData = &Graphics::createPixelShaderProgramData;
    shaders.fetchTextureFromIff = &shaderFetchTextureFromIff;
    shaders.fetchTextureByName = &shaderFetchTextureByName;
    shaders.textureFetch = &shaderTextureFetch;
    shaders.textureRelease = &shaderTextureRelease;
    shaders.loadAllAssetsRegardlessOfShaderCapability = ConfigClientGraphics::getLoadAllAssetsRegardlessOfShaderCapability();
    shaders.enableLightScaling = ConfigClientGraphics::getEnableLightScaling();
    shaders.getPhase = &ShaderPrimitiveSorter::getPhase;

    Texture::install();
    hostRegisterIntOption(&s_screenShotNumber, "ClientGraphics", "screenShotNumber");
    TextureList::install();
    const Texture *environment = TextureList::fetchDefaultEnvironmentTexture();
    Graphics::setGlobalTexture(0x454e564d, *environment);      // 'ENVM'
    Graphics::setGlobalTexture(0x5f534b59, *environment);      // '_SKY'
    environment->release();

    // ShaderPrimitiveSorter: 12 phases and their tag / sort / draw time tables
    ShaderPrimitiveSorter::install(12);
    static const struct { Tag tag; int phase; } phaseTags[] = {
        { 0x454e5620, 0 }, { 0x54455252, 1 }, { 0x4d41494e, 2 }, { 0x424c4f42, 3 }, { 0x50524541, 4 }, { 0x414c5048, 5 }, { 0x424c4e44, 5 },
        { 0x57424c57, 6 }, { 0x57415452, 7 }, { 0x57414256, 8 }, { 0x50535441, 9 }, { 0x53484457, 10 }, { 0x4c415354, 11 } };   // 'ENV ' 'TERR' 'MAIN' 'BLOB' 'PREA' 'ALPH' 'BLND' 'WBLW' 'WATR' 'WABV' 'PSTA' 'SHDW' 'LAST'
    for (size_t i = 0; i < sizeof(phaseTags) / sizeof(phaseTags[0]); ++i)
        ShaderPrimitiveSorter::setPhase(phaseTags[i].tag, phaseTags[i].phase);
    static const ShaderPrimitiveSorter::Sort phaseSort[12] = {
        ShaderPrimitiveSorter::S_fifo, ShaderPrimitiveSorter::S_performance, ShaderPrimitiveSorter::S_performance, ShaderPrimitiveSorter::S_performance,
        ShaderPrimitiveSorter::S_performance, ShaderPrimitiveSorter::S_painters, ShaderPrimitiveSorter::S_painters, ShaderPrimitiveSorter::S_painters,
        ShaderPrimitiveSorter::S_painters, ShaderPrimitiveSorter::S_painters, ShaderPrimitiveSorter::S_fifo, ShaderPrimitiveSorter::S_fifo };
    for (int i = 0; i < 12; ++i)
        ShaderPrimitiveSorter::setPhaseSort(i, phaseSort[i]);
    for (int i = 0; i < 12; ++i)
        ShaderPrimitiveSorter::setPhaseDrawTime(i, i < 5 ? ShaderPrimitiveSorter::D_beforeNextPush : ShaderPrimitiveSorter::D_beforeCurrentPop);

    // shader system installs
    ShaderImplementation::install();
    ShaderImplementationList::install();
    ShaderEffectList::install();
    ShaderTemplateList::install();
    StaticShader::install();
    StaticShaderTemplate::install(true);                                            // Data byte +0x24 = 1: preload the vertex colour shader templates
    SwitchShaderTemplate::install();
    SwitchTextureShaderTemplate::install();
    // the steps at their original places.  LocalShaderPrimitives that outlive the ExitChain (a replay leaks its object world on purpose) are leaked by
    // ShaderPrimitiveSet::LocalShaderPrimitive::operator delete once the block manager is gone.
    ShaderPrimitiveSet::LocalShaderPrimitive::install();                            // MemoryBlockManager "ShaderPrimitiveSet::LocalShaderPrimitive::mbm"
    ShaderPrimitiveSetTemplate::install(config);                                    // config key; the two DebugFlags are not reconstructed
    CustomizableShaderTemplate::install();                                          // 'CSHD' shader template, MemoryBlockManager "CustomizableShaderTemplate"
    Graphics::setBadVertexShaderStaticShader(ShaderTemplateList::getBadVertexShaderStaticShader());
    CellProperty::setTextureHookFunctions(&cellTextureFetch, &cellTextureRelease);
    TextureList::addCleanupCallbackFunction(&CellProperty::releaseWorldCellEnvironmentTexture);
    // RenderWorld::install stays in SetupClientGame::install: it needs dpvs.dll (DpvsBridge::load) and the world seams that function binds first
    // (door creation, the cell object factory, the add-to-render-world hook), which this reconstruction binds there rather than statically as the original.

    // the tail run with or without graphics
    StaticVertexBuffer::install();
    DynamicVertexBuffer::install();
    SystemVertexBuffer::install();
    return true;
}
