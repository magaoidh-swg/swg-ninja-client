#include "CreationPresentationBindings.h"
#include "CuiAvatarCreationEmotes.h"
#include "CuiAnimationManager.h"
#include "PlanetInfoManagerClient.h"
#include "SwgCuiCreationHost.h"
#include "TangibleObject.h"
namespace { bool s_installed = false; SwgCuiCreationHost::Services s_previous; }
void CreationPresentationBindings::install()
{
    if (s_installed) return;
    auto &c = SwgCuiCreationHost::services(); s_previous = c;
    // Registration is lazy: no UI root is required until an emote is requested.
    c.findRandomEmote = &CuiAvatarCreationEmotes::findRandomEmote;
    c.playEmote = [](void *creature, const std::string &emote) { if (creature) CuiAnimationManager::attemptPlayEmote(creature, nullptr, emote); };
    c.createPlanetObject = [](const std::string &name) -> void * { return PlanetInfoManagerClient::createObjectForPlanet(name, true); };
    c.getPlanetName = [](const void *object) { const char *const name = object ? static_cast<const TangibleObject *>(object)->getDebugName() : nullptr; return std::string(name ? name : ""); };
    c.getPlanetLocalizedName = [](const void *object) { return object ? static_cast<const TangibleObject *>(object)->getLocalizedName() : Unicode::String(); };
    c.getPlanetLocalizedDescription = [](const void *object) { Unicode::String result; if (object) static_cast<const TangibleObject *>(object)->getLocalizedDescription(result); return result; };
    s_installed = true;
}
void CreationPresentationBindings::remove()
{
    if (!s_installed) return;
    auto &c = SwgCuiCreationHost::services();
    c.findRandomEmote = s_previous.findRandomEmote; c.playEmote = s_previous.playEmote;
    c.createPlanetObject = s_previous.createPlanetObject; c.getPlanetName = s_previous.getPlanetName;
    c.getPlanetLocalizedName = s_previous.getPlanetLocalizedName; c.getPlanetLocalizedDescription = s_previous.getPlanetLocalizedDescription;
    s_previous = SwgCuiCreationHost::Services(); CuiAvatarCreationEmotes::remove(); PlanetInfoManagerClient::reset(); s_installed = false;
}
bool CreationPresentationBindings::isInstalled() { return s_installed; }
