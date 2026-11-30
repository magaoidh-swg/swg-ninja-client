// CuiServiceBindings.cpp -- see CuiServiceBindings.h.
#include "CuiServiceBindings.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ApplicationVersion.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "CuiCSManagerListener.h"
#include "CuiChatSystemHost.h"
#include "CuiKnowledgeBaseManager.h"
#include "CuiManagerManager.h"
#include "CuiManagersHost.h"
#include "CuiPersistentMessageManager.h"
#include "CuiStringVariablesManager.h"
#include "CuiUtils.h"
#include "Game.h"
#include "GameNetwork.h"
#include "Object.h"
#include "PortalProperty.h"
#include "SharedCreatureObjectTemplate.h"
#include "Species.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "UIManager.h"

namespace
{
    const ConfigFile *s_config = nullptr;

    // the production Host of CustomerServiceManager
    class ProductionHost : public CustomerServiceManager::Host
    {
    public:
        // ConfigFile::getKeyInt: the last definition of the key, else the default
        int getConfigKeyInt(const char *section, const char *key, int defaultValue) override
        {
            return s_config ? s_config->getKeyInt(section, key, 0, defaultValue) : defaultValue;
        }

        bool hasPlayer() override { return CuiManagersHost::get().hasPlayer(); }                  // Game::getPlayer != 0
        bool getSinglePlayer() override { return CuiManagersHost::get().isOfflineMode(); }        // Game::getSinglePlayer

        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { CuiManagersHost::get().sendNetworkMessage(message, reliable); }

        void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) override
        {
            CuiManagersHost::get().enqueueCommand(commandHash, target, params);
        }

        std::string getLocaleString() override { return UIManager::gUIManager().GetLocale(); }

        Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) override
        {
            Unicode::String result;
            CuiStringVariablesManager::process(stringId, variables, result);
            return result;
        }

        void sendPrelocalizedChat(const Unicode::String &text) override { CuiChatSystemHost::get().printToChat(text); }

        void sendPersistentMessage(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob) override
        {
            CuiPersistentMessageManager::sendMessage(recipient, subject, body, oob);
        }

        // Game::getClientPlayer (the same dynamic_cast chain as getPlayer) + ClientObject::getLocalizedName
        bool getClientPlayerName(Unicode::String &name) override
        {
            ClientObject *const player = dynamic_cast<ClientObject *>(Game::getPlayer());
            if (!player)
                return false;
            name = player->getLocalizedName();
            return true;
        }

        // what the trouble ticket text says about the player
        bool getPlayerInformation(CustomerServiceManager::PlayerInformation &info) override
        {
            Object *const object = Game::getPlayer();
            if (!object)
                return false;
            info.present = true;

            // the world transform: position and frame K
            const Transform &o2w = object->getTransform_o2w();
            const Vector position = o2w.getPosition_p();
            const Vector frameK = o2w.getLocalFrameK_p();
            info.worldPosition[0] = position.x;
            info.worldPosition[1] = position.y;
            info.worldPosition[2] = position.z;
            info.worldFrameK[0] = frameK.x;
            info.worldFrameK[1] = frameK.y;
            info.worldFrameK[2] = frameK.z;

            // the cell the player stands in (Object::getParentCell; the world cell does not count)
            const CellProperty *const cell = object->getParentCell();
            info.inCell = cell != nullptr && cell != CellProperty::getWorldCellProperty();
            if (info.inCell)
            {
                const Transform &o2p = object->getTransform_o2p();                        // Object +0x50
                const Vector cellPosition = o2p.getPosition_p();
                const Vector cellFrameK = o2p.getLocalFrameK_p();
                info.cellPosition[0] = cellPosition.x;
                info.cellPosition[1] = cellPosition.y;
                info.cellPosition[2] = cellPosition.z;
                info.cellFrameK[0] = cellFrameK.x;
                info.cellFrameK[1] = cellFrameK.y;
                info.cellFrameK[2] = cellFrameK.z;

                info.hasCellName = cell->getCellName() != nullptr;                       // CellProperty +0x38
                if (info.hasCellName)
                    info.cellName = cell->getCellName();

                const Object *const cellObject = cell->getAppearanceObject();
                info.hasCellObject = cellObject != nullptr;
                if (cellObject)
                {
                    info.cellObjectId = cellObject->getNetworkId();
                    const PortalProperty *const portal = cell->getPortalProperty();      // CellProperty +0x20
                    info.hasPortalOwner = portal != nullptr;
                    if (portal)
                    {
                        const Object &owner = portal->getOwner();                         // Property +0x04
                        const char *const ownerTemplateName = owner.getObjectTemplateName();
                        info.hasOwnerTemplateName = ownerTemplateName != nullptr;
                        if (ownerTemplateName)
                            info.ownerTemplateName = ownerTemplateName;
                        info.ownerId = owner.getNetworkId();
                    }
                }
            }

            // the planet: the terrain appearance template's name
            const TerrainObject *const terrain = TerrainObject::getConstInstance();
            info.hasTerrain = terrain != nullptr;
            if (terrain)
            {
                const Appearance *const appearance = terrain->getAppearance();
                const AppearanceTemplate *const appearanceTemplate = appearance ? appearance->getAppearanceTemplate() : nullptr;
                const char *const name = appearanceTemplate ? appearanceTemplate->getName() : nullptr;
                info.terrainAppearanceName = name ? name : "";
            }

            info.clusterName = GameNetwork::isInstalled() ? GameNetwork::getCentralServerName() : std::string();   // the original's network always exists

            // the character
            const ClientObject *const clientObject = dynamic_cast<const ClientObject *>(object);
            if (clientObject)
                info.localizedName = clientObject->getLocalizedName();
            const SharedCreatureObjectTemplate *const creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(object->getObjectTemplate());
            if (creatureTemplate)
            {
                info.species = creatureTemplate->getSpecies();
                info.gender = creatureTemplate->getGender();
            }
            else
                info.gender = 3;                                                          // the "Unknown gender" text
            info.speciesName = Species::getLocalizedName(info.species);

            info.gameVersion = ApplicationVersion::getInternalVersion();
            CuiUtils::FormatDate(info.dateTime, CuiUtils::GetSystemSeconds());
            return true;
        }
    };

    ProductionHost &productionHost()
    {
        static ProductionHost host;
        return host;
    }

    bool fatalOnBadKnowledgeBaseEntry() { return ConfigClientUserInterface::getFatalOnBadKnowledgeBaseEntry(); }
}

void CuiServiceBindings::setConfigFile(const ConfigFile *config) { s_config = config; }

CustomerServiceManager::Host &CuiServiceBindings::getProductionHost() { return productionHost(); }

void CuiServiceBindings::bindManagerManagerSteps()
{
    CuiKnowledgeBaseManager::setFatalOnBadEntryProvider(&fatalOnBadKnowledgeBaseEntry);
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa19480, [](const CuiManagerManager::StepArgs &) { CuiCSManagerListener::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa1a120, [](const CuiManagerManager::StepArgs &) { CuiCSManagerListener::remove(); });
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa110c0, [](const CuiManagerManager::StepArgs &) { CuiKnowledgeBaseManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa11320, [](const CuiManagerManager::StepArgs &) { CuiKnowledgeBaseManager::remove(); });
}

void CuiServiceBindings::bindCustomerServiceHost()
{
    if (!CustomerServiceManager::getHost())
        CustomerServiceManager::setHost(&productionHost());
}

void CuiServiceBindings::installCustomerServiceManager()
{
    bindCustomerServiceHost();
    if (!CustomerServiceManager::isInstalled())
        CustomerServiceManager::install();
}

void CuiServiceBindings::alterCustomerServiceManager(float deltaTime)
{
    if (CustomerServiceManager::isInstalled())
        CustomerServiceManager::alter(deltaTime);
}
