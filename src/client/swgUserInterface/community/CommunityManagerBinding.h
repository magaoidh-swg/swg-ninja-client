// CommunityManagerBinding.h -- the Hosts of the community managers (package): CommunityManager (the friend and ignore lists), MatchMakingManager and ClientTextManager
// bound to the reconstructed game: Game, ClientCommandQueue, GameNetwork, ClientWorld, the player objects and the string variable manager.
//
// The managers (src/client/game/community) reach the rest of the client through a Host each and abort when none is installed; nothing installed one in the
// live client.  The three default Hosts below are the original code of the neighbours, called where the original calls them (the address is named at every method).
// The friend and ignore lists themselves arrive as the PlayerObject variables +0x480 / +0x4b8 (AutoDeltaVector<string>): their change callbacks are the
// two functions at the end, which the PlayerObject glue (PlayerObject::setPlayerSpecificCallbacks, PlayerObject::hooks friendsChanged / ignoredChanged
// bound by GroundHudBindings::bindPlayerObjectCallbacks) calls for the local player.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_COMMUNITYMANAGERBINDING_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_COMMUNITYMANAGERBINDING_H

class PlayerObject;

namespace CommunityManagerBinding
{
    // Installs the default Hosts of CommunityManager, MatchMakingManager and ClientTextManager unless a Host is installed already.  Returns the number it installed.
    int installHosts();

    // the friend vector of the local player's PlayerObject changed -> the set of the names (narrowToWide) goes to CommunityManager::setFriendList.
    // Does nothing for any other PlayerObject than the local player's (Game::getPlayerObject).
    void onFriendsChanged(const PlayerObject &player);
    // the same for the ignore vector -> CommunityManager::setIgnoreList
    void onIgnoredChanged(const PlayerObject &player);
}

#endif
