// plugin-internal state of the Direct3d9 graphics plugin (s207_r.dll, "Direct3d9_vsps")
// Direct3d9Internal.h -- shared declarations of the reconstructed Direct3d9 plugin.
//
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_INTERNAL_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_INTERNAL_H

#include "GraphicsApi.h"
#include "DllExportNames.h"            // the exe's export names per architecture
#include "Direct3d9Engine.h"           // the engine objects' and the plugin's own fields read by offset, per architecture
#include "AnisotropicFiltering.h"      // improvement (no original counterpart)
#include "Direct3d9Hdr.h"               // improvement (no original counterpart): the HDR output

#include <d3d9.h>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct ShaderBuildStatistics;                    // ShaderBuildStatistics.h
namespace ShaderCache { struct Digest; class Store; }

// --------------------------------------------------------------------------------------------------------- exe services
// The plugin calls the exe's exported services (the original binds them through the delay-loaded "DllExport.dll" = the exe).
// They are resolved once with GetProcAddress on the exe module under their original mangled names.
//
// The thiscall members (14 of them) are called through function pointers.  x86: a __fastcall pointer with a dummy second parameter -- `this` in ecx,
// the dummy in edx, the rest on the stack, callee pops: exactly the thiscall layout.  x64 has one calling convention, in which
// `this` is simply the first argument (rcx) and the parameters follow (rdx, r8, r9, the stack) -- the dummy would shift every argument by one register --
// so there the pointer is an ordinary function taking `this` first.  (None of the 14 returns a class by value, the one case where a member's hidden
// result pointer would follow `this` instead of preceding it.)  SWG_THIS_PARAM(type, name) declares the `this` parameter (plus the dummy on x86),
// SWG_THIS_ARG(pointer) passes it (plus nullptr for the dummy on x86).
#define SWG_THISCALL_POINTER
#define SWG_THIS_PARAM(type, name) type name
#define SWG_THIS_ARG(self) self
namespace Direct3d9
{
    struct Services
    {
        void (__cdecl *reportPrintf)(const char *, ...);                  // ?printf@Report@@SAXPBDZZ
        void (__cdecl *reportSetFlags)(int);                              // ?setFlags@Report@@SAXH@Z
        void (__cdecl *warning)(const char *, ...);                       // ?Warning@@YAXPBDZZ
        void (__cdecl *fatal)(const char *, ...);                         // ?Fatal@@YAXPBDZZ
        void (__cdecl *addStaticText)(const char *, ...);                 // ?addStaticText@CrashReportInformation@@SAXPBDZZ
        bool (__cdecl *getKeyBool)(const char *, const char *, bool);     // ?getKeyBool@ConfigFile@@SA_NPBD0_N@Z
        int  (__cdecl *getKeyInt)(const char *, const char *, int);       // ?getKeyInt@ConfigFile@@SAHPBD0H@Z
        bool (__cdecl *verboseHardwareLogging)();                         // ?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ
        void (__cdecl *setLastError)(const char *, const char *);         // ?setLastError@Graphics@@SAXPBD0@Z
        void (__cdecl *setTextureFormatSupported)(int format, bool);      // ?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z
        void *(__cdecl *memoryAllocate)(unsigned size, unsigned long owner, bool array, bool leakTest);   // ?allocate@MemoryManager@@SAPAXIK_N0@Z
        void (__cdecl *memoryFree)(void *, bool);                         // ?free@MemoryManager@@SAXPAX_N@Z
        void (SWG_THISCALL_POINTER *constructStaticIndexBuffer)(SWG_THIS_PARAM(void *, self), int numberOfIndices);   // ??0StaticIndexBuffer@@QAE@H@Z (thiscall)
        const float *(SWG_THISCALL_POINTER *getTransformObjectToWorld)(SWG_THIS_PARAM(const void *, object));         // ?getTransform_o2w@Object@@QBEABVTransform@@XZ (thiscall)
        void (SWG_THISCALL_POINTER *textureFetch)(SWG_THIS_PARAM(const void *, texture));                             // ?fetch@Texture@@QBEXXZ (thiscall)
        void (SWG_THISCALL_POINTER *textureRelease)(SWG_THIS_PARAM(const void *, texture));                           // ?release@Texture@@QBEXXZ (thiscall)
        const unsigned char *(__cdecl *textureFormatInfo)(int format);                               // ?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z (first byte = supported)
        bool (__cdecl *isFataling)();                                                                // ?isFataling@ExitChain@@SA_NXZ
        // StaticShader (engine class, thiscall exports): queries answered by the engine
        bool (SWG_THISCALL_POINTER *shaderContainsPrecalculatedVertexLighting)(SWG_THIS_PARAM(const void *, shader));
        bool (SWG_THISCALL_POINTER *shaderGetAlphaTestReferenceValue)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, unsigned char *out);
        bool (SWG_THISCALL_POINTER *shaderGetMaterial)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, void *material);
        bool (SWG_THISCALL_POINTER *shaderGetStencilReferenceValue)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, unsigned long *out);
        bool (SWG_THISCALL_POINTER *shaderGetTextureCoordinateSet)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, unsigned char *out);
        bool (SWG_THISCALL_POINTER *shaderGetTextureData)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, void *textureData);
        bool (SWG_THISCALL_POINTER *shaderGetTextureFactor)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, unsigned long *out);
        bool (SWG_THISCALL_POINTER *shaderGetTextureScroll)(SWG_THIS_PARAM(const void *, shader), unsigned long tag, void *textureScroll);
        void (SWG_THISCALL_POINTER *materialConstruct)(SWG_THIS_PARAM(void *, material));
        void (SWG_THISCALL_POINTER *materialDestruct)(SWG_THIS_PARAM(void *, material));
        void *(__cdecl *treeFileOpen)(const char *name, int priority, bool allowCache);              // ?open@TreeFile@@SAPAVAbstractFile@@PBDW4PriorityType@2@_N@Z
        // the exe's software x87 control word of the calling thread (Recon_GetX87ControlWord, DllExportNames.h); NULL when the host does not
        // export it (the plugin then reads its own module's word)
        unsigned short (__cdecl *x87ControlWord)();
        void (__cdecl *setX87ControlWord)(unsigned short word);              // Recon_SetX87ControlWord (NULL: not exported)
        bool ok;
    };
    extern Services svc;
    bool resolveServices();                                                  // replaces the original's delay-load hook
    // The x87 control word the x86 plugin reads from the hardware -- the thread's word, which on x86 the exe sets
    // (FloatingPointUnit) -- is per module on x64 (X87Precision.h); this is the EXE's word of the calling thread (svc.x87ControlWord), or the plugin's
    // own when the host does not export it.  Direct3d9Support.cpp.
    unsigned short hostX87ControlWord();
    // x86 Direct3D 9 loads the thread's x87 control word when it creates a device (CreateDevice, CreateDeviceEx) and when a plain
    // device is Reset (not ResetEx), because the plugin creates its devices without D3DCREATE_FPU_PRESERVE: exception masks all set, 24-bit precision,
    // round to nearest, the infinity control kept -- w64c_02_plugin_device_test checks it on x86 (0x027f, 0x037f, 0x0b7f, 0x0f7f, 0x0e72, 0x0340 ->
    // 0x007f; 0x1b7f -> 0x107f; presents and frames leave the word alone).  x64 Direct3D has no x87 state of ours to set, so the x64 plugin applies the
    // same change to the exe's word (Recon_SetX87ControlWord): the x64 client then computes with the word the x86 client has after the same calls.
    // Direct3d9Support.cpp; called after a successful device creation / Reset (Direct3d9Device.cpp).
    void applyDirect3dFpuSetup(DWORD behaviorFlags);
    extern DWORD deviceBehaviorFlags;                                        // the flags the current device was created with
#define SWG_X64_DIRECT3D_FPU_SETUP(hr) do { if (SUCCEEDED(hr)) Direct3d9::applyDirect3dFpuSetup(Direct3d9::deviceBehaviorFlags); } while (false)

    // Improvement (no original counterpart; Direct3d9Support.cpp): the plugin's one reader and one log line of [ClientImprovements].  The DLL
    // cannot link src/shared/clientImprovements, so it reads the keys through the exe's ConfigFile::getKeyBool export with ClientImprovements::isOn's rule:
    // improvementOn(key) = enabled && key, both default 1, `key` not read when enabled=0, false without the export (fastRendering, shaderCache,
    // dpiAware).  improvementReport writes "Direct3d9 [ClientImprovements] <key>: <text>" (key NULL: "... <text>") into the client log with
    // Report::setFlags(RF_log) + Report::printf; nothing at all without the printf export.  Tests that classify these lines match "<key>:".
    bool improvementOn(const char *key);
    void improvementReport(const char *key, const char *format, ...);
    void improvementReportV(const char *key, const char *format, va_list ap);
    // The word of [ClientImprovements] <key> (the exports read a word as 0): read again from the configuration the exe read -- swgemu.cfg of the working
    // directory with its .include files (the same ConfigFile class, src/shared/config), then the command line's  -s <Section> <key=value>  overrides in
    // their order (the exe appends each after swgemu.cfg, so the last one wins).  Empty: not set.  `source` names where it came from, for the log line.
    // Used for renderer (Direct3d9Renderer.cpp), renderScaleFilter and aa (Direct3d9SceneSettings.h).
    std::string improvementWord(const char *key, std::string &source);
    // The configuration improvementWord reads is loaded once and kept: installDevice and removeDevice call this to read it again at the next word.
    void improvementWordsReload();

    // The renderer line (x64 only, new code).  Direct3d9Renderer.cpp installs the hook; the device code calls noteRendererInUse once the adapter is
    // identified.  The hook writes the "renderer:" log line (Direct3D 9 or Vulkan, device, driver, and after a fallback the reason) and a "Renderer:" line
    // of the crash report.  Without a hook (x86, x64 built without SWG_VULKAN) nothing is logged or added.
    typedef void (*RendererNoteHook)(const char *d3dDescription, unsigned driverA, unsigned driverB, unsigned driverC, unsigned driverD);
    void setRendererNoteHook(RendererNoteHook hook);
    void noteRendererInUse(const char *d3dDescription, unsigned driverA, unsigned driverB, unsigned driverC, unsigned driverD);
    // The device search found no device on `object`.  True when `object` came from the renderer hook (a DXVK object): that renderer is then given up for the
    // rest of the process (the factory hands out the system's Direct3D 9 object from then on) and the device code searches again on a new object.
    // Without a hook: false.
    typedef bool (*RendererSearchFailedHook)(IDirect3D9 *object);
    void setRendererSearchFailedHook(RendererSearchFailedHook hook);
    bool rendererSearchFailed(IDirect3D9 *object);
    // HDR output (x64 only, new code; Direct3d9Hdr.h): true when `object` is the Direct3D 9 object the renderer hook handed out (DXVK's) -- the plugin knows
    // it without a call on the object.  *fallbackReason (when not NULL): why renderer=vulkan fell back to Direct3D 9, or "" when it did not (or was not
    // asked for).  Without a hook (x64 built without SWG_VULKAN): false, "".
    typedef bool (*RendererObjectIsDxvkHook)(IDirect3D9 *object, const char **fallbackReason);
    void setRendererObjectIsDxvkHook(RendererObjectIsDxvkHook hook);
    bool rendererObjectIsDxvk(IDirect3D9 *object, const char **fallbackReason);

    // Fatal("... %d", hr & 0xffff): every original error path. (The original Fatal never returns; test hosts raise from it.)
    void fatalHr(const char *format, HRESULT hr);

    // The plugin's operator new / delete: MemoryManager::allocate(size, <caller's return address>, false, true)
    // and MemoryManager::free(p, false) when p != NULL.
    void *engineAllocate(unsigned size);
    void engineFree(void *p);
}

// D3DX is a third-party runtime that the original linked statically. Its surface functions (D3DXLoadSurfaceFromSurface, D3DXSaveSurfaceToFileA) are
// reconstructed on plain Direct3D 9 in SurfaceConvert.cpp (no d3dx9_NN.dll is loaded any more); the JPEG encoder behind screenShot is the vendored libjpeg 6b
// (ScreenShotJpeg.cpp). Only the HLSL compiler below still comes from the original dll.
namespace Direct3d9
{
    // The HLSL compiler of the "//hlsl" vertex programs.  They need the 2005 D3DX compiler that is linked statically into the original s207_r.dll (the system
    // d3dx9_43 HLSL front end rejects them: reserved words, register annotations, def pragmas), so the original plugin dll is the runtime dependency that
    // provides D3DXCompileShader -- the same way Mss32.dll provides the audio and dpvs.dll the visibility code.  The dll is found next to the
    // executable (or through SetDllDirectory), loaded on the first HLSL program and released by remove().  The "//asm" programs do not need it: they go
    // through ShaderAssembler (our D3DXAssembleShader, byte-identical to the original's).
    struct ShaderCompiler
    {
        HRESULT (WINAPI *compile)(const char *source, UINT length, const void *defines, void *include, const char *function, const char *profile,
                                  DWORD flags, void **shader, void **errors, void **constantTable);
    };
    const ShaderCompiler *shaderCompiler();            // NULL when the provider dll is not available
    HMODULE shaderCompilerModule();                    // the provider dll (NULL before shaderCompiler() found it)
    // On x64 the provider is the 32-bit helper process (src/tools/hlslHelper); this is the path of the original s207_r.dll it loads
    // (NULL when the helper is not in use) -- the shader cache keys on that file, as on x86
    const wchar_t *shaderCompilerFile();
    // [ClientImprovements] hlslInProcess (default 1; no original counterpart): the compiler is a 64-bit dll of the system called in this process
    // (src/tools/hlslHelper/HlslInProcess.h) and not the helper.  shaderCompilerFile() is then that dll's file.  Valid after shaderCompiler().
    bool shaderCompilerInProcess();
    void releaseShaderCompiler();
}

// ------------------------------------------------------------------------------------------------------ configuration
namespace Direct3d9
{
    // [Direct3d9] ConfigFile values, read by readConfig at install time.
    struct ConfigData
    {
        int  adapter;                       // "adapter" default -1
        bool useReferenceRasterizer;
        bool usePureDevice;
        bool disableVertexAndPixelShaders;
        int  shaderCapabilityOverride;
        bool allowTearing;
        int  fullscreenRefreshRate;
        bool disableMultiStreamVertexBuffers;
        bool screenShotBackBuffer;
        bool createShaders;
        int  dynamicVertexBufferSize;
        int  dynamicIndexBufferSize;
        int  maxVertexShaderVersion;
        int  maxPixelShaderVersion;
        bool discardDynamicBuffersAtBeginning;
        int  vertexProcessingMode;
    };
    extern ConfigData config;
    void readConfig();

    // Direct3d9Support.cpp -- format tables
    const char *formatName(int d3dFormat);
    int adapterFormatFor(int d3dFormat);
    const int *colorFormatCandidates(int colorBits, int alphaBits);
    int depthBitsOf(int d3dDepthFormat);
    int stencilBitsOf(int d3dDepthFormat);
    const int *depthFormatCandidates(int depthBits, int stencilBits);
}

// ---------------------------------------------------------------------------------------------------- device / frame state
namespace Direct3d9
{
    extern IDirect3D9 *d3d;
    extern IDirect3DDevice9 *device;
    extern IDirect3DDevice9 *renderDevice;   // copy of `device` made by the render-state layer, used by the state caches
    extern D3DPRESENT_PARAMETERS presentParameters;
    extern D3DCAPS9 caps;
    extern D3DADAPTER_IDENTIFIER9 adapterIdentifier;
    extern HWND window;
    extern int screenWidth, screenHeight;
    extern bool windowed;
    extern bool engineOwnsWindow;
    extern bool borderlessWindow;
    extern int windowX, windowY;
    extern void (__cdecl *windowedModeChanged)(bool);
    extern bool displayModeChangedFlag;
    extern bool deviceWasReset;
    extern bool installedFlag;
    extern bool noPixelShadersHook;          // install decided that slot 57 (setAlphaFadeOpacity) becomes a bare `ret`
    extern unsigned adapterOrdinal;
    extern int adapterFormat;
    extern int backBufferFormat;
    extern int depthStencilFormat;
    extern D3DDISPLAYMODE displayMode;
    extern int videoMemoryMegabytes;         // initial value 32 when DirectDraw cannot report it
    extern int shaderCapability;             // keeps its value across remove/install, like the original's .bss
    extern bool depthBufferPresent;
    extern bool stencilBufferPresent;
    extern bool streamOffsetsSupported;
    extern float elapsedTimeSum;
    extern int updateCounter;
    extern unsigned char gammaTable[256];

    bool installDevice(Gl_install *glInstall);
    void removeDevice();
    bool desktopCompatible();
    void positionWindow();
    void fillPresentParametersForMode();
    void resizeDevice(int width, int height);
    void setWindowedModeImpl(bool wantWindowed, bool force);
    void applyGamma(float brightness, float contrast, float gamma);
    bool presentImpl(bool windowedPresent, HWND hwnd, int w, int h);
    void deviceLostHandlers();
    void deviceRestoredHandlers();
    void resetAndRestoreAfterLoss();
    // improvement (Direct3d9Hdr.h): the Reset of the device as it stands (ResetEx retried on 9Ex, Reset on the plain device), through the plugin's
    // wrappers -- a refused A16B16G16R16F back buffer is retried with the game's format, a success tells the HDR output (afterReset)
    HRESULT resetForHdr();
    // improvement: a route change of the HDR output at api_beginScene -- the lost handlers, the route's back buffer format, the Reset, the restored handlers
    void routeChangeReset();

    void addDeviceLostCallback(GlCallbackFunction f);
    void removeDeviceLostCallback(GlCallbackFunction f);
    void addDeviceRestoredCallback(GlCallbackFunction f);
    void removeDeviceRestoredCallback(GlCallbackFunction f);
}

// ------------------------------------------------------------------------------------------------- render state caches
namespace Direct3d9
{
    extern unsigned renderStateCache[256];
    extern unsigned textureStageCache[8][33];
    extern unsigned samplerCache[16][14];
    class TextureDataBase;                       // Direct3d9_TextureData (Direct3d9Texture.cpp; only its D3D texture pointer at +8 is used here)
    extern const void *boundTexture[16];         // last Direct3d9_TextureData bound per stage
    extern int streamCount;
    struct StreamSource { void *vertexBuffer; int offset; int stride; };
    extern StreamSource *streamCache;
    extern IDirect3DIndexBuffer9 *currentIndexBuffer;
    extern void *currentVertexDeclaration;
    extern void *currentVertexShader;
    extern void *currentPixelShader;

    void setRenderState(unsigned state, unsigned value);                     // unconditional, updates the cache
    inline void setRenderStateCached(unsigned state, unsigned value)         // the inlined `if (cache[s] != v) { cache[s] = v; Set...; Fatal }`
    {
        if (renderStateCache[state] != value) setRenderState(state, value);
    }
    void setTextureStageState(int stage, int type, unsigned value);
    void setSamplerState(int sampler, int type, unsigned value);
    void setVertexShaderConstantF(unsigned reg, const float *data, unsigned count4);
    void setPixelShaderConstantF(unsigned reg, const float *data, unsigned count4);
    void setStreamSourceRaw(int stream, void *vb, unsigned offset, unsigned stride);
    void setTextureStage(int stage, const void *textureData, IDirect3DBaseTexture9 *d3dTexture);
    void initRenderStateLayer(int maxStreams);
    void shutdownRenderStateLayer();
    void unbindDeviceResources();
    void restoreRenderStates();
    void uploadDefaultShaderConstants();
}

// ----------------------------------------------------------------------------------------- transforms, lights, fog, draws
namespace Direct3d9
{
    extern int viewportX, viewportY, viewportWidth, viewportHeight;
    extern uint32_t viewportMinZBits, viewportMaxZBits;               // float bit patterns

    // frame-global drawing state set by the shader pass code (Direct3d9_StaticShaderData / setStaticShader)
    extern bool alphaFadeBloomDirty;         // a pixel shader constant 7 upload is pending
    extern bool alphaFadeEnabled;
    extern uint8_t passColorWriteMask;
    extern uint8_t passAlphaTestReference;
    extern uint8_t passAlphaBlendEnable;
    extern float alphaFadeConstant[4];       // c0 = fade on/off, c1 = bloom flag, c3 = opacity

    extern float projectionMatrix[16];
    extern float viewMatrix[16];
    extern float viewProjectionMatrix[16];
    extern float objectToWorldMatrix[16];
    extern bool matricesDirty;
    extern int streamsUsed;
    extern void *quadIndexBuffer;
    extern IDirect3DIndexBuffer9 *drawIndexD3dBuffer;
    extern const void *badVertexShaderStaticShader;
    extern uint32_t fogColor;
    void setViewportImpl(int x, int y, int w, int h, uint32_t minZBits, uint32_t maxZBits);
    void setScissorRectImpl(bool enabled, int x, int y, int w, int h);
    void setWorldToCameraTransformImpl(const float *transform12, const float *cameraPosition3);
    void setProjectionMatrixImpl(const float *matrix16);
    void setFogImpl(bool enabled, float density, const uint32_t *color);
    void setObjectToWorldTransformAndScaleImpl(const float *transform12, const float *scale3);
    void setAlphaFadeOpacityImpl(bool enabled, float opacity);
    void setBloomEnabledImpl(bool enabled);
    void setLightsImpl(const StlportLightVector &lights);
    void resetLightSelection();
    void setVertexShaderUserConstantsImpl(int index, float c0, float c1, float c2, float c3);
    void setPixelShaderUserConstantsImpl(const float *constants, int count);
    void setLightingStyle(bool style);
    void setAmbientBase(float r, float g, float b, float a);                 // written by the static shader pass code
    void multiplyMatrices(float *out, const float *a, const float *b);       // D3DXMatrixMultiply (statically linked D3DX)

    // draw calls; `current vertex/index range` is set by setVertexBuffer / setIndexBuffer
    extern int drawVertexBase;               // first vertex of the current buffer inside the Direct3D buffer
    extern int drawVertexCount;
    extern int drawIndexStart;
    extern int drawIndexCount;
    extern int quadIndexCapacity;            // quads the shared quad index buffer holds
    void createQuadIndexBuffer(int quadCount);
    void destroyQuadIndexBuffer();                                           // part of removeDevice
    void setIndexBufferImpl(const void *hardwareIndexBuffer);
    void setVertexBufferImpl(const void *hardwareVertexBuffer);
    void setVertexBufferVectorImpl(const void *vertexBufferVector);
    void drawPointList();  void drawLineList();  void drawLineStrip();  void drawTriangleList();  void drawTriangleStrip();  void drawTriangleFan();
    void drawQuadList();
    void drawIndexedPointList();  void drawIndexedLineList();  void drawIndexedLineStrip();  void drawIndexedTriangleList();
    void drawIndexedTriangleStrip();  void drawIndexedTriangleFan();
    void drawPartial(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount);
    void drawPartialIndexed(D3DPRIMITIVETYPE type, int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
}

// ------------------------------------------------------------------------------- buffers, render targets, cursor, textures
class DynamicIndexBufferGraphicsData;  class StaticIndexBufferGraphicsData;  class DynamicVertexBufferGraphicsData;
class TextureGraphicsData;  class ShaderImplementationPassPixelShaderProgramGraphicsData;
class ShaderImplementationGraphicsData;  class StaticShaderGraphicsData;  class ShaderImplementationPassVertexShaderGraphicsData;
class StaticVertexBufferGraphicsData;  class VertexBufferVectorGraphicsData;
namespace Direct3d9
{
    // Direct3d9Buffers.cpp
    const void *vertexFormatDescriptor(const uint32_t *format);
    IDirect3DVertexDeclaration9 *vertexDeclarationFor(const uint32_t *const *formats, int streams);
    void removeVertexFormatCaches();
    IDirect3DVertexBuffer9 *dynamicVertexD3dBuffer();
    IDirect3DIndexBuffer9 *dynamicIndexD3dBuffer();
    int getMaximumStreamCount();
    void releaseScratchBuffer();
    void installDynamicIndexBuffer();  void removeDynamicIndexBuffer();
    void createDynamicIndexBuffer();   void releaseDynamicIndexBuffer();
    void beginFrameDynamicIndexBuffer();
    void installDynamicVertexBuffer();  void removeDynamicVertexBuffer();
    void createDynamicVertexBuffer();   void releaseDynamicVertexBuffer();
    void beginFrameDynamicVertexBuffer();
    void installStaticIndexBufferManager();  void removeStaticIndexBufferManager();
    void installStaticVertexBufferManager(); void removeStaticVertexBufferManager();
    ::DynamicIndexBufferGraphicsData *createDynamicIndexBufferData();                                    // slot 65
    ::StaticIndexBufferGraphicsData *createStaticIndexBufferData(const void *engineBuffer);              // slot 64
    ::DynamicVertexBufferGraphicsData *createDynamicVertexBufferData(const void *engineBuffer);          // slot 60
    ::StaticVertexBufferGraphicsData *createStaticVertexBufferData(const void *engineBuffer);            // slot 59
    ::VertexBufferVectorGraphicsData *createVertexBufferVectorData(const void *engineVector);            // slot 61

    // Direct3d9Device.cpp
    void installRenderTargetSupport();  void removeRenderTargetSupport();
    void setRenderTargetImpl(const void *texture, int cubeFace, int mipmapLevel);
    bool copyRenderTargetToNonRenderTargetTextureImpl();
    bool screenShotImpl(int format, int quality, const char *fileName);
    bool setMouseCursorImpl(const void *texture, int hotSpotX, int hotSpotY);
    bool showMouseCursorImpl(bool visible);

    // Direct3d9Texture.cpp
    void installTextureManager();  void removeTextureManager();
    ::TextureGraphicsData *createTextureData(const void *engineTexture, const int *runtimeFormats, int numberOfRuntimeFormats);   // slot 69
    void setGlobalTextureImpl(uint32_t tag, const void *texture);
    void releaseAllGlobalTextures();
    void **findGlobalTextureSlot(uint32_t tag);
    bool isGlobalTextureTag(uint32_t tag);
    unsigned textureFormatToD3d(int engineFormat);                                                       // the table (read by Direct3d9Ex.cpp)

    // Direct3d9Shader.cpp
    ::ShaderImplementationPassPixelShaderProgramGraphicsData *createPixelShaderProgramData(const void *engineProgram);   // slot 71
    ::ShaderImplementationGraphicsData *createShaderImplementationData(const void *engineShaderImplementation);          // slot 40
    ::StaticShaderGraphicsData *createStaticShaderData(const void *engineStaticShader);                                   // slot 41
    ::ShaderImplementationPassVertexShaderGraphicsData *createVertexShaderData(const void *engineVertexShader);          // slot 70
    void setStaticShaderImpl(const void *engineStaticShader, int pass);
    void removeShaderIncludeCache();
    void installShaderIncludeCache();
    extern bool shaderCompileTracesTokens;

    // Improvement (no original counterpart): GPU skinning (Direct3d9Skinning.cpp, Recon_GetSkinningApi; GpuSkinningApi.h)
    extern bool skinningActive;                       // a skinned draw is active: applyPass sets the skinned variants of the vertex programs
    extern unsigned skinningLayoutKey;                // its SkinningShaderRewriter layout key
    const int skinningPaletteBase = 96;               // c96 ..: above every constant the engine sets (c0 .. c59, c95) and every vertex program reads
    const int skinningPaletteBones = 53;              // (256 - 96) / 3
    void endSkinning();                               // every setVertexBuffer / setVertexBufferVector (Direct3d9Draw.cpp)
    void noteSkinnedVariant(bool built);
    void noteSkinningMiss(const char *program);       // a skinned draw selected a pass without a skinned variant (isStaticShaderSkinnable said yes before)
    bool staticShaderSupportsSkinning(const void *engineStaticShader, unsigned layoutKey);   // Direct3d9Shader.cpp
    void refreshVertexShaderForSkinning();                                                   // Direct3d9Shader.cpp
    bool currentPassHasSkinnedVertexShader();                                                // Direct3d9Shader.cpp (true when no pass is selected)

    // Improvement (no original counterpart): the shader cache and the shader build measurement (Direct3d9ShaderBuild.cpp, ShaderCache.h)
    namespace ShaderBuild
    {
        const unsigned kAssemblerVersion = 1;         // part of the "//asm" programs' keys (with the plugin file's SHA-256): raise it when ShaderAssembler's output changes
        const unsigned kRewriterVersion = 1;          // the same for SkinningShaderRewriter's output
        void readConfig();                            // installDevice: [ClientImprovements] enabled / shaderCache, SWG_SHADER_STATS
        void install();                               // installDevice: the statistics start, the cache opens (once per process)
        void remove();                                // removeDevice: the summary line
        void report(const char *format, ...);         // "Direct3d9 [ClientImprovements] <text>" into the client log
        bool cacheActive();
        bool timing();                                // the cache is in use or SWG_SHADER_STATS=1: the steps are measured
        bool verbose();                               // SWG_SHADER_STATS=1: every build is logged
        ShaderBuildStatistics &statistics();
        void updateStoreCounters();
        uint64_t includeGeneration();                 // changes whenever the include cache may hold other files (install, removeShaderIncludeCache)
        void includeCacheChanged();
        class Timer                                   // run = false: no clock read at all, ms() = 0 (the v1.0 path)
        {
        public:
            explicit Timer(bool run = true);
            double ms() const;
        private:
            bool m_run;
            LARGE_INTEGER m_start;
        };
        void addBuildTime(double ms);                 // a build step of the current frame
        void frameBoundary();                         // every present
        enum Source { kAssembled = 0, kCompiled = 1, kFromMemory = 2, kFromDisk = 3 };
        void noteVertexProgram(const char *name, unsigned mask, Source source, double buildMs, double lookupMs, double storeMs, double createMs, bool duplicate);
        void noteSkinnedVariant(const char *name, unsigned layoutKey, bool rewritten, double rewriteMs, double lookupMs, double storeMs, double createMs);
        void notePixelShader(double createMs);
        bool noteBuilt(const ShaderCache::Digest &key);   // SWG_SHADER_STATS: true when this process built the key before
        ShaderCache::Store *store();                  // NULL unless the cache is in use
        const ShaderCache::Digest *pluginIdentity();  // NULL when the plugin's own file can not be read
        const ShaderCache::Digest *compilerIdentity(HMODULE provider);
        const ShaderCache::Digest *compilerIdentityForFile(const wchar_t *path);   // the identity of the original s207_r.dll file (the HLSL helper's dll)
        const ShaderCache::Digest *compilerIdentityInProcess(const wchar_t *path);  // the identity of the 64-bit compiler dll called in process (hlslInProcess)
        ShaderCache::Digest programKey(const ShaderCache::Digest *identity, unsigned kind, const char *source, unsigned length,
                                       const std::vector<std::pair<const char *, const char *>> &macros, const char *profile, const char *entryPoint);
        ShaderCache::Digest skinnedKey(const ShaderCache::Digest *identity, const uint32_t *tokens, size_t count, unsigned layoutKey, int paletteBase, int paletteBones);
    }

    // Improvement (no original counterpart): anisotropic minification for the textures of 3D world surfaces
    // ([ClientImprovements] anisotropicFiltering; Direct3d9Anisotropic.cpp, the rule in AnisotropicFiltering.h)
    namespace Anisotropic
    {
        extern unsigned level;                        // the MAXANISOTROPY of the stages that qualify; 0 = off: the stage builder runs the v1.0 code only
        void readConfig();                            // installDevice, next to Ex::readConfig
        void deviceCreated();                         // installDevice, after GetDeviceCaps: the level the device allows, the log line
        void adjustStage(std::vector<std::pair<unsigned, unsigned>> &samplerStates, const AnisotropicFiltering::Stage &facts);   // the stage builder
        void removeDevice();                          // removeDevice: the summary line
        unsigned statistics(unsigned *counts, int count);   // Recon_GetAnisotropicFiltering
    }

    // Direct3d9RenderState.cpp
    extern const void *currentShaderImplementation;
    extern int currentShaderImplementationPass;
    extern const void *currentStaticShader;
    extern int currentStaticShaderPass;
    void resetCurrentShaderImplementation();
    void resetCurrentStaticShader();
    void clearTextureReferences(const void *textureData);
}

#endif
