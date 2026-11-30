// Graphics.cpp -- see Graphics.h.  Wrapper bodies are deliberately literal (same slot, same argument order, same null checks, same state caching).
#include "clientGraphics/Graphics.h"
#include "AutomatedDesktop.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "clientGraphics/Texture.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Rectangle2d.h"
#include "StaticShader.h"                // client-graphics-shaders (header only: StaticShader::isValid)

#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------------------------------------------------------------
// state (the statics of the exe)
namespace
{
    const Gl_api *ms_api;
    HMODULE       ms_module;
    char          ms_pluginFormat[64] = ".\\s2%02d_r.dll";   // exe string

    StringId      ms_lastError;
    float         ms_gamma = 0.0f;
    float         ms_contrast = 0.0f;
    float         ms_brightness = 0.0f;
    int           ms_videoMemoryInMegabytes;
    bool          ms_requiresVertexAndPixelShaders;
    int           ms_shaderCapability;
    bool          ms_supportsHardwareMouseCursor;
    bool          ms_fogForcedOff;                 // never written anywhere in the original: Graphics::setFog passes `enabled` through
    int           ms_mouseConstrainX0;
    int           ms_mouseConstrainY0;
    int           ms_mouseConstrainX1;
    int           ms_mouseConstrainY1;
    bool          ms_allowMouseCursorConstrained;
    bool          ms_mouseCursorConstrained;
    bool          ms_hardwareMouseCursorEnabled;
    int           ms_viewportHeight;
    int           ms_viewportWidth;
    int           ms_viewportY;
    int           ms_viewportX;
    bool          ms_engineOwnsWindow;
    bool          ms_windowed;
    bool          ms_shaderValidated;              // latched by setStaticShader; the draw wrappers only call the plugin when set
    bool          ms_pointSpriteEnable;
    float         ms_pointScaleFactorC;
    float         ms_pointScaleFactorB;
    float         ms_pointScaleFactorA;
    bool          ms_pointScaleEnable;
    float         ms_pointSizeMax;
    float         ms_pointSizeMin;
    float         ms_pointSize;
    int           ms_rasterMajor;
    Graphics::TranslatePointFromGameToScreen ms_translatePointFromGameToScreen;
    int           ms_stencilBufferBitDepth;
    int           ms_zBufferBitDepth;
    int           ms_alphaBufferBitDepth;
    int           ms_colorBufferBitDepth;
    int           ms_frameBufferMaxHeight;
    int           ms_frameBufferMaxWidth;
    int           ms_currentRenderTargetMaxHeight;
    int           ms_currentRenderTargetMaxWidth;
    int           ms_currentRenderTargetHeight;
    int           ms_currentRenderTargetWidth;
    int           ms_frameNumber;
    // The initialised data of the original (01 00 00 00 | 02 00 00 00 | ff ff ff 7f | ff ff ff 7f | 02 00 00 00 | 64 00 00 00).  The values matter:
    // CuiManager::render puts the cached fill mode back after the UI (getFillMode / setFillMode around UIManager::Render), so with a cached GFM_wire
    // every draw outside the UI pass would go out as wireframe until something set the fill mode again.
    int           ms_fillMode = GFM_solid;
    int           ms_cullMode = GCM_counterClockwise;
    int           ms_windowX = 0x7fffffff;         // no position yet (a windowed D3D9 device centres its window on the monitor for 0x7fffffff)
    int           ms_windowY = 0x7fffffff;
    int           ms_screenShotFormat = GSSF_jpg;
    int           ms_screenShotQuality = 100;

    // Gl_api::verify / install / etc are __cdecl; helper to read a slot pointer defensively where the original does
    void __cdecl windowedModeChanged(bool windowed)             // handed to the plugin in Gl_install
    {
        ms_windowed = windowed;
    }

    void windowPositionChanged()                                // stores the window's screen position
    {
        RECT rect;
        GetWindowRect(reinterpret_cast<HWND>(GraphicsHostServices::getWindow()), &rect);
        ms_windowX = rect.left;
        ms_windowY = rect.top;
    }

    void displayModeChanged()                                   // forwards to Gl_api slot 3 when present
    {
        if (ms_api && ms_api->displayModeChanged)
            ms_api->displayModeChanged();
    }

    bool staticShaderGraphicsDataPresent(const StaticShader &shader)   // *(int *)(shader + 0xc) != 0
    {
        return shader.isValid();                                     // StaticShader::m_graphicsData (+0xc) != NULL (client-graphics-shaders)
    }

    void registerHostHandlers()
    {
        // the host handlers are set before the plugin is loaded in install; kept together here for readability only
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
void Graphics::setPluginFileNameFormat(const char *format)
{
    std::strncpy(ms_pluginFormat, format, sizeof(ms_pluginFormat) - 1);
    ms_pluginFormat[sizeof(ms_pluginFormat) - 1] = 0;
}

const Gl_api *Graphics::getApi() { return ms_api; }

// ---------------------------------------------------------------------------------------------------------------------------------
// Graphics::install
bool Graphics::install()
{
    registerHostHandlers();

    if (ConfigClientGraphics::getLoadGpa())
    {
        HMODULE gpa = LoadLibraryA("gpanalyzer.dll");
        if (gpa == nullptr)
            AutomatedDesktop::reportOrShow(AutomatedDesktop::isHeadless(),
                []() { MessageBoxA(nullptr, "Failed to load GPA", "Error", 0); },
                []() { std::fprintf(stderr, "Graphics: Failed to load GPA\n"); });
    }

    ms_engineOwnsWindow = GraphicsHostServices::engineOwnsWindow();
    ms_translatePointFromGameToScreen = defaultTranslatePointFromGameToScreen;
    ExitChain::add(remove, "Graphics::remove", 0, true);

    ms_frameBufferMaxWidth = ConfigClientGraphics::getScreenWidth();
    ms_frameBufferMaxHeight = ConfigClientGraphics::getScreenHeight();
    ms_windowed = ConfigClientGraphics::getWindowed();
    ms_colorBufferBitDepth = ConfigClientGraphics::getColorBufferBitDepth();
    ms_alphaBufferBitDepth = ConfigClientGraphics::getAlphaBufferBitDepth();
    ms_zBufferBitDepth = ConfigClientGraphics::getZBufferBitDepth();
    ms_stencilBufferBitDepth = ConfigClientGraphics::getStencilBufferBitDepth();
    ms_rasterMajor = ConfigClientGraphics::getRasterMajor();

    const GraphicsHost &host = GraphicsHostServices::get();
    if (host.setWindowActivatedHandler)
        host.setWindowActivatedHandler(&updateMouseCursorConstraint);
    else
        GraphicsHostServices::unimplemented("Os::setWindowActivatedHandler");
    if (host.setHardwareMouseCursorQuery)
        host.setHardwareMouseCursorQuery(&getHardwareMouseCursorEnabled);
    else
        GraphicsHostServices::unimplemented("Os::setHardwareMouseCursorQuery");

    bool tagsAreSet = false;
    if (ms_rasterMajor == 4)
    {
        Warning("DX8 is no longer supported.  Please use DX9 (rasterMajor 5 or above)");
        ms_rasterMajor = 5;
        tagsAreSet = true;
    }
    else if (ms_rasterMajor > 4 && ms_rasterMajor < 8)
        tagsAreSet = true;
    if (tagsAreSet)
    {
        GraphicsOptionTags::set(0x44583820, false);     // 'DX8 '
        GraphicsOptionTags::set(0x44583920, true);      // 'DX9 '
    }

    char fileName[260];
    std::snprintf(fileName, sizeof(fileName), ms_pluginFormat, ms_rasterMajor);
    ms_module = LoadLibraryA(fileName);
    if (ms_module == nullptr)
    {
        const char *const message = "The graphics subsystem could not be initialized.  This is most likely caused by DirectX 9 not being properly installed.";
        AutomatedDesktop::reportOrShow(AutomatedDesktop::isHeadless(),
            [message]() { MessageBoxA(nullptr, message, nullptr, MB_ICONHAND); },
            [message]() { std::fprintf(stderr, "Graphics: %s\n", message); });
        return false;
    }
    GraphicsHostServices::noteModuleLoaded(fileName);

    typedef const Gl_api *(__cdecl *GetApiFunction)(void);
    GetApiFunction getApi = reinterpret_cast<GetApiFunction>(GetProcAddress(ms_module, "GetApi"));
    if (getApi == nullptr)
    {
        // The original calls the NULL result of GetProcAddress (access violation); report it instead.
        Fatal("GetApi export not found in %s", fileName);
        return false;
    }
    return installApi(getApi());
}

// The tail, from `ms_api = GetApi` on.
bool Graphics::installApi(const Gl_api *api)
{
    ms_api = api;
    if (ms_api == nullptr)
    {
        Fatal("GetApi returned NULL");
        return false;
    }
    if (!ms_api->verify())
    {
        Fatal("ms_api->verity returned NULL");
        return false;
    }

    GraphicsHostServices::registerFloatOption(&ms_brightness, "ClientGraphics", "brightness");
    GraphicsHostServices::registerFloatOption(&ms_contrast, "ClientGraphics", "contrast");
    GraphicsHostServices::registerFloatOption(&ms_gamma, "ClientGraphics", "gamma");
    GraphicsHostServices::registerIntOption(&ms_screenShotFormat, "ClientGraphics", "screenShotFormat");
    GraphicsHostServices::registerIntOption(&ms_screenShotQuality, "ClientGraphics", "screenShotQuality");
    GraphicsHostServices::registerIntOption(&ms_windowX, "ClientGraphics", "windowX");
    GraphicsHostServices::registerIntOption(&ms_windowY, "ClientGraphics", "windowY");

    Gl_install glInstall;
    std::memset(&glInstall, 0, sizeof(glInstall));                                      // 11 dwords
    glInstall.window = reinterpret_cast<HWND>(GraphicsHostServices::getWindow());
    glInstall.colorBufferBitDepth = ms_colorBufferBitDepth;
    glInstall.stencilBufferBitDepth = ms_stencilBufferBitDepth;
    glInstall.width = ms_frameBufferMaxWidth;
    glInstall.height = ms_frameBufferMaxHeight;
    glInstall.alphaBufferBitDepth = ms_alphaBufferBitDepth;
    glInstall.zBufferBitDepth = ms_zBufferBitDepth;
    glInstall.windowed = ms_engineOwnsWindow ? ms_windowed : true;
    glInstall.engineOwnsWindow = ms_engineOwnsWindow;
    glInstall.borderlessWindow = ConfigClientGraphics::getBorderlessWindow();
    glInstall.windowX = ms_windowX;
    glInstall.windowY = ms_windowY;
    glInstall.windowedModeChanged = &windowedModeChanged;

    const bool installed = ms_api->install(&glInstall);
    if (!installed)
        return false;

    ms_frameBufferMaxWidth = glInstall.width;
    ms_currentRenderTargetWidth = glInstall.width;
    ms_currentRenderTargetMaxWidth = glInstall.width;
    ms_frameBufferMaxHeight = glInstall.height;
    ms_currentRenderTargetHeight = glInstall.height;
    ms_currentRenderTargetMaxHeight = glInstall.height;
    ms_windowed = glInstall.windowed;

    const GraphicsHost &host = GraphicsHostServices::get();
    if (host.setOtherAdapterRectsHandler)
        host.setOtherAdapterRectsHandler(reinterpret_cast<void *>(ms_api->getOtherAdapterRects));
    else
        GraphicsHostServices::unimplemented("Os::setOtherAdapterRectsHandler");
    if (host.setDisplayModeChangedHandler)
        host.setDisplayModeChangedHandler(&displayModeChanged);
    else
        GraphicsHostServices::unimplemented("Os::setDisplayModeChangedHandler");
    if (ms_engineOwnsWindow)
    {
        if (host.setWindowPositionHandler)
            host.setWindowPositionHandler(&windowPositionChanged);
        else
            GraphicsHostServices::unimplemented("Os::setWindowPositionHandler");
    }

    // slot 17 (supportsHardwareMouseCursor) may be NULL; the original sets the flag first and clears it again unless the call returned true
    ms_supportsHardwareMouseCursor = false;
    if (ms_api->supportsHardwareMouseCursor != nullptr)
        ms_supportsHardwareMouseCursor = ms_api->supportsHardwareMouseCursor();

    ms_shaderCapability = ms_api->getShaderCapability();                                 // slot 4
    ms_videoMemoryInMegabytes = ms_api->getVideoMemoryInMegabytes();                     // slot 7
    ms_requiresVertexAndPixelShaders = ms_api->requiresVertexAndPixelShaders();         // slot 5
    ms_allowMouseCursorConstrained = ms_engineOwnsWindow;
    setHardwareMouseCursorEnabled(true);
    unconstrainMouseCursor();
    showMouseCursor(false);
    setBrightnessContrastGamma(ms_brightness, ms_contrast, ms_gamma);
    if (ms_screenShotFormat > 2)                                                         // a signed compare in the exe
        ms_screenShotFormat = 2;
    return true;
}

// Graphics::remove (registered with the ExitChain as "Graphics::remove")
void Graphics::remove()
{
    ms_allowMouseCursorConstrained = false;                                              // mov byte, 0
    AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), []() { ClipCursor(nullptr); }); // call [ClipCursor] with NULL
    const GraphicsHost &host = GraphicsHostServices::get();
    if (host.setOtherAdapterRectsHandler)
        host.setOtherAdapterRectsHandler(nullptr);
    if (host.setDisplayModeChangedHandler)
        host.setDisplayModeChangedHandler(nullptr);
    if (ms_api != nullptr && ms_api->remove != nullptr)
        ms_api->remove();                                                                // slot 2
    const bool hadModule = ms_module != nullptr;
    ms_api = nullptr;
    if (hadModule)
    {
        if (!ExitChain::isFataling())
            FreeLibrary(ms_module);
        ms_module = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// getters of cached state
void Graphics::setTranslatePointFromGameToScreen(TranslatePointFromGameToScreen f) { ms_translatePointFromGameToScreen = f; }
int  Graphics::getShaderCapability() { return ms_shaderCapability; }
int  Graphics::getVideoMemoryInMegabytes() { return ms_videoMemoryInMegabytes; }
bool Graphics::requiresVertexAndPixelShaders() { return ms_requiresVertexAndPixelShaders; }
int  Graphics::getFrameNumber() { return ms_frameNumber; }
int  Graphics::getFrameBufferMaxWidth() { return ms_frameBufferMaxWidth; }
int  Graphics::getFrameBufferMaxHeight() { return ms_frameBufferMaxHeight; }
int  Graphics::getCurrentRenderTargetWidth() { return ms_currentRenderTargetWidth; }
int  Graphics::getCurrentRenderTargetHeight() { return ms_currentRenderTargetHeight; }
int  Graphics::getCurrentRenderTargetMaxWidth() { return ms_currentRenderTargetMaxWidth; }
int  Graphics::getCurrentRenderTargetMaxHeight() { return ms_currentRenderTargetMaxHeight; }
bool Graphics::isWindowed() { return ms_windowed; }

// setWindowedMode(!isWindowed)
void Graphics::toggleWindowedMode() { setWindowedMode(!ms_windowed); }

void Graphics::resize(int newWidth, int newHeight)
{
    ms_frameBufferMaxWidth = newWidth;
    ms_currentRenderTargetMaxWidth = newWidth;
    ms_currentRenderTargetWidth = newWidth;
    ms_viewportWidth = newWidth;
    ms_frameBufferMaxHeight = newHeight;
    ms_currentRenderTargetMaxHeight = newHeight;
    ms_currentRenderTargetHeight = newHeight;
    ms_viewportHeight = newHeight;
    ms_api->resize(newWidth, newHeight);                                                 // slot 21
    const bool wasConstrained = ms_mouseCursorConstrained;                               // read after the call but before unconstrain
    unconstrainMouseCursor();
    if (wasConstrained)
        constrainMouseCursor(0, 0, newWidth, newHeight);
}

void Graphics::getBrightnessContrastGamma(float &brightness, float &contrast, float &gamma)
{
    brightness = ms_brightness;
    contrast = ms_contrast;
    gamma = ms_gamma;
}

void Graphics::setBrightnessContrastGamma(float brightness, float contrast, float gamma)
{
    ms_brightness = brightness;
    ms_gamma = gamma;
    ms_contrast = contrast;
    ms_api->setBrightnessContrastGamma(brightness, contrast, gamma);                     // slot 20
}

float Graphics::getBrightness() { return ms_brightness; }
float Graphics::getContrast() { return ms_contrast; }
float Graphics::getGamma() { return ms_gamma; }
float Graphics::getDefaultBrightness() { return 1.0f; }
float Graphics::getDefaultContrast() { return 1.0f; }
float Graphics::getDefaultGamma() { return 1.0f; }

void Graphics::setBrightness(float brightness)
{
    ms_brightness = brightness;
    ms_api->setBrightnessContrastGamma(ms_brightness, ms_contrast, ms_gamma);
}

void Graphics::setContrast(float contrast)
{
    ms_contrast = contrast;
    ms_api->setBrightnessContrastGamma(ms_brightness, contrast, ms_gamma);
}

void Graphics::setGamma(float gamma)
{
    ms_gamma = gamma;
    ms_api->setBrightnessContrastGamma(ms_brightness, ms_contrast, gamma);
}

// plugin first, then re-apply the cursor clip rectangle
void Graphics::setWindowedMode(bool windowed)
{
    ms_api->setWindowedMode(windowed);                                                   // slot 22
    updateMouseCursorConstraint();
}

// ---------------------------------------------------------------------------------------------------------------------------------
// capability queries / device-lost wrappers (all are `jmp [ms_api + slot*4]` tail calls)
bool Graphics::supportsMipmappedCubeMaps() { return ms_api->supportsMipmappedCubeMaps(); }
bool Graphics::supportsScissorRect()                                                         // slot 16, NULL ms_api -> false
{
    if (ms_api == nullptr)
        return false;
    return ms_api->supportsScissorRect();
}
bool Graphics::supportsTwoSidedStencil() { return ms_api->supportsTwoSidedStencil(); }
bool Graphics::supportsStreamOffsets() { return ms_api->supportsStreamOffsets(); }
bool Graphics::isGdiVisible() { return ms_api->isGdiVisible(); }
bool Graphics::wasDeviceReset() { return ms_api->wasDeviceReset(); }
void Graphics::addDeviceLostCallback(CallbackFunction f) { ms_api->addDeviceLostCallback(f); }
void Graphics::removeDeviceLostCallback(CallbackFunction f) { ms_api->removeDeviceLostCallback(f); }
void Graphics::addDeviceRestoredCallback(CallbackFunction f) { ms_api->addDeviceRestoredCallback(f); }
void Graphics::removeDeviceRestoredCallback(CallbackFunction f) { ms_api->removeDeviceRestoredCallback(f); }
int  Graphics::getMaximumVertexBufferStreamCount() { return ms_api->getMaximumVertexBufferStreamCount(); }

// ---------------------------------------------------------------------------------------------------------------------------------
// last error
const StringId &Graphics::getLastError() { return ms_lastError; }

// both strings are replaced; the numeric id is left alone
void Graphics::setLastError(const char *stringTable, const char *stringText)
{
    ms_lastError = StringId(stringTable, stringText);
}

// copies the default (invalid) StringId (strings, id) into ms_lastError
void Graphics::clearLastError()
{
    ms_lastError.clear();
}

void Graphics::flushResources(bool fullReset)                                            // slot 8, null-checked
{
    if (ms_api->flushResources != nullptr)
        ms_api->flushResources(fullReset);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// render state with caching
GlFillMode Graphics::getFillMode() { return static_cast<GlFillMode>(ms_fillMode); }
void Graphics::setFillMode(GlFillMode fillMode)
{
    ms_api->setFillMode(fillMode);
    ms_fillMode = fillMode;
}
GlCullMode Graphics::getCullMode() { return static_cast<GlCullMode>(ms_cullMode); }
void Graphics::setCullMode(GlCullMode cullMode)
{
    ms_api->setCullMode(cullMode);
    ms_cullMode = cullMode;
}
float Graphics::getPointSize() { return ms_pointSize; }
void Graphics::setPointSize(float size)
{
    ms_api->setPointSize(size);
    ms_pointSize = size;
}
float Graphics::getPointSizeMin() { return ms_pointSizeMin; }
void Graphics::setPointSizeMin(float size)
{
    ms_api->setPointSizeMin(size);
    ms_pointSizeMin = size;
}
float Graphics::getPointSizeMax() { return ms_pointSizeMax; }
void Graphics::setPointSizeMax(float size)
{
    ms_api->setPointSizeMax(size);
    ms_pointSizeMax = size;
}
bool Graphics::getPointScaleEnable() { return ms_pointScaleEnable; }
void Graphics::setPointScaleEnable(bool enable)
{
    ms_api->setPointScaleEnable(enable);
    ms_pointScaleEnable = enable;
}
void Graphics::getPointScaleFactor(float &a, float &b, float &c)
{
    a = ms_pointScaleFactorA;
    b = ms_pointScaleFactorB;
    c = ms_pointScaleFactorC;
}
void Graphics::setPointScaleFactor(float a, float b, float c)
{
    ms_api->setPointScaleFactor(a, b, c);
    ms_pointScaleFactorA = a;
    ms_pointScaleFactorB = b;
    ms_pointScaleFactorC = c;
}
bool Graphics::getPointSpriteEnable() { return ms_pointSpriteEnable; }
void Graphics::setPointSpriteEnable(bool enable)
{
    ms_api->setPointSpriteEnable(enable);
    ms_pointSpriteEnable = enable;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// frame
void Graphics::update(float elapsedTime)                                                 // slot 32; counts frames
{
    ms_api->update(elapsedTime);
    ++ms_frameNumber;
}
void Graphics::beginScene() { ms_api->beginScene(); }
void Graphics::endScene() { ms_api->endScene(); }
bool Graphics::copyRenderTargetToNonRenderTargetTexture() { return ms_api->copyRenderTargetToNonRenderTargetTexture(); }
bool Graphics::present() { return ms_api->present(); }
bool Graphics::present(HWND window, int width, int height) { return ms_api->presentToWindow(window, width, height); }

void Graphics::clearViewport(bool clearColor, uint32_t colorValue, bool clearDepth, float depthValue, bool clearStencil, uint32_t stencilValue)
{
    ms_api->clearViewport(clearColor, colorValue, clearDepth, depthValue, clearStencil, stencilValue);
}

// slot 37; the render target size caches follow the target (mip-reduced, at least 1) or the frame buffer when texture == NULL
void Graphics::setRenderTarget(Texture *texture, CubeFace cubeFace, int mipmapLevel)
{
    ms_api->setRenderTarget(texture, cubeFace, mipmapLevel);
    if (texture != nullptr)
    {
        // width (+0x18) >> mip and height (+0x1c) >> mip, compared unsigned against 2 (so a result of 0 or 1 selects the constant 1)
        uint32_t w = static_cast<uint32_t>(texture->getWidth()) >> (static_cast<unsigned>(mipmapLevel) & 0x1f);
        uint32_t h = static_cast<uint32_t>(texture->getHeight()) >> (static_cast<unsigned>(mipmapLevel) & 0x1f);
        if (w < 2) w = 1;
        ms_currentRenderTargetMaxWidth = static_cast<int>(w);
        ms_currentRenderTargetWidth = static_cast<int>(w);
        if (h < 2) h = 1;
        ms_currentRenderTargetMaxHeight = static_cast<int>(h);
        ms_currentRenderTargetHeight = static_cast<int>(h);
        return;
    }
    ms_currentRenderTargetMaxWidth = ms_frameBufferMaxWidth;
    ms_currentRenderTargetWidth = ms_frameBufferMaxWidth;
    ms_currentRenderTargetMaxHeight = ms_frameBufferMaxHeight;
    ms_currentRenderTargetHeight = ms_frameBufferMaxHeight;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// screenshots
GlScreenShotFormat Graphics::getScreenShotFormat() { return static_cast<GlScreenShotFormat>(ms_screenShotFormat); }
void Graphics::setScreenShotFormat(GlScreenShotFormat format) { ms_screenShotFormat = format; }
int  Graphics::getScreenShotQuality() { return ms_screenShotQuality; }

void Graphics::setScreenShotQuality(int quality)
{
    if (quality < -1)
    {
        ms_screenShotQuality = -1;
        return;
    }
    ms_screenShotQuality = 100;
    if (quality < 101)
        ms_screenShotQuality = quality;
}

bool Graphics::screenShot(const char *fileName)
{
    return ms_api->screenShot(static_cast<GlScreenShotFormat>(ms_screenShotFormat), ms_screenShotQuality, fileName);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// shaders
ShaderImplementationGraphicsData *Graphics::createShaderImplementationGraphicsData(const ShaderImplementation &s)
{
    return ms_api->createShaderImplementationGraphicsData(s);
}
StaticShaderGraphicsData *Graphics::createStaticShaderGraphicsData(const StaticShader &s)
{
    return ms_api->createStaticShaderGraphicsData(s);
}
void Graphics::setBadVertexShaderStaticShader(const StaticShader *shader) { ms_api->setBadVertexShaderStaticShader(shader); }

void Graphics::setStaticShader(const StaticShader &shader, int pass)
{
    ms_shaderValidated = staticShaderGraphicsDataPresent(shader);
    if (ms_shaderValidated)
        ms_api->setStaticShader(shader, pass);
}

ShaderImplementationPassVertexShaderGraphicsData *Graphics::createVertexShaderData(const ShaderImplementationPassVertexShader &vs)
{
    return ms_api->createVertexShaderData(vs);
}
ShaderImplementationPassPixelShaderProgramGraphicsData *Graphics::createPixelShaderProgramData(const ShaderImplementationPassPixelShaderProgram &ps)
{
    return ms_api->createPixelShaderProgramData(ps);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// mouse cursor
// enabled only when the plugin supports it, the config allows it and the caller asks for it
void Graphics::setHardwareMouseCursorEnabled(bool enabled)
{
    if (ms_supportsHardwareMouseCursor && ConfigClientGraphics::getUseHardwareMouseCursor() && enabled)
    {
        ms_hardwareMouseCursorEnabled = true;
        return;
    }
    ms_hardwareMouseCursorEnabled = false;
}

bool Graphics::getHardwareMouseCursorEnabled() { return ms_hardwareMouseCursorEnabled; }

bool Graphics::setMouseCursor(const Texture &mouseCursorTexture, int hotSpotX, int hotSpotY)
{
    if (!ms_hardwareMouseCursorEnabled)
        return false;

    if (!ConfigClientGraphics::getHardwareMouseCursorUseOriginalAlpha() && !mouseCursorTexture.m_cursorHack)
    {
        // clamp the alpha channel of the 32x32 cursor to 0/255 once per texture
        Texture &texture = const_cast<Texture &>(mouseCursorTexture);
        Texture::LockData lockData(TF_ARGB_8888, CF_none, 0, 0, 0, 32, 32, false);
        texture.lock(lockData);
        const int pitch = lockData.getPitch();
        uint8_t *row = static_cast<uint8_t *>(lockData.getPixelData());
        for (int y = 0; y < 32; ++y)
        {
            uint8_t *pixel = row;
            for (int x = 0; x < 32; ++x)
            {
                pixel[3] = (pixel[3] < 0x80) ? 0 : 0xff;
                pixel += 4;
            }
            row += pitch;
        }
        texture.unlock(lockData);
        texture.m_cursorHack = true;
    }
    return ms_api->setMouseCursor(mouseCursorTexture, hotSpotX, hotSpotY);               // slot 44
}

bool Graphics::showMouseCursor(bool cursorVisible)
{
    if (ms_hardwareMouseCursorEnabled)
        return ms_api->showMouseCursor(cursorVisible);
    return false;
}

// written with LONG* because the exe passes the translate function pointers LONG*
void Graphics::defaultTranslatePointFromGameToScreen(LONG *x, LONG *y)
{
    POINT point;
    point.x = *x;
    point.y = *y;
    ClientToScreen(reinterpret_cast<HWND>(GraphicsHostServices::getWindow()), &point);
    *x = point.x;
    *y = point.y;
}

void Graphics::setSystemMouseCursorPosition(int x, int y)
{
    if (GraphicsHostServices::isApplicationActive())
    {
        LONG px = x;
        LONG py = y;
        ms_translatePointFromGameToScreen(&px, &py);
        AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), [px, py]() { SetCursorPos(px, py); });
    }
}

void Graphics::setAllowMouseCursorConstrained(bool allow)
{
    if (ms_allowMouseCursorConstrained != allow)
    {
        ms_allowMouseCursorConstrained = allow;
        updateMouseCursorConstraint();
    }
}

// clip the cursor to the game rectangle (translated to screen space) or release it
void Graphics::updateMouseCursorConstraint()
{
    if (ms_allowMouseCursorConstrained && ConfigClientGraphics::getConstrainMouseCursorToWindow())
    {
        LONG offsetX = 0;
        LONG offsetY = 0;
        ms_translatePointFromGameToScreen(&offsetX, &offsetY);
        RECT rect;
        rect.left = ms_mouseConstrainX0 + offsetX;
        rect.right = ms_mouseConstrainX1 + offsetX;
        rect.top = ms_mouseConstrainY0 + offsetY;
        rect.bottom = ms_mouseConstrainY1 + offsetY;
        AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), [&rect]() { ClipCursor(&rect); });
        return;
    }
    AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), []() { ClipCursor(nullptr); });
}

void Graphics::constrainMouseCursor(int x0, int y0, int x1, int y1)
{
    ms_mouseConstrainX0 = x0;
    ms_mouseCursorConstrained = true;
    ms_mouseConstrainY0 = y0;
    ms_mouseConstrainX1 = x1;
    ms_mouseConstrainY1 = y1;
    updateMouseCursorConstraint();
}

void Graphics::unconstrainMouseCursor()
{
    ms_mouseCursorConstrained = false;
    ms_mouseConstrainX0 = 0;
    ms_mouseConstrainY0 = 0;
    ms_mouseConstrainX1 = ms_frameBufferMaxWidth - 1;
    ms_mouseConstrainY1 = ms_frameBufferMaxHeight - 1;
    updateMouseCursorConstraint();
}

// ---------------------------------------------------------------------------------------------------------------------------------
// transforms / state
void Graphics::setViewport(int x, int y, int width, int height, float minZ, float maxZ)
{
    ms_api->setViewport(x, y, width, height, minZ, maxZ);
    ms_viewportWidth = width;
    ms_viewportHeight = height;
    ms_viewportY = y;
    ms_viewportX = x;
}
// not an exe function: the statics read directly by Graphics::drawCircle
void Graphics::getViewport(int &x, int &y, int &width, int &height)
{
    x = ms_viewportX;
    y = ms_viewportY;
    width = ms_viewportWidth;
    height = ms_viewportHeight;
}

void Graphics::setScissorRect(bool enabled, int x, int y, int width, int height)
{
    ms_api->setScissorRect(enabled, x, y, width, height);
}
void Graphics::setWorldToCameraTransform(const Transform &transform, const Vector &cameraPosition)
{
    ms_api->setWorldToCameraTransform(transform, cameraPosition);
}
void Graphics::setProjectionMatrix(const GlMatrix4x4 &projectionMatrix) { ms_api->setProjectionMatrix(projectionMatrix); }

// slot 50. The enabled flag is masked with the never-written flag: `enabled & (fogForcedOff ? 0 : 0xff)`.
// Note: the exe does NOT cache the fog parameters; getFog returns the (never updated) statics.
void Graphics::setFog(bool enabled, float density, const PackedArgb &color)
{
    ms_api->setFog(enabled && !ms_fogForcedOff, density, color);
}

namespace
{
    bool  ms_fogEnabled;
    float ms_fogDensity;
    uint32_t ms_fogColorArgb;         // zeroed by the static initialiser
}
void Graphics::getFog(bool &enabled, float &density, PackedArgb &color)
{
    enabled = ms_fogEnabled;
    density = ms_fogDensity;
    color = PackedArgb(ms_fogColorArgb);
}

void Graphics::setObjectToWorldTransformAndScale(const Transform &objectToWorld, const Vector &scale)
{
    ms_api->setObjectToWorldTransformAndScale(objectToWorld, scale);
}
void Graphics::setGlobalTexture(Tag tag, const Texture &texture) { ms_api->setGlobalTexture(tag, texture); }
void Graphics::releaseAllGlobalTextures() { ms_api->releaseAllGlobalTextures(); }
void Graphics::setTextureTransform(int stage, bool enabled, int dimension, bool projected, const float *transform)
{
    ms_api->setTextureTransform(stage, enabled, dimension, projected, transform);
}
void Graphics::setVertexShaderUserConstants(int index, float c0, float c1, float c2, float c3)
{
    ms_api->setVertexShaderUserConstants(index, c0, c1, c2, c3);
}
void Graphics::setPixelShaderUserConstants(const VectorRgba *constants, int count)
{
    ms_api->setPixelShaderUserConstants(constants, count);
}
void Graphics::setAlphaFadeOpacity(bool enabled, float opacity) { ms_api->setAlphaFadeOpacity(enabled, opacity); }

// slot 58 -- the plugin expects the STLport vector layout {begin, end, end-of-storage}
void Graphics::setLights(const LightList &lightList)
{
    StlportLightVector vector;
    vector.start = lightList.empty() ? nullptr : const_cast<const Light **>(lightList.data());
    vector.finish = vector.start + lightList.size();
    vector.endOfStorage = vector.finish;
    ms_api->setLights(vector);
}

void Graphics::setBloomEnabled(bool enabled) { ms_api->setBloomEnabled(enabled); }

// ---------------------------------------------------------------------------------------------------------------------------------
// vertex / index buffers / textures
void Graphics::setVertexBuffer(const HardwareVertexBuffer &vertexBuffer) { ms_api->setVertexBuffer(vertexBuffer); }
void Graphics::setVertexBuffer(const VertexBufferVector &vertexBufferVector) { ms_api->setVertexBufferVector(vertexBufferVector); }
StaticVertexBufferGraphicsData *Graphics::createVertexBufferData(const StaticVertexBuffer &vb) { return ms_api->createStaticVertexBufferData(vb); }
DynamicVertexBufferGraphicsData *Graphics::createVertexBufferData(const DynamicVertexBuffer &vb) { return ms_api->createDynamicVertexBufferData(vb); }
VertexBufferVectorGraphicsData *Graphics::createVertexBufferVectorData(const VertexBufferVector &v) { return ms_api->createVertexBufferVectorData(v); }
void Graphics::setDynamicIndexBufferSize(int numberOfIndices) { ms_api->setDynamicIndexBufferSize(numberOfIndices); }   // slot 67 (NULL in the plugins)
void Graphics::setIndexBuffer(const HardwareIndexBuffer &indexBuffer) { ms_api->setIndexBuffer(indexBuffer); }
StaticIndexBufferGraphicsData *Graphics::createIndexBufferData(const StaticIndexBuffer &ib) { return ms_api->createStaticIndexBufferData(ib); }
DynamicIndexBufferGraphicsData *Graphics::createIndexBufferData() { return ms_api->createDynamicIndexBufferData(); }

void Graphics::getOneToOneUVMapping(int textureWidth, int textureHeight, float &u0, float &v0, float &u1, float &v1)
{
    ms_api->getOneToOneUVMapping(textureWidth, textureHeight, u0, v0, u1, v1);
}
TextureGraphicsData *Graphics::createTextureData(const Texture &texture, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
{
    return ms_api->createTextureData(texture, runtimeFormats, numberOfRuntimeFormats);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// draw: every wrapper tests the latch set by setStaticShader before calling the plugin
void Graphics::drawPointList() { if (ms_shaderValidated) ms_api->drawPointList(); }
void Graphics::drawLineList() { if (ms_shaderValidated) ms_api->drawLineList(); }
void Graphics::drawLineStrip() { if (ms_shaderValidated) ms_api->drawLineStrip(); }
void Graphics::drawTriangleList() { if (ms_shaderValidated) ms_api->drawTriangleList(); }
void Graphics::drawTriangleStrip() { if (ms_shaderValidated) ms_api->drawTriangleStrip(); }
void Graphics::drawTriangleFan() { if (ms_shaderValidated) ms_api->drawTriangleFan(); }
void Graphics::drawQuadList() { if (ms_shaderValidated) ms_api->drawQuadList(); }
void Graphics::drawIndexedPointList() { if (ms_shaderValidated) ms_api->drawIndexedPointList(); }
void Graphics::drawIndexedLineList() { if (ms_shaderValidated) ms_api->drawIndexedLineList(); }
void Graphics::drawIndexedLineStrip() { if (ms_shaderValidated) ms_api->drawIndexedLineStrip(); }
void Graphics::drawIndexedTriangleList() { if (ms_shaderValidated) ms_api->drawIndexedTriangleList(); }
void Graphics::drawIndexedTriangleStrip() { if (ms_shaderValidated) ms_api->drawIndexedTriangleStrip(); }
void Graphics::drawIndexedTriangleFan() { if (ms_shaderValidated) ms_api->drawIndexedTriangleFan(); }

void Graphics::drawPointList(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialPointList(startVertex, primitiveCount);
}
void Graphics::drawLineList(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialLineList(startVertex, primitiveCount);
}
void Graphics::drawLineStrip(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialLineStrip(startVertex, primitiveCount);
}
void Graphics::drawTriangleList(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialTriangleList(startVertex, primitiveCount);
}
void Graphics::drawTriangleStrip(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialTriangleStrip(startVertex, primitiveCount);
}
void Graphics::drawTriangleFan(int startVertex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialTriangleFan(startVertex, primitiveCount);
}
void Graphics::drawIndexedPointList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedPointList(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::drawIndexedLineList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedLineList(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::drawIndexedLineStrip(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedLineStrip(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::drawIndexedTriangleList(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedTriangleList(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::drawIndexedTriangleStrip(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedTriangleStrip(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::drawIndexedTriangleFan(int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
{
    if (ms_shaderValidated) ms_api->drawPartialIndexedTriangleFan(baseIndex, minimumVertexIndex, numberOfVertices, startIndex, primitiveCount);
}
void Graphics::optimizeIndexBuffer(Index *indices, int numIndices) { ms_api->optimizeIndexBuffer(indices, numIndices); }
