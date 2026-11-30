// SwgCuiCharacterMessages.h -- the PlayerObject / PlayerCreatureController message tags the screens of this library listen to, and the entry points that emit them.
//
// The original declares these as nested types of PlayerObject (PlayerObject::Messages::ExperienceChanged, JediStateChanged: the experience map and the jedi state
// variable callbacks installed for the local player by PlayerObject::setPlayerSpecificCallbacks) and of PlayerCreatureController
// (PlayerCreatureController::Messages::BiographyRetrieved).  The reconstructed PlayerObject / PlayerCreatureController have no change callbacks yet (PlayerObject.h:
// "UNIMPLEMENTED: the change callbacks of the variables"), so the tags live here; the screens connect to them exactly as they connect to the original tags, and whatever
// observes the change (the PlayerObject glue of the executable, a test) calls the matching emit function.  The payloads are the ones of the OwnedTransceiver RTTI names
// in the image: ExperienceChanged / JediStateChanged -> `const PlayerObject &`, BiographyRetrieved -> `const std::pair<NetworkId, const PlayerObject *> &`.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERMESSAGES_H

#include "NetworkId.h"

#include <utility>

class PlayerObject;

namespace SwgCuiCharacterMessages
{
    struct ExperienceChanged {};      // PlayerObject::Messages::ExperienceChanged
    struct JediStateChanged {};       // PlayerObject::Messages::JediStateChanged
    struct CommandsChanged {};        // PlayerObject::Messages::CommandsChanged (the command list variable callback)
    struct ShowStatMigration {};      // SwgCuiCharacterSheet::Messages::ShowStatMigration (RTTI .?AV?$Transceiver@ABVNetworkId@@UShowStatMigration@Messages@SwgCuiCharacterSheet@@@MessageDispatch@@)
    struct BiographyRetrieved {};     // PlayerCreatureController::Messages::BiographyRetrieved

    typedef std::pair<NetworkId, const PlayerObject *> BiographyPayload;

    void emitExperienceChanged(const PlayerObject &player);
    void emitJediStateChanged(const PlayerObject &player);
    void emitCommandsChanged(const PlayerObject &player);
    void emitShowStatMigration(const NetworkId &player);
    // the receiver of ShowStatMigration: SwgCuiHudWindowManager in the original (one receiver; a later connect replaces it)
    void connectShowStatMigration(void (*handler)(const NetworkId &player));
    void emitBiographyRetrieved(const BiographyPayload &payload);
}

#endif
