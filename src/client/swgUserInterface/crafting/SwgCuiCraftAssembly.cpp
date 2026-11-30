// SwgCuiCraftAssembly.cpp -- see SwgCuiCraftAssembly.h.
#include "SwgCuiCraftAssembly.h"

#include "Callback.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "Container.h"
#include "CraftMessages.h"
#include "CraftSlotMatch.h"
#include "CraftingHost.h"
#include "CraftingStringIds.h"
#include "CreatureObject.h"
#include "CuiIconManagerCallback.h"
#include "CuiIconViewer.h"
#include "CuiInventoryManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsCraft.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "FactoryObject.h"
#include "GameObjectTypes.h"
#include "InventoryHost.h"
#include "LocalizationManager.h"
#include "ManufactureSchematicObject.h"
#include "ObjectAttributeManager.h"
#include "ObjectTemplate.h"
#include "Random.h"
#include "ResourceContainerObject.h"
#include "ResourceIconManager.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiCraftAssemblyDialogOption.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiProviderHost.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>

const char *const SwgCuiCraftAssembly::MediatorName = "WS_CraftAssembly";
const char *const SwgCuiCraftAssembly::PagePath = "/Craft.Assembly";
const char *const SwgCuiCraftAssembly::BaseName = "SwgCuiCraftAssembly";

namespace
{
    CuiIconViewer *iconViewer(UIWidget *widget) { return dynamic_cast<CuiIconViewer *>(widget); }
    const CuiIconViewer *iconViewer(const UIWidget *widget) { return dynamic_cast<const CuiIconViewer *>(widget); }
    CraftObjectViewer *craftViewer(UIWidget *widget) { return dynamic_cast<CraftObjectViewer *>(widget); }
    InventoryObjectViewer *objectViewer(UIWidget *widget) { return dynamic_cast<InventoryObjectViewer *>(widget); }

    const UIColor &color(const UIColor &c) { return c; }

    // the page widgets of a slot are CuiWidget3dObjectListViewer instances; a widget that is not one is reported once and skipped
    void noViewer()
    {
        CraftingHost::unimplemented("SwgCuiCraftAssembly: a slot / ingredient viewer widget is not a CuiWidget3dObjectListViewer");
    }

    void viewerSetObject(UIWidget *widget, Object *object)
    {
        if (CraftObjectViewer *const viewer = craftViewer(widget))
            viewer->setObject(object);
        else
            noViewer();
    }

    void viewerClearObjects(UIWidget *widget)
    {
        if (InventoryObjectViewer *const viewer = objectViewer(widget))
            viewer->clearObjects();
        else
            noViewer();
    }

    void viewerSetText(UIWidget *widget, const Unicode::String &text)   // viewer, TOT_topRight, text, white
    {
        if (CuiIconViewer *const viewer = iconViewer(widget))
            viewer->setText(CuiIconViewer::TOT_topRight, text, UIColor::white);
        else
            noViewer();
    }

    // UIText::Clear: the localized text of a pre localized text, else the source text
    void clearText(UIText &text)
    {
        if ((text.GetFlags() & UIText::F_PreLocalized) != 0)
            text.SetLocalText(Unicode::String());
        else
            text.SetText(Unicode::String());
    }

    // the number of ingredients (components) or the quantity (resources) in a slot, for the option the slot is filled with
    int ingredientCount(const Crafting::IngredientSlot &ingredient, Crafting::IngredientType type)
    {
        int count = 0;
        if (type == Crafting::IT_template || type == Crafting::IT_templateGeneric || type == Crafting::IT_schematic || type == Crafting::IT_schematicGeneric)
            count = static_cast<int>(ingredient.ingredients.size());
        else if (type == Crafting::IT_resourceType || type == Crafting::IT_resourceClass)
        {
            for (Crafting::Ingredients::const_iterator it = ingredient.ingredients.begin(); it != ingredient.ingredients.end(); ++it)
                count += (*it)->count;
        }
        return count;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiCraftAssembly::ContainerFilter / IconCallback / ProviderFilter

class SwgCuiCraftAssembly::ContainerFilter : public SwgCuiInventoryContainerFilter
{
public:
    class IconCallback : public CuiIconManagerCallback
    {
    public:
        IconCallback() : m_assembly(nullptr) {}
        virtual ~IconCallback() {}

        // appends the "which slots take this object" list to the tooltip
        virtual void overrideTooltip(const ClientObject &obj, Unicode::String &str) const
        {
            Unicode::String suffix;
            SwgCuiCraftAssembly::createObjectTooltipString(obj, suffix);
            if (!suffix.empty())
            {
                str.push_back('\n');
                str.append(suffix);
            }
        }

        virtual bool overrideDoubleClick(const UIWidget &viewer) const { return m_assembly->overrideDoubleClick(viewer); }

        SwgCuiCraftAssembly *m_assembly;   // +4
    };

    ContainerFilter() : SwgCuiInventoryContainerFilter(new IconCallback) {}
    virtual ~ContainerFilter()
    {
        delete iconCallback;
        iconCallback = nullptr;
    }

    virtual bool overrideMessage(const UIWidget *, const UIMessage &) const { return false; }
};

class SwgCuiCraftAssembly::ProviderFilter : public SwgCuiContainerProviderFilter
{
public:
    ProviderFilter() : m_assembly(nullptr) {}
    virtual ~ProviderFilter() {}

    // with the filter box checked an object is shown when it fits a slot (or, for a container, when it holds something that does)
    virtual bool showObject(const ClientObject &obj) const
    {
        if (!m_assembly->m_checkFilter->IsChecked())
            return true;

        const int type = obj.getGameObjectType();
        if (type == GameObjectTypes::GOT_misc_container || type == GameObjectTypes::GOT_misc_container_wearable)
        {
            // show a container if it contains anything we can use
            const Container *const container = SwgCuiContainerInterface::getContainer(obj);
            if (container)
            {
                for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
                {
                    const CachedNetworkId item(*i);
                    const ClientObject *const contained = dynamic_cast<const ClientObject *>(item.getObject());
                    if (contained && showObject(*contained))
                        return true;
                }
                return false;
            }
        }

        std::vector<int> validOptions;
        const int numSlots = static_cast<int>(CraftingHost::get().getSlots().size());
        for (int i = 0; i < numSlots; ++i)
        {
            validOptions.clear();
            if (CraftSlotMatch::getValidSlotOptions(obj, i, validOptions) && !validOptions.empty())
                return true;
        }
        return false;
    }

    SwgCuiCraftAssembly *m_assembly;   // +4
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiCraftAssembly::SwgCuiCraftAssembly(UIPage &page)
: CuiMediator(BaseName, page),
  UIEventCallback(),
  m_textSlots(new TextVector),
  m_textLoadingSlots(new TextVector),
  m_viewerSlots(new ViewerVector),
  m_iconSlots(new IconVector),
  m_qualityBarSlots(new QualityBarVector),
  m_maxNumSlots(0),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_textDesc(nullptr),
  m_textComplexity(nullptr),
  m_textSchematic(nullptr),
  m_containerHopper(nullptr),
  m_containerInventory(nullptr),
  m_hopperInfo(nullptr),
  m_viewer(nullptr),
  m_selectedSlot(-1),
  m_hoverSlot(-1),
  m_selectedTarget(),
  m_hoverTarget(),
  m_callback(new MessageDispatch::Callback),
  m_colorRequiredFilled(),
  m_colorRequiredEmpty(),
  m_colorOptionalFilled(),
  m_colorOptionalEmpty(),
  m_colorRequiredEmptyInvalid(),
  m_colorOptionalEmptyInvalid(),
  m_dialogOption(nullptr),
  m_containerFilter(new ContainerFilter),
  m_providerFilter(new ProviderFilter),
  m_dummyObject(nullptr),
  m_transitionForward(false),
  m_overrideShaderName(),
  m_pageUnloadHopper(nullptr),
  m_pageUnloadInventory(nullptr),
  m_iconSlotInvalid(nullptr),
  m_iconSlotValid(nullptr),
  m_iconSlotValidBlocked(nullptr),
  m_iconColorInvalid(UIColor::red),
  m_iconColorValid(UIColor::green),
  m_iconColorValidBlocked(UIColor::yellow),
  m_containerProviderInventory(new SwgCuiContainerProviderDefault),
  m_containerProviderHopper(new SwgCuiContainerProviderDefault),
  m_tabs(nullptr),
  m_checkFilter(nullptr),
  m_volumeSlots(nullptr),
  m_currentDraftSchematic(0, 0)
{
    static_cast<ContainerFilter::IconCallback *>(m_containerFilter->iconCallback)->m_assembly = this;
    m_providerFilter->m_assembly = this;
    m_containerProviderInventory->setFilter(m_providerFilter);
    m_containerProviderHopper->setFilter(m_providerFilter);

    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIText, m_textDesc, "textDesc", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUICheckbox, m_checkFilter, "checkFilter", false);

    m_textDesc->SetPreLocalized(true);

    getCodeDataObject(TUIText, m_textSchematic, "textSchematic", false);
    getCodeDataObject(TUIText, m_textComplexity, "textComplexity", false);

    m_textComplexity->SetPreLocalized(true);
    m_textSchematic->SetPreLocalized(true);
    m_checkFilter->SetChecked(true, true);

    getCodeDataObject(TUIPage, m_pageUnloadHopper, "pageUnloadHopper", false);
    getCodeDataObject(TUIPage, m_pageUnloadInventory, "pageUnloadInventory", false);

    const UIBaseObject *const codeData = getCodeData();
    codeData->GetPropertyColor(UILowerString("colorReqEmpty"), m_colorRequiredEmpty);
    codeData->GetPropertyColor(UILowerString("colorOptEmpty"), m_colorOptionalEmpty);
    codeData->GetPropertyColor(UILowerString("colorReqEmptyInvalid"), m_colorRequiredEmptyInvalid);
    codeData->GetPropertyColor(UILowerString("colorOptEmptyInvalid"), m_colorOptionalEmptyInvalid);
    codeData->GetPropertyNarrow(UILowerString("overrideShader"), m_overrideShaderName);

    {
        UIPage *infoPage = nullptr;
        getCodeDataObject(TUIPage, infoPage, "hopperInfo", false);
        m_hopperInfo = CraftingHost::get().createInfoMediator(*infoPage, false);   // new SwgCuiInventoryInfo(page, 0)
        if (m_hopperInfo)
            m_hopperInfo->fetch();

        {
            UIPage *containerPage = nullptr;
            getCodeDataObject(TUIPage, containerPage, "containerInventory", false);
            m_containerInventory = new SwgCuiInventoryContainer(*containerPage, SwgCuiInventoryContainer::T_craftIngredients);
            m_containerInventory->fetch();
            m_containerInventory->setContainerProvider(m_containerProviderInventory);
        }

        {
            UIPage *containerPage = nullptr;
            getCodeDataObject(TUIPage, containerPage, "containerHopper", false);
            m_containerHopper = new SwgCuiInventoryContainer(*containerPage, SwgCuiInventoryContainer::T_craftIngredients);
            m_containerHopper->fetch();
            m_containerHopper->setContainerProvider(m_containerProviderHopper);
        }

        // connect the info mediator to selection changes in the container mediators
        if (m_hopperInfo)
        {
            CraftingHost::get().infoConnectSelection(*m_hopperInfo, m_containerHopper->getTransceiverSelection());
            CraftingHost::get().infoConnectSelection(*m_hopperInfo, m_containerInventory->getTransceiverSelection());
        }
    }

    {
        UIPage *dialog = nullptr;
        getCodeDataObject(TUIPage, dialog, "dialogOption", false);
        m_dialogOption = new SwgCuiCraftAssemblyDialogOption(*dialog);
        m_dialogOption->fetch();
    }

    {
        getCodeDataObject(TUIWidget, m_viewer, "viewer", false);
        m_viewer->SetLocalTooltip(CraftingStringIds::tooltip_viewer_3d_controls().localize());
        if (CuiIconViewer *const viewer = iconViewer(m_viewer))
        {
            viewer->setAutoZoomOutOnly(false);
            viewer->setCameraLodBias(3.0f);
            viewer->setCameraLodBiasOverride(true);
        }
        else
            noViewer();
        if (CraftObjectViewer *const viewer = craftViewer(m_viewer))
        {
            viewer->setCameraZoomInWhileTurn(false);
            if (!m_overrideShaderName.empty())
                viewer->setUseOverrideShader(m_overrideShaderName, true);
        }
    }

    getCodeDataObject(TUIVolumePage, m_volumeSlots, "volumeSlots", false);

    {
        const UIBaseObject::UIObjectList &slotChildren = m_volumeSlots->GetChildrenRef();
        m_viewerSlots->reserve(10);
        m_textSlots->reserve(10);
        m_textLoadingSlots->reserve(10);
        m_iconSlots->reserve(10);
        m_qualityBarSlots->reserve(10);

        static const UILowerString prop_text("text");
        static const UILowerString prop_viewer("viewer");
        static const UILowerString prop_textLoading("textLoading");
        static const UILowerString prop_qualityBar("qualityBar");

        for (UIBaseObject::UIObjectList::const_iterator it = slotChildren.begin(); it != slotChildren.end(); ++it)
        {
            UIPage *const slotPage = dynamic_cast<UIPage *>(*it);
            if (!slotPage)
                continue;

            const UIData *const slotCodeData = dynamic_cast<UIData *>(slotPage->GetChild("CodeData"));
            if (!slotCodeData)
            {
                Warning("SwgCuiCraftAssembly slot page [%s] has no CodeData", slotPage->GetName().c_str());
                continue;
            }

            std::string path_text, path_viewer, path_textLoading, path_qualityBar;
            slotCodeData->GetPropertyNarrow(prop_text, path_text);
            slotCodeData->GetPropertyNarrow(prop_viewer, path_viewer);
            slotCodeData->GetPropertyNarrow(prop_textLoading, path_textLoading);
            slotCodeData->GetPropertyNarrow(prop_qualityBar, path_qualityBar);

            UIWidget *const viewer = dynamic_cast<UIWidget *>(slotPage->GetObjectFromPath(path_viewer.c_str(), TUIWidget));
            UIText *const text = dynamic_cast<UIText *>(slotPage->GetObjectFromPath(path_text.c_str(), TUIText));
            UIText *const textLoading = dynamic_cast<UIText *>(slotPage->GetObjectFromPath(path_textLoading.c_str(), TUIText));
            UIPage *const qualityBar = dynamic_cast<UIPage *>(slotPage->GetObjectFromPath(path_qualityBar.c_str(), TUIPage));

            if (!viewer || !text || !textLoading)
            {
                Warning("SwgCuiCraftAssembly slot page [%s] is missing a viewer, text or textLoading widget", slotPage->GetName().c_str());
                continue;
            }

            m_colorOptionalFilled = m_colorRequiredFilled = viewer->GetBackgroundTint();

            if (CuiIconViewer *const iconView = iconViewer(viewer))
            {
                iconView->setCameraLookAtCenter(true);
                iconView->setPaused(false);
                iconView->setCameraForceTarget(true);
            }
            else
                noViewer();

            text->SetPreLocalized(true);
            textLoading->SetPreLocalized(true);

            m_viewerSlots->push_back(viewer);
            m_textSlots->push_back(text);
            m_textLoadingSlots->push_back(textLoading);
            m_iconSlots->push_back(nullptr);
            m_qualityBarSlots->push_back(qualityBar);
        }
    }

    m_maxNumSlots = static_cast<int>(m_viewerSlots->size());

    m_containerHopper->setFilter(m_containerFilter);
    m_containerInventory->setFilter(m_containerFilter);

    m_dummyObject = dynamic_cast<ClientObject *>(CraftingHost::get().createObject("object/resource_container/shared_simple.iff"));
    if (!m_dummyObject)
        Warning("no dummy");

    registerMediatorObject(*m_tabs, true);
    registerMediatorObject(*m_buttonBack, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_pageUnloadInventory, true);
    registerMediatorObject(*m_pageUnloadHopper, true);
    registerMediatorObject(*m_checkFilter, true);

    setState(MS_closeable);

    m_callback->connect(*this, &SwgCuiCraftAssembly::onAttributesChanged, static_cast<ObjectAttributeManager::Messages::AttributesChanged *>(nullptr));
}

SwgCuiCraftAssembly::~SwgCuiCraftAssembly()
{
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onAttributesChanged, static_cast<ObjectAttributeManager::Messages::AttributesChanged *>(nullptr));

    delete m_dummyObject;
    m_dummyObject = nullptr;

    if (m_containerHopper)
        m_containerHopper->setFilter(nullptr);
    if (m_containerInventory)
        m_containerInventory->setFilter(nullptr);

    delete m_containerFilter;
    m_containerFilter = nullptr;

    delete m_providerFilter;
    m_providerFilter = nullptr;

    m_dialogOption->release();
    m_dialogOption = nullptr;

    delete m_callback;
    m_callback = nullptr;

    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_textDesc = nullptr;
    m_textComplexity = nullptr;
    m_textSchematic = nullptr;

    if (ManufactureSchematicObject *const manf = CraftingHost::get().getManufactureSchematic())
    {
        if (CraftObjectViewer *const viewer = craftViewer(m_viewer))
            viewer->removeObject(*manf);
    }
    m_viewer = nullptr;

    delete m_viewerSlots;
    m_viewerSlots = nullptr;
    delete m_textSlots;
    m_textSlots = nullptr;
    delete m_textLoadingSlots;
    m_textLoadingSlots = nullptr;
    delete m_iconSlots;
    m_iconSlots = nullptr;
    delete m_qualityBarSlots;
    m_qualityBarSlots = nullptr;

    if (m_hopperInfo)
    {
        if (m_containerInventory)
            CraftingHost::get().infoDisconnectSelection(*m_hopperInfo, m_containerInventory->getTransceiverSelection());
        if (m_containerHopper)
            CraftingHost::get().infoDisconnectSelection(*m_hopperInfo, m_containerHopper->getTransceiverSelection());
        m_hopperInfo->release();
        m_hopperInfo = nullptr;
    }

    if (m_containerHopper)
    {
        m_containerHopper->release();
        m_containerHopper = nullptr;
    }
    if (m_containerInventory)
    {
        m_containerInventory->release();
        m_containerInventory = nullptr;
    }

    delete m_containerProviderInventory;
    m_containerProviderInventory = nullptr;
    delete m_containerProviderHopper;
    m_containerProviderHopper = nullptr;
}

SwgCuiContainerProviderFilter *SwgCuiCraftAssembly::getProviderFilter() const { return m_providerFilter; }
SwgCuiInventoryContainerFilter *SwgCuiCraftAssembly::getContainerFilter() const { return m_containerFilter; }

UIText *SwgCuiCraftAssembly::getSlotText(int index) const
{
    return index >= 0 && index < static_cast<int>(m_textSlots->size()) ? (*m_textSlots)[static_cast<size_t>(index)] : nullptr;
}

UIText *SwgCuiCraftAssembly::getSlotTextLoading(int index) const
{
    return index >= 0 && index < static_cast<int>(m_textLoadingSlots->size()) ? (*m_textLoadingSlots)[static_cast<size_t>(index)] : nullptr;
}

UIPage *SwgCuiCraftAssembly::getSlotQualityBar(int index) const
{
    return index >= 0 && index < static_cast<int>(m_qualityBarSlots->size()) ? (*m_qualityBarSlots)[static_cast<size_t>(index)] : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiCraftAssembly::performActivate()
{
    CraftingHost &host = CraftingHost::get();

    if (!host.isCrafting())
    {
        closeNextFrame();
        return;
    }

    CuiManager::requestPointer(true);

    m_selectedSlot = -1;
    m_hoverSlot = -1;

    m_buttonNext->SetEnabled(true);

    ClientObject *const proto = host.getSchematicPrototype();

    {
        const std::vector<DraftSlot> &slots = host.getSlots();
        const int numSlots = static_cast<int>(slots.size());

        if (numSlots > m_maxNumSlots)
            Warning("Draft Schematic for [%s] specifies %d slots. %d is the current max",
                    proto ? Unicode::wideToNarrow(proto->getLocalizedName()).c_str() : "<none>", numSlots, m_maxNumSlots);

        for (int i = 0; i < m_maxNumSlots; ++i)
        {
            UIWidget *const viewer = (*m_viewerSlots)[static_cast<size_t>(i)];
            UIText *const text = (*m_textSlots)[static_cast<size_t>(i)];
            UIText *const textLoading = (*m_textLoadingSlots)[static_cast<size_t>(i)];
            UIImage *const icon = (*m_iconSlots)[static_cast<size_t>(i)];

            const bool valid = i < numSlots;

            viewer->SetVisible(valid);
            viewer->SetEnabled(valid);

            if (icon)
            {
                icon->SetVisible(valid);
                icon->SetEnabled(false);
            }

            if (valid)
                viewer->SetName(slots[static_cast<size_t>(i)].name.getDebugString());

            text->SetVisible(valid);
            text->SetName(viewer->GetName());
            textLoading->SetName(viewer->GetName());

            updateQualityBar(i);
        }
    }

    if (proto && proto->getAppearance())
    {
        if (CuiIconViewer *const iconView = iconViewer(m_viewer))
        {
            iconView->setAlterObjects(false);
            iconView->addObject(*proto);
            iconView->setRotateSpeed(1.0f);
            iconView->setCameraForceTarget(true);
        }
        else
            noViewer();
        if (CraftObjectViewer *const craftView = craftViewer(m_viewer))
            craftView->recomputeZoom();
        if (CuiIconViewer *const iconView = iconViewer(m_viewer))
            iconView->setCameraForceTarget(false);
    }

    if (m_hopperInfo)
        m_hopperInfo->activate();

    for (ViewerVector::iterator it = m_viewerSlots->begin(); it != m_viewerSlots->end(); ++it)
        (*it)->AddCallback(this);

    UIDataSource *const tab_ds = m_tabs->GetDataSource();

    ClientObject *const hopperInput = host.getCraftingStationHopperInput();

    if (!hopperInput)
    {
        if (tab_ds && tab_ds->GetChildCount() == 2)
        {
            UIData *const data = tab_ds->GetChildByPosition(1);
            if (data)
                tab_ds->RemoveChild(data);
        }
        m_containerHopper->deactivate();
    }
    else
    {
        CuiInventoryManager::requestItemOpen(*hopperInput, std::string(), 0, 0, false, true);

        if (tab_ds && tab_ds->GetChildCount() == 1)
        {
            UIData *const data = new UIData;
            data->SetProperty(UITabbedPane::DataProperties::DATA_NAME, CuiStringIdsCraft::tab_hop().localize());
            tab_ds->AddChild(data);
        }
        m_containerHopper->activate();
    }

    m_containerHopper->setContainerObject(hopperInput, std::string());

    m_tabs->SetActiveTab(0);
    OnTabbedPaneChanged(m_tabs);

    m_containerProviderInventory->setContentDirty(true);
    m_containerProviderHopper->setContentDirty(true);

    resetSlots();
    enableSlots();

    CreatureObject *const player = dynamic_cast<CreatureObject *>(SwgCuiProviderHost::get().getClientPlayer());
    if (player)
    {
        ClientObject *const inventory = player->getInventory();
        if (inventory)
            m_containerInventory->setContainerObject(inventory, std::string());
    }

    m_callback->connect(*this, &SwgCuiCraftAssembly::onStageChange, static_cast<CraftMessages::StageChange *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onManufactureSchematicChange, static_cast<CraftMessages::ManufactureSchematicChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onSlotTransferStatusChanged, static_cast<CraftMessages::SlotTransferStatusChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onComplexityChange, static_cast<ClientObject::Messages::ComplexityChange *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onAssembling, static_cast<CraftMessages::Assembling *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftAssembly::onDoneAssembling, static_cast<CraftMessages::DoneAssembling *>(nullptr));
    m_callback->connect(m_containerInventory->getTransceiverSelection(), *this, &SwgCuiCraftAssembly::onSelectionChanged);
    m_callback->connect(m_containerHopper->getTransceiverSelection(), *this, &SwgCuiCraftAssembly::onSelectionChanged);

    if (CuiIconViewer *const iconView = iconViewer(m_viewer))
        iconView->setPaused(false);

    checkSizes();
}

void SwgCuiCraftAssembly::performDeactivate()
{
    CuiManager::requestPointer(false);

    if (CuiIconViewer *const iconView = iconViewer(m_viewer))
        iconView->setPaused(true);

    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onStageChange, static_cast<CraftMessages::StageChange *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onComplexityChange, static_cast<ClientObject::Messages::ComplexityChange *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onManufactureSchematicChange, static_cast<CraftMessages::ManufactureSchematicChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onSlotTransferStatusChanged, static_cast<CraftMessages::SlotTransferStatusChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onAssembling, static_cast<CraftMessages::Assembling *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftAssembly::onDoneAssembling, static_cast<CraftMessages::DoneAssembling *>(nullptr));
    m_callback->disconnect(m_containerInventory->getTransceiverSelection(), *this, &SwgCuiCraftAssembly::onSelectionChanged);
    m_callback->disconnect(m_containerHopper->getTransceiverSelection(), *this, &SwgCuiCraftAssembly::onSelectionChanged);

    if (m_hopperInfo)
        m_hopperInfo->deactivate();

    if (m_containerInventory->isActive())
        m_containerHopper->setViewType(m_containerInventory->getViewType());
    else
        m_containerInventory->setViewType(m_containerHopper->getViewType());

    m_containerHopper->deactivate();
    m_containerInventory->deactivate();

    if (m_containerInventory && m_containerInventory->getVolumePage())
        m_containerInventory->getVolumePage()->volumePage().RemoveCallback(this);
    if (m_containerHopper && m_containerHopper->getVolumePage())
        m_containerHopper->getVolumePage()->volumePage().RemoveCallback(this);

    for (ViewerVector::iterator it = m_viewerSlots->begin(); it != m_viewerSlots->end(); ++it)
        (*it)->RemoveCallback(this);

    if (ClientObject *const proto = CraftingHost::get().getSchematicPrototype())
    {
        if (CraftObjectViewer *const craftView = craftViewer(m_viewer))
            craftView->removeObject(*proto);
    }
}

void SwgCuiCraftAssembly::OnButtonPressed(UIWidget *context)
{
    CraftingHost &host = CraftingHost::get();

    if (context == m_buttonBack)
    {
        const ClientObject *const craftingTool = host.getCraftingTool();
        host.stopCrafting(true, false);
        deactivate();

        if (craftingTool)
            host.startCrafting(craftingTool->getNetworkId());
        else
            Warning("No tool");
    }
    else if (context == m_buttonNext)
    {
        host.assemble(false);
    }
}

bool SwgCuiCraftAssembly::close()
{
    CraftingHost::get().stopCrafting(true, false);
    deactivate();
    return false;
}

bool SwgCuiCraftAssembly::OnMessage(UIWidget *context, const UIMessage &msg)
{
    CraftingHost &host = CraftingHost::get();

    if (msg.Type == UIMessage::DragOver)
    {
        if (msg.DragSource == context)
        {
            context->SetDropFlagOk(false);
            return true;
        }

        context->SetDropFlagOk(true);

        InventoryVolumePage *const hopperVolume = m_containerHopper->getVolumePage();
        InventoryVolumePage *const inventoryVolume = m_containerInventory->getVolumePage();
        if (hopperVolume && &hopperVolume->volumePage() == context)
        {
        }
        else if (inventoryVolume && &inventoryVolume->volumePage() == context)
        {
        }
        else if (findSlotViewer(context))
        {
            // the original resolves the dragged object here and does nothing with it
            if (CuiIconViewer *const dragViewer = dynamic_cast<CuiIconViewer *>(msg.DragTarget))
                (void)dynamic_cast<ClientObject *>(dragViewer->getLastObject());
        }
    }
    else if (msg.Type == UIMessage::DragStart)
    {
        if (msg.DragSource != context)
            return false;

        CuiIconViewer *const dragViewer = dynamic_cast<CuiIconViewer *>(msg.DragObject);
        if (dragViewer)
        {
            const bool fromSlot = findSlotViewer(&dragViewer->widget()) != nullptr;

            Object *const obj = dragViewer->getLastObject();
            ClientObject *const clientObj = dynamic_cast<ClientObject *>(obj);
            if (obj)
            {
                if (!fromSlot)
                {
                    updateIconState(clientObj, false, true);
                    m_pageUnloadHopper->SetEnabled(false);
                    m_pageUnloadInventory->SetEnabled(false);
                }
                else
                {
                    updateIconState(nullptr, false, false);

                    const int numSlots = static_cast<int>(host.getSlots().size());
                    for (int i = 0; i < numSlots; ++i)
                    {
                        UIWidget *const viewer = findSlotViewer(i);
                        if (!viewer)
                            continue;
                        viewer->SetEnabled(false);
                        viewer->SetActivated(false);
                    }

                    m_pageUnloadHopper->SetEnabled(true);
                    m_pageUnloadInventory->SetEnabled(true);
                }
                if (m_hopperInfo)
                    m_hopperInfo->getPage().SetEnabled(!fromSlot);
            }
        }
    }
    else if (msg.Type == UIMessage::DragCancel)
    {
        enableSlots();
        updateIconState((m_containerInventory->isActive() ? m_containerInventory : m_containerHopper)->getLastSelection(), true, false);
    }
    else if (msg.Type == UIMessage::DragEnd)
    {
        if (msg.DragSource == context)
            return false;

        enableSlots();
        updateIconState((m_containerInventory->isActive() ? m_containerInventory : m_containerHopper)->getLastSelection(), true, false);

        if (context == m_pageUnloadHopper || context == m_pageUnloadInventory)
        {
            // dropping back into the input hopper (its own container) or the inventory (its own container)
            UIWidget *const oldSlotViewer = findSlotViewer(msg.DragSource);
            if (oldSlotViewer)
            {
                CuiIconViewer *const oldViewer = iconViewer(oldSlotViewer);
                if (oldViewer && oldViewer->getLastObject())
                {
                    if (host.isSinglePlayer())
                        viewerClearObjects(oldSlotViewer);

                    const int slotIndex = findSlotViewerIndex(oldSlotViewer);
                    const ClientObject *const containerObject = (context == m_pageUnloadHopper ? m_containerHopper : m_containerInventory)->getContainerObject();
                    if (containerObject)
                        host.removeFromSlot(slotIndex, containerObject->getNetworkId());
                    else
                        host.removeFromSlot(slotIndex, NetworkId::cms_invalid);
                    return false;
                }
            }
        }
        else
        {
            // dropping an item onto a schematic slot
            UIWidget *const slotViewer = findSlotViewer(context);
            if (slotViewer)
            {
                CuiIconViewer *const dragViewer = dynamic_cast<CuiIconViewer *>(msg.DragObject);
                if (dragViewer)
                {
                    ClientObject *const obj = dynamic_cast<ClientObject *>(dragViewer->getLastObject());
                    if (obj)
                    {
                        if (host.isSinglePlayer())
                        {
                            viewerSetObject(slotViewer, obj);
                            if (UIWidget *const oldSlotViewer = findSlotViewer(msg.DragSource))
                                viewerClearObjects(oldSlotViewer);
                        }

                        const int slotIndex = findSlotViewerIndex(slotViewer);
                        m_dialogOption->activate();
                        m_dialogOption->setSlot(*obj, slotIndex, -1);
                        return false;
                    }
                }
            }
        }
    }
    else if (msg.Type == UIMessage::LeftMouseUp)
    {
        findSlotViewer(context);   // nothing is done with the slot viewer
    }
    else if (msg.Type == UIMessage::MouseMove || msg.Type == UIMessage::MouseEnter)
    {
        if (UIWidget *const slotViewer = findSlotViewer(context))
            hoverSlot(slotViewer);
    }
    else if (msg.Type == UIMessage::MouseExit)
    {
        if (findSlotViewer(context))
            hoverSlot(nullptr);
    }
    else if (msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(context);
        if (viewer)
        {
            const bool fromSlot = findSlotViewer(&viewer->widget()) != nullptr;

            // remove from slot
            if (!fromSlot)
                return true;

            ManufactureSchematicObject *const manf = host.getManufactureSchematic();
            if (!manf)
                return true;

            const ClientObject *const containerObject = getActiveContainer()->getContainerObject();
            if (containerObject)
            {
                const int slotIndex = findSlotViewerIndex(&viewer->widget());

                // the slot is already processing a transfer
                if (host.getSlotTransferStatus(slotIndex))
                    return true;

                const DraftSlot *const slot = host.getSlot(slotIndex);
                if (slot)
                {
                    Crafting::IngredientSlot ingredient;
                    if (manf->getIngredient(slot->name, ingredient) && ingredient.ingredientType != Crafting::IT_invalid && !ingredient.ingredients.empty())
                    {
                        host.removeFromSlot(slotIndex, containerObject->getNetworkId());
                        return false;
                    }
                }
            }
        }
    }

    return true;
}

bool SwgCuiCraftAssembly::overrideDoubleClick(const UIWidget &viewerWidget)
{
    const CuiIconViewer *const viewer = iconViewer(&viewerWidget);
    if (!viewer)
        return false;

    const bool fromSlot = findSlotViewer(&viewerWidget) != nullptr;
    if (fromSlot)
        return false;

    // put into a slot if one is available
    ClientObject *const obj = dynamic_cast<ClientObject *>(viewer->getLastObject());
    if (!obj)
        return false;

    // a container is opened instead
    const int type = obj->getGameObjectType();
    if (type == GameObjectTypes::GOT_misc_container || type == GameObjectTypes::GOT_misc_container_wearable)
    {
        m_containerInventory->setContainerObject(obj, std::string());
        return true;
    }

    CraftingHost &host = CraftingHost::get();
    int slotContents = 0;
    int slotMaxContents = 0;
    int optionIndex = 0;

    const int numSlots = (std::min)(m_maxNumSlots, static_cast<int>(host.getSlots().size()));
    for (int i = 0; i < numSlots; ++i)
    {
        // the slot is already processing a transfer
        if (host.getSlotTransferStatus(i))
            continue;

        if (objectCanGoInSlot(*obj, i, slotContents, slotMaxContents, optionIndex))
        {
            if (optionIndex < 0 || slotContents < slotMaxContents)
            {
                m_dialogOption->activate();
                m_dialogOption->setSlot(*obj, i, optionIndex);
                return true;
            }
        }
    }

    return true;   // no sound buzzer in this build
}

UIWidget *SwgCuiCraftAssembly::findSlotViewer(const UIWidget *context)
{
    for (ViewerVector::iterator it = m_viewerSlots->begin(); it != m_viewerSlots->end(); ++it)
        if (*it == context)
            return *it;
    return nullptr;
}

int SwgCuiCraftAssembly::findSlotViewerIndex(const UIWidget *context)
{
    for (size_t i = 0; i < m_viewerSlots->size(); ++i)
        if ((*m_viewerSlots)[i] == context)
            return static_cast<int>(i);
    return -1;
}

UIWidget *SwgCuiCraftAssembly::findSlotViewer(int index)
{
    if (index < 0 || index >= static_cast<int>(m_viewerSlots->size()))
        return nullptr;
    return (*m_viewerSlots)[static_cast<size_t>(index)];
}

void SwgCuiCraftAssembly::hoverSlot(UIWidget *slotViewer)
{
    const int slotNum = findSlotViewerIndex(slotViewer);

    if (slotNum != m_hoverSlot)
    {
        if (slotNum == m_selectedSlot)
            m_hoverSlot = -1;
        else
        {
            m_hoverSlot = slotNum;
            m_hoverTarget = findSlotPosition_o(m_hoverSlot);
        }
    }
}

// three random numbers (y, x, z order) scaled by 0.02 / 2^31.  For each one the integer is
// loaded exactly (not rounded to a float first), multiplied by the float constant 9.3132255e-12f in the x87 register (a double under the project's 53-bit
// precision convention) and rounded to float once on the store.
Vector SwgCuiCraftAssembly::findSlotPosition_o(int)
{
    const int ry = Random::random();
    const int rx = Random::random();
    const int rz = Random::random();
    const float scale = 9.3132255e-12f;
    return Vector(static_cast<float>(static_cast<double>(rx) * static_cast<double>(scale)), static_cast<float>(static_cast<double>(ry) * static_cast<double>(scale)),
                  static_cast<float>(static_cast<double>(rz) * static_cast<double>(scale)));
}

void SwgCuiCraftAssembly::onComplexityChange(const ClientObject &target)
{
    if (static_cast<const Object *>(&target) == static_cast<const Object *>(CraftingHost::get().getManufactureSchematic()))
    {
        Unicode::String str;
        if (UIUtils::FormatLong(str, static_cast<long>(target.getComplexity())))   // the float truncated
            m_textComplexity->SetLocalText(str);
    }
}

void SwgCuiCraftAssembly::onManufactureSchematicChange(const ManufactureSchematicObject &schem)
{
    if (&schem == CraftingHost::get().getManufactureSchematic())
        resetSlots();
}

void SwgCuiCraftAssembly::onStageChange(const int &stage)
{
    if (stage == Crafting::CS_experiment || stage == Crafting::CS_customize)
    {
        deactivate();
        CuiMediatorFactory::activateInWorkspace("WS_CraftSummary", false, true);
    }
    else if (stage == Crafting::CS_selectDraftSchematic)
    {
        deactivate();
        CuiMediatorFactory::activateInWorkspace("WS_CraftDraft", false, true);
    }
}

void SwgCuiCraftAssembly::onAttributesChanged(const NetworkId &)
{
    updateSchematicText();
    for (int i = 0; i < m_maxNumSlots; ++i)
        updateQualityBar(i);
}

void SwgCuiCraftAssembly::onSessionEnded(const bool &)
{
    closeNextFrame();
}

void SwgCuiCraftAssembly::onAssembling(const int &)
{
    m_buttonNext->SetEnabled(false);
}

void SwgCuiCraftAssembly::onDoneAssembling(const int &)
{
    m_buttonNext->SetEnabled(true);
}

void SwgCuiCraftAssembly::onSlotTransferStatusChanged(const bool &)
{
    resetSlots();
}

void SwgCuiCraftAssembly::resetSlots()
{
    CraftingHost &host = CraftingHost::get();

    const std::vector<DraftSlot> &slots = host.getSlots();
    const int numSlots = (std::min)(m_maxNumSlots, static_cast<int>(slots.size()));

    ManufactureSchematicObject *const manf = host.getManufactureSchematic();
    if (!manf)
    {
        Warning("SwgCuiCraftAssembly::resetSlots called with no manf schem");
        host.createMessageBox(Unicode::narrowToWide("Crafting error: no manufacture schematic"));
        closeNextFrame();
        return;
    }

    // force a complexity update
    onComplexityChange(*manf);

    const ClientObject *const proto = host.getSchematicPrototype();
    if (!proto)
    {
        Warning("SwgCuiCraftAssembly::resetSlots called with no test prototype");
        host.createMessageBox(Unicode::narrowToWide("Crafting error: no test prototype"));
        closeNextFrame();
        return;
    }

    m_textSchematic->SetLocalText(proto->getLocalizedName());

    updateSchematicText();

    Crafting::IngredientSlot ingredient;
    for (int i = 0; i < numSlots; ++i)
    {
        UIWidget *const viewer = (*m_viewerSlots)[static_cast<size_t>(i)];
        UIText *const label = (*m_textSlots)[static_cast<size_t>(i)];
        UIText *const textLoading = (*m_textLoadingSlots)[static_cast<size_t>(i)];
        UIImage *const icon = (*m_iconSlots)[static_cast<size_t>(i)];

        const DraftSlot &slot = slots[static_cast<size_t>(i)];

        viewer->SetEnabled(true);
        viewer->SetActivated(true);

        if (icon)
        {
            icon->SetEnabled(false);
            icon->SetOpacity(0.0f);
        }

        // there is something in it
        if (manf->getIngredient(slot.name, ingredient) && ingredient.ingredientType != Crafting::IT_invalid && !ingredient.ingredients.empty())
        {
            const Crafting::SimpleIngredient *const simpleIngredient = ingredient.ingredients.front().get();

            const CachedNetworkId id(simpleIngredient->ingredient);
            Object *ingredientObject = id.getObject();

            if (!ingredientObject)
            {
                if (ingredient.ingredientType == Crafting::IT_resourceType || ingredient.ingredientType == Crafting::IT_resourceClass)
                {
                    ingredientObject = static_cast<Object *>(ResourceIconManager::getObjectForType(id.getNetworkId()));
                    if (!ingredientObject)
                        Warning("Unable to load resource ingredient object on client: %s", id.getValueString().c_str());
                }
                else
                    Warning("Unable to load ingredient object on client: %s", id.getValueString().c_str());

                if (!ingredientObject)
                    ingredientObject = m_dummyObject;
            }

            viewerSetObject(viewer, ingredientObject);

            const size_t optionIndex = static_cast<size_t>(ingredient.draftSlotOption);
            if (optionIndex < slot.options.size())
            {
                const DraftSlotOption &option = slot.options[optionIndex];
                const int requiredCount = option.amountNeeded;
                if (requiredCount != 1 || (option.type == Crafting::IT_resourceType || option.type == Crafting::IT_resourceClass))
                {
                    const int count = ingredientCount(ingredient, option.type);

                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "%d/%d", count, requiredCount);
                    viewerSetText(viewer, Unicode::narrowToWide(buf));
                }
                else
                    viewerSetText(viewer, Unicode::String());
            }

            viewer->SetBackgroundTint(slot.optional ? m_colorOptionalFilled : m_colorRequiredFilled);

            viewer->SetGetsInput(true);
            viewer->SetDragable(true);
        }
        // there is not
        else
        {
            if (slot.options.empty())
                Warning("slot.options.empty ()");
            else
            {
                const DraftSlotOption &option = slot.options.front();
                const int requiredCount = option.amountNeeded;

                if (requiredCount != 1 || option.type == Crafting::IT_resourceType || option.type == Crafting::IT_resourceClass)
                {
                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "0/%d", requiredCount);
                    viewerSetText(viewer, Unicode::narrowToWide(buf));
                }
                else
                    viewerSetText(viewer, Unicode::String());

                if (option.type == Crafting::IT_resourceType)
                {
                    const NetworkId typeId = host.findResourceTypeByName(option.ingredient);
                    viewerSetObject(viewer, static_cast<Object *>(ResourceIconManager::getObjectForType(typeId)));
                }
                else if (option.type == Crafting::IT_resourceClass)
                    viewerSetObject(viewer, static_cast<Object *>(ResourceIconManager::getObjectForClass(Unicode::wideToNarrow(option.ingredient))));
                else
                    viewerSetObject(viewer, nullptr);

                viewer->SetBackgroundTint(slot.optional ? m_colorOptionalEmpty : m_colorRequiredEmpty);
            }

            viewer->SetGetsInput(true);
            viewer->SetDragable(false);
        }

        Unicode::String one, two, three;
        host.createSlotDescription(slot, *manf, one, two, three);

        one.append(1, '\n');
        one.append(two);
        one.append(1, '\n');
        one.append(three);

        viewer->SetLocalTooltip(one);

        label->SetPreLocalized(true);

        Unicode::String str;
        LocalizationManager::getManager().getLocalizedStringValue(slot.name, str, false);
        label->SetLocalText(str);

        const int slotTransferStatus = host.getSlotTransferStatus(i);
        textLoading->SetVisible(slotTransferStatus != 0);

        if (slotTransferStatus > 0)
            textLoading->SetLocalText(Unicode::narrowToWide("Loading ..."));
        else if (slotTransferStatus < 0)
            textLoading->SetLocalText(Unicode::narrowToWide("Unloading ..."));

        updateQualityBar(i);
    }

    updateIconState((m_containerInventory->isActive() ? m_containerInventory : m_containerHopper)->getLastSelection(), true, false);
}

void SwgCuiCraftAssembly::enableSlots()
{
    // re-enable the slot viewers
    const int numSlots = (std::min)(m_maxNumSlots, static_cast<int>(CraftingHost::get().getSlots().size()));
    for (int i = 0; i < numSlots; ++i)
    {
        UIWidget *const viewer = (*m_viewerSlots)[static_cast<size_t>(i)];
        viewer->SetEnabled(true);
        viewer->SetActivated(true);
    }

    m_pageUnloadHopper->SetEnabled(false);
    m_pageUnloadInventory->SetEnabled(false);

    if (m_hopperInfo)
        m_hopperInfo->getPage().SetEnabled(true);
}

void SwgCuiCraftAssembly::updateIconState(const ClientObject *selectedObj, bool, bool handleViewer)
{
    CraftingHost &host = CraftingHost::get();
    const ManufactureSchematicObject *const manf = host.getManufactureSchematic();
    if (!manf)
        return;

    const std::vector<DraftSlot> &slots = host.getSlots();
    const int numSlots = (std::min)(m_maxNumSlots, static_cast<int>(slots.size()));
    for (int i = 0; i < numSlots; ++i)
    {
        const DraftSlot &slot = slots[static_cast<size_t>(i)];
        UIWidget *const viewer = (*m_viewerSlots)[static_cast<size_t>(i)];

        Crafting::IngredientSlot ingredient;
        const bool hasContents = manf->getIngredient(slot.name, ingredient) && ingredient.ingredientType != Crafting::IT_invalid && !ingredient.ingredients.empty();
        bool isFilled = false;

        if (hasContents)
        {
            const size_t optionIndex = static_cast<size_t>(ingredient.draftSlotOption);
            if (optionIndex < slot.options.size())
            {
                const DraftSlotOption &option = slot.options[optionIndex];
                const int requiredCount = option.amountNeeded;
                if (requiredCount > 0)
                    isFilled = ingredientCount(ingredient, option.type) == requiredCount;
            }
        }

        const UIColor &filled = slot.optional ? m_colorOptionalFilled : m_colorRequiredFilled;
        const UIColor &emptyValid = slot.optional ? m_colorOptionalEmpty : m_colorRequiredEmpty;
        const UIColor &emptyInvalid = slot.optional ? m_colorOptionalEmptyInvalid : m_colorRequiredEmptyInvalid;

        if (selectedObj)
        {
            int slotContents = 0;
            int slotMaxContents = 0;
            int optionIndex = 0;
            const bool canGo = objectCanGoInSlot(*selectedObj, i, slotContents, slotMaxContents, optionIndex);

            if (canGo)
            {
                if (isFilled)
                {
                    // the slot has contents, the contents must match
                    viewer->SetActivated(false);
                    viewer->SetBackgroundTint(filled);
                }
                else
                {
                    // the slot is partially filled with matching stuff
                    viewer->SetActivated(true);
                    viewer->SetBackgroundTint(emptyValid);
                }
            }
            else
            {
                // the object cannot go in this slot
                viewer->SetActivated(false);
                viewer->SetBackgroundTint(isFilled ? filled : emptyInvalid);
            }
        }
        else
        {
            // no object selected
            viewer->SetActivated(false);
            viewer->SetBackgroundTint(isFilled ? filled : emptyInvalid);
        }

        if (handleViewer)
            viewer->SetEnabled(viewer->IsActivated());
    }
}

bool SwgCuiCraftAssembly::objectCanGoInSlot(const ClientObject &obj, int slotNum, int &slotContents, int &slotMaxContents, int &optionIndex)
{
    slotContents = 0;
    slotMaxContents = 0;
    optionIndex = -1;

    CraftingHost &host = CraftingHost::get();
    const ManufactureSchematicObject *const manf = host.getManufactureSchematic();
    if (!manf)
        return false;

    std::vector<int> validOptions;
    if (!CraftSlotMatch::getValidSlotOptions(obj, slotNum, validOptions) || validOptions.empty())
        return false;

    const DraftSlot *const slot = host.getSlot(slotNum);
    if (!slot)
        return false;

    Crafting::IngredientSlot isdata;
    const bool loaded = manf->getIngredient(slot->name, isdata);

    optionIndex = isdata.draftSlotOption;
    // slot options are not supported: if one has not been chosen, use 0
    if (optionIndex < 0)
        optionIndex = 0;
    if (static_cast<size_t>(optionIndex) >= slot->options.size())
    {
        Warning("SwgCuiCraftAssembly::objectCanGoInSlot optionIndex %d is out of range (%u) for slot %s", optionIndex, static_cast<unsigned>(slot->options.size()),
                slot->name.getCanonicalRepresentation().c_str());
        return false;
    }

    const DraftSlotOption &option = slot->options[static_cast<size_t>(optionIndex)];
    slotMaxContents = option.amountNeeded;

    if (option.type == Crafting::IT_template || option.type == Crafting::IT_schematic || option.type == Crafting::IT_schematicGeneric)
    {
        // only a crafted item can be used
        const TangibleObject *const tangible = obj.asTangibleObject();
        if (tangible && !tangible->hasCondition(CraftSlotMatch::cs_craftedCondition))
            return false;
    }

    // slot not filled
    if (!loaded || isdata.ingredients.empty())
        return true;

    for (Crafting::Ingredients::const_iterator it = isdata.ingredients.begin(); it != isdata.ingredients.end(); ++it)
        slotContents += (*it)->count;

    // the slot is full
    if (slotContents >= slotMaxContents)
        return false;

    const Crafting::SimpleIngredient *const simpleIngredient = isdata.ingredients.front().get();

    // resource partially filled
    if (isdata.ingredientType == Crafting::IT_resourceClass || isdata.ingredientType == Crafting::IT_resourceType)
    {
        const ResourceContainerObject *const resourceContainer = dynamic_cast<const ResourceContainerObject *>(&obj);
        if (resourceContainer)
            return simpleIngredient->ingredient == resourceContainer->getResourceType() && resourceContainer->getQuantity() != 0;
        return false;
    }

    // component partially filled
    if (isdata.ingredientType == Crafting::IT_template || isdata.ingredientType == Crafting::IT_templateGeneric)
    {
        const FactoryObject *const factoryObject = dynamic_cast<const FactoryObject *>(&obj);
        if (factoryObject)
        {
            const ObjectTemplate *const containedTemplate = factoryObject->getContainedObjectTemplate();
            if (containedTemplate)
                return containedTemplate->derivesFrom(Unicode::wideToNarrow(option.ingredient));
            return false;
        }
        return CraftSlotMatch::objectDerivesFromTemplate(obj, Unicode::wideToNarrow(option.ingredient));
    }

    // something else entirely
    return false;
}

void SwgCuiCraftAssembly::createObjectTooltipString(const ClientObject &obj, Unicode::String &str)
{
    CraftingHost &host = CraftingHost::get();
    const int numSlots = static_cast<int>(host.getSlots().size());
    std::vector<int> validOptions;

    Unicode::String validStr;

    for (int i = 0; i < numSlots; ++i)
    {
        validOptions.clear();
        const bool hasValidSlotOptions = CraftSlotMatch::getValidSlotOptions(obj, i, validOptions) && !validOptions.empty();

        if (hasValidSlotOptions)
        {
            const DraftSlot *const slot = host.getSlot(i);
            if (!slot)
                continue;

            if (!validStr.empty())
                validStr.append(1, '\n');

            validStr.append(4, ' ');
            validStr += slot->name.localize();
        }
    }

    if (validStr.empty())
        str = CuiStringIdsCraft::draft_input_item_unusable().localize();
    else
    {
        str = CuiStringIdsCraft::draft_input_item_usable().localize();
        str.append(1, '\n');
        str += validStr;
    }
}

void SwgCuiCraftAssembly::onSelectionChanged(const CuiContainerSelectionChanged::Payload &payload)
{
    updateIconState(payload.second, true, false);
    updateSchematicText();
}

void SwgCuiCraftAssembly::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
    {
        if (m_tabs->GetActiveTab() == 0)
        {
            m_containerHopper->deactivate();
            m_containerInventory->activate();
            m_containerInventory->setViewType(m_containerHopper->getViewType());
        }
        else
        {
            m_containerInventory->deactivate();
            m_containerHopper->activate();
            m_containerHopper->setViewType(m_containerInventory->getViewType());
        }
    }
}

void SwgCuiCraftAssembly::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkFilter)
    {
        m_containerProviderInventory->setContentDirty(true);
        m_containerProviderHopper->setContentDirty(true);
    }
}

void SwgCuiCraftAssembly::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkFilter)
    {
        m_containerProviderInventory->setContentDirty(true);
        m_containerProviderHopper->setContentDirty(true);
    }
}

// when another draft schematic became current the page is re-packed and grown so that all the slots fit
void SwgCuiCraftAssembly::checkSizes()
{
    const std::pair<uint32_t, uint32_t> &current = CraftingHost::get().getCurrentDraftSchematicCrc();

    if (current != m_currentDraftSchematic)
    {
        getPage().ForcePackChildren();
        m_currentDraftSchematic = current;

        UISize scrollExtent(0, 0);
        m_volumeSlots->GetScrollExtent(scrollExtent);
        const UISize volumeSize = m_volumeSlots->GetSize();

        if (volumeSize.y < scrollExtent.y)
            getPage().SetHeight(getPage().GetHeight() + (scrollExtent.y - volumeSize.y));
    }
}

void SwgCuiCraftAssembly::updateSchematicText()
{
    clearText(*m_textDesc);

    const DraftSchematicInfo *const schematicInfo = DraftSchematicManager::findDraftSchematic(CraftingHost::get().getCurrentDraftSchematicCrc());
    if (schematicInfo)
    {
        ClientObject *const schematicObject = schematicInfo->getClientObject();   // when not created yet
        if (schematicObject)
        {
            Unicode::String header, desc, attribs;

            ClientObject *const containerObject = getActiveContainer()->getLastSelection();
            ResourceContainerObject *const resourceObject = dynamic_cast<ResourceContainerObject *>(containerObject);

            if (CraftingHost::get().formatDraftDescription(*schematicObject, header, desc, attribs, resourceObject))
            {
                Unicode::String str = header;
                str.push_back('\n');
                str += desc;
                str.push_back('\n');
                str += attribs;
                m_textDesc->SetLocalText(str);
            }
        }
    }
}

void SwgCuiCraftAssembly::updateQualityBar(int i)
{
    if (!m_qualityBarSlots)
        return;

    CraftingHost &host = CraftingHost::get();

    UIPage *const qualityBarParent = (*m_qualityBarSlots)[static_cast<size_t>(i)];
    if (!qualityBarParent)
        return;

    const UIBaseObject::UIObjectList &barChildren = qualityBarParent->GetChildrenRef();
    if (barChildren.empty())
        return;

    UIWidget *const qualityBar = dynamic_cast<UIWidget *>(barChildren.front());
    if (!qualityBar)
        return;

    // the bar is hidden before the slot is looked at: performActivate / onAttributesChanged call this for every slot page up to m_maxNumSlots, and the
    // original hides the bar of a page past the schematic's slots here too (it then reads the slot vector past its end, which ends in "no resource")
    qualityBar->SetVisible(false);

    const DraftSlot *const slot = host.getSlot(i);
    if (!slot)
        return;

    ManufactureSchematicObject *const manf = host.getManufactureSchematic();
    NetworkId resourceTypeId;
    bool foundResource = false;

    Crafting::IngredientSlot ingredient;
    if (manf && manf->getIngredient(slot->name, ingredient) && ingredient.ingredientType != Crafting::IT_invalid && !ingredient.ingredients.empty())
    {
        if (ingredient.ingredientType == Crafting::IT_resourceType || ingredient.ingredientType == Crafting::IT_resourceClass)
        {
            resourceTypeId = ingredient.ingredients.front()->ingredient;
            foundResource = true;
        }
    }
    else
    {
        // the slot is empty: use the resource selected in the inventory, if there is one
        ClientObject *const containerObject = m_containerInventory->getLastSelection();
        ResourceContainerObject *const resourceObject = containerObject ? dynamic_cast<ResourceContainerObject *>(containerObject) : nullptr;
        if (resourceObject)
        {
            int slotContents = 0;
            int slotMaxContents = 0;
            int optionIndex = 0;
            if (objectCanGoInSlot(*resourceObject, i, slotContents, slotMaxContents, optionIndex))
            {
                resourceTypeId = resourceObject->getResourceType();
                foundResource = true;
            }
        }
    }

    if (foundResource)
    {
        const DraftSchematicInfo *const schematicInfo = DraftSchematicManager::findDraftSchematic(host.getCurrentDraftSchematicCrc());
        if (schematicInfo)
        {
            const float quality = host.calculateResourceMatch(*schematicInfo, resourceTypeId);
            qualityBar->SetVisible(true);

            const long usableHeight = qualityBarParent->GetHeight();

            if (quality < 0.33)
                qualityBar->SetColor(m_iconColorInvalid);          // red
            else if (quality < 0.66)
                qualityBar->SetColor(m_iconColorValidBlocked);     // yellow
            else
                qualityBar->SetColor(m_iconColorValid);            // green

            // height * quality, truncated: the product stays in the x87 register (a double under the project's 53-bit precision convention,
            // see src/shared/objectDynamics/X87Math.h) and is not rounded to float before the truncation: height 100, quality 0.29f gives 28, not 29
            const long desiredHeight = static_cast<long>(static_cast<double>(usableHeight) * static_cast<double>(quality));
            qualityBar->SetHeight(desiredHeight);
            qualityBar->SetLocation(UIPoint(qualityBar->GetLocation().x, usableHeight - desiredHeight), false);
        }
    }
}

SwgCuiInventoryContainer *SwgCuiCraftAssembly::getActiveContainer()
{
    if (m_containerHopper->isActive())
        return m_containerHopper;
    return m_containerInventory;
}
