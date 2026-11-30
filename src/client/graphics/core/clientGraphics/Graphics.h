// the Graphics front end over Gl_api, on the exe side
// Graphics.h -- the exe-side hub every renderable goes through.  Graphics is a class of statics only: it loads the plugin DLL (s2NN_r.dll),
// asks it for its Gl_api table (GetApi / verify / install), remembers the capabilities that table reports and forwards every other call to the
// slot table `ms_api` (exe global), caching a little state on the way exactly where the original does.
//
// Deviations from the retail image that do not change behaviour:
//   * the plugin file name is a setting (retail ".\s2%02d_r.dll"; this client loads "recon_s2%02d_r.dll");
//   * installApi() exposes the half of install() that runs after GetApi(), so a test can hand in a recording Gl_api table;
//   * window services, LocalMachineOptionManager and the texture file source are reached through the GraphicsHost.h seams.
//
// Layout of this header: start-up and capabilities, display state, frame, shaders, cursor, state setters, buffers, textures, draw calls and
// finally the debug draw helpers (GraphicsDebugDraw.cpp).
#ifndef SWG_CLIENT_GRAPHICS_CORE_GRAPHICS_H
#define SWG_CLIENT_GRAPHICS_CORE_GRAPHICS_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "GraphicsApi.h"                // Gl_api, Gl_install, GlFillMode, GlCullMode, GlScreenShotFormat, GlMatrix4x4, StlportLightVector
#include "Tag.h"
#include "clientGraphics/TextureFormat.h"
#include "StringId.h"                  // sharedLocalization StringId (swg_shared_localization; replaced the local stand-in at integration)
#include "clientGraphics/VertexBufferIterator.h"

#include <cstdint>
#include <vector>

class DynamicIndexBuffer;
class Extent;
class DynamicIndexBufferGraphicsData;
class DynamicVertexBuffer;
class DynamicVertexBufferGraphicsData;
class HardwareIndexBuffer;
class HardwareVertexBuffer;
class Light;
class PackedArgb;
class Rectangle2d;
class StaticIndexBuffer;
class StaticIndexBufferGraphicsData;
class StaticVertexBuffer;
class StaticVertexBufferGraphicsData;
class Texture;
class TextureGraphicsData;
class Transform;
class Vector;
class VectorArgb;
class VectorRgba;
class VertexBufferVector;
class VertexBufferVectorGraphicsData;

// element type of every index buffer: 16 bit in this client (copies `count*2` bytes)
typedef uint16_t Index;

class Graphics
{
public:
    typedef void (*TranslatePointFromGameToScreen)(LONG *, LONG *);
    typedef void (__cdecl *CallbackFunction)(void);                    // Gl_api::CallbackFunction
    typedef std::vector<const Light *> LightList;

    // ===== start-up, plugin and capabilities ======================================================================================
    static void setPluginFileNameFormat(const char *format);           // default ".\\s2%02d_r.dll" (exe string)
    static bool install();
    static bool installApi(const Gl_api *api);                         // what install() does once GetApi() has returned `api` (test seam)
    static void remove();                                              // ExitChain entry "Graphics::remove"
    static const Gl_api *getApi();                                     // ms_api; null until install

    static void setTranslatePointFromGameToScreen(TranslatePointFromGameToScreen handler);
    static void defaultTranslatePointFromGameToScreen(LONG *x, LONG *y);

    // capabilities cached at install
    static int  getShaderCapability(), getVideoMemoryInMegabytes(), getFrameNumber(), getMaximumVertexBufferStreamCount();
    static int  getFrameBufferMaxWidth(), getFrameBufferMaxHeight();
    static int  getCurrentRenderTargetWidth(), getCurrentRenderTargetHeight();
    static int  getCurrentRenderTargetMaxWidth(), getCurrentRenderTargetMaxHeight();
    static bool requiresVertexAndPixelShaders(), isWindowed(), isGdiVisible(), wasDeviceReset();
    static bool supportsMipmappedCubeMaps(), supportsScissorRect(), supportsTwoSidedStencil(), supportsStreamOffsets();
    // supportsMipmappedCubeMaps calls plugin slot 15 without a null check; supportsScissorRect answers false for a null ms_api

    static void addDeviceLostCallback(CallbackFunction callback);
    static void removeDeviceLostCallback(CallbackFunction callback);
    static void addDeviceRestoredCallback(CallbackFunction callback);
    static void removeDeviceRestoredCallback(CallbackFunction callback);

    // The last error is a DllExport as well: the plugin reports through Graphics::setLastError.
    static const StringId &getLastError(); static void clearLastError();
    static void setLastError(const char *stringTable, const char *stringText);
    static void flushResources(bool fullReset);                                    // plugin slot 8; skipped when null

    // ===== display state ===========================================================================================================
    static void  resize(int newWidth, int newHeight);
    static void  setWindowedMode(bool windowed);
    static void  toggleWindowedMode();
    static void  getBrightnessContrastGamma(float &outBrightness, float &outContrast, float &outGamma);
    static void  setBrightnessContrastGamma(float newBrightness, float newContrast, float newGamma);
    static float getBrightness(), getContrast(), getGamma();
    static float getDefaultBrightness(), getDefaultContrast(), getDefaultGamma();
    static void  setBrightness(float brightness);
    static void  setContrast(float contrast);
    static void  setGamma(float gamma);

    static GlFillMode getFillMode(); static void setFillMode(GlFillMode fillMode);
    static GlCullMode getCullMode(); static void setCullMode(GlCullMode cullMode);

    static float getPointSize();
    static void  setPointSize(float pixels);
    static float getPointSizeMin();
    static void  setPointSizeMin(float pixels);
    static float getPointSizeMax();
    static void  setPointSizeMax(float pixels);
    static bool  getPointScaleEnable();
    static void  setPointScaleEnable(bool enable);
    static void  getPointScaleFactor(float &outA, float &outB, float &outC);
    static void  setPointScaleFactor(float a, float b, float c);
    static bool  getPointSpriteEnable();
    static void  setPointSpriteEnable(bool enable);

    // ===== frame ===================================================================================================================
    static void update(float deltaSeconds);                            // also bumps the frame number
    static void beginScene(), endScene();
    static bool present(HWND targetWindow, int clientWidth, int clientHeight);
    static void clearViewport(bool clearColor, uint32_t colorValue, bool clearDepth, float depthValue, bool clearStencil, uint32_t stencilValue);
    static void setRenderTarget(Texture *texture, CubeFace cubeFace, int mipmapLevel);
    static bool present(), copyRenderTargetToNonRenderTargetTexture();

    static GlScreenShotFormat getScreenShotFormat(); static void setScreenShotFormat(GlScreenShotFormat format);
    static int  getScreenShotQuality(); static void setScreenShotQuality(int quality);
    static bool screenShot(const char *fileName);                      // format and quality come from the state above

    // ===== shaders =================================================================================================================
    static ShaderImplementationGraphicsData *createShaderImplementationGraphicsData(const ShaderImplementation &impl);
    static StaticShaderGraphicsData         *createStaticShaderGraphicsData(const StaticShader &staticShader);
    static void setBadVertexShaderStaticShader(const StaticShader *fallback);
    static void setStaticShader(const StaticShader &staticShader, int passIndex = 0);  // latches "draw allowed" from the shader's graphics data
    static ShaderImplementationPassVertexShaderGraphicsData       *createVertexShaderData(const ShaderImplementationPassVertexShader &vs);
    static ShaderImplementationPassPixelShaderProgramGraphicsData *createPixelShaderProgramData(const ShaderImplementationPassPixelShaderProgram &ps);

    // ===== mouse cursor ============================================================================================================
    static void setHardwareMouseCursorEnabled(bool enabled); static bool getHardwareMouseCursorEnabled();
    static bool setMouseCursor(const Texture &mouseCursorTexture, int hotSpotX, int hotSpotY);
    static bool showMouseCursor(bool visible);
    static void setSystemMouseCursorPosition(int x, int y);
    static void setAllowMouseCursorConstrained(bool allow);
    static void constrainMouseCursor(int left, int top, int right, int bottom);
    static void unconstrainMouseCursor(), updateMouseCursorConstraint();   // updateMouseCursorConstraint is also the window-activated handler

    // ===== transforms and render state =============================================================================================
    static void setViewport(int x, int y, int width, int height, float minZ = 0.0f, float maxZ = 1.0f);
    static void setScissorRect(bool enabled, int x, int y, int width, int height);
    static void setWorldToCameraTransform(const Transform &worldToCamera, const Vector &cameraPosition);
    static void setProjectionMatrix(const GlMatrix4x4 &projection);
    static void setFog(bool enabled, float density, const PackedArgb &color);
    static void getFog(bool &enabled, float &density, PackedArgb &color);
    static void setObjectToWorldTransformAndScale(const Transform &objectToWorld, const Vector &scale);
    static void setGlobalTexture(Tag tag, const Texture &texture);
    static void setTextureTransform(int stage, bool enabled, int dimension, bool projected, const float *transform);
    static void setVertexShaderUserConstants(int index, float c0, float c1 = 0.f, float c2 = 0.f, float c3 = 0.f);
    static void setPixelShaderUserConstants(const VectorRgba *constants, int count);
    static void setAlphaFadeOpacity(bool enabled, float opacity);
    static void setLights(const LightList &lights);
    static void releaseAllGlobalTextures(); static void setBloomEnabled(bool enabled);

    // ===== vertex and index buffers ================================================================================================
    static void setVertexBuffer(const HardwareVertexBuffer &vertexBuffer);
    static void setVertexBuffer(const VertexBufferVector &vertexBufferVector);
    static StaticVertexBufferGraphicsData  *createVertexBufferData(const StaticVertexBuffer &buffer);
    static DynamicVertexBufferGraphicsData *createVertexBufferData(const DynamicVertexBuffer &buffer);
    static VertexBufferVectorGraphicsData  *createVertexBufferVectorData(const VertexBufferVector &buffers);
    static void setDynamicIndexBufferSize(int numberOfIndices);        // plugin slot 67 is null in all three retail plugins: calling it crashes
    static void setIndexBuffer(const HardwareIndexBuffer &indexBuffer);
    // for a static buffer, and for the dynamic buffer (no argument: there is only one)
    static StaticIndexBufferGraphicsData *createIndexBufferData(const StaticIndexBuffer &buffer); static DynamicIndexBufferGraphicsData *createIndexBufferData();
    static void optimizeIndexBuffer(Index *indices, int numIndices);

    // ===== textures ================================================================================================================
    static void getOneToOneUVMapping(int textureWidth, int textureHeight, float &u0, float &v0, float &u1, float &v1);
    static TextureGraphicsData *createTextureData(const Texture &texture, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats);

    // ===== draw calls (each is guarded by the "shader graphics data valid" latch that setStaticShader sets) ===========================
    // the buffers that are set right now
    static void drawPointList(), drawLineList(), drawLineStrip(), drawTriangleList(), drawTriangleStrip(), drawTriangleFan(), drawQuadList();
    static void drawIndexedPointList(), drawIndexedLineList(), drawIndexedLineStrip(), drawIndexedTriangleList(), drawIndexedTriangleStrip(), drawIndexedTriangleFan();
    // a range of the vertex buffer
    static void drawPointList(int startVertex, int primitiveCount), drawLineList(int startVertex, int primitiveCount), drawLineStrip(int startVertex, int primitiveCount);
    static void drawTriangleList(int startVertex, int primitiveCount), drawTriangleStrip(int startVertex, int primitiveCount), drawTriangleFan(int startVertex, int primitiveCount);
    static void drawIndexedPointList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
    static void drawIndexedLineList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
    static void drawIndexedLineStrip(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
    static void drawIndexedTriangleList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
    static void drawIndexedTriangleStrip(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);
    static void drawIndexedTriangleFan(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount);

    // ===== debug draw helpers (GraphicsDebugDraw.cpp) ===============================================================================
    static void drawPoint(float sx, float sy, const VectorArgb &tint);
    static void drawPoint(int sx, int sy, const VectorArgb &tint);
    static void drawLine(float x0, float y0, float x1, float y1, const VectorArgb &tint);
    static void drawLine(int x0, int y0, int x1, int y1, const VectorArgb &tint);
    static void drawCircle(int cx, int cy, int radius, const VectorArgb &tint);
    static void drawRectangle(float x0, float y0, float x1, float y1, const VectorArgb &tint);
    static void drawRectangle(int x0, int y0, int x1, int y1, const VectorArgb &tint);
    static void drawRectangle(const Rectangle2d &area, const VectorArgb &tint);
    static void drawPoint(const Vector &at, const VectorArgb &tint);
    static void drawLine(const Vector &from, const Vector &to, const VectorArgb &tint);
    static void drawFrame(float axisLength = 1.0f, uint8_t alphaByte = 0);
    static void drawCube(const Vector &middle, float halfSide, const VectorArgb &tint);
    static void drawCircle(const Vector &middle, const Vector &facing, float radius, int steps, const VectorArgb &tint);   // really draws a box
    static void drawSphere(const Vector &middle, float radius, int ringCount, int segmentCount);
    static void drawSphere2(const Vector &middle, float radius, int tessTheta, int longitudes, int latitudes, const VectorArgb &tint);
    static void drawXZCircle(const Vector &middle, float radius, int tessTheta, const VectorArgb &tint);
    static void drawOctahedron(const Vector &middle, float radius, const VectorArgb &tint);
    static void drawCylinder(const Vector &bottom, float radius, float length, int tessTheta, int tessRho, int tessZ, int spokes, const VectorArgb &tint);
    static void drawFrustum(const Vector *corners, const PackedArgb &tint);
    static void drawBox(const Vector &leftRearBottomCorner, float height, float width, float depth, const VectorArgb &tint);
    static void drawBox(const Vector &extentMin, const Vector &extentMax, const VectorArgb &tint);
    static void drawVertexNormals(VertexBufferReadIterator begin, const VertexBufferReadIterator &end, float length, const VectorArgb &lineTint, const VectorArgb &tipTint);
    static void drawVertexMatrixFrames(VertexBufferReadIterator begin, const VertexBufferReadIterator &end, float length);
    // a BoxExtent is drawn as its box (drawBox), every other extent as its bounding sphere in three "circles" about X, Y and Z.
    // Needs the collision library (SWG_GRAPHICS_HAS_COLLISION); without it the call logs UNIMPLEMENTED.
    static void drawExtent(const Extent *shape, const VectorArgb &tint);

    // accessor (the original exe reads the statics directly): the viewport that setViewport / resize stored
    static void getViewport(int &outX, int &outY, int &outW, int &outH);

    // ===== improvement (no original counterpart): the game's markers for the visual upgrades of the graphics plugin ==================
    // The plugin's extra exports Recon_SceneLayer (SceneLayerApi.h) and Recon_ShadowAlpha (ShadowAlphaApi.h), looked up once per installed plugin in the
    // module of the Gl_api's slot functions.  Each returns the plugin's answer, or -1 when no plugin is installed or the plugin does not export the
    // function (another plugin, the original s207_r.dll: nothing is called).
    static int sceneLayer(int event);                                                    // CuiIoWin::draw: E_uiBegins between the scene and the UI
    static int shadowAlpha(uint32_t argb, int x0, int y0, int width, int height);       // ShadowVolume::renderShadowAlpha: the darkening quad

private:
    Graphics();
    Graphics(const Graphics &);
    Graphics &operator=(const Graphics &);
};

#endif
