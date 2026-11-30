// OverheadMap.cpp -- see OverheadMap.h.
#include "OverheadMap.h"

#include "DebugFlags.h"
#include "LocalMachineOptionManager.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>

namespace
{
    bool s_allowRotate = false;
    OverheadMap::Host *s_host = nullptr;

    const int cms_maximumRadarZoomSetting = 10;
    const float cms_zoomStep = 0.1f;
    const float cms_minimumRadarZoom = 25.0f;
    const float cms_maximumRadarZoom = 750.0f;
}

void OverheadMap::setHost(Host *host) { s_host = host; }
OverheadMap::Host *OverheadMap::getHost() { return s_host; }
bool OverheadMap::getAllowRotate() { return s_allowRotate; }
void OverheadMap::setAllowRotate(bool const allow) { s_allowRotate = allow; }

OverheadMap::OverheadMap() :
    m_renderMap(false),
    m_radarCamera(nullptr),
    m_radarZoomSetting(5),
    m_normalizedRadarZoom(0.75f),
    m_radarZoom(581.25f),                                 // 0x44115000 = (25 + 750) * 0.75
    m_creatureIndexedTriangleList(nullptr),
    m_waypointIndexedTriangleList(nullptr),
    m_radarCellList(new CellPropertyList),
    m_clientPath(new PointList),
    m_locationList(new LocationList),
    m_lastPlayerPosition_w(0.0f, 0.0f, 0.0f),
    m_timerMaximum(15.0f),                                // 0x41700000
    m_timer(0.0f),
    m_screenOverlapLocations(new PointList)
{
    DebugFlags::registerFlag(s_allowRotate, "ClientGame/OverheadMap", "allowRotate");
    if (LocalMachineOptionManager::isInstalled())     // (guard of the reconstruction: the original registers unconditionally)
        LocalMachineOptionManager::registerOption(s_allowRotate, "ClientGame/OverheadMap", "allowRotate");

    if (s_host)
        m_radarCamera = s_host->createRadarCamera();

    //-- the creature marker
    {
        const Vector vertices[3] = { Vector(0.0f, 0.0f, 1.0f), Vector(0.5f, 0.0f, -1.0f), Vector(-0.5f, 0.0f, -1.0f) };
        const int indices[3] = { 0, 1, 2 };
        m_creatureIndexedTriangleList = new IndexedTriangleList;
        m_creatureIndexedTriangleList->addIndexedTriangleList(vertices, 3, indices, 3);
    }

    //-- the waypoint marker
    {
        const Vector vertices[3] = { Vector(0.0f, 0.0f, 2.0f), Vector(2.0f, 0.0f, -2.0f), Vector(-2.0f, 0.0f, -2.0f) };
        const int indices[3] = { 0, 1, 2 };
        m_waypointIndexedTriangleList = new IndexedTriangleList;
        m_waypointIndexedTriangleList->addIndexedTriangleList(vertices, 3, indices, 3);
    }
}

OverheadMap::~OverheadMap()
{
    if (m_radarCamera && s_host)
        s_host->destroyRadarCamera(m_radarCamera);
    m_radarCamera = nullptr;

    delete m_creatureIndexedTriangleList;
    m_creatureIndexedTriangleList = nullptr;
    delete m_waypointIndexedTriangleList;
    m_waypointIndexedTriangleList = nullptr;
    delete m_radarCellList;

    for (LocationList::iterator i = m_locationList->begin(); i != m_locationList->end(); ++i)
        delete *i;
    m_locationList->clear();
    delete m_locationList;
    delete m_clientPath;
    delete m_screenOverlapLocations;

    DebugFlags::unregisterFlag(s_allowRotate);
}

void OverheadMap::toggle()
{
    bool const wasShown = m_renderMap;
    m_renderMap = !m_renderMap;
    if (!wasShown && s_host)
        s_host->requestEntries();
}

void OverheadMap::zoom(bool const in)
{
    //-- don't zoom when invisible
    if (!m_renderMap)
        return;

    int const lastRadarZoomSetting = m_radarZoomSetting;
    if (in)
        m_radarZoomSetting = m_radarZoomSetting - 1 < 0 ? 0 : m_radarZoomSetting - 1;
    else
        m_radarZoomSetting = m_radarZoomSetting + 1 > cms_maximumRadarZoomSetting ? cms_maximumRadarZoomSetting : m_radarZoomSetting + 1;

    if (m_radarZoomSetting != lastRadarZoomSetting && s_host)
        s_host->playZoomSound(m_radarZoomSetting < lastRadarZoomSetting ? ZS_zoomIn : ZS_zoomOut);

    // fild, fmul 0.1f, clamp to [0, 1] with the compares of the x87 status word, fst (float), then the unrounded register value feeds
    // fld 750 / fsub 25 / fmul st(1) / fadd 25 / fstp (float)
    X87::Rounder const r;
    double v = r(static_cast<double>(m_radarZoomSetting) * static_cast<double>(cms_zoomStep));
    if (v < 0.0)
        v = 0.0;
    else if (!(v <= 1.0) && v == v)
        v = 1.0;
    m_normalizedRadarZoom = static_cast<float>(v);
    double const range = r(static_cast<double>(cms_maximumRadarZoom) - static_cast<double>(cms_minimumRadarZoom));
    m_radarZoom = static_cast<float>(r(r(range * v) + static_cast<double>(cms_minimumRadarZoom)));
}

// draws through the host (the radar camera, the debug draw of the objects, the planet map locations and the text queue belong to the client libraries)
void OverheadMap::render()
{
    if (!m_renderMap)                                  // starts with the test of the flag
        return;
    if (!s_host)
    {
        static bool s_reported = false;
        if (!s_reported)
        {
            s_reported = true;
            std::fprintf(stderr, "UNIMPLEMENTED: OverheadMap::render: no host is set\n");
        }
        return;
    }
    s_host->render(*this);
}

void OverheadMap::Host::render(OverheadMap &)
{
    static bool s_reported = false;
    if (!s_reported)
    {
        s_reported = true;
        std::fprintf(stderr, "UNIMPLEMENTED: OverheadMap::render: the host does not draw the map\n");
    }
}

void OverheadMap::update(float const elapsedTime)
{
    // fld elapsed; fadd timer; fst timer; fcomp maximum: the comparison uses the unstored register value, "timer < maximum" or unordered skips the refresh
    X87::Rounder const r;
    double const sum = r(static_cast<double>(elapsedTime) + static_cast<double>(m_timer));
    m_timer = static_cast<float>(sum);
    if (sum == sum && !(sum < static_cast<double>(m_timerMaximum)))
    {
        m_timer = 0.0f;
        if (s_host)
            s_host->refreshLocationList(*this);
    }
}

void OverheadMap::setClientPath(const PointList &clientPath)
{
    if (&clientPath != m_clientPath)
        *m_clientPath = clientPath;
}

void OverheadMap::clearClientPath()
{
    m_clientPath->clear();
}

void OverheadMap::avoidScreenOverlap(Vector &location) const
{
    X87::Rounder const r;
    PointList &points = *m_screenOverlapLocations;
    for (int i = 0; i < static_cast<int>(points.size()); ++i)
    {
        double const dx = r(static_cast<double>(location.x) - static_cast<double>(points[static_cast<size_t>(i)].x));
        double const dy = r(r(static_cast<double>(location.y) - static_cast<double>(points[static_cast<size_t>(i)].y)) + 3.0);
        if (std::fabs(dx) < 25.0 && std::fabs(dy) < 5.0)
        {
            location.y = static_cast<float>(r(static_cast<double>(location.y) + 10.0));
            i = -1;
        }
    }
    points.push_back(location);
}
