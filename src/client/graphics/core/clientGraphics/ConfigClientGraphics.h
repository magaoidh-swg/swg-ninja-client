// ConfigClientGraphics.h -- the [ClientGraphics] config section, read once at startup.
// Differences from the original: the original reads the global ConfigFile; this repository's ConfigFile is an instance, so install()
// takes it (same pattern as ConfigSharedFoundation::install). The 2005 Defaults struct has 8 ints (rasterMajor, windowed, screenWidth,
// screenHeight, color/alpha/z/stencil bit depth).  screenShotBackBuffer and nPatchTest are read by install but have no getter in the 2005 client.
#ifndef SWG_CLIENT_GRAPHICS_CORE_CONFIGCLIENTGRAPHICS_H
#define SWG_CLIENT_GRAPHICS_CORE_CONFIGCLIENTGRAPHICS_H

class ConfigFile;

class ConfigClientGraphics
{
public:
    struct Defaults
    {
        int  rasterMajor;
        bool windowed;
        int  screenWidth;
        int  screenHeight;
        int  colorBufferBitDepth;
        int  alphaBufferBitDepth;
        int  zBufferBitDepth;
        int  stencilBufferBitDepth;
    };

    static void  install(const ConfigFile &config, const Defaults &defaults);

    static int   getRasterMajor();
    static int   getScreenWidth();
    static int   getScreenHeight();
    static bool  getWindowed();
    static bool  getBorderlessWindow();
    static int   getColorBufferBitDepth();
    static int   getAlphaBufferBitDepth();
    static int   getZBufferBitDepth();
    static int   getStencilBufferBitDepth();
    static bool  getValidateShaderImplementations();
    static bool  getDisableMultiStreamVertexBuffers();
    static bool  getDisableOcclusionCulling();
    static bool  getLogBadCustomizationData();
    static float getDpvsMinimumObjectWidth();
    static float getDpvsMinimumObjectHeight();
    static float getDpvsMinimumObjectOpacity();
    static float getDpvsImageScale();
    static bool  getUseHardwareMouseCursor();
    static bool  getHardwareMouseCursorUseOriginalAlpha();
    static bool  getConstrainMouseCursorToWindow();
    static bool  getEnableLightScaling();
    static int   getDiscardHighestMipMapLevels();
    static int   getDiscardHighestNormalMipMapLevels();
    static bool  getLoadAllAssetsRegardlessOfShaderCapability();
    static bool  getLoadGpa();

private:
    ConfigClientGraphics();
};

#endif
