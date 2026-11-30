// SwgCuiGroundRadarWaypointPane.cpp -- see SwgCuiGroundRadarWaypointPane.h.
#include "SwgCuiGroundRadarWaypointPane.h"

#include "CuiWidgetGroundRadar.h"
#include "Game.h"
#include "UICanvas.h"
#include "UIImage.h"

SwgCuiGroundRadar::WaypointPane::WaypointPane(const CuiWidgetGroundRadar &groundRadar, UIImage &arrow, UIImage &arrowWaypoint, UIImage &arrowGroup, UIImage &bracket)
: UIWidget(),
  m_groundRadar(groundRadar),
  m_arrow(&arrow),
  m_arrowWaypoint(&arrowWaypoint),
  m_arrowGroup(&arrowGroup),
  m_bracket(&bracket),
  m_infoVector(new std::vector<Info>)
{
    SetName("WaypointPane");                                           // string
    SetAbsorbsInput(false);

    m_arrow->Attach(nullptr);                                          // vtable +0x10
    m_arrowWaypoint->Attach(nullptr);
    m_arrowGroup->Attach(nullptr);
    m_bracket->Attach(nullptr);
}

SwgCuiGroundRadar::WaypointPane::~WaypointPane()
{
    delete m_infoVector;
    m_infoVector = nullptr;

    m_arrow->Detach(nullptr);                                          // vtable +0x14
    m_arrowWaypoint->Detach(nullptr);
    m_arrowGroup->Detach(nullptr);
    m_bracket->Detach(nullptr);

    m_arrow = nullptr;
    m_arrowWaypoint = nullptr;
    m_arrowGroup = nullptr;
    m_bracket = nullptr;
}

void SwgCuiGroundRadar::WaypointPane::clearWaypoints()
{
    m_infoVector->clear();
}

void SwgCuiGroundRadar::WaypointPane::addWaypoint(const Info &info)
{
    m_infoVector->push_back(info);
}

void SwgCuiGroundRadar::WaypointPane::Render(UICanvas &canvas) const
{
    if (!Game::getScene())
        return;

    canvas.SetOpacity(1.0f);                                           // +0x78 = 1.0f, +0x77 = 0xff

    const std::vector<Info> &infos = *m_infoVector;
    for (std::vector<Info>::const_iterator it = infos.begin(); it != infos.end(); ++it)
    {
        const Info &info = *it;
        canvas.PushState();

        // waypoint arrow, else bracket arrow, else group arrow, else the plain arrow
        UIImage *const arrow = info.isWaypoint ? m_arrowWaypoint : (info.isBracket ? m_bracket : (info.isGroup ? m_arrowGroup : m_arrow));

        const int halfWidth = GetSize().x / 2;
        const int halfHeight = GetSize().y / 2;

        canvas.SetColor(info.color);                                   // the three colour bytes
        canvas.ModifyColor(arrow->GetBackgroundTint());                // r = (int)(r * tint.r * 1/255) ...

        canvas.Translate(halfWidth, halfHeight);
        canvas.Rotate(info.angle);
        canvas.Translate(-halfWidth, -halfHeight);

        canvas.Translate(arrow->GetLocation().x, arrow->GetLocation().y);
        const int arrowHalfWidth = arrow->GetSize().x / 2;
        const int arrowHalfHeight = arrow->GetSize().y / 2;
        canvas.Translate(arrowHalfWidth, arrowHalfHeight);
        canvas.Rotate(arrow->GetRotation());
        canvas.Translate(-arrowHalfWidth, -arrowHalfHeight);

        arrow->Render(canvas);                                         // vtable +0xd0
        canvas.PopState();
    }
}
