// SwgCuiWaypointMonitor.cpp -- see SwgCuiWaypointMonitor.h.
#include "SwgCuiWaypointMonitor.h"

#include "Callback.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiDatapadUtil.h"
#include "Transform.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "Vector.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    const double cs_twoPi = static_cast<double>(static_cast<float>(3.14159265358979323846) * 2.0f);   // static initialiser: fld pi; fadd st0,st0; fstp dword
    const float cs_updateInterval = 0.2f;
    const float cs_quarter = 0.25f;
    const float cs_half = 0.5f;
}

SwgCuiWaypointMonitor::SwgCuiWaypointMonitor(UIPage &page, const NetworkId &waypoint)
: CuiMediator("SwgCuiWaypointMonitor", page),
  UIEventCallback(),
  m_textName(nullptr),
  m_textDistance(nullptr),
  m_arrow(nullptr),
  m_waypointIcon(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_waypointId(new NetworkId(waypoint)),
  m_lastDistance(-1),
  m_elapsed(0.0f)
{
    getCodeDataObject(TUIText, m_textName, "textName", false);                      // the name is "textName"
    getCodeDataObject(TUIText, m_textDistance, "textDistance", false);              // Fatal
    getCodeDataObject(TUIImage, m_arrow, "arrow", false);                           // 0x16
    getCodeDataObject(TUIImage, m_waypointIcon, "waypoint", false);
    m_textName->SetPreLocalized(true);
    m_textDistance->SetPreLocalized(true);
    registerMediatorObject(getPage(), true);                                        // the page itself: the double click
}

SwgCuiWaypointMonitor::~SwgCuiWaypointMonitor()
{
    delete m_callback;
    m_callback = nullptr;
    delete m_waypointId;
    m_waypointId = nullptr;
}

void SwgCuiWaypointMonitor::performActivate()
{
    setIsUpdating(true);
    updateWaypoint(100.0f);
}

void SwgCuiWaypointMonitor::performDeactivate()
{
    setIsUpdating(false);
}

bool SwgCuiWaypointMonitor::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == &getPage() && msg.Type == UIMessage::LeftMouseDoubleClick)       // *param_2 == 0xb
    {
        ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(*m_waypointId));
        if (waypoint)
            SwgCuiDatapadHost::get().setWaypointActive(*waypoint, false);
        return false;
    }
    return true;
}

void SwgCuiWaypointMonitor::update(float deltaTimeSecs)                             // CuiMediator::update is not called
{
    m_elapsed = deltaTimeSecs + m_elapsed;
    updateWaypoint(m_elapsed);
}

void SwgCuiWaypointMonitor::setWaypoint(const NetworkId &waypoint)
{
    *m_waypointId = waypoint;
    updateWaypoint(100.0f);
}

void SwgCuiWaypointMonitor::updateWaypoint(float elapsed)
{
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(*m_waypointId));
    if (!waypoint)
        return;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    Object *const player = host.getPlayerObject();
    if (!player)
        return;

    const UIColor color = host.colorOfWaypoint(*waypoint);

    X87::Rounder q;
    const Vector &waypointPosition = waypoint->getLocation();
    if (elapsed > cs_updateInterval)                                                // fcomp; test ah,0x41; jne
    {
        m_elapsed = 0.0f;
        const Unicode::String &name = waypoint->getLocalizedName();
        m_textName->SetTextColor(color);
        if (name.size() != m_textName->GetLocalText().size() || !std::equal(name.begin(), name.end(), m_textName->GetLocalText().begin()))
            m_textName->SetLocalText(UIString(name.begin(), name.end()));
        const Vector playerPosition = player->getTransform_o2w().getPosition_p();
        Vector from = playerPosition;
        if (!host.isSpace())                                                        // on the ground the heights are not compared
            from.y = waypointPosition.y;
        // Vector::magnitudeBetweenSquared (x87: dz*dz + dy*dy + dx*dx, every step rounded to the precision control), fsqrt, __ftol
        const double dx = q(static_cast<double>(waypointPosition.x) - static_cast<double>(from.x));
        const double dy = q(static_cast<double>(waypointPosition.y) - static_cast<double>(from.y));
        const double dz = q(static_cast<double>(waypointPosition.z) - static_cast<double>(from.z));
        const double sumSquares = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
        const double distance = q.pc24() ? X87::sqrt24(sumSquares) : std::sqrt(sumSquares);
        const int meters = SwgCuiDatapadUtil::ftolTruncate(distance);
        if (meters != m_lastDistance)
        {
            m_lastDistance = meters;
            m_textDistance->SetLocalText(SwgCuiDatapadUtil::formatInt("%dm", meters));
        }
    }

    Object *const camera = host.getCameraObject();
    if (!camera)
        return;
    const Transform &cameraTransform = camera->getTransform_o2w();
    const Vector cameraPosition = cameraTransform.getPosition_p();
    const Vector cameraK = cameraTransform.getLocalFrameK_p();                      // +8, +0x18, +0x28

    if (host.isSpace())
    {
        Vector delta(static_cast<float>(q(static_cast<double>(waypointPosition.x) - static_cast<double>(cameraPosition.x))),
                     static_cast<float>(q(static_cast<double>(waypointPosition.y) - static_cast<double>(cameraPosition.y))),
                     static_cast<float>(q(static_cast<double>(waypointPosition.z) - static_cast<double>(cameraPosition.z))));
        const Vector local = cameraTransform.rotate_p2l(delta);
        const bool normalized = delta.normalize();
        const float angle = static_cast<float>(std::atan2(static_cast<double>(local.x), static_cast<double>(local.y)));   // fpatan(st1 = local x, st0 = local y)
        // dot = (kz * dz + ky * dy) + kx * dx, stored as a float
        const float dot = static_cast<float>(q(q(q(static_cast<double>(cameraK.z) * delta.z) + q(static_cast<double>(cameraK.y) * delta.y)) + q(static_cast<double>(cameraK.x) * delta.x)));
        bool arrowVisible = false;
        if (normalized)
        {
            float horizontal = 0.0f, vertical = 0.0f;
            host.getCameraFieldOfView(horizontal, vertical);                        // camera +0x100, +0x104
            const float smaller = horizontal < vertical ? horizontal : vertical;
            const double half = q(static_cast<double>(smaller) * static_cast<double>(cs_half));
            const double acosDot = X87::acos(q, static_cast<double>(dot));           // _CIacos
            arrowVisible = !(half > acosDot);                                       // fcompp; test ah,0x41; je: inside half the smaller field of view the icon is shown, outside it the arrow
        }
        if (arrowVisible)
        {
            m_arrow->SetVisible(true);                                              // vtable +0xb4
            m_arrow->SetRotation(static_cast<float>(q(q(static_cast<double>(angle) / cs_twoPi) - static_cast<double>(cs_quarter))));   // +0x4c
            m_arrow->SetColor(color, false);
            m_waypointIcon->SetVisible(false);
        }
        else
        {
            m_arrow->SetVisible(false);
            m_waypointIcon->SetVisible(true);
        }
        return;
    }

    // on the ground: the arrow turns by the bearing of the waypoint minus the heading of the camera
    const double toWaypoint = std::atan2(q(static_cast<double>(waypointPosition.x) - static_cast<double>(cameraPosition.x)), q(static_cast<double>(waypointPosition.z) - static_cast<double>(cameraPosition.z)));
    const double heading = std::atan2(static_cast<double>(cameraK.x), static_cast<double>(cameraK.z));
    m_arrow->SetRotation(static_cast<float>(q(q(q(toWaypoint - heading) / cs_twoPi) - static_cast<double>(cs_quarter))));
    m_arrow->SetColor(color, false);
}
