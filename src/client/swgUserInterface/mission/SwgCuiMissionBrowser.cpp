// SwgCuiMissionBrowser.cpp -- see SwgCuiMissionBrowser.h for the layout.
#include "SwgCuiMissionBrowser.h"

#include "ClientMissionObject.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMissionHost.h"
#include "CuiMissionManager.h"
#include "CuiStringIdsMission.h"
#include "Fatal.h"
#include "MissionMessages.h"
#include "SwgCuiMissionBrowserTableModel.h"
#include "SwgCuiMissionDetails.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILowerString.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"

#include <cstring>
#include <string.h>

#define SWG_STRICMP _stricmp

const char *const SwgCuiMissionBrowser::MediatorName = "MissionBrowser";            // CuiMediatorTypes::MissionBrowser, pointer
const char *const SwgCuiMissionBrowser::PagePath = "/Mission.Browser";

namespace
{
    typedef SwgCuiMissionBrowser::TableModel TM;

    // the tab names (the data source children of the tabbed pane): compared case blind in OnTabbedPaneChanged (strings)
    const char *const cs_tabDestroy = "Destroy";
    const char *const cs_tabDeliver = "Deliver";
    const char *const cs_tabBounty = "Bounty";
    const char *const cs_tabHunting = "Hunting";
    const char *const cs_tabAssassin = "Assassin";
    const char *const cs_tabRecon = "Recon";
    const char *const cs_tabDancer = "Dancer";
    const char *const cs_tabMusician = "Musician";
    const char *const cs_tabCrafting = "Crafting";
    const char *const cs_tabSurvey = "Survey";

    // the mission type CRCs (static initialisers: CrcLowerString::calculateCrc of the type names; globals)
    struct MissionTypes
    {
        MissionTypes()
        : destroy(ClientMissionObject::getTypeCrc("destroy")), recon(ClientMissionObject::getTypeCrc("recon")), deliver(ClientMissionObject::getTypeCrc("deliver")),
          escorttocreator(ClientMissionObject::getTypeCrc("escorttocreator")), escort(ClientMissionObject::getTypeCrc("escort")), bounty(ClientMissionObject::getTypeCrc("bounty")),
          survey(ClientMissionObject::getTypeCrc("survey")), crafting(ClientMissionObject::getTypeCrc("crafting")), musician(ClientMissionObject::getTypeCrc("musician")),
          dancer(ClientMissionObject::getTypeCrc("dancer")), hunting(ClientMissionObject::getTypeCrc("hunting")), assassin(ClientMissionObject::getTypeCrc("assassin"))
        {
        }
        unsigned int destroy, recon, deliver, escorttocreator, escort, bounty, survey, crafting, musician, dancer, hunting, assassin;
    };

    const MissionTypes &missionTypes()
    {
        static const MissionTypes types;
        return types;
    }

    // the "Text" property name of a tab data entry
    const UILowerString &textProperty()
    {
        static const UILowerString name("Text");
        return name;
    }

    // the tab a mission type belongs to: the list (= table model type), the tab name, the localized text and the position the tab is created at
    struct TabInfo
    {
        CuiMissionManager::MissionList list;
        const char *name;
        const StringId &(*text)();
        long position;
    };

    bool tabOf(unsigned int type, TabInfo &out)
    {
        const MissionTypes &t = missionTypes();
        if (type == t.destroy)
            out = { CuiMissionManager::L_destroy, cs_tabDestroy, &CuiStringIdsMission::destroy_tab, 0 };
        else if (type == t.deliver || type == t.escorttocreator || type == t.escort)
            out = { CuiMissionManager::L_deliver, cs_tabDeliver, &CuiStringIdsMission::deliver_tab, 1 };
        else if (type == t.bounty)
            out = { CuiMissionManager::L_bounty, cs_tabBounty, &CuiStringIdsMission::bounty_tab, 2 };
        else if (type == t.survey)
            out = { CuiMissionManager::L_survey, cs_tabSurvey, &CuiStringIdsMission::survey_tab, 2 };
        else if (type == t.dancer)
            out = { CuiMissionManager::L_dancer, cs_tabDancer, &CuiStringIdsMission::dancer_tab, 2 };
        else if (type == t.musician)
            out = { CuiMissionManager::L_musician, cs_tabMusician, &CuiStringIdsMission::musician_tab, 2 };
        else if (type == t.crafting)
            out = { CuiMissionManager::L_crafting, cs_tabCrafting, &CuiStringIdsMission::crafting_tab, 2 };
        else if (type == t.hunting)
            out = { CuiMissionManager::L_hunting, cs_tabHunting, &CuiStringIdsMission::hunting_tab, 2 };
        else if (type == t.assassin)
            out = { CuiMissionManager::L_assassin, cs_tabAssassin, &CuiStringIdsMission::assassin_tab, 2 };
        else if (type == t.recon)
            out = { CuiMissionManager::L_recon, cs_tabRecon, &CuiStringIdsMission::recon_tab, 2 };
        else
            return false;
        return true;
    }

    // the type a mission is REMOVED under: the first branch of treats recon like destroy (so a recon mission leaves the destroy list), the recon branch below it
    // is never reached
    bool removalListOf(unsigned int type, CuiMissionManager::MissionList &list)
    {
        const MissionTypes &t = missionTypes();
        if (type == t.destroy || type == t.recon)
            list = CuiMissionManager::L_destroy;
        else if (type == t.deliver || type == t.escorttocreator || type == t.escort)
            list = CuiMissionManager::L_deliver;
        else if (type == t.bounty)
            list = CuiMissionManager::L_bounty;
        else if (type == t.dancer)
            list = CuiMissionManager::L_dancer;
        else if (type == t.musician)
            list = CuiMissionManager::L_musician;
        else if (type == t.crafting)
            list = CuiMissionManager::L_crafting;
        else if (type == t.survey)
            list = CuiMissionManager::L_survey;
        else if (type == t.hunting)
            list = CuiMissionManager::L_hunting;
        else if (type == t.assassin)
            list = CuiMissionManager::L_assassin;
        else
            return false;
        return true;
    }

    void removeFromManager(CuiMissionManager::MissionList list, const ClientMissionObject &mission)
    {
        switch (list)
        {
        case CuiMissionManager::L_destroy: CuiMissionManager::removeDestroyMission(&mission); break;
        case CuiMissionManager::L_deliver: CuiMissionManager::removeDeliverMission(&mission); break;
        case CuiMissionManager::L_bounty: CuiMissionManager::removeBountyMission(&mission); break;
        case CuiMissionManager::L_dancer: CuiMissionManager::removeDancerMission(&mission); break;
        case CuiMissionManager::L_musician: CuiMissionManager::removeMusicianMission(&mission); break;
        case CuiMissionManager::L_crafting: CuiMissionManager::removeCraftingMission(&mission); break;
        case CuiMissionManager::L_survey: CuiMissionManager::removeSurveyMission(&mission); break;
        case CuiMissionManager::L_hunting: CuiMissionManager::removeHuntingMission(&mission); break;
        case CuiMissionManager::L_assassin: CuiMissionManager::removeAssassinMission(&mission); break;
        case CuiMissionManager::L_recon: CuiMissionManager::removeReconMission(&mission); break;
        default: break;
        }
    }

    void addToManager(CuiMissionManager::MissionList list, const ClientMissionObject &mission)
    {
        CuiMissionManager::addCurrentMission(list, &mission);
    }
}

SwgCuiMissionBrowser::SwgCuiMissionBrowser(UIPage &page)
: CuiMediator("SwgCuiMissionBrowser", page),
  UIEventCallback(),
  m_table(nullptr),
  m_buttonExit(nullptr),
  m_buttonRefresh(nullptr),
  m_buttonAccept(nullptr),
  m_buttonDelete(nullptr),
  m_buttonDetails(nullptr),
  m_tabbedPane(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_tableModel(new TableModel),
  m_requestListType(0),
  m_currentTab(-1),
  m_details(nullptr),
  m_terminal()
{
    m_tableModel->Attach(nullptr);                                                      // vtable +0x10

    getCodeDataObject(TUITable, m_table, "table", false);
    getCodeDataObject(TUIButton, m_buttonExit, "buttonExit", false);
    getCodeDataObject(TUIButton, m_buttonRefresh, "buttonRefresh", false);
    getCodeDataObject(TUIButton, m_buttonAccept, "buttonAccept", false);
    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    getCodeDataObject(TUIButton, m_buttonDetails, "buttonDetails", false);
    getCodeDataObject(TUITabbedPane, m_tabbedPane, "tabs", false);

    m_tableModel->SetName(std::string("BrowserTable"));
    getPage().AddChild(m_tableModel);                                                   // page vtable +0x40
    m_table->SetTableModel(m_tableModel);
    m_tableModel->updateTableColumnSizes(*m_table);
    m_tableModel->fireColumnsChanged();
    m_tabbedPane->SetActiveTab(m_currentTab);

    setState(MS_closeable);
    setState(MS_closeDeactivates);

    m_callback->connect(*this, &SwgCuiMissionBrowser::onClientMissionObjectReadyForDisplay, static_cast<ClientMissionObject::Messages::EnteredMissionBag *>(nullptr));
    m_callback->connect(*this, &SwgCuiMissionBrowser::onClientMissionObjectRemovedFromBrowser, static_cast<ClientMissionObject::Messages::LeftMissionBag *>(nullptr));
}

SwgCuiMissionBrowser::~SwgCuiMissionBrowser()
{
    m_details = nullptr;
    delete m_callback;
    m_callback = nullptr;
    m_table = nullptr;
    m_buttonExit = nullptr;
    m_buttonRefresh = nullptr;
    m_buttonAccept = nullptr;
    m_buttonDelete = nullptr;
    m_buttonDetails = nullptr;
    m_tabbedPane = nullptr;
    m_tableModel->Detach(nullptr);                                                      // vtable +0x14
    m_tableModel = nullptr;
    m_currentTab = -1;
}

void SwgCuiMissionBrowser::refreshTable()
{
    m_tableModel->updateTableColumnSizes(*m_table);
    m_tableModel->fireColumnsChanged();
}

void SwgCuiMissionBrowser::performActivate()
{
    UIEventCallback *const callback = this;
    m_table->AddCallback(callback);
    m_buttonExit->AddCallback(callback);
    m_buttonRefresh->AddCallback(callback);
    m_buttonAccept->AddCallback(callback);
    m_buttonDelete->AddCallback(callback);
    m_buttonDetails->AddCallback(callback);
    m_tabbedPane->AddCallback(callback);

    CuiManager::requestPointer(true);

    m_callback->connect(*this, &SwgCuiMissionBrowser::onReceiveList, static_cast<CuiMissionManager::Messages::ReceiveList *>(nullptr));
    m_callback->connect(*this, &SwgCuiMissionBrowser::onMissionAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
    m_callback->connect(*this, &SwgCuiMissionBrowser::onReceiveDetails, static_cast<CuiMissionManager::Messages::ReceiveDetails *>(nullptr));

    setAssociatedObjectId(CuiMissionManager::getTerminalId());
    setMaxRangeFromObject(32.0f);

    if (m_details)
        m_details->deactivate();
    if (!getPage().IsEnabled())                                                         // page +0x7c bit 2
        getPage().SetEnabled(true);
}

void SwgCuiMissionBrowser::performDeactivate()
{
    if (m_details)
        m_details->deactivate();

    m_callback->disconnect(*this, &SwgCuiMissionBrowser::onReceiveList, static_cast<CuiMissionManager::Messages::ReceiveList *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiMissionBrowser::onMissionAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiMissionBrowser::onReceiveDetails, static_cast<CuiMissionManager::Messages::ReceiveDetails *>(nullptr));

    CuiManager::requestPointer(false);

    UIEventCallback *const callback = this;
    m_table->RemoveCallback(callback);
    m_buttonExit->RemoveCallback(callback);
    m_buttonRefresh->RemoveCallback(callback);
    m_buttonAccept->RemoveCallback(callback);
    m_buttonDelete->RemoveCallback(callback);
    m_buttonDetails->RemoveCallback(callback);
    m_tabbedPane->RemoveCallback(callback);

    setIsUpdating(false);
}

bool SwgCuiMissionBrowser::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_table && msg.Type == UIMessage::LeftMouseDoubleClick)              // *param_2 == 0xb
    {
        viewMission();
        return false;
    }
    return true;
}

void SwgCuiMissionBrowser::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonExit)
        deactivate();
    else if (context == m_buttonRefresh)
        refreshList();
    else if (context == m_buttonAccept)
        acceptMission();
    else if (context == m_buttonDelete)
        deleteMission();
    else if (context == m_buttonDetails)
        viewMission();
}

void SwgCuiMissionBrowser::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabbedPane && m_tabbedPane->GetActiveTab() >= 0)
    {
        const long activeTab = m_tabbedPane->GetActiveTab();
        std::string name;
        if (m_tabbedPane->GetTabName(activeTab, name))
        {
            struct Entry { const char *name; TM::Type type; };
            static const Entry entries[] =
            {
                { cs_tabDestroy, TM::T_Destroy }, { cs_tabDeliver, TM::T_Deliver }, { cs_tabBounty, TM::T_Bounty }, { cs_tabHunting, TM::T_Hunting },
                { cs_tabAssassin, TM::T_Assassin }, { cs_tabRecon, TM::T_Recon }, { cs_tabDancer, TM::T_Dancer }, { cs_tabMusician, TM::T_Musician },
                { cs_tabCrafting, TM::T_Crafting }, { cs_tabSurvey, TM::T_Survey },
            };
            bool found = false;
            for (size_t i = 0; i < sizeof(entries) / sizeof(entries[0]) && !found; ++i)
            {
                if (SWG_STRICMP(name.c_str(), entries[i].name) == 0)
                {
                    m_tableModel->setType(entries[i].type);
                    m_buttonAccept->SetVisible(true);                                   // vtable +0xb4
                    found = true;
                }
            }
            if (!found)
                Warning("bad tab name %s", name.c_str());
        }
        m_currentTab = m_tabbedPane->GetActiveTab();                                    // +0x134
    }
    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}

void SwgCuiMissionBrowser::refreshList()
{
    // hide the details window if it is open: its data would be stale
    if (m_details && m_details->isActive())
        m_details->deactivate();

    m_tableModel->clearAll();

    // save and restore the selected tab: clearing the tabs makes the pane report a change that would overwrite it
    const long tempCurrentTab = m_currentTab;
    m_tabbedPane->GetDataSource()->Clear();                                             // vtable +0x74
    m_currentTab = tempCurrentTab;

    CuiMissionManager::requestList(false);
}

void SwgCuiMissionBrowser::acceptMission() const
{
    const long index = m_table->GetLastSelectedRow();
    const TableModel::DataElement *const elem = m_tableModel->findDataElement(static_cast<int>(index));
    if (!elem)
        displayNoSelection();
    else
        CuiMissionManager::acceptMission(elem->getNetworkId(), false);
}

void SwgCuiMissionBrowser::deleteMission() const
{
    const long index = m_table->GetLastSelectedRow();
    const TableModel::DataElement *const elem = m_tableModel->findDataElement(static_cast<int>(index));
    if (!elem)
        displayNoSelection();
    else
        CuiMissionManager::removeMission(elem->getNetworkId(), false);
}

void SwgCuiMissionBrowser::viewMission()
{
    const long index = m_table->GetLastSelectedRow();
    const TableModel::DataElement *const elem = m_tableModel->findDataElement(static_cast<int>(index));
    if (!elem)
    {
        displayNoSelection();
        return;
    }

    CuiMissionManager::setDetails(elem);
    if (!m_details)
        m_details = dynamic_cast<SwgCuiMissionDetails *>(CuiMediatorFactory::activateInWorkspace(SwgCuiMissionDetails::MediatorName, false, true));
    if (m_details)
    {
        m_details->deactivate();
        m_details->updateDetails();
        m_details->activate();
    }
}

void SwgCuiMissionBrowser::displayNoSelection() const
{
    CuiMissionHost::get().createInfoBox(CuiStringIdsMission::err_no_mission_selected().localize());
}

void SwgCuiMissionBrowser::onReceiveList(const PopulateMissionBrowserMessage &)
{
    switch (m_requestListType)
    {
    case TableModel::T_Destroy: m_tableModel->setData(TableModel::T_Destroy, CuiMissionManager::getCurrentDestroyMissions()); break;
    case TableModel::T_Deliver: m_tableModel->setData(TableModel::T_Deliver, CuiMissionManager::getCurrentDeliverMissions()); break;
    case TableModel::T_Bounty: m_tableModel->setData(TableModel::T_Bounty, CuiMissionManager::getCurrentBountyMissions()); break;
    case TableModel::T_Dancer: m_tableModel->setData(TableModel::T_Dancer, CuiMissionManager::getCurrentDancerMissions()); break;
    case TableModel::T_Musician: m_tableModel->setData(TableModel::T_Musician, CuiMissionManager::getCurrentMusicianMissions()); break;
    case TableModel::T_Crafting: m_tableModel->setData(TableModel::T_Crafting, CuiMissionManager::getCurrentCraftingMissions()); break;
    case TableModel::T_Survey: m_tableModel->setData(TableModel::T_Survey, CuiMissionManager::getCurrentSurveyMissions()); break;
    case TableModel::T_Hunting: m_tableModel->setData(TableModel::T_Hunting, CuiMissionManager::getCurrentHuntingMissions()); break;
    case TableModel::T_Assassin: m_tableModel->setData(TableModel::T_Assassin, CuiMissionManager::getCurrentAssassinMissions()); break;
    case TableModel::T_Recon: m_tableModel->setData(TableModel::T_Recon, CuiMissionManager::getCurrentReconMissions()); break;
    default: Warning("Bad request state"); break;
    }
    refreshTable();
    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}

void SwgCuiMissionBrowser::onReceiveDetails(const MessageQueueMissionDetailsResponse &)
{
    if (!m_details)
        m_details = dynamic_cast<SwgCuiMissionDetails *>(CuiMediatorFactory::activateInWorkspace(SwgCuiMissionDetails::MediatorName, false, true));
}

void SwgCuiMissionBrowser::onMissionAccept(const MessageQueueMissionGenericResponse &)
{
    // back to the destroy page after an accept
    m_tableModel->setData(TableModel::T_Destroy, CuiMissionManager::getCurrentDestroyMissions());
    refreshTable();
}

void SwgCuiMissionBrowser::onClientMissionObjectReadyForDisplay(const ClientMissionObject &mission)
{
    if (mission.isSettingBaselines())
        return;

    const long tempCurrentTab = m_currentTab;
    TabInfo tab;
    if (tabOf(mission.getType(), tab))
    {
        UIDataSource *const ds = m_tabbedPane->GetDataSource();
        if (!ds->GetChild(tab.name))                                                    // vtable +0x4c
        {
            UIData *const data = new UIData;
            data->SetName(std::string(tab.name));
            data->SetProperty(textProperty(), tab.text().localize());                   // vtable +0x2c
            ds->AddChildByPosition(data, tab.position);
        }
        addToManager(tab.list, mission);
        m_tableModel->setData(static_cast<TableModel::Type>(tab.list), CuiMissionManager::getCurrentMissions(tab.list));
        if (isActive())                                                                 // states & 0x800
            refreshTable();
    }

    m_currentTab = tempCurrentTab;
    // make sure the right tab is showing, but only when there are tabs
    const long numTabs = m_tabbedPane->GetTabCount();
    if (numTabs > 0 && m_currentTab < numTabs)
    {
        m_tabbedPane->SetActiveTab(-1L);
        m_tabbedPane->SetActiveTab(m_currentTab);
        OnTabbedPaneChanged(m_tabbedPane);                                              // UIEventCallback slot 22
    }
    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}

void SwgCuiMissionBrowser::onClientMissionObjectRemovedFromBrowser(const ClientMissionObject &mission)
{
    CuiMissionManager::MissionList list;
    if (!removalListOf(mission.getType(), list))
        return;
    removeFromManager(list, mission);
    m_tableModel->setData(static_cast<TableModel::Type>(list), CuiMissionManager::getCurrentMissions(list));
    refreshTable();
    m_table->RemoveRowSelection(0);
}
