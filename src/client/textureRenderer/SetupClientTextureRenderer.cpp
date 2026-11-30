// SetupClientTextureRenderer.cpp -- see SetupClientTextureRenderer.h.
#include "SetupClientTextureRenderer.h"

#include "InstallTimer.h"
#include "ShaderHost.h"
#include "TextureRendererList.h"
#include "TextureRendererManager.h"
#include "TextureRendererShaderPrimitive.h"

namespace
{
    SetupClientTextureRenderer::InstallFunction s_configInstall = nullptr;
    SetupClientTextureRenderer::InstallFunction s_blueprintTemplateInstall = nullptr;
}

void SetupClientTextureRenderer::setConfigInstall(InstallFunction function) { s_configInstall = function; }
void SetupClientTextureRenderer::setBlueprintTextureRendererTemplateInstall(InstallFunction function) { s_blueprintTemplateInstall = function; }

void SetupClientTextureRenderer::install()
{
    InstallTimer const installTimer("SetupClientTextureRenderer::install");

    if (s_configInstall)
        s_configInstall();
    else
        ShaderHost::unimplemented("SetupClientTextureRenderer::install: ConfigClientTextureRenderer::install is not bound");

    TextureRendererList::install();

    if (s_blueprintTemplateInstall)
        s_blueprintTemplateInstall();
    else
        ShaderHost::unimplemented("SetupClientTextureRenderer::install: BlueprintTextureRendererTemplate::install is not bound");

    TextureRendererShaderPrimitive::install();
    TextureRendererManager::install();
}
