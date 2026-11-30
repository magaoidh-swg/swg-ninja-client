// ConfigClientTextureRenderer.h -- the one configuration switch of the clientTextureRenderer library.
//
#ifndef SWG_CLIENT_BLUEPRINTTEXTURERENDERER_CONFIGCLIENTTEXTURERENDERER_H
#define SWG_CLIENT_BLUEPRINTTEXTURERENDERER_CONFIGCLIENTTEXTURERENDERER_H

class ConfigFile;

class ConfigClientTextureRenderer
{
public:
    static void setConfigSource(const ConfigFile *config);       // reconstruction glue: the ConfigFile install() reads
    static void install();                                       // reads the registered source
    static void install(const ConfigFile &config);
    static bool getDisableTextureBaking();

private:
    ConfigClientTextureRenderer();
};

#endif
