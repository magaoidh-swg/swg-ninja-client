// InventoryScreenHost.cpp -- the production InventoryHost: the inventory screens (SwgCuiInventory and its container / icon / detail views, SwgCuiAttachmentList) over Game, the
// preferences and settings stores, the radial menu range table, the game object type names and the sibling screens (equipment, info, money).
#include "InventoryHost.h"

#include "ClientObject.h"
#include "ConfigClientGame.h"
#include "CreatureObject.h"
#include "CuiDragInfo.h"
#include "CuiDragManager.h"
#include "CuiMoney.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "ContainerInterface.h"
#include "Game.h"
#include "GameObjectTypeNames.h"
#include "RadialMenuRanges.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiInventoryEquipment.h"
#include "SwgCuiInventoryInfo.h"
#include "UIPage.h"

namespace
{
    class ProductionInventoryHost : public InventoryHost
    {
    public:
        Object *getPlayer() override { return Game::getPlayer(); }
        Object *getPlayerCreature() override { return static_cast<Object *>(Game::getPlayerCreature()); }
        bool isSinglePlayer() override { return Game::getSinglePlayer(); }

        // the administrator switch ([ClientGame] 0fd345d9, default 0); read once by ConfigClientGame::install like the original
        bool isContainerRangeCheckDisabled() override { return ConfigClientGame::getAdminEnabled(); }

        const Object *getFirstParentInWorld(const Object &object) override { return ContainerInterface::getFirstParentInWorld(object); }
        bool getRangeForMenuType(int menuType, float &range) override { return RadialMenuRanges::getRangeForMenuType(menuType, range); }

        Unicode::String getObjectTypeLocalizedName(const ClientObject &object) override                 // getLocalizedName(getGameObjectType)
        {
            return GameObjectTypeNames::getLocalizedName(object.getGameObjectType());
        }
        Unicode::String getTypeLocalizedName(int gameObjectType) override { return GameObjectTypeNames::getLocalizedName(gameObjectType); }

        float getObjectIconSize() override { return CuiPreferences::getObjectIconSize(); }
        void setObjectIconSize(float size) override { CuiPreferences::setObjectIconSize(size); }
        bool getShowIconNames() override { return CuiPreferences::getShowIconNames(); }
        bool getRotateInventoryObjects() override { return CuiPreferences::getRotateInventoryObjects(); }
        bool getAutoSortInventoryContents() override { return CuiPreferences::getAutoSortInventoryContents(); }
        Callback *getObjectIconCallback() override { return &CuiPreferences::getObjectIconCallback(); }

        void saveBoolSetting(const std::string &owner, const char *name, bool value) override { CuiSettings::saveBoolean(owner, name, value); }
        bool loadBoolSetting(const std::string &owner, const char *name, bool &value) override { return CuiSettings::loadBoolean(owner, name, value); }
        void saveIntSetting(const std::string &owner, const std::string &name, int value) override { CuiSettings::saveInteger(owner, name, value); }
        bool loadIntSetting(const std::string &owner, const std::string &name, int &value) override { return CuiSettings::loadInteger(owner, name, value); }

        CuiMediator *createEquipmentMediator(UIPage &page) override { return new SwgCuiInventoryEquipment(page); }
        void equipmentSetupCharacterViewer(CuiMediator &equipment, ClientObject *player) override
        {
            if (SwgCuiInventoryEquipment *const e = dynamic_cast<SwgCuiInventoryEquipment *>(&equipment))
                e->setObject(player);
        }
        CuiMediator *createInfoMediator(UIPage &page) override { return new SwgCuiInventoryInfo(page, false); }
        void infoSetObject(CuiMediator &info, ClientObject *object, bool requestUpdate) override
        {
            if (SwgCuiInventoryInfo *const i = dynamic_cast<SwgCuiInventoryInfo *>(&info))
                i->setObject(object, requestUpdate);
        }
        CuiMediator *createMoneyMediator(UIPage &page) override { return new CuiMoney(page); }
        void moneySetObjectId(CuiMediator &money, const NetworkId &id) override
        {
            if (CuiMoney *const m = dynamic_cast<CuiMoney *>(&money))
                m->setCreature(id);
        }
        // the drag and drop of the inventory windows
        bool dragManagerHandleDrop(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName) override { return CuiDragManager::handleDrop(info, destination, slotName); }
        bool dragManagerIsDropOk(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName) override { return CuiDragManager::isDropOk(info, destination, slotName); }
        // not overridden (their original is not reconstructed): createSinglePlayerInventory (SwgCuiInventory::setupPlayerInventory, single player only) keeps the logging default.
    };

    ProductionInventoryHost s_inventoryHost;
}

void ScreenHostsInternal::installInventoryHost() { InventoryHost::setHost(&s_inventoryHost); }
void ScreenHostsInternal::removeInventoryHost() { InventoryHost::setHost(nullptr); }
bool ScreenHostsInternal::isInventoryHostInstalled() { return &InventoryHost::get() == &s_inventoryHost; }
