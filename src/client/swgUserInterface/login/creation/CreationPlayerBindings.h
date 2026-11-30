// Production data services for the original Pre-CU creation screens.
#ifndef SWG_CREATION_PLAYER_BINDINGS_H
#define SWG_CREATION_PLAYER_BINDINGS_H
class ConfigFile;
namespace CreationPlayerBindings
{
    void install(const ConfigFile &config);
    void remove();
    // only the eight hooks of the administrator's biography editor (SwgCuiBiographyEdit): the player object lookup, the holding creature, the biography accessors and the
    // command sender.  install() calls it; the biography editor needs nothing of the creation data.
    void installBiographyEditor();
    void removeBiographyEditor();
    bool isInstalled();
}
#endif
