// BlueprintTextureRendererSetup.h -- binds the two installer hooks SetupClientTextureRenderer::install leaves open to this package
//   ConfigClientTextureRenderer::install  and BlueprintTextureRendererTemplate::install.
// Call bindBlueprintTextureRenderer() once before SetupClientTextureRenderer::install().
#ifndef SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERERSETUP_H
#define SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERERSETUP_H

void bindBlueprintTextureRenderer();

#endif
