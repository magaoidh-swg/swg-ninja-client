// SwgCuiInventory.cpp -- see SwgCuiInventory.h.
#include "SwgCuiInventory.h"

#include "Callback.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CreatureObject.h"
#include "CuiInventoryManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMenuInfoTypes.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "GameMessages.h"
#include "GameNetwork.h"
#include "InventoryHost.h"
#include "InventoryStringIds.h"
#include "SharedObjectTemplate.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiProviderHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIPage.h"
#include "Vector.h"

#include <cmath>
#include <list>

const char *const SwgCuiInventory::MediatorName = "Inventory";
const char *const SwgCuiInventory::PagePath = "/Inv";
const char *const SwgCuiInventory::BaseName = "SwgCuiInventory";
const char *const SwgCuiInventory::DuplicatePagePath = "/pda.inventory";
const char *const SwgCuiInventory::SettingCloseInventory = "closeInventory";
const char *const SwgCuiInventory::SettingShowExamineWindow = "ShowExamineWindow";
const char *const SwgCuiInventory::SettingShowPaperDoll = "ShowPaperDoll";
const char *const SwgCuiInventory::SettingSortColumn = "inventoryContainerSortColumn";
const char *const SwgCuiInventory::SettingSortSelection = "inventoryContainerSortSelection";

namespace
{
    typedef std::list<SwgCuiInventory *> InventoryList;
    InventoryList &inventoryList()   // a sentinel node list
    {
        static InventoryList *const list = new InventoryList;
        return *list;
    }

    bool s_rangeChecked = false;
    float s_containerRange = 0.0f;

    const int kBankTerminalGameObjectType = 0x4001;          // GOT_terminal_bank
    const int kItemOpenMenuType = 16;                        // Cui::MenuInfoTypes::ITEM_OPEN

    // the sort column and direction of the container view, as two CuiSettings integers
    void saveSortSettings(SwgCuiInventoryContainer *container, const std::string &mediatorName, const char *columnName, const char *directionName)
    {
        if (!container)
            return;
        int column = 0;
        UITableModel::SortDirection direction = UITableModel::SD_up;   // the original saves an uninitialised slot when the model has no sort state
        container->getCurrentSortOnColumnState(column, direction);
        InventoryHost::get().saveIntSetting(mediatorName, columnName, column);
        InventoryHost::get().saveIntSetting(mediatorName, directionName, static_cast<int>(direction));
    }

    // only with the "auto sort inventory contents" preference
    void loadSortSettings(SwgCuiInventoryContainer *container, const std::string &mediatorName, const char *columnName, const char *directionName)
    {
        if (!container || !InventoryHost::get().getAutoSortInventoryContents())
            return;
        int column = container->getDefaultSortColumn();
        int direction = 0;
        InventoryHost::get().loadIntSetting(mediatorName, columnName, column);
        InventoryHost::get().loadIntSetting(mediatorName, directionName, direction);
        container->setCurrentSortOnColumnState(column, static_cast<UITableModel::SortDirection>(direction));
    }

    // the debug name / settings owner of an opened container: "SwgCuiInventory_<container id>_<slot>"
    std::string makeContainerMediatorName(const ClientObject &container, const std::string &slotName)
    {
        return std::string(SwgCuiInventory::BaseName) + "_" + container.getNetworkId().getValueString() + "_" + slotName;
    }
}

void SwgCuiInventory::checkRange()
{
    if (s_rangeChecked)
        return;
    s_rangeChecked = true;
    if (InventoryHost::get().getRangeForMenuType(kItemOpenMenuType, s_containerRange))
        s_containerRange = s_containerRange * 1.2f;                                       // fmul dword
    else
        InventoryHost::warning("SwgCuiInventory RadialMenuManager::getRangeForMenuType failed");
}

float SwgCuiInventory::getContainerRange() { return s_containerRange; }
void SwgCuiInventory::resetRangeForTest() { s_rangeChecked = false; s_containerRange = 0.0f; }
const std::list<SwgCuiInventory *> &SwgCuiInventory::getInventoryList() { return inventoryList(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiInventory::SwgCuiInventory(UIPage &page, ClientObject *container, const std::string &slotName, bool usePaperDoll, bool dontClose)
: CuiMediator(BaseName, page),
  UIEventCallback(),
  m_eqMediator(nullptr),
  m_containerMediator(nullptr),
  m_togglePaperdollButton(nullptr),
  m_toggleExamineButton(nullptr),
  m_dontClose(dontClose),
  m_containerProvider(new SwgCuiContainerProviderDefault),
  m_paperdollVisible(false),
  m_examineVisible(false),
  m_timeSinceLastRangeCheck(0.0f),
  m_sendClose(false),
  m_alreadyNotifiedUnsetContainer(false),
  m_info(nullptr),
  m_callback(new MessageDispatch::Callback)
{
    if (container)
        setMediatorDebugName(makeContainerMediatorName(*container, slotName));

    if (!usePaperDoll)
        removeState(MS_popupHelpOk);

    checkRange();

    const bool isPlayer = !container || CuiInventoryManager::isNestedInventory(*container);

    UIPage *containerPage = nullptr;
    getCodeDataObject(TUIPage, containerPage, "ContainerPage", false);
    m_containerMediator = new SwgCuiInventoryContainer(*containerPage);
    m_containerMediator->fetch();
    m_containerMediator->setContainerProvider(m_containerProvider);

    UIPage *eqPage = nullptr;
    getCodeDataObject(TUIPage, eqPage, "EqPage", false);
    getCodeDataObject(TUIButton, m_togglePaperdollButton, "TogglePaperdollButton", false);
    getCodeDataObject(TUIButton, m_toggleExamineButton, "ToggleExamineButton", false);

    registerMediatorObject(*m_togglePaperdollButton, true);
    registerMediatorObject(*m_toggleExamineButton, true);

    m_togglePaperdollButton->RemoveProperty(UIButton::PropertyName::OnPress);   // virtual slot 9
    m_toggleExamineButton->RemoveProperty(UIButton::PropertyName::OnPress);

    containerPage->SetVisible(false);
    eqPage->SetVisible(false);

    if (!container || (usePaperDoll && isPlayer))
    {
        m_eqMediator = InventoryHost::get().createEquipmentMediator(*eqPage);
        if (m_eqMediator)
        {
            m_eqMediator->fetch();
            InventoryHost::get().equipmentSetupCharacterViewer(*m_eqMediator, SwgCuiProviderHost::get().getClientPlayer());
            m_eqMediator->deactivate();
        }
        m_paperdollVisible = false;
        m_dontClose = true;
    }
    else
    {
        m_dontClose = false;
        // decrease the minimum size of the page
        UIPoint minimumSize(0, 0);
        getPage().GetPropertyPoint(UILowerString("MinimumSizeItem"), minimumSize);
        getPage().SetMinimumSize(minimumSize);
        eqPage->SetVisible(false);
        m_togglePaperdollButton->SetVisible(false);
        setContainerObject(container, slotName);
    }

    UIPage *infoPage = nullptr;
    getCodeDataObject(TUIPage, infoPage, "info", false);
    m_info = InventoryHost::get().createInfoMediator(*infoPage);
    if (m_info)
        m_info->fetch();

    setSettingsAutoSizeLocation(true, true);
    if (!isCloseable())
        setState(MS_closeable);

    inventoryList().push_back(this);

    if (m_info)
        m_info->deactivate();
    setIsUpdating(true);
}

SwgCuiInventory::~SwgCuiInventory()
{
    if (m_eqMediator)
    {
        m_eqMediator->release();
        m_eqMediator = nullptr;
    }

    m_containerMediator->setContainerProvider(nullptr);
    m_containerMediator->release();
    m_containerMediator = nullptr;

    delete m_containerProvider;   // virtual slot 7
    m_containerProvider = nullptr;

    if (m_info)
        m_info->release();
    m_info = nullptr;

    InventoryList &list = inventoryList();
    for (InventoryList::iterator it = list.begin(); it != list.end();)
    {
        if (*it == this)
            it = list.erase(it);
        else
            ++it;
    }

    delete m_callback;
    m_callback = nullptr;
}

ClientObject *SwgCuiInventory::getContainerObject() const
{
    return m_containerMediator ? m_containerMediator->getContainerObject() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiInventory::performActivate()
{
    m_alreadyNotifiedUnsetContainer = false;

    m_containerMediator->activate();
    if (m_examineVisible && m_info)
    {
        m_info->activate();
        InventoryHost::get().infoSetObject(*m_info, m_containerMediator->getLastSelection(), true);
    }
    CuiManager::requestPointer(true);

    if (m_eqMediator && m_togglePaperdollButton)
    {
        ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();
        if (m_paperdollVisible)
        {
            m_eqMediator->activate();
            InventoryHost::get().equipmentSetupCharacterViewer(*m_eqMediator, player);
        }

        if (player)
        {
            if (InventoryHost::get().isSinglePlayer())
                setupPlayerInventory(player);

            // find the inventory container if it exists and set it into the container ui
            CreatureObject *const creature = dynamic_cast<CreatureObject *>(InventoryHost::get().getPlayerCreature());   // Game::getPlayerCreature
            setContainerObject(creature ? creature->getInventory() : nullptr, std::string());
        }
    }

    if (UIPage *const parent = dynamic_cast<UIPage *>(m_containerMediator->getPage().GetParentWidget()))
        parent->Pack();   // virtual slot 59 (0xEC): UIPage::Pack

    m_callback->connect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventory::onSelectionChanged);

    removeState(MS_settingsLoaded);
}

void SwgCuiInventory::performDeactivate()
{
    m_containerMediator->deactivate();
    if (m_info)
        m_info->deactivate();

    if (m_eqMediator && m_togglePaperdollButton)
    {
        m_paperdollVisible = m_eqMediator->isActive();
        m_eqMediator->deactivate();
    }

    CuiManager::requestPointer(false);

    if (m_sendClose)
    {
        const NewbieTutorialResponse response(SettingCloseInventory);
        GameNetwork::send(response, true);
    }

    applyStates();

    m_callback->disconnect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventory::onSelectionChanged);
}

void SwgCuiInventory::applyStates() const
{
    m_containerProvider->applyInventoryStates();
}

void SwgCuiInventory::setSendClose(bool sendClose)
{
    m_sendClose = sendClose;
}

void SwgCuiInventory::OnButtonPressed(UIWidget *context)
{
    if (context == m_togglePaperdollButton)
    {
        if (m_eqMediator)
        {
            if (m_eqMediator->isActive())
                m_eqMediator->deactivate();
            else
            {
                m_eqMediator->activate();
                InventoryHost::get().equipmentSetupCharacterViewer(*m_eqMediator, SwgCuiProviderHost::get().getClientPlayer());
            }
            m_paperdollVisible = m_eqMediator->isActive();
        }
    }
    else if (context == m_toggleExamineButton)
    {
        if (m_info)
        {
            if (m_info->isActive())
            {
                m_info->deactivate();
                m_examineVisible = false;
            }
            else
            {
                m_info->activate();
                InventoryHost::get().infoSetObject(*m_info, m_containerMediator->getLastSelection(), true);
                m_examineVisible = true;
            }
        }
    }
}

bool SwgCuiInventory::close()
{
    if (m_dontClose)
    {
        deactivate();
        return true;
    }
    return false;
}

void SwgCuiInventory::setContainerObject(ClientObject *containerObject, const std::string &slotName)
{
    CreatureObject *const player = dynamic_cast<CreatureObject *>(InventoryHost::get().getPlayerCreature());
    if (player)
    {
        const ClientObject *const bank = player->getObjectInSlot("bank");
        if (containerObject)
        {
            if (containerObject == bank)
            {
                // the player's bank: associate a nearby bank terminal with this opening (so that walking away closes it)
                bool foundBankObject = false;
                std::vector<Object *> closeByObjects;
                ClientWorld::findObjectsInRange(player->getPosition_w(), 16.0f, closeByObjects);
                for (std::vector<Object *>::iterator it = closeByObjects.begin(); it != closeByObjects.end(); ++it)
                {
                    const Object *const object = *it;
                    if (!object)
                        continue;
                    const SharedObjectTemplate *const objectTemplate = dynamic_cast<const SharedObjectTemplate *>(object->getObjectTemplate());
                    if (objectTemplate && objectTemplate->getGameObjectType() == kBankTerminalGameObjectType)
                    {
                        setAssociatedObjectId(object->getNetworkId());
                        setMaxRangeFromObject(32.0f);
                        foundBankObject = true;
                    }
                }
                // no terminal to associate with: the bank is not opened
                if (!foundBankObject)
                    return;
            }
        }
    }

    if (containerObject)
    {
        if (!CuiInventoryManager::isNestedInventory(*containerObject) && !CuiInventoryManager::isPlayerInventory(*containerObject) && m_eqMediator)
            return;
        setMediatorDebugName(makeContainerMediatorName(*containerObject, slotName));
    }

    m_containerMediator->setContainerObject(containerObject, slotName);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiInventory *SwgCuiInventory::findSelectedInventoryPage()
{
    SwgCuiInventory *selected = nullptr;
    const InventoryList &list = inventoryList();
    for (InventoryList::const_iterator it = list.begin(); it != list.end(); ++it)
    {
        SwgCuiInventory *const inventory = *it;
        if (inventory->isActive() && inventory->getPage().IsSelected())   // states & 0x800, page attribute bits & 8
        {
            if (selected)
                InventoryHost::warning("d");
            selected = inventory;
        }
    }
    return selected;
}

SwgCuiInventory *SwgCuiInventory::findInventoryPageByContainer(const NetworkId &containerId, const std::string &slotName)
{
    const InventoryList &list = inventoryList();
    for (InventoryList::const_iterator it = list.begin(); it != list.end(); ++it)
    {
        SwgCuiInventory *const inventory = *it;
        if (!inventory->m_containerMediator)
            continue;
        ClientObject *const containerObject = inventory->m_containerMediator->getContainerObject();
        if (containerObject && containerObject->getNetworkId() == containerId && inventory->m_containerMediator->getContainerSlotName() == slotName)
            return inventory;
    }
    return nullptr;
}

void SwgCuiInventory::findInventoryPagesByContainer(const NetworkId &containerId, const std::string &slotName, InventoryVector &iv)
{
    const InventoryList &list = inventoryList();
    for (InventoryList::const_iterator it = list.begin(); it != list.end(); ++it)
    {
        SwgCuiInventory *const inventory = *it;
        if (!inventory->m_containerMediator)
            continue;
        ClientObject *const containerObject = inventory->m_containerMediator->getContainerObject();
        if (containerObject && containerObject->getNetworkId() == containerId && inventory->m_containerMediator->getContainerSlotName() == slotName)
            iv.push_back(inventory);
    }
}

SwgCuiInventory *SwgCuiInventory::createInto(UIPage &parent, ClientObject *container, const std::string &slotName, bool usePaperDoll, bool dontClose)
{
    UIPage *const duplicate = CuiMediatorFactory::duplicateInto(parent, DuplicatePagePath);
    if (!duplicate)
        return nullptr;
    duplicate->Center();
    return new SwgCuiInventory(*duplicate, container, slotName, usePaperDoll, dontClose);
}

void SwgCuiInventory::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (!m_containerMediator || isCloseNextFrame())
        return;

    const ClientObject *const containerObject = m_containerMediator->getContainerObject();
    if (!containerObject)
    {
        if (!m_alreadyNotifiedUnsetContainer)
        {
            Unicode::String result;
            CuiStringVariablesManager::process(InventoryStringIds::inv_object_destroyed_prose(), Unicode::String(), m_containerMediator->getContainerLocalizedName(),
                                               Unicode::String(), result);
            CuiSystemMessageManager::sendFakeSystemMessage(result, false);
            m_alreadyNotifiedUnsetContainer = true;
            closeNextFrame();
            setContainerObject(nullptr, std::string());
        }
        return;
    }

    // fld dt; fadd [timer]; fst [timer]; fcomp 3.3f: single precision (the retail x87 runs at 24 bit precision)
    m_timeSinceLastRangeCheck = deltaTimeSecs + m_timeSinceLastRangeCheck;
    if (m_timeSinceLastRangeCheck > 3.3f)
    {
        if (!InventoryHost::get().isContainerRangeCheckDisabled())
        {
            m_timeSinceLastRangeCheck = 0.0f;

            const Object *const player = InventoryHost::get().getPlayer();
            const Object *const containerParent = InventoryHost::get().getFirstParentInWorld(*containerObject);
            if (containerParent && player)
            {
                const Vector parentPosition = containerParent->findPosition_w();
                const Vector playerPosition = player->findPosition_w();
                // the distance: (dz * dz + dy * dy) + dx * dx, then fsqrt, stored as a float
                const float dx = parentPosition.x - playerPosition.x;
                const float dy = parentPosition.y - playerPosition.y;
                const float dz = parentPosition.z - playerPosition.z;
                const float distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
                if ((distance - containerParent->getAppearanceSphereRadius()) > s_containerRange)
                {
                    if (!m_alreadyNotifiedUnsetContainer)
                    {
                        Unicode::String result;
                        CuiStringVariablesManager::process(InventoryStringIds::inv_out_of_range_prose(), Unicode::String(), m_containerMediator->getContainerLocalizedName(),
                                                           Unicode::String(), result);
                        CuiSystemMessageManager::sendFakeSystemMessage(result, false);
                    }
                    m_alreadyNotifiedUnsetContainer = true;
                    closeNextFrame();
                    setContainerObject(nullptr, std::string());
                }
            }
        }
    }
}

void SwgCuiInventory::setupPlayerInventory(ClientObject *player)
{
    if (!player || !InventoryHost::get().isSinglePlayer())
        return;

    // the objects of the fake single player inventory, the first one is renamed "object zero"
    static const char *const kObjects[] =
    {
        "object/weapon/ranged/pistol/shared_pistol_scout_blaster.iff",
        "object/tangible/container/drum/shared_tatt_drum_1.iff",
        "object/tangible/wearables/backpack/shared_backpack_s01.iff",
        "object/tangible/wearables/vest/shared_vest_s01.iff",
        "object/tangible/wearables/jacket/shared_jacket_s10.iff",
        "object/tangible/wearables/pants/shared_pants_s01.iff",
        "object/tangible/wearables/shoes/shared_shoes_s01.iff",
        "object/tangible/wearables/armor/tantel/shared_armor_tantel_skreej_boots.iff",
        "object/tangible/wearables/armor/tantel/shared_armor_tantel_skreej_chest_plate.iff",
    };
    InventoryHost::get().createSinglePlayerInventory(*player, "object/tangible/inventory/shared_character_inventory.iff", kObjects,
                                                     static_cast<int>(sizeof(kObjects) / sizeof(kObjects[0])), "object zero");
}

void SwgCuiInventory::onSelectionChanged(const std::pair<int, ClientObject *> &payload)
{
    if (m_info)
        InventoryHost::get().infoSetObject(*m_info, payload.second, true);
}

void SwgCuiInventory::saveSettings() const
{
    CuiMediator::saveSettings();

    saveSortSettings(m_containerMediator, getMediatorDebugName(), SettingSortColumn, SettingSortSelection);

    if (m_eqMediator)
        InventoryHost::get().saveBoolSetting(BaseName, SettingShowPaperDoll, m_paperdollVisible);
    if (m_info)
        InventoryHost::get().saveBoolSetting(BaseName, SettingShowExamineWindow, m_examineVisible);
}

void SwgCuiInventory::loadSettings()
{
    CuiMediator::loadSettings();

    bool showExamine = false;
    const bool found = InventoryHost::get().loadBoolSetting(BaseName, SettingShowExamineWindow, showExamine);
    if (found && showExamine && m_info && m_containerMediator)
    {
        m_info->activate();
        InventoryHost::get().infoSetObject(*m_info, m_containerMediator->getLastSelection(), true);
        m_examineVisible = true;
    }

    loadSortSettings(m_containerMediator, getMediatorDebugName(), SettingSortColumn, SettingSortSelection);

    if (m_eqMediator)
    {
        m_eqMediator->deactivate();
        bool showPaperdoll = false;
        const bool paperdollFound = InventoryHost::get().loadBoolSetting(BaseName, SettingShowPaperDoll, showPaperdoll);
        if (paperdollFound && showPaperdoll)
            m_eqMediator->activate();
    }
}
