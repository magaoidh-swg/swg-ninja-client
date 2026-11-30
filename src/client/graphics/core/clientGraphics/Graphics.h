// Graphics.h -- the exe-side hub every renderable goes through: the Graphics front end over Gl_api.  Graphics is a class of statics only: it loads the plugin DLL (s2NN_r.dll),
// asks it for its Gl_api table (GetApi / verify / install), remembers the capabilities that table reports and forwards every other call to the
// slot table `ms_api`, caching a little state on the way exactly where the original does.
//
// Deviations from the retail client that do not change behaviour:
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
#include "StringId.h"                  // sharedLocalization StringId (swg_shared_localization)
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
    static void setPluginFileNameFormat(const char *pattern);          // default ".\\s2%02d_r.dll" (exe string)
    static bool install();
    static bool installApi(const Gl_api *table);                       // what install() does once GetApi() has returned `table` (test seam)
    static void remove();                                              // ExitChain entry "Graphics::remove"
    static const Gl_api *getApi();                                     // ms_api; null until install

    static void setTranslatePointFromGameToScreen(TranslatePointFromGameToScreen handler);
    static void defaultTranslatePointFromGameToScreen(LONG *px, LONG *py);

    // capabilities cached at install
    static int  getShaderCapability(), getVideoMemoryInMegabytes(), getFrameNumber(), getMaximumVertexBufferStreamCount();
    static int  getFrameBufferMaxWidth(), getFrameBufferMaxHeight();
    static int  getCurrentRenderTargetWidth(), getCurrentRenderTargetHeight();
    static int  getCurrentRenderTargetMaxWidth(), getCurrentRenderTargetMaxHeight();
    static bool requiresVertexAndPixelShaders(), isWindowed(), isGdiVisible(), wasDeviceReset();
    static bool supportsMipmappedCubeMaps(), supportsScissorRect(), supportsTwoSidedStencil(), supportsStreamOffsets();
    // supportsMipmappedCubeMaps is plugin slot 15 without a null check; supportsScissorRect gives false for a null ms_api

    static void addDeviceLostCallback(CallbackFunction callback);
    static void removeDeviceLostCallback(CallbackFunction callback);
    static void addDeviceRestoredCallback(CallbackFunction callback);
    static void removeDeviceRestoredCallback(CallbackFunction callback);

    // The last error is a DllExport as well: the plugin reports through Graphics::setLastError.
    static const StringId &getLastError(); static void clearLastError();
    static void setLastError(const char *table, const char *text);
    static void flushResources(bool everything);                                   // plugin slot 8; skipped when null

    // ===== display state ===========================================================================================================
    static void  resize(int w, int h);
    static void  setWindowedMode(bool windowedNow);
    static void  toggleWindowedMode();
    static void  getBrightnessContrastGamma(float &outBrightness, float &outContrast, float &outGamma);
    static void  setBrightnessContrastGamma(float newBrightness, float newContrast, float newGamma);
    static float getBrightness(), getContrast(), getGamma();
    static float getDefaultBrightness(), getDefaultContrast(), getDefaultGamma();
    static void  setBrightness(float value);
    static void  setContrast(float value);
    static void  setGamma(float value);

    static GlFillMode getFillMode(); static void setFillMode(GlFillMode mode);
    static GlCullMode getCullMode(); static void setCullMode(GlCullMode mode);

    static float getPointSize();
    static void  setPointSize(float pixels);
    static float getPointSizeMin();
    static void  setPointSizeMin(float pixels);
    static float getPointSizeMax();
    static void  setPointSizeMax(float pixels);
    static bool  getPointScaleEnable();
    static void  setPointScaleEnable(bool on);
    static void  getPointScaleFactor(float &outA, float &outB, float &outC);
    static void  setPointScaleFactor(float fa, float fb, float fc);
    static bool  getPointSpriteEnable();
    static void  setPointSpriteEnable(bool on);

    // ===== frame ===================================================================================================================
    static void update(float deltaSeconds);                            // also bumps the frame number
    static void beginScene(), endScene();
    static bool present(HWND targetWindow, int clientWidth, int clientHeight);
    static void clearViewport(bool doColor, uint32_t rgba, bool doDepth, float depth, bool doStencil, uint32_t stencil);
    static void setRenderTarget(Texture *target, CubeFace face, int level);
    static bool present(), copyRenderTargetToNonRenderTargetTexture();

    static GlScreenShotFormat getScreenShotFormat(); static void setScreenShotFormat(GlScreenShotFormat fmt);
    static int  getScreenShotQuality(); static void setScreenShotQuality(int percent);
    static bool screenShot(const char *path);                          // format and quality come from the state above

    // ===== shaders =================================================================================================================
    static ShaderImplementationGraphicsData *createShaderImplementationGraphicsData(const ShaderImplementation &impl);
    static StaticShaderGraphicsData         *createStaticShaderGraphicsData(const StaticShader &staticShader);
    static void setBadVertexShaderStaticShader(const StaticShader *fallback);
    static void setStaticShader(const StaticShader &staticShader, int passIndex = 0);  // latches "draw allowed" from the shader's graphics data
    static ShaderImplementationPassVertexShaderGraphicsData       *createVertexShaderData(const ShaderImplementationPassVertexShader &vs);
    static ShaderImplementationPassPixelShaderProgramGraphicsData *createPixelShaderProgramData(const ShaderImplementationPassPixelShaderProgram &ps);

    // ===== mouse cursor ============================================================================================================
    static void setHardwareMouseCursorEnabled(bool on); static bool getHardwareMouseCursorEnabled();
    static bool setMouseCursor(const Texture &image, int spotX, int spotY);
    static bool showMouseCursor(bool visible);
    static void setSystemMouseCursorPosition(int px, int py);
    static void setAllowMouseCursorConstrained(bool permit);
    static void constrainMouseCursor(int left, int top, int right, int bottom);
    static void unconstrainMouseCursor(), updateMouseCursorConstraint();   // also the window-activated handler

    // ===== transforms and render state =============================================================================================
    static void setViewport(int left, int top, int w, int h, float nearZ = 0.0f, float farZ = 1.0f);
    static void setScissorRect(bool on, int left, int top, int w, int h);
    static void setWorldToCameraTransform(const Transform &worldToCamera, const Vector &eye);
    static void setProjectionMatrix(const GlMatrix4x4 &projection);
    static void setFog(bool on, float density, const PackedArgb &fogColor);
    static void getFog(bool &outOn, float &outDensity, PackedArgb &outColor);
    static void setObjectToWorldTransformAndScale(const Transform &toWorld, const Vector &scaleXyz);
    static void setGlobalTexture(Tag name, const Texture &image);
    static void setTextureTransform(int stageIndex, bool on, int dims, bool projective, const float *matrix);
    static void setVertexShaderUserConstants(int slot, float x, float y = 0.f, float z = 0.f, float w = 0.f);
    static void setPixelShaderUserConstants(const VectorRgba *values, int count);
    static void setAlphaFadeOpacity(bool on, float opacity);
    static void setLights(const LightList &lights);
    static void releaseAllGlobalTextures(); static void setBloomEnabled(bool on);

    // ===== vertex and index buffers ================================================================================================
    static void setVertexBuffer(const HardwareVertexBuffer &buffer);
    static void setVertexBuffer(const VertexBufferVector &buffers);
    static StaticVertexBufferGraphicsData  *createVertexBufferData(const StaticVertexBuffer &buffer);
    static DynamicVertexBufferGraphicsData *createVertexBufferData(const DynamicVertexBuffer &buffer);
    static VertexBufferVectorGraphicsData  *createVertexBufferVectorData(const VertexBufferVector &buffers);
    static void setDynamicIndexBufferSize(int indexCount);             // plugin slot 67 is null in all three retail plugins: calling it crashes
    static void setIndexBuffer(const HardwareIndexBuffer &buffer);
    // for a static buffer, and for the dynamic buffer (no argument, there is only one)
    static StaticIndexBufferGraphicsData *createIndexBufferData(const StaticIndexBuffer &buffer); static DynamicIndexBufferGraphicsData *createIndexBufferData();
    static void optimizeIndexBuffer(Index *list, int count);

    // ===== textures ================================================================================================================
    static void getOneToOneUVMapping(int texW, int texH, float &outU0, float &outV0, float &outU1, float &outV1);
    static TextureGraphicsData *createTextureData(const Texture &image, const TextureFormat *formats, int formatCount);

    // ===== draw calls (each is guarded by the "shader graphics data valid" latch that setStaticShader sets) ===========================
    // the buffers that are set right now
    static void drawPointList(), drawLineList(), drawLineStrip(), drawTriangleList(), drawTriangleStrip(), drawTriangleFan(), drawQuadList();
    // (the original never calls drawIndexedPointList, drawIndexedLineStrip, drawIndexedTriangleStrip and drawIndexedTriangleFan)
    static void drawIndexedPointList(), drawIndexedLineList(), drawIndexedLineStrip(), drawIndexedTriangleList(), drawIndexedTriangleStrip(), drawIndexedTriangleFan();
    // a range of the vertex buffer
    static void drawPointList(int first, int primitives), drawLineList(int first, int primitives), drawLineStrip(int first, int primitives);
    static void drawTriangleList(int first, int primitives), drawTriangleStrip(int first, int primitives), drawTriangleFan(int first, int primitives);
    static void drawIndexedPointList(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);
    static void drawIndexedLineList(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);
    static void drawIndexedLineStrip(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);
    static void drawIndexedTriangleList(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);
    static void drawIndexedTriangleStrip(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);
    static void drawIndexedTriangleFan(int base, int minVertex, int vertexSpan, int firstIndex, int primitives);

    // ===== debug draw helpers (GraphicsDebugDraw.cpp) ===============================================================================
    static void drawPoint(float sx, float sy, const VectorArgb &tint);
    static void drawPoint(int sx, int sy, const VectorArgb &tint);
    static void drawLine(float ax, float ay, float bx, float by, const VectorArgb &tint);
    static void drawLine(int ax, int ay, int bx, int by, const VectorArgb &tint);
    static void drawCircle(int cx, int cy, int radius, const VectorArgb &tint);
    static void drawRectangle(float ax, float ay, float bx, float by, const VectorArgb &tint);
    static void drawRectangle(int ax, int ay, int bx, int by, const VectorArgb &tint);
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
    static void drawBox(const Vector &corner, float h, float w, float d, const VectorArgb &tint);
    static void drawBox(const Vector &lo, const Vector &hi, const VectorArgb &tint);
    static void drawVertexNormals(VertexBufferReadIterator begin, const VertexBufferReadIterator &end, float length, const VectorArgb &lineTint, const VectorArgb &tipTint);
    static void drawVertexMatrixFrames(VertexBufferReadIterator begin, const VertexBufferReadIterator &end, float length);
    // a BoxExtent is drawn as its box (drawBox), every other extent as its bounding sphere in three "circles" about X, Y and Z.
    // Needs the collision library (SWG_GRAPHICS_HAS_COLLISION); without it the call logs UNIMPLEMENTED.
    static void drawExtent(const Extent *shape, const VectorArgb &tint);

    // an accessor the original does not have (the exe reads the statics directly): the viewport that setViewport / resize stored
    static void getViewport(int &outX, int &outY, int &outW, int &outH);

private:
    Graphics();
    Graphics(const Graphics &);
    Graphics &operator=(const Graphics &);
};

#endif
