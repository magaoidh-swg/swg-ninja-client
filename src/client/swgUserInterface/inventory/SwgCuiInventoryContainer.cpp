// SwgCuiInventoryContainer.cpp -- see SwgCuiInventoryContainer.h.
#include "SwgCuiInventoryContainer.h"
#include "Log.h"
#include <set>

#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiIconManagerCallback.h"
#include "CuiIconViewer.h"
#include "CuiInventoryManager.h"
#include "CuiRadialMenuManager.h"
#include "InventoryHost.h"
#include "InventoryStringIds.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiInventoryContainerDetails.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "SwgCuiInventoryContainerIcons.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICursor.h"
#include "UIData.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"

#include <algorithm>
#include <cstdio>

const char *const SwgCuiInventoryContainer::MediatorName = "SwgCuiInventoryContainer";

namespace
{
    const float kViewerCameraPitch = 0.39269908169872414f;   // PI / 8: the literal 0.3926991 (0x3EC90FDB)

    void clearText(UIText &text)   // replaces the text by the empty string (SetLocalText when pre-localized, SetText otherwise)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    bool sameWatcherVector(const SwgCuiInventoryContainer::ObjectWatcherVector &a, const SwgCuiInventoryContainer::ObjectWatcherVector &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].getPointer() != b[i].getPointer())
                return false;
        return true;
    }

    void warning(const char *text)
    {
        InventoryHost::warning(text);   // the original Warning()
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiInventoryContainer::SwgCuiInventoryContainer(UIPage &page, Type type)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_label(nullptr),
  m_equipCursor(nullptr),
  m_contentsDirty(false),
  m_forceUpdate(false),
  m_buttonUp(nullptr),
  m_viewerExt(nullptr),
  m_viewer(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_filter(nullptr),
  m_details(nullptr),
  m_icons(nullptr),
  m_objects(new ObjectWatcherVector),
  m_selection(new ObjectWatcherVector),
  m_viewers(new ViewerMap),
  m_transceiverListReset(new Transceivers::ListReset),
  m_transceiverSelection(new CuiContainerSelectionChanged::TransceiverType),
  m_buttonView(nullptr),
  m_containerLocalizedName(),
  m_viewType(VT_icon),
  m_containerProvider(nullptr),
  m_objectDragType(CuiDragInfo::DragTypes::GameObject),
  m_disableRadial(false),
  m_disabledRadialAllowsOpen(false),
  m_type(type),
  m_money(nullptr),
  m_capacityBar(nullptr),
  m_capacityContainedLimitBar(nullptr),
  m_capacityText(nullptr),
  m_ownedByUI(false)
{
    getCodeDataObject(TUIText, m_label, "label", true);
    getCodeDataObject(TUIButton, m_buttonView, "buttonView", true);
    getCodeDataObject(TUIPage, m_capacityBar, "capacityBar", true);
    getCodeDataObject(TUIPage, m_capacityContainedLimitBar, "capacityContainedLimitBar", true);
    getCodeDataObject(TUIText, m_capacityText, "capacityText", true);

    if (m_capacityBar)
        m_capacityBar->SetWidth(0);                                                                // virtual slot 31
    if (m_capacityContainedLimitBar)
        m_capacityContainedLimitBar->SetVisible(false);                                            // virtual slot 45
    if (m_capacityText)
    {
        m_capacityText->SetPreLocalized(true);
        clearText(*m_capacityText);
    }
    if (m_buttonView)
        m_buttonView->SetProperty(UIButton::PropertyName::OnPress, UIString());                    // virtual slot 11

    getCodeDataObject(TUIButton, m_buttonUp, "buttonUp", true);

    UIWidget *viewerWidget = nullptr;
    if (getCodeDataObject(TUIWidget, viewerWidget, "Icon", true))                                  // name
    {
        m_viewer = dynamic_cast<CuiIconViewer *>(viewerWidget);
        m_viewerExt = dynamic_cast<InventoryObjectViewer *>(viewerWidget);
        if (m_viewer)
        {
            m_viewer->setCameraLookAtCenter(true);
            m_viewer->setCameraTransformToObj(true);
            m_viewer->setDragYawOk(false);
            if (m_viewerExt)
                m_viewerExt->setDragPitchOk(false);
            viewerWidget->SetDragable(false);
            m_viewer->setRotateSpeed(0.0f);
            m_viewer->setCameraForceTarget(true);
            viewerWidget->SetGetsInput(false);
            m_viewer->setCameraLodBias(4.0f);
            viewerWidget->SetGetsInput(true);
            viewerWidget->SetPropertyNarrow(UIWidget::PropertyName::DragAccepts, CuiDragInfo::DragTypes::GameObject);
            registerMediatorObject(*viewerWidget, true);
        }
        else
            InventoryHost::unimplemented("SwgCuiInventoryContainer: the page's \"Icon\" widget is not a CuiWidget3dObjectListViewer (the 3d widget classes are not installed)");
    }

    {
        UIBaseObject *const iconsPage = getCodeDataObject(getCodeData(), TUIPage, "icons", true);
        if (iconsPage && iconsPage->IsA(TUIPage))
        {
            m_icons = new SwgCuiInventoryContainerIcons(*static_cast<UIPage *>(iconsPage));
            m_icons->fetch();
        }
    }

    {
        UIPage *detailsPage = nullptr;
        if (getCodeDataObject(TUIPage, detailsPage, "details", true))
        {
            m_details = new SwgCuiInventoryContainerDetails(*detailsPage);
            m_details->fetch();
            m_details->setType(static_cast<int>(m_type));
            detailsPage->SetVisible(false);
        }
    }

    {
        UIBaseObject *const moneyPage = getCodeDataObject(getCodeData(), TUIPage, "money", true);
        if (moneyPage && moneyPage->IsA(TUIPage))
        {
            m_money = InventoryHost::get().createMoneyMediator(*static_cast<UIPage *>(moneyPage));
            if (m_money)
                m_money->fetch();
            static_cast<UIPage *>(moneyPage)->SetVisible(false);
        }
    }

    if (m_label)
    {
        clearText(*m_label);
        m_label->SetPreLocalized(true);
    }

    if (m_icons)
        m_icons->setWasVisible(true);
    else if (m_details)
        m_details->setWasVisible(true);

    m_equipCursor = static_cast<UICursor *>(getPage().GetObjectFromPath("/styles.cursors.equip", TUICursor));
    if (m_equipCursor)
        m_equipCursor->Attach(nullptr);

    if (m_viewer)
        m_viewer->setAlterObjects(false);

    const UIBaseObject *const codeData = getCodeData();
    if (codeData)
    {
        static const UILowerString objectDragTypeProperty("objectDragType");
        static const UILowerString disableRadialProperty("DisableRadial");
        static const UILowerString disabledRadialAllowsOpenProperty("DisabledRadialAllowsOpen");

        codeData->GetPropertyNarrow(objectDragTypeProperty, m_objectDragType);
        if (m_objectDragType == ".")
            m_objectDragType.clear();
        codeData->GetPropertyBoolean(disableRadialProperty, m_disableRadial);
        codeData->GetPropertyBoolean(disabledRadialAllowsOpenProperty, m_disabledRadialAllowsOpen);
    }

    registerMediatorObject(getPage(), true);
}

SwgCuiInventoryContainer::~SwgCuiInventoryContainer()
{
    if (m_details)
    {
        m_details->setContainerMediator(nullptr);
        m_details->release();
        m_details = nullptr;
    }
    if (m_icons)
    {
        m_icons->release();
        m_icons = nullptr;
    }

    m_capacityBar = nullptr;
    m_capacityContainedLimitBar = nullptr;
    m_capacityText = nullptr;

    delete m_objects;
    m_objects = nullptr;
    delete m_selection;
    m_selection = nullptr;
    delete m_viewers;
    m_viewers = nullptr;
    delete m_callback;
    m_callback = nullptr;

    if (m_equipCursor)
    {
        m_equipCursor->Detach(nullptr);
        m_equipCursor = nullptr;
    }
    if (m_money)
    {
        m_money->release();
        m_money = nullptr;
    }

    m_label = nullptr;
    m_buttonUp = nullptr;
    m_viewer = nullptr;
    m_viewerExt = nullptr;
    m_buttonView = nullptr;

    delete m_transceiverListReset;
    m_transceiverListReset = nullptr;
    delete m_transceiverSelection;
    m_transceiverSelection = nullptr;

    m_filter = nullptr;
    m_containerProvider = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiInventoryContainer::performActivate()
{
    getPage().SetEnabled(true);
    updateContents();

    if (m_money)
    {
        const Object *const player = InventoryHost::get().getPlayer();           // Game::getPlayer
        InventoryHost::get().moneySetObjectId(*m_money, player ? player->getNetworkId() : NetworkId::cms_invalid);
    }

    if (m_details)
        m_details->setContainerMediator(this);
    if (m_icons)
        m_icons->setContainerMediator(this);

    // the first view that was visible when the container was closed comes back
    CuiMediator *view = m_icons;
    if (!(view && view->wasVisible()))
        view = (m_details && m_details->wasVisible()) ? m_details : nullptr;
    if (view)
        view->activate();

    if (m_buttonUp)
        m_buttonUp->AddCallback(this);
    if (m_viewer)
        m_viewer->widget().AddCallback(this);
    if (m_viewer)
        m_viewer->setPaused(false);
    if (m_buttonView)
        m_buttonView->AddCallback(this);

    setIsUpdating(true);

    if (m_containerProvider)
        m_containerProvider->onOpeningAndClosing(true);                          // virtual slot 6

    updateContainerInfo();
}

void SwgCuiInventoryContainer::performDeactivate()
{
    if (m_money)
        m_money->deactivate();
    if (m_buttonUp)
        m_buttonUp->RemoveCallback(this);
    if (m_buttonView)
        m_buttonView->RemoveCallback(this);
    if (m_viewer)
    {
        m_viewer->widget().RemoveCallback(this);
        m_viewer->setPaused(true);
    }

    setIsUpdating(false);

    CuiMediator *view = nullptr;
    if (m_icons && m_icons->isActive())
        view = m_icons;
    else if (m_details && m_details->isActive())
        view = m_details;
    if (view)
    {
        view->deactivate();
        view->setWasVisible(true);
    }

    clearObjectsAndViewers();

    if (m_details)
        m_details->setContainerMediator(nullptr);
    if (m_icons)
        m_icons->setContainerMediator(nullptr);

    if (m_containerProvider)
        m_containerProvider->onOpeningAndClosing(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

bool SwgCuiInventoryContainer::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!context)
        return true;

    if (m_filter && m_filter->overrideMessage(context, msg))
        return false;

    if (msg.Type == UIMessage::DragEnd && msg.DragObject)
    {
        if (context == (m_viewer ? &m_viewer->widget() : nullptr) || context == m_buttonUp)
        {
            const CuiDragInfo cdi(*msg.DragObject);
            ClientObject *const dropDestination = findDropDestination(*context);
            if (dropDestination)
                InventoryHost::get().dragManagerHandleDrop(cdi, *dropDestination, std::string());
        }
    }
    else if (context == &getPage() && msg.Type == UIMessage::MouseWheel)
    {
        if (msg.Modifiers.LeftControl || msg.Modifiers.RightControl)
        {
            // fild data; fmul 0.1f; fsubr size; fstp: every step is a single precision value (the retail x87 runs at 24 bit precision)
            const float iconSize = InventoryHost::get().getObjectIconSize();
            InventoryHost::get().setObjectIconSize(iconSize - static_cast<float>(static_cast<int>(msg.Data)) * getIconSizeWheelStep());
            return false;
        }
    }

    return true;
}

ClientObject *SwgCuiInventoryContainer::findDropDestination(UIWidget &context)
{
    if (&context == m_buttonUp || (m_viewer && &context == &m_viewer->widget()))
        return findParentContainer();

    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(&context);
    if (viewer)
        return dynamic_cast<ClientObject *>(viewer->getLastObject());
    return nullptr;
}

void SwgCuiInventoryContainer::setViewType(ViewType vt)
{
    if (vt == VT_icon)
    {
        if (m_icons && isActive())
        {
            if (m_details)
                m_details->deactivate();
            updateContents();
            m_icons->activate();
            m_viewType = VT_icon;
            return;
        }
    }
    else if (vt == VT_detail && m_details && isActive())
    {
        if (m_icons)
            m_icons->deactivate();
        updateContents();

        for (ViewerMap::const_iterator it = m_viewers->begin(); it != m_viewers->end(); ++it)
        {
            CuiIconViewer *const viewer = (*it).second;
            if (viewer)
            {
                UIWidget &widget = viewer->widget();
                widget.SetActivated(false);
                widget.SetMaximumSize(UISize(0x4000, 0x4000));
                widget.SetMinimumSize(UISize(0, 0));
                widget.SetLocation(UIPoint(0, 0), false);
            }
        }

        m_details->activate();
    }

    m_viewType = vt;
}

void SwgCuiInventoryContainer::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonUp)
    {
        // a container always knows about its parents; the result of the open is ignored
        ClientObject *const parent = findParentContainer();
        if (parent)
        {
            CuiInventoryManager::requestItemOpen(*parent, std::string(), 0, 0, true, true);
            setContainerObject(parent, std::string());
        }
    }
    else if (context == m_buttonView)
    {
        setViewType(m_viewType == VT_icon ? VT_detail : VT_icon);
    }
}

ClientObject *SwgCuiInventoryContainer::findParentContainer() const
{
    if (!m_containerProvider)
        return nullptr;
    if (!m_containerProvider->getSlotName().empty())                                               // virtual slot 3
        return nullptr;

    const ClientObject *const container = getContainerObject();
    if (!container || CuiInventoryManager::isPlayerInventory(*container))
        return nullptr;

    const Object *const containedBy = SwgCuiContainerInterface::getContainedByObject(*container);
    if (!containedBy)
        return nullptr;

    ClientObject *const containedByClient = const_cast<ClientObject *>(containedBy->asClientObject());
    if (!containedByClient)
        return nullptr;
    CreatureObject *const creature = containedByClient->asCreatureObject();                        // virtual slot 24
    if (creature)
        return creature->getInventory();
    return containedByClient;
}

CuiIconViewer *SwgCuiInventoryContainer::getViewerForObject(ClientObject &obj, bool create)
{
    if (obj.getNetworkId() == NetworkId::cms_invalid)
        warning("SwgCuiInventoryContainer attempting to get a viewer for an object with an invalid id.");

    const CachedNetworkId key(obj.getNetworkId());
    ViewerMap::iterator it = m_viewers->find(key);
    if (it != m_viewers->end() && it->second)
        return it->second;

    if (!create)
        return nullptr;

    CuiIconViewer *const viewer = CuiIconManager::createObjectIcon(obj, m_objectDragType.empty() ? nullptr : m_objectDragType.c_str());
    if (!viewer)
    {
        InventoryHost::unimplemented("SwgCuiInventoryContainer::getViewerForObject: no object icon (CuiWidget3dObjectListViewer not installed)");
        return nullptr;
    }
    if (m_ownedByUI)
        viewer->setAlterObjects(true);
    viewer->widget().Attach(nullptr);                                                              // virtual slot 4
    CuiIconManager::registerObjectIcon(*viewer, m_filter ? m_filter->iconCallback : nullptr, true);
    (*m_viewers)[key] = viewer;
    viewer->setDrawName(m_viewType == VT_icon);
    return viewer;
}

void SwgCuiInventoryContainer::updateContainerInfo()
{
    if (!m_containerProvider)
        return;

    // erase the selection that is no longer in the container
    for (ObjectWatcherVector::iterator it = m_selection->begin(); it != m_selection->end();)
    {
        if (!it->getPointer() || std::find(m_objects->begin(), m_objects->end(), *it) == m_objects->end())
            it = m_selection->erase(it);
        else
            ++it;
    }

    ClientObject *const containerObject = m_containerProvider->getContainerObject();               // virtual slot 2
    if (m_viewerExt)
        m_viewerExt->clearObjects();

    if (!containerObject)
    {
        if (m_money)
            m_money->deactivate();
        m_containerLocalizedName.clear();
        if (m_label)
            m_label->SetLocalText(InventoryStringIds::container_none().localize());
    }
    else
    {
        const bool isInventory = CuiInventoryManager::isPlayerInventory(*containerObject);
        bool isNestedInventory = true;
        bool isNestedEquipped = false;
        if (!isInventory)
        {
            isNestedInventory = CuiInventoryManager::isNestedInventory(*containerObject);
            if (!isNestedInventory)
                isNestedEquipped = CuiInventoryManager::isNestedEquipped(*containerObject, nullptr, false);
        }

        if (m_money)
        {
            if (isInventory)
                m_money->activate();
            else
                m_money->deactivate();
        }

        if (m_buttonUp)
        {
            bool enabled = false;
            if (!isInventory)
            {
                const Object *const containedBy = SwgCuiContainerInterface::getContainedByObject(*containerObject);
                if (containedBy)
                {
                    if (SwgCuiContainerInterface::getVolumeContainer(*containedBy) || CuiInventoryManager::isNestedEquipped(*containerObject, nullptr, false))
                        enabled = true;
                }
            }
            m_buttonUp->SetEnabled(enabled);
        }

        Unicode::String assignedName;
        StringId nameStringId;
        ClientObject *displayObj = containerObject;
        while (displayObj)
        {
            if (assignedName.empty())
                assignedName = displayObj->getObjectName();
            if (assignedName.empty() && nameStringId.isInvalid())
                nameStringId = displayObj->getObjectNameStringId();

            if (displayObj->getAppearance())                                                       // Object +0x28
                break;

            const Object *const parent = SwgCuiContainerInterface::getContainedByObject(*displayObj);
            displayObj = parent ? const_cast<ClientObject *>(parent->asClientObject()) : nullptr;  // virtual slot 17
        }

        if (m_viewer && displayObj)
        {
            m_viewer->setCameraPitch(kViewerCameraPitch);
            m_viewer->addObject(*displayObj);
        }

        if (!assignedName.empty())
            m_containerLocalizedName = assignedName;
        else if (!nameStringId.isInvalid())
            m_containerLocalizedName = nameStringId.localize();
        else
            m_containerLocalizedName = containerObject->getLocalizedName();

        if (isNestedInventory)
            m_containerLocalizedName += InventoryStringIds::inv_container_suffix_inventory().localize();
        else if (isNestedEquipped)
            m_containerLocalizedName += InventoryStringIds::inv_container_suffix_equipped().localize();

        if (m_label)
            m_label->SetLocalText(m_containerLocalizedName);
    }

    m_containerProvider->setProviderDirty(false);
}

void SwgCuiInventoryContainer::setContainerObject(ClientObject *containerObject, const std::string &slotName)
{
    if (m_containerProvider)
        m_containerProvider->setContainerObject(containerObject, slotName);                        // virtual slot 4
    else
        warning("SwgCuiInventoryContainer attempt to set container object with no container provider");
}

void SwgCuiInventoryContainer::clearObjectsAndViewers()
{
    m_objects->clear();
    for (ViewerMap::const_iterator it = m_viewers->begin(); it != m_viewers->end(); ++it)
    {
        CuiIconViewer *const viewer = (*it).second;
        if (viewer)
        {
            CuiIconManager::unregisterObjectIcon(*viewer);
            viewer->widget().Detach(nullptr);                                                      // virtual slot 5
        }
    }
    m_viewers->clear();
}

void SwgCuiInventoryContainer::updateContents()
{
    ObjectWatcherVector owv;
    if (m_containerProvider)
        m_containerProvider->getObjectVector(owv);                                                 // virtual slot 0

    {
        // diagnostic (not in the original), added when two "X" icons were shown for a container of 28 items: the provider's objects, once per count
        static std::set<std::pair<const void *, size_t> > s_reported;
        if (m_containerProvider && s_reported.insert(std::make_pair(static_cast<const void *>(m_containerProvider), owv.size())).second)
        {
            Log::write("[invdiag] provider %p: %u objects, volume %d", static_cast<const void *>(m_containerProvider), static_cast<unsigned>(owv.size()), m_containerProvider->getCurrentVolume());
            for (size_t i = 0; i < owv.size() && i < 40; ++i)
            {
                const Object *const object = owv[i].getPointer();
                Log::write("[invdiag]   %u: %s appearance=%d", static_cast<unsigned>(i), object && object->getObjectTemplateName() ? object->getObjectTemplateName() : "(null)",
                             object && object->getAppearance() ? 1 : 0);
            }
        }
    }
    const bool changed = !sameWatcherVector(owv, *m_objects);
    *m_objects = owv;

    if (changed || m_forceUpdate)
    {
        const bool payload = true;
        m_transceiverListReset->emitMessage(payload);
    }

    ObjectWatcherVector selection(*m_selection);                                                   // setSelection(own vector)
    setSelection(selection);

    m_forceUpdate = false;
}

void SwgCuiInventoryContainer::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (!m_containerProvider)
        return;

    if (m_containerProvider->isContentDirty())
        updateContents();
    if (m_containerProvider->isProviderDirty())
        updateContainerInfo();                                                                     // must happen after the contents

    float ratio = 0.0f;
    float limitedRatio = 0.0f;
    const int totalVolume = m_containerProvider->getTotalVolume();                                 // virtual slot 11
    const int currentVolume = m_containerProvider->getCurrentVolume();                            // virtual slot 12
    const int totalVolumeLimitedByParents = m_containerProvider->getTotalVolumeLimitedByParents();   // virtual slot 13

    if (totalVolume < 0 || currentVolume < 0)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "Total or current volume < 0 (%d total,%d current)", totalVolume, currentVolume);
        warning(text);
    }
    else if (totalVolume != 0)
    {
        // fild; fstp [float]; fild; fdiv [float]; fstp [float]: single precision (24 bit x87)
        const float total = static_cast<float>(totalVolume);
        ratio = static_cast<float>(currentVolume) / total;
        if (totalVolumeLimitedByParents >= 0 && totalVolumeLimitedByParents < totalVolume)
            limitedRatio = static_cast<float>(totalVolume - totalVolumeLimitedByParents) / total;
    }

    int margin = 0;
    if (m_capacityBar)
    {
        margin = static_cast<int>(m_capacityBar->GetLocation().x);
        UIWidget *const parent = m_capacityBar->GetParentWidget();
        const int parentWidth = parent ? static_cast<int>(parent->GetSize().x) : 0;
        const int availableWidth = parentWidth - margin * 2;
        m_capacityBar->SetWidth(static_cast<UIScalar>(static_cast<long>(static_cast<float>(availableWidth) * ratio)));   // fild; fmul; _ftol
    }

    if (m_capacityContainedLimitBar)
    {
        if (limitedRatio > 0.0f || limitedRatio != limitedRatio)   // fcomp 0.0 / test ah,0x41 / jp: taken for "greater" and for unordered
        {
            m_capacityContainedLimitBar->SetVisible(true);
            UIWidget *const parent = m_capacityContainedLimitBar->GetParentWidget();
            const int parentWidth = parent ? static_cast<int>(parent->GetSize().x) : 0;
            const int availableWidth = parentWidth - margin * 2;
            m_capacityContainedLimitBar->SetWidth(static_cast<UIScalar>(static_cast<long>(static_cast<float>(availableWidth) * limitedRatio)));
            m_capacityContainedLimitBar->SetLocation(
                UIPoint(parentWidth - static_cast<int>(m_capacityContainedLimitBar->GetSize().x) - margin, m_capacityContainedLimitBar->GetLocation().y), false);
        }
        else
            m_capacityContainedLimitBar->SetVisible(false);
    }

    if (m_capacityText)
    {
        const int percent = totalVolume != 0 ? (currentVolume * 100) / totalVolume : 0;
        char buffer[64];
        if (totalVolumeLimitedByParents >= 0 && totalVolumeLimitedByParents != totalVolume)
        {
            const int limitedPercent = totalVolumeLimitedByParents != 0 ? (currentVolume * 100) / totalVolumeLimitedByParents : 0;
            std::snprintf(buffer, sizeof(buffer), "%3d%% \\#pcontrast1 [%d%%]\\#. (%d/%d \\#pcontrast2 [%d]\\#.)", percent, limitedPercent, currentVolume, totalVolume,
                          totalVolumeLimitedByParents);
        }
        else
            std::snprintf(buffer, sizeof(buffer), "%3d%% (%d/%d)", percent, currentVolume, totalVolume);
        buffer[sizeof(buffer) - 1] = 0;

        m_capacityText->SetPreLocalized(true);
        m_capacityText->SetLocalText(UIUnicode::narrowToWide(buffer));
    }
}

void SwgCuiInventoryContainer::setContainerProvider(SwgCuiContainerProvider *provider)
{
    if (m_containerProvider != provider)
    {
        m_containerProvider = provider;
        if (m_containerProvider)
            m_containerProvider->setContentDirty(true);
    }
}

void SwgCuiInventoryContainer::setFilter(const SwgCuiInventoryContainerFilter *filter)
{
    if (m_filter != filter)
    {
        m_filter = filter;
        m_contentsDirty = true;
    }
}

InventoryVolumePage *SwgCuiInventoryContainer::getVolumePage()
{
    return m_icons ? m_icons->getVolumePage() : nullptr;
}

void SwgCuiInventoryContainer::setSelection(const ObjectWatcherVector &selection)
{
    if (&selection != m_selection)
        *m_selection = selection;

    const CuiContainerSelectionChanged::Payload payload(static_cast<int>(m_selection->size()) - 1, getLastSelection());
    m_transceiverSelection->emitMessage(payload);
}

void SwgCuiInventoryContainer::setObjectSorting(const IntVector &iv)
{
    if (!m_containerProvider)
        return;
    if (m_containerProvider->isContentDirty())
    {
        warning("cant' set object sorting into a dirty container provider.");
        return;
    }
    m_containerProvider->setObjectSorting(iv);                                                     // virtual slot 5
}

const SwgCuiInventoryContainer::ObjectWatcherVector &SwgCuiInventoryContainer::getObjects()
{
    if (m_containerProvider && m_containerProvider->isContentDirty())
        updateContents();
    return *m_objects;
}

const ClientObject *SwgCuiInventoryContainer::getLastSelection() const
{
    return m_selection->empty() ? nullptr : m_selection->back().getPointer();
}

ClientObject *SwgCuiInventoryContainer::getLastSelection()
{
    return m_selection->empty() ? nullptr : m_selection->back().getPointer();
}

const ClientObject *SwgCuiInventoryContainer::getContainerObject() const
{
    return m_containerProvider ? static_cast<const SwgCuiContainerProvider *>(m_containerProvider)->getContainerObject() : nullptr;
}

ClientObject *SwgCuiInventoryContainer::getContainerObject()
{
    return m_containerProvider ? m_containerProvider->getContainerObject() : nullptr;
}

const std::string &SwgCuiInventoryContainer::getContainerSlotName() const
{
    static const std::string s_empty;
    return m_containerProvider ? m_containerProvider->getSlotName() : s_empty;
}

ClientObject *SwgCuiInventoryContainer::getObjectAtPosition(int index)
{
    if (m_containerProvider && m_containerProvider->isContentDirty())
        updateContents();
    if (index >= 0 && index < static_cast<int>(m_objects->size()))
        return (*m_objects)[static_cast<size_t>(index)].getPointer();
    return nullptr;
}

CuiIconViewer *SwgCuiInventoryContainer::getWidgetAtPosition(int index)
{
    ClientObject *const obj = getObjectAtPosition(index);
    return obj ? getViewerForObject(*obj, true) : nullptr;
}

bool SwgCuiInventoryContainer::handleDoubleClick(CuiIconViewer &viewer) const
{
    if (m_filter && m_filter->iconCallback)
    {
        if (m_filter->iconCallback->overrideDoubleClick(viewer.widget()))                          // virtual slot 3
            return true;
    }

    if (!m_disableRadial || m_disabledRadialAllowsOpen)
    {
        Object *const object = viewer.getLastObject();
        if (object)
        {
            CuiRadialMenuManager::performDefaultAction(*object, m_disableRadial && m_disabledRadialAllowsOpen, 0);
            return true;
        }
    }
    return false;
}

bool SwgCuiInventoryContainer::handleRadialMenu(CuiIconViewer &viewer, const UIPoint &pt) const
{
    if (m_disableRadial)
        return false;
    Object *const object = viewer.getLastObject();
    if (!object)
        return false;
    return !CuiRadialMenuManager::createMenu(*object, pt, false);
}

void SwgCuiInventoryContainer::handleDrop(const CuiDragInfo &cdinfo, ClientObject &destination, const std::string &slotName)
{
    if (!InventoryHost::get().dragManagerHandleDrop(cdinfo, destination, slotName))
    {
        ClientObject *const container = getContainerObject();
        if (container && container != &destination)
            InventoryHost::get().dragManagerHandleDrop(cdinfo, *container, std::string());
    }
}

bool SwgCuiInventoryContainer::preHandleDragOver(const CuiDragInfo &cdinfo, bool &ok)
{
    return m_containerProvider ? m_containerProvider->handleDragOver(cdinfo, ok) : false;          // virtual slot 8
}

bool SwgCuiInventoryContainer::preHandleDrop(const CuiDragInfo &cdinfo)
{
    return m_containerProvider ? m_containerProvider->handleDrop(cdinfo) : false;                  // virtual slot 9
}

bool SwgCuiInventoryContainer::preHandleDragStart(const CuiDragInfo &cdinfo)
{
    return m_containerProvider ? m_containerProvider->handleDragStart(cdinfo) : false;             // virtual slot 10
}

void SwgCuiInventoryContainer::setType(Type type)
{
    m_type = type;
    if (m_details)
        m_details->setType(static_cast<int>(type));
}

void SwgCuiInventoryContainer::setCurrentSortOnColumnState(int column, UITableModel::SortDirection direction)
{
    if (m_details)
    {
        m_details->setContainerMediator(this);
        const bool wasActive = m_details->isActive();
        if (!wasActive)
            m_details->activate();
        m_details->setSortOnColumnState(column, direction);
        // the sorting actually happens on deactivate
        m_details->deactivate();
        m_details->setWasVisible(false);
        if (wasActive)
            m_details->activate();
    }

    if (m_viewType == VT_icon)
    {
        updateContents();
        if (m_icons)
        {
            m_icons->setContainerMediator(this);
            m_icons->activate();
        }
    }
}

void SwgCuiInventoryContainer::getCurrentSortOnColumnState(int &column, UITableModel::SortDirection &direction)
{
    if (m_details)
    {
        if (!m_details->getSortOnColumnState(column, direction))
            column = m_details->getDefaultSortColumn();
    }
}

int SwgCuiInventoryContainer::getDefaultSortColumn() const
{
    return m_details ? m_details->getDefaultSortColumn() : 0;
}

void SwgCuiInventoryContainer::clearViewers()
{
    for (ViewerMap::const_iterator it = m_viewers->begin(); it != m_viewers->end(); ++it)
    {
        CuiIconViewer *const viewer = (*it).second;
        if (viewer)
        {
            CuiIconManager::unregisterObjectIcon(*viewer);
            viewer->widget().Detach(nullptr);
        }
    }
    m_viewers->clear();
}

void SwgCuiInventoryContainer::removeViewer(const CachedNetworkId &id, CuiIconViewer *viewer)
{
    if (viewer && m_viewers)
    {
        m_viewers->erase(id);
        CuiIconManager::unregisterObjectIcon(*viewer);
        viewer->widget().Detach(nullptr);
    }
}
