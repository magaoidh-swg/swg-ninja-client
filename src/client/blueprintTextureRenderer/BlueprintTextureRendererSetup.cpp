// BlueprintTextureRendererSetup.cpp -- see BlueprintTextureRendererSetup.h.
#include "BlueprintTextureRendererSetup.h"

#include "BlueprintTextureRendererTemplate.h"
#include "ConfigClientTextureRenderer.h"
#include "SetupClientTextureRenderer.h"

void bindBlueprintTextureRenderer()
{
    SetupClientTextureRenderer::setConfigInstall(static_cast<SetupClientTextureRenderer::InstallFunction>(&ConfigClientTextureRenderer::install));
    SetupClientTextureRenderer::setBlueprintTextureRendererTemplateInstall(&BlueprintTextureRendererTemplate::install);
}
