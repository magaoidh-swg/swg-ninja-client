// ConfigClientTextureRenderer.cpp -- see ConfigClientTextureRenderer.h.
#include "ConfigClientTextureRenderer.h"

#include "ConfigFile.h"
#include "ShaderHost.h"

namespace
{
    bool               s_disableTextureBaking = false;
    const ConfigFile  *s_config = nullptr;
}

void ConfigClientTextureRenderer::setConfigSource(const ConfigFile *config) { s_config = config; }

void ConfigClientTextureRenderer::install(const ConfigFile &config)
{
    s_disableTextureBaking = config.getKeyBool("ClientTextureRenderer", "disableTextureBaking", 0, false);
}

void ConfigClientTextureRenderer::install()
{
    if (s_config)
        install(*s_config);
    else
        ShaderHost::unimplemented("ConfigClientTextureRenderer::install: no ConfigFile registered, disableTextureBaking stays false");
}

bool ConfigClientTextureRenderer::getDisableTextureBaking() { return s_disableTextureBaking; }
