// SwgCuiCommunityMessages.h -- the message tags the community pages listen to besides the CommunityManager and MatchMakingManager ones, and the entry points that emit
// them.
//
// The original declares these as nested types of PlayerObject (PlayerObject::Messages::WhoStatusChanged and SpokenLangaugeChanged -- sic -- the callbacks of the
// match making bits and the language variable of the local player, installed by PlayerObject::setPlayerSpecificCallbacks) and of PlayerCreatureController
// (PlayerCreatureController::Messages::CharacterMatchRetrieved, emitted by the controller message "MatchMakingCharacterResults" 0x1e7).  The game library sits below the
// user interface (the reconstructed PlayerObject reports its changes through PlayerObject::hooks()), so the tags live here; the pages connect to them exactly as they connect
// to the original tags and whatever observes the change (the PlayerObject hooks bound by the HUD, the controller dispatcher, a test) calls the matching emit function.  The payloads are the ones of
// the OwnedTransceiver RTTI names in the image (type descriptors)
//   CharacterMatchRetrieved   const std::vector<MatchMakingCharacterResult> &
//   WhoStatusChanged          const MatchMakingId &
//   SpokenLanguageChanged     const int &
// The biography message is SwgCuiCharacterMessages::BiographyRetrieved, the same PlayerCreatureController tag.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYMESSAGES_H

#include "MatchMakingCharacterResult.h"
#include "MatchMakingId.h"

#include <vector>

struct MatchMakingCharacterResultsData;

namespace SwgCuiCommunityMessages
{
    struct CharacterMatchRetrieved {};    // PlayerCreatureController::Messages::CharacterMatchRetrieved
    struct WhoStatusChanged {};           // PlayerObject::Messages::WhoStatusChanged
    struct SpokenLanguageChanged {};      // PlayerObject::Messages::SpokenLangaugeChanged

    typedef std::vector<MatchMakingCharacterResult> CharacterMatchResults;

    void emitCharacterMatchRetrieved(const CharacterMatchResults &results);
    void emitWhoStatusChanged(const MatchMakingId &id);
    void emitSpokenLanguageChanged(int languageId);

    // the controller message 0x1e7 (element pack) as the page receives it: the four words of the MatchMakingId, the name, the city, the planet, the species
    // the guild abbreviation and the title of every found player
    void convertResults(const MatchMakingCharacterResultsData &data, CharacterMatchResults &out);
}

#endif
