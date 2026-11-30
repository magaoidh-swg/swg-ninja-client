// SwgCuiInventoryContainerIcons.cpp -- see SwgCuiInventoryContainerIcons.h.
#include "SwgCuiInventoryContainerIcons.h"

#include "Log.h"
#include "UIVolumePage.h"

#include "Callback.h"
#include "ClientObject.h"
#include "CuiDragInfo.h"
#include "CuiIconViewer.h"
#include "InventoryHost.h"
#include "Transceiver.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <algorithm>

const char *const SwgCuiInventoryContainerIcons::MediatorName = "SwgCuiInventoryContainerIcons";

// SwgCuiInventoryContainerIconsNamespace::MyIconCallback: the object icon size / rotation preference changed
class SwgCuiInventoryContainerIcons::IconCallback : public CallbackReceiver
{
public:
    explicit IconCallback(SwgCuiInventoryContainerIcons &icons) : m_icons(&icons) {}
    virtual void performCallback() { m_icons->onIconCallback(); }
    virtual ~IconCallback() { m_icons = nullptr; }

private:
    SwgCuiInventoryContainerIcons *m_icons;
};

namespace
{
    const int kTextOriginBottom = 2;   // CuiWidget3dObjectListViewer::TOT_bottom as passed

    // on the viewer's InventoryObjectViewer face
    void setTextFadeOut(CuiIconViewer &viewer, bool fadeOut)
    {
        if (InventoryObjectViewer *const ext = dynamic_cast<InventoryObjectViewer *>(&viewer))
            ext->setTextFadeOut(kTextOriginBottom, fadeOut);
    }

    // fild [iconSize]; x87 24 bit: the preference size (a float) times the integer original size, truncated by _ftol
    long scaledIconSize(long originalIconSize)
    {
        return static_cast<long>(InventoryHost::get().getObjectIconSize() * static_cast<float>(originalIconSize));   // * fimul
    }

    void applyRotation(CuiIconViewer &viewer)   // sets the rotate speed (1.0 / 0.0) and resets the rotation member +0x4C
    {
        if (InventoryHost::get().getRotateInventoryObjects())
            viewer.setRotateSpeed(1.0f);
        else
        {
            viewer.setRotateSpeed(0.0f);
            viewer.widget().SetRotation(0.0f);
        }
    }
}

namespace
{
    // InventoryVolumePage over UIVolumePage: the members the icons view reads (+0x12c cell size, +0x158 the last selected
    // child, +0x15c multi selection).  +0x15d ("do multi selection", the shift state of the last click) is not kept by UIVolumePage: false.
    class UIVolumePageAdapter : public InventoryVolumePage
    {
    public:
        explicit UIVolumePageAdapter(UIVolumePage &page) : m_page(page) {}
        UIPage &volumePage() override { return m_page; }
        void clear() override { m_page.Clear(); }
        UISize getCellSize() const override { return m_page.GetCellSize(); }
        void setCellSize(const UISize &size) override { m_page.SetCellSize(size); }
        void setSelectionIndex(int index) override { m_page.SetSelectionIndex(index); }
        void setSelection(UIWidget *child, bool clearOthers) override { m_page.SetSelection(child, clearOthers); }
        UIWidget *getLastSelectedChild() const override { return m_page.GetLastSelectedChild(); }
        bool getMultiSelection() const override { return m_page.GetMultiSelection(); }
        bool getDoMultiSelection() const override { return false; }
    private:
        UIVolumePage &m_page;
    };
}

SwgCuiInventoryContainerIcons::SwgCuiInventoryContainerIcons(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_volume(nullptr),
  m_ownedVolume(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_containerMediator(nullptr),
  m_updatingSelection(false),
  m_originalIconSize(0),
  m_iconCallback(nullptr)
{
    m_iconCallback = new IconCallback(*this);

    UIBaseObject *const volume = getCodeDataObject(getCodeData(), TUIVolumePage, "volume", false);   // TUIVolumePage is type 0x27; FATAL when missing
    m_volume = dynamic_cast<InventoryVolumePage *>(volume);
    if (!m_volume)
    {
        // the UIVolumePage (toolbar widgets) is the volume of the real pages: the icons view reaches it through this adapter
        if (UIVolumePage *const volumePage = dynamic_cast<UIVolumePage *>(volume))
            m_volume = m_ownedVolume = new UIVolumePageAdapter(*volumePage);
    }
    if (!m_volume)
    {
        InventoryHost::unimplemented("SwgCuiInventoryContainerIcons: the \"volume\" widget does not implement InventoryVolumePage (UIVolumePage is not reconstructed)");
        return;
    }
    m_volume->clear();                                                          // virtual slot 60 (0xF0)
    m_originalIconSize = static_cast<long>(m_volume->getCellSize().x);          // +0x12C
}

SwgCuiInventoryContainerIcons::~SwgCuiInventoryContainerIcons()
{
    setContainerMediator(nullptr);
    m_containerMediator = nullptr;
    delete m_iconCallback;
    m_iconCallback = nullptr;
    delete m_callback;
    m_callback = nullptr;
    m_volume = nullptr;
    delete m_ownedVolume;
    m_ownedVolume = nullptr;
}

void SwgCuiInventoryContainerIcons::setContainerMediator(SwgCuiInventoryContainer *containerMediator)
{
    if (containerMediator != m_containerMediator)
    {
        if (m_containerMediator)
            m_containerMediator->release();
        m_containerMediator = containerMediator;
        if (m_containerMediator)
            m_containerMediator->fetch();
    }
}

void SwgCuiInventoryContainerIcons::performActivate()
{
    reset();

    m_callback->connect(m_containerMediator->getTransceiverListReset(), *this, &SwgCuiInventoryContainerIcons::onListReset);
    m_callback->connect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventoryContainerIcons::onSelection);

    if (m_volume)
        m_volume->volumePage().AddCallback(this);

    setIsUpdating(true);

    if (m_volume)
    {
        const long size = scaledIconSize(m_originalIconSize);
        m_volume->setCellSize(UISize(size, size));
    }

    if (Callback *const preferences = InventoryHost::get().getObjectIconCallback())
        preferences->attachReceiver(*m_iconCallback);
}

void SwgCuiInventoryContainerIcons::performDeactivate()
{
    if (Callback *const preferences = InventoryHost::get().getObjectIconCallback())
        preferences->detachReceiver(*m_iconCallback);

    setIsUpdating(false);

    m_containerMediator->clearViewers();
    if (m_volume)
    {
        m_volume->clear();
        m_volume->volumePage().RemoveCallback(this);
    }

    m_callback->disconnect(m_containerMediator->getTransceiverListReset(), *this, &SwgCuiInventoryContainerIcons::onListReset);       // 0xFEE... inlined
    m_callback->disconnect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventoryContainerIcons::onSelection);
}

void SwgCuiInventoryContainerIcons::OnHoverIn(UIWidget *context)
{
    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(context);
    if (viewer)
    {
        viewer->setDrawName(true);
        setTextFadeOut(*viewer, false);
    }
}

void SwgCuiInventoryContainerIcons::OnHoverOut(UIWidget *context)
{
    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(context);
    if (viewer)
    {
        if (!InventoryHost::get().getShowIconNames() && m_volume && context != m_volume->getLastSelectedChild())   // volume +0x158
            setTextFadeOut(*viewer, true);
    }
}

bool SwgCuiInventoryContainerIcons::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!m_containerMediator)
        return true;

    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(context);
    UIWidget *const volumeWidget = m_volume ? &m_volume->volumePage() : nullptr;

    switch (msg.Type)
    {
    case UIMessage::LeftMouseDoubleClick:
        if (viewer && viewer->widget().GetParent() == volumeWidget)
        {
            if (m_containerMediator->handleDoubleClick(*viewer))
                return false;
        }
        return true;

    case UIMessage::ContextRequest:
        if (viewer && viewer->widget().GetParent() == volumeWidget)
        {
            const UIPoint world = context->GetWorldLocation();
            return m_containerMediator->handleRadialMenu(*viewer, UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y));
        }
        return true;

    case UIMessage::DragStart:
        if (context == volumeWidget && msg.DragObject)
        {
            const CuiDragInfo cdinfo(*msg.DragObject);
            if (m_containerMediator->preHandleDragStart(cdinfo))
                return false;
        }
        return true;

    case UIMessage::DragEnd:
        if (msg.DragTarget != context)
            return true;
        if (msg.DragObject)
        {
            const CuiDragInfo cdinfo(*msg.DragObject);
            if (m_containerMediator->preHandleDrop(cdinfo))
                return false;
            if (cdinfo.type == CuiDragInfoTypes::CDIT_object)
            {
                std::string slotName;
                ClientObject *const destination = findDropDestination(*context, slotName);
                if (destination)
                    m_containerMediator->handleDrop(cdinfo, *destination, slotName);
            }
        }
        return false;

    case UIMessage::DragOver:
        context->SetDropFlagOk(false);
        if (msg.DragObject)
        {
            const CuiDragInfo cdinfo(*msg.DragObject);
            bool ok = false;
            if (!m_containerMediator->preHandleDragOver(cdinfo, ok))
            {
                if (cdinfo.type == CuiDragInfoTypes::CDIT_object)
                {
                    std::string slotName;
                    ClientObject *const destination = findDropDestination(*context, slotName);
                    if (destination && destination != cdinfo.objectId.getObject())
                    {
                        if (InventoryHost::get().dragManagerIsDropOk(cdinfo, *destination, slotName))
                            context->SetDropFlagOk(true);
                    }
                }
            }
            else
                context->SetDropFlagOk(ok);
        }
        return false;

    default:
        return true;
    }
}

ClientObject *SwgCuiInventoryContainerIcons::findDropDestination(UIWidget &context, std::string &slotName)
{
    slotName.clear();

    if (!m_volume || &context != &m_volume->volumePage())
    {
        CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(&context);
        if (!viewer)
            return nullptr;
        return dynamic_cast<ClientObject *>(viewer->getLastObject());
    }

    slotName = m_containerMediator->getContainerSlotName();
    return m_containerMediator->getContainerObject();
}

void SwgCuiInventoryContainerIcons::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (!m_containerMediator || !m_volume || context != &m_volume->volumePage())
        return;

    CuiIconViewer *const selected = dynamic_cast<CuiIconViewer *>(m_volume->getLastSelectedChild());   // +0x158
    if (selected)
        setTextFadeOut(*selected, false);

    {
        const bool fade = !InventoryHost::get().getShowIconNames();
        const UIBaseObject::UIObjectList &children = m_volume->volumePage().GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            CuiIconViewer *const childViewer = dynamic_cast<CuiIconViewer *>(*it);
            if (childViewer && childViewer != selected)
                setTextFadeOut(*childViewer, fade);
        }
    }

    if (m_updatingSelection)
        return;

    const bool multiSelection = m_volume->getMultiSelection();                   // +0x15C
    const bool doMultiSelection = multiSelection ? m_volume->getDoMultiSelection() : false;   // +0x15D

    ClientObject *const obj = selected ? dynamic_cast<ClientObject *>(selected->getLastObject()) : nullptr;

    SwgCuiInventoryContainer::ObjectWatcherVector owv = m_containerMediator->getSelection();
    if (!doMultiSelection)
        owv.clear();

    if (obj)
    {
        const SwgCuiInventoryContainer::ObjectWatcher watcher(obj);
        SwgCuiInventoryContainer::ObjectWatcherVector::iterator it = std::find(owv.begin(), owv.end(), watcher);
        if (it == owv.end())
            owv.push_back(watcher);
        else if (multiSelection && it->getPointer() == obj)
            owv.erase(it);
    }

    m_containerMediator->setSelection(owv);
}

void SwgCuiInventoryContainerIcons::reset()
{
    updateIcons();
    updateSelection();

    const ClientObject *const containerObject = m_containerMediator->getContainerObject();
    if (m_volume)
    {
        if (containerObject)
            m_volume->volumePage().SetLocalTooltip(containerObject->getLocalizedName());
        else
            m_volume->volumePage().SetLocalTooltip(UIString());
    }
}

void SwgCuiInventoryContainerIcons::onListReset(const bool &)
{
    updateIcons();
    updateSelection();
}

void SwgCuiInventoryContainerIcons::onSelection(const std::pair<int, ClientObject *> &)
{
}

void SwgCuiInventoryContainerIcons::updateIcons()
{
    if (!m_volume)
        return;

    SwgCuiInventoryContainer::ViewerMap orphans(m_containerMediator->getViewers());   // the copy is intentional
    bool packDirty = false;

    const SwgCuiInventoryContainer::ObjectWatcherVector &objects = m_containerMediator->getObjects();
    for (SwgCuiInventoryContainer::ObjectWatcherVector::const_iterator it = objects.begin(); it != objects.end(); ++it)
    {
        ClientObject *const obj = it->getPointer();
        if (obj)
        {
            addObjectIcon(*obj);
            orphans.erase(CachedNetworkId(obj->getNetworkId()));
            packDirty = true;
        }
    }

    // the remaining entries are orphans and leave the volume page
    for (SwgCuiInventoryContainer::ViewerMap::iterator it = orphans.begin(); it != orphans.end(); ++it)
    {
        CuiIconViewer *const viewer = it->second;
        if (viewer && viewer->widget().GetParent() == &m_volume->volumePage())
        {
            m_volume->volumePage().RemoveChild(&viewer->widget());               // virtual slot 17
            m_containerMediator->removeViewer(it->first, viewer);
            packDirty = true;
        }
    }

    if (packDirty)
        m_volume->volumePage().SetPackDirty(true);

    static size_t s_lastReported = static_cast<size_t>(-1);                     // diagnostic (not in the original)
    if (objects.size() != s_lastReported)
    {
        s_lastReported = objects.size();
        Log::write("[invdiag] icons: %u objects, %lu children in the volume page", static_cast<unsigned>(objects.size()), m_volume->volumePage().GetChildCount());
    }
}

void SwgCuiInventoryContainerIcons::updateSelection()
{
    if (!m_volume)
        return;

    m_updatingSelection = true;

    const SwgCuiInventoryContainer::ObjectWatcherVector &selection = m_containerMediator->getSelection();
    if (selection.empty())
    {
        m_volume->setSelectionIndex(-1);
        m_updatingSelection = false;
        return;
    }

    for (SwgCuiInventoryContainer::ObjectWatcherVector::const_iterator it = selection.begin(); it != selection.end(); ++it)
    {
        ClientObject *const object = it->getPointer();
        CuiIconViewer *const viewer = object ? m_containerMediator->getViewerForObject(*object, false) : nullptr;
        UIWidget *const widget = viewer ? &viewer->widget() : nullptr;
        if (!widget || widget->GetParent() == &m_volume->volumePage())
        {
            m_volume->setSelection(widget, it == selection.begin());             // the first one clears the other selections
            OnVolumePageSelectionChanged(&m_volume->volumePage());               // virtual slot 24
        }
    }

    m_updatingSelection = false;
}

void SwgCuiInventoryContainerIcons::addObjectIcon(ClientObject &obj)
{
    CuiIconViewer *const viewer = m_containerMediator->getViewerForObject(obj, true);
    if (!viewer)
        return;

    viewer->setDrawName(InventoryHost::get().getShowIconNames());
    if (!viewer->widget().GetParent())
    {
        m_volume->volumePage().AddChild(&viewer->widget());                      // virtual slot 16
        viewer->widget().Link();                                                 // virtual slot 26
        applyRotation(*viewer);
    }
}

void SwgCuiInventoryContainerIcons::onIconCallback()
{
    if (!m_volume)
        return;

    const long size = scaledIconSize(m_originalIconSize);
    m_volume->setCellSize(UISize(size, size));

    const UIBaseObject::UIObjectList &children = m_volume->volumePage().GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(*it);
        if (viewer)
            applyRotation(*viewer);
    }

    OnVolumePageSelectionChanged(&m_volume->volumePage());                       // virtual slot 24
}
