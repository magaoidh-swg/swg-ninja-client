// MiscScreenHosts.cpp -- the smaller production hosts: the auction / vendor screens (SwgCuiAuctionHost), the community window (SwgCuiCommunityHost) and the prose variable
// expansion (CuiStringVariablesManager::Host).
//   * SwgCuiAuctionHost: the player, the scene, the radial menu ranges, the game object type names, the money, the inventory / datapad, the commands and the waypoint request.
//     populateMergedAttributes (ObjectAttributeManager) and the UITreeView type tree are not implemented and keep the default.
//   * SwgCuiCommunityHost: the library default forwards to the PlayerObject members (toggles, title, language, biography, badges); the production host adds nothing.
//   * CuiStringVariablesManager::Host: completes the host CuiCombatBindings installed (the species string, the game object type name and the
//     player's localized title, PlayerObject +0x414, were left empty there).
#include "SwgCuiAuctionHost.h"
#include "SwgCuiCommunityHost.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiStringVariablesManager.h"
#include "Game.h"
#include "GameObjectTypeNames.h"
#include "PlayerObject.h"
#include "RadialMenuRanges.h"
#include "ScreenHostsInternal.h"
#include "Species.h"

namespace
{
    const ClientObject *playerClient() { const Object *const p = Game::getPlayer(); return p ? p->asClientObject() : nullptr; }

    class ProductionAuctionHost : public SwgCuiAuctionHost
    {
    public:
        bool getRangeForMenuType(int menuType, float &range) override { return RadialMenuRanges::getRangeForMenuType(menuType, range); }
        bool getPlayerNetworkId(NetworkId &id) override
        {
            const Object *const player = Game::getPlayer();
            if (!player)
                return false;
            id = player->getNetworkId();
            return true;
        }
        bool getPlayerPosition(float &x, float &y, float &z) override
        {
            const Object *const player = Game::getPlayer();
            if (!player)
                return false;
            const Vector position = player->getPosition_w();
            x = position.x;
            y = position.y;
            z = position.z;
            return true;
        }
        std::string getNonInstanceSceneId() override { return Game::getNonInstanceSceneId(); }
        Unicode::String getGameObjectTypeLocalizedName(int gameObjectType) override { return GameObjectTypeNames::getLocalizedName(gameObjectType); }
        int getElapsedSeconds() override { return static_cast<int>(Game::getElapsedTime()); }                                              // converted with __ftol
        bool getPlayerMoney(int &cash, int &bank) override
        {
            cash = 0;
            bank = 0;
            const ClientObject *const player = playerClient();
            if (!player)
                return false;
            cash = player->getCashBalance();                                                                                                // +0x250
            bank = player->getBankBalance();                                                                                                // +0x26c
            return true;
        }
        ClientObject *getPlayerInventory() override { const CreatureObject *const c = Game::getPlayerCreature(); return c ? c->getInventory() : nullptr; }
        ClientObject *getPlayerDatapad() override { const CreatureObject *const c = Game::getPlayerCreature(); return c ? c->getDatapad() : nullptr; }
        bool hasPlayerCreature() override { return Game::getPlayerCreature() != nullptr; }
        bool playerHasCommand(const std::string &commandName) override                                                                     // CreatureObject::hasCommand
        {
            const CreatureObject *const player = Game::getPlayerCreature();
            return player && player->hasCommand(commandName);
        }
        std::vector<int> getGameObjectTypeKeys() override { return GameObjectTypeNames::getKeys(); }
        std::string getGameObjectTypeName(int gameObjectType) override { return GameObjectTypeNames::getName(gameObjectType); }
        void requestWaypoint(const Unicode::String &name, const std::string &planet, float x, float y, float z) override
        {
            ScreenHostsInternal::requestWaypoint(name, planet, Vector(x, y, z));
        }
    };

    class ProductionCommunityHost : public SwgCuiCommunityHost
    {
    };

    const Object *asObject(const void *handle) { return static_cast<const Object *>(handle); }

    class ProductionVariablesHost : public CuiStringVariablesManager::Host
    {
    public:
        virtual const void *asCreature(const void *clientObject)
        {
            const Object *const object = asObject(clientObject);
            const ClientObject *const client = object ? object->asClientObject() : nullptr;
            return client ? client->asCreatureObject() : nullptr;
        }
        virtual Unicode::String getLocalizedName(const void *clientObject)
        {
            const Object *const object = asObject(clientObject);
            const ClientObject *const client = object ? object->asClientObject() : nullptr;
            return client ? client->getLocalizedName() : Unicode::String();
        }
        virtual int getCreatureGender(const void *creature) { return static_cast<const CreatureObject *>(creature)->getGender(); }
        virtual Unicode::String getSpeciesString(const void *creature)
        {
            return Species::getLocalizedName(static_cast<const CreatureObject *>(creature)->getSpecies());
        }
        virtual Unicode::String getGameObjectTypeName(const void *clientObject)
        {
            const Object *const object = asObject(clientObject);
            const ClientObject *const client = object ? object->asClientObject() : nullptr;
            return client ? GameObjectTypeNames::getLocalizedName(client->getGameObjectType()) : Unicode::String();
        }
        // case 9 of CuiStringVariablesManager::process: a creature with a PlayerObject appends the object's localized title (+0x414..+0x418), even an empty one
        virtual bool getPlayerTitle(const void *creature, Unicode::String &title)
        {
            const CreatureObject *const c = static_cast<const CreatureObject *>(creature);
            const PlayerObject *const player = c ? c->getPlayerObject() : nullptr;
            if (!player)
                return false;
            title = player->getLocalizedTitle();
            return true;
        }
    };

    ProductionAuctionHost s_auctionHost;
    ProductionCommunityHost s_communityHost;
    ProductionVariablesHost s_variablesHost;
}

void ScreenHostsInternal::installAuctionHost() { SwgCuiAuctionHost::setHost(&s_auctionHost); }
void ScreenHostsInternal::removeAuctionHost() { SwgCuiAuctionHost::setHost(nullptr); }
bool ScreenHostsInternal::isAuctionHostInstalled() { return &SwgCuiAuctionHost::get() == &s_auctionHost; }

void ScreenHostsInternal::installCommunityHost() { SwgCuiCommunityHost::setHost(&s_communityHost); }
void ScreenHostsInternal::removeCommunityHost() { SwgCuiCommunityHost::setHost(nullptr); }
bool ScreenHostsInternal::isCommunityHostInstalled() { return &SwgCuiCommunityHost::get() == &s_communityHost; }

void ScreenHostsInternal::installStringVariablesHost() { CuiStringVariablesManager::setHost(&s_variablesHost); }
void ScreenHostsInternal::removeStringVariablesHost() { if (CuiStringVariablesManager::getHost() == &s_variablesHost) CuiStringVariablesManager::setHost(nullptr); }
bool ScreenHostsInternal::isStringVariablesHostInstalled() { return CuiStringVariablesManager::getHost() == &s_variablesHost; }
