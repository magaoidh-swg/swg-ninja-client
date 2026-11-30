// CommunityManagerBinding.cpp -- see CommunityManagerBinding.h.
#include "CommunityManagerBinding.h"

#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientTextManager.h"
#include "ClientWorld.h"
#include "CommunityManager.h"
#include "CreatureObject.h"
#include "CuiStringVariablesManager.h"
#include "CuiUtils.h"
#include "Game.h"
#include "GameNetwork.h"
#include "MatchMakingManager.h"
#include "NetworkIdManager.h"
#include "PlayerObject.h"
#include "UnicodeUtils.h"
#include "World.h"

#include <set>

namespace
{
    // the match making id of a PlayerObject bit set (MatchMakingId::setBits on the four words that collects)
    MatchMakingId idOf(const PlayerBitSet128 &bits)
    {
        MatchMakingId id;
        MatchMakingId::IntVector ints;
        for (int i = 0; i < 4; ++i)
            ints.push_back(static_cast<int>(bits.dwords[i]));
        id.setBits(ints);
        return id;
    }

    // ---- CommunityManager::Host ---------------------------------------------------------------------------------------------------------------------------
    class CommunityHost : public CommunityManager::Host
    {
    public:
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id)
        {
            return Game::getPlayerPath(loginId, clusterName, playerName, id);
        }
        virtual bool playerIsLastPlayer() { return Game::isSameCharacterAsLast(); }
        virtual void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params)
        {
            ClientCommandQueue::enqueueCommand(commandHash, target, params, false, 0);
        }
        virtual bool getPlayerId(NetworkId &id)
        {
            const Object *const player = Game::getPlayer();
            if (!player)
                return false;
            id = player->getNetworkId();
            return true;
        }
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable)
        {
            GameNetwork::send(message, reliable);
        }
    };

    // ---- ClientTextManager::Host --------------------------------------------------------------------------------------------------------------------------
    class TextHost : public ClientTextManager::Host
    {
    public:
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id)
        {
            return Game::getPlayerPath(loginId, clusterName, playerName, id);
        }
    };

    // ---- MatchMakingManager::Host -------------------------------------------------------------------------------------------------------------------------
    class MatchMakingHost : public MatchMakingManager::Host
    {
    public:
        virtual void *getPlayer() { return Game::getPlayer(); }
        virtual bool getConstPlayerMatchMakingId(MatchMakingId &id)
        {
            const PlayerObject *const player = Game::getPlayerObject();
            if (!player)
                return false;
            id = idOf(player->getMatchmakingBits());                                                  // PlayerObject +0x458 (the bits test)
            return true;
        }
        virtual int getNumberOfTangibleObjects() { return ClientWorld::getNumberOfObjects(WOL_Tangible); }
        virtual void *getTangibleObject(int index) { return ClientWorld::getObject(WOL_Tangible, index); }
        virtual bool getCreatureInfo(void *object, MatchMakingManager::CreatureInfo &info)
        {
            CreatureObject *const creature = dynamic_cast<CreatureObject *>(static_cast<Object *>(object));
            if (!creature)
                return false;
            const PlayerObject *const player = creature->getPlayerObject();
            if (!player)
                return false;
            info.id = creature->getNetworkId();
            info.localizedName = creature->getLocalizedName();
            info.personalId = idOf(player->getMatchMakingPersonalId());                               // the +0x420 bit set (was the +0x44c character profile bits)
            return true;
        }
        virtual bool objectExists(const NetworkId &id) { return NetworkIdManager::getObjectById(id) != nullptr; }
        virtual bool getClientObjectName(const NetworkId &id, Unicode::String &name)
        {
            const ClientObject *const object = dynamic_cast<const ClientObject *>(NetworkIdManager::getObjectById(id));
            if (!object)
                return false;
            name = object->getLocalizedName();
            return true;
        }
        virtual Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables)
        {
            Unicode::String result;
            CuiStringVariablesManager::process(stringId, variables, result);
            return result;
        }
        virtual uint32_t getSystemSeconds() { return static_cast<uint32_t>(CuiUtils::GetSystemSeconds()); }
    };

    CommunityHost s_communityHost;
    TextHost s_textHost;
    MatchMakingHost s_matchMakingHost;

    void collectNames(const std::vector<std::string> &names, std::set<Unicode::String> &out)
    {
        for (size_t i = 0; i < names.size(); ++i)
            out.insert(Unicode::narrowToWide(names[i]));
    }
}

int CommunityManagerBinding::installHosts()
{
    int installed = 0;
    if (!CommunityManager::getHost())
    {
        CommunityManager::setHost(&s_communityHost);
        ++installed;
    }
    if (!ClientTextManager::getHost())
    {
        ClientTextManager::setHost(&s_textHost);
        ++installed;
    }
    if (!MatchMakingManager::getHost())
    {
        MatchMakingManager::setHost(&s_matchMakingHost);
        ++installed;
    }
    return installed;
}

void CommunityManagerBinding::onFriendsChanged(const PlayerObject &player)
{
    if (&player != Game::getPlayerObject())
        return;
    std::set<Unicode::String> friends;
    collectNames(player.getFriends(), friends);
    CommunityManager::setFriendList(friends);
}

void CommunityManagerBinding::onIgnoredChanged(const PlayerObject &player)
{
    if (&player != Game::getPlayerObject())
        return;
    std::set<Unicode::String> ignored;
    collectNames(player.getIgnored(), ignored);
    CommunityManager::setIgnoreList(ignored);
}
