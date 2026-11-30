// SwgCuiAttachmentList.cpp -- see SwgCuiAttachmentList.h.
#include "SwgCuiAttachmentList.h"

#include "AttachmentData.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiIconManagerCallback.h"
#include "CuiIconViewer.h"
#include "ObjectSocialExternals.h"
#include "OutOfBandPackager.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "Waypoint.h"

#include <algorithm>

namespace
{
    // SwgCuiAttachmentListNamespace::MyIconCallback: no tooltip override, overrideCursor clears the
    // cursor, overrideDoubleClick is the base's (false).
    class MyIconCallback : public CuiIconManagerCallback
    {
    public:
        virtual void overrideTooltip(const ClientObject &, Unicode::String &) const {}
        virtual void overrideCursor(const ClientObject &, UICursor *&cursor) const { cursor = nullptr; }
    };

    // AttachmentData::packToOob: only a waypoint attachment (type 1) is packed, at the given position
    void packAttachmentDataToOob(const AttachmentData &ad, Unicode::String &oob, int position)
    {
        if (ad.getType() == AttachmentData::T_waypoint && ad.getWaypointData())
            OutOfBandPackager::pack(*ad.getWaypointData(), position, oob);
    }
}

CuiIconManagerCallback *SwgCuiAttachmentList::cms_defaultIconCallback = nullptr;
int SwgCuiAttachmentList::ms_instanceCount = 0;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiAttachmentList::Renderable::Renderable()
: object(nullptr), attachmentData(new AttachmentData)
{
}

SwgCuiAttachmentList::Renderable::~Renderable()
{
    delete attachmentData;   // free
    delete object;
    attachmentData = nullptr;
    object = nullptr;
}

UIWidget *SwgCuiAttachmentList::Renderable::fetchIcon(bool doRegister, CuiIconManagerCallback *callback) const
{
    if (!object)
        return nullptr;

    CuiIconViewer *const viewer = CuiIconManager::createObjectIcon(*object, CuiDragInfo::DragTypes::AttachmentData);   // "AttachmentData"
    if (!viewer)
        return nullptr;
    viewer->setDrawName(true);
    viewer->widget().SetContextCapable(false, false);

    CuiDragInfo dragInfo;
    dragInfo.set(*attachmentData);
    dragInfo.setWidget(viewer->widget());
    // UIWidget::GetCustomDragWidget (through the viewer's override): the custom drag widget, or the viewer itself when none is set
    UIBaseObject *const customDragWidget = viewer->widget().GetCustomDragWidget();
    UIBaseObject *const dragWidget = customDragWidget ? customDragWidget : static_cast<UIBaseObject *>(&viewer->widget());
    if (dragWidget)
        dragInfo.setWidget(*dragWidget);

    if (doRegister)
        CuiIconManager::registerObjectIcon(*viewer, callback, false);   // the argument as passed: no fallback for an explicit NULL

    return &viewer->widget();
}

void SwgCuiAttachmentList::Renderable::releaseIcon(UIWidget &widget)
{
    CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(&widget);
    if (viewer)
        CuiIconManager::unregisterObjectIcon(*viewer);
}

void SwgCuiAttachmentList::Renderable::releaseIconsForPage(UIPage &page)
{
    CuiIconManager::unregisterIconsForPage(page);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiAttachmentList::SwgCuiAttachmentList()
: m_rv(new RenderableVector)
{
    ++ms_instanceCount;
    if (!cms_defaultIconCallback)
        cms_defaultIconCallback = new MyIconCallback;
}

SwgCuiAttachmentList::~SwgCuiAttachmentList()
{
    clear();
    delete m_rv;
    m_rv = nullptr;
    --ms_instanceCount;
    if (ms_instanceCount < 1)
    {
        delete cms_defaultIconCallback;
        cms_defaultIconCallback = nullptr;
    }
}

void SwgCuiAttachmentList::set(const Attachments &attachments)
{
    clear();
    for (Attachments::const_iterator it = attachments.begin(); it != attachments.end(); ++it)
        push_back(**it);
}

SwgCuiAttachmentList::Renderable *SwgCuiAttachmentList::push_back(const AttachmentData &ad)
{
    Renderable *const renderable = new Renderable;
    *renderable->attachmentData = ad;

    if (ad.getType() == AttachmentData::T_waypoint)
    {
        const WaypointDataBase *const waypointData = ad.getWaypointData();
        if (waypointData)
        {
            Waypoint tempWaypoint(ClientObject::getNextFakeNetworkId());
            tempWaypoint.set(*waypointData);
            ObjectSocialExternals::Hooks &hooks = ObjectSocialExternals::hooks();
            if (hooks.createClientWaypoint)
                renderable->object = hooks.createClientWaypoint(tempWaypoint);                         // ClientWaypointObject::createClientWaypoint
            else
                ObjectSocialExternals::unimplemented("SwgCuiAttachmentList::push_back: ClientWaypointObject::createClientWaypoint is not installed");
        }
    }

    m_rv->push_back(renderable);
    return renderable;
}

void SwgCuiAttachmentList::clear()
{
    for (RenderableVector::iterator it = m_rv->begin(); it != m_rv->end(); ++it)
        delete *it;
    m_rv->clear();
}

const SwgCuiAttachmentList::Renderable *SwgCuiAttachmentList::get(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_rv->size()))
        return nullptr;
    return (*m_rv)[static_cast<size_t>(index)];
}

SwgCuiAttachmentList::Renderable *SwgCuiAttachmentList::get(int index)
{
    if (index < 0 || index >= static_cast<int>(m_rv->size()))
        return nullptr;
    return (*m_rv)[static_cast<size_t>(index)];
}

bool SwgCuiAttachmentList::empty() const
{
    return m_rv->empty();
}

void SwgCuiAttachmentList::erase(int index)
{
    if (index < 0 || index >= static_cast<int>(m_rv->size()))
        return;
    RenderableVector::iterator it = m_rv->begin() + index;
    delete *it;
    m_rv->erase(it);
}

int SwgCuiAttachmentList::size() const
{
    return static_cast<int>(m_rv->size());
}

void SwgCuiAttachmentList::constructOob(Unicode::String &oob) const
{
    for (RenderableVector::const_iterator it = m_rv->begin(); it != m_rv->end(); ++it)
        packAttachmentDataToOob(*(*it)->attachmentData, oob, -3);                   // AttachmentData::packToOob, position 0xFFFFFFFD
}
