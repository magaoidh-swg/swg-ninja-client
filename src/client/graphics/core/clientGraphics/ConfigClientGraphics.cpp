// ConfigClientGraphics.cpp -- install (every key, section and default as in the original) and the getters.
#include "clientGraphics/ConfigClientGraphics.h"
#include "ConfigFile.h"

namespace
{
    // statics at (bool/int/float, zero-initialised in the exe's .bss)
    int   s_rasterMajor;
    int   s_screenWidth;
    int   s_screenHeight;
    bool  s_windowed;
    bool  s_borderlessWindow;
    int   s_colorBufferBitDepth;
    int   s_alphaBufferBitDepth;
    int   s_zBufferBitDepth;
    int   s_stencilBufferBitDepth;
    bool  s_validateShaderImplementations;
    bool  s_screenShotBackBuffer;                // no getter in the original
    bool  s_disableMultiStreamVertexBuffers;
    bool  s_nPatchTest;                          // no getter in the original
    bool  s_disableOcclusionCulling;
    bool  s_logBadCustomizationData;
    float s_dpvsMinimumObjectWidth;
    float s_dpvsMinimumObjectHeight;
    float s_dpvsMinimumObjectOpacity;
    float s_dpvsImageScale;
    bool  s_useHardwareMouseCursor;
    bool  s_hardwareMouseCursorUseOriginalAlpha;
    bool  s_constrainMouseCursorToWindow;
    bool  s_enableLightScaling;
    int   s_discardHighestMipMapLevels;
    int   s_discardHighestNormalMipMapLevels;
    bool  s_loadAllAssetsRegardlessOfShaderCapability;
    bool  s_loadGpa;

    const char *const cs_clientGraphics = "ClientGraphics";
    const char *const cs_sharedFoundation = "SharedFoundation";
}

// ConfigClientGraphics::install. The order of the reads is the order of the original (matters for nothing but readability
// every read is independent).
void ConfigClientGraphics::install(const ConfigFile &config, const Defaults &defaults)
{
    s_rasterMajor = config.getKeyInt(cs_clientGraphics, "rasterMajor", 0, defaults.rasterMajor);

    // screenWidth/screenHeight: [SharedFoundation] supplies the default for the [ClientGraphics] key
    const int sharedWidth = config.getKeyInt(cs_sharedFoundation, "screenWidth", 0, defaults.screenWidth);
    s_screenWidth = config.getKeyInt(cs_clientGraphics, "screenWidth", 0, sharedWidth);
    const int sharedHeight = config.getKeyInt(cs_sharedFoundation, "screenHeight", 0, defaults.screenHeight);
    s_screenHeight = config.getKeyInt(cs_clientGraphics, "screenHeight", 0, sharedHeight);

    const bool sharedWindowed = config.getKeyBool(cs_sharedFoundation, "windowed", 0, defaults.windowed);
    s_windowed = config.getKeyBool(cs_clientGraphics, "windowed", 0, sharedWindowed);
    s_borderlessWindow = config.getKeyBool(cs_clientGraphics, "borderlessWindow", 0, false);

    s_colorBufferBitDepth = config.getKeyInt(cs_clientGraphics, "colorBufferBitDepth", 0, defaults.colorBufferBitDepth);
    s_alphaBufferBitDepth = config.getKeyInt(cs_clientGraphics, "alphaBufferBitDepth", 0, defaults.alphaBufferBitDepth);
    s_zBufferBitDepth = config.getKeyInt(cs_clientGraphics, "zBufferBitDepth", 0, defaults.zBufferBitDepth);
    s_stencilBufferBitDepth = config.getKeyInt(cs_clientGraphics, "stencilBufferBitDepth", 0, defaults.stencilBufferBitDepth);

    s_validateShaderImplementations = config.getKeyBool(cs_clientGraphics, "validateShaderImplementations", 0, true);
    s_screenShotBackBuffer = config.getKeyBool(cs_clientGraphics, "screenShotBackBuffer", 0, false);
    s_disableMultiStreamVertexBuffers = config.getKeyBool(cs_clientGraphics, "disableMultiStreamVertexBuffers", 0, true);
    s_nPatchTest = config.getKeyBool(cs_clientGraphics, "nPatchTest", 0, false);
    s_disableOcclusionCulling = config.getKeyBool(cs_clientGraphics, "disableOcclusionCulling", 0, false);
    s_logBadCustomizationData = config.getKeyBool(cs_clientGraphics, "logBadCustomizationData", 0, false);

    s_dpvsMinimumObjectWidth = config.getKeyFloat(cs_clientGraphics, "dpvsMinimumObjectWidth", 0, 8.0f);
    s_dpvsMinimumObjectHeight = config.getKeyFloat(cs_clientGraphics, "dpvsMinimumObjectHeight", 0, 8.0f);
    s_dpvsMinimumObjectOpacity = config.getKeyFloat(cs_clientGraphics, "dpvsMinimumObjectOpacity", 0, 1.0f);
    s_dpvsImageScale = config.getKeyFloat(cs_clientGraphics, "dpvsImageScale", 0, 0.5f);

    s_useHardwareMouseCursor = config.getKeyBool(cs_clientGraphics, "useHardwareMouseCursor", 0, false);
    s_hardwareMouseCursorUseOriginalAlpha = config.getKeyBool(cs_clientGraphics, "hardwareMouseCursorUseOriginalAlpha", 0, false);
    s_constrainMouseCursorToWindow = config.getKeyBool(cs_clientGraphics, "constrainMouseCursorToWindow", 0, true);
    s_enableLightScaling = config.getKeyBool(cs_clientGraphics, "enableLightScaling", 0, true);
    s_discardHighestMipMapLevels = config.getKeyInt(cs_clientGraphics, "discardHighestMipMapLevels", 0, 0);
    s_discardHighestNormalMipMapLevels = config.getKeyInt(cs_clientGraphics, "discardHighestNormalMipMapLevels", 0, 0);
    s_loadAllAssetsRegardlessOfShaderCapability = config.getKeyBool(cs_clientGraphics, "loadAllAssetsRegardlessOfShaderCapability", 0, false);
    s_loadGpa = config.getKeyBool(cs_clientGraphics, "loadGpa", 0, false);
}

int   ConfigClientGraphics::getRasterMajor() { return s_rasterMajor; }
int   ConfigClientGraphics::getScreenWidth() { return s_screenWidth; }
int   ConfigClientGraphics::getScreenHeight() { return s_screenHeight; }
bool  ConfigClientGraphics::getWindowed() { return s_windowed; }
bool  ConfigClientGraphics::getBorderlessWindow() { return s_borderlessWindow; }
int   ConfigClientGraphics::getColorBufferBitDepth() { return s_colorBufferBitDepth; }
int   ConfigClientGraphics::getAlphaBufferBitDepth() { return s_alphaBufferBitDepth; }
int   ConfigClientGraphics::getZBufferBitDepth() { return s_zBufferBitDepth; }
int   ConfigClientGraphics::getStencilBufferBitDepth() { return s_stencilBufferBitDepth; }
bool  ConfigClientGraphics::getValidateShaderImplementations() { return s_validateShaderImplementations; }
bool  ConfigClientGraphics::getDisableMultiStreamVertexBuffers() { return s_disableMultiStreamVertexBuffers; }
bool  ConfigClientGraphics::getDisableOcclusionCulling() { return s_disableOcclusionCulling; }
bool  ConfigClientGraphics::getLogBadCustomizationData() { return s_logBadCustomizationData; }
float ConfigClientGraphics::getDpvsMinimumObjectWidth() { return s_dpvsMinimumObjectWidth; }
float ConfigClientGraphics::getDpvsMinimumObjectHeight() { return s_dpvsMinimumObjectHeight; }
float ConfigClientGraphics::getDpvsMinimumObjectOpacity() { return s_dpvsMinimumObjectOpacity; }
float ConfigClientGraphics::getDpvsImageScale() { return s_dpvsImageScale; }
bool  ConfigClientGraphics::getUseHardwareMouseCursor() { return s_useHardwareMouseCursor; }
bool  ConfigClientGraphics::getHardwareMouseCursorUseOriginalAlpha() { return s_hardwareMouseCursorUseOriginalAlpha; }
bool  ConfigClientGraphics::getConstrainMouseCursorToWindow() { return s_constrainMouseCursorToWindow; }
bool  ConfigClientGraphics::getEnableLightScaling() { return s_enableLightScaling; }
int   ConfigClientGraphics::getDiscardHighestMipMapLevels() { return s_discardHighestMipMapLevels; }
int   ConfigClientGraphics::getDiscardHighestNormalMipMapLevels() { return s_discardHighestNormalMipMapLevels; }
bool  ConfigClientGraphics::getLoadAllAssetsRegardlessOfShaderCapability() { return s_loadAllAssetsRegardlessOfShaderCapability; }
bool  ConfigClientGraphics::getLoadGpa() { return s_loadGpa; }
