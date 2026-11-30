// SwgCuiCommunityHost.h -- what the community window (SwgCuiCommunity and its six pages) needs from the rest of the client.
//
// The pages talk to the local player's PlayerObject ("ghost") through member functions the original calls directly (the match making
// flag toggles, the title, the spoken language, the biography and the badges).  The calls go through this interface because the UI library sits below the game
// library.  Every method names the original function.  Those functions are members of PlayerObject (requestBiography, requestBadges,
// toggleXxx, setTitle, setSpokenLanguage, speaksLanguage, setBiography, getMatchMakingPersonalId ...), and the default host forwards to them for
// Game::getPlayerObject(); the commands they send reach ClientCommandQueue through ClientObjectExternals::hooks().enqueueCommand.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYHOST_H

#include "MatchMakingId.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <vector>

class SkillObject;

class SwgCuiCommunityHost
{
public:
    virtual ~SwgCuiCommunityHost() {}

    // The six match making flags of the character page (the check boxes).  toggle* is PlayerObject::toggleXxx: the "lfg", "anon",
    // "newbiehelper", "rolePlay", "toggleAwayFromKeyBoard" and "toggleDisplayingFactionRank" commands, enqueued with an empty parameter string and no target; the
    // two toggles of the last kind do nothing when the install argument of Game is set.
    enum Flag
    {
        F_lookingForGroup,        // "lfg"
        F_searchable,             // "anon"
        F_helper,                 // "newbiehelper"
        F_rolePlay,               // "rolePlay"
        F_awayFromKeyBoard,       // "toggleAwayFromKeyBoard"
        F_displayingFactionRank   // "toggleDisplayingFactionRank"
    };

    // ---- the command queue and the local player ----------------------------------------------------------------------------------------------------------
    // ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate(name), NetworkId::cms_invalid, params, false, 0)
    virtual void enqueueCommand(const std::string &commandName, const Unicode::String &params);
    virtual bool getPlayerCreatureId(NetworkId &id);                                 // Game::getPlayerCreature -> Object::getNetworkId; false without a creature
    virtual void getPlayerSkills(std::vector<const SkillObject *> &skills);          // the skills of the player creature (CreatureObject +0x604 .. +0x5f8)
    virtual bool hasPlayerObject();                                                  // Game::getPlayerObject != 0
    virtual bool getPlayerName(Unicode::String &name);                               // ClientObject::getLocalizedName of Game::getPlayer; false without a ClientObject
    virtual bool getPlayerSpeciesName(Unicode::String &name);                        // Species::getLocalizedName of the player creature's species; false without a creature
    virtual std::string getPlayerTitle();                                            // PlayerObject::getTitle
    virtual void setPlayerTitle(const std::string &title);                           // nothing when the title is unchanged, else the "setCurrentSkillTitle" command
    virtual int getPlayerSpokenLanguage();
    virtual bool playerSpeaksLanguage(int languageId);                               // the skill mod "<language> speak" of the player creature is above zero
    virtual void setPlayerSpokenLanguage(int languageId);                            // a valid, changed language -> the "setSpokenLanguage" command with the id
    virtual void toggleFlag(Flag flag);                                              // only for the local player's PlayerObject
    virtual bool getPlayerPersonalMatchMakingId(MatchMakingId &id);                  // PlayerObject::getMatchMakingPersonalId; false without a PlayerObject

    // biography and badges (PlayerObject; the state is SwgCuiCharacterHost's)
    virtual void requestBiography();
    virtual bool haveBiography(Unicode::String &biography);                          // the biography has been retrieved
    virtual void setPlayerBiography(const Unicode::String &biography, bool send);    // with `send` and a changed text it sends the "setBiography" command
    virtual void requestBadges();

    // ---- a game wide neighbour that is not reconstructed --------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text (CuiMediatorHost::reportUnimplemented)
    static void setHost(SwgCuiCommunityHost *host);   // nullptr restores the default
    static SwgCuiCommunityHost &get();                // the installed host, else the default
};

#endif
