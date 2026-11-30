// SwgCuiCraftDraft.cpp -- see SwgCuiCraftDraft.h.
#include "SwgCuiCraftDraft.h"

#include "Callback.h"
#include "ClientObject.h"
#include "CraftMessages.h"
#include "CraftTreeViewAdapter.h"
#include "CraftingHost.h"
#include "CraftingStringIds.h"
#include "CraftingData.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsCraft.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "StringId.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <string>

const char *const SwgCuiCraftDraft::MediatorName = "WS_CraftDraft";
const char *const SwgCuiCraftDraft::PagePath = "/Craft.Draft";
const char *const SwgCuiCraftDraft::BaseName = "SwgCuiCraftDraft";

namespace
{
    // the property names of the tree nodes (statics, initialised from the strings)
    const UILowerString s_propCategory("Category");
    const UILowerString s_propIndex("Index");
    const UILowerString s_propCrcServer("server_crc");
    const UILowerString s_propCrcShared("shared_crc");
    const UILowerString s_propLocalText("LocalText");     // UITreeView::DataProperties::LocalText
    const UILowerString s_propSelectable("Selectable");   // UITreeView::DataProperties::Selectable

    const int kCategoryGenericItem = 0x1000;              // Crafting::CT_genericItem

    // vsnprintf of the 256 byte buffer; the "+" overflow marker of the original is never reached with an index
    std::string indexName(int index)
    {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%d", index);
        return buf;
    }

}

SwgCuiCraftDraft::InternalSchematicData::InternalSchematicData(const std::pair<uint32_t, uint32_t> &_crc, int _category, int _index)
: crc(_crc), displayName(), gameType(0), category(_category), index(_index)
{
    const DraftSchematicInfo *const info = DraftSchematicManager::findDraftSchematic(crc);

    if (!info)
        Warning("SwgCuiCraftDraft received draft that player doesn't have [%lu]", static_cast<unsigned long>(crc.first));
    else
    {
        info->requestDataIfNeeded();
        displayName = info->getLocalizedName();
        const ClientObject *const obj = info->getClientObject();   // when not created yet
        if (!obj)
            Warning("Null obj for SwgCuiCraftDraft draft [%lu]", static_cast<unsigned long>(crc.first));
        else
            gameType = obj->getGameObjectType();
    }
}

SwgCuiCraftDraft::InternalCategoryData::InternalCategoryData(int _category) : displayName(), category(_category)
{
    static std::vector<std::string> typeNames;
    typeNames.clear();
    Crafting::getCraftingTypeNames(static_cast<uint32_t>(category), typeNames);

    static StringId typeNameId(CraftingStringIds::craft_types(), std::string());
    if (typeNames.empty())
        typeNameId.setText("unknown");                       // string
    else
        typeNameId.setText(typeNames.back());

    displayName = typeNameId.localize();
}

SwgCuiCraftDraft::InternalGameTypeData::InternalGameTypeData(int _gameType) : displayName(), gameType(_gameType)
{
    displayName = CraftingHost::get().getGameObjectTypeLocalizedName(gameType);   // GameObjectTypes::getLocalizedName
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiCraftDraft::SwgCuiCraftDraft(UIPage &page)
: CuiMediator(BaseName, page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_schematics(new SchematicCategoryMap),
  m_tabs(nullptr),
  m_info(nullptr),
  m_selectedCategory(0),
  m_treeView(nullptr),
  m_treeFaceAdapter(nullptr),
  m_lastCategorySelected(0),
  m_checkShowAll(nullptr),
  m_lastSchematicSelectedCrcs(new CategoryCrcMap)
{
    setState(MS_closeable);

    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUITreeView, m_treeView, "treeView", false);
    getCodeDataObject(TUICheckbox, m_checkShowAll, "checkShowAll", false);

    {
        UIPage *infoPage = nullptr;
        getCodeDataObject(TUIPage, infoPage, "info", false);
        m_info = CraftingHost::get().createInfoMediator(*infoPage, true);   // new SwgCuiInventoryInfo(page, true)
        if (m_info)
            m_info->fetch();
    }

    registerMediatorObject(*m_buttonBack, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_tabs, true);
    registerMediatorObject(*m_treeView, true);
    registerMediatorObject(*m_checkShowAll, true);
}

SwgCuiCraftDraft::~SwgCuiCraftDraft()
{
    m_checkShowAll = nullptr;
    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_tabs = nullptr;
    m_treeView = nullptr;
    delete m_treeFaceAdapter;
    m_treeFaceAdapter = nullptr;

    if (m_info)
        m_info->release();
    m_info = nullptr;

    delete m_callback;
    m_callback = nullptr;

    delete m_schematics;
    m_schematics = nullptr;

    delete m_lastSchematicSelectedCrcs;
    m_lastSchematicSelectedCrcs = nullptr;
}

// the "treeView" widget is the real UITreeView; a test widget may implement the CraftTreeView face itself
CraftTreeView *SwgCuiCraftDraft::treeFace() const
{
    CraftTreeView *face = dynamic_cast<CraftTreeView *>(m_treeView);
    if (!face && m_treeView && m_treeView->IsA(TUITreeView))
    {
        if (!m_treeFaceAdapter)
            m_treeFaceAdapter = new CraftUITreeViewFace(*static_cast<UITreeView *>(m_treeView));
        face = m_treeFaceAdapter;
    }
    if (!face)
        CraftingHost::unimplemented("SwgCuiCraftDraft: the \"treeView\" widget is not a UITreeView");
    return face;
}

void SwgCuiCraftDraft::performActivate()
{
    if (!CraftingHost::get().isCrafting())
    {
        closeNextFrame();
        return;
    }

    CuiManager::requestPointer(true);

    if (m_info)
        m_info->activate();

    reset();

    m_callback->connect(*this, &SwgCuiCraftDraft::onDraftSlotsReceived, static_cast<CraftMessages::DraftSlotsReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftDraft::onDraftSchematicsReceived, static_cast<CraftMessages::DraftSchematicsReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftDraft::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
}

void SwgCuiCraftDraft::performDeactivate()
{
    CuiManager::requestPointer(false);

    if (m_info)
        m_info->deactivate();

    m_callback->disconnect(*this, &SwgCuiCraftDraft::onDraftSlotsReceived, static_cast<CraftMessages::DraftSlotsReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftDraft::onDraftSchematicsReceived, static_cast<CraftMessages::DraftSchematicsReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftDraft::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
}

bool SwgCuiCraftDraft::close()
{
    CraftingHost::get().stopCrafting(true, false);
    deactivate();
    return false;
}

void SwgCuiCraftDraft::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBack)
        close();
    else if (context == m_buttonNext)
        ok(false);
}

// a double click on a selectable row is "next"
bool SwgCuiCraftDraft::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_treeView && msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        CraftTreeView *const tree = treeFace();
        int row = 0;
        bool selectable = false;
        if (tree && tree->getRowFromPoint(msg.MouseCoords, row, selectable) && selectable)
        {
            ok(true);
            return false;
        }
    }
    return true;
}

void SwgCuiCraftDraft::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_treeView)
        updateInfo();
}

void SwgCuiCraftDraft::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
        resetCategory();
}

void SwgCuiCraftDraft::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkShowAll)
        reset();
}

void SwgCuiCraftDraft::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkShowAll)
        reset();
}

// the slots of the chosen schematic arrived, the assembly page takes over
void SwgCuiCraftDraft::onDraftSlotsReceived(const std::vector<DraftSlot> &)
{
    deactivate();
    CuiMediatorFactory::activate("WS_CraftAssembly", nullptr, true);
}

void SwgCuiCraftDraft::onDraftSchematicsReceived(const std::vector<CraftDraftEntry> &)
{
    reset();
}

void SwgCuiCraftDraft::onSessionEnded(const bool &)
{
    closeNextFrame();
}

// sorts the schematics of the session into categories and game object types, rebuilds the category tabs and selects the last one used
void SwgCuiCraftDraft::reset()
{
    m_schematics->clear();

    const std::vector<CraftDraftEntry> &schematics = CraftingHost::get().getSchematics();

    {
        int index = 0;
        for (std::vector<CraftDraftEntry>::const_iterator it = schematics.begin(); it != schematics.end(); ++it, ++index)
        {
            const CraftDraftEntry &sd = *it;

            const InternalSchematicData internalSchematicData(std::make_pair(sd.serverCrc, sd.sharedCrc), static_cast<int>(sd.categories), index);
            const InternalCategoryData internalCategoryData(internalSchematicData.category);
            const InternalGameTypeData internalGameTypeData(internalSchematicData.gameType);

            SchematicDataMap &sdm = (*m_schematics)[internalCategoryData];
            SchematicDataVector &sdv = sdm[internalGameTypeData];
            sdv.push_back(internalSchematicData);
        }
    }

    int selectedIndex = 0;
    {
        UIDataSource *const ds = m_tabs->GetDataSource();
        if (ds)
        {
            ds->Attach(nullptr);
            m_tabs->SetDataSource(nullptr);
            ds->Clear();

            bool selectedGeneric = false;

            int index = 0;
            for (SchematicCategoryMap::const_iterator it = m_schematics->begin(); it != m_schematics->end(); ++it, ++index)
            {
                const InternalCategoryData &categoryData = it->first;

                if (selectedGeneric || m_lastCategorySelected == categoryData.category)
                {
                    selectedIndex = index;
                    selectedGeneric = false;
                }
                else if (selectedIndex == index && categoryData.category == kCategoryGenericItem)
                    selectedGeneric = true;

                UIData *const data = new UIData;
                data->SetName(indexName(index));
                data->SetProperty(UITabbedPane::DataProperties::Text, categoryData.displayName);
                data->SetProperty(UITabbedPane::DataProperties::DATA_NAME, categoryData.displayName);
                data->SetPropertyInteger(s_propCategory, categoryData.category);
                ds->AddChild(data);
            }

            m_tabs->SetDataSource(ds);
            ds->Detach(nullptr);
        }
    }

    m_tabs->SetActiveTab(selectedIndex);
    OnTabbedPaneChanged(m_tabs);
}

// fills the tree with the schematics of the category of the active tab
void SwgCuiCraftDraft::resetCategory()
{
    m_selectedCategory = 0;

    CraftTreeView *const tree = treeFace();
    if (!tree)
        return;

    UIDataSourceContainer *const dsc_tree = tree->getDataSourceContainer();
    if (dsc_tree)
    {
        dsc_tree->Clear();
        dsc_tree->Attach(nullptr);
    }
    tree->setDataSourceContainer(nullptr, true);

    const long activeTab = m_tabs->GetActiveTab();

    UIDataSourceContainer *dsc_toSelect = nullptr;

    if (activeTab >= 0)
    {
        const UIData *const tabData = m_tabs->GetTabData(activeTab);

        if (tabData && tabData->GetPropertyInteger(s_propCategory, m_selectedCategory))
        {
            if (m_selectedCategory)
                m_lastCategorySelected = m_selectedCategory;

            uint32_t lastSchematicSelectedForCategory = 0;

            const CategoryCrcMap::const_iterator lastSchematicCrc = m_lastSchematicSelectedCrcs->find(m_selectedCategory);
            if (lastSchematicCrc != m_lastSchematicSelectedCrcs->end())
                lastSchematicSelectedForCategory = lastSchematicCrc->second;

            const InternalCategoryData icd(m_selectedCategory);
            const SchematicCategoryMap::const_iterator it = m_schematics->find(icd);

            if (it != m_schematics->end() && dsc_tree)
            {
                const SchematicDataMap &sdm = it->second;

                int index = 0;
                for (SchematicDataMap::const_iterator tit = sdm.begin(); tit != sdm.end(); ++tit, ++index)
                {
                    const InternalGameTypeData &internalGameTypeData = tit->first;

                    UIDataSourceContainer *const dsc_gameType = new UIDataSourceContainer;
                    dsc_gameType->SetName(indexName(index));
                    dsc_gameType->SetProperty(s_propLocalText, internalGameTypeData.displayName);
                    dsc_gameType->SetPropertyBoolean(s_propSelectable, false);

                    const SchematicDataVector &sdv = tit->second;

                    UIDataSourceContainer *const pop = populateGameTypeDraftData(sdv, *dsc_gameType, lastSchematicSelectedForCategory);
                    if (pop && !dsc_toSelect)
                        dsc_toSelect = pop;

                    dsc_tree->AddChild(dsc_gameType);
                }
            }
        }
    }

    tree->setDataSourceContainer(dsc_tree, true);
    if (dsc_tree)
        dsc_tree->Detach(nullptr);

    tree->setAllRowsExpanded(true);

    if (dsc_toSelect)
    {
        int row = 0;
        if (tree->findDataNodeByDataSource(*dsc_toSelect, row))
            tree->selectRow(row);
    }
    else
        tree->selectRow(1);

    tree->scrollToRow(tree->getLastSelectedRow());

    updateInfo();
}

// shows the selected schematic's object in the info view and remembers the selection of its category
void SwgCuiCraftDraft::updateInfo()
{
    CraftTreeView *const tree = treeFace();
    const UIDataSourceContainer *const dsc = tree ? tree->getDataSourceContainerAtRow(tree->getLastSelectedRow()) : nullptr;

    int index = -1;
    if (dsc && dsc->GetPropertyInteger(s_propIndex, index))
    {
        long serverCrc = 0;
        long sharedCrc = 0;
        dsc->GetPropertyLong(s_propCrcServer, serverCrc);
        dsc->GetPropertyLong(s_propCrcShared, sharedCrc);
        const std::pair<uint32_t, uint32_t> draftCrc(static_cast<uint32_t>(serverCrc), static_cast<uint32_t>(sharedCrc));

        const DraftSchematicInfo *const info = DraftSchematicManager::findDraftSchematic(draftCrc);

        (*m_lastSchematicSelectedCrcs)[m_selectedCategory] = draftCrc.first;

        if (!info)
            Warning("SwgCuiCraftDraft selected draft that player doesn't have [%lu]", static_cast<unsigned long>(draftCrc.first));
        else
        {
            ClientObject *const obj = info->getClientObject();
            if (m_info)
                CraftingHost::get().infoSetObject(*m_info, obj, false);
        }
    }
    else if (m_info)
        CraftingHost::get().infoSetObject(*m_info, nullptr, false);
}

// the "next" button: asks for the slots of the selected schematic
void SwgCuiCraftDraft::ok(bool fromTree)
{
    CraftTreeView *const tree = treeFace();
    const UIDataSourceContainer *const dsc = tree ? tree->getDataSourceContainerAtRow(tree->getLastSelectedRow()) : nullptr;

    int index = -1;
    if (dsc && dsc->GetPropertyInteger(s_propIndex, index))
    {
        CraftingHost::get().requestDraftSlots(index);
    }
    else if (!fromTree)
        CuiMessageBox::createInfoBox(CuiStringIdsCraft::err_no_draft_schematic_selected().localize());
}

// one row per schematic of the game object type, sorted by the displayed name (equal names keep the insertion order)
UIDataSourceContainer *SwgCuiCraftDraft::populateGameTypeDraftData(const SchematicDataVector &sdv, UIDataSourceContainer &dsc_gameType, uint32_t match_crc)
{
    typedef std::multimap<Unicode::String, UIDataSourceContainer *> AlphabetizedDraftData;
    AlphabetizedDraftData add;

    UIDataSourceContainer *retval = nullptr;

    for (SchematicDataVector::const_iterator dit = sdv.begin(); dit != sdv.end(); ++dit)
    {
        const InternalSchematicData &internalSchematicData = *dit;

        UIDataSourceContainer *const dsc_draft = new UIDataSourceContainer;
        dsc_draft->SetName(ObjectTemplateList::lookUp(internalSchematicData.crc.second).text);
        dsc_draft->SetPropertyLong(s_propCrcServer, static_cast<long>(internalSchematicData.crc.first));
        dsc_draft->SetPropertyLong(s_propCrcShared, static_cast<long>(internalSchematicData.crc.second));
        dsc_draft->SetProperty(s_propLocalText, internalSchematicData.displayName);
        dsc_draft->SetPropertyInteger(s_propIndex, internalSchematicData.index);

        add.insert(std::make_pair(internalSchematicData.displayName, dsc_draft));

        if (match_crc == internalSchematicData.crc.first)
            retval = dsc_draft;
    }

    for (AlphabetizedDraftData::const_iterator ait = add.begin(); ait != add.end(); ++ait)
        dsc_gameType.AddChild(ait->second);

    return retval;
}
