// CuiAvatarViewerBindings.h -- the production bindings of the character-select preview creature and of the 3D viewer hooks of the login and creation screens.
#ifndef SWG_GAME_CLIENT_APPLICATION_SWGCLIENT_CUIAVATARVIEWERBINDINGS_H
#define SWG_GAME_CLIENT_APPLICATION_SWGCLIENT_CUIAVATARVIEWERBINDINGS_H

#include <string>
#include <vector>

class TreeFile;

namespace CuiAvatarViewerBindings
{
    // the TreeFile "creation/default_pc_equipment.iff" (the default loadout, CuiCharacterLoadoutManager) is read from
    void setFiles(const TreeFile *files);

    // SwgCuiLoginHost hooks: preview creature + the avatar page's viewer
    void bindLoginHost();
    // The base viewer and creature hooks. CreationFlowBindings layers the
    // player data, preview, customization, network, presentation and flow services.
    void bindCreationHosts();

    // on its own (tests): equips the species' default loadout on `creature` (an Object * of a CreatureObject); false (with the Warnings of the original)
    // when the file, the species or an item is missing
    bool setupLoadout(void *creature);

    // Inspect the current service records, including any later-installed layers.
    // The legacy palette ordinal hook is optional when its production picker hook exists.
    std::vector<std::string> getUnboundCreationHooks();
}

#endif
