// SetupClientTextureRenderer.h -- installs the clientTextureRenderer library.
//
#ifndef SWG_CLIENT_TEXTURERENDERER_SETUPCLIENTTEXTURERENDERER_H
#define SWG_CLIENT_TEXTURERENDERER_SETUPCLIENTTEXTURERENDERER_H

class SetupClientTextureRenderer
{
public:
    typedef void (*InstallFunction)();

    static void setConfigInstall(InstallFunction function);                    // ConfigClientTextureRenderer::install
    static void setBlueprintTextureRendererTemplateInstall(InstallFunction function);   // BlueprintTextureRendererTemplate::install

    static void install();

private:
    SetupClientTextureRenderer();
};

#endif
