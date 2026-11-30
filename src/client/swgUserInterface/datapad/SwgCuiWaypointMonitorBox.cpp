// SwgCuiWaypointMonitorBox.cpp -- see SwgCuiWaypointMonitorBox.h.
#include "SwgCuiWaypointMonitorBox.h"

#include "Callback.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "DatapadExternals.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiDatapadMessages.h"
#include "SwgCuiDatapadUtil.h"
#include "SwgCuiWaypointMonitor.h"
#include "UIBaseObject.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIDataSource.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cstdio>
#include <map>

const char *const SwgCuiWaypointMonitorBox::MediatorName = "WS_WaypointMonitorBox";
const char *const SwgCuiWaypointMonitorBox::PagePath = "/pda.waypointMon";

namespace
{
    const char *const cs_samplePackSize = "1";                                              // the value of the PackSize property of a new monitor page
    const UILowerString cs_propPackSize("PackSize");
    const UILowerString cs_propWasActive("WasActive");
    const char *const cs_labelInactive = "   \\>32f\\";
    const char *const cs_labelActive = "[x]\\>32f\\";
    const char *const cs_labelDistance = "  \\#.(%dm)";

    // the opacity every monitor had before the rebuild, by waypoint id (a function static map, cleared at the start of every rebuild)
    std::map<NetworkId, float> &previousOpacity()
    {
        static std::map<NetworkId, float> *const m = new std::map<NetworkId, float>;
        return *m;
    }

    // the waypoints the monitor and its menu look at: the regular list followed by the other list
    void collectWaypoints(std::vector<ClientWaypointObject *> &out)
    {
        SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
        std::vector<ClientWaypointObject *> part;
        host.getWaypointVector(2, part);
        out = part;
        part.clear();
        host.getWaypointVector(3, part);
        out.insert(out.end(), part.begin(), part.end());
    }

    bool sameScene(const ClientWaypointObject &waypoint)
    {
        return waypoint.getPlanetName() == DatapadExternals::hooks().getSceneId();
    }
}

SwgCuiWaypointMonitorBox::SwgCuiWaypointMonitorBox(UIPage &page)
: CuiMediator("SwgCuiWaypointMonitorBox", page),
  UIEventCallback(),
  m_comp(nullptr),
  m_sample(nullptr),
  m_monitors(new std::vector<SwgCuiWaypointMonitor *>),
  m_callback(new MessageDispatch::Callback),
  m_dirty(false),
  m_minimumWidth(0),
  m_minimumHeight(0),
  m_effectorFadeIn(nullptr)
{
    getCodeDataObject(TUIPage, m_comp, "comp", false);
    getCodeDataObject(TUIPage, m_sample, "sample", false);
    getCodeDataObject(TUIOpacityEffector, m_effectorFadeIn, "effectorFadeIn", false);       // type 0x49
    m_sample->Attach(nullptr);                                                              // vtable +0x10: the template page is held until the destructor
    m_comp->Clear();                                                                        // vtable +0xf0
    m_minimumWidth = getPage().GetMinimumSize().x;                                          // page +0x9c
    m_minimumHeight = getPage().GetMinimumSize().y;                                         // page +0xa0
    setStickyVisible(true);
    setSettingsAutoSizeLocation(true, true);
    setState(MS_closeable);                                                                 // states |= 4
    setState(MS_closeDeactivates);                                                          // states |= 0x4000
    registerMediatorObject(getPage(), true);
    getPage().SetContextCapable(true, true);
}

SwgCuiWaypointMonitorBox::~SwgCuiWaypointMonitorBox()
{
    // CuiMediator::release (refcount at +0x40) on every entry.  rebuild pads the vector with null pointers to the number of switched-on
    // waypoints and only fills the slots of visible, active waypoints, so trailing entries can stay null; the original calls release on them
    // anyway (an access violation at address 0x40).  The null entries are skipped here instead of reproducing the crash.
    for (std::vector<SwgCuiWaypointMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        if (*i)
            (*i)->release();
    delete m_monitors;
    m_monitors = nullptr;
    delete m_callback;
    m_callback = nullptr;
    m_sample->Detach(nullptr);                                                              // vtable +0x14
    m_sample = nullptr;
}

void SwgCuiWaypointMonitorBox::performActivate()
{
    SwgCuiDatapadHost::get().setUseWaypointMonitor(true);
    rebuild();
    m_callback->connect(*this, &SwgCuiWaypointMonitorBox::onWaypointsChanged, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiWaypointMonitorBox::onActivatedChanged, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
    setIsUpdating(true);
}

void SwgCuiWaypointMonitorBox::performDeactivate()
{
    for (std::vector<SwgCuiWaypointMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        if (*i)
            (*i)->deactivate();
    m_callback->disconnect(*this, &SwgCuiWaypointMonitorBox::onWaypointsChanged, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiWaypointMonitorBox::onActivatedChanged, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
    setIsUpdating(false);
}

bool SwgCuiWaypointMonitorBox::close()
{
    SwgCuiDatapadHost::get().setUseWaypointMonitor(false);
    return CuiMediator::close();
}

void SwgCuiWaypointMonitorBox::update(float)                                                // CuiMediator::update is not called
{
    if (m_dirty)
        rebuild();
}

void SwgCuiWaypointMonitorBox::onWaypointsChanged(const PlayerObject &)
{
    m_dirty = true;
}

void SwgCuiWaypointMonitorBox::onActivatedChanged(const ClientWaypointObject &)
{
    m_dirty = true;
}

void SwgCuiWaypointMonitorBox::rebuild()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    m_dirty = false;
    m_comp->Clear();                                                                        // vtable +0xf0

    std::vector<ClientWaypointObject *> monitored;
    host.getWaypointVector(1, monitored);                                                   // the waypoints that are switched on
    if (!monitored.empty())
    {
        std::vector<ClientWaypointObject *> waypoints;
        collectWaypoints(waypoints);

        // remember the opacity of the monitors that exist, by waypoint, and take them off the screen
        std::map<NetworkId, float> &remembered = previousOpacity();
        remembered.clear();
        for (std::vector<SwgCuiWaypointMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        {
            SwgCuiWaypointMonitor *const monitor = *i;
            if (!monitor)
                continue;
            remembered[monitor->getWaypoint()] = const_cast<UIPage &>(monitor->getPage()).GetOpacity();   // page +0x1c
            monitor->deactivate();
        }
        if (m_monitors->size() < monitored.size())                                          // padded with null pointers
            m_monitors->resize(monitored.size(), nullptr);

        size_t index = 0;
        for (std::vector<ClientWaypointObject *>::iterator w = waypoints.begin(); w != waypoints.end(); ++w)
        {
            ClientWaypointObject *const waypoint = *w;
            if (!waypoint || !waypoint->isWaypointVisible() || !waypoint->isWaypointActive())   // +0x360, +0x2ac
                continue;
            const NetworkId &id = waypoint->getNetworkId();
            if (index >= m_monitors->size())
                break;
            SwgCuiWaypointMonitor *monitor = (*m_monitors)[index];
            if (!monitor)
            {
                // the sample page is duplicated below this page ("PackSize" = "1"), a monitor is built on the copy
                m_sample->SetParent(&getPage());
                UIBaseObject *const copy = m_sample->DuplicateObject();                     // vtable +0x6c
                if (copy)
                {
                    copy->SetPropertyNarrow(cs_propPackSize, std::string(cs_samplePackSize));
                    monitor = new SwgCuiWaypointMonitor(*static_cast<UIPage *>(copy), id);
                    monitor->fetch();
                    (*m_monitors)[index] = monitor;
                }
                m_sample->SetParent(nullptr);
            }
            else
                monitor->setWaypoint(id);
            ++index;
            if (!monitor)
                continue;
            UIPage &monitorPage = const_cast<UIPage &>(monitor->getPage());
            m_comp->AddChild(&monitorPage);                                                 // vtable +0x40
            monitorPage.SetWidth(m_comp->GetWidth());                                       // vtable +0x7c with page +0x34
            monitorPage.SetLocation(UIPoint(0, 0), false);
            monitor->activate(nullptr);
            float opacity = 0.0f;
            const std::map<NetworkId, float>::const_iterator found = remembered.find(id);
            // fcomp 1.0; test ah,5; jp: only a remembered opacity below 1 fades in again (an unordered NaN does not)
            const bool fade = found == remembered.end() || ((opacity = found->second), opacity < 1.0f);
            if (fade)
            {
                host.effectorCancel(monitorPage, *m_effectorFadeIn);
                monitorPage.SetOpacity(opacity);                                            // +0x1c
                host.effectorExecute(monitorPage, *m_effectorFadeIn);
            }
        }
        m_comp->Link();                                                                     // vtable +0x68
    }

    // the page grows by one line per waypoint but is not taller than three quarters of its parent
    int height = m_minimumHeight;
    if (!monitored.empty())
        height += static_cast<int>(monitored.size() - 1) * getPage().GetSizeIncrement().y;   // page +0xb8
    if (UIWidget *const parent = getPage().GetParentWidget())
    {
        const int limit = (parent->GetHeight() * 3 + ((parent->GetHeight() * 3) >> 31 & 3)) >> 2;   // 3 / 4 of the height (rounded toward zero)
        if (limit < height)
            height = limit;
    }
    const UISize maximum(getPage().GetMaximumSize().x, height);                             // page +0xa4
    const UISize minimum(m_minimumWidth, height);
    getPage().SetMaximumSize(maximum);
    getPage().SetMinimumSize(minimum);
    getPage().SetMaximumSize(maximum);
    getPage().SetHeight(height);                                                            // vtable +0x80
}

void SwgCuiWaypointMonitorBox::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(context);
    if (!popup)
        return;
    const NetworkId id(popup->GetSelectedName());                                           // popup +0x13c: the name of the chosen item
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(id));
    if (!waypoint)
        return;
    const UIDataSource *const item = popup->GetSelectedData();
    if (!item)
        return;
    bool wasActive = false;
    item->GetPropertyBoolean(cs_propWasActive, wasActive);
    SwgCuiDatapadHost::get().setWaypointActive(*waypoint, !wasActive);
}

bool SwgCuiWaypointMonitorBox::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context != &getPage() || msg.Type != UIMessage::ContextRequest)                     // *param_2 == 0x16
        return true;
    UIPopupMenu *const popup = UIPopupMenu::CreatePopupMenu(*context);
    if (!popup)
        return true;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    if (!host.getPlayerObject())
        return true;

    // the monitor under the mouse selects its waypoint in the menu
    NetworkId selected;
    const int localX = msg.MouseCoords.x - m_comp->GetLocation().x;
    const int localY = msg.MouseCoords.y - m_comp->GetLocation().y;
    for (std::vector<SwgCuiWaypointMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
    {
        SwgCuiWaypointMonitor *const monitor = *i;
        if (!monitor)
            continue;
        UIPage &monitorPage = const_cast<UIPage &>(monitor->getPage());
        if (monitorPage.GetParent() != m_comp)                                              // page +0x14
            continue;
        const UIPoint local(localX - monitorPage.GetLocation().x, localY - monitorPage.GetLocation().y);
        if (monitorPage.HitTest(local))
        {
            selected = monitor->getWaypoint();
            break;
        }
    }

    std::vector<ClientWaypointObject *> waypoints;
    collectWaypoints(waypoints);
    int selectedIndex = 0;
    int count = 0;
    for (std::vector<ClientWaypointObject *>::iterator w = waypoints.begin(); w != waypoints.end(); ++w)
    {
        ClientWaypointObject *const waypoint = *w;
        if (!waypoint || !waypoint->isWaypointVisible() || (waypoint->isPoi() && !waypoint->isWaypointActive()))   // +0x360, flags +0x3c0 bit 0, +0x2ac
            continue;
        if (!sameScene(*waypoint))                                                          // the waypoint's planet is the current scene
            continue;
        const bool active = waypoint->isWaypointActive();
        const NetworkId &id = waypoint->getNetworkId();
        if (id == selected)
            selectedIndex = count;
        ++count;

        // the label: a marker, the colour tag, the name and the distance in metres
        UIString label = SwgCuiDatapadUtil::widen(active ? cs_labelActive : cs_labelInactive);
        const UIColor color = host.colorOfWaypoint(*waypoint);
        char colorTag[0x80];
        std::snprintf(colorTag, sizeof(colorTag), "#%02X%02X%02X", static_cast<unsigned>(color.r), static_cast<unsigned>(color.g), static_cast<unsigned>(color.b));
        label += SwgCuiDatapadUtil::widen(colorTag);
        const Unicode::String &name = waypoint->getLocalizedName();
        label.append(name.begin(), name.end());
        Object *const player = host.getPlayerObject();
        const Vector playerPosition = player->getTransform_o2w().getPosition_p();
        const Vector &waypointPosition = waypoint->getLocation();
        X87::Rounder q;
        const double dx = q(static_cast<double>(waypointPosition.x) - static_cast<double>(playerPosition.x));
        const double dy = q(static_cast<double>(waypointPosition.y) - static_cast<double>(playerPosition.y));
        const double dz = q(static_cast<double>(waypointPosition.z) - static_cast<double>(playerPosition.z));
        const double sum = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
        const int meters = SwgCuiDatapadUtil::ftolTruncate(q.pc24() ? X87::sqrt24(sum) : std::sqrt(sum));
        label += SwgCuiDatapadUtil::formatInt(cs_labelDistance, meters);

        UIDataSource *const item = popup->AddItem(id.getValueString(), label);
        if (item)
            item->SetPropertyBoolean(cs_propWasActive, active);
    }

    popup->SetOffsetIndex(selectedIndex);
    popup->AddCallback(this);
    const UIPoint world = context->GetWorldLocation();
    popup->SetLocation(UIPoint(popup->GetOffset().x + world.x + msg.MouseCoords.x, popup->GetOffset().y + world.y + msg.MouseCoords.y), false);
    UIMenuContext::PushContextWidget(popup, 0, true);
    return false;
}
