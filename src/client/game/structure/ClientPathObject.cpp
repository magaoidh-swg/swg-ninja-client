// ClientPathObject.cpp -- see ClientPathObject.h.
#include "ClientPathObject.h"

#include "InstallTimer.h"
#include "ObjectList.h"
#include "StructureOutlineNotifications.h"
#include "StructureVisualExternals.h"

#include <cmath>

namespace
{
    // the statics the install function fills (colour, width, height offset, arrow, end marker)
    // width 0.1 and offset 0.5 are the initialised values of the image
    StructureVisualSettings &settings()
    {
        static StructureVisualSettings s_settings = {{0.0f, 0.0f, 0.0f, 0.0f}, 0.1f, 0.5f, std::string(), std::string()};
        return s_settings;
    }
}

void ClientPathObject::install()
{
    InstallTimer const installTimer("ClientPathObject::install");
    StructureVisual::loadSettings("object/client_path_object.iff", "CPO ", true, settings());
}

const StructureVisualSettings &ClientPathObject::getSettings() { return settings(); }

ClientPathObject::ClientPathObject(const std::vector<Vector> &pointList) : Object(), m_objectList(new ObjectList(0)), m_ribbonObject(0)
{
    addNotification(ClientPathObjectNotification::getInstance());
    StructureVisualExternals::hooks().renderWorldAddObjectNotifications(*this);
    if (!pointList.empty())
        create(pointList);
}

// the object list goes (the children, ribbon included, are deleted by Object::~Object)
ClientPathObject::~ClientPathObject()
{
    delete m_objectList;
    m_objectList = 0;
    m_ribbonObject = 0;
}

void ClientPathObject::resetBoundary()
{
    StructureVisual::followTerrain(*this, m_ribbonObject, settings().heightOffset);
}

// one object per point -- the arrow turned toward the next point, the end marker for the last one -- then the ribbon
void ClientPathObject::create(const std::vector<Vector> &pointList)
{
    const size_t count = pointList.size();
    for (size_t i = 0; i < count; ++i)
    {
        if (i + 1 < count)
        {
            const float dx = pointList[i + 1].x - pointList[i].x;
            const float dz = pointList[i + 1].z - pointList[i].z;
            // fpatan(dx, dz): the x87 arctangent is evaluated beyond float precision and rounded once; the double atan2 rounded to float matches that far
            // more closely than atan2f (std::atan2(float, float))
            const float yaw = static_cast<float>(std::atan2(static_cast<double>(dx), static_cast<double>(dz)));
            StructureVisual::createNode(*this, *m_objectList, settings().nodeAppearance, pointList[i], true, yaw);
        }
        else
            StructureVisual::createNode(*this, *m_objectList, settings().endAppearance, pointList[i], false, 0.0f);
    }

    m_ribbonObject = StructureVisual::createRibbonObject(*this, pointList, settings(), false);
}
