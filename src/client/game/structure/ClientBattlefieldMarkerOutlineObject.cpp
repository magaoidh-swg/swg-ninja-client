// ClientBattlefieldMarkerOutlineObject.cpp -- see ClientBattlefieldMarkerOutlineObject.h.
#include "ClientBattlefieldMarkerOutlineObject.h"

#include "InstallTimer.h"
#include "ObjectList.h"
#include "StructureOutlineNotifications.h"
#include "StructureVisualExternals.h"
#include "Transform.h"

namespace
{
    // colour, width (0.025), height offset (1.0), node appearance
    StructureVisualSettings &settings()
    {
        static StructureVisualSettings s_settings = {{0.0f, 0.0f, 0.0f, 0.0f}, 0.025f, 1.0f, std::string(), std::string()};
        return s_settings;
    }

    // 2 * pi (as a float), computed by the static initialiser of the original
    const float kTwoPi = 3.14159265358979323846f + 3.14159265358979323846f;
}

void ClientBattlefieldMarkerOutlineObject::install()
{
    InstallTimer const installTimer("ClientBattlefieldMarkerOutlineObject::install");
    StructureVisual::loadSettings("object/client_battlefield_marker_outline_object.iff", "OUTL", false, settings());
}

const StructureVisualSettings &ClientBattlefieldMarkerOutlineObject::getSettings() { return settings(); }

ClientBattlefieldMarkerOutlineObject::ClientBattlefieldMarkerOutlineObject(const int numberOfPoints, const float radius)
    : Object(), m_objectList(new ObjectList(0)), m_ribbonObject(0)
{
    addNotification(ClientBattlefieldMarkerOutlineObjectNotification::getInstance());
    StructureVisualExternals::hooks().renderWorldAddObjectNotifications(*this);
    if (numberOfPoints > 0)
        create(numberOfPoints, radius);
}

ClientBattlefieldMarkerOutlineObject::~ClientBattlefieldMarkerOutlineObject()
{
    removeNotification(ClientBattlefieldMarkerOutlineObjectNotification::getInstance());
    delete m_objectList;
    m_objectList = 0;
    m_ribbonObject = 0;
}

void ClientBattlefieldMarkerOutlineObject::resetBoundary()
{
    StructureVisual::followTerrain(*this, m_ribbonObject, settings().heightOffset);
}

void ClientBattlefieldMarkerOutlineObject::create(const int numberOfPoints, const float radius)
{
    std::vector<Vector> points;
    Transform transform;   // identity

    const float step = 1.0f / static_cast<float>(numberOfPoints);   // the constant 1.0
    for (int i = 0; i < numberOfPoints; ++i)
    {
        transform.yaw_l(step * kTwoPi);

        // Vector::unitZ * radius, transformed with the evaluation order of the machine code (x: (m01*vy + m02*vz) + vx*m00 + m03)
        const float vx = Vector::unitZ.x * radius, vy = Vector::unitZ.y * radius, vz = Vector::unitZ.z * radius;
        const float (*m)[4] = transform.matrix;
        const float pz = ((m[2][0] * vx + m[2][1] * vy) + m[2][2] * vz) + m[2][3];
        const float py = ((m[1][0] * vx + m[1][1] * vy) + m[1][2] * vz) + m[1][3];
        const float px = ((m[0][1] * vy + m[0][2] * vz) + vx * m[0][0]) + m[0][3];
        points.push_back(Vector(px, py, pz));
    }

    for (size_t i = 0; i < points.size(); ++i)
        StructureVisual::createNode(*this, *m_objectList, settings().nodeAppearance, points[i], false, 0.0f);

    m_ribbonObject = StructureVisual::createRibbonObject(*this, points, settings(), true);
}
