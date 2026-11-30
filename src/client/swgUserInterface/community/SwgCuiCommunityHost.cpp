// SwgCuiCommunityHost.cpp -- see SwgCuiCommunityHost.h.  The default host calls the reconstructed neighbours where they exist and reports every other use as
// UNIMPLEMENTED once.
#include "SwgCuiCommunityHost.h"

#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiMediatorHost.h"
#include "Game.h"
#include "PlayerObject.h"
#include "Species.h"

namespace
{
    SwgCuiCommunityHost *s_host = nullptr;

    SwgCuiCommunityHost &defaultHost()
    {
        static SwgCuiCommunityHost host;
        return host;
    }
}

void SwgCuiCommunityHost::unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }

void SwgCuiCommunityHost::setHost(SwgCuiCommunityHost *host) { s_host = host; }

SwgCuiCommunityHost &SwgCuiCommunityHost::get() { return s_host ? *s_host : defaultHost(); }

void SwgCuiCommunityHost::enqueueCommand(const std::string &commandName, const Unicode::String &params)
{
    ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate(commandName.c_str()), NetworkId::cms_invalid, params, false, 0);
}

bool SwgCuiCommunityHost::getPlayerCreatureId(NetworkId &id)
{
    const CreatureObject *const creature = Game::getPlayerCreature();
    if (!creature)
        return false;
    id = creature->getNetworkId();
    return true;
}

void SwgCuiCommunityHost::getPlayerSkills(std::vector<const SkillObject *> &skills)
{
    skills.clear();
    const CreatureObject *const creature = Game::getPlayerCreature();
    if (!creature)
        return;
    const Archive::AutoDeltaSet<const SkillObject *, CreatureObject> &set = creature->getSkills();
    for (Archive::AutoDeltaSet<const SkillObject *, CreatureObject>::const_iterator i = set.begin(); i != set.end(); ++i)
        skills.push_back(*i);
}

bool SwgCuiCommunityHost::hasPlayerObject() { return Game::getPlayerObject() != nullptr; }

bool SwgCuiCommunityHost::getPlayerName(Unicode::String &name)
{
    const ClientObject *const object = dynamic_cast<const ClientObject *>(Game::getPlayer());
    if (!object)
        return false;
    name = object->getLocalizedName();
    return true;
}

bool SwgCuiCommunityHost::getPlayerSpeciesName(Unicode::String &name)
{
    const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(Game::getPlayer());
    if (!creature)
        return false;
    name = Species::getLocalizedName(creature->getSpecies());
    return true;
}

std::string SwgCuiCommunityHost::getPlayerTitle()
{
    const PlayerObject *const player = Game::getPlayerObject();
    return player ? player->getTitle() : std::string();
}

// the PlayerObject members of the same addresses do the work (they act only on the local player's own object, which is Game::getPlayerObject here)
void SwgCuiCommunityHost::setPlayerTitle(const std::string &title)
{
    if (PlayerObject *const player = Game::getPlayerObject())
        player->setTitle(title);
}

int SwgCuiCommunityHost::getPlayerSpokenLanguage()
{
    const PlayerObject *const player = Game::getPlayerObject();
    return player ? player->getSpokenLanguage() : 0;
}

bool SwgCuiCommunityHost::playerSpeaksLanguage(int languageId)
{
    const PlayerObject *const player = Game::getPlayerObject();
    return player && player->speaksLanguage(languageId);
}

void SwgCuiCommunityHost::setPlayerSpokenLanguage(int languageId)
{
    if (PlayerObject *const player = Game::getPlayerObject())
        player->setSpokenLanguage(languageId);
}

void SwgCuiCommunityHost::toggleFlag(Flag flag)
{
    const PlayerObject *const player = Game::getPlayerObject();
    if (!player)
        return;
    switch (flag)
    {
    case F_lookingForGroup:
        player->toggleLookingForGroup();                                                                  // "lfg"
        break;
    case F_searchable:
        player->toggleAnonymous();                                                                        // "anon"
        break;
    case F_helper:
        player->toggleHelper();
        break;
    case F_rolePlay:
        player->toggleRolePlay();
        break;
    case F_awayFromKeyBoard:
        player->toggleAwayFromKeyBoard();                                                                 // install argument 0 only
        break;
    case F_displayingFactionRank:
        player->toggleDisplayingFactionRank();                                                            // install argument 0 only
        break;
    }
}

bool SwgCuiCommunityHost::getPlayerPersonalMatchMakingId(MatchMakingId &id)                             // PlayerObject +0x42c: the value of the +0x420 variable
{
    const PlayerObject *const player = Game::getPlayerObject();
    if (!player)
        return false;
    const PlayerBitSet128 &bits = player->getMatchMakingPersonalId();
    MatchMakingId result;
    MatchMakingId::IntVector ints;
    for (int i = 0; i < 4; ++i)
        ints.push_back(static_cast<int>(bits.dwords[i]));
    result.setBits(ints);
    id = result;
    return true;
}

void SwgCuiCommunityHost::requestBiography()
{
    if (const PlayerObject *const player = Game::getPlayerObject())
        player->requestBiography();
}

bool SwgCuiCommunityHost::haveBiography(Unicode::String &biography)
{
    const PlayerObject *const player = Game::getPlayerObject();
    if (!player || !player->isBiographyRetrieved())
        return false;
    biography = player->getBiography();
    return true;
}

void SwgCuiCommunityHost::setPlayerBiography(const Unicode::String &biography, bool send)
{
    if (PlayerObject *const player = Game::getPlayerObject())
        player->setBiography(biography, send);
}

void SwgCuiCommunityHost::requestBadges()
{
    if (const PlayerObject *const player = Game::getPlayerObject())
        player->requestBadges();
}
