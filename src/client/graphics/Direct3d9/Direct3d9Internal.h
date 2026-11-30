// plugin-internal state of the Direct3d9 graphics plugin (s207_r.dll, "Direct3d9_vsps")
// Direct3d9Internal.h -- shared declarations of the reconstructed Direct3d9 plugin.
//
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_INTERNAL_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_INTERNAL_H

#include "GraphicsApi.h"

#include <d3d9.h>
#include <cstdarg>
#include <cstdint>
#include <vector>

// --------------------------------------------------------------------------------------------------------- exe services
// The plugin calls the exe's exported services (the original binds them through the delay-loaded "DllExport.dll" = the exe, hook at
// of the delay load). They are resolved once with GetProcAddress on the exe module under their original mangled names.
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
        void (__fastcall *constructStaticIndexBuffer)(void *self, void *edx, int numberOfIndices);   // ??0StaticIndexBuffer@@QAE@H@Z (thiscall)
        const float *(__fastcall *getTransformObjectToWorld)(const void *object, void *edx);         // ?getTransform_o2w@Object@@QBEABVTransform@@XZ (thiscall)
        void (__fastcall *textureFetch)(const void *texture, void *edx);                             // ?fetch@Texture@@QBEXXZ (thiscall)
        void (__fastcall *textureRelease)(const void *texture, void *edx);                           // ?release@Texture@@QBEXXZ (thiscall)
        const unsigned char *(__cdecl *textureFormatInfo)(int format);                               // ?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z (first byte = supported)
        bool (__cdecl *isFataling)();                                                                // ?isFataling@ExitChain@@SA_NXZ
        // StaticShader (engine class, thiscall exports): queries answered by the engine
        bool (__fastcall *shaderContainsPrecalculatedVertexLighting)(const void *shader, void *edx);
        bool (__fastcall *shaderGetAlphaTestReferenceValue)(const void *shader, void *edx, unsigned long tag, unsigned char *out);
        bool (__fastcall *shaderGetMaterial)(const void *shader, void *edx, unsigned long tag, void *material);
        bool (__fastcall *shaderGetStencilReferenceValue)(const void *shader, void *edx, unsigned long tag, unsigned long *out);
        bool (__fastcall *shaderGetTextureCoordinateSet)(const void *shader, void *edx, unsigned long tag, unsigned char *out);
        bool (__fastcall *shaderGetTextureData)(const void *shader, void *edx, unsigned long tag, void *textureData);
        bool (__fastcall *shaderGetTextureFactor)(const void *shader, void *edx, unsigned long tag, unsigned long *out);
        bool (__fastcall *shaderGetTextureScroll)(const void *shader, void *edx, unsigned long tag, void *textureScroll);
        void (__fastcall *materialConstruct)(void *material, void *edx);
        void (__fastcall *materialDestruct)(void *material, void *edx);
        void *(__cdecl *treeFileOpen)(const char *name, int priority, bool allowCache);              // ?open@TreeFile@@SAPAVAbstractFile@@PBDW4PriorityType@2@_N@Z
        bool ok;
    };
    extern Services svc;
    bool resolveServices();                                                  // replaces the delay-load hook of the original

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
    void releaseShaderCompiler();
}

// ------------------------------------------------------------------------------------------------------ configuration
namespace Direct3d9
{
    // [Direct3d9] ConfigFile values, read at install time.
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
    void setWindowedModeImpl(bool windowed, bool force);
    void applyGamma(float brightness, float contrast, float gamma);
    bool presentImpl(bool windowedPresent, HWND hwnd, int w, int h);
    void deviceLostHandlers();
    void deviceRestoredHandlers();
    void resetAndRestoreAfterLoss();

    void addDeviceLostCallback(GlCallbackFunction f);
    void removeDeviceLostCallback(GlCallbackFunction f);
    void addDeviceRestoredCallback(GlCallbackFunction f);
    void removeDeviceRestoredCallback(GlCallbackFunction f);
}

// ------------------------------------------------------------------------------------------------- render state caches
namespace Direct3d9
{
    extern unsigned renderStateCache[256];       // index = D3DRENDERSTATETYPE
    extern unsigned textureStageCache[8][33];    // [stage][D3DTEXTURESTAGESTATETYPE]
    extern unsigned samplerCache[16][14];        // [sampler][D3DSAMPLERSTATETYPE]
    class TextureDataBase;                       // Direct3d9_TextureData (Direct3d9Texture.cpp, not yet reconstructed -- only its D3D texture pointer at +8 is used)
    extern const void *boundTexture[16];         // last Direct3d9_TextureData bound per stage
    extern int streamCount;                      // = getMaximumVertexBufferStreamCount at init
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
    void destroyQuadIndexBuffer();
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
    void setGlobalTextureImpl(uint32_t tag, const void *texture);                                        // slot 52
    void releaseAllGlobalTextures();                                                                     // slot 53
    void **findGlobalTextureSlot(uint32_t tag);
    bool isGlobalTextureTag(uint32_t tag);

    // Direct3d9Shader.cpp
    ::ShaderImplementationPassPixelShaderProgramGraphicsData *createPixelShaderProgramData(const void *engineProgram);   // slot 71
    ::ShaderImplementationGraphicsData *createShaderImplementationData(const void *engineShaderImplementation);          // slot 40
    ::StaticShaderGraphicsData *createStaticShaderData(const void *engineStaticShader);                                   // slot 41
    ::ShaderImplementationPassVertexShaderGraphicsData *createVertexShaderData(const void *engineVertexShader);          // slot 70
    void setStaticShaderImpl(const void *engineStaticShader, int pass);                                                   // slot 43
    void removeShaderIncludeCache();
    void installShaderIncludeCache();
    extern bool shaderCompileTracesTokens;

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
